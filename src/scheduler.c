#include "scheduler.h"
#include "render_cancel.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define FRAME_SLOTS 4

typedef struct {
    RenderParams params;
    RenderQuality quality;
    uint64_t view_token;
    uint64_t generation;
} FrameJob;

typedef struct {
    RenderParams params;
    int x, y;
    uint64_t view_token;
    uint64_t pick_id;
    uint64_t generation;
} PickJob;

struct Scheduler {
    pthread_t worker;
    pthread_mutex_t lock;
    pthread_cond_t work;
    pthread_cond_t idle;
    bool running, shutting, busy;

    FrameCallback frame_callback;
    PickCallback pick_callback;
    void *context;

    bool frame_queued;
    FrameJob frame;
    bool pick_pending;
    PickJob pick;                 /* 单槽：同视角连续取点后到覆盖先到，只有最后一次会渲染 */

    Frame *slots[FRAME_SLOTS];

    RenderCancel cancel;
    uint64_t epoch;
    uint64_t next_view_token;
    uint64_t next_pick_id;
};

void coarse_size(int fine_width, int fine_height, int *coarse_width, int *coarse_height) {
    int w = fine_width / 2, h = fine_height / 2;
    *coarse_width = w < 1 ? 1 : w;
    *coarse_height = h < 1 ? 1 : h;
}

/* 推进取消纪元：进行中任务的 active 与之不同即会在下个三角面边界协作停止。 */
static void advance_epoch_locked(Scheduler *s, uint64_t generation) {
    s->epoch = generation;
    atomic_store_explicit(&s->cancel.generation, (long long)generation, memory_order_release);
}

/* 任务开始：把 active 对齐到自己的纪元，在被更新请求取代前不会被误判为已取消。 */
static void begin_job_locked(Scheduler *s, uint64_t generation) {
    atomic_store_explicit(&s->cancel.generation, (long long)generation, memory_order_release);
    atomic_store_explicit(&s->cancel.active, (long long)generation, memory_order_release);
}

static Frame *acquire_slot(Scheduler *s, int width, int height) {
    Frame *reuse = NULL;
    for (int i = 0; i < FRAME_SLOTS; i++) {
        Frame *candidate = s->slots[i];
        if (!candidate) continue;
        if (candidate->width == width && candidate->height == height) {
            s->slots[i] = NULL;
            return candidate;
        }
        if (!reuse) { reuse = candidate; s->slots[i] = NULL; }
    }
    if (reuse) frame_free(reuse);
    Frame *fresh = calloc(1, sizeof(Frame));
    if (fresh && frame_init(fresh, width, height)) return fresh;
    free(fresh);
    return NULL;
}

static void return_slot(Scheduler *s, Frame *frame) {
    if (!frame) return;
    for (int i = 0; i < FRAME_SLOTS; i++) {
        if (!s->slots[i]) { s->slots[i] = frame; return; }
    }
    frame_free(frame);
}

static void process_frame(Scheduler *s, FrameJob job) {
    int width, height;
    if (job.quality == RENDER_COARSE)
        coarse_size(job.params.width, job.params.height, &width, &height);
    else { width = job.params.width; height = job.params.height; }

    pthread_mutex_lock(&s->lock);
    if (s->shutting || s->epoch != job.generation) { pthread_mutex_unlock(&s->lock); return; }
    Frame *target = acquire_slot(s, width, height);
    begin_job_locked(s, job.generation);
    pthread_mutex_unlock(&s->lock);
    if (!target) return;

    render_cancellable(target, job.params.scene, job.params.camera,
                       job.params.mode, job.params.selected, &s->cancel);

    pthread_mutex_lock(&s->lock);
    if (s->shutting || s->epoch != job.generation) {
        return_slot(s, target);
        pthread_mutex_unlock(&s->lock);
        return;
    }
    FrameResult result = { job.view_token, job.quality, width, height, target };
    pthread_mutex_unlock(&s->lock);

    s->frame_callback(&result, s->context);
}

static void process_pick(Scheduler *s, PickJob job) {
    pthread_mutex_lock(&s->lock);
    if (s->shutting || s->epoch != job.generation) { pthread_mutex_unlock(&s->lock); return; }
    Frame *target = acquire_slot(s, job.params.width, job.params.height);
    begin_job_locked(s, job.generation);
    pthread_mutex_unlock(&s->lock);
    if (!target) return;

    render_cancellable(target, job.params.scene, job.params.camera,
                       job.params.mode, job.params.selected, &s->cancel);
    uint16_t owner = pick_owner(target, job.x, job.y);

    pthread_mutex_lock(&s->lock);
    /* 渲染期间若有画面请求、purge 或更新的取点推进了纪元，结果作废，不回调。 */
    bool superseded = s->shutting || s->epoch != job.generation;
    return_slot(s, target);
    if (superseded) { pthread_mutex_unlock(&s->lock); return; }
    PickResult result = { job.pick_id, job.view_token, job.x, job.y, owner };
    pthread_mutex_unlock(&s->lock);

    s->pick_callback(&result, s->context);
}

static void *worker_main(void *arg) {
    Scheduler *s = arg;
    for (;;) {
        FrameJob frame_job;
        PickJob pick_job;
        bool have_frame = false;

        pthread_mutex_lock(&s->lock);
        while (!s->frame_queued && !s->pick_pending) {
            if (!s->running) { pthread_mutex_unlock(&s->lock); return NULL; }
            pthread_cond_wait(&s->work, &s->lock);
        }
        /* 画面请求优先于取点，且画面请求已把待处理取点清空。 */
        if (s->frame_queued) {
            frame_job = s->frame;
            s->frame_queued = false;
            have_frame = true;
        } else {
            pick_job = s->pick;
            s->pick_pending = false;
        }
        s->busy = true;
        pthread_mutex_unlock(&s->lock);

        if (have_frame) process_frame(s, frame_job);
        else process_pick(s, pick_job);

        pthread_mutex_lock(&s->lock);
        s->busy = false;
        pthread_cond_broadcast(&s->idle);
        pthread_mutex_unlock(&s->lock);
    }
}

Scheduler *scheduler_create(FrameCallback frame_callback, PickCallback pick_callback, void *context) {
    Scheduler *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->frame_callback = frame_callback;
    s->pick_callback = pick_callback;
    s->context = context;
    s->next_view_token = 1;
    s->next_pick_id = 1;
    s->epoch = 0;
    atomic_init(&s->cancel.generation, 0LL);
    atomic_init(&s->cancel.active, 0LL);
    if (pthread_mutex_init(&s->lock, NULL) || pthread_cond_init(&s->work, NULL)
        || pthread_cond_init(&s->idle, NULL)) {
        free(s);
        return NULL;
    }
    s->running = true;
    if (pthread_create(&s->worker, NULL, worker_main, s) != 0) {
        pthread_mutex_destroy(&s->lock);
        pthread_cond_destroy(&s->work);
        pthread_cond_destroy(&s->idle);
        free(s);
        return NULL;
    }
    return s;
}

uint64_t scheduler_request_frame(Scheduler *s, const RenderParams *params, RenderQuality quality) {
    if (!params || params->width < 1 || params->height < 1 || !params->scene) return 0;
    pthread_mutex_lock(&s->lock);
    uint64_t token = s->next_view_token++;
    uint64_t generation = ++s->epoch;
    s->frame.params = *params;
    s->frame.quality = quality;
    s->frame.view_token = token;
    s->frame.generation = generation;
    s->frame_queued = true;
    /* 新画面使排队中的取点与进行中的旧任务全部失效。 */
    s->pick_pending = false;
    advance_epoch_locked(s, generation);
    pthread_cond_signal(&s->work);
    pthread_mutex_unlock(&s->lock);
    return token;
}

uint64_t scheduler_request_pick(Scheduler *s, const RenderParams *params,
                                uint64_t view_token, int x, int y) {
    if (!params || params->width < 1 || params->height < 1 || !params->scene) return 0;
    if (x < 0 || y < 0 || x >= params->width || y >= params->height) return 0;
    pthread_mutex_lock(&s->lock);
    uint64_t id = s->next_pick_id++;
    uint64_t generation = ++s->epoch;
    /* 单槽覆盖：连续取点只保留最后一次；同时推进纪元取消进行中的旧取点渲染。 */
    s->pick.params = *params;
    s->pick.x = x;
    s->pick.y = y;
    s->pick.view_token = view_token;
    s->pick.pick_id = id;
    s->pick.generation = generation;
    s->pick_pending = true;
    advance_epoch_locked(s, generation);
    pthread_cond_signal(&s->work);
    pthread_mutex_unlock(&s->lock);
    return id;
}

void scheduler_purge(Scheduler *s) {
    pthread_mutex_lock(&s->lock);
    s->frame_queued = false;
    s->pick_pending = false;
    advance_epoch_locked(s, ++s->epoch);
    pthread_cond_signal(&s->work);
    pthread_mutex_unlock(&s->lock);
}

void scheduler_flush(Scheduler *s) {
    pthread_mutex_lock(&s->lock);
    while (s->busy || s->frame_queued || s->pick_pending)
        pthread_cond_wait(&s->idle, &s->lock);
    pthread_mutex_unlock(&s->lock);
}

void scheduler_recycle(Scheduler *s, Frame *frame) {
    if (!frame) return;
    pthread_mutex_lock(&s->lock);
    return_slot(s, frame);
    pthread_mutex_unlock(&s->lock);
}

void scheduler_destroy(Scheduler *s) {
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->running = false;
    s->shutting = true;
    s->frame_queued = false;
    s->pick_pending = false;
    advance_epoch_locked(s, ++s->epoch);
    pthread_cond_signal(&s->work);
    pthread_mutex_unlock(&s->lock);
    pthread_join(s->worker, NULL);
    for (int i = 0; i < FRAME_SLOTS; i++) if (s->slots[i]) frame_free(s->slots[i]);
    pthread_mutex_destroy(&s->lock);
    pthread_cond_destroy(&s->work);
    pthread_cond_destroy(&s->idle);
    free(s);
}

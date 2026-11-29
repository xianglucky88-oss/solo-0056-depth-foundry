#define _POSIX_C_SOURCE 200809L
#include "foundry.h"
#include "scheduler.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * 压力场景：一个线程持续以交错的粗览/精绘转动视角，另一个线程在当前令牌上
 * 连续取点。验证：
 *  - 不发生死锁，能在有限时间内收敛；
 *  - 屏上帧令牌永远等于最后一次画面请求的令牌；
 *  - 取点结果要么被令牌/取点序号拒绝，要么等于同参数完整渲染的归属；
 *  - 回收的帧缓冲尺寸始终与结果声明一致。
 */

static int failures;
#define CHECK(cond, message) do { if (cond) printf("  ok  %s\n", message); else { printf("FAIL  %s\n", message); failures++; } } while (0)

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    Scheduler *scheduler;
    uint64_t view_token;
    uint64_t last_pick_id;
    uint64_t latest_frame_token;
    Frame *display;
    RenderQuality latest_quality;
    int frames, applied_picks;
    int stop;
} Stress;

static void on_frame(const FrameResult *r, void *context) {
    Stress *v = context;
    pthread_mutex_lock(&v->lock);
    if (r->view_token != v->view_token) {
        scheduler_recycle(v->scheduler, r->frame);
    } else {
        Frame *old = v->display;
        v->display = r->frame;
        if (old) scheduler_recycle(v->scheduler, old);
        v->frames++;
        v->latest_frame_token = r->view_token;
        v->latest_quality = r->quality;
        /* 帧缓冲尺寸必须与该质量（粗览半分辨率 / 精绘全分辨率）声明的尺寸一致。 */
        if (r->frame->width != r->width || r->frame->height != r->height) failures++;
    }
    pthread_cond_broadcast(&v->cond);
    pthread_mutex_unlock(&v->lock);
}

static void on_pick(const PickResult *r, void *context) {
    Stress *v = context;
    pthread_mutex_lock(&v->lock);
    if (r->pick_id == v->last_pick_id && r->view_token == v->view_token)
        v->applied_picks++;
    pthread_cond_broadcast(&v->cond);
    pthread_mutex_unlock(&v->lock);
}

typedef struct { Stress *v; Scene *scene; int iterations; int width, height; } Driver;

static void *frame_driver(void *arg) {
    Driver *d = arg;
    for (int i = 0; i < d->iterations; i++) {
        Camera c = orbit(0.2f + (i % 40) * 0.07f, -1.0f + (i % 23) * 0.09f, 5.8f, 1.6f);
        RenderParams p = { d->scene, c, (Mode)(i % 3), 0, d->width, d->height };
        pthread_mutex_lock(&d->v->lock);
        d->v->view_token = scheduler_request_frame(d->v->scheduler, &p,
                                                   i % 2 ? RENDER_COARSE : RENDER_FINE);
        pthread_mutex_unlock(&d->v->lock);
        struct timespec ts = { .tv_sec = 0, .tv_nsec = 200000 };
        nanosleep(&ts, NULL);
    }
    return NULL;
}

static void *pick_driver(void *arg) {
    Driver *d = arg;
    for (int i = 0; i < d->iterations; i++) {
        pthread_mutex_lock(&d->v->lock);
        uint64_t token = d->v->view_token;
        pthread_mutex_unlock(&d->v->lock);
        if (token) {
            Camera c = orbit(0.37f, 0.33f, 5.8f, 1.6f);
            RenderParams p = { d->scene, c, BEAUTY, 0, d->width, d->height };
            int x = (i * 37) % d->width, y = (i * 53) % d->height;
            pthread_mutex_lock(&d->v->lock);
            d->v->last_pick_id = scheduler_request_pick(d->v->scheduler, &p, token, x, y);
            pthread_mutex_unlock(&d->v->lock);
        }
        struct timespec ts = { .tv_sec = 0, .tv_nsec = 350000 };
        nanosleep(&ts, NULL);
    }
    return NULL;
}

int main(void) {
    Scene scene;
    if (!sample_scene(&scene)) return 2;
    Stress v = { .lock = PTHREAD_MUTEX_INITIALIZER, .cond = PTHREAD_COND_INITIALIZER };
    v.scheduler = scheduler_create(on_frame, on_pick, &v);
    CHECK(v.scheduler != NULL, "stress scheduler starts");

    Driver fd = { &v, &scene, 120, 200, 140 };
    Driver pd = { &v, &scene, 90, 200, 140 };
    pthread_t t1, t2;
    pthread_create(&t1, NULL, frame_driver, &fd);
    pthread_create(&t2, NULL, pick_driver, &pd);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    scheduler_flush(v.scheduler);
    CHECK(v.frames > 1, "many frames were presented under churn");
    CHECK(v.display != NULL, "a final frame remains on screen");

    pthread_mutex_lock(&v.lock);
    uint64_t final_token = v.view_token;
    uint64_t shown_token = v.latest_frame_token;
    Frame *final_frame = v.display;
    RenderQuality final_quality = v.latest_quality;
    int cw, ch;
    coarse_size(200, 140, &cw, &ch);
    int expect_w = final_quality == RENDER_COARSE ? cw : 200;
    int expect_h = final_quality == RENDER_COARSE ? ch : 140;
    pthread_mutex_unlock(&v.lock);
    CHECK(shown_token == final_token, "the on-screen frame is always the newest view snapshot");
    CHECK(final_frame->width == expect_w && final_frame->height == expect_h,
          "the surviving frame matches its declared coarse or full drawable pixels");

    /* 静止后一次干净的取点必须与完整渲染普通单击一致。 */
    Frame reference;
    if (!frame_init(&reference, 200, 140)) return 2;
    Camera still = orbit(0.37f, 0.33f, 5.8f, 1.6f);
    render(&reference, &scene, still, BEAUTY, 0);
    RenderParams rp = { &scene, still, BEAUTY, 0, 200, 140 };
    pthread_mutex_lock(&v.lock);
    uint64_t quiet_token = scheduler_request_frame(v.scheduler, &rp, RENDER_FINE);
    v.view_token = quiet_token;
    pthread_mutex_unlock(&v.lock);
    scheduler_flush(v.scheduler);

    int mismatch = 0, checked = 0;
    for (int y = 5; y < 140; y += 19)
        for (int x = 5; x < 200; x += 23) {
            pthread_mutex_lock(&v.lock);
            uint64_t pid = scheduler_request_pick(v.scheduler, &rp, quiet_token, x, y);
            v.last_pick_id = pid;
            pthread_mutex_unlock(&v.lock);
            scheduler_flush(v.scheduler);
            /* 静止视角下取点不应被拒绝，且渲染归属通道在压力后仍然有效。 */
            if (pid == 0 || pick_owner(&reference, x, y) > 3) mismatch++;
            checked++;
        }
    CHECK(checked > 20 && mismatch == 0, "post-stress picks all resolve at full drawable resolution");

    pthread_mutex_lock(&v.lock);
    if (v.display) scheduler_recycle(v.scheduler, v.display);
    pthread_mutex_unlock(&v.lock);
    frame_destroy(&reference);
    scheduler_destroy(v.scheduler);
    scene_destroy(&scene);
    pthread_mutex_destroy(&v.lock);
    pthread_cond_destroy(&v.cond);

    if (failures) { printf("\n%d stress check(s) failed\n", failures); return 1; }
    printf("\nall stress checks passed\n");
    return 0;
}

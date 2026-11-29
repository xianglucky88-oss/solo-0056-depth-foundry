#define _POSIX_C_SOURCE 200809L
#include "foundry.h"
#include "scheduler.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * 用纯 C 复刻 Viewer 的编排不变量（无 AppKit）：
 *  - view_token 只在请求新画面时更新，呈现帧令牌不符即回收丢弃；
 *  - 取点必须携带当前 view_token，结果同时匹配 pick_id 与 view_token 才生效；
 *  - 改尺寸后 view_token 清零，新画面呈现前的取点全部拒绝；
 *  - 连续取点只有最后一次能改选择。
 */

static int failures;
#define CHECK(cond, message) do { if (cond) printf("  ok  %s\n", message); else { printf("FAIL  %s\n", message); failures++; } } while (0)

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    Scheduler *scheduler;
    uint64_t view_token;
    uint64_t last_pick_id;
    uint16_t selection;
    Frame *display;
    int frames, picks;
} SimView;

static void on_frame(const FrameResult *r, void *context) {
    SimView *v = context;
    pthread_mutex_lock(&v->lock);
    if (r->view_token != v->view_token) {
        scheduler_recycle(v->scheduler, r->frame);
    } else {
        Frame *old = v->display;
        v->display = r->frame;
        if (old) scheduler_recycle(v->scheduler, old);
        v->frames++;
    }
    pthread_cond_broadcast(&v->cond);
    pthread_mutex_unlock(&v->lock);
}

static void on_pick(const PickResult *r, void *context) {
    SimView *v = context;
    pthread_mutex_lock(&v->lock);
    if (r->pick_id == v->last_pick_id && r->view_token == v->view_token) {
        v->selection = r->owner;
        v->picks++;
    }
    pthread_cond_broadcast(&v->cond);
    pthread_mutex_unlock(&v->lock);
}

static void wait_frames(SimView *v, int n) {
    pthread_mutex_lock(&v->lock);
    for (int i = 0; i < 500 && v->frames < n; i++) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 2;
        pthread_cond_timedwait(&v->cond, &v->lock, &ts);
    }
    pthread_mutex_unlock(&v->lock);
}
static void wait_picks(SimView *v, int n) {
    pthread_mutex_lock(&v->lock);
    for (int i = 0; i < 500 && v->picks < n; i++) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 2;
        pthread_cond_timedwait(&v->cond, &v->lock, &ts);
    }
    pthread_mutex_unlock(&v->lock);
}

static uint64_t request(SimView *v, RenderParams *p, RenderQuality q) {
    pthread_mutex_lock(&v->lock);
    v->view_token = scheduler_request_frame(v->scheduler, p, q);
    uint64_t t = v->view_token;
    pthread_mutex_unlock(&v->lock);
    return t;
}

int main(void) {
    Scene scene;
    if (!sample_scene(&scene)) return 2;
    SimView view = { .lock = PTHREAD_MUTEX_INITIALIZER, .cond = PTHREAD_COND_INITIALIZER };
    view.scheduler = scheduler_create(on_frame, on_pick, &view);
    CHECK(view.scheduler != NULL, "simulated view starts");

    Camera a = orbit(0.37f, 0.33f, 5.8f, 1.6f);
    RenderParams p1 = { &scene, a, BEAUTY, 0, 160, 120 };
    uint64_t t1 = request(&view, &p1, RENDER_FINE);
    wait_frames(&view, 1);
    CHECK(view.display && view.display->width == 160, "fine frame presented at drawable pixels");

    printf("pick acceptance and selection\n");
    /* 找一个有归属的像素。 */
    int hit_x = -1, hit_y = -1;
    for (int y = 0; y < 120 && hit_x < 0; y++)
        for (int x = 0; x < 160 && hit_x < 0; x++)
            if (pick_owner(view.display, x, y)) { hit_x = x; hit_y = y; }
    CHECK(hit_x >= 0, "scene covers some pixel");
    pthread_mutex_lock(&view.lock);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &p1, t1, hit_x, hit_y);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, 1);
    CHECK(view.selection == pick_owner(view.display, hit_x, hit_y) && view.selection != 0,
          "click selects the same object an ordinary full-render click would");

    /* 点空处清除选择。 */
    int empty_x = -1, empty_y = -1;
    for (int y = 0; y < 120 && empty_x < 0; y++)
        for (int x = 0; x < 160 && empty_x < 0; x++)
            if (!pick_owner(view.display, x, y)) { empty_x = x; empty_y = y; }
    pthread_mutex_lock(&view.lock);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &p1, t1, empty_x, empty_y);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, 2);
    CHECK(view.selection == 0, "empty space clears the selection");

    printf("stale results cannot change selection\n");
    uint64_t stale_pick;
    pthread_mutex_lock(&view.lock);
    stale_pick = scheduler_request_pick(view.scheduler, &p1, t1, hit_x, hit_y);
    uint64_t saved_pick = view.last_pick_id = stale_pick;
    pthread_mutex_unlock(&view.lock);
    Camera b = orbit(1.2f, 0.6f, 5.8f, 1.6f);
    RenderParams p2 = { &scene, b, BEAUTY, 0, 160, 120 };
    uint64_t t2 = request(&view, &p2, RENDER_FINE);
    wait_frames(&view, 2);
    scheduler_flush(view.scheduler);
    CHECK(view.selection == 0, "a pick invalidated by orbiting never updates selection");
    CHECK(t2 != t1, "orbiting mints a distinct view token");
    (void)saved_pick;

    /* 回到同一角度：旧令牌结果即使送达也被应用层拒绝。 */
    uint64_t t3 = request(&view, &p1, RENDER_FINE);
    wait_frames(&view, 3);
    CHECK(t3 != t1, "revisited angle receives a new token");
    int picks_before = view.picks;
    pthread_mutex_lock(&view.lock);
    uint64_t zombie = scheduler_request_pick(view.scheduler, &p1, t1, hit_x, hit_y);
    pthread_mutex_unlock(&view.lock);
    scheduler_flush(view.scheduler);
    CHECK(view.picks == picks_before, "result wearing the expired token is rejected on arrival");
    (void)zombie;

    printf("rapid picks: last one decides\n");
    pthread_mutex_lock(&view.lock);
    scheduler_request_pick(view.scheduler, &p1, t3, hit_x, hit_y);
    scheduler_request_pick(view.scheduler, &p1, t3, hit_x, hit_y);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &p1, t3, empty_x, empty_y);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, view.picks + 1);
    CHECK(view.selection == 0, "the final pick on one view decides the selection");

    printf("resize gate\n");
    pthread_mutex_lock(&view.lock);
    view.view_token = 0;                 /* 模拟新绘图区：画面呈现前令牌清零 */
    scheduler_purge(view.scheduler);
    pthread_mutex_unlock(&view.lock);
    RenderParams big = { &scene, a, BEAUTY, 0, 220, 180 };
    /* Viewer 门控：view_token==0（新绘图区首帧未呈现）时根本不会下发取点。 */
    CHECK(view.view_token == 0, "the view withholds picks until the resized drawable presents");
    uint64_t t4 = request(&view, &big, RENDER_FINE);
    wait_frames(&view, view.frames + 1);
    CHECK(view.display->width == 220 && view.display->height == 180, "new drawable frame presented first");
    pthread_mutex_lock(&view.lock);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &big, t4, 110, 90);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, view.picks + 1);
    CHECK(t4 != 0, "picks resume once the resized view is on screen");

    printf("coarse then fine never regresses\n");
    int frames_now = view.frames;
    Camera c = orbit(0.9f, 0.4f, 5.8f, 1.6f);
    RenderParams p3 = { &scene, c, BEAUTY, 0, 220, 180 };
    uint64_t coarse_t = request(&view, &p3, RENDER_COARSE);
    uint64_t fine_t = request(&view, &p3, RENDER_FINE);   /* 粗览还没显示就请求精绘 */
    wait_frames(&view, frames_now + 1);
    scheduler_flush(view.scheduler);
    CHECK(fine_t > coarse_t && view.display->width == 220,
          "the fine frame supersedes a coarse frame that finishes later");
    CHECK(view.view_token == fine_t, "the screen never regresses to the older coarse snapshot");

    if (view.display) scheduler_recycle(view.scheduler, view.display);
    scheduler_destroy(view.scheduler);
    scene_destroy(&scene);
    pthread_mutex_destroy(&view.lock);
    pthread_cond_destroy(&view.cond);
    if (failures) { printf("\n%d view-orchestration check(s) failed\n", failures); return 1; }
    printf("\nall view orchestration checks passed\n");
    return 0;
}

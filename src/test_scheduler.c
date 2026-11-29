#define _POSIX_C_SOURCE 200809L
#include "foundry.h"
#include "scheduler.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond, message) do { \
    if (cond) { printf("  ok  %s\n", message); } \
    else { printf("FAIL  %s\n", message); failures++; } \
} while (0)

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    Scheduler *scheduler;
    FrameResult last_frame;
    PickResult last_pick;
    int frames, picks;
    int frame_tokens[64], pick_ids[64];
} Probe;

static void on_frame(const FrameResult *r, void *context) {
    Probe *p = context;
    pthread_mutex_lock(&p->lock);
    if (p->last_frame.frame) scheduler_recycle(p->scheduler, p->last_frame.frame);
    p->last_frame = *r;
    if (p->frames < 64) p->frame_tokens[p->frames] = (int)r->view_token;
    p->frames++;
    pthread_cond_broadcast(&p->cond);
    pthread_mutex_unlock(&p->lock);
}

static void on_pick(const PickResult *r, void *context) {
    Probe *p = context;
    pthread_mutex_lock(&p->lock);
    p->last_pick = *r;
    if (p->picks < 64) p->pick_ids[p->picks] = (int)r->pick_id;
    p->picks++;
    pthread_cond_broadcast(&p->cond);
    pthread_mutex_unlock(&p->lock);
}

static Probe *probe_new(void) {
    Probe *p = calloc(1, sizeof(*p));
    pthread_mutex_init(&p->lock, NULL);
    pthread_cond_init(&p->cond, NULL);
    return p;
}

static void wait_frames(Probe *p, int count) {
    pthread_mutex_lock(&p->lock);
    for (int i = 0; i < 500 && p->frames < count; i++) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += 2;
        pthread_cond_timedwait(&p->cond, &p->lock, &ts);
    }
    pthread_mutex_unlock(&p->lock);
}

static void wait_picks(Probe *p, int count) {
    pthread_mutex_lock(&p->lock);
    for (int i = 0; i < 500 && p->picks < count; i++) {
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += 2;
        pthread_cond_timedwait(&p->cond, &p->lock, &ts);
    }
    pthread_mutex_unlock(&p->lock);
}

static RenderParams params_for(Scene *scene, Camera camera, Mode mode, int w, int h) {
    RenderParams p = { scene, camera, mode, 0, w, h };
    return p;
}

static void test_coarse_size(void) {
    int w, h;
    coarse_size(800, 600, &w, &h);
    CHECK(w == 400 && h == 300, "coarse halves each axis");
    coarse_size(761, 481, &w, &h);
    CHECK(w == 380 && h == 240, "coarse floors odd dimensions");
    coarse_size(1, 1, &w, &h);
    CHECK(w == 1 && h == 1, "coarse never drops below one pixel");
    coarse_size(3, 5, &w, &h);
    CHECK(w == 1 && h == 2, "coarse minimum clamp per axis");
}

int main(void) {
    printf("coarse sizing\n");
    test_coarse_size();

    Scene scene;
    if (!sample_scene(&scene)) { printf("scene setup failed\n"); return 2; }

    Probe *probe = probe_new();
    Scheduler *s = scheduler_create(on_frame, on_pick, probe);
    CHECK(s != NULL, "scheduler starts");
    probe->scheduler = s;

    Camera camera = orbit(0.37f, 0.33f, 5.8f, 1.6f);
    RenderParams fine = params_for(&scene, camera, BEAUTY, 240, 160);
    int cw, ch;
    coarse_size(fine.width, fine.height, &cw, &ch);

    printf("frame pipeline\n");
    uint64_t token1 = scheduler_request_frame(s, &fine, RENDER_FINE);
    wait_frames(probe, 1);
    CHECK(probe->frames == 1, "first fine frame arrives");
    CHECK(probe->last_frame.view_token == token1, "frame carries its view token");
    CHECK(probe->last_frame.width == 240 && probe->last_frame.height == 160, "fine frame uses full drawable pixels");
    CHECK(probe->last_frame.quality == RENDER_FINE, "fine quality reported");

    RenderParams coarse = fine;
    uint64_t token2 = scheduler_request_frame(s, &coarse, RENDER_COARSE);
    wait_frames(probe, 2);
    CHECK(probe->last_frame.view_token == token2 && token2 != token1, "coarse frame gets a fresh token");
    CHECK(probe->last_frame.width == cw && probe->last_frame.height == ch, "coarse frame at half resolution");
    CHECK(cw <= fine.width / 2 && ch <= fine.height / 2, "coarse samples no more than half per axis");

    printf("pick correctness against a full render\n");
    /* 参照：用同一视角和完整像素尺寸同步渲染，逐像素对比调度器取点。 */
    Frame reference;
    if (!frame_init(&reference, fine.width, fine.height)) { printf("reference alloc failed\n"); return 2; }
    render(&reference, &scene, camera, BEAUTY, 0);

    scheduler_flush(s);
    uint64_t pick_token = probe->last_frame.view_token;
    RenderParams pick_params = fine;
    int mismatch = -1;
    for (int y = 0; y < fine.height; y += 7)
        for (int x = 0; x < fine.width; x += 7) {
            int before = probe->picks;
            uint64_t id = scheduler_request_pick(s, &pick_params, pick_token, x, y);
            if (!id) { mismatch = 1000000 + x; break; }
            wait_picks(probe, before + 1);
            uint16_t expected = pick_owner(&reference, x, y);
            if (probe->last_pick.owner != expected || probe->last_pick.view_token != pick_token) {
                mismatch = y * fine.width + x; break;
            }
        }
    CHECK(mismatch < 0, "every pick matches a full-render ordinary click at that pixel");

    /* 越界点不生成取点，点到归属为 0 的空处返回空选择。 */
    CHECK(scheduler_request_pick(s, &pick_params, pick_token, fine.width, 1) == 0, "out-of-bounds pick rejected");
    int empties = 0;
    for (int y = 0; y < fine.height && !empties; y++)
        for (int x = 0; x < fine.width && !empties; x++)
            if (pick_owner(&reference, x, y) == 0) {
                int before = probe->picks;
                scheduler_request_pick(s, &pick_params, pick_token, x, y);
                wait_picks(probe, before + 1);
                if (probe->last_pick.owner == 0) empties = 1;
            }
    CHECK(empties, "empty pixels return owner zero so selection clears");

    printf("stale pick guards\n");
    scheduler_flush(s);
    uint64_t old_token = pick_token;
    RenderParams old_params = pick_params;
    int before = probe->picks;
    uint64_t stale_id = scheduler_request_pick(s, &old_params, old_token, 120, 80);
    CHECK(stale_id != 0, "pick accepted while view unchanged");
    /* 视角改变：迟到的旧取点必须被新画面请求作废，不产生任何回调。 */
    Camera other = orbit(1.1f, 0.7f, 5.8f, 1.6f);
    RenderParams moved = params_for(&scene, other, BEAUTY, 240, 160);
    uint64_t moved_token = scheduler_request_frame(s, &moved, RENDER_FINE);
    wait_frames(probe, probe->frames + 1);
    scheduler_flush(s);
    bool stale_delivered = false;
    for (int i = before; i < probe->picks; i++) if (probe->pick_ids[i] == (int)stale_id) stale_delivered = true;
    CHECK(!stale_delivered, "a pick superseded by a view change never delivers");

    /* 即使回到完全相同的角度，旧 token 也不会复活：调度器仍会渲染，但应用层
       比对结果令牌与当前令牌后拒绝接受（由 last_pick/view_token 配对保证）。 */
    uint64_t return_token = scheduler_request_frame(s, &fine, RENDER_FINE);
    wait_frames(probe, probe->frames + 1);
    CHECK(return_token != old_token && return_token != moved_token, "returning to the same angle mints a new token");
    before = probe->picks;
    uint64_t zombie = scheduler_request_pick(s, &fine, old_token, 120, 80);
    wait_picks(probe, before + 1);
    CHECK(zombie != 0 && probe->last_pick.view_token == old_token,
          "the stale result keeps its expired token so the view layer can reject it");
    CHECK(probe->last_pick.view_token != return_token,
          "an expired token is never replayed under the current view's token");

    printf("last pick wins on one unchanged view\n");
    scheduler_flush(s);
    uint64_t live_token = probe->last_frame.view_token;
    before = probe->picks;
    uint64_t id_a = scheduler_request_pick(s, &fine, live_token, 10, 10);
    uint64_t id_b = scheduler_request_pick(s, &fine, live_token, 120, 80);
    uint64_t id_c = scheduler_request_pick(s, &fine, live_token, 200, 140);
    wait_picks(probe, before + 1);
    CHECK(probe->picks == before + 1, "three rapid picks collapse to one answer");
    CHECK(probe->last_pick.pick_id == id_c && id_c > id_b && id_b > id_a, "the final pick decides the result");
    CHECK(probe->last_pick.x == 200 && probe->last_pick.y == 140, "winning pick keeps its own pixel");

    printf("mode and geometry changes invalidate\n");
    scheduler_flush(s);
    RenderParams depth = fine; depth.mode = DEPTH;
    uint64_t depth_token = scheduler_request_frame(s, &depth, RENDER_FINE);
    wait_frames(probe, probe->frames + 1);
    before = probe->picks;
    uint64_t mode_pick = scheduler_request_pick(s, &depth, depth_token, 120, 80);
    RenderParams normal = fine; normal.mode = NORMAL;
    scheduler_request_frame(s, &normal, RENDER_FINE);
    wait_frames(probe, probe->frames + 1);
    scheduler_flush(s);
    bool mode_stale = true;
    for (int i = before; i < probe->picks; i++) if (probe->pick_ids[i] == (int)mode_pick) mode_stale = false;
    CHECK(mode_stale, "switching display mode voids an in-flight pick");

    /* 改尺寸：新绘图区画面显示之前不接受取点（应用层门控），并且旧任务被 purge。 */
    scheduler_purge(s);
    scheduler_flush(s);
    before = probe->picks;
    int frames_before = probe->frames;
    RenderParams resized = params_for(&scene, camera, BEAUTY, 320, 200);
    uint64_t resize_token = scheduler_request_frame(s, &resized, RENDER_FINE);
    wait_frames(probe, frames_before + 1);
    CHECK(probe->last_frame.view_token == resize_token && probe->last_frame.width == 320,
          "the new drawable must present before a pick is accepted");
    uint64_t good_pick = scheduler_request_pick(s, &resized, resize_token, 160, 100);
    wait_picks(probe, before + 1);
    CHECK(good_pick && probe->last_pick.view_token == resize_token, "a pick after resize uses the new drawable token");

    printf("recycling and churn\n");
    /* 反复转动/松手，制造大量粗览与精绘；回收的帧缓冲不能让画面尺寸错乱。 */
    for (int i = 0; i < 40; i++) {
        Camera c = orbit(0.2f + i * 0.05f, 0.2f + (i % 5) * 0.1f, 5.8f, 1.6f);
        RenderParams rp = params_for(&scene, c, i % 3 ? BEAUTY : NORMAL, 240, 160);
        scheduler_request_frame(s, &rp, i % 2 ? RENDER_COARSE : RENDER_FINE);
    }
    scheduler_flush(s);
    CHECK(probe->last_frame.width > 0 && probe->last_frame.height > 0 && probe->last_frame.frame != NULL,
          "heavy churn still yields a presentable frame");

    frame_destroy(&reference);
    if (probe->last_frame.frame) scheduler_recycle(s, probe->last_frame.frame);
    probe->last_frame.frame = NULL;
    scheduler_destroy(s);
    scene_destroy(&scene);
    pthread_mutex_destroy(&probe->lock);
    pthread_cond_destroy(&probe->cond);
    free(probe);

    if (failures) { printf("\n%d check(s) failed\n", failures); return 1; }
    printf("\nall scheduler checks passed\n");
    return 0;
}

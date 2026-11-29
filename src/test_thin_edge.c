#define _POSIX_C_SOURCE 200809L
#include "foundry.h"
#include "scheduler.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * 薄边规则：构造一个在完整绘图区只覆盖很少像素中心的薄片，放在一块背板前方。
 * 粗览（半分辨率）可能完全看不见薄片（被背板占据），但取点按完整绘图区像素
 * 渲染，薄片只盖住一个精细像素中心的位置也必须选中薄片。
 */

static int failures;
#define CHECK(cond, message) do { if (cond) printf("  ok  %s\n", message); else { printf("FAIL  %s\n", message); failures++; } } while (0)

static void push_quad(Mesh *mesh, Vec a, Vec b, Vec c, Vec d) {
    /* 绕序使面法向朝向 -z（相机一侧，相机在原点沿 +z 观察）。 */
    mesh_push(mesh, (Triangle){{a,c,b}});
    mesh_push(mesh, (Triangle){{a,d,c}});
}

/* 面向相机、位于 z 处的竖直薄板，宽 w 高 h，水平偏移 ox。 */
static void thin_plate(Mesh *mesh, float w, float h, float z, float ox) {
    float x = ox, y = h * .5f;
    push_quad(mesh, (Vec){x-w*.5f,-y,z}, (Vec){x+w*.5f,-y,z},
                    (Vec){x+w*.5f,y,z},  (Vec){x-w*.5f,y,z});
}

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
    if (r->view_token != v->view_token) scheduler_recycle(v->scheduler, r->frame);
    else {
        Frame *old = v->display; v->display = r->frame;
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
        v->selection = r->owner; v->picks++;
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

int main(void) {
    Scene scene = {0};
    const int W = 200, H = 200;
    /* 相机在原点沿 +z 看向两块板，与 orbit() 的视空间约定一致（视空间 z 为正）。 */
    Camera camera = {
        .eye=(Vec){0,0,0}, .right=(Vec){1,0,0}, .up=(Vec){0,1,0},
        .forward=(Vec){0,0,1}, .near=.2f, .zoom=1.6f
    };

    /* 背板（物体 1）与前方薄片（物体 2），均面向相机。 */
    Object *back = &scene.objects[0];
    back->scale = 1; back->color = (Color){60,90,140}; back->name = "Back plate";
    thin_plate(&back->mesh, 4.0f, 4.0f, 8.0f, 0.0f);

    Object *thin = &scene.objects[1];
    thin->scale = 1; thin->color = (Color){230,120,80}; thin->name = "Thin edge";
    /* 把薄片中心对准像素 (90,100) 的中心，宽高都只占 0.4 个像素，故它只盖住
       那一个精细像素中心；粗览里该位置被后面的背板占住。
       project: screen = W/2 + p * (H/2 * zoom / z)，据此反解世界坐标与像素世界宽度。 */
    const float thin_z = 7.0f;
    float world_per_pixel_at = thin_z / (H * .5f * camera.zoom);
    float thin_world_x = (90.5f - W * .5f) * world_per_pixel_at;
    float thin_world_y = (H * .5f - 100.5f) * world_per_pixel_at; /* flipped screen y */
    thin_plate(&thin->mesh, 0.4f * world_per_pixel_at, 0.4f * world_per_pixel_at,
               thin_z, thin_world_x);
    /* thin_plate 以 y=0 为竖直中心，这里整体抬到目标像素对应的世界高度。 */
    for (size_t i = 0; i < thin->mesh.count; i++)
        for (int k = 0; k < 3; k++) thin->mesh.faces[i].v[k].y += thin_world_y;
    scene.count = 2;

    RenderParams fine_params = { &scene, camera, BEAUTY, 0, W, H };

    /* 完整渲染参照。 */
    Frame reference;
    if (!frame_init(&reference, W, H)) return 2;
    render(&reference, &scene, camera, BEAUTY, 0);

    int thin_pixels = 0, back_pixels = 0, thin_x = -1, thin_y = -1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        uint16_t owner = pick_owner(&reference, x, y);
        if (owner == 2) { thin_pixels++; thin_x = x; thin_y = y; }
        if (owner == 1) back_pixels++;
    }
    printf("fine render ownership: thin=%d px, back=%d px\n", thin_pixels, back_pixels);
    CHECK(thin_pixels == 1, "the thin edge covers exactly one fine pixel center");
    CHECK(thin_x == 90 && thin_y == 100, "that single fine pixel is the intended edge center");

    /* 粗览渲染：确认该位置在半分辨率画面里不是薄片（被背板占住或消失）。 */
    int cw, ch; coarse_size(W, H, &cw, &ch);
    Frame coarse;
    if (!frame_init(&coarse, cw, ch)) return 2;
    render(&coarse, &scene, camera, BEAUTY, 0);
    int cx = thin_x * cw / W, cy = thin_y * ch / H;
    uint16_t coarse_owner = pick_owner(&coarse, cx, cy);
    printf("coarse owner at mapped pixel (%d,%d) = %u\n", cx, cy, coarse_owner);
    CHECK(coarse_owner != 2, "the thin edge is lost or occluded in the half-resolution preview");

    /* 经调度器取点：结果必须等于完整渲染普通单击的归属，即薄片。 */
    SimView view = { .lock = PTHREAD_MUTEX_INITIALIZER, .cond = PTHREAD_COND_INITIALIZER };
    view.scheduler = scheduler_create(on_frame, on_pick, &view);
    pthread_mutex_lock(&view.lock);
    view.view_token = scheduler_request_frame(view.scheduler, &fine_params, RENDER_FINE);
    uint64_t token = view.view_token;
    pthread_mutex_unlock(&view.lock);
    wait_frames(&view, 1);

    pthread_mutex_lock(&view.lock);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &fine_params, token, thin_x, thin_y);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, 1);
    CHECK(view.selection == 2, "picking the thin edge selects the thin object, not the back plate behind it");
    CHECK(view.selection == pick_owner(&reference, thin_x, thin_y),
          "async pick equals an ordinary click on the full-resolution render");

    /* 薄片旁边的背板像素仍选背板。 */
    int back_x = thin_x + 6; if (back_x >= W) back_x = thin_x - 6;
    pthread_mutex_lock(&view.lock);
    view.last_pick_id = scheduler_request_pick(view.scheduler, &fine_params, token, back_x, thin_y);
    pthread_mutex_unlock(&view.lock);
    wait_picks(&view, 2);
    CHECK(view.selection == pick_owner(&reference, back_x, thin_y) && view.selection == 1,
          "adjacent back-plate pixels still select the back plate");

    if (view.display) scheduler_recycle(view.scheduler, view.display);
    scheduler_destroy(view.scheduler);
    frame_destroy(&reference);
    frame_destroy(&coarse);
    scene_destroy(&scene);
    pthread_mutex_destroy(&view.lock);
    pthread_cond_destroy(&view.cond);
    if (failures) { printf("\n%d thin-edge check(s) failed\n", failures); return 1; }
    printf("\nall thin-edge checks passed\n");
    return 0;
}

#ifndef SCHEDULER_H
#define SCHEDULER_H
#include "foundry.h"
#include <stdatomic.h>

/*
 * 异步渲染调度器。
 *
 * 一个工作线程串行处理两类请求：
 *   1. 画面请求（COARSE 拖动粗览 / FINE 松手精绘），单槽位，最新请求永远胜出；
 *   2. 取点请求，按完整绘图区像素渲染后读取归属像素。
 *
 * 每个视角快照拥有单调递增的 view_token：视角、显示模式、场景或绘图区像素
 * 尺寸任一变化都会产生新 token；即使回到完全相同的角度，token 也不复用。
 * 取点结果同时校验 view_token 与每次取点独立的 pick 序号，迟到的旧结果
 * 永远不能改动当前选择。
 */

typedef enum { RENDER_COARSE, RENDER_FINE } RenderQuality;

typedef struct {
    const Scene *scene;
    Camera camera;
    Mode mode;
    uint16_t selected;
    int width, height;          /* 绘图区实际像素尺寸 */
} RenderParams;

typedef struct {
    uint64_t view_token;
    RenderQuality quality;
    int width, height;
    Frame *frame;               /* 所有权随结果移交调用方，frame_free 释放 */
} FrameResult;

typedef struct {
    uint64_t pick_id;
    uint64_t view_token;
    int x, y;                   /* 完整绘图区像素坐标 */
    uint16_t owner;             /* 0 表示点到空处 */
} PickResult;

typedef void (*FrameCallback)(const FrameResult *result, void *context);
typedef void (*PickCallback)(const PickResult *result, void *context);

typedef struct Scheduler Scheduler;

/* 计算粗览尺寸：每轴取样数最多为实际像素数的一半（至少 1 像素）。 */
void coarse_size(int fine_width, int fine_height, int *coarse_width, int *coarse_height);

Scheduler *scheduler_create(FrameCallback frame_callback, PickCallback pick_callback, void *context);
void scheduler_destroy(Scheduler *scheduler);

/*
 * 请求一帧画面。返回该视角快照的 view_token（也是结果帧携带的令牌）。
 * 更晚的画面请求会使排队中的取点以及仍在渲染中的旧任务失效。
 */
uint64_t scheduler_request_frame(Scheduler *scheduler, const RenderParams *params, RenderQuality quality);

/*
 * 请求一次取点。在 view_token 标识的视角快照上按完整绘图区像素渲染后读取
 * 归属；同一视角连续取点时 pick_id 单调递增，只有最后一次的结果会被接受。
 * 返回本次取点的 pick_id；0 表示参数非法。
 */
uint64_t scheduler_request_pick(Scheduler *scheduler, const RenderParams *params,
                                uint64_t view_token, int x, int y);

/* 丢弃所有排队中和进行中的请求（改尺寸/改场景前使用），不触发任何回调。 */
void scheduler_purge(Scheduler *scheduler);

/* 等待工作线程空闲：无排队请求且没有进行中的渲染（安全修改场景前使用）。 */
void scheduler_flush(Scheduler *scheduler);

/* 主线程把被替换下来的显示帧还给调度器缓冲池。 */
void scheduler_recycle(Scheduler *scheduler, Frame *frame);

#endif

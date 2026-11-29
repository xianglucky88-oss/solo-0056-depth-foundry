#ifndef RENDER_CANCEL_H
#define RENDER_CANCEL_H
#include "foundry.h"
#include <stdatomic.h>

/* 调度器内部使用的协作取消句柄：active 为进行中任务的纪元，generation 为最新纪元。
   两者都用 64 位，与调度器单调递增的纪元同宽，避免整型截断。 */
struct RenderCancel {
    atomic_llong generation;
    atomic_llong active;
};

#endif

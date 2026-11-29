# Depth Foundry · CPU 网格渲染器

在 macOS 浏览三角网格的光照、深度和法线成像，点选可见网格并导出画面。三角处理、覆盖、深度与拾取由 CPU 完成。

## 启动

```sh
make
open build/DepthFoundry.app
```

需要 macOS、Apple Clang 与 Command Line Tools。应用在本机处理网格。

## 操作

打开应用显示三个示例物体。拖拽环绕、滚轮远近、单击拾取表面。切换 Lit、Depth 和 Normals 比对输出。可加装三角化 OBJ，并将当前画面导出成 PNG 或 PPM。

选中物体后勾选 **Edge inspect** 开启边缘检查，拖动 **Crease** 滑杆调节折边角度阈值（1°–120°，默认 30°）：

- 红色：断开/边界边（单面引用；坐标重合但源位置不同的接缝按两条断开边处理）。
- 青色：折边（相邻两面法向夹角严格超过阈值；共面内部对角线不点亮）。
- 品红：三张或更多面共用的非流形边。

检查线只画在当前可见表面上，被其它物体遮住的边段、背面以及被近面切掉的部分都会按深度剔除；点选仍命中表面，保存 PNG/PPM 时检查线随画面导出。

## 构建与检查

```sh
make        # 构建 macOS App（需 Apple Clang 与 Command Line Tools）
make check  # 纯 C17 核心的边缘检查逻辑测试（不依赖 Cocoa，可用其它 C 编译器）
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

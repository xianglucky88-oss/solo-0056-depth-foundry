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

## 表面测量模式

工具栏点 **Measure** 进入测量，再在可见表面点两个位置：

- 拾取用世界空间射线-三角形求交，落点是面上的真实交点；三角形被近裁剪切掉一部分时，剩余可见部分仍可点中。
- 测地线用热方法（Crane–Weischedel–Ward 2013）在三角曲面上求最短路：稀疏余切拉普拉斯经共轭梯度求解，路径沿各面 `-grad phi` 精确下降、跨半边续接，因此斜穿若干面比沿网格边更短。
- 拓扑只按源网格的顶点索引建立。坐标重合但索引不共享的未焊接缝不会被接通；两点分属不同物体、不同连通片或被开口隔开时明确提示无路径。
- 报出按场景单位计量的路径长度，并画出两个落点与贴地最短路线；转动或缩放相机后结果保持不变，标记与路线做深度测试，被遮挡或裁掉的部分自动隐藏。点背景或另一物体不会覆盖已取的点，Clear 可清除重测，退出 Measure 恢复普通点选。

## 构建与检查

```sh
make
```

核心算法的对照测试（解析测地线、未焊接缝隔离、开口绕行、近裁剪拾取、射线落点）在 `tests/`，仅依赖 gcc，可在无 macOS 工具链时用 C17 直接编译运行：

```sh
gcc -std=c17 -Wall -Wextra -O2 -Isrc tests/test_geodesic.c src/*.c -lm -o build/geodesic_tests
./build/geodesic_tests
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

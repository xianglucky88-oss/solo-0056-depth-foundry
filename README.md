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

选中一个零件后点 **Turntable proof** 开启转台校样：在校样对话框里选择输出宽高（不超过 4096）和一圈的帧数。校样窗口只显示该零件，保留它在场景里的形状与朝向，从当前视角沿同一方向等角度转一整圈（不重复存起始帧），可逐帧、拖动或循环播放检查。相机围绕零件包围盒中心转动，透视与主视图一致、距离固定；每条画边留白十分之一，所有顶点始终在近平面或更远，相邻帧之间也成立，且距离只比最短可行距离远 5%。确认后选择目录导出一整套 PNG：全部写完才出现交付目录，中途取消或失败会保留此前的交付目录，可再次导出。

## 构建与检查

```sh
make
```

核心转台几何可用本机 C 工具链离线检查（不依赖 AppKit）：

```sh
gcc -std=c17 -O2 -Wall -Wextra -Werror -Isrc src/*.c tests/turntable_test.c -lm -o /tmp/turntable_test && /tmp/turntable_test
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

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

PNG 导出会先询问整图宽高（例如 12000 × 8000），勾选区域后还可填该整图中的左上角像素坐标与矩形宽高，只导出完全落在图内的那一块。导出沿用当前相机、显示模式和选中物件，按整图尺寸重算画面；区域图与整图同位置逐像素一致，选中线不会因裁框而增画，跨裁框拼回也连续。整图和区域图都是一张普通 PNG，导出内存占用不随整图像素数增长。

## 构建与检查

```sh
make
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

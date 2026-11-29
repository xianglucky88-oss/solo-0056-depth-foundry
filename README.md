# Depth Foundry · CPU 网格渲染器

在 macOS 浏览三角网格的光照、深度和法线成像，点选可见网格并导出画面。三角处理、覆盖、深度、半透明叠层与拾取由 CPU 完成。

## 启动

```sh
make
open build/DepthFoundry.app
```

需要 macOS、Apple Clang 与 Command Line Tools。应用在本机处理网格。

## 操作

打开应用显示一个不透明内件和两层半透明外壳，外加舞台地面。拖拽环绕、滚轮远近。Lit 模式下：

- 单击：选中最靠前、不透明度达到 50% 的物件；不足一半的薄外壳被跳过，没有合格物件则清空选择。
- Shift-单击或右键：穿透选择，按从近到远轮流选到该像素仍可见的不同物件（薄外壳也能选到），同一物件的多张面只出现一次。
- 选中物件后，拖动工具栏的 “Selected object opacity” 滑块单独调整它的不透明度（0–100%）；设为 0 时完全不染色、不挡选。

切换 Lit、Depth 和 Normals 比对输出。Depth/Normals 仍按最近几何表面检查网格，不受不透明度影响。可加装三角化 OBJ，并将当前画面导出成 PNG 或 PPM，导出内容与当前叠色一致。

## 构建与检查

```sh
make
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

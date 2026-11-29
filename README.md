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

先单击选中一个三角网格，再点 **Overlap check** 进入重面检查：状态栏给出该网格共面正面积重叠的并集总面积（OBJ 坐标单位的平方，三张面盖在一起只计一次），画面用品红标记重叠区域、白色标记其边界。单击标记可列出该落点参与重叠的源面编号（按 OBJ 文件 f 行次序，从 1 开始；绕序相反而被背面剔除的面也会列出）。转动或拉近时总面积不变，点到无标记处清空列表，再点一次按钮退出并恢复普通显示与点选。

## 构建与检查

```sh
make
make test   # 仅 C 核心的几何与画面规则测试，可在无 Cocoa 的环境用 gcc 运行
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

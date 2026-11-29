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

以 `inspect_` 开头的 `g` 组标记装配检查面。单击检查面会记录落点；点背景或普通面不会清除记录。用 “Import revision” 换掉该物件后，落点按同名检查面和原来的面积比例跟随新网格；“Find checkpoint” 会在 90 度以内找回能看到落点的角度。重置相机会清除记录。

## 构建与检查

```sh
make
make test
```

`make test` 在装有 C 编译器的环境运行无窗口的检查点测试。主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

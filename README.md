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

勾选「投影检查」后，Lit 画面按世界空间遮挡光线显示直射光与阴影，再用四个方向按钮转动来光方向：无遮挡处随新方向更新直射亮度，被遮处保留环境底光。OBJ 中可用 `usemtl shadow_open` 让该行起的三角面只透光不投影，直到下一条 `usemtl` 切换；这些面在相机里仍是不透明、可点选的普通表面。导入后数据驻留内存，源文件移走也能反复检查。

## 构建与检查

```sh
make
make test
```

`make test` 构建并运行核心 C 的阴影与解析回归测试（无需 AppKit）。主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

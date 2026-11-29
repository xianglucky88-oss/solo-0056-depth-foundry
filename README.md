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

勾选 Section 启用剖切：用 Position 沿法向平移切面，Yaw/Pitch 调整朝向，Flip cut side 切换切除的一侧。切面固定在场景中，环绕或拉近只改变观察角度。单击可见截面会选中生成它的原物件，状态栏标明命中的是截面（section cut）还是原有外壁（outer wall）；取消勾选即恢复完整网格。

## 构建与检查

```sh
make
make test   # 纯 C 核心的剖切验收测试，无需 Cocoa
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

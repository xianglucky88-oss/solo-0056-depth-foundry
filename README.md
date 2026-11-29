# Depth Foundry · 装配试装与 CPU 网格渲染

在同一装配场景里对齐外壳、斜支架与铭牌，做保形改挂、沿自身轴移动/旋转/单轴缩放，并以连续扫掠碰撞完成整支试装。碰撞、三角覆盖、深度与拾取由 CPU 完成。

## 无头核心与测试（Linux 可运行）

```sh
make
make test
```

`build/assembly_demo` 运行全部断言：保形改挂、局部轴编辑、首次/同时/初始接触、薄挡片防穿透、边与顶点接触、组内接触忽略、光线点选以及相机重置后仍渲染同一装配。

## macOS 应用

```sh
make app
open build/DepthFoundry.app
```

需要 macOS、Apple Clang 与 Command Line Tools。

## 操作

- 单击表面：基于实际几何的光线点选，跟随改挂后的层级。
- X/Y/Z：选择当前编辑轴；g/G 沿轴移动，r/R 绕轴旋转，s/S 单轴缩放，d 解除挂接。
- Attach：把选中件挂到下一次点选的物件下；Detach：挂回场景根。非法改挂（自身或后代）会被拒绝并提示。
- Trial +/-：沿当前轴按带符号距离整支试装，首次接触即停并报告对象；已接触则保留原位。
- 拖拽环绕、滚轮远近；Reset camera 只重置视角，装配结果不变。

## 构建与检查

```sh
make        # 当前平台：Linux 构建无头核心，macOS 用 make app
make test   # 运行装配规则断言
```

主流程和领域约定见 [PROJECT_SPEC.md](PROJECT_SPEC.md)。

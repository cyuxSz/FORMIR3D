<div align="center">

<img src="../../imagenes/portada.svg" alt="FORMIR. Build it. Print it. Film it. Play it." width="100%" />

# FORMIR

**一个模型，用于零件、影片和游戏。**

设计零件，切割、测试，然后保存用于打印。这些功能现在就能在终端中使用。<br />
基于同一个模型的影片、游戏和 AI 功能正在开发中。

<img src="https://img.shields.io/badge/status-in%20development-e5402f?style=flat-square&labelColor=1b1b1d" alt="status: in development" />
<a href="https://github.com/anomalyco/blood"><img src="https://img.shields.io/badge/written%20in-Blood%200.0.28-ffcb2e?style=flat-square&labelColor=1b1b1d" alt="written in Blood 0.0.28" /></a>
<img src="https://img.shields.io/badge/STL%20%2B%203MF-2b6fd6?style=flat-square" alt="STL + 3MF" />

<sub>[English](../../README.md) · [Español](README_es.md) · [Português (Brasil)](README_pt-BR.md) · **简体中文** · [日本語](README_ja.md)</sub>

<a href="#工作原理">工作原理</a> · <a href="#现有功能">现有功能</a> · <a href="#未来方向">未来方向</a> · <a href="#架构">架构</a> · <a href="#试用">试用</a> · <a href="#翻译">翻译</a>

</div>

## 工作原理

<img src="../../imagenes/how-it-works.svg" alt="轮廓变成封闭网格，经过切割和物理测试，保存为 STL 或 3MF" width="100%" />

零件在引擎中经过的每一步都保持为**封闭网格**。如果某个操作无法得到正确结果，它会停止并说明原因，绝不会输出损坏的零件。

物理测试是可选的：切割后可以直接保存文件。

| 文件夹 | 内容 |
|---|---|
| `motor/` | 引擎：形状、切割、螺丝孔、边缘和文件。没有界面 |
| `simulacion/` | 把零件转换为物理场景，仅在模拟时打开 MuJoCo |

## 现有功能

<img src="../../imagenes/cuts.svg" alt="合并、相减和相交" width="100%" />

- **形状。** 方块、圆柱、圆角方块、旋转体，以及由直线、圆弧和孔组成的 2D 轮廓
- **切割。** 零件的合并、相减和相交
- **螺丝孔。** M2、M2.5、M3 和 M4：通孔、沉头、圆柱头、螺母或嵌件
- **边缘。** 直边的倒角和圆角
- **引用。** 经过其他切割后仍能找到同一个面或边；如果已不存在或无法确定，会给出提示
- **文件。** STL 和 3MF，单位为毫米
- **物理。** 使用 MuJoCo 计算下落、碰撞、摩擦和质量，结果为估算值

## 未来方向

<img src="../../imagenes/roadmap.svg" alt="FORMIR 的四个方向：零件现已可用，影片、游戏和 AI 正在开发" width="100%" />

目前此分支中只有**零件**功能。窗口界面、用于游戏的 `.glb` 文件、带移动镜头的拍摄以及 Godot 桥接，正在[开放的 pull request](https://github.com/cyuxSz/FORMIR3D/pulls) 中开发。能处理同一项目的 AI 工具也在开发中。

各模块单独安装，让应用保持小巧。

## 架构

<img src="../../imagenes/architecture.svg" alt="你和 AI 使用相同的命令，通过通用操作修改同一个项目，做好的内容保存在你的文件夹中" width="100%" />

你和 AI 用**相同的命令**处理同一个项目。FORMIR 提供通用操作：建模、雕刻、上色、打光、动画和声音。它没有专门针对某个物体、材质或风格的模块。这些由你创作，保存在**你自己的文件夹**里，以便再次使用。

<img src="../../imagenes/reuse.svg" alt="一句话变成命令，命令变成模型，经过检查和修正后保存到你的文件夹" width="100%" />

AI 会用照片和实际尺寸检查自己的工作，然后修正并重复。满意后，你可以保存结果，并放进另一个项目。

这部分仍在开发，尚未进入此分支。开发版本已能从终端保存简单零件；接下来要让 AI 也能保存，并支持保存纹理。

## 试用

目前还没有安装程序，需要自行编译。在 Windows 上请使用 Git Bash。你需要 LLVM；`preparar.sh` 会下载并校验 [Blood 0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28)。

```sh
git clone https://github.com/cyuxSz/FORMIR3D && cd FORMIR3D
./preparar.sh                 # 将 Blood 下载到 ./blood
./construir.sh revisar        # 检查代码
./construir.sh probar         # 运行引擎测试
./construir.sh compilar       # 生成 ./salida/motor
./salida/motor 13 placa.3mf   # 保存一个示例零件（1 到 17）
```

物理测试需要 MuJoCo 4.2.0。请从[官方下载页](https://github.com/google-deepmind/mujoco/releases)获取 `mujoco.dll`，复制到 `simulacion/terceros/`，然后运行 `./construir.sh fisica`。

## 限制

- 倒角和圆角不支持曲线边
- 热熔嵌件的尺寸因厂家而异，打印前请先核对
- 零件尚未经过实际打印测试

## 翻译

作者使用英语和西班牙语写作。本文由 **AI 助手 Claude 翻译**，尚未经母语者校对。

如果有不自然的地方，非常欢迎提交 pull request。[如何贡献](../../CONTRIBUIR.md)（西班牙语）。

## 许可证

免费使用，源代码公开可见。你创作的内容归你所有，可以出售。引擎代码不得复制到其他程序中，也不得再分发。详见 [LICENCIAS.md](../../LICENCIAS.md)，第三方代码见 [AVISOS.md](../../AVISOS.md)（均为西班牙语）。

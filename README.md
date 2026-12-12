# Rx-PS 2.0.0

**Windows x64 离线图像编辑器**　·　中文界面　·　解压即用

把一张相机原片调成两份成品。保留一份可改曝光和蒙版的 RXP 工程，再按用途输出透明 PNG、浮点 TIFF 或印刷用 CMYK TIFF。日常的图层合成、裁剪、仿制和曲线调整也可以直接完成。编辑器无需账号、网络或 Python。

[**下载 Windows 免安装版**](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/Rx-PS-2.0.0-Windows-x64.zip)　·　[图文教程](docs/guide.md)　·　[2.0 更新记录](CHANGELOG.md)　·　[文件校验值](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/SHA256SUMS.txt)

![Rx-PS 实机界面，光影练习工程与右侧的智能对象面板](docs/images/studio.png)

## 第一次打开

1. 解压整个 Windows 免安装包，双击 **图像编辑器.exe**。把同目录的 **光影练习.rxp** 拖入窗口，用 `Ctrl + Shift + S` 另存一份。
2. 选中底部的 **暮色 · 浮点天光**，点 **+0.25** 调亮天空。双击带 **S** 的缩略图继续调色，按 `F8` 复核母版预览。
3. `Ctrl + S` 保存工程。要分享成图，按 `Ctrl + Shift + E` 导出 PNG。需要高位深时，按 `Ctrl + Alt + E` 选择母版格式。

离线时可打开包内的 **快速上手.html**。想练习改标题，可打开 **晚风入画.psd**，双击带 **T** 的图层缩略图。

## 2.0 可以做什么

| 任务 | 从这里开始 | 留下什么 |
| --- | --- | --- |
| 显影与合成 | `Ctrl + O` 打开支持的三色 Bayer RAW，或 `Ctrl + Alt + O` 置入智能对象 | RXP 保留嵌入源、变换、显影、调整和蒙版。相机原片另外保管 |
| 高精度交付 | 「图像 → 色彩管理与位深」设目标，`F8` 检查再导出 | 带 ICC 的 RGB / CMYK TIFF，支持 8、16 位整数和 32 位浮点。另有 RGB 16 位 PNG |
| 印刷准备 | 创建 CMYK 分色副本，按 `Ctrl + Shift + P` 设显示器和打样配置 | `Ctrl + P` 切换软打样。用吸管按住 Shift 单击检查墨量，按印厂要求确认 ICC、限墨与通道 |
| 海报改字与调色 | 双击 T 缩略图改字，`Ctrl + M` 调三点曲线，`Ctrl + Enter` 应用到副本 | 留可编辑工程，另导出 8 位 RGB PSD 像素副本用于交换 |

![海报练习，双击 T 缩略图修改标题](docs/images/typography.png)

## 可选的 Codex Skill

[**下载 Rx-PS 离线修图助手**](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/Rx-PS-2.0.0-Skill.zip)　·　[安装与使用示例](docs/skill.md)　·　[查看 SKILL.md](skills/rx-ps/SKILL.md)

这个 Skill 会按交付目标给出中文菜单和快捷键，提醒你保留哪些文件。附带一个只读脚本，可检查 RXP 校验值，以及 PSD、PNG、TIFF 的文件头。它独立于编辑器运行。将包内的 `rx-ps` 文件夹放入 `%USERPROFILE%\.codex\skills\`，重新打开 Codex 后试试这句话。

> 请用 $rx-ps 带我把光影练习里的天空提亮，保留能继续调整的工程，另外导出带 ICC 的 16 位 PNG。告诉我如何验证没有导成 8 位。

## 选格式前请留意

- 画笔、文字、普通像素层、蒙版和部分滤镜仍为 8 位。高精度工作优先使用智能对象与母版导出。
- 外部高位深或 CMYK PSD 仅读取支持的原始或 RLE 合成图。外部原生文字、智能对象、插件效果等不能完整往返。原 PSD 请留存。
- RXP 保留隐藏内容且旧版无法打开。对外只交付可见画面时，导出合成图。暂无自动崩溃恢复，重要修改请分版保存。
- 本机的 36 MP 界面与大图回归测得进程工作集峰值 **89.43 MB**。文件复杂度、解码库和系统状态都会影响占用。[实测数据与适用范围](docs/performance.md)

## 构建与核验

[完整源码包](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/Rx-PS-2.0.0-Source.zip)　·　[构建与测试](docs/build.md)　·　[第三方许可](third_party/licenses/使用说明.txt)　·　[全部版本](https://github.com/Rxing0225/Rx-PS/releases)

Windows x64 / C++17 / Win32。在 Visual Studio 2022 的 x64 Native Tools 命令行运行 `build.cmd`。程序使用 Little CMS、LibRaw、LibTIFF 和 zlib，源码包包含相应头文件、静态库、上游源码和许可。免安装版未做代码签名，可用发布页的 SHA-256 检查下载文件。

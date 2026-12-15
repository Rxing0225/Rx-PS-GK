# Rx-PS 2.1.0

**Windows x64 离线图像编辑器**　·　中文界面　·　免安装　·　无需账号

同时打开多份图稿，用钢笔勾选轮廓、蒙版修边、图层组整理素材。把可编辑的 RXP 留给下次修改，再将整批图片导出为 PNG 或 JPEG。处理相机原片或准备印刷时，也可以从同一工程输出带 ICC 的高精度母版。

[**下载 Windows 免安装版 · 7.81 MB**](https://github.com/Rxing0225/Rx-PS/releases/download/v2.1.0/Rx-PS-2.1.0-Windows-x64.zip)　·　[图文教程](docs/guide.md)　·　[更新记录](CHANGELOG.md)　·　[SHA-256 校验值](https://github.com/Rxing0225/Rx-PS/releases/download/v2.1.0/SHA256SUMS.txt)

![Rx-PS 2.1 实机界面，钢笔路径、参考线与图层组](docs/images/design.png)

## 2.1 更新了什么

| 工作环节 | 新功能 |
| --- | --- |
| 保护工程 | 约每分钟为有修改的文档写入恢复快照。覆盖保存前备份上一版，检测到原工程被外部改写时提示另存 |
| 多图协作 | 最多 6 个标签，独立撤销、缩放和平移。同尺寸文档间可复制完整图层 |
| 选区与修图 | 按 `P` 画钢笔路径，调整锚点，回车转选区。按 `J` 用修复画笔处理瑕疵。新增颜色范围、选区扩张与收缩、羽化为蒙版和四角透视副本 |
| 分层与排版 | Ctrl 单击名称多选，`Ctrl + G` 编组。新增剪贴蒙版、曝光调整层、颜色叠加样式、文本框、字距行距、参考线吸附和对齐分布 |
| 处理一批图 | `Ctrl + K` 搜索菜单和工具。复用 RXPT 分层模板、尺寸与导出预设。转换文件夹时跳过同名文件，可在文件之间取消 |
| 交换文件 | 可读 PSD ZIP 和 ZIP 预测压缩。简单单级穿透组和剪贴通过合成比对后可继续编辑。修复剪贴层或隐藏组导致 TIFF 母版漏写透明通道的问题 |

## 第一次打开

1. 完整解压便携包，双击 **图像编辑器.exe**。打开同目录的 **光影练习.rxp** 或 **晚风入画.psd**，按 `Ctrl + Shift + S` 另存练习稿。
2. 选中带 S 标记的图层，双击缩略图调整曝光和白平衡。也可在「图层」菜单新建曝光调整层，用蒙版限定作用范围。
3. 按 `Ctrl + S` 保留可编辑工程。分享成图按 `Ctrl + Shift + E`，导出高精度母版按 `Ctrl + Alt + E`。断网时可打开包内的 **快速上手.html**。

**从 2.0 升级**　2.0.0 只能读 RXP2。程序按实际使用的功能写入 RXP2 至 RXP6。请先另存新稿，保留旧工程、RAW 和源 PSD。普通 PSD 像素副本遇组、剪贴、曝光调整或颜色叠加会合为单层。需要交换简单组和剪贴时，请用「文件 → 导出 PSD 组与剪贴结构」，并检查接收端显示效果。[格式兼容矩阵](docs/compatibility.md) · [恢复、备份和迁移](docs/release-notes.md)

![光影练习工程及智能对象显影面板](docs/images/studio.png)

## 从显影到交付

| 任务 | 从这里开始 | 留下什么 |
| --- | --- | --- |
| 显影与合成 | `Ctrl + O` 打开支持的三色 Bayer RAW，或 `Ctrl + Alt + O` 置入智能对象 | RXP 保留嵌入源、变换、显影、调整和蒙版。相机原片另外保管 |
| 高精度交付 | 「图像 → 色彩管理与位深」设目标，`F8` 检查再导出 | 带 ICC 的 RGB / CMYK TIFF，支持 8、16 位整数和 32 位浮点。另有 RGB 16 位 PNG |
| 印刷准备 | 创建 CMYK 分色副本，按 `Ctrl + Shift + P` 设显示器和打样配置 | `Ctrl + P` 切换软打样。用吸管按住 Shift 单击检查墨量，按印厂要求确认 ICC、限墨与通道 |
| 海报改字与调色 | 双击 T 缩略图改字，`Ctrl + M` 调三点曲线，`Ctrl + Enter` 应用到副本 | 留可编辑工程，另导出 8 位 RGB PSD 像素副本用于交换 |

![海报练习，双击 T 缩略图修改标题](docs/images/typography.png)

## 可选的 Codex Skill

[下载 Rx-PS 离线修图助手](https://github.com/Rxing0225/Rx-PS/releases/download/v2.1.0/Rx-PS-2.1.0-Skill.zip)　·　[安装和示例](docs/skill.md)　·　[指令正文](skills/rx-ps/SKILL.md)

助手可按用途推荐操作步骤，随附的 Python 脚本可以只读检查 RXP2 至 RXP6 校验值和 PSD、PNG、TIFF 文件头。编辑器可独立离线使用，无需安装 Skill 或 Python。

## 构建和测试

[完整源码包](https://github.com/Rxing0225/Rx-PS/releases/download/v2.1.0/Rx-PS-2.1.0-Source.zip)　·　[实测结果](docs/verification.md)　·　[原始测试记录与样本](https://github.com/Rxing0225/Rx-PS/releases/download/v2.1.0/Rx-PS-2.1.0-Tests.zip)　·　[编译说明](docs/build.md)　·　[第三方许可](third_party/licenses/使用说明.txt)

原生 Win32 / C++17，主程序约 2.63 MB。七套回归及三组扩展测试通过。界面和大图用例包含 3600 万像素图像的双层导出与重开，本机进程工作集峰值 91.01 MB。实际占用随文件和系统变化。画笔、文字及部分滤镜仍按 8 位处理。程序未签名，请核对下载文件的 SHA-256。

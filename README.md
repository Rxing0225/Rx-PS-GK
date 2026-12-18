# Rx-PS 2.5.0

**Windows x64 离线图像编辑器**　·　中文界面　·　免安装　·　无需账号

给照片试色、精修选区、给海报改字，在同一个分层工程里完成。标准和修图两种工作区随时切换，当前工具和编辑进度保留。

[**下载 Windows 免安装版 · 12.45 MB**](https://github.com/Rxing0225/Rx-PS/releases/download/v2.5.0/Rx-PS-2.5.0-Windows-x64.zip)　·　[图文教程](docs/guide.md)　·　[更新记录](CHANGELOG.md)　·　[SHA-256 校验值](https://github.com/Rxing0225/Rx-PS/releases/download/v2.5.0/SHA256SUMS.txt)

![在同一层上为标题与正文设置不同字号，单独给「来信」取色](docs/images/paragraph-style.png)

## 从 2.1.0 升级，有哪些变化？

- **选区和修边**　魔棒、选框、套索都支持 `Ctrl+Z`。建立选区后按 `Ctrl+Alt+R`，用黑底、白底、透明、蒙版或红色叠加检查轮廓。按住 Alt 反向涂抹，Enter 生成可编辑蒙版。
- **排版和变换**　在画布拖选点文字或段落中的几个字，单独换字体、字号和颜色。按 `Ctrl+B` 加粗，Alt 单击画面取色。`Ctrl+T` 连续移动、缩放和旋转，确认后整次变换只算一步。
- **调色和批处理**　按 `Ctrl+Shift+A` 试用 20 款预设，按场景分为修光、人像、风光、商拍和氛围。可收藏风格与强度、套用上次调色，或在批量转换文件夹时统一调色。
- **工作区和搜索**　标准模式突出图层、文字与变换，修图模式突出直方图、调色与修复。两边共用整套工具。帮助旁的搜索支持中文、常用拼音、英文和快捷键，`Ctrl+F` 或 `Ctrl+K` 可直接打开。
- **预览和导出**　符合条件的大图会先显示粗略调色，再后台细化。「文件 → 导出检查」提示透明铺白、合层、隐藏内容和精度变化。

![修图工作区的照片预设、分组和强度控制](docs/images/looks.png)

[标准工作区](docs/images/standard.png)　·　[修图工作区](docs/images/photo.png)　·　[边缘优化](docs/images/edge-preview.png)　·　[四角透视](docs/images/perspective.png)

## 第一次打开

1. 完整解压便携包，双击 **图像编辑器.exe**。打开同目录的 **光影练习.rxp** 或 **晚风入画.psd**，按 `Ctrl + Shift + S` 另存练习稿。
2. 选中带 S 标记的图层，双击缩略图调整曝光和白平衡。也可在「图层」菜单新建曝光调整层，用蒙版限定作用范围。
3. 按 `Ctrl + S` 保留可编辑工程。分享成图按 `Ctrl + Shift + E`，导出高精度母版按 `Ctrl + Alt + E`。断网时可打开包内的 **快速上手.html**。

**升级前请先另存旧稿。** 2.5.0 支持 RXP2 至 RXP10。混合字体、字号、粗体或自动换行段落的局部字色等会启用 RXP10，2.4.0 及更早版本无法打开。工程不嵌入字体。请保留源 PSD 和 RXP 主稿，第三方应用通常会把 Rx-PS 文字读为像素层。[格式兼容矩阵](docs/compatibility.md) · [恢复、备份和迁移](docs/release-notes.md)

## 从显影到交付

| 任务 | 从这里开始 | 留下什么 |
| --- | --- | --- |
| 显影与合成 | `Ctrl + O` 打开支持的三色 Bayer RAW，或 `Ctrl + Alt + O` 置入智能对象 | RXP 保留嵌入源、变换、显影、调整和蒙版。相机原片另外保管 |
| 高精度交付 | 「图像 → 色彩管理与位深」设目标，`F8` 检查再导出 | 带 ICC 的 RGB / CMYK TIFF，支持 8、16 位整数和 32 位浮点。另有 RGB 16 位 PNG |
| 印刷准备 | 创建 CMYK 分色副本，按 `Ctrl + Shift + P` 设显示器和打样配置 | `Ctrl + P` 切换软打样。用吸管按住 Shift 单击检查墨量，按印厂要求确认 ICC、限墨与通道 |
| 海报改字与调色 | 双击 T 缩略图改字，`Ctrl + M` 调三点曲线，`Ctrl + Enter` 应用到副本 | 留可编辑工程，另导出 8 位 RGB PSD 像素副本用于交换 |

![海报练习，双击 T 缩略图修改标题](docs/images/typography.png)

## 可选的 Codex Skill

[下载 Rx-PS 离线修图助手](https://github.com/Rxing0225/Rx-PS/releases/download/v2.5.0/Rx-PS-2.5.0-Skill.zip)　·　[安装和示例](docs/skill.md)　·　[指令正文](skills/rx-ps/SKILL.md)

助手可按用途推荐操作步骤，随附的 Python 脚本可以只读检查 RXP2 至 RXP10 校验值和 PSD、PNG、TIFF 文件头。编辑器可独立离线使用，无需安装 Skill 或 Python。

## 构建和测试

[完整源码包](https://github.com/Rxing0225/Rx-PS/releases/download/v2.5.0/Rx-PS-2.5.0-Source.zip)　·　[实测结果](docs/verification.md)　·　[原始测试记录与样本](https://github.com/Rxing0225/Rx-PS/releases/download/v2.5.0/Rx-PS-2.5.0-Tests.zip)　·　[编译说明](docs/build.md)　·　[第三方许可](third_party/licenses/使用说明.txt)

原生 Win32 / C++17，主程序约 2.79 MB。7 组回归、42 项专项检查、3 组扩展格式测试和 19 项便携版测试通过。3600 万像素导出与重开所在的界面测试中，进程工作集峰值约 89.31 MB，实际占用随文件和系统变化。画笔、文字及部分滤镜仍按 8 位处理。程序未签名，请核对下载文件的 SHA-256。

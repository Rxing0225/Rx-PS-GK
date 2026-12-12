[首页](../README.md)　·　[下载 Skill](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/Rx-PS-2.0.0-Skill.zip)　·　[指令正文](../skills/rx-ps/SKILL.md)

# 用 Rx-PS 离线修图助手完成一次交付

你可以让 Codex 把「我要发一张透明图，之后还要改字」拆成具体操作，或让它检查刚导出的 TIFF 有没有多余的 Alpha 通道。这个 Skill 针对 Rx-PS 2.0.0 的中文界面编写，随包提供文件检查脚本。编辑器可单独离线使用，使用 Codex 时仍取决于你的客户端环境。

## 安装

1. 下载上方 Skill ZIP 并解压。也可以从源码中直接复制 [skills/rx-ps](../skills/rx-ps)。
2. Windows 下把整个 `rx-ps` 文件夹放进 `%USERPROFILE%\.codex\skills\`。若使用自定义 Codex 主目录，则放入其 `skills` 子目录。同名文件夹已有修改时，先备份再合并。
3. 检查路径末尾为 `skills\rx-ps\SKILL.md`，旁边应有 `agents` 和 `scripts`。重新打开 Codex，新建对话，输入 `$rx-ps` 调用。若未识别，先检查是否多解压了一层目录。
4. 想操作图片还需单独[下载编辑器](https://github.com/Rxing0225/Rx-PS/releases/download/v2.0.0/Rx-PS-2.0.0-Windows-x64.zip)。查看步骤无需 Python。运行附带的文件检查时需要 Python 3.9 或更高版本，无需额外安装库。

## 直接复制到 Codex

**第一张图**　先熟悉可逆修改。

> 请用 $rx-ps 带我打开光影练习.rxp，只把天空曝光提高 0.25 EV。先另存，保留原工程，最后给我一份 16 位 PNG。每一步都告诉我画面上该看到什么。

**RAW 和印刷**　把屏幕预览与实际交付分开。

> 请用 $rx-ps 给这张 NEF 设计处理步骤。我需要保留 RAW 和可编辑稿，另外交一份四通道 CMYK 16 位 TIFF。印厂还没给 ICC，请列出现在能做的操作和必须等配置确认的项目。

**只读验收**　把引号里的路径换成现有文件路径。

> 请用 $rx-ps 只读检查「D:\交付\封面.tif」和「D:\交付\封面.rxp」。核对 TIFF 是否为 CMYK、16 位、四通道且带 ICC 标记，RXP 是否通过外层校验。逐项写明证据和无法确认的内容，不修改文件。

## 自己运行检查

在解压得到的 `rx-ps` 目录中打开 PowerShell，替换下面的示例路径。

```powershell
python -B .\scripts\inspect_file.py "D:\交付\封面.tif" "D:\交付\封面.rxp"
```

每个文件会输出一行 JSON。以下是项目的 16 位 CMYK 测试图读数。

```json
{"file":"ink-out.tif","format":"TIFF","width":256,"height":256,"bits":16,"sample":"unsigned","channels":4,"mode":"CMYK","extra_samples":[],"icc_tag":true}
```

| 读数 | 怎么用 |
| --- | --- |
| `bits` 与 `sample` | TIFF 的 16 位整数显示为 16 和 unsigned，32 位浮点显示为 32 和 float。仅代表编码，无法证明源图细节 |
| `channels` 与 `extra_samples` | 印厂只收四色时检查 CMYK、4 通道且无额外通道。如果多了透明通道，可加不透明底再导出 |
| `icc_tag` | PNG 或 TIFF 存在 ICC 标记。文件是否可用、是否为印厂指定版本还需核对 |
| `crc32` | RXP2 的外层校验。出现 mismatch 时保留文件，先试备份，勿覆盖旧稿 |

脚本读取经典 TIFF 第一张图的目录、PNG 图像数据前的标记、PSD 头或 RXP2 整体校验。它不会解码图像、修改文件、联网、校准颜色或自动操作桌面。没有实际读到文件时，助手只能指导自查。任一文件出错时返回码为 1，未传文件为 2。

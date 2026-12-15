[首页](../README.md)　·　[实测记录](verification.md)

# Windows x64 构建与复测

## 构建

在 Windows x64、Visual Studio 2022 x64 Native Tools 命令行中运行 `build.cmd`。需要 C++ 桌面开发工具和 Windows SDK。正式版本使用 MSVC 14.44、SDK 10.0.22621 和 /O2 /MT 编译，输出 `build/Editor.exe`。请先初始化 x64 开发环境。

`third_party` 提供本版本的 Win64 静态库、头文件、许可证和匹配源码。运行正式版本不需要把 lib 文件放在可执行文件旁边。再分发时请带上「第三方许可」目录，包括 LibRaw 原始源码包与 CDDL 许可。自有工程源码不包含电脑上的印刷及显示器 ICC。应用将所选配置嵌入用户保存的 RXP 和母版，请根据所选配置的授权使用。

如需重编三方库，在已初始化 VS x64 的命令行下，将 third_party/upstream 整个复制到一个新的纯英文短路径目录。在此目录分别用 tar -xf 展开 rawsrc.zip、lcms.zip、tiff.tar.gz 和 zlib.zip，再运行 rawbuild.cmd、lbuild.cmd、tbuild4.cmd。tbuild4 使用 VS Community 的 CMake 与 Ninja，并要求该目录下的四个上游源码目录未被移动或改名。对应输出分别在 LibRaw-0.22.3/lib、l、t/libtiff 和 z。更新版本时需同时同步头文件、生成的 tiffconf.h、tiffvers.h、zconf.h 和第三方许可。不要混用 /MD 与 /MT。

## 回归

在已初始化编译环境的命令行中运行 `powershell -NoProfile -File .\verify.ps1`。核心、界面、编辑专项、高精度、性能和教程测试分别使用独立工作目录。单独构建可用 `build.cmd test`、`build.cmd ui`、`build.cmd review`、`build.cmd studio`、`build.cmd perf` 和 `build.cmd guide`。测试程序会在工作目录创建固定名称的测试文件，仅在专用目录运行。自包含用例无需外部样本。真实相机、ICC 和独立生成的格式样本另测，结果见 [扩展记录](verification.md)。验证脚本不会下载素材或修改外部服务。

## 结构和数据约定

- core.h 管理 144 个 64 KiB 缓存块、暂存盘、图层和撤销。普通绘图与屏幕缩略图为 8 位 sRGB，智能对象禁止被普通像素写入覆盖。
- smart.h 的 Source 以 128 × 25 分块存放原生四通道和独立透明度。每个值为 float，CMYK 墨量在内部归一化，在 Little CMS 浮点接口边界换算为 0 到 100。复制图层与撤销共享源。Object 记录变换、指定配置、显影和调整序列，Render 按需把源采样到目标行。Composite 使用目标空间逐行合成。
- color_engine.h 处理配置、意图、黑点、屏幕和打样。master_preview.h 中的 F8 缓存只用于显示，不能写进工程或母版。tone.h 负责十种连续色调运算。native_fill.h 负责浮点渐变和合成值检查。studio_ui.h 对接编辑指令。
- pro_io.h 使用 LibTIFF 和 WIC。psd_master.h 读取 PSD 合成通道。negative.h 解码三色 Bayer，处理黑白电平、白平衡、双线性插值、相机矩阵和方向，按行生成线性 RGB。源 RAW 单独保管。
- rxp.h 读写 RXP2 至 RXP6，使用长度限制、内容校验、逐行或逐块压缩与共享源索引。RXP3 加入段落宽度与对齐，RXP4 同时保存剪贴标记，RXP5 加入曝光参数。RXP6 在当前图层索引后加入参考线、吸附开关和钢笔节点，在图层曝光后加入组名、组显隐与颜色叠加，在文字对齐后加入附加字距、行距。工程可能保存完整原图、画布外内容、隐藏图层、ICC 和完整文字，文件没有加密。交付仅可见图像时请导出合成副本。
- io.h 保留原版 PSD 和快速导出，先写同目录临时文件再替换目标文件。edit.h 负责编辑与历史。测试入口单独编译。

## 兼容范围

高精度不是全部工具的通用像素类型。画笔、仿制图章、文字、蒙版、部分空间滤镜及普通绘制依然是 8 位。RGB 和 CMYK 的标准分条 TIFF 支持 8/16 位整数与 32 位浮点。高位深 PSD 和 CMYK PSD 读取原始、RLE、ZIP 或 ZIP 预测合成图，复杂结构与原生智能对象不会往返。JPEG 快速导出为 8 位。高精度母版可以输出嵌入 ICC 的 TIFF 或 RGB 16 位 PNG。请用 RXP 保存可编辑工程。

原有 3600 万像素、单边 16384、40 层、最多 40 步撤销和 2 GiB 暂存限制保留。Windows 进程工作集上限请求为 92 MB，提交上限请求为 88 MB。解码器、配置、画布和历史同时使用可用空间。高压情况下可能拒绝导入或提前回收历史。界面底部可查限制是否实际生效。

## 2.1.0 专项

全量回归新增 `build.cmd commercial`。需要 Python 3.9 或更高版本生成独立 PSD 文件。新增覆盖异常退出、外部改写、备份、跨标签、分层模板、批量导出、蒙版羽化、对齐与吸附，段落文字在 RXP3 和 Rx-PS 自有 PSD 中的往返，剪贴在 RXP4 中的往返，外部 PSD 剪贴的预览比对与回退，以及曝光层在 RXP5 中的往返和浮点 TIFF 输出。

新增测试包含 RXP6、单级组、颜色叠加、结构 PSD、透明 TIFF、字距行距、钢笔鼠标消息、修复画笔、透视副本、搜索和文件夹转换。使用本地历史格式样本扩展验收时，执行 `pwsh -NoProfile -File tests/extended.ps1 -FixtureRoot <格式样本目录> -Destination <新目录>`。外部样本不随包分发。可选交叉验证需要独立的 psd-tools，本次版本为 1.28.0。用 `python -B tests/independent_psd.py <本轮回归目录>/commercial/structured.psd` 强制重新合成测试文件，不读取嵌入预览。

本地打包使用 `python -B tests/package.py <输出目录> <2.0.0 练习素材目录> <本轮回归目录> <扩展测试目录>`。从包含源文件的 Git 工作区执行。输出目录需为新路径。可用 `--evidence` 指定本轮包体验收记录所在的目录。解压后用 PowerShell 7.4 或更新版本运行 `tests/portable_smoke.ps1 -dir <解压目录> -fixtureRoot <格式样本目录>`，真实 RAW 样本单独保管。

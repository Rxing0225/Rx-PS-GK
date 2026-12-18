# Rx-PS 2.5.0 本地验证

2026 年 12 月 18 日 · Windows x64，MSVC 14.44，Windows SDK 10.0.22621，/O2 /MT。程序版本 2.5.0.1，2,790,400 字节，比 2.4.0 增加 46,592 字节。程序未签名。

主程序 SHA-256 为 `CE3A9D798866E6BA0C5D06DC48012F443FDCDB0FAF3E0342E32E18FB52A36CEB`。

| 验证 | 结果 | 测试包内记录 |
| --- | --- | --- |
| 主回归 | 核心、界面、编辑审查、高精度、性能、图文演示、专项 7 组通过。专项测试共 42 条通过 | test、ui、review、studio、perf、guide、commercial |
| 界面与内存 | 100%、125%、150%、200% 显示缩放下核对边缘面板和操作区域，复查三种工作区重绘。界面测试含 3600 万像素导出和重开，峰值工作集 89,305,088 字节，峰值私有提交 70,225,920 字节 | review/review.txt、ui/ui-test.txt |
| 大图调色 | 两版各三轮，每版 9 次，4K 测试图粗略效果中位数由 63 降至 46 ms，细化完成由 187 降至 171 ms。每次细化与同步计算的 488,368 个可见像素一致。另测 62.5% 缩放下透明度、合成和插值 | packaging/parity.txt、packaging/preview.txt、commercial/commercial.txt |
| 文字 | 画布跨软换行和硬换行选字，局部字体、字号、粗体、颜色、局部撤销重做、重复字符、插入与取消。RXP10 和 PSD 自有记录重新渲染后指纹一致 | commercial/fixtures/styled.rxp、styled.psd、styled.png |
| 修边 | 两种工作区入口、五种预览、参数重置、正反涂抹、撤销重做、应用和取消。半径 1、3、12 的椭圆邻域与逐点统计一致 | commercial/commercial.txt、guide/edge-preview.png |
| 格式与独立读入 | 3 组扩展样本通过，含尼康 RAW 与损坏佳能样本的预期拒绝。独立 psd-tools 1.28.0 验证单级组、剪贴和 768 个透明度值。两种混排 PSD 均读成两个像素层，独立重合成与内嵌预览相比，RGB 各通道至多相差 1，Alpha 相同。RXP2、7、8、9、10 的 CRC 正确 | extended、packaging/cross-reader.txt、packaging/typography-reader.txt、packaging/filecheck.txt |
| 发布包复测 | 便携 ZIP 解压后以单独配置启动、打开和退出 19 项通过，输入文件哈希不变。隔离目录重编源码包的正式程序和专项测试，专项重新通过，12 份输出的 SHA-256 一致 | packaging/portable.txt、packaging/rebuild.txt |

[体验与迁移复查](experience-audit.md) 记录限制和计时口径。外部 PSD 读取器会忽略 Rx-PS 的自有 rxTx 文字数据。尚未做 Photoshop 双向往返、跨设备字体复现、全输入法和真人迁移测试。

---

## Rx-PS 2.4.0 历史验证

旧版测量数据和记录路径对应各自的历史发行包。

2026 年 12 月 18 日　·　Windows x64，MSVC 14.44，Windows SDK 10.0.22621，/O2 /MT。程序文件版本 2.4.0.1，2,743,808 字节，比 2.3.0 增加 37,376 字节。未签名。

主程序 SHA-256 为 `2A340F23459850B212A5A80FBF8184CD71267A261AD2FA0D461143C553877814`。

| 验证 | 实测结果 | 测试包位置 |
| --- | --- | --- |
| 核心、界面、编辑审查、高精度、性能、图文演示、专项 | 7 组通过。专项共 37 条分项通过。界面回归包含 3600 万像素导出重开，峰值工作集 86,724,608 字节，峰值私有提交 70,643,712 字节 | test、ui、review、studio、perf、guide、commercial |
| 工作区 | 同一文档核对全部搜索命令编号，普通和智能图层入口、设计与修图互切、颜色面板、独立折叠、草稿及参数保持。四档 DPI 验证局部重绘及命中列表 | commercial/commercial.txt、review/review.txt |
| 预览与操作 | 4K 三种配方后台细化结果与同步输出逐像素相同。另测切换与取消、组合变换、调色复用、批量像素、边缘蒙版和导出检查 | packaging/parity.txt、packaging/preview.txt、commercial/commercial.txt |
| 文字 | 画布跨行定位、拖选、局部吸管改色、插字、切换工作区和一步撤销。RXP9 及自有 PSD 文字记录回读，RXP9 重新渲染与提交的指纹相同 | commercial/fixtures/mixed.rxp、mixed.psd、inline-type.png |
| 格式 | 三组扩展样本通过，含正常尼康 RAW、损坏佳能样本拒绝及格式集。psd-tools 1.28.0 核对单级组、剪贴和 768 个透明度值。RXP2、7、8、9 文件 CRC 均正确 | extended、packaging/cross-reader.txt、packaging/filecheck.txt |
| 交付 | 便携包分离配置启动、打开、退出 18 项通过。源码包隔离重编专项并执行，10 份工程和图片输出哈希一致 | packaging/portable.txt、packaging/rebuild.txt |

[体验与迁移复查](experience-audit.md) 说明测量条件。未做真实 Photoshop 双向交接、全输入法、跨设备及真人迁移测试。以下旧版数据只供历史参考，记录中的测试文件路径对应各自版本。

---

## Rx-PS 2.3.0 历史验证

2026 年 12 月 18 日，Windows x64，MSVC 14.44 与 Windows SDK 10.0.22621，/O2 /MT。主程序 2,706,432 字节，比 2.2.0 增加 35,328 字节。文件版本 2.3.0.1，SHA-256 为 `122362CC668E2F0255F08BBF48D3C0B83ACAADE714C3F581558EB83CA11456FC`。

| 验证 | 结果和范围 | 测试包记录 |
| --- | --- | --- |
| 主回归 | 核心、原生界面、编辑审查、高精度、性能采样、图文演示和专项共 7 组通过。专项 30 行分项通过。界面测试包含 3600 万像素导出与重开，峰值工作集 87.10 MB，峰值私有提交 64.17 MB | test、ui、review、studio、perf、guide、commercial |
| 搜索与排版 | 100%、125%、150%、200% 四种 DPI 下验证搜索位于帮助和新建之间，逐组检查预设卡与应用按钮的命中区域。正式程序在独立配置目录中启动，单击搜索，输入“室内去黄”，检查文字与唯一结果显示，Esc 关闭 | review/review.txt、commercial/commercial.txt、packaging/header-check.txt |
| 预设与选区 | 20 种风格单独试色，方向键遍历，零强度和透明度共 5120 组。抽查逆光、浅色背景、高光和偏黄像素。验证取交集、加减选、撤销、空结果保护和 Shift+M | commercial/commercial.txt |
| 性能与输出 | 对照 2.2.0 的同一性能程序，各 3 轮共 73 个任务与轮次签名逐项相同。首次重绘和预热后的表现差异较大，飞鸟拖动另做交替复测 | experience-audit.md、packaging/compare.txt、packaging/demo-compare.txt |
| 格式和位深 | 三组扩展样本通过。尼康 RAW 正常显影，损坏佳能样本被拒绝，格式样本覆盖 DNG、ICC、高位深 PSD 和 TIFF。独立 psd-tools 1.28.0 验证 PSD 组、剪贴和透明度。RXP2、7、8 的校验值通过 | extended、packaging/cross-reader.txt、packaging/filecheck.txt |
| 交付物 | 从便携 ZIP 解压，17 项启动、读入与关闭通过，文件样本哈希保持不变。隔离目录用源码包重编专项测试，8 份输出与首轮哈希相同 | packaging/portable.txt、packaging/rebuild.txt |

见[体验和迁移审查](experience-audit.md)。数据来自本机程序与自动化复测，未做跨设备、真人盲评、完整输入法矩阵或与 Photoshop 同机对照。Windows 程序未签名。

---

## Rx-PS 2.2.0 历史验证

2026 年 12 月 17 日在 Windows x64 上构建，使用 MSVC 14.44 和 Windows SDK 10.0.22621，编译选项 /O2 /MT。文件版本 2.2.0.1，程序 2,671,104 字节，比 2.1.0 增加 45,568 字节。程序 SHA-256 为 `68FBD524271E098BAFFC8ED4DEFEC8BC806DAB24FE9BCF9C3302608EE411863D`。

| 复测项目 | 本轮结果 | 测试包内记录 |
|---|---|---|
| 选区与历史 | 成功复现魔棒选区、重复单击、矩形、椭圆、套索和取消选择。验证撤销重做、Esc 中止、选区与填充的历史顺序，检查仅选择时文件保持已保存状态 | commercial/commercial.txt |
| 实时文字 | 原生输入框逐字消息、中文多行、输入撤销、实时文字栅格、Alt 取色、工具栏吸管、保留不透明度、整次确认与取消、重开文字工程均通过 | commercial/fixtures/live.rxp、guide/live-text.png |
| 照片预设 | 8 项在测试色上产生不同结果。检查强度为零、纯黑白、选区内外像素、原图对照、半透明合成、应用和撤销、RXP7 参数与重开像素 | commercial/fixtures/smart-look.rxp、guide/looks.png |
| 四角透视 | 鼠标拖动角点，确认时抽查预览与副本像素，取消与撤销通过。交叉角点被拒绝 | commercial/commercial.txt、guide/perspective.png |
| 工程与通用回归 | 核心、界面、编辑审查、高精度、性能采样、教程捕获及专项共 7 组完成。专项共 26 行分项通过。界面测试峰值工作集 87.33 MB，峰值私有提交 68.98 MB。性能采样保留原始数据，不据此推断所有大图均流畅 | test、ui、review、studio、perf、guide、commercial |
| 扩展样本 | 格式样本、尼康 RAW 显影、损坏佳能 RAW 拒绝读取均通过。独立 psd-tools 复合检查验证组、剪贴和透明度 | extended、packaging/cross-reader.txt |
| 便携程序 | 从压缩包解压后逐一启动、打开、退出，16 项均通过。文件样本前后哈希一致。新旧工程的 CRC 另行检查 | packaging/portable.txt、packaging/filecheck.txt |
| 源码包重编 | 独立目录从源码构建专项测试程序，通过后比较智能预设、实时文字、分组、间距、PSD 和 PNG 共 7 份输出，哈希一致 | packaging/rebuild.txt |

测试使用 Windows 窗口消息与内置检查，未覆盖所有输入法的候选词行为、全部字体和每种显示器缩放组合。未测试 Photoshop 原生编辑往返。智能对象的屏幕预览为 8 位，母版以浮点运算重新计算，极端明暗与色域边界可能有差别。本地程序未签名。

---

## Rx-PS 2.1.0 历史验证

2026 年 12 月 15 日，Windows x64 10.0.26300，AMD Ryzen 7 5800H，MSVC 14.44，Windows SDK 10.0.22621，Release /O2 /MT。可执行文件 2,625,536 字节，文件版本 2.1.0.2。SHA-256 为 66D6D3B78BE48333E551D4617216D1DFD10F9D1B77B4B5C974E41CC2EB1ED1CF。2.0.0 便携版程序为 2,416,640 字节。本次增量为 208,896 字节。

本页对应 2.1.0 的 Tests.zip。目录名均指测试包内路径。上次候选版数据为历史记录，不计入本轮通过项。

| 检查 | 实测结果 | 记录 |
|---|---|---|
| 核心 | 4K、13 层、滤镜撤销重做、导出、旋转和文字通过 | test/results.txt |
| 原生界面 | 对话框、拖动、图层、蒙版、曲线、变换、4K、3600 万像素双层导出和重开、取消关闭通过。峰值工作集 91.01 MB，私有提交峰值 62.25 MB | ui/ui-test.txt |
| 编辑审查 | 12 种混合、模糊半径 1 至 60、1000 次移动与撤销、PSD 文字、4 种 DPI × 3 个工作区 × 2 种工具通过 | review/review.txt |
| 高精度 | 浮点源、色彩变换、显影、工程、分色、软打样等通过 | studio/studio.txt |
| 性能 | 7 项，剔除预热后 50 个计时样本，程序内存检查通过。下表另用两轮交替测试 | perf/timings.csv |
| 离线教程 | 实机抓取界面，执行移动、曲线前后对比、应用、PSD 和 PNG 回读。人工查看设计界面抓图 | guide/standard.png、guide/design.png |
| 商业化专项 | 恢复进程强制退出、覆盖冲突、文件占用、上一版备份、跨标签、模板、选择、段落、剪贴、曝光、设计工具、搜索和批处理通过 | commercial/commercial.txt |
| 扩展样本 | 4284 × 2844 Nikon 相机 RAW 显影 6328 ms，损坏 Canon RAW 被拒绝。另测三色 Bayer DNG、Adobe RGB、CMYK、浮点 TIFF、RGB 及 CMYK JPEG、16/32 位 PSD | extended/ 下三份报告及输入哈希 |
| 解压启动 | 14 个进程分别验证示例、旧 PSD、RXP2 到 RXP6、DNG、NEF、CMYK、HDR、16 位 PNG、剪贴及分组 PSD。核对标题、正常退出、原件哈希和工作集。隔离配置保留最近 10 条记录 | packaging/portable.txt、recent.txt |
| 文件检测 | 只读脚本核对 RXP2 到 RXP6 的 CRC 和 TIFF 通道。翻转 RXP6 一位后检测失败，返回码 1 | packaging/inspect.txt、crc-rejection.txt |

## 新增功能验证

- 独立 Python 生成器写出 29 个 PSD 用例，涵盖 RGB/CMYK 的 8、16、32 位合成，原始、ZIP 和 ZIP 预测、分层与损坏样本。单级组和剪贴合成匹配时保留结构，预览不匹配时回退。另用 psd-tools 1.28.0 读取输出的 structured.psd，强制重算图层，得到 RGBA (20, 180, 220, 65)，全图 768 个 Alpha 值一致。见 packaging/independent-psd.txt。未在 Photoshop 本体往返。
- 剪贴和隐藏组各输出一份 16 位带 ICC 的 RGBA TIFF，检查透明背景和半透明样本。浮点 TIFF 曝光测试读取到 1.25 提高至 2.50，底层数据保留。组显隐、颜色叠加、文字间距、路径手柄、吸附开关和参考线均有对应的像素或工程检查。
- 输入鼠标消息验证钢笔节点、曲线手柄、转选区、修复画笔及撤销。修复样本源值 72，源背景 50，目标背景 110，修复结果 132。四角透视测试覆盖恒等映射、梯形、交叉角点拒绝和撤销。透视对话框输入与所有字体的视觉效果尚未人工穷举。
- 测试文档可检索到 133 条命令，数量随菜单状态变化。文件夹批次测试包含中文 RXP、透明 PNG、JPEG、损坏输入、同名保护、文件间取消及活动工程与历史不变。取消用回调模拟，未人工点击系统进度窗或进行千文件压力测试。

## 同机性能对照

执行顺序为 2.0.0、2.1.0、2.1.0、2.0.0。每项剔除预热后合并两次的样本取中位数，单位为毫秒。100 个对应样本的画布或结果校验值相同。原始数据见 packaging/ 下的 base-A、local-A、local-B、base-B 四份 CSV，另附 summary.csv。整机负载存在波动，数值只反映这两轮测量。

| 任务 | 每版样本 | 2.0.0 | 2.1.0 | 耗时变化 |
|---|---:|---:|---:|---:|
| 4K 小层微移 | 40 | 4.042 | 3.553 | −12.08% |
| 示例移动 | 10 | 46.949 | 48.233 | +2.74% |
| 4K 五满层移动 | 10 | 184.509 | 158.780 | −13.94% |
| 4K 四层带蒙版移动 | 10 | 148.104 | 158.567 | +7.06% |
| 半径 1 模糊 | 10 | 43.722 | 44.909 | +2.72% |
| 半径 12 模糊 | 10 | 45.701 | 44.717 | −2.15% |
| 半径 60 模糊 | 10 | 57.718 | 61.002 | +5.69% |

1 MB 按 1,000,000 字节计算。工作集与私有提交不可相加。未实测真实断电、磁盘写满、所有相机和第三方 PSD、实体印刷、独立用户研究或市场需求。自有软件许可、签名和销售尚未确定。详见源码包内 docs/commercial-review.md。

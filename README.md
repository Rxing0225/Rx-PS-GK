<div align="center">

# Rx-PS

**Windows 离线图像编辑器**

解压即用 · 中文界面 · 分层 PSD · 无需账号

**[下载 Windows x64 免安装版 ↓](https://github.com/Rxing0225/Rx-PS/releases/download/v1.1.0/Rx-PS-1.1.0-Windows-x64.zip)**　 · 　[图文教程](docs/guide.md)　 · 　[版本与校验值](https://github.com/Rxing0225/Rx-PS/releases/tag/v1.1.0)　 · 　[编译源码](docs/build.md)

</div>

[![标准工作区。左侧工具栏，中央为内置的八层暮色湖景，右侧是颜色和图层面板](docs/images/standard.png)](docs/guide.md)

想给照片调色、把两张图合在一起，或临时改一份分层 PSD？下载后解压整个文件夹，双击 **图像编辑器.exe**。图片在本机处理，断网也能用。压缩包里的 **快速上手.html** 可以离线查阅。

> [!TIP]
> 直接使用请下载上方的 **Windows x64 免安装版**。GitHub 的绿色 Code 按钮和 Release 里的 Source code 提供源码，需要自行编译。

## 用一张晚霞试试

打开软件就有一张分成八层的湖景。试着把鸟群移到落日前，再单独提亮天空。山脊和湖面的颜色会保留下来。

| ① 移动飞鸟 | ② 调亮天空 | ③ 查看全图 |
| :--- | :--- | :--- |
| [![移动工具选中飞鸟](docs/images/birds.png)](docs/images/birds.png) | [![曲线中间调改为 160](docs/images/curves.png)](docs/images/curves.png) | [![收起面板后的构图](docs/images/focus.png)](docs/images/focus.png) |
| 选中「飞鸟」层，按 `V` 拖动鸟群。 | 选「暮色 · 天光」，按 `Ctrl + M`，把中间调改到 160，按回车。 | 按 `Tab` 收起面板，再按一次返回。 |

**[跟着大图做一遍 →](docs/guide.md)**　 [下载练习完成稿 PSD](https://github.com/Rxing0225/Rx-PS/releases/download/v1.1.0/Rx-PS-evening.psd)

## 选择工作区

- **标准**　画笔、取色、图层和混合模式同时可用。用选区加蒙版，可以保留原始像素，随时修改遮挡范围。
- **修图**　右侧展示亮度直方图。可以快速打开明暗、色阶、曲线、色相、平衡和黑白调整。
- **专注**　收起两侧面板，留出更多画布空间。滚轮围绕指针缩放，按住空格拖动画布。

按 `F7` 切换布局，按 `F6` 切换深松、暖白和石墨三种配色。两者可自由组合，配色不影响导出。

## 选对保存方式

| 想做什么 | 操作 | 得到什么 |
| --- | --- | --- |
| 以后还要改图层 | `Ctrl + S` 保存，`Ctrl + Shift + S` 另存 | 分层 PSD |
| 发图或保留透明背景 | `Ctrl + Shift + E` 导出 | PNG、JPEG、BMP 或 TIFF，透明背景建议选 PNG |
| 把另一张图放进当前工程 | `Ctrl + Shift + O` 或按住 Shift 拖入 | 新的像素图层 |

> [!IMPORTANT]
> 适合 **8 位 RGB 像素图层**。复杂 PSD 可能只显示合成预览或丢失效果，请保留原件并另存副本。文字会栅格化，智能对象、调整图层、图层组和 CMYK 工作流无法原样保留。当前版本没有自动恢复。

## 内存实测

Windows 11 x64 本机测试中，界面测试程序完成 4K 绘画导出、系统文件对话框和 3600 万像素读写，单进程工作集峰值为 **89.74 MB**。应用会把部分图块暂存到磁盘。点窗口底部的内存数字，可以查看当前电脑上的限制状态。

这是一次测试结果。不同机器、解码器和工程的占用会变化，无法保证所有场景都低于 100 MB。[查看测试数据与使用限制](docs/performance.md)

---

[操作与快捷键](docs/guide.md)　·　[源码结构与回归测试](docs/build.md)　·　[反馈问题](https://github.com/Rxing0225/Rx-PS/issues)

反馈时请说明 Windows 版本、图片格式、尺寸、图层数和复现步骤。请勿提交含隐私信息的原图或截图。

[← 返回首页](../README.md)　 / 　[查看测试数据](performance.md)

# 在 Windows 上编译

仓库提供 C++17 源码、应用图标、测试入口和图文教程。直接使用可前往 [Releases](https://github.com/Rxing0225/Rx-PS/releases/tag/v1.1.0) 下载 Windows x64 免安装包。

## 生成应用

准备 Visual Studio 2022 或其生成工具，安装「使用 C++ 的桌面开发」中的 MSVC x64 编译器和 Windows SDK。已验证的组合为 MSVC 14.44、Windows SDK 10.0.22621 和 Windows 11 x64。

在 **x64 Native Tools Command Prompt for VS 2022** 中进入仓库根目录，然后运行以下命令。

```bat
build.cmd
build\Editor.exe
```

脚本通过 `rc.exe` 编译图标与版本信息，再用 `cl.exe` 生成静态链接 C++ 运行库的程序。图形界面使用 Win32、GDI、GDI+ 和 Windows Imaging Component。发布时将 `Editor.exe` 复制为 `图像编辑器.exe`，将 `docs/offline.html` 复制为 `快速上手.html`，再把 `docs/images` 文件夹放到两者旁边。

## 回归测试

测试会写出固定名称的图像和日志。请在全新的空目录运行，避免覆盖同名文件。测试程序使用 Windows 图形子系统，命令行通过 `start /wait` 等待它们退出。运行界面测试前先跑核心测试，保留其生成的 `4k.png`。

```bat
build.cmd test
build.cmd ui
build.cmd guide
mkdir checks
cd checks
start "" /wait ..\build\CoreTest.exe
type results.txt
start "" /wait ..\build\UiTest.exe
type ui-test.txt
start "" /wait ..\build\Guide.exe
echo %errorlevel%
cd ..
```

- **CoreTest** 检查分层 PSD、蒙版、混合模式、透明度、像素往返、滤镜、撤销和多种图片格式。`results.txt` 末行应为 `PASS`。
- **UiTest** 在桌面会话中切换布局、测试鼠标操作、打开并取消系统文件对话框，最后验证 3600 万像素图片的读写和内存。测试期间请勿操作测试窗口。`ui-test.txt` 末行应为 `PASS`。
- **Guide** 用内置示例移动飞鸟、调亮天空，生成教程的五张截图、`evening.psd` 和 `evening.png`。退出码 0 表示示例通过了图层数及像素抽查。屏幕尺寸与缩放比例会影响截图的实际分辨率。

## 源码导览

| 文件 | 负责内容 |
| --- | --- |
| [main.cpp](../src/main.cpp) | 入口、窗口消息、启动与关闭 |
| [core.h](../src/core.h) | 分块暂存、写时复制、图层合成、历史记录和内存限制 |
| [io.h](../src/io.h) | PSD、PackBits、WIC 编解码与保存 |
| [edit.h](../src/edit.h) 和 [extras.h](../src/extras.h) | 选择、绘画、变换、调色、剪贴板、文字与内置示例 |
| [draw.h](../src/draw.h)、[chrome.h](../src/chrome.h)、[panels.h](../src/panels.h) | 窗口绘制、工具栏、图层面板和直方图 |
| [form.h](../src/form.h)、[commands.h](../src/commands.h)、[input.h](../src/input.h) | 偏好、对话框、菜单、键盘和鼠标输入 |
| [test.h](../src/test.h)、[uitest.h](../src/uitest.h)、[guide.h](../src/guide.h) | 测试和教程复现入口，普通编译不启用 |

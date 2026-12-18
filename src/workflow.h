#pragma once
struct CanvasPreset {
    const wchar_t* label;
    int width, height;
};
constexpr CanvasPreset canvasPresets[] = {{L"自定义", 0, 0},
                                          {L"商品主图 · 800 × 800", 800, 800},
                                          {L"正方形 · 1080 × 1080", 1080, 1080},
                                          {L"详情页 · 750 × 1500", 750, 1500},
                                          {L"竖版社媒 · 1080 × 1920", 1080, 1920},
                                          {L"横版 · 1920 × 1080", 1920, 1080},
                                          {L"4K UHD · 3840 × 2160", 3840, 2160}};
struct ExportPreset {
    const wchar_t* label;
    const wchar_t* suffix;
    int quality;
};
constexpr ExportPreset exportPresets[] = {{L"透明 PNG · 8 位", L".png", 0},
                                          {L"商城 JPEG · 品质 90，白底", L".jpg", 90},
                                          {L"小文件 JPEG · 品质 75，白底", L".jpg", 75}};
Str chooseFolder(const wchar_t* title = L"选择批量导出文件夹") {
    Com<IFileOpenDialog> dialog;
    ok(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(dialog.out())));
    ok(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                          FOS_DONTADDTORECENT));
    ok(dialog->SetTitle(title));
    auto result = dialog->Show(win);
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return {};
    ok(result);
    Com<IShellItem> item;
    ok(dialog->GetResult(item.out()));
    PWSTR name = nullptr;
    ok(item->GetDisplayName(SIGDN_FILESYSPATH, &name));
    unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(name, CoTaskMemFree);
    return path.get();
}
struct BatchOutcome {
    int written = 0, stopped = 0;
    vector<Str> rows;
};
BatchOutcome exportTabs(Str directory, int presetIndex) {
    BatchOutcome outcome;
    auto& preset = exportPresets[presetIndex];
    int initial = activeTab;
    for (int index = 0; index < tabCount; ++index) {
        auto label = tabTitle(index);
        Str name = stem(label).substr(0, 80);
        for (auto& ch : name)
            if (ch < 32 || wcschr(L"<>:\"/\\|?*", ch))
                ch = L'_';
        auto output = directory + L"\\" + num(index + 1) + L" - " + name + preset.suffix;
        try {
            switchTab(index);
            check(activeTab == index, L"文档暂时不能切换。");
            check(!originalDocument(output), L"与导入原件或打开的项目同名。");
            safeReplace(
                output, [&](const Str& tmp) { writeBitmap(tmp, preset.suffix, preset.quality); }, true);
            outcome.rows.push_back(L"已导出  " + leaf(output));
            ++outcome.written;
        } catch (const Error& e) {
            outcome.rows.push_back(L"未导出  " + leaf(output) + L" · " + e.msg);
            ++outcome.stopped;
        } catch (const bad_alloc&) {
            outcome.rows.push_back(L"未导出  " + leaf(output) + L" · 可用内存不足。");
            ++outcome.stopped;
        }
    }
    switchTab(initial);
    return outcome;
}
void batchDialog() {
    vector<Str> choices;
    for (auto& preset : exportPresets)
        choices.push_back(preset.label);
    vector<Field> fields{{L"输出预设", L"0", move(choices)}};
    if (!form(L"批量导出打开的文档", fields, L"输出 8 位 sRGB 合成副本，已有同名文件会保留。"))
        return;
    auto folder = chooseFolder();
    if (folder.empty())
        return;
    auto result = exportTabs(folder, number(fields[0].value, 0, int(size(exportPresets)) - 1));
    Str report = L"成功 " + num(result.written) + L" 份，未导出 " + num(result.stopped) + L" 份。";
    for (const auto& item : result.rows)
        report += L"\n\n" + item;
    message(report);
}
struct CommandChoice {
    int id;
    Str title;
    int rank = 0;
};
vector<CommandChoice> findCommands(Str term) {
    struct NamedCommand {
        int id;
        const wchar_t* name;
    };
    static constexpr NamedCommand available[] = {{NEW, L"新建画布 / 尺寸预设"},
                                                 {OPEN, L"打开图像或工程"},
                                                 {RECENT_FILES, L"最近打开"},
                                                 {SAVE, L"保存工程"},
                                                 {SAVEAS, L"另存分层工程"},
                                                 {RECOVERY_LIST, L"打开崩溃恢复副本"},
                                                 {SAVE_TEMPLATE, L"保存为工作流模板"},
                                                 {PSD_REPORT, L"PSD 兼容性报告"},
                                                 {MASTEROUT, L"高精度母版导出"},
                                                 {PSD_STRUCTURE, L"导出 PSD 组与剪贴结构"},
                                                 {PSDEXPORT, L"导出 PSD 像素副本"},
                                                 {EXPORT, L"导出图像 PNG JPEG"},
                                                 {BATCH_EXPORT, L"批量导出打开的文档"},
                                                 {TAB_COPY_LAYER, L"复制完整图层到其他文档"},
                                                 {RESIZE, L"图像大小 / 缩放"},
                                                 {CANVASSIZE, L"画布大小"},
                                                 {TRANSFORM, L"自由变换"},
                                                 {GRADEOBJ, L"智能对象显影 / RAW"},
                                                 {COLORSET, L"ICC 色彩管理与位深"},
                                                 {PROOFSET, L"配置软打样"},
                                                 {PROOFTOGGLE, L"切换软打样"},
                                                 {EFFECT + CURVES, L"曲线"},
                                                 {EFFECT + PHOTO_LOOK, L"照片预设 滤镜 调色"},
                                                 {MASK, L"添加蒙版"},
                                                 {COLOR_RANGE, L"颜色范围选区"},
                                                 {FEATHER_MASK, L"选区羽化为蒙版"},
                                                 {REFINE_SELECTION, L"扩张或收缩选区"},
                                                 {PARAGRAPH_SETTINGS, L"段落宽度与对齐 / 字距行距"},
                                                 {MAKE_GROUP, L"所选图层编组"},
                                                 {SELECT_GROUP, L"选中同组图层"},
                                                 {SHOW_GROUP, L"显示隐藏当前组"},
                                                 {BREAK_GROUP, L"取消编组"},
                                                 {COLOR_OVERLAY, L"图层样式 / 颜色叠加"},
                                                 {TOOL + HEAL, L"修复画笔"},
                                                 {TOOL + PEN_TOOL, L"钢笔路径"},
                                                 {PATH_SELECT, L"闭合路径转选区"},
                                                 {PATH_CLEAR, L"清空工作路径"},
                                                 {PERSPECTIVE, L"四角透视副本"},
                                                 {TOGGLE_CLIPPING, L"剪贴至下方基底 / 剪贴蒙版"},
                                                 {ADD_EXPOSURE, L"新建曝光调整层"},
                                                 {EDIT_EXPOSURE, L"编辑曝光调整"},
                                                 {STAMPVISIBLE, L"盖印可见图层"},
                                                 {CENTERLAYER, L"图层居中"},
                                                 {EDITTYPE, L"编辑文字"},
                                                 {FONTNAME, L"系统字体预览"},
                                                 {EDIT_GUIDES, L"参考线"},
                                                 {ALIGN_LAYERS, L"图层对齐与分布"},
                                                 {FIT, L"适合窗口"},
                                                 {ACTUAL, L"实际像素"},
                                                 {HELP, L"快速上手"}};
    auto normalize = [](Str s) {
        s = lower(s);
        s.erase(remove_if(s.begin(), s.end(), [](wchar_t c) {
            return iswspace(c) || c == '+' || c == L'·' || c == L'…';
        }), s.end());
        return s;
    };
    term = normalize(move(term));
    vector<CommandChoice> result;
    auto add = [&](int id, Str label) {
        Str keys = label;
        for (auto& extra : available)
            if (extra.id == id)
                keys += Str(L" ") + extra.name;
        switch (id) {
        case EFFECT + PHOTO_LOOK: keys += L" Camera Raw Lightroom ACR 风格 调色预设 yushe tiaose lvjing zhaopian"; break;
        case EFFECT + CURVES: keys += L" curves 提亮 quxian"; break;
        case EFFECT + HSL: keys += L" HSL hue saturation sexiang baohedu"; break;
        case EFFECT + LEVEL: keys += L" levels sejie"; break;
        case TRANSFORM: keys += L" transform 旋转 缩放 ziyou bianhuan ziyoubianhuan suofang"; break;
        case PERSPECTIVE: keys += L" 透视变形 扭曲 perspective toushi sijiaotoushi"; break;
        case TOOL + WAND: keys += L" magic wand 抠图 mobang koutu"; break;
        case TOOL + PEN_TOOL: keys += L" pen 抠图 gangbi"; break;
        case TOOL + PICK: keys += L" eyedropper 取色 xiguan quse"; break;
        case TOOL + BRUSH: keys += L" brush 笔刷 huabi"; break;
        case TOOL + TEXTTOOL: keys += L" text type 打字 wenzi dazi"; break;
        case TOOL + OVALSEL: keys += L" Shift+M 椭圆选区 tuoyuan"; break;
        case TOOL + RECTSEL: keys += L" 矩形选区 marquee xuanqu juxing"; break;
        case MASK: keys += L" layer mask 抠图 mengban"; break;
        case EXPORT: keys += L" export 导出图片 jpg daochu"; break;
        case RESIZE: keys += L" resize image size 改尺寸 tuxiangdaxiao"; break;
        case UNDO: keys += L" undo 撤回 chexiao chehui"; break;
        case EDGE_MASK: keys += L" koutu bianyuan 抠图 选择并遮住 refine edge select and mask"; break;
        case TOOL + HEAL: keys += L" xiufu xiufuhuabi heal"; break;
        case TOOL + MOVE: keys += L" yidong move"; break;
        case TOOL + CROP: keys += L" caijian crop"; break;
        case DOCK_COLOR: keys += L" yanse color"; break;
        case DOCK_PHOTO: keys += L" xiutu photo"; break;
        case DOCK_DESIGN: keys += L" sheji design"; break;
        case CUSTOM_KEYS: keys += L" kuaijiejian shortcut"; break;
        case PREFLIGHT: keys += L" daochujiancha preflight"; break;
        case SAVED_LOOK: keys += L" shoucang favorites"; break;
        case MAKE_GROUP: keys += L" bianzu group"; break;
        case ALIGN_LAYERS: keys += L" duiqi align"; break;
        }
        if (normalize(keys).find(term) == Str::npos)
            return;
        if (none_of(result.begin(), result.end(), [&](auto& c) { return c.id == id; })) {
            replace(label.begin(), label.end(), L'\t', L' ');
            auto tail = normalize(label.substr(label.rfind(L' ') + 1));
            int rank = term.empty() ? 0 : tail == term ? 3 : normalize(label).find(term) != Str::npos ? 2 : 1;
            result.push_back({id, move(label), rank});
        }
    };
    for (int i = 0; i < 9; ++i)
        menuItems(i, [&](int id, Str label, bool enabled = true, bool = false) {
            if (enabled && id && id != COMMAND_SEARCH)
                add(id, Str(i < 8 ? menus[i] : L"混合模式") + L" · " + label);
        });
    for (int i = 0; i < TOOLCOUNT; ++i)
        add(TOOL + i, Str(L"工具 · ") + toolNames[i] + L"  " + wchar_t(shortcuts[i]));
    add(FONTNAME, L"系统字体预览");
    add(TAB_NEXT, L"切换到下一文档 Ctrl+Tab");
    add(TAB_PREV, L"切换到上一文档 Ctrl+Shift+Tab");
    for (int i = 0; i < studio::lookCount; ++i) {
        int group = studio::lookPosition(i) / 4;
        add(LOOK_FIRST + i, Str(L"预设 · ") + studio::lookGroups[group].name + L" · " + studio::photoLooks[i].name);
    }
    stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.rank > b.rank; });
    return result;
}
#include "search.h"

#include <shlobj.h>
vector<Str> folderInputs(const Str& root) {
    WIN32_FIND_DATAW info{};
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &info);
    check(h != INVALID_HANDLE_VALUE, L"无法读取输入文件夹。");
    struct Close {
        HANDLE h;
        ~Close() { FindClose(h); }
    } scope{h};
    vector<Str> files;
    do {
        if (info.dwFileAttributes &
            (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_HIDDEN |
             FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_OFFLINE))
            continue;
        Str suffix = ext(info.cFileName);
        if (suffix == L".png" || suffix == L".jpg" || suffix == L".jpeg" || suffix == L".bmp" ||
            suffix == L".tif" || suffix == L".tiff" || suffix == L".rxp") {
            check(files.size() < 1000, L"一次最多转换 1000 个文件，请分批选择。");
            files.emplace_back(info.cFileName);
        }
    } while (FindNextFileW(h, &info));
    check(GetLastError() == ERROR_NO_MORE_FILES, L"输入列表读取不完整，未开始转换。");
    sort(files.begin(), files.end());
    return files;
}
template <class Continue>
BatchOutcome convertFolder(const Str& from, const Str& to, int presetIndex, const vector<Str>& files,
                           Continue proceed, int recipe = -1, int amount = 100) {
    check(recipe >= -1 && recipe < studio::lookCount && amount >= 0 && amount <= 100,
          L"请检查预设和强度。");
    check(!sameDocument(from, to), L"请选择不同的输出文件夹。");
    const auto& preset = exportPresets[presetIndex];
    BatchOutcome outcome;
    for (int i = 0; i < int(files.size()); ++i) {
        const auto& name = files[i];
        if (!proceed(i, name))
            break;
        auto target = to + L"\\" + name + preset.suffix;
        try {
            check(!protectedExport(target), L"与已打开的工程或原件同名。");
            auto source = from + L"\\" + name;
            auto before = fileRevision(source);
            check(before.state == FileRevision::Present, L"输入文件不可用。");
            auto data = studio::load(source);
            check(sameRevision(before, fileRevision(source)), L"文件读取期间已改变。");
            safeReplace(
                target, [&](const Str& tmp) { writeBitmap(tmp, preset.suffix, preset.quality, &data, recipe, amount); },
                true);
            ++outcome.written;
        } catch (const Error& e) {
            outcome.rows.push_back(name + L" · " + e.msg);
            ++outcome.stopped;
        } catch (const bad_alloc&) {
            outcome.rows.push_back(name + L" · 内存不足");
            ++outcome.stopped;
        }
    }
    return outcome;
}
void folderDialog() {
    auto from = chooseFolder(L"选择输入目录 · 当前层 PNG、JPEG、BMP、TIFF、RXP");
    if (from.empty())
        return;
    auto files = folderInputs(from);
    check(!files.empty(), L"没有可处理的 PNG、JPEG、BMP、TIFF 或 RXP。");
    vector<Str> choices;
    for (auto& p : exportPresets)
        choices.emplace_back(p.label);
    vector<Str> recipes{L"不调色"};
    for (int i = 0; i < studio::lookCount; ++i)
        recipes.push_back(Str(favorites[i] ? L"★ " : L"") + studio::photoLooks[i].name);
    vector<Field> fields{{L"输出预设", L"0", move(choices)},
                         {L"整图调色", L"0", move(recipes)}, {L"调色强度 (%)", L"100"}};
    if (!form(L"转换 " + num(int(files.size())) + L" 个磁盘文件", fields,
              L"8 位 sRGB，TIFF 仅首页。默认不调色，同名文件跳过。"))
        return;
    auto to = chooseFolder();
    if (to.empty())
        return;
    BatchOutcome result;
    {
        Com<IProgressDialog> progress;
        ok(CoCreateInstance(CLSID_ProgressDialog, nullptr, CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(progress.out())));
        progress->SetTitle(L"批量转换 · 同名保留");
        progress->SetCancelMsg(L"正在完成当前文件…", nullptr);
        ok(progress->StartProgressDialog(win, nullptr, PROGDLG_MODAL | PROGDLG_AUTOTIME, nullptr));
        struct Stop {
            IProgressDialog* value;
            ~Stop() { value->StopProgressDialog(); }
        } stop{progress};
        result = convertFolder(from, to, number(fields[0].value, 0, int(size(exportPresets)) - 1), files,
                               [&](int i, const Str& file) {
                                   progress->SetLine(1, file.c_str(), TRUE, nullptr);
                                   progress->SetProgress(i, DWORD(files.size()));
                                   return !progress->HasUserCancelled();
                               }, number(fields[1].value, 0, studio::lookCount)-1,
                               number(fields[2].value, 0, 100));
    }
    Str text = L"成功 " + num(result.written) + L" 份，跳过或失败 " + num(result.stopped) +
               L" 份，未处理 " + num(int(files.size()) - result.written - result.stopped) + L" 份。";
    for (int i = 0; i < min(8, result.stopped); ++i)
        text += L"\n\n" + result.rows[i];
    if (result.stopped > 8)
        text += L"\n仅列出前 8 个问题。";
    message(text);
}

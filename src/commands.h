#pragma once
#include "draw.h"
void focusLayer() {
    if (historyTab || visibleRows <= 0) {
        scrollY = 0;
        return;
    }
    int k = int(doc.layers.size()) - doc.cur - 1;
    scrollY = max(0, min(scrollY, k));
    if (k >= scrollY + visibleRows)
        scrollY = max(0, k - visibleRows + 1);
}
void changed(bool refit = false) {
    if (refit)
        fit();
    focusLayer();
    titleBar();
    refresh();
}
#include "recovery.h"
#include "documents.h"
bool originalDocument(const Str& path) {
    int other = findTab(path);
    if (sameDocument(path, protectedPSD) || (other >= 0 && other != activeTab))
        return true;
    for (int i = 0; i < tabCount; ++i)
        if (i != activeTab && sameDocument(path, tabs[i].protectedPath))
            return true;
    return false;
}
bool protectedExport(const Str& path) {
    return originalDocument(path) || sameDocument(path, project);
}
#include "preflight.h"
#include "studio_ui.h"
void writeWithBackup(const Str& path, const FileRevision& revision, FileRevision* written = nullptr) {
    check(revision.state != FileRevision::Unavailable, L"无法读取目标信息，请选择其他工程文件名。");
    // The save dialog explicitly confirms a replacement, including Save As to an existing project.
    if (revision.state == FileRevision::Present) {
        auto backup = path + L".previous." + uniqueSuffix() + ext(path);
        check(!sameDocument(path, backup) && findTab(backup) < 0, L"备份位置与已打开的文档冲突。");
        safeReplace(backup, [&](const Str& tmp) {
            check(CopyFileW(path.c_str(), tmp.c_str(), FALSE), L"无法创建上一版备份，当前工程未覆盖。");
            check(sameRevision(revision, fileRevision(path)), projectConflict);
        }, true);
    }
    saveFile(path, 92, nullptr, &revision, written);
}
bool saveProjectAsPath(const Str& path) {
    check(!originalDocument(path), L"此路径是导入原件或其他打开的文档，请选择另一个文件名。");
    auto revision = fileRevision(path);
    if (sameDocument(path, project)) {
        check(sameRevision(projectRevision, revision), projectConflict);
        if (!dirty())
            return true;
    }
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    writeWithBackup(path, revision, &projectRevision);
    project = path;
    origin = path;
    rememberFile(path);
    saved = doc.id;
    recovery::active.clearOwned();
    notice(L"已保存分层工程    " + leaf(path));
    titleBar();
    return true;
}
bool saveProject(bool as = false) {
    auto path = as || project.empty() || (studio::special(doc) && ext(project) != L".rxp")
                    ? pathDialog(3) : project;
    return !path.empty() && saveProjectAsPath(path);
}
bool replaceDoc() {
    if (!dirty())
        return true;
    int ans = ask(L"先保存当前分层工程吗？\n\n选择“否”将放弃未保存的修改。", MB_YESNOCANCEL);
    return ans == IDNO || (ans == IDYES && saveProject());
}
void fresh(Doc d, Str name) {
    install(move(d), name);
    projectRevision = {};
    protectedPSD.clear();
    compatibilityReport.clear();
    studio::proofRaster.off();
    srcX = srcY = -1;
    scrollY = 0;
    historyTab = false;
    changed(true);
}
void storeTab(int index) noexcept {
    auto& slot = tabs[index];
    slot.data = move(doc);
    slot.undoSteps.swap(past);
    slot.redoSteps.swap(future);
    slot.path.swap(project);
    slot.source.swap(origin);
    slot.protectedPath.swap(protectedPSD);
    slot.report.swap(compatibilityReport);
    slot.projectRevision = projectRevision;
    slot.savedVersion = saved;
    slot.scroll = scrollY;
    slot.stampX = srcX;
    slot.stampY = srcY;
    slot.showHistory = historyTab;
    slot.scale = zoom;
    slot.panX = ox;
    slot.panY = oy;
    slot.recovery.swap(recovery::active);
}
void restoreTab(int index, Grid cache, vector<unsigned char> validity) {
    auto& slot = tabs[index];
    doc = move(slot.data);
    past.swap(slot.undoSteps);
    future.swap(slot.redoSteps);
    project.swap(slot.path);
    origin.swap(slot.source);
    protectedPSD.swap(slot.protectedPath);
    compatibilityReport.swap(slot.report);
    projectRevision = slot.projectRevision;
    saved = slot.savedVersion;
    scrollY = slot.scroll;
    srcX = slot.stampX;
    srcY = slot.stampY;
    historyTab = slot.showHistory;
    zoom = slot.scale;
    ox = slot.panX;
    oy = slot.panY;
    recovery::active.swap(slot.recovery);
    slot = {};
    flat = move(cache);
    valid.swap(validity);
    studio::proofRaster.off();
    movingLayer = overLayer = -1;
    movingRow = holdingSpace = false;
    xf.reset();
    activeTab = index;
    layout();
}
void switchTab(int index) {
    if (index < 0 || index >= tabCount || index == activeTab || pending || drag || previewActive)
        return;
    auto& next = tabs[index].data;
    Grid cache(next.w, next.h);
    vector<unsigned char> validity(cache.data.size());
    storeTab(activeTab);
    restoreTab(index, move(cache), move(validity));
    changed();
}
bool reuseStartPage() { return tabCount == 1 && startPage && !dirty(); }
void checkTabSpace() {
    check(reuseStartPage() || tabCount < tabLimit, L"已打开 6 个文档，请先关闭一个标签。");
}
void newTab(Doc data, Str name, Str savedPath = {}, FileRevision revision = {}) {
    checkTabSpace();
    Grid cache(data.w, data.h);
    vector<unsigned char> validity(cache.data.size());
    if (!reuseStartPage()) {
        storeTab(activeTab);
        activeTab = tabCount++;
    }
    doc = move(data);
    past.clear();
    future.clear();
    origin.swap(name);
    project.swap(savedPath);
    projectRevision = revision;
    saved = doc.id = ++serial;
    flat = move(cache);
    valid.swap(validity);
    protectedPSD.clear();
    compatibilityReport.clear();
    studio::proofRaster.off();
    scrollY = 0;
    srcX = srcY = -1;
    historyTab = false;
    startPage = false;
    layout();
    changed(true);
}
void closeTab() {
    if (!replaceDoc())
        return;
    if (tabCount == 1) {
        auto home = demo();
        recovery::active.clearOwned();
        fresh(move(home), L"分层示例");
        startPage = true;
        return;
    }
    const int old = activeTab;
    int next = old == tabCount - 1 ? old - 1 : old + 1;
    Grid cache(tabs[next].data.w, tabs[next].data.h);
    vector<unsigned char> validity(cache.data.size());
    recovery::active.clearOwned();
    restoreTab(next, move(cache), move(validity));
    for (int i = old; i + 1 < tabCount; ++i)
        tabs[i] = move(tabs[i + 1]);
    tabs[--tabCount] = {};
    activeTab = min(old, tabCount - 1);
    layout();
    changed();
}
bool closeAllTabs() {
    int previous = activeTab;
    for (int i = 0; i < tabCount; ++i) {
        if (i == activeTab ? !dirty() : tabs[i].data.id == tabs[i].savedVersion)
            continue;
        switchTab(i);
        if (!replaceDoc()) {
            switchTab(previous);
            return false;
        }
    }
    recovery::active.clearOwned();
    for (int i = 0; i < tabCount; ++i)
        tabs[i].recovery.clearOwned();
    return true;
}
void copyLayerTo(int index) {
    check(index >= 0 && index < tabCount && index != activeTab, L"请选择其他文档。");
    auto& destination = tabs[index].data;
    check(destination.w == doc.w && destination.h == doc.h, L"复制完整图层需要两个画布的尺寸相同。不同尺寸可用复制像素后粘贴。");
    Layer layer = doc.layer();
    layer.clipped = false;
    layer.group.clear();
    layer.groupHidden = false;
    check(destination.layers.size() < 40, L"目标文档的图层数已达上限。");
    switchTab(index);
    beginEdit(L"跨文档复制图层");
    doc.add(move(layer));
    commit();
    changed();
}
void writeWorkflowTemplate(const Str& path) {
    check(ext(path) == L".rxpt", L"模板请用 .rxpt 扩展名。");
    check(fileRevision(path).state == FileRevision::Missing, L"模板已存在或目标无法读取，请换一个文件名。");
    safeReplace(path, [&](const Str& tmp) { studio::writeProject(tmp); }, true);
}
void openPath(Str path, bool asLayer = false, bool asObject = false) {
    if (path.empty())
        return;
    path = absolutePath(path);
    if (ext(path) == L".rxpt") {
        check(!asLayer, L"请用文件菜单的“打开”从工作流模板新建文档。");
        checkTabSpace();
        SetCursor(LoadCursor(nullptr, IDC_WAIT));
        auto data = studio::readProject(path);
        newTab(move(data), stem(path) + L" - 模板副本.rxp");
        protectedPSD = path;
        saved = 0;
        rememberFile(path);
        changed();
        return;
    }
    if (!asLayer) {
        int existing = findTab(path);
        if (existing >= 0) {
            switchTab(existing);
            return;
        }
        checkTabSpace();
    }
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    bool psd = ext(path) == L".psd";
    const bool nativeProject = !asLayer && ext(path) == L".rxp";
    const auto revision = nativeProject ? fileRevision(path) : FileRevision{};
    Doc d = studio::load(path);
    if (nativeProject && revision.state == FileRevision::Present)
        check(sameRevision(revision, fileRevision(path)), L"读取期间工程文件发生变化，请重新打开。");
    if (asLayer && (asObject || studio::special(d) || ext(path) == L".rxp")) {
        studio::Object o;
        if (d.layers.size() == 1 && d.layer().img.obj && ext(path) != L".rxp" && !d.layer().mask.w &&
            d.layer().visible && d.layer().opacity == 255) {
            o = *d.layer().img.obj;
            double k = min({1., doc.w / double(d.w), doc.h / double(d.h)});
            o.matrix =
                studio::Affine{k, 0, 0, k, floor((doc.w - d.w * k) * .5), floor((doc.h - d.h * k) * .5)}
                    .after(o.matrix);
        } else {
            auto s = studio::mergedSource(d, studio::outputOf(d), stem(path));
            o = studio::center(s, doc.w, doc.h, true);
        }
        Layer l(stem(path), doc.w, doc.h);
        l.img = studio::preview(o, doc.w, doc.h);
        beginEdit(L"置入智能对象");
        doc.add(move(l));
        if (!doc.output && o.source->bits > 8)
            doc.output = make_shared<studio::Output>(studio::Output{studio::srgb(), o.source->bits});
        commit();
        historyTab = false;
        changed();
        return;
    }
    if (asLayer) {
        Grid im;
        if (!psd)
            im = move(d.layer().img);
        else {
            im = Grid(d.w, d.h);
            im.each(im.area(), [&](int x, int y, P& p) { p = d.pix(x, y); });
        }
        place(move(im), stem(path));
        changed();
    } else {
        bool canOverwrite = nativeProject && revision.state == FileRevision::Present;
        newTab(move(d), path, canOverwrite ? path : Str(), revision);
        if (!canOverwrite)
            protectedPSD = path;
        rememberFile(path);
        if (psd) {
            compatibilityReport = L"PSD · " + num(psdReport.bits) + L" 位 " +
                                  (psdReport.mode == 4 ? L"CMYK" : L"RGB") +
                                  L"\n嵌入 ICC · " + (psdReport.hasICC ? L"有" : L"未读到") +
                                  L"\n读取方式 · " + (psdReport.fallback ? L"合成预览" : L"可读像素图层") +
                                  L"\n已解码 ZIP 通道 · " + num(psdReport.zipChannels);
            auto loaded = inspectExport().summary;
            compatibilityReport += L"\n\n实际载入    " + loaded.substr(0, loaded.find(L"\n\n"));
            if (psdReport.groupMarkers || psdReport.clipLayers)
                compatibilityReport += L"\n检测到的组标记 · " + num(psdReport.groupMarkers) +
                                       L"\n检测到的剪贴图层 · " + num(psdReport.clipLayers);
            if (psdReport.editableGroups)
                compatibilityReport += L"\n单级穿透组 · 已核对合成，可继续编辑。";
            if (psdReport.editableClipping)
                compatibilityReport += L"\n剪贴关系 · 已按合成预览核对，可在 RXP 中继续编辑。";
            if (psdReport.limited || psdReport.fallback)
                compatibilityReport += L"\n部分编辑结构无法保留，请保留源 PSD。";
        }
        if (doc.layer().img.obj) {
            tool = MOVE;
            holdingSpace = false;
            notice(L"智能对象已就绪    双击缩略图显影    Ctrl+S 保存 RXP");
        }
    }
    if (psd && !asLayer && studio::special(doc)) {
        if (compatibility)
            message(L"此 PSD 已载入合成或兼容预览。未保留全部图层或效果，源文件受保护，请另存为 RXP。");
        else
            notice(L"已按嵌入 ICC 解释颜色，分层像素已置入为智能对象。");
    }
    if (psd && !asLayer && !studio::special(doc)) {
        if (compatibility)
            message(L"有些图层或效果无法完整还原，已读取可用的像素图层或合成预览。请核对画面并保存为新副"
                    L"本。");
        else
            notice(L"已载入 RGB 像素图层。首次保存默认另存副本。");
    }
}
bool recoveryTick() {
    if (!autoRecoveryPreference || pending || drag || previewActive || (win && !IsWindowEnabled(win)))
        return false;
    bool wrote = false;
    for (int i = 0; i < tabCount; ++i) {
        const bool selected = i == activeTab;
        const auto& data = selected ? doc : tabs[i].data;
        auto& snapshot = selected ? recovery::active : tabs[i].recovery;
        if (data.id == (selected ? saved : tabs[i].savedVersion)) {
            snapshot.clearOwned();
            continue;
        }
        wrote = recovery::write(snapshot, data, selected ? origin : tabs[i].source) || wrote;
    }
    return wrote;
}
void openRecovery() {
    vector<recovery::Entry> files;
    vector<Str> choices;
    for (auto& file : recovery::entries()) {
        if (!recovery::available(file.path))
            continue;
        SYSTEMTIME utc{}, local{};
        FileTimeToSystemTime(&file.modified, &utc);
        SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local);
        wchar_t date[45]{};
        swprintf_s(date, L"%04u-%02u-%02u %02u:%02u:%02u", unsigned(local.wYear), unsigned(local.wMonth),
                   unsigned(local.wDay), unsigned(local.wHour), unsigned(local.wMinute), unsigned(local.wSecond));
        auto name = stem(file.path);
        if (auto pos = name.rfind(L" {"); pos != Str::npos)
            name.resize(pos);
        choices.push_back(Str(date) + L"  " + name);
        files.push_back(move(file));
        if (files.size() >= 64)
            break;
    }
    if (choices.empty()) {
        message(L"暂无可打开的恢复副本。");
        return;
    }
    vector<Field> fields{{L"恢复副本", L"0", move(choices)}};
    if (!form(L"打开崩溃恢复副本", fields, L"请核对画面，再保存为一个新的 RXP 工程。"))
        return;
    checkTabSpace();
    const auto& file = files[number(fields[0].value, 0, int(files.size()) - 1)];
    recovery::Snapshot snapshot;
    snapshot.path = file.path;
    snapshot.lock = recovery::hold(file.path);
    check(snapshot.lock != INVALID_HANDLE_VALUE, L"该恢复文件正在使用。");
    snapshot.revision = fileRevision(file.path);
    check(snapshot.revision.state == FileRevision::Present, L"恢复副本已移动或无法读取。");
    auto data = studio::readProject(file.path);
    check(sameRevision(snapshot.revision, fileRevision(file.path)), L"读取时恢复副本发生变化，请重新选择。");
    auto name = stem(file.path);
    if (auto pos = name.rfind(L" {"); pos != Str::npos)
        name.resize(pos);
    newTab(move(data), name + L" - 已恢复.rxp");
    protectedPSD = file.path;
    saved = 0;
    snapshot.version = doc.id;
    recovery::active.swap(snapshot);
    changed();
}
void switchLayout(int index, bool persist = true) {
    int oldCx = S(view.x + view.w / 2), oldCy = S(view.y + view.h / 2);
    auto prev = dev(view);
    const double fitZoom =
        clamp(min((prev.w - S(56)) / double(doc.w), (prev.h - S(64)) / double(doc.h)), .005, 8.);
    bool fitView = abs(fitZoom - zoom) < .00001 &&
                   abs(ox - (prev.x + (prev.w - rnd(doc.w * zoom)) / 2)) < 2 &&
                   abs(oy - (prev.y + (prev.h - rnd(doc.h * zoom)) / 2)) < 2;
    dockFold[dockMode()] = folded;
    workspace = index;
    if (index != 2)
        prevWorkspace = index;
    dockPanel = dockMode();
    folded = dockFold[dockPanel];
    visibleRows = 0;
    hideUI = index == 2;
    layout();
    if (fitView)
        fit();
    else {
        ox += S(view.x + view.w / 2) - oldCx;
        oy += S(view.y + view.h / 2) - oldCy;
    }
    if (persist)
        preferences(true);
    if (!historyTab)
        scrollY = max(0, int(doc.layers.size()) - 1 - doc.cur);
    refresh();
}
P parseRGB(Str s) {
    if (!s.empty() && s[0] == L'#')
        s.erase(0, 1);
    check(s.size() == 6 && s.find_first_not_of(L"0123456789abcdefABCDEF") == Str::npos,
          L"请输入六位十六进制色值。");
    return P(wcstoul(s.c_str(), nullptr, 16)) | 0xff000000;
}
void setTool(int i);
#include "live_text.h"
void doEffect(int id) {
    if (id == LIGHT || id == LEVEL || id == HSL || id == BALANCE || id == CURVES || id == THRESH ||
        id == POSTER || id == PHOTO_LOOK) {
        if (hideUI)
            switchLayout(prevWorkspace, false);
        startPreview(id);
        notice(L"右侧调节参数，Enter 应用，Esc 取消");
        return;
    }
    int u = 0;
    if (id == BLUR || id == SHARP || id == MOSAIC || id == NOISE) {
        int hi = id == BLUR ? 60 : id == SHARP ? 300 : 255;
        int init = id == BLUR ? 3 : id == SHARP ? 40 : id == MOSAIC ? 16 : 18;
        vector<Field> f{{id == BLUR     ? L"半径 (px)"
                         : id == MOSAIC ? L"方块大小 (px)"
                                        : L"强度",
                         num(init)}};
        if (!form(effectNames[id], f, L"可输入范围   1 至 " + num(hi)))
            return;
        u = number(f[0].value, 1, hi);
    }
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    effect(id, u);
}
void setTool(int i) {
    tool = i;
    holdingSpace = false;
    notice(Str(toolNames[tool]) + L"     " + wchar_t(shortcuts[tool]));
    if (tool == PEN_TOOL)
        notice(L"单击加锚点，拖动拉出曲线，Ctrl 拖动移点，回车转为选区");
    if (tool == HEAL)
        notice(L"在像素层按 Alt 单击取样，再涂抹修复，保留目标透明度");
    if (tool == STAMP)
        notice(L"按住 Alt 单击设置仿制源，再拖动画笔");
}
void command(int id);
struct QuickChoice { int id; const wchar_t* name; };
const QuickChoice keyChoices[] = {
    {0, L"未分配"}, {TRANSFORM, L"自由变换"}, {NUM_TRANSFORM, L"数值变换"},
    {ALIGN_LAYERS, L"图层对齐"}, {MAKE_GROUP, L"编组"}, {MASK, L"添加蒙版"},
    {TOOL + WAND, L"魔棒"}, {TOOL + PEN_TOOL, L"钢笔"}, {TOOL + TEXTTOOL, L"文字"},
    {TOOL + HEAL, L"修复画笔"}, {EFFECT + CURVES, L"曲线"}, {EFFECT + HSL, L"色相与饱和度"},
    {EFFECT + PHOTO_LOOK, L"照片预设"}, {SAVED_LOOK, L"收藏的调色"}, {REPEAT_LOOK, L"上次调色"},
    {PREFLIGHT, L"导出检查"}, {MASTEROUT, L"导出母版"}, {DOCK_DESIGN, L"设计面板"},
    {DOCK_PHOTO, L"修图面板"}, {DOCK_COLOR, L"颜色面板"}, {WORK, L"标准模式"}, {WORK+1, L"修图模式"}
};
void configureKeys() {
    vector<Str> options;
    for (auto& entry : keyChoices)
        options.emplace_back(entry.name);
    vector<Field> fields;
    for (int i = 0; i < int(quickKeys.size()); ++i)
        fields.push_back({L"Ctrl + Alt + " + num(i+1), num(quickKeys[i] < int(options.size()) ? quickKeys[i] : 0), options});
    if (form(L"自定义快捷键", fields, L"两个工作区共用，原有快捷键继续有效。")) {
        for (size_t i = 0; i < quickKeys.size(); ++i)
            quickKeys[i] = number(fields[i].value, 0, int(options.size()) - 1);
        localOptions(true);
    }
}
template<class Item> void menuItems(int index, Item item) {
    auto sep = [&]() { item(0, L"", false); };
    switch (index) {
    case 0:
        item(NEW, L"新建…\tCtrl+N");
        item(OPEN, L"打开…\tCtrl+O");
        item(RECENT_FILES, L"最近打开…", !recentPaths.empty());
        item(TAB_CLOSE, L"关闭当前文档\tCtrl+W");
        item(TAB_COPY_LAYER, L"复制完整图层到其他文档…", tabCount > 1);
        item(RECOVERY_LIST, L"打开崩溃恢复副本…");
        item(RECOVERY_TOGGLE, L"自动保存恢复快照", true, autoRecoveryPreference);
        item(PSD_REPORT, L"PSD 兼容性报告…", !compatibilityReport.empty());
        item(PLACE, L"置入为图层…\tCtrl+Shift+O");
        item(PLACESTUDIO, L"置入智能对象…\tCtrl+Alt+O");
        item(DEMO, L"打开分层示例");
        sep();
        item(SAVE, L"保存工程…\tCtrl+S");
        item(SAVEAS, L"另存分层工程…\tCtrl+Shift+S");
        item(PRESERVE, L"保存 RXP 工程副本…");
        item(SAVE_TEMPLATE, L"保存为工作流模板…");
        item(PSD_STRUCTURE, L"导出 PSD 组与剪贴结构…", doc.hasGroups() || doc.hasClipping());
        item(PREFLIGHT, L"导出检查…");
        item(PSDEXPORT, L"导出 PSD 像素副本…");
        item(MASTEROUT, L"导出母版…\tCtrl+Alt+E");
        item(EXPORT, L"导出图像…\tCtrl+Shift+E");
        item(BATCH_FOLDER, L"批量转换文件夹…");
        item(BATCH_EXPORT, L"批量导出打开的文档…");
        sep();
        item(EXITAPP, L"退出\tAlt+F4");
        break;
    case 1:
        item(UNDO, L"撤销\tCtrl+Z", !past.empty());
        item(REDO, L"重做\tCtrl+Shift+Z", !future.empty());
        sep();
        item(CUT, L"剪切\tCtrl+X");
        item(COPY, L"复制\tCtrl+C");
        item(COPYALL, L"合并复制\tCtrl+Shift+C");
        item(PASTE, L"粘贴为图层\tCtrl+V");
        item(CLEAR, L"清除\tDel");
        sep();
        item(FILLFG, L"填充前景色\tAlt+Backspace");
        item(FILLBG, L"填充背景色\tCtrl+Backspace");
        item(TOOL + HEAL, L"修复画笔\tJ");
        item(PERSPECTIVE, L"四角透视副本…");
        item(TRANSFORM, L"自由变换\tCtrl+T");
        item(NUM_TRANSFORM, L"数值变换…");
        sep();
        item(CUSTOM_KEYS, L"自定义快捷键…");
        item(EMPTYHISTORY, L"清空历史记录");
        break;
    case 2:
        item(COLORSET, L"色彩管理与位深…");
        item(ASSIGNICC, L"指定智能对象 ICC…", bool(doc.layer().img.obj));
        item(SEPARATE, L"创建 CMYK 分色副本…");
        item(INKS, L"CMYK 分色调整…", doc.layer().img.obj && doc.layer().img.obj->input()->cmyk);
        item(OBJINFO, L"文档与色彩信息…");
        sep();
        for (int i = 0; i <= THRESH; i++)
            item(EFFECT + i, Str(effectNames[i]) + (i == LIGHT   ? L"…"
                                                    : i == HSL   ? L"…\tCtrl+U"
                                                    : i == LEVEL ? L"…\tCtrl+L"
                                                    : i == NEG   ? L"\tCtrl+I"
                                                                 : L""));
        item(EFFECT + BALANCE, L"色彩平衡…\tCtrl+B");
        item(EFFECT + CURVES, L"曲线…\tCtrl+M");
        sep();
        item(RESIZE, L"图像大小…\tCtrl+Alt+I");
        item(CANVASSIZE, L"画布大小…\tCtrl+Alt+C");
        item(CROPNOW, L"裁剪到选区", doc.sel.active());
        sep();
        item(CW, L"顺时针旋转 90°");
        item(CCW, L"逆时针旋转 90°");
        item(FLIPX, L"水平翻转");
        item(FLIPY, L"垂直翻转");
        break;
    case 3:
        item(ADD, L"新建图层\tCtrl+Shift+N");
        item(MAKE_GROUP, L"所选图层编组…\tCtrl+G");
        item(SELECT_GROUP, L"选中同组图层", !doc.layer().group.empty());
        item(SHOW_GROUP, L"显示当前组", !doc.layer().group.empty(), !doc.layer().group.empty() && !doc.layer().groupHidden);
        item(BREAK_GROUP, L"取消编组\tCtrl+Shift+G", !doc.layer().group.empty());
        item(COLOR_OVERLAY, L"图层样式 · 颜色叠加…", !doc.layer().adjustsExposure() && !doc.layer().locked,
             a(doc.layer().overlay) != 0);
        item(ADD_EXPOSURE, L"新建曝光调整层…", doc.layers.size() < 40);
        item(EDIT_EXPOSURE, L"编辑曝光调整…", doc.layer().adjustsExposure() && !doc.layer().locked);
        item(DUP, L"复制图层或选区\tCtrl+J");
        item(NATIVEFILL, L"新建浮点填充或渐变…");
        item(MAKEOBJ, L"转换为智能对象", !doc.layer().img.obj);
        item(GRADEOBJ, L"智能显影…\tCtrl+Enter", bool(doc.layer().img.obj));
        item(REPLACEOBJ, L"替换智能对象内容…", bool(doc.layer().img.obj));
        item(POPADJUST, L"移除最后一项智能调整",
             doc.layer().img.obj && !doc.layer().img.obj->adjustments.empty());
        item(RESETOBJ, L"还原源大小与显影", bool(doc.layer().img.obj));
        item(COPYRASTER, L"创建 8 位像素副本", bool(doc.layer().img.obj));
        item(EDITTYPE, L"编辑文字…\tCtrl+Enter", bool(doc.layer().img.type));
        item(PARAGRAPH_SETTINGS, L"段落宽度与对齐…", bool(doc.layer().img.type) && !doc.layer().locked);
        item(RASTERIZE, L"文字转为像素", bool(doc.layer().img.type));
        item(RENAME, L"重命名…\tF2");
        item(DEL, L"删除图层", doc.layers.size() > 1);
        sep();
        item(UP, L"上移图层\tCtrl+]", doc.cur + 1 < int(doc.layers.size()));
        item(DOWN, L"下移图层\tCtrl+[", doc.cur > 0);
        item(VIS, L"显示图层", true, doc.layer().visible);
        item(LOCKL, L"锁定图层", true, doc.layer().locked);
        sep();
        item(MASK, L"添加蒙版", !doc.layer().mask.w);
        item(APPLYMASK, L"应用蒙版和不透明度", doc.layer().mask.w != 0);
        item(DELMASK, L"移除蒙版", doc.layer().mask.w != 0);
        item(TOGGLE_CLIPPING, L"剪贴至下方基底", !doc.layer().locked && !doc.layer().adjustsExposure() &&
                 (doc.cur > 0 || doc.layer().clipped),
             doc.layer().clipped);
        item(CENTERLAYER, L"图层居中", !doc.sel.active() && !doc.masking);
        item(ALIGN_LAYERS, L"对齐与分布…", !doc.sel.active() && !doc.masking);
        item(STAMPVISIBLE, L"盖印可见图层\tCtrl+Alt+Shift+E");
        item(MERGE, L"向下合并\tCtrl+E", doc.cur > 0 && !doc.needsStackComposite());
        item(FLATTEN, L"合并可见图层并丢弃隐藏层");
        break;
    case 4:
        item(LOADALPHA, L"载入非透明像素\tCtrl+单击图层");
        item(ALL, L"全选\tCtrl+A");
        item(NONE, L"取消选择\tCtrl+D");
        item(INVERSE, L"反选\tCtrl+Shift+I");
        item(TOOL + PEN_TOOL, L"钢笔路径\tP");
        item(PATH_SELECT, L"闭合路径转选区", doc.path.size() >= 3);
        item(PATH_CLEAR, L"清空工作路径", !doc.path.empty());
        item(COLOR_RANGE, L"颜色范围…");
        item(REFINE_SELECTION, L"扩张或收缩选区…", doc.sel.active());
        item(FEATHER_MASK, L"选区羽化为蒙版…", doc.sel.active() && !doc.layer().mask.w);
        item(EDGE_MASK, L"边缘优化为蒙版…\tCtrl+Alt+R", doc.sel.active() && !doc.layer().mask.w &&
             !doc.layer().locked && doc.layer().shown() && !doc.layer().adjustsExposure());
        break;
    case 5:
        item(EFFECT + PHOTO_LOOK, L"照片预设…\tCtrl+Shift+A");
        item(SAVED_LOOK, L"收藏的调色…");
        item(REPEAT_LOOK, L"套用上次调色…", previousLook >= 0);
        sep();
        for (int i = BLUR; i <= POSTER; i++)
            item(EFFECT + i, effectNames[i]);
        break;
    case 6:
        item(DOCK_DESIGN, L"设计面板", true, !folded && dockPanel == 0 && !hideUI);
        item(DOCK_PHOTO, L"修图面板", true, !folded && dockPanel == 1 && !hideUI);
        item(DOCK_COLOR, L"颜色面板", true, !folded && dockPanel == 2 && !hideUI);
        sep();
        item(FIT, L"适合窗口\tCtrl+0");
        item(ACTUAL, L"实际像素\tCtrl+1");
        item(PLUS, L"放大\tCtrl++");
        item(MINUS, L"缩小\tCtrl+-");
        sep();
        item(PROOFRASTER, L"母版预览\tF8", true, studio::proofRaster.current());
        item(PROOFSET, L"显示器与软打样…\tCtrl+Shift+P");
        item(PROOFTOGGLE, L"校样颜色\tCtrl+P", true, studio::displayView && studio::displayView->proof);
        item(GRID, L"像素网格（放大至 700%）", true, grid);
        item(EDIT_GUIDES, L"参考线…");
        item(SNAP_GUIDES, L"移动时吸附参考线", true, doc.snapGuides);
        item(TOGGLEUI, L"专注画布\tTab", true, hideUI);
        sep();
        for (int i = 0; i < 3; i++)
            item(WORK + i, Str(layoutLabels[i]) + L"工作区" + (i ? L"" : L"\tF7"), true, workspace == i);
        sep();
        for (int i = 0; i < 3; i++)
            item(SKIN + i, Str(themeLabels[i]) + L"外观" + (i ? L"" : L"\tF6"), true, theme == i);
        break;
    case 7:
        item(HELP, L"快速上手\tF1");
        item(ABOUT, L"内存与版本");
        break;
    case 8:
        for (int i = 0; i < modeCount; i++)
            item(MODE + i, modes[i], true, doc.layer().mode == i);
        break;
    }
}
#include "workflow.h"
#include "design_tools.h"
#include "design_edits.h"
struct MenuEntry {
    Str label, shortcut;
    bool enabled, active, divider;
};
bool drawMenuItem(DRAWITEMSTRUCT* p) {
    if (!p || p->CtlType != ODT_MENU || !p->itemData)
        return false;
    auto& e = *(MenuEntry*)p->itemData;
    auto zone = p->rcItem;
    HDC cv = p->hDC;
    int save = SaveDC(cv);
    SetDCBrushColor(cv, ref(PANEL));
    FillRect(cv, &zone, (HBRUSH)GetStockObject(DC_BRUSH));
    if (e.divider) {
        InflateRect(&zone, -S(10), 0);
        zone.top += S(4);
        zone.bottom = zone.top + 1;
        SetDCBrushColor(cv, ref(EDGECLR));
        FillRect(cv, &zone, (HBRUSH)GetStockObject(DC_BRUSH));
    } else {
        if (e.enabled && (p->itemState & ODS_SELECTED)) {
            SelectObject(cv, GetStockObject(NULL_PEN));
            SelectObject(cv, GetStockObject(DC_BRUSH));
            SetDCBrushColor(cv, ref(TINT));
            RoundRect(cv, zone.left + S(4), zone.top + 1, zone.right - S(4), zone.bottom, S(12), S(12));
        }
        SetBkMode(cv, TRANSPARENT);
        SelectObject(cv, uiFont);
        if (e.active) {
            SetTextColor(cv, ref(ACC));
            auto t = zone;
            t.left += S(10);
            DrawTextW(cv, L"✓", -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        zone.left += S(30);
        zone.right -= S(16);
        SetTextColor(cv, ref(e.enabled ? TXT : mix(PANEL, MUTED, 130)));
        DrawTextW(cv, e.label.c_str(), -1, &zone, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SelectObject(cv, smallFont);
        SetTextColor(cv, ref(e.enabled ? MUTED : mix(PANEL, MUTED, 130)));
        DrawTextW(cv, e.shortcut.c_str(), -1, &zone,
                  DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
    RestoreDC(cv, save);
    return true;
}
void menu(int index, int x, int y) {
    HMENU m = CreatePopupMenu();
    list<MenuEntry> entries;
    MENUINFO mi{sizeof(mi)};
    mi.fMask = MIM_BACKGROUND;
    mi.hbrBack = CreateSolidBrush(ref(PANEL));
    SetMenuInfo(m, &mi);
    auto item = [&](int id, Str text, bool enabled = true, bool active = false) {
        auto pos = text.find(L'\t');
        entries.push_back({text.substr(0, pos), pos == Str::npos ? L"" : text.substr(pos + 1), enabled,
                           active, id == 0});
        AppendMenuW(m, MF_OWNERDRAW | (enabled ? 0 : MF_GRAYED), id, (LPCWSTR)&entries.back());
    };
    menuItems(index, item);
    POINT p{x, y};
    ClientToScreen(win, &p);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_RIGHTBUTTON, p.x, p.y,
                           0, win, nullptr);
    DestroyMenu(m);
    DeleteObject(mi.hbrBack);
    hover = 0;
    tipVisible = false;
    refresh();
    if (c)
        command(c);
}
void setParam(int j, int n) {
    if (adjustment == LEVEL && j == 0)
        n = min(n, params[1].value - 1);
    if (adjustment == LEVEL && j == 1)
        n = max(n, params[0].value + 1);
    if (params[j].value == n && !previewBefore)
        return;
    if (adjustment == PHOTO_LOOK && j == 0 &&
        studio::lookPosition(n) / 4 != studio::lookPosition(params[0].value) / 4)
        updateLookThumbs(n);
    params[j].value = n;
    previewBefore = false;
    if (refining) {
        refresh();
        return;
    }
    if (adjustment != PHOTO_LOOK)
        rebuildLut();
    if (!gradeComposite)
        invalidate(doc.area());
    refresh();
}
void command(int id) {
    if (!drag && (id == WORK || id == WORK + 1)) {
        switchLayout(id - WORK);
        return;
    }
    if (!id || drag || pending)
        return;
    tipVisible = false;
    if (id == WIN_MIN) {
        ShowWindow(win, SW_MINIMIZE);
        return;
    }
    if (id == WIN_MAX) {
        ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE);
        return;
    }
    if (id == WIN_CLOSE) {
        PostMessageW(win, WM_CLOSE, 0, 0);
        return;
    }
    if (xf.active && id != FIT && id != MINUS && id != PLUS && id != ACTUAL) {
        if (id == TRANS_RESET)
            xf.reset();
        else if (id == TRANS_APPLY || id == TRANS_CANCEL) {
            if (id == TRANS_APPLY && (xf.angle || xf.scale != 1 || xf.dx || xf.dy)) {
                if (doc.target().type && (doc.sel.active() || xf.angle || xf.scale != 1) &&
                    ask(L"这次变换会将文字转为像素。要保留可编辑文字，可先取消并复制文字层。继续？") != IDYES)
                    return;
                transformPixels(xf.scale, xf.scale, xf.angle * 180 / PI, xf.dx, xf.dy);
            }
            xf.active = holdingSpace = false;
            tool = xf.previousTool;
            xf.reset();
            notice(id == TRANS_APPLY ? L"已确认变换" : L"已取消变换");
        } else
            notice(L"自由变换中    Enter 应用    Esc 取消");
        changed();
        return;
    }
    if (perspective.active && id != FIT && id != MINUS && id != PLUS && id != ACTUAL) {
        if (id == QUAD_NUM)
            perspectiveDialog();
        else if (id == QUAD_RESET)
            perspective.update(canvasCorners());
        else if (id == QUAD_CANCEL || id == QUAD_APPLY) {
            if (id == QUAD_APPLY)
                perspectiveCopy(perspective.points);
            perspective.active = false;
            notice(id == QUAD_APPLY ? L"已生成 8 位透视副本，原图层隐藏保留" : L"已取消透视");
        } else
            notice(L"拖动角点调整透视，Enter 应用，Esc 取消");
        changed();
        return;
    }
    if (id >= SKIN && id < SKIN + 3) {
        applyTheme(id - SKIN);
        dark(win);
        preferences(true);
        notice(Str(themeLabels[theme]) + L"外观");
        return;
    }
    if (refining && id != FIT && id != ACTUAL && id != MINUS && id != PLUS) {
        if (id == CANCELFX || id == APPLY || id == COPYFX) {
            edgePreview.finish(id != CANCELFX);
            notice(id == CANCELFX ? L"已保留原选区" : L"已生成可编辑蒙版，原图像素保留");
        } else if (id == COMPARE)
            previewBefore = !previewBefore;
        else if (id == EDGE_UNDO || id == EDGE_REDO || id == UNDO || id == REDO)
            edgePreview.step(id == EDGE_REDO || id == REDO);
        else if (id >= EDGE_CHECKER && id <= EDGE_OVERLAY)
            edgePreview.background = id;
        else if (id == EDGE_ADD || id == EDGE_SUB)
            edgePreview.erase = id == EDGE_SUB;
        else if (id == RESETFX || id == EDGE_MORE || id == EDGE_LESS) {
            edgePreview.calculate(id == RESETFX ? 3 : edgePreview.radius + (id == EDGE_MORE ? 1 : -1));
            if (id == RESETFX) {
                params[0].value = 100;
                params[1].value = 0;
                params[2].value = 24;
            }
            previewBefore = false;
        } else if (id >= PARAMNUM && id < PARAMNUM+3) {
            auto& p = params[id-PARAMNUM];
            setParam(id-PARAMNUM,input(p.name,p.value,p.lo,p.hi));
        } else
            notice(L"请先确认或取消边缘优化");
        changed();
        return;
    }
    if (previewActive && id != FIT && id != ACTUAL && id != MINUS && id != PLUS) {
        if (adjustment == PHOTO_LOOK && id >= LOOK_FIRST && id < LOOK_FIRST + studio::lookCount)
            setParam(0, id - LOOK_FIRST);
        else if (adjustment == PHOTO_LOOK && id >= LOOK_GROUP && id < LOOK_GROUP + studio::lookGroupCount)
            setParam(0, studio::lookGroups[id - LOOK_GROUP].ids[0]);
        else if (adjustment == PHOTO_LOOK && (id == LOOK_LAYER || id == LOOK_WHOLE))
            lookScope(id == LOOK_WHOLE);
        else if (adjustment == PHOTO_LOOK && id == TOGGLE_FAVORITE) {
            int& amount = favorites[params[0].value];
            if (amount || params[1].value) {
                amount = amount ? 0 : params[1].value;
                localOptions(true);
                notice(amount ? L"已收藏风格和强度，在「滤镜」中调用" : L"已取消收藏");
            } else
                notice(L"请先提高预设强度");
        } else if (adjustment == PHOTO_LOOK && id == RESETFX)
            setParam(1, 100);
        else if (adjustment == PHOTO_LOOK && (id == COPYFX || id == APPLY || id == CANCELFX)) {
            bool apply = id != CANCELFX && params[1].value != 0;
            bool whole = previewWhole;
            int recipe = params[0].value, amount = params[1].value;
            endPreview(apply, id == COPYFX);
            if (apply) {
                previousLook = recipe;
                previousStrength = amount;
            }
            if (apply)
                historyTab = false;
            notice(!apply ? L"未应用照片预设" : whole ? L"已生成全图副本，原图层隐藏保留" : L"已应用照片预设");
        } else if (id == COPYFX) {
            endPreview(true, true);
            historyTab = false;
            notice(L"调整已应用到副本，原图层已隐藏，可点眼睛恢复。");
        } else if (id == APPLY || id == CANCELFX)
            endPreview(id == APPLY);
        else if (id == COMPARE) {
            previewBefore = !previewBefore;
            if (!gradeComposite)
                invalidate(doc.area());
        } else if (id == RESETFX)
            startPreview(adjustment);
        else if (id >= PARAMNUM && id < PARAMNUM + int(params.size())) {
            int j = id - PARAMNUM;
            auto p = params[j];
            setParam(j, input(p.name, p.value, p.lo, p.hi));
        } else
            notice(L"请先应用或取消右侧的调节。");
        changed();
        return;
    }
    if (id >= TAB_HIT && id < TAB_HIT + tabCount) {
        switchTab(id - TAB_HIT);
        return;
    }
    if (id >= TAB_X && id < TAB_X + tabCount) {
        switchTab(id - TAB_X);
        closeTab();
        return;
    }
    if (id == TAB_CLOSE) {
        closeTab();
        return;
    }
    if (id == TAB_NEXT || id == TAB_PREV) {
        switchTab((activeTab + tabCount + (id == TAB_NEXT ? 1 : -1)) % tabCount);
        return;
    }
    if (id == RECOVERY_LIST) {
        openRecovery();
        return;
    }
    if (id == RECOVERY_TOGGLE) {
        autoRecoveryPreference = !autoRecoveryPreference;
        preferences(true);
        notice(autoRecoveryPreference ? L"已开启自动保存恢复快照" : L"已暂停自动保存，现有快照保留");
        return;
    }
    if (id == PSD_REPORT) {
        if (!compatibilityReport.empty())
            message(compatibilityReport);
        return;
    }
    if (id == RECENT_FILES) {
        if (recentPaths.empty())
            return;
        vector<Field> fields{{L"最近路径", L"0", recentPaths}};
        if (form(L"最近打开", fields))
            openPath(recentPaths.at(number(fields[0].value, 0, int(recentPaths.size()) - 1)));
        return;
    }
    if (id == TAB_COPY_LAYER) {
        if (tabCount < 2)
            return;
        vector<Str> names;
        vector<int> indices;
        for (int i = 0; i < tabCount; ++i)
            if (i != activeTab) {
                names.push_back(num(i + 1) + L"  " + tabTitle(i));
                indices.push_back(i);
            }
        vector<Field> fields{{L"目标文档", L"0", move(names)}};
        if (form(L"复制完整图层", fields, L"跨文档完整复制需要相同的画布尺寸。"))
            copyLayerTo(indices.at(number(fields[0].value, 0, int(indices.size()) - 1)));
        return;
    }
    bool refit = false;
    auto layerOp = [&](Str name, auto fn) {
        beginEdit(name);
        fn();
        commit();
    };
    if (id >= MENU && id < MENU + 8) {
        menu(id - MENU, S(menuLeft(id - MENU)), S(48));
        return;
    }
    if (id >= WORK && id < WORK + 3) {
        switchLayout(id - WORK);
        return;
    }
    if (id >= DOCK_DESIGN && id <= DOCK_COLOR) {
        if (hideUI)
            switchLayout(prevWorkspace, false);
        dockPanel = id - DOCK_DESIGN;
        folded = false;
        if (!historyTab)
            scrollY = max(0, int(doc.layers.size()) - 1 - doc.cur);
        preferences(true);
        visibleRows = 0;
        refresh();
        return;
    }
    if (id == COLLAPSE) {
        folded = !folded;
        preferences(true);
        visibleRows = 0;
        scrollY = max(0, int(doc.layers.size()) - 1 - doc.cur);
        if (historyTab)
            scrollY = 0;
        refresh();
        return;
    }
    if (id == OPACITYVAL) {
        check(!doc.layer().locked, L"请先解锁图层。");
        int op = rnd(doc.layer().opacity / 2.55);
        int next = input(L"图层不透明度 (%)", op, 0, 100);
        if (next != op) {
            beginEdit(L"图层不透明度");
            doc.layer().opacity = rnd(next * 2.55);
            commit();
            changed();
        }
        return;
    }
    if (id >= TOOL && id < TOOL + TOOLCOUNT) {
        setTool(id - TOOL);
        return;
    }
    if (id >= SWATCH && id < SWATCH + 12)
        color(swatches[id - SWATCH]);
    if (id >= EYE && id < EYE + 40)
        layerOp(L"切换图层可见性", [&]() {
            int index = id - EYE;
            bool next = !doc.layers.at(index).visible;
            bool batch = doc.selected(index);
            for (int i = 0; i < int(doc.layers.size()); ++i)
                if (i == index || (batch && doc.selected(i)))
                    doc.layers[i].visible = next;
        });
    if (id >= LAYER && id < LAYER + 40)
        doc.select(id - LAYER);
    if (id >= LMASK && id < LMASK + 40) {
        doc.select(id - LMASK);
        doc.masking = true;
        color(gray(0));
        bg = ~0u;
    }
    if (id >= HIST && id < HIST + 41) {
        for (int j = 0; j < id - HIST; j++)
            undo();
        refit = true;
    }
    if (id >= MODE && id < MODE + modeCount && !doc.layer().adjustsExposure())
        layerOp(L"混合模式", [&]() { doc.layer().mode = id - MODE; });
    if (id >= EFFECT && id <= EFFECT + PHOTO_LOOK)
        doEffect(id - EFFECT);
    switch (id) {
    case CUSTOM_KEYS:
        configureKeys();
        break;
    case SAVED_LOOK:
    case REPEAT_LOOK: {
        int recipe = previousLook, amount = previousStrength;
        if (id == SAVED_LOOK) {
            vector<int> indices;
            vector<Str> names;
            for (int i = 0; i < studio::lookCount; ++i)
                if (favorites[i]) {
                    indices.push_back(i);
                    names.push_back(Str(studio::photoLooks[i].name) + L"    " + num(favorites[i]) + L"%");
                }
            if (names.empty()) {
                notice(L"在照片预设右上角收藏喜欢的风格和强度");
                break;
            }
            vector<Field> fields{{L"风格与强度", L"0", move(names)}};
            if (!form(L"收藏的调色", fields))
                break;
            recipe = indices.at(number(fields[0].value, 0, int(indices.size())-1));
            amount = favorites[recipe];
        }
        if (recipe < 0) {
            notice(L"本次打开软件后还没有应用照片预设");
            break;
        }
        doEffect(PHOTO_LOOK);
        setParam(0, recipe);
        setParam(1, amount);
        break;
    }
    case PLACESTUDIO:
        openPath(pathDialog(0), true, true);
        break;
    case OBJINFO:
        studio::objectInfo();
        break;
    case MASTEROUT:
        studio::saveMaster();
        break;
    case COLORSET: {
        auto opt = studio::outputOf(doc);
        if (studio::configure(opt, false)) {
            layerOp(L"输出空间与位深", [&] { doc.output = make_shared<studio::Output>(opt); });
            notice(L"输出    " + studio::desc(opt.space) + L"   " + studio::depth(opt.bits));
        }
        break;
    }
    case PROOFSET:
    case PROOFTOGGLE:
        studio::proofSettings(id == PROOFTOGGLE);
        break;
    case NATIVEFILL:
        studio::gradientDialog();
        break;
    case MAKEOBJ:
        studio::convertCurrent();
        break;
    case SEPARATE: {
        auto out = studio::outputOf(doc);
        vector<Field> f{{L"印刷空间",
                         num(out.space->cmyk ? 0 : 1),
                         {L"沿用当前 CMYK", L"系统 CMYK", L"选择印厂 ICC…"}}};
        if (!form(L"创建 CMYK 分色副本", f, L"保留并隐藏原图层。新对象可分别调整四个墨版。"))
            break;
        auto p = f[0].value == L"0"   ? out.space
                 : f[0].value == L"1" ? studio::defaultPress()
                                      : studio::browseICC();
        if (p)
            studio::makeSeparation(p);
        break;
    }
    case PROOFRASTER:
        if (studio::proofRaster.current())
            studio::proofRaster.off();
        else {
            SetCursor(LoadCursor(nullptr, IDC_WAIT));
            studio::proofRaster.compute();
        }
        break;
    case POPADJUST:
    case REPLACEOBJ:
    case RESETOBJ:
    case GRADEOBJ:
    case INKS:
    case ASSIGNICC:
    case EXUP:
    case EXDOWN:
        studio::develop(id);
        break;
    case COPYRASTER:
        studio::rasterCopy();
        break;
    case PREFLIGHT:
        message(inspectExport().summary);
        break;
    case PSD_STRUCTURE: {
        check(doc.hasGroups() || doc.hasClipping(), L"请先编组或添加剪贴蒙版。");
        structuredLayers(doc);
        auto path = pathDialog(6);
        if (path.empty())
            break;
        FileRevision revision;
        if (!approveExport(path, revision, nullptr, true))
            break;
        safeReplace(path, [](const Str& tmp) {
            writePSD(tmp, true);
            auto result = readPSD(tmp);
            check(!psdReport.fallback && result.layers.size() == doc.layers.size() &&
                  result.hasGroups() == doc.hasGroups() && result.hasClipping() == doc.hasClipping(),
                  L"未通过结构回读，请保存 RXP。");
        }, false, &revision);
        notice(L"已导出并回读 PSD 结构副本");
        break;
    }
    case PSDEXPORT:
    case PRESERVE: {
        auto path = pathDialog(id == PSDEXPORT ? 6 : 3);
        if (path.empty())
            break;
        check(!protectedExport(path),
              L"请选择其他文件名，保留原工程。");
        if (id == PRESERVE)
            writeWithBackup(path, fileRevision(path));
        else {
            FileRevision revision;
            if (!approveExport(path, revision))
                break;
            saveFile(path, 92, nullptr, &revision);
        }
        notice(L"已导出副本    " + leaf(path));
        break;
    }
    case SAVE_TEMPLATE: {
        if (ask(L"工作流模板将保留各图层、隐藏素材及完整文字。确认保存为可重复使用的模板？") != IDYES)
            break;
        auto path = pathDialog(7);
        if (!path.empty()) {
            writeWorkflowTemplate(path);
            notice(L"已保存工作流模板    " + leaf(path));
        }
        break;
    }
    case EDIT_GUIDES:
        configureGuides();
        return;
    case SNAP_GUIDES:
        beginEdit(L"吸附参考线");
        doc.snapGuides = !doc.snapGuides;
        commit(false);
        titleBar();
        refresh();
        return;
    case ALIGN_LAYERS: {
        vector<Field> f{{L"操作", L"0", {L"画布左边", L"画布水平居中", L"画布右边", L"画布上边",
            L"画布垂直居中", L"画布下边", L"水平等距分布中心", L"竖直等距分布中心"}}};
        if (form(L"对齐与分布", f, L"用 Shift 单击图层行选择范围。分布至少需要三层。"))
            alignLayers(number(f[0].value, 0, 7));
        break;
    }
    case COMMAND_SEARCH:
        commandSearch();
        return;
    case BATCH_FOLDER:
        folderDialog();
        return;
    case BATCH_EXPORT:
        batchDialog();
        return;
    case COLOR_RANGE: {
        vector<Field> f{{L"目标颜色", hex(fg)}, {L"RGB 距离", L"45"}};
        if (form(L"颜色范围", f, L"全画布 sRGB 预览，忽略完全透明像素。距离 0 至 442。"))
            selectColorRange(parseRGB(f[0].value), number(f[1].value, 0, 442));
        break;
    }
    case REFINE_SELECTION: {
        check(doc.sel.active(), L"请先建立选区。");
        vector<Field> fields{{L"方向", L"0", {L"扩张", L"收缩"}}, {L"距离（像素）", L"1"}};
        if (form(L"扩张或收缩选区", fields, L"使用方形邻域，超出画布的区域视作未选中。"))
            refineSelection(number(fields[1].value, 1, 60), fields[0].value == L"1");
        break;
    }
    case EDGE_MASK:
        if (hideUI)
            switchLayout(prevWorkspace,false);
        edgePreview.start();
        notice(L"拖动修边，Alt 反向涂抹，反斜杠对照原选区");
        break;
    case FEATHER_MASK: {
        vector<Field> f{{L"羽化半径（像素）", L"12"}};
        if (form(L"选区羽化为蒙版", f, L"在当前图层添加软边蒙版，保留原像素。"))
            featherSelectionToMask(number(f[0].value, 1, 60));
        break;
    }
    case NEW: {
        vector<Field> f{{L"宽度 (px)", L"1920"},
                        {L"高度 (px)", L"1080"},
                        {L"背景", L"0", {L"白色", L"透明", L"背景色", L"黑色"}},
                        {L"合成空间",
                         L"0",
                         {L"sRGB", L"Display P3", L"线性 sRGB", L"CMYK · 系统配置", L"浏览 ICC…"}},
                        {L"输出位深", L"0", {L"8 位", L"16 位", L"32 位浮点"}}};
        vector<Str> presets;
        for (auto& p : canvasPresets)
            presets.push_back(p.label);
        f.push_back({L"尺寸预设", L"0", move(presets)});
        if (!form(L"新建画布", f, L"选中预设后以预设尺寸为准。"))
            break;
        Doc d;
        const auto& preset = canvasPresets[number(f[5].value, 0, int(size(canvasPresets)) - 1)];
        d.w = preset.width ? preset.width : number(f[0].value, 1, 16384);
        d.h = preset.height ? preset.height : number(f[1].value, 1, 16384);
        dimensions(d.w, d.h);
        if (f[3].value != L"0" || f[4].value != L"0") {
            auto p = studio::choose(_wtoi(f[3].value.c_str()) + 1, studio::srgb());
            if (!p)
                break;
            d.output = make_shared<studio::Output>(studio::Output{p, 8 << _wtoi(f[4].value.c_str())});
        }
        int k = _wtoi(f[2].value.c_str());
        if (k != 1)
            d.layers.emplace_back(L"背景", d.w, d.h, k == 0 ? ~0u : k == 2 ? bg : gray(0));
        d.layers.emplace_back(L"图层 1", d.w, d.h);
        d.select(int(d.layers.size()) - 1);
        newTab(move(d), L"");
        saved = 0;
        break;
    }
    case OPEN:
    case PLACE:
        openPath(pathDialog(0), id == PLACE);
        break;
    case DEMO:
        newTab(demo(), L"分层示例");
        break;
    case SAVE:
    case SAVEAS:
        saveProject(id == SAVEAS);
        break;
    case EXPORT: {
        auto path = pathDialog(2);
        if (path.empty())
            break;
        FileRevision revision;
        if (!approveExport(path, revision))
            break;
        int q = 92;
        if (ext(path) == L".jpg" || ext(path) == L".jpeg") {
            vector<Field> f{{L"JPEG 质量", L"92"}};
            if (!form(L"导出 JPEG", f, L"范围 1 至 100，透明区域导出为白色。"))
                break;
            q = number(f[0].value, 1, 100);
        }
        SetCursor(LoadCursor(nullptr, IDC_WAIT));
        saveFile(path, q, nullptr, &revision);
        notice(L"已导出    " + leaf(path));
        break;
    }
    case EXITAPP:
        PostMessageW(win, WM_CLOSE, 0, 0);
        return;
    case UNDO:
    case REDO: {
        int w = doc.w, h = doc.h;
        undo(id == REDO);
        refit = w != doc.w || h != doc.h;
        break;
    }
    case CUT:
    case COPY:
    case COPYALL: {
        if (id == CUT)
            doc.editable();
        bool copied = copyImage(id == COPYALL);
        if (id == CUT)
            fillSelection(0, true);
        notice(copied ? L"已复制到剪贴板" : L"已复制到内部剪贴板，使用 Ctrl+V 粘贴");
        break;
    }
    case PASTE:
        place(pasted(), L"粘贴的图层");
        break;
    case CLEAR:
    case FILLFG:
    case FILLBG:
        fillSelection(id == FILLBG ? bg : fg, id == CLEAR);
        break;
    case TRANSFORM:
        doc.editable();
        check(!doc.target().obj || !doc.sel.active(), L"智能对象只能整体变换。请先取消选区。");
        if (!doc.masking) {
            xf.reset();
            xf.previousTool = tool;
            tool = MOVE;
            holdingSpace = false;
            xf.active = true;
            notice(L"拖动移动，角点缩放，圆点旋转    Shift 吸附    Enter 确认");
            break;
        }
        [[fallthrough]];
    case NUM_TRANSFORM: {
        vector<Field> f{{L"宽度 (%)", L"100"},
                        {L"高度 (%)", L"100"},
                        {L"顺时针角度 (°)", L"0"},
                        {L"水平位移 (px)", L"0"},
                        {L"垂直位移 (px)", L"0"}};
        if (form(L"变换选区或图层", f, L"以选区或画布中心为原点，超出画布部分将被裁掉。"))
            transformPixels(number(f[0].value, 1, 10000) * .01, number(f[1].value, 1, 10000) * .01,
                            number(f[2].value, -3600, 3600), number(f[3].value, -16384, 16384),
                            number(f[4].value, -16384, 16384));
        break;
    }
    case EMPTYHISTORY:
        if (ask(L"清除整个撤销和重做历史？此操作不可撤销。") == IDYES) {
            past.clear();
            future.clear();
        }
        break;
    case RESIZE:
    case CANVASSIZE: {
        vector<Field> f{{L"宽度 (px)", num(doc.w)}, {L"高度 (px)", num(doc.h)}};
        if (id == RESIZE)
            f.push_back({L"比例", L"0", {L"按宽度等比", L"按高度等比", L"自定义宽高"}});
        if (form(id == RESIZE ? L"图像大小" : L"画布大小", f,
                 id == RESIZE ? L"等比模式会自动计算另一边。"
                              : L"以中心为锚点，超出范围的像素将被裁掉。")) {
            int w = number(f[0].value, 1, 16384), h = number(f[1].value, 1, 16384);
            if (id == RESIZE) {
                if (f[2].value == L"0")
                    h = max(1, rnd(double(w) * doc.h / doc.w));
                if (f[2].value == L"1")
                    w = max(1, rnd(double(h) * doc.w / doc.h));
            }
            reshape(w, h, id == RESIZE, (w - doc.w) / 2, (h - doc.h) / 2);
            refit = true;
        }
        break;
    }
    case CW:
    case CCW:
    case FLIPX:
    case FLIPY:
        reshape(id <= CCW ? doc.h : doc.w, id <= CCW ? doc.w : doc.h, 2 + id - CW);
        refit = true;
        break;
    case CROPNOW:
        if (doc.sel.active()) {
            auto z = doc.sel.bounds;
            reshape(z.w, z.h, 0, -z.x, -z.y);
            refit = true;
        } else
            notice(L"请先拖出裁剪范围。");
        break;
    case STAMPVISIBLE:
        stampVisible();
        historyTab = false;
        break;
    case APPLYMASK:
        applyLayerMask();
        break;
    case TOGGLE_CLIPPING:
        check(!doc.layer().locked, L"请先解锁图层。");
        check(!doc.layer().adjustsExposure(), L"曝光调整层影响下方合成。请使用蒙版限制范围。");
        check(doc.cur > 0 || doc.layer().clipped, L"剪贴图层下方需要至少一个基底图层。");
        layerOp(L"切换剪贴蒙版", [] { doc.layer().clipped = !doc.layer().clipped; });
        break;
    case ADD_EXPOSURE:
    case EDIT_EXPOSURE: {
        bool adding = id == ADD_EXPOSURE;
        if (adding)
            check(doc.layers.size() < 40, L"请先留出一个图层位置。");
        else {
            doc.editable(true);
            check(doc.layer().adjustsExposure(), L"请选择曝光调整层。");
        }
        vector<Field> fields{{L"曝光 (EV × 100)", num(adding ? 0 : doc.layer().exposure)}};
        if (!form(adding ? L"新建曝光调整层" : L"编辑曝光调整", fields,
                  L"100 为增加一档曝光。蒙版和图层不透明度控制强度。"))
            break;
        int value = number(fields[0].value, -1200, 1200);
        setExposure(value, adding);
        historyTab = false;
        break;
    }
    case MAKE_GROUP: {
        vector<Field> fields{{L"组名", doc.layer().group}};
        if (form(L"所选图层编组", fields, L"按名称组织，保留图层顺序。先选中同组图层可改组名。"))
            assignGroup(fields[0].value);
        break;
    }
    case SELECT_GROUP:
    case SHOW_GROUP:
    case BREAK_GROUP:
        groupCommand(id);
        break;
    case COLOR_OVERLAY: {
        P current = doc.layer().overlay;
        vector<Field> fields{{L"颜色", hex(a(current) ? current : fg)},
                             {L"强度 (%)", num(a(current) ? rnd(a(current)/2.55) : 100)}};
        if (form(L"图层样式 · 颜色叠加", fields, L"输入六位十六进制色值，强度设为 0 可移除。"))
            setOverlay(alpha(parseRGB(fields[0].value), rnd(number(fields[1].value, 0, 100)*2.55)));
        break;
    }
    case PERSPECTIVE:
        checkPerspectiveLayer();
        if (hideUI)
            switchLayout(prevWorkspace, false);
        fit();
        perspective.update(canvasCorners());
        perspective.active = true;
        notice(L"拖动角点 · Enter 生成 8 位副本 · 画布外裁掉");
        break;
    case PATH_SELECT:
        selectContour();
        setTool(RECTSEL);
        break;
    case PATH_CLEAR:
        if (!doc.path.empty())
            layerOp(L"清空工作路径", [] { doc.path.clear(); });
        break;
    case LOADALPHA:
        loadAlpha(doc.target(), doc.masking);
        break;
    case EDITTYPE:
        editTypeDialog(0, 0, true);
        break;
    case PARAGRAPH_SETTINGS: {
        doc.editable();
        check(doc.layer().img.type != nullptr, L"请选择带 T 标识的文字图层。");
        auto spec = *doc.layer().img.type;
        if (paragraphSettings(spec))
            setType(move(spec), true);
        break;
    }
    case RASTERIZE:
        doc.editable();
        if (doc.layer().img.type)
            layerOp(L"文字转为像素", [] { doc.layer().img.type.reset(); });
        break;
    case CENTERLAYER: {
        check(!doc.sel.active() && !doc.masking, L"请先取消选区并选中图层。");
        auto box = xf.bounds();
        int dx = (doc.w - box.w) / 2 - box.x, dy = (doc.h - box.h) / 2 - box.y;
        if (dx || dy)
            transformPixels(1, 1, 0, dx, dy);
        break;
    }
    case ADD:
        layerOp(L"新建图层",
                [&]() { doc.add(Layer(L"图层 " + num(int(doc.layers.size()) + 1), doc.w, doc.h)); });
        historyTab = false;
        break;
    case DUP:
        layerOp(L"复制图层", [&]() {
            auto l = doc.layer();
            l.name += L" 副本";
            l.locked = false;
            if (doc.sel.active() && l.img.obj) {
                Grid src = l.mask;
                l.mask = Grid(doc.w, doc.h, gray(0));
                l.mask.each(doc.sel.bounds, [&](int x, int y, P& p) {
                    if (doc.sel.has(x, y))
                        p = src.w ? src.get(x, y) : ~0u;
                });
            } else if (doc.sel.active()) {
                auto z = doc.sel.bounds;
                l.img = shifted(extract(l.img, doc.sel), z.x, z.y, doc.w, doc.h);
            }
            doc.add(move(l));
        });
        break;
    case DEL:
        check(doc.layers.size() > 1, L"请保留至少一个图层。");
        check(!doc.layer().locked, L"请先解锁图层。");
        layerOp(L"删除图层", []() {
            doc.layers.erase(doc.layers.begin() + doc.cur);
            doc.select(doc.cur - 1);
        });
        break;
    case RENAME: {
        vector<Field> f{{L"图层名", doc.layer().name}};
        if (form(L"重命名", f) && !f[0].value.empty())
            layerOp(L"重命名", [&]() { doc.layer().name = f[0].value.substr(0, 120); });
        break;
    }
    case UP:
    case DOWN: {
        int k = doc.cur + (id == UP ? 1 : -1);
        if (k >= 0 && k < int(doc.layers.size()))
            layerOp(L"移动图层顺序", [&]() {
                swap(doc.layer(), doc.layers[k]);
                doc.select(k);
            });
        break;
    }
    case MERGE:
        mergeDown();
        break;
    case FLATTEN:
        if (ask(L"合并可见图层并丢弃所有隐藏图层？") == IDYES) {
            bake();
            layerOp(L"合并可见图层", []() {
                Layer l(L"合并结果", doc.w, doc.h);
                if (studio::special(doc)) {
                    auto out = studio::outputOf(doc);
                    out.bits = 32;
                    l.img = studio::preview(studio::Object{studio::mergedSource(doc, out, l.name)},
                                            doc.w, doc.h);
                } else
                    l.img = flat;
                doc.layers = {l};
                doc.select(0);
            });
        }
        break;
    case MASK:
        if (doc.layer().mask.w) {
            doc.masking = !doc.masking;
        } else
            newMask();
        break;
    case DELMASK:
        doc.editable(true);
        layerOp(L"移除蒙版", []() {
            doc.layer().mask = {};
            doc.masking = false;
        });
        break;
    case LOCKL:
    case VIS:
        layerOp(id == LOCKL ? L"锁定状态" : L"显示状态", [&]() {
            bool next = id == LOCKL ? !doc.layer().locked : !doc.layer().visible;
            for (int i = 0; i < int(doc.layers.size()); ++i)
                if (doc.selected(i)) {
                    if (id == LOCKL)
                        doc.layers[i].locked = next;
                    else
                        doc.layers[i].visible = next;
                }
        });
        break;
    case ALL:
        setSelection({doc.area()}, L"全选");
        break;
    case NONE:
        setSelection({}, L"取消选择");
        break;
    case INVERSE:
        inverseSelection();
        break;
    case FIT:
        refit = true;
        break;
    case ACTUAL:
        zoom = 1;
        center();
        break;
    case PLUS:
    case MINUS:
        scaleAt(zoom * (id == PLUS ? 1.25 : .8), S(view.x + view.w / 2), S(view.y + view.h / 2));
        break;
    case GRID:
        grid = !grid;
        break;
    case TOGGLEUI:
        switchLayout(hideUI ? prevWorkspace : 2);
        return;
    case MODES:
        check(!doc.layer().adjustsExposure(), L"曝光调整层使用正常模式。");
        menu(8, S(modeAnchor.x), S(modeAnchor.bottom() + 3));
        return;
    case LAYERS:
    case HISTORY:
        historyTab = id == HISTORY;
        scrollY = 0;
        break;
    case SWAP: {
        P c = fg;
        color(bg);
        bg = c;
        break;
    }
    case COLOR:
    case SECOND:
    case HEXCOLOR: {
        vector<Field> f{{L"十六进制", hex(id == SECOND ? bg : fg)}};
        if (form(id == SECOND ? L"背景色" : L"前景色", f,
                 L"例如 #8269FF，也可在右侧颜色面板中直接取色。")) {
            P c = parseRGB(f[0].value);
            if (id == SECOND)
                bg = c;
            else
                color(c);
        }
        break;
    }
    case BRUSHSIZE:
        brush = input(L"画笔直径 (px)", brush, 1, 1000);
        break;
    case HARDNESS:
        hardness = input(L"画笔硬度 (%)", hardness, 0, 100);
        break;
    case STRENGTH:
        strength = input(L"绘制不透明度 (%)", strength, 1, 100);
        break;
    case THICKNESS:
        lineSize = input(L"描边宽度 (px)", lineSize, 1, 256);
        break;
    case SHAPEFILL:
        solid = !solid;
        break;
    case TOLERANCE:
        tolerance = input(L"颜色容差", tolerance, 0, 255);
        break;
    case RADIAL:
        radial = !radial;
        break;
    case FONTSIZE:
        fontSize = input(L"字号 (px)", fontSize, 1, 1500);
        break;
    case FONTNAME:
        chooseTextFont(typeface, fontSize, bold);
        break;
    case BOLD:
        bold = !bold;
        break;
    case HELP:
        message(
            L"快速上手\n\nCtrl+F 或 Ctrl+K 搜索，Ctrl+Tab 切换文档，Ctrl+W 关闭标签。\n\nF6 切换配色，F7 切换工作区，Tab "
            L"切换专注。标准与修图共用全部功能，右侧可切换设计、修图和颜色。\n可拖动图层排序，右下角有三种外观。\n\nCtrl+N 新建，Ctrl+O "
            L"打开，Ctrl+Shift+O 置入。\nCtrl+S 保存分层工程，Ctrl+Shift+E "
            L"导出图片。\nCtrl+Alt+E 导出母版，F8 预览，Ctrl+P 打样。\n双击 S 缩略图显影，按 I 后 Shift "
            L"单击查看通道。\n\n滚轮缩放，空格拖动，Ctrl+0 适合窗口，Tab 隐藏面板。\nB 画笔，E "
            L"橡皮，方括号调笔径，Alt 单击取色。\nV 移动，M 框选，L 套索，W 魔棒，C 裁剪后按 "
            L"Enter。\nCtrl+T 自由变换，Enter 应用，Esc 取消。\nT 单击输入，拖选字词可改字体字号，Ctrl+B 加粗，Enter 换行，Alt 单击取字色，Ctrl+Enter 确认。\n有选区时 Ctrl+Alt+R 修边，Alt 反向涂抹。\n选中文字层按 I 单击换色。S "
            L"仿制图章。\nJ 修复，P 钢笔，Ctrl+G 编组。Ctrl+单击缩略图载入非透明像素，Ctrl+Alt+Shift+E 盖印。\nCtrl+J "
            L"复制图层或选区，Ctrl+D "
            L"取消选择。\n\n图层双击改名，右键有更多操作。蒙版用黑色隐藏、白色显示。\nCtrl+Z "
            L"撤销选区或编辑，Ctrl+Shift+Z 重做。\nShift+M 切换选框。有选区时 Shift 加选，Alt 减选，同时按取交集。"
            L"\nCtrl+Shift+A 照片预设，上下换风格，左右换组，反斜杠看原图。\n编辑 → 四角透视副本，拖角点后按 Enter 应用。");
        break;
    case ABOUT: {
        memory();
        auto mb = [](uint64_t v) {
            return num(int(v / 1000000)) + L"." + num(int(v / 100000 % 10)) + L" MB";
        };
        message(L"Windows x64   /   本地离线版    2.5.0\n\n当前工作集     " + mb(workingSet) +
                L"\n峰值工作集     " + mb(peakWS) + L"\n当前私有提交  " + mb(priv) +
                L"\n峰值提交量     " + mb(peakPriv) + L"\n\n92 MB 工作集上限     " +
                (hardWS ? L"已启用" : L"不可用") + L"\n88 MB 提交量上限     " +
                (hardPriv ? L"已启用" : L"不可用") + L"\n\n暂存盘已分配约 " +
                num(int(pool.top * 65536ll / 1000000)) +
                L" MB，退出时释放。\n图像上限 3600 万像素，最多 40 层。\n复杂 PSD 请保留源文件。");
        break;
    }
    }
    changed(refit);
}

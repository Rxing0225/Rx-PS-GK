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
// Never replace the original when an unsupported PSD required a lossy fallback.
Str protectedPSD;
bool originalDocument(const Str& path) {
    if (protectedPSD.empty())
        return false;
    if (_wcsicmp(path.c_str(), protectedPSD.c_str()) == 0)
        return true;
    auto identify = [](const Str& name, BY_HANDLE_FILE_INFORMATION& info) {
        HANDLE h = CreateFileW(name.c_str(), FILE_READ_ATTRIBUTES,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        bool ok = GetFileInformationByHandle(h, &info) != 0;
        CloseHandle(h);
        return ok;
    };
    BY_HANDLE_FILE_INFORMATION a{}, b{};
    return identify(protectedPSD, a) && identify(path, b) &&
           a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow;
}
#include "studio_ui.h"
bool saveProject(bool as = false) {
    bool master = studio::special(doc) || ext(project) == L".rxp" || ext(origin) == L".rxp";
    auto path = as || project.empty() || (master && ext(project) != L".rxp") ? pathDialog(master ? 3 : 1)
                                                                             : project;
    if (path.empty())
        return false;
    check(!originalDocument(path), L"原 PSD 含无法完整保留的内容，请选择另一个文件名。");
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    saveFile(path);
    project = path;
    origin = path;
    saved = doc.id;
    notice(L"已保存分层工程    " + leaf(path));
    titleBar();
    return true;
}
bool replaceDoc() {
    if (!dirty())
        return true;
    int ans = ask(L"先保存当前分层工程吗？\n\n选择“否”将放弃未保存的修改。", MB_YESNOCANCEL);
    return ans == IDNO || (ans == IDYES && saveProject());
}
void fresh(Doc d, Str name) {
    install(move(d), name);
    protectedPSD.clear();
    srcX = -1;
    scrollY = 0;
    historyTab = false;
    changed(true);
}
void openPath(Str path, bool asLayer = false, bool asObject = false) {
    if (path.empty() || (!asLayer && !replaceDoc()))
        return;
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    bool psd = ext(path) == L".psd";
    Doc d = studio::load(path);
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
        fresh(move(d), path);
        if ((psd && compatibility) || (studio::special(doc) && ext(path) != L".rxp"))
            protectedPSD = path;
        if (ext(path) == L".rxp")
            project = path;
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
void switchLayout(int index, bool persist = true) {
    int oldCx = S(view.x + view.w / 2), oldCy = S(view.y + view.h / 2);
    auto prev = dev(view);
    const double fitZoom =
        clamp(min((prev.w - S(56)) / double(doc.w), (prev.h - S(64)) / double(doc.h)), .005, 8.);
    bool fitView = abs(fitZoom - zoom) < .00001 &&
                   abs(ox - (prev.x + (prev.w - rnd(doc.w * zoom)) / 2)) < 2 &&
                   abs(oy - (prev.y + (prev.h - rnd(doc.h * zoom)) / 2)) < 2;
    workspace = index;
    if (index != 2)
        prevWorkspace = index;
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
    focusLayer();
    refresh();
}
P parseRGB(Str s) {
    if (!s.empty() && s[0] == L'#')
        s.erase(0, 1);
    check(s.size() == 6 && s.find_first_not_of(L"0123456789abcdefABCDEF") == Str::npos,
          L"请输入六位十六进制色值。");
    return P(wcstoul(s.c_str(), nullptr, 16)) | 0xff000000;
}
void editTypeDialog(int x, int y, bool replace) {
    TypeSpec spec{L"", typeface, x, y, fontSize, bold, alpha(fg, opacity())};
    if (replace) {
        doc.editable();
        check(doc.layer().img.type != nullptr, L"请选择带有 T 标识的文字图层。");
        spec = *doc.layer().img.type;
    }
    vector<Field> f{
        {L"文字内容", spec.content},    {L"字体", spec.face},
        {L"字号 (px)", num(spec.size)}, {L"样式", spec.bold ? L"1" : L"0", {L"常规", L"粗体"}},
        {L"颜色", hex(spec.ink)},       {L"文字不透明度 (%)", num(rnd(a(spec.ink) / 2.55))},
        {L"横坐标 X", num(spec.x)},     {L"纵坐标 Y", num(spec.y)}};
    if (!form(replace ? L"编辑文字" : L"添加文字", f,
              L"用 \\n 换行。PSD 会保留完整原文，双击 T 缩略图可修改。"))
        return;
    spec.content = f[0].value;
    spec.face = f[1].value;
    spec.size = number(f[2].value, 1, 1500);
    spec.bold = f[3].value == L"1";
    int strength = number(f[5].value, 0, 100);
    int op = strength == rnd(a(spec.ink) / 2.55) ? a(spec.ink) : rnd(strength * 2.55);
    spec.ink = alpha(parseRGB(f[4].value), op);
    spec.x = number(f[6].value, -65536, 65536);
    spec.y = number(f[7].value, -65536, 65536);
    setType(spec, replace);
    typeface = spec.face;
    fontSize = spec.size;
    bold = spec.bold;
    historyTab = false;
    notice(L"文字可再次编辑。直接绘画、滤镜或缩放会转为像素层。");
}
void doEffect(int id) {
    if (id == LIGHT || id == LEVEL || id == HSL || id == BALANCE || id == CURVES || id == THRESH ||
        id == POSTER) {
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
    if (tool == STAMP)
        notice(L"按住 Alt 单击设置仿制源，再拖动画笔");
}
void command(int id);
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
    auto sep = [&]() { item(0, L"", false); };
    switch (index) {
    case 0:
        item(NEW, L"新建…\tCtrl+N");
        item(OPEN, L"打开…\tCtrl+O");
        item(PLACE, L"置入为图层…\tCtrl+Shift+O");
        item(PLACESTUDIO, L"置入智能对象…\tCtrl+Alt+O");
        item(DEMO, L"打开分层示例");
        sep();
        item(SAVE, L"保存工程…\tCtrl+S");
        item(SAVEAS, L"另存分层工程…\tCtrl+Shift+S");
        item(PRESERVE, L"保存 RXP 工程副本…");
        item(PSDEXPORT, L"导出 PSD 像素副本…");
        item(MASTEROUT, L"导出母版…\tCtrl+Alt+E");
        item(EXPORT, L"导出图像…\tCtrl+Shift+E");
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
        item(TRANSFORM, L"自由变换…\tCtrl+T");
        sep();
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
        item(CENTERLAYER, L"图层居中", !doc.sel.active() && !doc.masking);
        item(STAMPVISIBLE, L"盖印可见图层\tCtrl+Alt+Shift+E");
        item(MERGE, L"向下合并\tCtrl+E", doc.cur > 0);
        item(FLATTEN, L"合并可见图层并丢弃隐藏层");
        break;
    case 4:
        item(LOADALPHA, L"载入非透明像素\tCtrl+单击图层");
        item(ALL, L"全选\tCtrl+A");
        item(NONE, L"取消选择\tCtrl+D");
        item(INVERSE, L"反选\tCtrl+Shift+I");
        break;
    case 5:
        for (int i = BLUR; i <= POSTER; i++)
            item(EFFECT + i, effectNames[i]);
        break;
    case 6:
        item(FIT, L"适合窗口\tCtrl+0");
        item(ACTUAL, L"实际像素\tCtrl+1");
        item(PLUS, L"放大\tCtrl++");
        item(MINUS, L"缩小\tCtrl+-");
        sep();
        item(PROOFRASTER, L"母版预览\tF8", true, studio::proofRaster.current());
        item(PROOFSET, L"显示器与软打样…\tCtrl+Shift+P");
        item(PROOFTOGGLE, L"校样颜色\tCtrl+P", true, studio::displayView && studio::displayView->proof);
        item(GRID, L"像素网格（放大至 700%）", true, grid);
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
    params[j].value = n;
    previewBefore = false;
    rebuildLut();
    invalidate(doc.area());
    refresh();
}
void command(int id) {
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
    if (id >= SKIN && id < SKIN + 3) {
        applyTheme(id - SKIN);
        dark(win);
        preferences(true);
        notice(Str(themeLabels[theme]) + L"外观");
        return;
    }
    if (previewActive && id != FIT && id != ACTUAL && id != MINUS && id != PLUS) {
        if (id == COPYFX) {
            endPreview(true, true);
            historyTab = false;
            notice(L"调整已应用到副本，原图层已隐藏，可点眼睛恢复。");
        } else if (id == APPLY || id == CANCELFX)
            endPreview(id == APPLY);
        else if (id == COMPARE) {
            previewBefore = !previewBefore;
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
            auto& l = doc.layers.at(id - EYE);
            l.visible = !l.visible;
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
    if (id >= MODE && id < MODE + modeCount)
        layerOp(L"混合模式", [&]() { doc.layer().mode = id - MODE; });
    if (id >= EFFECT && id <= EFFECT + CURVES)
        doEffect(id - EFFECT);
    switch (id) {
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
    case PSDEXPORT:
    case PRESERVE: {
        if (id == PSDEXPORT && studio::special(doc) &&
            ask(L"PSD 副本为 8 位 RGB，不包含智能对象源信息。继续导出？") != IDYES)
            break;
        auto path = pathDialog(id == PSDEXPORT ? 6 : 3);
        if (path.empty())
            break;
        check(!originalDocument(path) && _wcsicmp(path.c_str(), project.c_str()),
              L"请选择其他文件名，保留原工程。");
        saveFile(path);
        notice(L"已导出分层副本    " + leaf(path));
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
        if (!form(L"新建画布", f, L"最大 3600 万像素，单边不超过 16384 px"))
            break;
        Doc d;
        d.w = number(f[0].value, 1, 16384);
        d.h = number(f[1].value, 1, 16384);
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
        if (replaceDoc())
            fresh(move(d), L"");
        break;
    }
    case OPEN:
    case PLACE:
        openPath(pathDialog(0), id == PLACE);
        break;
    case DEMO:
        if (replaceDoc())
            fresh(demo(), L"分层示例");
        break;
    case SAVE:
    case SAVEAS:
        saveProject(id == SAVEAS);
        break;
    case EXPORT: {
        auto path = pathDialog(2);
        if (path.empty())
            break;
        check(!originalDocument(path), L"请保留原文件，选择其他导出位置。");
        if (studio::special(doc) && ext(path) != L".tif" && ext(path) != L".tiff" &&
            ask(L"快速导出使用 8 位 sRGB 预览。要保留高精度请用「导出母版」。继续快速导出？") != IDYES)
            break;
        int q = 92;
        if (ext(path) == L".jpg" || ext(path) == L".jpeg") {
            vector<Field> f{{L"JPEG 质量", L"92"}};
            if (!form(L"导出 JPEG", f, L"范围 1 至 100，透明区域导出为白色。"))
                break;
            q = number(f[0].value, 1, 100);
        }
        SetCursor(LoadCursor(nullptr, IDC_WAIT));
        saveFile(path, q);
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
    case TRANSFORM: {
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
    case LOADALPHA:
        loadAlpha(doc.target(), doc.masking);
        break;
    case EDITTYPE:
        editTypeDialog(0, 0, true);
        break;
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
        doc.editable();
        layerOp(L"移除蒙版", []() {
            doc.layer().mask = {};
            doc.masking = false;
        });
        break;
    case LOCKL:
        layerOp(L"锁定状态", []() { doc.layer().locked = !doc.layer().locked; });
        break;
    case VIS:
        layerOp(L"显示状态", []() { doc.layer().visible = !doc.layer().visible; });
        break;
    case ALL:
        doc.sel = {doc.area()};
        break;
    case NONE:
        doc.sel = {};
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
    case FONTNAME: {
        vector<Field> f{{L"系统字体名", typeface}};
        if (form(L"字体", f, L"例如 微软雅黑、宋体、Arial、Georgia。") && !f[0].value.empty())
            typeface = f[0].value;
        break;
    }
    case BOLD:
        bold = !bold;
        break;
    case HELP:
        message(
            L"快速上手\n\nF6 切换配色，F7 切换工作区，Tab "
            L"切换专注。\n可拖动图层排序，右下角有三种外观。\n\nCtrl+N 新建，Ctrl+O "
            L"打开，Ctrl+Shift+O 置入。\nCtrl+S 保存分层工程，Ctrl+Shift+E "
            L"导出图片。\nCtrl+Alt+E 导出母版，F8 预览，Ctrl+P 打样。\n双击 S 缩略图显影，按 I 后 Shift "
            L"单击查看通道。\n\n滚轮缩放，空格拖动，Ctrl+0 适合窗口，Tab 隐藏面板。\nB 画笔，E "
            L"橡皮，方括号调笔径，Alt 单击取色。\nV 移动，M 框选，L 套索，W 魔棒，C 裁剪后按 "
            L"Enter。\nT 添加文字，Ctrl+Enter 编辑文字，S "
            L"仿制图章。\nCtrl+单击图层载入非透明像素，Ctrl+Alt+Shift+E 盖印。\nCtrl+J "
            L"复制图层或选区，Ctrl+D "
            L"取消选择。\n\n图层双击改名，右键有更多操作。蒙版用黑色隐藏、白色显示。\nCtrl+Z "
            L"撤销，Ctrl+Shift+Z 重做。支持拖入图片文件。");
        break;
    case ABOUT: {
        memory();
        auto mb = [](uint64_t v) {
            return num(int(v / 1000000)) + L"." + num(int(v / 100000 % 10)) + L" MB";
        };
        message(L"Windows x64   /   本地离线版    2.0.0\n\n当前工作集     " + mb(workingSet) +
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

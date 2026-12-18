#pragma once
#include "extras.h"
double dpi = 1;
int S(double x) {
    return rnd(dpi * x);
}
HFONT smallFont, uiFont, headFont, logoFont;
struct Palette {
    P back, panel, bar, border, soft, text, muted, accent, tint, onAccent, track, hover, shade;
};
constexpr Palette schemes[] = {
    {0xff141815, 0xff252b26, 0xff212722, 0xff363e37, 0xff313931, 0xfff3f5ed, 0xffb2bcb2, 0xffbce7bd,
     0xff39513e, 0xff152f21, 0xff505b51, 0xff3d473e, 0xff0c100d},
    {0xffe5e4dd, 0xfffffefb, 0xfffaf8f1, 0xffd8d9d1, 0xffeeefe9, 0xff232820, 0xff5c655e, 0xff286345,
     0xffdcece0, 0xfff8fcf6, 0xffc4cbc2, 0xffe0e5da, 0xffcacac4},
    {0xff111317, 0xff23262b, 0xff1b1e23, 0xff353a42, 0xff30353d, 0xfff1f4f8, 0xffacb5c0, 0xffa0caff,
     0xff304660, 0xff132743, 0xff48525f, 0xff39424d, 0xff090a0b}};
const wchar_t* themeLabels[] = {L"深松", L"暖白", L"石墨"};
const wchar_t* layoutLabels[] = {L"标准", L"修图", L"专注"};
P BACK, PANEL, BAR, EDGECLR, SOFT, TXT, MUTED, ACC, TINT, ONACC, RAIL, HOVER, SHADOW;
int theme = 0, workspace = 0, prevWorkspace = 0;
bool folded = false;
bool dockFold[2]{};
int dockPanel = 0;
int dockMode() { return workspace == 2 ? prevWorkspace : workspace; }
array<int, studio::lookCount> favorites{};
int previousLook = -1, previousStrength = 100;
array<int, 6> quickKeys{};
bool autoRecoveryPreference = true;
void applyTheme(int index) {
    theme = clamp(index, 0, 2);
    auto& p = schemes[theme];
    BACK = p.back;
    PANEL = p.panel;
    BAR = p.bar;
    EDGECLR = p.border;
    SOFT = p.soft;
    TXT = p.text;
    MUTED = p.muted;
    ACC = p.accent;
    TINT = p.tint;
    ONACC = p.onAccent;
    RAIL = p.track;
    HOVER = p.hover;
    SHADOW = p.shade;
}
Str prefsFile() {
    wchar_t base[MAX_PATH]{};
    auto len = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    if (!len || len >= MAX_PATH - 44)
        return L"";
    return Str(base) + L"\\LocalImageEditor.ui.ini";
}
void localOptions(bool save) {
#ifndef MZ_GUI_TEST
    auto path = prefsFile();
    if (path.empty())
        return;
    auto option = [&](const wchar_t* section, size_t i, int& value, int limit) {
        auto key = to_wstring(i);
        if (save)
            WritePrivateProfileStringW(section, key.c_str(), to_wstring(value).c_str(), path.c_str());
        else {
            auto n = GetPrivateProfileIntW(section, key.c_str(), 0, path.c_str());
            value = n <= unsigned(limit) ? int(n) : 0;
        }
    };
    for (size_t i = 0; i < favorites.size(); ++i)
        option(L"FavoriteAmount", i, favorites[i], 100);
    for (size_t i = 0; i < quickKeys.size(); ++i)
        option(L"QuickKey", i, quickKeys[i], 255);
#endif
}
void preferences(bool save) {
#ifdef MZ_GUI_TEST
    if (!save) {
        applyTheme(0);
        workspace = prevWorkspace = 0;
        folded = false;
        dockPanel = 0;
        dockFold[0] = dockFold[1] = false;
    }
#else
    Str path = prefsFile();
    unsigned packed = 0;
    if (save) {
        if (path.empty())
            return;
        dockFold[dockMode()] = folded;
        packed = theme + workspace * 4 + prevWorkspace * 16 + int(dockFold[0]) * 32 +
                 int(!autoRecoveryPreference) * 64 + int(dockFold[1]) * 128;
        WritePrivateProfileStringW(L"UI", L"Layout", to_wstring(packed).c_str(), path.c_str());
    } else {
        if (!path.empty())
            packed = GetPrivateProfileIntW(L"UI", L"Layout", 0, path.c_str());
        localOptions(false);
        applyTheme(packed & 3);
        workspace = min(2, int((packed >> 2) & 3));
        prevWorkspace = (packed >> 4) & 1;
        dockPanel = dockMode();
        dockFold[0] = (packed & 32) != 0;
        dockFold[1] = (packed & 128) != 0;
        folded = dockFold[dockPanel];
        autoRecoveryPreference = (packed & 64) == 0;
    }
#endif
}
COLORREF ref(P p) {
    return RGB(r(p), g(p), b(p));
}
void dark(HWND h) {
    auto lib = LoadLibraryW(L"dwmapi.dll");
    if (lib) {
        using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto fn = (Fn)GetProcAddress(lib, "DwmSetWindowAttribute");
        BOOL on = theme != 1;
        if (fn)
            fn(h, 20, &on, 4);
        FreeLibrary(lib);
    }
}
void message(const Str& s) {
    MessageBoxW(win, s.c_str(), L"提示", MB_OK | MB_ICONINFORMATION);
}
int ask(const Str& s, UINT kind = MB_YESNO) {
    return MessageBoxW(win, s.c_str(), L"确认", kind | MB_ICONQUESTION);
}
Str num(int i) {
    return to_wstring(i);
}
int number(const Str& s, int low, int high) {
    wchar_t* end = nullptr;
    long n = wcstol(s.c_str(), &end, 10);
    check(!s.empty() && end && !*end && n >= low && n <= high, L"输入值超出范围，操作已取消。");
    return int(n);
}
bool chooseTextFont(Str& face, int& pixels, bool& heavy) {
    LOGFONTW font{};
    font.lfHeight = -S(pixels);
    font.lfWeight = heavy ? FW_BOLD : FW_NORMAL;
    font.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(font.lfFaceName, face.c_str(), _TRUNCATE);
    CHOOSEFONTW dialog{sizeof(dialog)};
    dialog.hwndOwner = win;
    dialog.lpLogFont = &font;
    dialog.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS | CF_LIMITSIZE;
    dialog.nSizeMin = 1;
    dialog.nSizeMax = 1000;
    if (!ChooseFontW(&dialog)) {
        check(CommDlgExtendedError() == 0, L"无法打开系统字体选择器。");
        return false;
    }
    face = font.lfFaceName;
    pixels = clamp(rnd(abs(font.lfHeight) / dpi), 1, 1500);
    heavy = font.lfWeight >= FW_SEMIBOLD;
    return true;
}
struct Field {
    Str label, value;
    vector<Str> choices;
};
LRESULT CALLBACK formProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_DRAWITEM: {
        auto p = (DRAWITEMSTRUCT*)l;
        if (p->CtlType != ODT_BUTTON)
            break;
        HDC cv = p->hDC;
        auto rc = p->rcItem;
        bool primary = p->CtlID == IDOK;
        SetDCBrushColor(cv, ref(PANEL));
        FillRect(cv, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
        auto br = SelectObject(cv, GetStockObject(DC_BRUSH)),
             pn = SelectObject(cv, GetStockObject(NULL_PEN));
        SetDCBrushColor(cv, ref(p->itemState & ODS_SELECTED ? TINT : primary ? ACC : SOFT));
        RoundRect(cv, 0, 0, rc.right + 1, rc.bottom + 1, S(13), S(13));
        SelectObject(cv, br);
        SelectObject(cv, pn);
        auto ft = SelectObject(cv, headFont);
        SetBkMode(cv, TRANSPARENT);
        SetTextColor(cv, ref(primary && !(p->itemState & ODS_SELECTED) ? ONACC : TXT));
        DrawTextW(cv, primary ? L"确定" : L"取消", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(cv, ft);
        if (p->itemState & ODS_FOCUS) {
            InflateRect(&rc, -3, -3);
            DrawFocusRect(cv, &rc);
        }
        return TRUE;
    }
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL) {
            SetWindowLongPtrW(h, GWLP_USERDATA, LOWORD(w));
            ShowWindow(h, SW_HIDE);
            return 0;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)w;
        SetBkColor(dc, ref(m == WM_CTLCOLOREDIT ? SOFT : PANEL));
        SetTextColor(dc, ref(TXT));
        SetDCBrushColor(dc, ref(m == WM_CTLCOLOREDIT ? SOFT : PANEL));
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(h, &rc);
        SetDCBrushColor((HDC)w, ref(PANEL));
        FillRect((HDC)w, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
        return 1;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
bool form(Str title, vector<Field>& fields, Str note = L"") {
    int rows = int(fields.size()), height = 28 + rows * 44 + 58 + (note.empty() ? 0 : 32), width = 446;
    RECT wr;
    GetWindowRect(win, &wr);
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT rc{0, 0, S(width), S(height)};
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"ImageFormWindow", title.c_str(), style,
                             (wr.left + wr.right - S(width)) / 2, (wr.top + wr.bottom - S(height)) / 2,
                             rc.right - rc.left, rc.bottom - rc.top, win, nullptr, inst, nullptr);
    check(h != nullptr, L"无法打开窗口。");
    dark(h);
    auto ctrl = [&](LPCWSTR cls, Str str, int x, int y, int w, int ht, int id, DWORD st) {
        HWND e = CreateWindowExW(0, cls, str.c_str(), WS_CHILD | WS_VISIBLE | st, S(x), S(y), S(w),
                                 S(ht), h, (HMENU)(INT_PTR)id, inst, nullptr);
        SendMessageW(e, WM_SETFONT, (WPARAM)uiFont, TRUE);
        return e;
    };
    vector<HWND> ed;
    for (int i = 0; i < rows; i++) {
        int y = 23 + i * 44;
        auto& f = fields[i];
        ctrl(L"STATIC", f.label, 22, y, 147, 28, 0, SS_CENTERIMAGE);
        if (f.choices.empty()) {
            auto e = ctrl(L"EDIT", f.value, 174, y + 1, 248, 25, 100 + i,
                          WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
            ed.push_back(e);
            SendMessageW(e, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(S(7), S(6)));
            SendMessageW(e, EM_SETLIMITTEXT, 1024, 0);
        } else {
            auto e = ctrl(L"COMBOBOX", L"", 174, y, 248, 240, 100 + i,
                          CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL);
            ed.push_back(e);
            for (auto& s : f.choices)
                SendMessageW(e, CB_ADDSTRING, 0, (LPARAM)s.c_str());
            SendMessageW(e, CB_SETCURSEL, _wtoi(f.value.c_str()), 0);
        }
    }
    if (!note.empty())
        ctrl(L"STATIC", note, 22, height - 87, 410, 28, 0, SS_CENTERIMAGE);
    ctrl(L"BUTTON", L"取消", 224, height - 49, 92, 31, IDCANCEL, WS_TABSTOP | BS_OWNERDRAW);
    ctrl(L"BUTTON", L"确定", 328, height - 49, 94, 31, IDOK, WS_TABSTOP | BS_OWNERDRAW);
    EnableWindow(win, FALSE);
    ShowWindow(h, SW_SHOW);
    SetFocus(ed[0]);
    SendMessageW(ed[0], EM_SETSEL, 0, -1);
    MSG m;
    while (IsWindowVisible(h) && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && (m.wParam == VK_RETURN || m.wParam == VK_ESCAPE)) {
            SendMessageW(h, WM_COMMAND, m.wParam == VK_RETURN ? IDOK : IDCANCEL, 0);
            continue;
        }
        if (!IsDialogMessageW(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    bool good = GetWindowLongPtrW(h, GWLP_USERDATA) == IDOK;
    EnableWindow(win, TRUE);
    SetForegroundWindow(win);
    if (good)
        for (int i = 0; i < rows; i++) {
            auto& f = fields[i];
            if (!f.choices.empty())
                f.value = num(int(SendMessageW(ed[i], CB_GETCURSEL, 0, 0)));
            else {
                wchar_t s[1100]{};
                GetWindowTextW(ed[i], s, 1100);
                f.value = s;
            }
        }
    DestroyWindow(h);
    SetFocus(win);
    return good;
}
int input(Str label, int v, int lo, int hi) {
    vector<Field> f{{L"数值", num(v)}};
    if (!form(label, f, L"可输入范围   " + num(lo) + L" 至 " + num(hi)))
        return v;
    return number(f[0].value, lo, hi);
}
Str pathDialog(int kind) {
    wchar_t file[4096]{};
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner = win;
    of.lpstrFile = file;
    of.nMaxFile = 4096;
    of.nFilterIndex = 1;
    of.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_DONTADDTORECENT | OFN_EXPLORER;
    if (kind == 7) {
        of.lpstrTitle = L"保存为新的工作流模板";
        of.lpstrFilter = L"Rx-PS 工作流模板\0*.rxpt\0";
        of.lpstrDefExt = L"rxpt";
        wcsncpy_s(file, origin.empty() ? L"未命名" : stem(origin).c_str(), _TRUNCATE);
        if (!GetSaveFileNameW(&of))
            return {};
        check(ext(file) == L".rxpt", L"模板请用 .rxpt 扩展名。");
        return file;
    }
    if (kind >= 3) {
        of.Flags |= OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
        of.lpstrTitle = kind == 3   ? L"保存可编辑工程"
                        : kind == 6 ? L"导出 8 位 PSD 副本"
                                    : L"导出高精度母版";
        of.lpstrFilter = kind == 3   ? L"智能分层工程\0*.rxp\0"
                         : kind == 4 ? L"TIFF 母版\0*.tif;*.tiff\0"
                         : kind == 5 ? L"16 位 PNG\0*.png\0"
                                     : L"分层 PSD\0*.psd\0";
        of.lpstrDefExt = kind == 3 ? L"rxp" : kind == 4 ? L"tif" : kind == 5 ? L"png" : L"psd";
        Str name = origin.empty() ? L"未命名" : stem(origin);
        if (kind != 3)
            name += L" - 输出";
        wcsncpy_s(file, name.c_str(), _TRUNCATE);
        if (!GetSaveFileNameW(&of))
            return L"";
        check(ext(file) == Str(L".") + of.lpstrDefExt || (kind == 4 && ext(file) == L".tiff"),
              L"请使用所选格式的扩展名。");
        return file;
    }
    if (!kind) {
        of.Flags |= OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
        of.lpstrTitle = L"打开图像";
        of.lpstrFilter =
            L"图像与工程\0*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.gif;*.psd;*.webp;*.rxp;*.dng;*.nef;*."
            L"nrw;*.cr2;*.cr3;*.arw;*.rw2;*.orf;*.raf;*.pef;*.srw;*.raw;*.3fr;*.iiq;*.rwl;*.rxpt\0相机 "
            L"RAW\0*.dng;*.nef;*.nrw;*.cr2;*.cr3;*.arw;*.rw2;*.orf;*.raf;*.pef;*.srw;*.raw;*.3fr;*.iiq;*"
            L".rwl\0所有文件\0*.*\0";
        if (!GetOpenFileNameW(&of))
            return L"";
    } else {
        of.lpstrTitle = kind == 1 ? L"保存分层 PSD" : L"导出图像";
        of.Flags |= OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
        of.lpstrFilter = kind == 1 ? L"分层 Photoshop 文档\0*.psd\0"
                                   : L"PNG 图像\0*.png\0JPEG 图像\0*.jpg;*.jpeg\0TIFF "
                                     L"图像\0*.tif;*.tiff\0BMP 图像\0*.bmp\0";
        of.lpstrDefExt = kind == 1 ? L"psd" : L"png";
        Str name = origin.empty() ? L"未命名" : stem(origin);
        if (kind == 1 && ext(origin) == L".psd" && project.empty())
            name += L" - 副本";
        wcsncpy_s(file, name.c_str(), _TRUNCATE);
        if (!GetSaveFileNameW(&of))
            return L"";
        if (kind == 1)
            check(ext(file) == L".psd", L"工程请用 .psd 扩展名。");
        else {
            auto suffix = ext(file);
            check(suffix == L".png" || suffix == L".jpg" || suffix == L".jpeg" || suffix == L".tif" ||
                      suffix == L".tiff" || suffix == L".bmp", L"请选择 PNG、JPEG、TIFF 或 BMP 扩展名。");
        }
    }
    return file;
}

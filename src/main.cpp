#if defined(MZ_PERF) || defined(MZ_REVIEW)
#include "form.h"
#include "record.h"
#endif
#include "input.h"
#ifdef MZ_GUIDE
#include "guide.h"
#endif
#ifdef MZ_GUI_TEST
#include "uitest.h"
#endif
#ifdef MZ_STUDIO
#include "studio_test.h"
#endif
#ifdef MZ_REVIEW
#include "review.h"
#endif
#ifdef MZ_PERF
#define RX_OPTIMIZED
#include "perf.h"
#endif
#ifdef MZ_TEST
#include "test.h"
#endif
#ifdef MZ_COMMERCIAL_TEST
#include "commercial_test.h"
#endif
bool ready = false, reporting = false;
HICON taskIcon = nullptr;
HICON squareIcon() {
    auto res = FindResourceW(inst, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (!res)
        return nullptr;
    auto png = (PBYTE)LockResource(LoadResource(inst, res));
    return png ? CreateIconFromResourceEx(png, SizeofResource(inst, res), TRUE, 0x30000, 48, 48,
                                          LR_DEFAULTCOLOR)
               : nullptr;
}
void updateFonts() {
    auto font = [](int h, int weight) {
        return CreateFontW(-S(h), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           L"Microsoft YaHei UI");
    };
    band.release();
    for (HFONT f : {smallFont, uiFont, headFont, logoFont})
        if (f)
            DeleteObject(f);
    smallFont = font(13, 400);
    uiFont = font(14, 400);
    headFont = font(14, 600);
    logoFont = font(18, 700);
}
void errors(Str msg) {
    if (reporting)
        return;
    reporting = true;
    try {
        abortDrag();
    } catch (...) {
    }
    message(msg);
    reporting = false;
}
LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    try {
        switch (m) {
        case WM_MEASUREITEM: {
            auto p = (MEASUREITEMSTRUCT*)l;
            if (w == 0 && p && p->CtlType == ODT_MENU && p->itemData) {
                p->itemWidth = S(257);
                p->itemHeight = S(((MenuEntry*)p->itemData)->divider ? 9 : 32);
                return TRUE;
            }
            break;
        }
        case WM_DRAWITEM:
            if (drawMenuItem((DRAWITEMSTRUCT*)l))
                return TRUE;
            break;
        case WM_NCCALCSIZE: {
            if (w && IsZoomed(h)) {
                MONITORINFO mi{sizeof(mi)};
                GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
                ((NCCALCSIZE_PARAMS*)l)->rgrc[0] = mi.rcWork;
            }
            return 0;
        }
        case WM_NCHITTEST:
            if (ready) {
                POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
                ScreenToClient(h, &p);
                if (!IsZoomed(h)) {
                    int k = S(5);
                    bool lt = p.x < k, rt = p.x >= pw - k, t = p.y < k, bottom = p.y >= ph - k;
                    if (t)
                        return lt ? HTTOPLEFT : rt ? HTTOPRIGHT : HTTOP;
                    if (bottom)
                        return lt ? HTBOTTOMLEFT : rt ? HTBOTTOMRIGHT : HTBOTTOM;
                    if (lt || rt)
                        return lt ? HTLEFT : HTRIGHT;
                }
                if (p.y < S(52) && !testHit(int(p.x / dpi), int(p.y / dpi)))
                    return HTCAPTION;
                return HTCLIENT;
            }
            break;
        case WM_GETMINMAXINFO: {
            auto info = (MINMAXINFO*)l;
            info->ptMinTrackSize = {S(946), S(660)};
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            if (ready && w != SIZE_MINIMIZED) {
                layout();
                fit();
                refresh();
            }
            return 0;
        case WM_DPICHANGED: {
            dpi = LOWORD(w) / 96.;
            updateFonts();
            auto z = (RECT*)l;
            SetWindowPos(h, 0, z->left, z->top, z->right - z->left, z->bottom - z->top,
                         SWP_NOACTIVATE | SWP_NOZORDER);
            if (ready) {
                layout();
                fit();
                refresh();
            }
            return 0;
        }
        case WM_PAINT: {
            PaintDamage areas(h);
            PAINTSTRUCT ps;
            auto dst = BeginPaint(h, &ps);
            try {
                if (ready)
                    areas.draw(dst, ps.rcPaint);
            } catch (...) {
                EndPaint(h, &ps);
                throw;
            }
            EndPaint(h, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            if (ready) {
                RECT rc{0, 0, pw, ph};
                paint((HDC)w, rc);
            }
            return 0;
        case WM_SETCURSOR:
            if (ready && LOWORD(l) == HTCLIENT) {
                LPCWSTR cur = IDC_ARROW;
                if (view.inside(mx, my))
                    cur = (holdingSpace || tool == HAND) ? IDC_HAND
                          : tool == MOVE                 ? IDC_SIZEALL
                          : tool == TEXTTOOL             ? IDC_IBEAM
                                                         : IDC_CROSS;
                else if (hover)
                    cur = IDC_HAND;
                if (!drag && view.inside(mx, my)) {
                    int node = xf.hoverNode();
                    if (node)
                        cur = node == 6 ? IDC_HAND : node % 2 ? IDC_SIZENWSE : IDC_SIZENESW;
                }
                SetCursor(LoadCursor(nullptr, cur));
                return TRUE;
            }
            break;
        case WM_TIMER:
            if (ready && w == recovery::timer) {
                try {
                    if (recoveryTick())
                        notice(L"本机恢复快照已更新");
                } catch (const Error& e) {
                    notice(L"自动保存失败 · " + e.msg);
                } catch (...) {
                    notice(L"自动保存失败，请尽快手动保存工程。");
                }
                return 0;
            }
            if (ready && !IsIconic(h)) {
                if (w == 2) {
                    KillTimer(h, 2);
                    if (hover && !drag && !tipVisible && GetForegroundWindow() == h) {
                        tipVisible = true;
                        refresh();
                    }
                } else if (w == 1) {
                    memory();
                    damage(0, S(H - 36), pw, S(37));
                }
            }
            return 0;
        case WM_LBUTTONDOWN:
        case WM_MBUTTONDOWN:
            SetFocus(h);
            pointer(GET_X_LPARAM(l), GET_Y_LPARAM(l));
            mouseStart(m == WM_MBUTTONDOWN);
            return 0;
        case WM_LBUTTONDBLCLK: {
            if (previewActive)
                return 0;
            pointer(GET_X_LPARAM(l), GET_Y_LPARAM(l));
            int id = testHit(mx, my);
            if (id >= LAYER && id < LAYER + 40) {
                doc.select(id - LAYER);
                bool thumb = mx >= side + 46 && mx < side + 90;
                command(thumb && doc.layer().img.obj    ? GRADEOBJ
                        : thumb && doc.layer().img.type ? EDITTYPE
                        : thumb && doc.layer().adjustsExposure() ? EDIT_EXPOSURE
                                                        : RENAME);
            } else if (view.inside(mx, my) && tool == CROP && doc.sel.active())
                command(CROPNOW);
            else
                mouseStart();
            return 0;
        }
        case WM_MOUSEMOVE:
            if (ready) {
                TRACKMOUSEEVENT tr{sizeof(tr), TME_LEAVE, h, 0};
                TrackMouseEvent(&tr);
                mouseMove(GET_X_LPARAM(l), GET_Y_LPARAM(l));
            }
            return 0;
        case WM_MOUSELEAVE:
            if (!drag && ready) {
                pointer(-20, -20);
                tipVisible = false;
                hover = 0;
                KillTimer(h, 2);
                refresh();
            }
            return 0;
        case WM_RBUTTONUP: {
            if (drag) {
                abortDrag();
                return 0;
            }
            if (previewActive)
                return 0;
            pointer(GET_X_LPARAM(l), GET_Y_LPARAM(l));
            int id = testHit(mx, my);
            if (id >= LAYER && id < LAYER + 40) {
                doc.select(id - LAYER);
                refresh();
                menu(3, px, py);
            } else if (view.inside(mx, my)) {
                if (tool == ZOOM)
                    scaleAt(zoom * .8, px, py);
                else
                    command(BRUSHSIZE);
            }
            return 0;
        }
        case WM_LBUTTONUP:
        case WM_MBUTTONUP:
            mouseEnd(GET_X_LPARAM(l), GET_Y_LPARAM(l));
            return 0;
        case WM_CAPTURECHANGED:
            if (drag)
                abortDrag();
            return 0;
        case WM_MOUSEWHEEL: {
            if (drag)
                return 0;
            POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &pt);
            pointer(pt.x, pt.y);
            int z = GET_WHEEL_DELTA_WPARAM(w);
            if (!hideUI && rowsRect.inside(mx, my)) {
                scrollY += z < 0 ? 1 : -1;
                refresh();
            } else if (view.inside(mx, my))
                scaleAt(zoom * pow(1.19, z / 120.), px, py);
            return 0;
        }
        case WM_KEYDOWN:
            keypress(int(w));
            return 0;
        case WM_SYSKEYDOWN:
            if (w == VK_BACK || down(VK_CONTROL)) {
                keypress(int(w));
                return 0;
            }
            break;
        case WM_SYSCHAR:
            return 0;
        case WM_KEYUP:
            if (w == VK_SPACE) {
                holdingSpace = false;
                refresh();
            }
            return 0;
        case WM_KILLFOCUS:
            holdingSpace = false;
            tipVisible = false;
            hover = 0;
            KillTimer(h, 2);
            if (ready)
                refresh();
            break;
        case WM_DROPFILES: {
            HDROP drop = (HDROP)w;
            vector<Str> dropped;
            struct DropRelease {
                HDROP handle;
                ~DropRelease() { DragFinish(handle); }
            } release{drop};
            if (drag || previewActive)
                return 0;
            bool asLayer = down(VK_SHIFT);
            auto count = min(DragQueryFileW(drop, 0xffffffff, nullptr, 0), asLayer ? 1u : unsigned(tabLimit));
            for (unsigned i = 0; i < count; ++i) {
                auto length = DragQueryFileW(drop, i, nullptr, 0);
                if (length && length < 32767) {
                    Str path(length + 1, L'\0');
                    if (DragQueryFileW(drop, i, path.data(), length + 1) == length) {
                        path.resize(length);
                        dropped.push_back(move(path));
                    }
                }
            }
            for (const auto& path : dropped)
                openPath(path, asLayer);
            return 0;
        }
        case WM_CLOSE:
            if (drag)
                abortDrag();
            if (previewActive) {
                command(CANCELFX);
                return 0;
            }
            if (closeAllTabs())
                DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            ready = false;
            KillTimer(h, 1);
            KillTimer(h, 2);
            KillTimer(h, recovery::timer);
            PostQuitMessage(0);
            return 0;
        }
    } catch (Error& e) {
        errors(e.msg);
        return 0;
    } catch (const bad_alloc&) {
        errors(L"可用内存不足，操作已取消。请保存工程、清空历史记录或减小图片尺寸。");
        return 0;
    } catch (...) {
        errors(L"操作无法完成，请检查文件或图层状态。");
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE module, HINSTANCE, LPWSTR, int show) {
    try {
        inst = module;
        limitMemory();
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ok(CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
        pool.start();
#ifdef MZ_TEST
        return testRun();
#else
        preferences(false);
        recentFiles(false);
        hideUI = workspace == 2;
        Gdiplus::GdiplusStartupInput gdi;
        ULONG_PTR token;
        Gdiplus::GdiplusStartup(&token, &gdi, nullptr);
        WNDCLASSW wc{};
        wc.lpfnWndProc = windowProc;
        wc.hInstance = module;
        wc.lpszClassName = L"OfflineImageWindow";
        wc.style = CS_DBLCLKS;
        taskIcon = squareIcon();
        wc.hIcon = taskIcon ? taskIcon : LoadIconW(inst, MAKEINTRESOURCEW(1));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassW(&wc);
        wc.lpfnWndProc = formProc;
        wc.lpszClassName = L"ImageFormWindow";
        RegisterClassW(&wc);
        RECT desk;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &desk, 0);
        dpi = GetDpiForSystem() / 96.;
        int sw = desk.right - desk.left, sh = desk.bottom - desk.top;
        dpi = min({dpi, sw / 955., sh / 668.});
        updateFonts();
        int width = min(S(1470), sw - S(28)), height = min(S(950), sh - S(25));
        win = CreateWindowExW(WS_EX_ACCEPTFILES, L"OfflineImageWindow", L"分层示例", WS_OVERLAPPEDWINDOW,
                              desk.left + (sw - width) / 2, desk.top + (sh - height) / 2, width, height,
                              0, 0, module, nullptr);
        check(win != nullptr, L"无法创建窗口。");
        dark(win);
        layout();
        color(fg);
        int argc = 0;
        auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
        Str path = argc > 1 ? args[1] : L"";
#ifdef MZ_COMMERCIAL_TEST
        extern bool recoveryWorker;
        if (path == L"--recovery-worker") {
            recoveryWorker = true;
            path.clear();
        }
#endif
        LocalFree(args);
        if (path.empty())
            fresh(demo(), L"分层示例");
        else {
            try {
                openPath(path);
            } catch (Error& e) {
                message(e.msg);
                fresh(demo(), L"分层示例");
            }
        }
        ready = true;
        memory();
        ShowWindow(win, show);
        UpdateWindow(win);
        SetTimer(win, 1, 500, nullptr);
#ifndef MZ_GUI_TEST
        SetTimer(win, recovery::timer, recovery::interval, nullptr);
        if (!IsIconic(win) && path.empty()) {
            for (const auto& entry : recovery::entries())
                if (recovery::available(entry.path)) {
                    notice(L"有可用崩溃恢复副本 · 文件 → 打开崩溃恢复副本");
                    break;
                }
        }
#endif
#ifdef MZ_GUIDE
        return captureGuide();
#elif defined(MZ_STUDIO)
        return studio::runTests();
#elif defined(MZ_REVIEW)
        return review::run();
#elif defined(MZ_PERF)
        return perfTest();
#elif defined(MZ_COMMERCIAL_TEST)
        return commercialTest();
#elif defined(MZ_GUI_TEST)
        return guiTest();
#endif
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        band.release();
        for (HFONT f : {smallFont, uiFont, headFont, logoFont})
            DeleteObject(f);
        if (taskIcon)
            DestroyIcon(taskIcon);
        wic->Release();
        Gdiplus::GdiplusShutdown(token);
        CoUninitialize();
        return 0;
#endif
    } catch (Error& e) {
        message(e.msg);
    } catch (...) {
        message(L"启动失败，请检查内存或临时目录空间。");
    }
    return 1;
}

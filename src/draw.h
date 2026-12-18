#pragma once
#include "form.h"
enum Id {
    NEW = 100,
    OPEN,
    PLACE,
    DEMO,
    SAVE,
    SAVEAS,
    EXPORT,
    EXITAPP,
    UNDO,
    REDO,
    CUT,
    COPY,
    COPYALL,
    PASTE,
    CLEAR,
    FILLFG,
    FILLBG,
    TRANSFORM,
    EMPTYHISTORY,
    RESIZE,
    CANVASSIZE,
    CW,
    CCW,
    FLIPX,
    FLIPY,
    CROPNOW,
    ADD,
    DUP,
    DEL,
    RENAME,
    UP,
    DOWN,
    MERGE,
    FLATTEN,
    MASK,
    DELMASK,
    LOCKL,
    VIS,
    ALL,
    NONE,
    INVERSE,
    FIT,
    ACTUAL,
    PLUS,
    MINUS,
    GRID,
    TOGGLEUI,
    HELP,
    ABOUT,
    MODES,
    LAYERS,
    HISTORY,
    SWAP,
    COLOR,
    SECOND,
    HEXCOLOR,
    BRUSHSIZE,
    HARDNESS,
    STRENGTH,
    THICKNESS,
    SHAPEFILL,
    TOLERANCE,
    RADIAL,
    FONTSIZE,
    FONTNAME,
    BOLD,
    EDITTYPE,
    STAMPVISIBLE,
    LOADALPHA,
    APPLYMASK,
    CENTERLAYER,
    RASTERIZE,
    ALPHA = 200,
    SV,
    HUE,
    MENU = 250,
    TOOL = 300,
    SWATCH = 350,
    LAYER = 400,
    EYE = 450,
    LMASK = 500,
    HIST = 550,
    MODE = 610,
    EFFECT = 700
};
enum UiCommand {
    SKIN = 900,
    WORK = 904,
    COLLAPSE = 908,
    WIN_MIN,
    WIN_MAX,
    WIN_CLOSE,
    SLIDE_SIZE,
    SLIDE_POWER,
    SLIDE_HARD,
    OPACITYVAL,
    DRAGROW,
    COPYFX,
    MAKEOBJ,
    GRADEOBJ,
    REPLACEOBJ,
    RESETOBJ,
    INKS,
    COPYRASTER,
    PLACESTUDIO,
    COLORSET,
    PROOFSET,
    PROOFTOGGLE,
    ASSIGNICC,
    MASTEROUT,
    PSDEXPORT,
    OBJINFO,
    EXDOWN,
    EXUP,
    PRESERVE,
    SEPARATE,
    PROOFRASTER,
    POPADJUST,
    NATIVEFILL,
    TAB_CLOSE,
    TAB_NEXT,
    TAB_PREV,
    RECENT_FILES,
    RECOVERY_LIST,
    RECOVERY_TOGGLE,
    TAB_COPY_LAYER,
    PSD_REPORT,
    BATCH_EXPORT,
    COMMAND_SEARCH,
    FEATHER_MASK,
    COLOR_RANGE,
    EDIT_GUIDES,
    SNAP_GUIDES,
    ALIGN_LAYERS,
    SAVE_TEMPLATE,
    REFINE_SELECTION,
    PARAGRAPH_SETTINGS,
    TOGGLE_CLIPPING,
    ADD_EXPOSURE,
    EDIT_EXPOSURE,
    BATCH_FOLDER, MAKE_GROUP, SELECT_GROUP, SHOW_GROUP, BREAK_GROUP, COLOR_OVERLAY,
    PATH_SELECT, PATH_CLEAR, PERSPECTIVE, PSD_STRUCTURE,
    DOCK_DESIGN, DOCK_PHOTO, DOCK_COLOR, PREFLIGHT, NUM_TRANSFORM, EDGE_MASK,
    REPEAT_LOOK, TOGGLE_FAVORITE, SAVED_LOOK, CUSTOM_KEYS,
    TRANS_APPLY, TRANS_CANCEL, TRANS_RESET,
    EDGE_LESS, EDGE_MORE, EDGE_ADD, EDGE_SUB, EDGE_BRUSH, EDGE_UNDO, EDGE_REDO,
    EDGE_CHECKER, EDGE_BLACK, EDGE_WHITE, EDGE_GRAY, EDGE_OVERLAY,
    TAB_HIT = 1040,
    TAB_X = 1050
};
enum TypeAction { TYPE_APPLY = 1100, TYPE_CANCEL, TYPE_PICK, TYPE_POSITION, TYPE_ALPHA, TYPE_SPACING };
struct LiveText {
    HWND edit = nullptr;
    TypeSpec spec{};
    bool replace = false, picking = false;
    P oldColor = 0;
    PointMap map;
    int anchor = -1;
    struct Version { TypeSpec spec; DWORD lo, hi; };
    list<Version> undo,redo;
    TypeSpec last;
    bool restoring = false, richHistory = false;
} live;
pair<int,int> textRange();
LetterStyle selectedFont();
P selectedInk();
void drawTextCursor();

Str tabTitle(int index);
bool tabDirty(int index);
extern int tabCount, activeTab;
Box modeAnchor;
int movingLayer = -1, overLayer = -1, startRowY = 0;
bool movingRow = false;
ULONGLONG hoverSince = 0;
bool tipVisible = false;
const wchar_t* menus[] = {L"文件", L"编辑", L"图像", L"图层", L"选择", L"滤镜", L"视图", L"帮助"};
int W = 0, H = 0, pw = 0, ph = 0, side = 0, mx = -1, my = -1, px = 0, py = 0, hover = 0, scrollY = 0;
int drag = 0, ax = 0, ay = 0, bx = 0, by = 0, screenX, screenY, offx, offy;
bool selecting() {
    return drag == TOOL + RECTSEL || drag == TOOL + OVALSEL || drag == TOOL + LASSO || drag == TOOL + CROP;
}
double zoom = 1;
int ox = 0, oy = 0;
bool grid = false, hideUI = false, historyTab = false, holdingSpace = false;
Box view, svRect, hueRect, rowsRect;
int rowH = 48;
vector<POINT> points;
struct Control {
    int id;
    Box box;
    Str tip;
};
vector<Control> controls;
Control dragging;
Str feedback;
ULONGLONG feedbackTime = 0;
void refresh() {
    InvalidateRect(win, nullptr, FALSE);
}
void notice(Str text) {
    feedback = move(text);
    feedbackTime = GetTickCount64() + 4200;
    refresh();
}
void layout() {
    RECT rc;
    GetClientRect(win, &rc);
    pw = rc.right;
    ph = rc.bottom;
    W = rnd(pw / dpi);
    H = rnd(ph / dpi);
    side = hideUI ? W : W - (W < 1130 ? 264 : W < 1280 ? 290 : 312);
    int left = hideUI ? 0 : 100, top = tabCount > 1 ? 134 : 102;
    view = {left, top, side - left, H - top - 36};
}
Box dev(Box z) {
    return {S(z.x), S(z.y), S(z.right()) - S(z.x), S(z.bottom()) - S(z.y)};
}
int sx(double x) {
    return ox + rnd(zoom * x);
}
int sy(double y) {
    return oy + rnd(zoom * y);
}
int ix(int x) {
    return int(floor((x - ox) / zoom));
}
int iy(int y) {
    return int(floor((y - oy) / zoom));
}
void center() {
    auto z = dev(view);
    ox = z.x + (z.w - rnd(doc.w * zoom)) / 2;
    oy = z.y + (z.h - rnd(doc.h * zoom)) / 2;
}
void fit() {
    auto z = dev(view);
    zoom = clamp(min((z.w - S(56)) / double(doc.w), (z.h - S(64)) / double(doc.h)), .005, 8.);
    center();
}
void scaleAt(double k, int x, int y) {
    k = clamp(k, .005, 64.);
    ox = x - rnd((x - ox) * k / zoom);
    oy = y - rnd((y - oy) * k / zoom);
    zoom = k;
    refresh();
}
Str pct() {
    return zoom < .1 ? num(rnd(zoom * 1000) / 10) + L"." + num(rnd(zoom * 1000) % 10) + L"%"
                     : num(rnd(zoom * 100)) + L"%";
}
Str hex(P c) {
    wchar_t t[16];
    swprintf_s(t, L"#%06X", c & 0xffffff);
    return t;
}
void titleBar() {
    Str s = (dirty() ? L"●  " : Str()) + (origin.empty() ? L"未命名" : leaf(origin));
    SetWindowTextW(win, s.c_str());
}
int testHit(int x, int y, Control* out = nullptr) {
    for (auto it = controls.rbegin(); it != controls.rend(); it++)
        if (it->box.inside(x, y)) {
            if (out)
                *out = *it;
            return it->id;
        }
    return 0;
}
Buffer band;
HDC dc;
int topY = 0, bottomY = 0;
bool collecting = false;
int Y(double y) {
    return S(y) - topY;
}
void hit(int id, Box z, Str tip = L"") {
    if (collecting && id)
        controls.push_back({id, z, move(tip)});
}
void rawRect(int x, int y, int w, int h, P c) {
    if (w <= 0 || h <= 0 || y >= bottomY || y + h < topY)
        return;
    RECT rc{x, y - topY, x + w, y + h - topY};
    SetDCBrushColor(dc, ref(c));
    FillRect(dc, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
}
void rect(Box z, P c) {
    auto q = dev(z);
    rawRect(q.x, q.y, q.w, q.h, c);
}
void rr(Box z, P c, int rad = 6) {
    if (S(z.bottom()) < topY || S(z.y) >= bottomY)
        return;
    if (z.w <= 0 || z.h <= 0)
        return;
    if (rad >= 5) {
        using namespace Gdiplus;
        auto px = dev(z);
        float x = float(px.x), y = float(px.y - topY), w = float(px.w), h = float(px.h);
        float d = min({float(S(rad * 2)), w, h});
        Graphics gfx(dc);
        gfx.SetSmoothingMode(SmoothingModeAntiAlias);
        gfx.SetPixelOffsetMode(PixelOffsetModeHalf);
        SolidBrush brush(Color{c});
        GraphicsPath path;
        path.AddArc(x, y, d, d, 180.f, 90.f);
        path.AddArc(x + w - d, y, d, d, 270.f, 90.f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
        path.AddArc(x, y + h - d, d, d, 90.f, 90.f);
        path.CloseFigure();
        gfx.FillPath(&brush, &path);
        return;
    }
    auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
    auto br = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, ref(c));
    RoundRect(dc, S(z.x), Y(z.y), S(z.right()) + 1, Y(z.bottom()) + 1, S(rad * 2), S(rad * 2));
    SelectObject(dc, br);
    SelectObject(dc, pen);
}
void label(Box z, const Str& s, P c = TXT, int align = 0, HFONT font = nullptr) {
    if (S(z.bottom()) < topY || S(z.y) >= bottomY)
        return;
    auto rc = dev(z).rect();
    OffsetRect(&rc, 0, -topY);
    SelectObject(dc, font ? font : uiFont);
    SetTextColor(dc, ref(c));
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s.c_str(), -1, &rc,
              DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS |
                  (align == 1   ? DT_CENTER
                   : align == 2 ? DT_RIGHT
                                : DT_LEFT));
}
enum Icon {
    IC_EYE = 50,
    IC_PLUS,
    IC_MINUS,
    IC_UP,
    IC_DOWN,
    IC_DUP,
    IC_MASK,
    IC_DEL,
    IC_UNDO,
    IC_REDO,
    IC_OUT,
    IC_LOCK,
    IC_UNLOCK,
    IC_SAVE,
    IC_SWAP,
    IC_DROP,
    IC_ADD,
    IC_FOLDER,
    IC_FIT,
    IC_CHECK,
    IC_STANDARD,
    IC_HIDE,
    IC_PHOTO,
    IC_FOCUS,
    IC_MINI,
    IC_MAXI,
    IC_RESTORE,
    IC_CLOSE,
    IC_GRAPH,
    IC_LAYER,
    IC_HIST,
    IC_LIGHT,
    IC_CURVE,
    IC_LEVEL,
    IC_PALETTE,
    IC_BALANCE,
    IC_BW,
    IC_DRAG,
    IC_MODE,
    IC_DOT
};
void icon(int id, int cx, int cy, P col = TXT, double size = 20) {
    if (S(cy + 14) < topY || S(cy - 14) > bottomY)
        return;
    using namespace Gdiplus;
    Graphics gfx(dc);
    gfx.SetSmoothingMode(SmoothingModeAntiAlias);
    gfx.TranslateTransform(float(S(cx)), float(Y(cy)));
    gfx.ScaleTransform(float(size * dpi / 24), float(size * dpi / 24));
    Pen pen(Color(col), 1.7f);
    pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    SolidBrush fill(Color{col});
    auto l = [&](int x, int y, int u, int v) { gfx.DrawLine(&pen, x, y, u, v); };
    auto circle = [&](int x, int y, int t) { gfx.DrawEllipse(&pen, x - t, y - t, 2 * t, 2 * t); };
    auto box = [&](int x, int y, int u, int v) { gfx.DrawRectangle(&pen, x, y, u, v); };
    auto path = [&](initializer_list<Point> p) { gfx.DrawLines(&pen, p.begin(), int(p.size())); };
    auto poly = [&](initializer_list<Point> p) { gfx.FillPolygon(&fill, p.begin(), int(p.size())); };
    switch (id) {
    case MOVE:
        l(-10, 0, 10, 0);
        l(0, -10, 0, 10);
        path({{-3, -7}, {0, -10}, {3, -7}});
        path({{-3, 7}, {0, 10}, {3, 7}});
        path({{-7, -3}, {-10, 0}, {-7, 3}});
        path({{7, -3}, {10, 0}, {7, 3}});
        break;
    case RECTSEL:
    case OVALSEL:
        pen.SetDashStyle(DashStyleDash);
        if (id == RECTSEL)
            box(-9, -7, 18, 14);
        else
            gfx.DrawEllipse(&pen, -10, -8, 20, 16);
        break;
    case LASSO:
        gfx.DrawEllipse(&pen, -10, -9, 20, 15);
        circle(-5, 6, 3);
        l(-3, 8, 2, 11);
        break;
    case WAND:
        l(-9, 9, 4, -4);
        l(-5, -8, -5, -3);
        l(-8, -6, -2, -6);
        l(5, -10, 5, -7);
        l(7, 0, 7, 6);
        l(4, 3, 10, 3);
        break;
    case CROP:
        path({{-6, -11}, {-6, 6}, {11, 6}});
        path({{-11, -6}, {6, -6}, {6, 11}});
        l(-3, 3, 9, -9);
        break;
    case PICK:
        path({{-9, 9}, {-8, 4}, {4, -8}, {8, -4}, {-4, 8}, {-9, 9}});
        l(0, -8, 8, 0);
        l(5, -5, 9, -9);
        break;
    case BRUSH:
        path({{-4, 2}, {6, -9}, {9, -9}, {9, -6}, {-1, 5}, {-4, 2}});
        poly({{-5, 3}, {-2, 6}, {-4, 9}, {-11, 10}, {-8, 4}});
        break;
    case ERASE:
        path({{-10, 3}, {2, -9}, {10, -1}, {0, 9}, {-4, 9}, {-10, 3}});
        l(-5, -2, 3, 6);
        l(0, 9, 10, 9);
        break;
    case HEAL:
        gfx.RotateTransform(-45.f);
        box(-10, -5, 20, 10);
        l(-4, -5, -4, 5);
        l(4, -5, 4, 5);
        l(-2, 0, 2, 0);
        l(0, -2, 0, 2);
        break;
    case PEN_TOOL:
        path({{-9, 10}, {-6,-2}, {3,-8}, {9,-2}, {3,7}, {-9,10}});
        circle(0,1,2);
        l(-9,10,-2,3);
        l(4,-10,11,-3);
        break;
    case STAMP:
        circle(0, -6, 4);
        path({{-2, -2}, {-3, 2}, {-8, 3}, {-9, 6}, {9, 6}, {8, 3}, {3, 2}, {2, -2}});
        l(-8, 10, 8, 10);
        break;
    case FILL:
        path({{-10, 1}, {-1, -8}, {7, 0}, {-2, 9}, {-10, 1}});
        l(-7, -10, -1, -3);
        l(-9, 1, 6, 1);
        poly({{9, 3}, {6, 8}, {9, 10}, {11, 8}});
        break;
    case GRAD: {
        LinearGradientBrush grad(Point(-9, 0), Point(9, 0), Color(col), Color(15, 0, 0, 0));
        gfx.FillRectangle(&grad, -9, -7, 18, 14);
        box(-9, -7, 18, 14);
        break;
    }
    case TEXTTOOL:
        path({{-8, -5}, {-8, -9}, {8, -9}, {8, -5}});
        l(0, -9, 0, 9);
        l(-4, 9, 4, 9);
        break;
    case LINE:
        l(-8, 8, 8, -8);
        break;
    case RECTANGLE:
        box(-9, -7, 18, 14);
        break;
    case ELLIPSE:
        circle(0, 0, 9);
        break;
    case HAND:
        path({{-6, 6},
              {-10, -1},
              {-8, -3},
              {-5, 0},
              {-5, -7},
              {-2, -8},
              {-2, -2},
              {-2, -10},
              {1, -10},
              {1, -2},
              {1, -8},
              {4, -8},
              {4, -2},
              {5, -6},
              {8, -6},
              {8, 3},
              {5, 9},
              {-3, 9},
              {-6, 6}});
        break;
    case ZOOM:
        circle(-2, -2, 7);
        l(3, 3, 10, 10);
        break;
    case IC_EYE:
    case IC_HIDE:
        gfx.DrawBezier(&pen, -11, 0, -5, -9, 5, -9, 11, 0);
        gfx.DrawBezier(&pen, -11, 0, -5, 9, 5, 9, 11, 0);
        circle(0, 0, 3);
        if (id == IC_HIDE)
            l(-9, -9, 9, 9);
        break;
    case IC_PLUS:
        l(0, -7, 0, 7);
        [[fallthrough]];
    case IC_MINUS:
        l(-7, 0, 7, 0);
        break;
    case IC_UP:
        path({{-6, 3}, {0, -3}, {6, 3}});
        break;
    case IC_DOWN:
    case IC_DROP:
        path({{-6, -3}, {0, 3}, {6, -3}});
        break;
    case IC_DUP:
        box(-5, -5, 14, 14);
        path({{-9, 5}, {-9, -9}, {5, -9}});
        break;
    case IC_MASK:
        box(-10, -7, 20, 14);
        circle(0, 0, 4);
        break;
    case IC_DEL:
        path({{-7, -5}, {-6, 9}, {6, 9}, {7, -5}});
        l(-9, -6, 9, -6);
        l(-3, -9, 3, -9);
        l(-2, -2, -2, 5);
        l(2, -2, 2, 5);
        break;
    case IC_UNDO:
    case IC_REDO: {
        int k = id == IC_UNDO ? 1 : -1;
        path({{-4 * k, -9}, {-9 * k, -4}, {-4 * k, 1}});
        l(-9 * k, -4, 3 * k, -4);
        gfx.DrawBezier(&pen, 3 * k, -4, 11 * k, -4, 11 * k, 8, 3 * k, 8);
        l(3 * k, 8, -4 * k, 8);
        break;
    }
    case IC_OUT:
        path({{-8, 2}, {-8, 9}, {8, 9}, {8, 2}});
        l(0, 3, 0, -10);
        path({{-5, -5}, {0, -10}, {5, -5}});
        break;
    case IC_LOCK:
    case IC_UNLOCK:
        box(-7, -1, 14, 11);
        gfx.DrawArc(&pen, -5, -10, 10, 12, 180.f, id == IC_LOCK ? 180.f : 120.f);
        l(-5, -4, -5, 0);
        if (id == IC_LOCK)
            l(5, -4, 5, 0);
        l(0, 3, 0, 6);
        break;
    case IC_SAVE:
        path({{-9, -9}, {5, -9}, {9, -5}, {9, 9}, {-9, 9}, {-9, -9}});
        box(-5, 1, 10, 8);
        l(-4, -5, 2, -5);
        break;
    case IC_SWAP:
        path({{-8, -5}, {8, -5}, {4, -9}});
        path({{8, 5}, {-8, 5}, {-4, 9}});
        break;
    case IC_FOLDER:
        path({{-10, -7}, {-3, -7}, {0, -4}, {10, -4}, {10, 8}, {-10, 8}, {-10, -7}});
        break;
    case IC_FIT:
        path({{-9, -3}, {-9, -8}, {-4, -8}});
        path({{4, -8}, {9, -8}, {9, -3}});
        path({{-9, 3}, {-9, 8}, {-4, 8}});
        path({{9, 3}, {9, 8}, {4, 8}});
        break;
    case IC_CHECK:
        path({{-8, 0}, {-2, 6}, {8, -6}});
        break;
    case IC_STANDARD:
        box(-10, -8, 20, 16);
        l(-5, -8, -5, 8);
        l(5, -8, 5, 8);
        break;
    case IC_PHOTO:
        box(-10, -8, 20, 16);
        circle(4, -3, 2);
        path({{-9, 5}, {-3, -1}, {5, 7}});
        break;
    case IC_FOCUS:
        path({{-4, -9}, {-9, -9}, {-9, -4}});
        path({{4, -9}, {9, -9}, {9, -4}});
        path({{-9, 4}, {-9, 9}, {-4, 9}});
        path({{4, 9}, {9, 9}, {9, 4}});
        circle(0, 0, 2);
        break;
    case IC_MINI:
        l(-7, 0, 7, 0);
        break;
    case IC_MAXI:
        box(-7, -7, 14, 14);
        break;
    case IC_RESTORE:
        box(-8, -4, 12, 12);
        path({{-4, -4}, {-4, -8}, {8, -8}, {8, 4}, {4, 4}});
        break;
    case IC_CLOSE:
        l(-7, -7, 7, 7);
        l(-7, 7, 7, -7);
        break;
    case IC_LAYER:
        path({{-10, -4}, {0, -9}, {10, -4}, {0, 1}, {-10, -4}});
        path({{-10, 0}, {0, 5}, {10, 0}});
        path({{-10, 4}, {0, 9}, {10, 4}});
        break;
    case IC_HIST:
        gfx.DrawArc(&pen, -9, -9, 18, 18, 210.f, 294.f);
        path({{-10, -8}, {-10, -3}, {-5, -3}});
        path({{0, -4}, {0, 1}, {4, 3}});
        break;
    case IC_LIGHT:
        circle(0, 0, 5);
        for (int i = 0; i < 8; i++) {
            double t = i * PI / 4;
            l(rnd(cos(t) * 8), rnd(sin(t) * 8), rnd(cos(t) * 10), rnd(sin(t) * 10));
        }
        break;
    case IC_CURVE:
        path({{-9, -9}, {-9, 9}, {9, 9}});
        gfx.DrawBezier(&pen, -8, 7, 8, 6, -6, -8, 9, -8);
        break;
    case IC_LEVEL:
        l(-9, 9, -9, 4);
        l(-5, 9, -5, -5);
        l(-1, 9, -1, -9);
        l(3, 9, 3, -3);
        l(7, 9, 7, 1);
        break;
    case IC_PALETTE:
        circle(-4, 3, 6);
        circle(4, 3, 6);
        circle(0, -4, 6);
        break;
    case IC_BALANCE:
        l(-9, -6, 9, -6);
        l(-9, 0, 9, 0);
        l(-9, 6, 9, 6);
        l(-4, -8, -4, -4);
        l(3, -2, 3, 2);
        l(-2, 4, -2, 8);
        break;
    case IC_BW:
        circle(0, 0, 9);
        gfx.FillPie(&fill, -9, -9, 18, 18, 90.f, 180.f);
        break;
    case IC_DRAG:
        for (int j : {-5, 0, 5})
            for (int i : {-3, 3})
                gfx.FillEllipse(&fill, i - 1, j - 1, 3, 3);
        break;
    case IC_DOT:
        gfx.FillEllipse(&fill, -4, -4, 8, 8);
        break;
    }
}

P checker(int x, int y, int n) {
    return ((x / n + y / n) & 1) ? 0xffcacdd5 : 0xfff1f2f6;
}
// Read immutable samples only. Keep all tile access, GDI, and document state on
// the window thread. Identical interpolation and alpha rounding as drawCanvas.
struct LookPass {
    ViewSamples& view;
    int index, amount, square;
    volatile LONG next = 0, stop = 0;
    P* output = nullptr;
    void collect(bool sliced = false) {
        // Sample narrow strips so the layer tiles fit the shared pool.
        if (view.ready || view.reduced.empty())
            return;
        auto area = view.frame;
        int columns = max(1, CACHE / (2 * int(doc.layers.size()) + 1) - 2);
        int strip = max(1, int(columns * T * view.scale));
        bool stack = doc.needsStackComposite();
        array<float,40> gains{};
        if (stack)
            for (size_t k = 0; k < doc.layers.size(); ++k)
                if (doc.layers[k].adjustsExposure())
                    gains[k] = exp2f(doc.layers[k].exposure * .01f);
        double delta = view.scale < .5 ? .25 / view.scale : .5;
        auto pairAt = [&](int p, int limit, int* out) {
            double f = (p + .5) / view.scale - .5;
            out[0] = clamp(int(floor(f + .5 - delta)), 0, limit - 1);
            out[1] = clamp(int(floor(f + .5 + delta)), 0, limit - 1);
        };
        LARGE_INTEGER start{}, now{}, hz{};
        if (sliced) {
            QueryPerformanceFrequency(&hz);
            QueryPerformanceCounter(&start);
        }
        for (int left = view.stripX; left < area.w; left += strip)
            for (int y = left == view.stripX ? view.rowY : 0; y < area.h; ++y) {
                if (sliced && (y & 3) == 0 && QueryPerformanceCounter(&now) &&
                    (now.QuadPart - start.QuadPart) * 100 >= hz.QuadPart) {
                    view.stripX = left;
                    view.rowY = y;
                    return;
                }
                int v[2];
                pairAt(y + area.y - view.y, doc.h, v);
                for (int x = left; x < min(area.w, left + strip); ++x) {
                    int u[2];
                    pairAt(x + area.x - view.x, doc.w, u);
                    auto& dst = view.pixels[y * area.w + x];
                    for (int k = 0; k < 4; ++k) {
                        int i = u[k & 1], j = v[k / 2];
                        P p = 0;
                        if (valid[flat.idx(i, j)])
                            p = flat.get(i, j);
                        else if (stack)
                            p = doc.stackPixel([&](const Layer& layer) {
                                return pair<P,int>{layer.img.get(i,j),layer.coverage(i,j)};
                            },gains.data());
                        else
                            for (const auto& l : doc.layers)
                                if (l.visible && l.opacity)
                                    p = l.composite(p, i, j);
                        dst.source[k] = p;
                    }
                }
            }
        view.ready = true;
    }
    void run() {
        auto frame = view.frame;
        for (;;) {
            int start = InterlockedExchangeAdd(&next, 8);
            if (start >= frame.h || InterlockedCompareExchange(&stop, 0, 0))
                return;
            for (int y = start; y < min(start + 8, frame.h); ++y)
                for (int x = 0; x < frame.w; ++x) {
                    auto i = y * frame.w + x;
                    P values[4];
                    for (int k = 0; k < 4; ++k) {
                        P p = studio::lookPixel(view.pixels[i].source[k], index, amount);
                        values[k] = a(p) == 255 ? p : over(checker(frame.x + x - view.x,
                                                                  frame.y + y - view.y, square), p);
                    }
                    int kx = 128, ky = 128;
                    if (view.scale >= .5) {
                        double u = (x + frame.x - view.x + .5) / view.scale - .5;
                        double v = (y + frame.y - view.y + .5) / view.scale - .5;
                        kx = rnd(255 * (u - floor(u)));
                        ky = rnd(255 * (v - floor(v)));
                    }
                    (output ? output : view.reduced.data())[i] =
                        mix(mix(values[0],values[1],kx),mix(values[2],values[3],kx),ky);
                }
        }
    }
    static void CALLBACK work(PTP_CALLBACK_INSTANCE, void* owner, PTP_WORK) {
        static_cast<LookPass*>(owner)->run();
    }
    void compute() {
        if (!view.ready || view.reduced.empty() ||
            (index == view.lastLook && amount == view.lastAmount && square == view.lastChecker))
            return;
        auto job = CreateThreadpoolWork(work, this, nullptr);
        if (job)
            for (int i = 0; i < 3; ++i)
                SubmitThreadpoolWork(job);
        run();
        if (job) {
            WaitForThreadpoolWorkCallbacks(job, FALSE);
            CloseThreadpoolWork(job);
        }
        view.lastLook = index;
        view.lastAmount = amount;
        view.lastChecker = square;
    }
};
#include "progressive.h"
#include "selection_workflow.h"
#include "edge_preview.h"
void frame(int x, int y, int w, int h, P col) {
    rawRect(x, y, w, 1, col);
    rawRect(x, y + h - 1, w, 1, col);
    rawRect(x, y, 1, h, col);
    rawRect(x + w - 1, y, 1, h, col);
}
Box updateArea;
struct TransformFrame {
    bool active = false;
    int previousTool = MOVE;
    int handle = 0;
    uint64_t revision = 0;
    int layer = -1;
    Box cached;
    double scale = 1, angle = 0, dx = 0, dy = 0, co = 1, si = 0;
    Box bounds() {
        if (doc.sel.active())
            return doc.sel.bounds;
        if (revision == doc.id && layer == doc.cur)
            return cached;
        auto& im = doc.layer().img;
        int left = im.w, right = -1, t = im.h, bottom = -1;
        for (int i = 0; i < int(im.data.size()); i++) {
            int x = (i % im.nx) * T, y = (i / im.nx) * T, nx = min(im.w - x, T), ny = min(im.h - y, T);
            if (x >= left && y >= t && x + nx <= right && y + ny <= bottom)
                continue;
            auto p = im.read(i);
            if (!p) {
                if (!a(im.base))
                    continue;
                left = min(left, x);
                right = max(right, x + nx - 1);
                t = min(t, y);
                bottom = max(bottom, y + ny - 1);
                continue;
            }
            for (int j = 0; j < ny; j++)
                for (int k = 0; k < nx; k++)
                    if (a(p[j * T + k])) {
                        left = min(left, x + k);
                        right = max(right, x + k);
                        t = min(t, y + j);
                        bottom = max(bottom, y + j);
                    }
        }
        cached = right < left ? doc.area() : between(left, t, right, bottom);
        layer = doc.cur;
        revision = doc.id;
        return cached;
    }
    void reset() {
        handle = 0;
        scale = co = 1;
        angle = dx = dy = si = 0;
    }
    array<POINT, 6> nodes() {
        auto z = bounds();
        double cx = z.x + z.w * .5, cy = z.y + z.h * .5;
        auto point = [&](double u, double v) {
            if (!active && drag != TOOL + MOVE)
                return POINT{sx(cx + u), sy(cy + v)};
            auto area = doc.sel.box(doc.area());
            double x0 = area.x + area.w * .5, y0 = area.y + area.h * .5;
            double x = (cx + u - x0) * scale, y = (cy + v - y0) * scale;
            return POINT{sx(x0 + dx + co * x - si * y), sy(y0 + dy + si * x + co * y)};
        };
        double w = z.w * .5, h = z.h * .5;
        return {point(-w, -h), point(w, -h),
                point(w, h),   point(-w, h),
                point(0, -h),  point(0, -h - S(20) / zoom / (active || drag == TOOL + MOVE ? scale : 1.))};
    }
    int hoverNode() {
        if (live.edit || tool != MOVE || doc.masking || !doc.layer().shown() || doc.layer().locked || previewActive ||
            holdingSpace)
            return 0;
        auto p = nodes();
        for (int i : {5, 0, 1, 2, 3})
            if (abs(px - p[i].x) <= S(8) && abs(py - p[i].y) <= S(8))
                return i + 1;
        return 0;
    }
    void calculate(bool snap, const TransformFrame& start) {
        if (!handle) {
            dx = bx - ax + (active ? start.dx : 0);
            dy = by - ay + (active ? start.dy : 0);
            if (scale == 1 && !angle && doc.snapGuides &&
                (!doc.verticalGuides.empty() || !doc.horizontalGuides.empty())) {
                auto z = bounds();
                auto snapAxis = [](double value, array<int, 3> edges, const vector<int>& guides) {
                    double nearest = 7. / max(.005, zoom), delta = 0;
                    for (int edge : edges)
                        for (int guide : guides) {
                            double correction = guide - (edge + value);
                            if (abs(correction) < nearest) {
                                nearest = abs(correction);
                                delta = correction;
                            }
                        }
                    return value + delta;
                };
                dx = snapAxis(dx, {z.x, z.x + z.w / 2, z.right()}, doc.verticalGuides);
                dy = snapAxis(dy, {z.y, z.y + z.h / 2, z.bottom()}, doc.horizontalGuides);
            }
            return;
        }
        auto z = bounds(), area = doc.sel.box(doc.area());
        double cx = z.x + z.w * .5, cy = z.y + z.h * .5;
        double k = cx - area.x - area.w * .5, j = cy - area.y - area.h * .5;
        if (active) {
            cx += start.dx + start.scale * (start.co*k - start.si*j) - k;
            cy += start.dy + start.scale * (start.si*k + start.co*j) - j;
        }
        double u = ax + .5 - cx, v = ay + .5 - cy, x = bx + .5 - cx, y = by + .5 - cy;
        if (handle == 6) {
            angle = (active ? start.angle : 0) + atan2(y, x) - atan2(v, u);
            if (snap)
                angle = rnd(angle * 12 / PI) * PI / 12;
            co = cos(angle);
            si = sin(angle);
        } else
            scale = clamp((active ? start.scale : 1) * hypot(x, y) / max(.5, hypot(u, v)), .01, 100.);
        dx = cx - area.x - area.w * .5 - scale * (co * k - si * j);
        dy = cy - area.y - area.h * .5 - scale * (si * k + co * j);
    }
    void draw() {
        if (live.edit || tool != MOVE || doc.masking || doc.layer().locked || !doc.layer().shown() || previewActive)
            return;
        auto v = dev(view);
        if (v.bottom() <= topY || v.y >= bottomY)
            return;
        int save = SaveDC(dc);
        IntersectClipRect(dc, v.x, v.y - topY, v.right(), v.bottom() - topY);
        auto p = nodes();
        HPEN pen = CreatePen(PS_SOLID, max(1, S(1)), ref(ACC));
        SelectObject(dc, pen);
        SelectObject(dc, GetStockObject(WHITE_BRUSH));
        MoveToEx(dc, p[0].x, p[0].y - topY, nullptr);
        for (int i : {1, 2, 3, 0})
            LineTo(dc, p[i].x, p[i].y - topY);
        MoveToEx(dc, p[4].x, p[4].y - topY, nullptr);
        LineTo(dc, p[5].x, p[5].y - topY);
        int k = S(4);
        for (int i = 0; i < 4; i++)
            Rectangle(dc, p[i].x - k, p[i].y - k - topY, p[i].x + k + 1, p[i].y + k + 1 - topY);
        int x = p[5].x, y = p[5].y - topY;
        k = S(5);
        Ellipse(dc, x - k, y - k, x + k + 1, y + k + 1);
        RestoreDC(dc, save);
        DeleteObject(pen);
    }
} xf, dragOrigin;
#include "path_ops.h"
#include "perspective.h"
// Estimate the distinct occupied source blocks in a typical visible scanline.
int moveStripWidth(Box z) {
    if (z.w <= T || drag != TOOL + MOVE)
        return z.w;
    int columns = min((doc.w + T - 1) / T, 1 + int(ceil(z.w / zoom / T)));
    int demand = 0;
    for (auto& l : doc.layers) {
        if (!l.visible || !l.opacity)
            continue;
        for (auto* im : {&l.img, &l.mask}) {
            if (!im->w)
                continue;
            int count = 0;
            for (auto& entry : im->data)
                count += !!entry;
            demand += min(columns, (count + im->ny - 1) / im->ny);
        }
    }
    return demand > CACHE ? T : z.w;
}
// Reuse the background below a moving layer, for this drag and view only.
struct DragBackdrop {
    vector<P> pixels;
    uint64_t version = 0;
    int current = -1, x = 0, y = 0;
    double scale = 0;
    Box frame{};
    bool ready = false;
    void clear() { vector<P>().swap(pixels); ready = false; }
    void prepare(Box area) {
        if (ready && version == doc.id && current == doc.cur && scale == zoom && x == ox && y == oy &&
            frame.w == area.w && frame.h == area.h && frame.x == area.x && frame.y == area.y)
            return;
        clear();
        frame = area;
        x = ox; y = oy; current = doc.cur; scale = zoom; version = doc.id;
        size_t n = size_t(area.w) * area.h;
        memory();
        if (n && n < 3600000 && priv + n * sizeof(P) < 73000000)
            try { pixels.resize(n); } catch (const bad_alloc&) { clear(); }
    }
} backdrop;
void drawCanvas() {
    auto viewport = dev(view);
    Box bounds{ox, oy, max(1, sx(doc.w) - ox), max(1, sy(doc.h) - oy)};
    auto z = bounds.cut(viewport).cut(updateArea).cut({0, topY, pw, bottomY - topY});
    if (z.empty())
        return;
    int n = max(4, S(9));
    bool moving = xf.active || drag == TOOL + MOVE;
    if (studio::proofRaster.version && studio::proofRaster.version != doc.id)
        studio::proofRaster.off();
    bool precise = !refining && !moving && !perspective.active && studio::proofRaster.current();
    auto screenSample = [&](int u, int v) {
        return precise ? studio::proofRaster.im.get(u, v) : sample(u, v);
    };
    auto az = doc.sel.box(doc.area());
    double cx = az.x + az.w * .5, cy = az.y + az.h * .5;
    GdiFlush();
    int step = moveStripWidth(z);
    const bool complexStack = (moving || perspective.active) && doc.needsStackComposite();
    array<float, 40> exposureGains{};
    if (complexStack)
        for (size_t i = 0; i < doc.layers.size(); ++i)
            if (doc.layers[i].adjustsExposure())
                exposureGains[i] = exp2f(doc.layers[i].exposure * .01f);
    const bool normalStack = moving && !complexStack && !doc.sel.active() && !doc.masking &&
                             all_of(doc.layers.begin(), doc.layers.end(), [](const Layer& l) {
                                 return !l.visible || (!l.mask.w && l.opacity == 255 && l.mode == 0);
                             });
    for (int strip = z.x; strip < z.right(); strip += step) {
        int stop = min(strip + step, z.right());
        for (int y = z.y; y < z.bottom(); y++) {
            int j = clamp(iy(y), 0, doc.h - 1);
            P* row = band.ptr + (y - topY) * pw;
            for (int x = strip; x < stop; x++) {
                int i = clamp(ix(x), 0, doc.w - 1);
                P p;
                if (refining) {
                    p = edgePreview.pixel(i,j);
                } else if (perspective.active) {
                    p = perspective.pixel(i, j, complexStack, exposureGains.data());
                } else if (moving) {
                    p = 0;
                    double ux = (i + .5 - cx - xf.dx) / xf.scale, uy = (j + .5 - cy - xf.dy) / xf.scale;
                    int tx = int(floor(cx + ux * xf.co + uy * xf.si)),
                        ty = int(floor(cy + uy * xf.co - ux * xf.si));
                    if (!backdrop.pixels.empty()) {
                        auto frame = backdrop.frame;
                        auto& background = backdrop.pixels[(y - frame.y) * frame.w + x - frame.x];
                        if (!backdrop.ready) {
                            background = 0;
                            for (int k = 0; k < doc.cur; ++k) {
                                auto& layer = doc.layers[k];
                                if (layer.visible && layer.opacity)
                                    background = layer.composite(background, i, j);
                            }
                        }
                        p = doc.layer().composite(background, tx, ty);
                    } else if (complexStack) {
                        p = doc.stackPixel([&](const Layer& layer) -> pair<P, int> {
                            if (&layer != &doc.layer())
                                return {layer.img.get(i, j), layer.coverage(i, j)};
                            if (doc.masking) {
                                int value = doc.sel.has(tx, ty) && doc.area().inside(tx, ty)
                                                ? lum(layer.mask.get(tx, ty))
                                                : doc.sel.has(i, j) ? 255 : lum(layer.mask.get(i, j));
                                return {layer.img.get(i, j), mul(layer.opacity, value)};
                            }
                            if (!doc.sel.active())
                                return {layer.img.get(tx, ty), layer.coverage(tx, ty)};
                            P pixel = doc.sel.has(i, j) ? 0 : layer.img.get(i, j);
                            if (doc.sel.has(tx, ty))
                                pixel = over(pixel, layer.img.get(tx, ty));
                            return {pixel, layer.coverage(i, j)};
                        }, exposureGains.data());
                    } else {
                    // An opaque normal pixel completely hides everything below it.
                    // If we encounter translucency, retain bottom-up integer rounding.
                    int last = int(doc.layers.size()) - 1;
                    if (normalStack) {
                        for (; last >= 0; --last) {
                            auto& l = doc.layers[last];
                            if (!l.visible)
                                continue;
                            P q = last == doc.cur ? l.img.get(tx, ty) : l.img.get(i, j);
                            if (!a(q))
                                continue;
                            if (a(q) == 255) {
                                p = q;
                                last = -1;
                            }
                            break;
                        }
                    }
                    for (int k = 0; k <= last; k++) {
                        auto& l = doc.layers[k];
                        if (!l.visible || !l.opacity)
                            continue;
                        if (k != doc.cur)
                            p = l.composite(p, i, j);
                        else if (doc.masking) {
                            int val = doc.sel.has(tx, ty) && doc.area().inside(tx, ty)
                                          ? lum(l.mask.get(tx, ty))
                                      : doc.sel.has(i, j) ? 255
                                                          : lum(l.mask.get(i, j));
                            p = over(p, l.img.get(i, j), mul(l.opacity, val), l.mode);
                        } else if (!doc.sel.active())
                            p = l.composite(p, tx, ty);
                        else {
                            P q = doc.sel.has(i, j) ? 0 : l.img.get(i, j);
                            if (doc.sel.has(tx, ty))
                                q = over(q, l.img.get(tx, ty));
                            p = over(p, q, l.coverage(i, j), l.mode);
                        }
                    }
                    }
                } else if (previewQueue.active) {
                    p = previewQueue.quickPixel(x, y);
                } else if (lookSamples.ready && !lookSamples.reduced.empty()) {
                    auto frame = lookSamples.frame;
                    p = lookSamples.reduced[(y - frame.y) * frame.w + x - frame.x];
                } else if (zoom < 1.8 && abs(zoom - 1.) > .001) {
                    double xx = (x - ox + .5) / zoom - .5, yy = (y - oy + .5) / zoom - .5;
                    double delta = zoom < .5 ? .25 / zoom : .5;
                    int x0 = clamp(int(floor(xx + .5 - delta)), 0, doc.w - 1),
                        y0 = clamp(int(floor(yy + .5 - delta)), 0, doc.h - 1);
                    int x1 = clamp(int(floor(xx + .5 + delta)), 0, doc.w - 1),
                        y1 = clamp(int(floor(yy + .5 + delta)), 0, doc.h - 1);
                    int kx = zoom < .5 ? 128 : rnd(255 * (xx - floor(xx))),
                        ky = zoom < .5 ? 128 : rnd(255 * (yy - floor(yy)));
                    auto& cache = lookSamples;
                    auto at = [&](int u, int v, int slot) {
                        P t;
                        if (!cache.pixels.empty()) {
                            P& raw = cache.pixels[(y - cache.frame.y) * cache.frame.w + x - cache.frame.x].source[slot];
                            if (!cache.ready)
                                raw = compositeSample(u, v);
                            t = previewBefore ? raw : previewPixel(raw);
                        } else
                            t = screenSample(u, v);
                        return a(t) == 255 ? t : over(checker(x - ox, y - oy, n), t);
                    };
                    p = mix(mix(at(x0, y0, 0), at(x1, y0, 1), kx), mix(at(x0, y1, 2), at(x1, y1, 3), kx), ky);
                } else
                    p = screenSample(i, j);
                if (a(p) != 255)
                    p = over(checker(x - ox, y - oy, n), p);
                if (grid && zoom >= 7 && ((x - ox) == rnd(i * zoom) || (y - oy) == rnd(j * zoom)))
                    p = mix(p, 0xff717887, 126);
                row[x] = p;
                if (!refining && !xf.active && !selecting() && doc.sel.active() && doc.sel.has(i, j)) {
                    int d = max(1, int(1. / zoom));
                    if ((x == sx(i) || zoom < 1) && (!doc.sel.has(i - d, j) || !doc.sel.has(i + d, j)) ||
                        (y == sy(j) || zoom < 1) && (!doc.sel.has(i, j - d) || !doc.sel.has(i, j + d)))
                        row[x] = ((x + y) / S(5)) % 2 ? 0xff111111 : ~0u;
                }
            }
            if (!precise)
                studio::displaySpan(row + strip, stop - strip);
        }
    }
    int dsave = SaveDC(dc);
    IntersectClipRect(dc, z.x, z.y - topY, z.right(), z.bottom() - topY);
    auto outline = [&](int t, int x, int y, int u, int v) {
        int l = min(x, u), tt = min(y, v) - topY, rr = max(x, u) + 1, bb = max(y, v) + 1 - topY;
        bool dashed = t == RECTSEL || t == OVALSEL || t == CROP || t == LASSO || t == GRAD;
        if (t == CROP) {
            for (int i = 1; i <= 2; i++) {
                rawRect(l + (rr - l) * i / 3, tt + topY, 1, bb - tt, ~0u);
                rawRect(l, tt + topY + (bb - tt) * i / 3, rr - l, 1, ~0u);
            }
        }
        auto pen = CreatePen(dashed ? PS_DASH : PS_SOLID, dashed ? 1 : max(1, rnd(zoom * lineSize)),
                             ref(dashed ? ~0u : fg));
        auto old = SelectObject(dc, pen);
        SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, RGB(20, 20, 20));
        if (t == LINE || t == GRAD) {
            MoveToEx(dc, x, y - topY, nullptr);
            LineTo(dc, u, v - topY);
        } else if (t == ELLIPSE || t == OVALSEL)
            Ellipse(dc, l, tt, rr, bb);
        else if (t == LASSO) {
            bool start = true;
            for (auto p : points) {
                if (start)
                    MoveToEx(dc, sx(p.x), sy(p.y) - topY, nullptr);
                else
                    LineTo(dc, sx(p.x), sy(p.y) - topY);
                start = false;
            }
        } else
            Rectangle(dc, l, tt, rr, bb);
        SelectObject(dc, old);
        DeleteObject(pen);
    };
    if (drag >= TOOL && drag < TOOL + TOOLCOUNT) {
        int t = drag - TOOL;
        if (t == RECTSEL || t == OVALSEL || t == CROP || t == LASSO || t == GRAD || t == LINE ||
            t == RECTANGLE || t == ELLIPSE)
            outline(t, sx(ax), sy(ay), sx(bx), sy(by));
    }
    if (!refining)
        drawContour();
    if (!refining && !selecting() && doc.sel.active() && !doc.sel.mask.w) {
        auto v = doc.sel.bounds;
        outline(RECTSEL, sx(v.x), sy(v.y), sx(v.right()) - 1, sy(v.bottom()) - 1);
    }
    if (live.edit)
        drawTextCursor();
    if ((refining || (!previewActive && !perspective.active && !live.edit &&
        (tool == BRUSH || tool == ERASE || tool == STAMP || tool == HEAL))) &&
        !holdingSpace && view.inside(mx, my) && !moving) {
        int rad = max(2, rnd((refining ? params[2].value : brush) * zoom / 2));
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        for (int i = 0; i < 2; i++) {
            SelectObject(dc, GetStockObject(i ? WHITE_PEN : BLACK_PEN));
            Ellipse(dc, px - rad, py - rad - topY, px + rad + 1, py + rad + 1 - topY);
            rad--;
        }
    }
    for (int x : doc.verticalGuides)
        rawRect(clamp(sx(x), bounds.x, bounds.right() - 1), z.y, 1, z.h, rgb(83, 215, 248));
    for (int y : doc.horizontalGuides)
        rawRect(z.x, clamp(sy(y), bounds.y, bounds.bottom() - 1), z.w, 1, rgb(83, 215, 248));
    RestoreDC(dc, dsave);
}
void btn(int id, Box z, int ic, Str help, bool active = false, int sz = 19) {
    if (active || hover == id)
        rr(z, active ? TINT : HOVER);
    icon(ic, z.x + z.w / 2, z.y + z.h / 2, active ? ACC : TXT, sz);
    hit(id, z, help);
}
void chip(int id, Box z, Str text, bool on = false) {
    rr(z, on ? TINT : hover == id ? HOVER : SOFT, 7);
    label(z, text, on ? ACC : TXT, 1);
    hit(id, z, text);
}
void track(int id, Box box, int value, int maxv, Str hint) {
    int y = box.y + box.h / 2, x = box.x + value * (box.w - 1) / maxv;
    rr({box.x, y - 2, box.w, 4}, RAIL, 2);
    if (x > box.x)
        rr({box.x, y - 2, x - box.x, 4}, ACC, 2);
    rr({x - 7, y - 7, 14, 14}, PANEL, 7);
    rr({x - 5, y - 5, 10, 10}, hover == id ? TXT : ACC, 5);
    hit(id, box, hint);
}
#include "chrome.h"
P swatches[] = {0xff15161a, 0xffffffff, 0xff9c9fac, 0xffff7c80, 0xffffad69, 0xffffda84,
                0xff8dd8a9, 0xff56cacf, 0xff62a4f8, 0xff967aff, 0xffe589db, 0xffa56557};
struct Thumbnail {
    uint64_t revision = 0;
    int w = 0, h = 0;
    vector<P> pixels;
    void update(const Grid& im, int iw, int ih) {
        if (iw == w && ih == h && (im.key() == revision || pending))
            return;
        w = iw;
        h = ih;
        int factor = im.w * int64_t(im.h) > 5000000 ? 2 : im.w > 3 * w ? 6 : 2;
        pixels.resize(w * h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int sr = 0, sg = 0, sb = 0, sa = 0, maxAlpha = 0;
                for (int j = 0; j < factor; j++)
                    for (int i = 0; i < factor; i++) {
                        int xx = int((x + (i + .5) / factor) * im.w / w),
                            yy = int((y + (j + .5) / factor) * im.h / h);
                        P c = im.get(xx, yy);
                        int k = a(c);
                        if (k) {
                            sr += r(c) * k;
                            sg += g(c) * k;
                            sb += b(c) * k;
                            sa += k;
                            maxAlpha = max(maxAlpha, k);
                        }
                    }
                int avg = sa / (factor * factor);
                pixels[y * w + x] = sa ? rgb(sr / sa, sg / sa, sb / sa, (avg * 2 + maxAlpha) / 3) : 0;
            }
        revision = pending ? 0 : im.key();
    }
} mini[80];
void thumb(const Grid& im, Box box, bool selected, int index) {
    auto v = dev(box);
    if (v.bottom() < topY || v.y >= bottomY)
        return;
    double z = min((v.w - 4.) / im.w, (v.h - 4.) / im.h);
    int w = max(1, rnd(im.w * z)), h = max(1, rnd(im.h * z));
    int l = v.x + (v.w - w) / 2, t = v.y + (v.h - h) / 2;
    auto& cache = mini[index];
    cache.update(im, min(w, 96), min(h, 72));
    frame(v.x, v.y, v.w, v.h, selected ? ACC : RAIL);
    GdiFlush();
    for (int y = max(t, topY); y < min(t + h, bottomY); y++)
        for (int x = l; x < l + w; x++) {
            if (x < 0 || x >= pw)
                continue;
            band.ptr[(y - topY) * pw + x] =
                over(checker(x - l, y - t, S(4)),
                     cache.pixels[((y - t) * cache.h / h) * cache.w + (x - l) * cache.w / w]);
        }
}
int visibleRows = 0;
enum { CURVEPOINT = 840, PARAM = 810, PARAMNUM = 814, APPLY = 820, CANCELFX, COMPARE, RESETFX };
enum { LOOK_LAYER = 850, LOOK_WHOLE, LOOK_FIRST, LOOK_GROUP = 875 };
void photoPanel() {
    int x = side + 14, w = W - side - 40, half = (w - 8) / 2;
    int chosen = params[0].value, group = studio::lookPosition(chosen) / 4;
    int y = view.y + 19, row = clamp((H - view.y - 416) / 2, 54, 133);
    label({x, y, w, 32}, L"照片预设", TXT, 0, logoFont);
    bool pinned = favorites[chosen] > 0;
    if (doc.sel.active())
        label({x + 83, y, w - 158, 32}, L"仅选区", MUTED, 1, smallFont);
    chip(TOGGLE_FAVORITE, {x + w - 74, y + 2, 74, 28}, pinned ? L"已收藏" : L"收藏", pinned);
    y += 41;
    chip(LOOK_LAYER, {x, y, half, 30}, L"当前图层", !previewWhole);
    chip(LOOK_WHOLE, {x + half + 8, y, half, 30}, L"全图副本", previewWhole);
    y += 36;
    label({x, y, w, 23}, previewWhole ? L"生成 8 位副本，原图层隐藏保留" : doc.layer().name, MUTED, 0, smallFont);
    y += 30;
    for (int i = 0; i < studio::lookGroupCount; ++i) {
        int left = x + w * i / studio::lookGroupCount;
        Box z{left, y, x + w * (i + 1) / studio::lookGroupCount - left, 31};
        if (hover == LOOK_GROUP + i)
            rr(z, HOVER);
        label(z, studio::lookGroups[i].name, group == i ? ACC : MUTED, 1, headFont);
        if (i == group)
            rr({z.x + 6, y + 30, z.w - 12, 3}, ACC, 2);
        hit(LOOK_GROUP + i, z, Str(studio::lookGroups[i].name) + L"预设    ← → 切换分组");
    }
    y += 45;
    for (int slot = 0; slot < 4; ++slot) {
        int i = studio::lookGroups[group].ids[slot];
        Box cell{x + (half + 8) * (slot % 2), y + row * (slot / 2), half, row - 7};
        bool selected = chosen == i, large = row >= 86;
        rr(cell, selected ? ACC : hover == LOOK_FIRST + i ? HOVER : SOFT, 7);
        int width = large ? min(half - 10, (row - 40) * 3 / 2) : min(half - 65, (row - 16) * 3 / 2);
        int height = width * 2 / 3;
        auto z = dev({cell.x + (large ? (half - width) / 2 : 5),
                      cell.y + (large ? 5 : (cell.h - height) / 2), width, height});
        if (z.y < bottomY && z.bottom() > topY && z.x >= 0 && z.right() <= pw) {
            GdiFlush();
            for (int j = max(z.y, topY); j < min(z.bottom(), bottomY); ++j)
                for (int k = 0; k < z.w; ++k) {
                    P p = lookThumbs[slot][(j - z.y) * thumbH / z.h * thumbW + k * thumbW / z.w];
                    band.ptr[(j - topY) * pw + z.x + k] = over(checker(k, j, S(4)), p);
                }
        }
        Box title = large ? Box{cell.x, cell.y + height + 5, half, cell.h - height - 5}
                          : Box{cell.x + width + 5, cell.y, half - width - 5, cell.h};
        label(title, studio::photoLooks[i].name, selected ? ONACC : TXT, 1, large ? headFont : smallFont);
        hit(LOOK_FIRST + i, cell, studio::lookHints[i]);
    }
    y += row * 2;
    label({x, y, w, 24}, studio::lookHints[chosen], MUTED, 0, smallFont);
    y += 31;
    label({x, y, w - 65, 27}, L"强度");
    chip(PARAMNUM + 1, {x + w - 60, y, 60, 27}, num(params[1].value) + L"%");
    track(PARAM + 1, {x + 5, y + 31, w - 10, 26}, params[1].value, 100, L"预设强度");
    y += 64;
    chip(COMPARE, {x, y, half, 30}, previewBefore ? L"返回预览  \\" : L"查看原图  \\", previewBefore);
    chip(RESETFX, {x + half + 8, y, half, 30}, L"重置强度");
    y += 43;
    chip(CANCELFX, {x, y, half, 34}, L"取消");
    Box apply{x + half + 8, y, half, 34};
    rr(apply, ACC);
    label(apply, L"应用", ONACC, 1, headFont);
    hit(APPLY, apply);
}
void edgePanel() {
    int x = side+16, w = W-side-44, y = view.y+21, half = (w-8)/2;
    label({x,y,w,32}, L"边缘优化", TXT, 0, logoFont);
    label({x,y,w,32}, L"当前层预览", MUTED, 2, smallFont);
    y += 39;
    const wchar_t* labels[] = {L"透明",L"黑底",L"白底",L"蒙版",L"叠加"};
    for (int k=0;k<5;++k) {
        int left = x + k*(w+4)/5;
        chip(EDGE_CHECKER+k,{left,y,x+(k+1)*(w+4)/5-left-4,30},labels[k],
             edgePreview.background == EDGE_CHECKER+k);
    }
    y += 43;
    label({x,y,w-113,28},L"边缘半径",TXT);
    chip(EDGE_LESS,{x+w-109,y,28,28},L"−");
    label({x+w-81,y,53,28},num(edgePreview.radius)+L" px",ACC,1,smallFont);
    chip(EDGE_MORE,{x+w-28,y,28,28},L"+");
    y+=40;
    int step = clamp((H-view.y-334)/3,53,70);
    for (int i=0;i<3;++i) {
        auto& p = params[i];
        label({x,y,w-60,25},p.name);
        chip(PARAMNUM+i,{x+w-54,y,54,25},num(p.value));
        track(PARAM+i,{x+4,y+26,w-8,23},p.value-p.lo,p.hi-p.lo,p.name);
        y+=step;
    }
    chip(EDGE_ADD,{x,y,half,30},L"＋ 保留",!edgePreview.erase);
    chip(EDGE_SUB,{x+half+8,y,half,30},L"− 擦除",edgePreview.erase);
    y+=40;
    chip(COMPARE,{x,y,half,30},previewBefore ? L"返回预览" : L"原始选区",previewBefore);
    chip(RESETFX,{x+half+8,y,half,30},L"重置参数");
    y+=43;
    chip(CANCELFX,{x,y,half,34},L"取消");
    Box z{x+half+8,y,half,34};
    rr(z,ACC);
    label(z,L"生成蒙版",ONACC,1,headFont);
    hit(APPLY,z,L"生成蒙版    Enter");
    if (y + 92 < H-58) {
        label({x,y+46,w,23},L"Alt 反向涂抹    [ ] 调整笔径",MUTED,0,smallFont);
        label({x,y+69,w,23},L"Ctrl+Z 撤回最近 8 笔",MUTED,0,smallFont);
    }
}
void adjustmentPanel() {
    if (refining)
        return edgePanel();
    if (adjustment == PHOTO_LOOK)
        return photoPanel();
    int x = side + 18, w = W - side - 48;
    int tabOffset = view.y - 102;
    label({x, 128 + tabOffset, w, 35}, effectNames[adjustment], TXT, 0, logoFont);
    label({x, 165 + tabOffset, w, 25}, Str(doc.masking ? L"蒙版    /    " : L"图层    /    ") + doc.layer().name,
          MUTED, 0, smallFont);
    int y = 202 + tabOffset;
    if (adjustment == CURVES && H >= 660) {
        int n = min({168, w - 10, H - 572});
        rr({x, y, w, n}, BACK);
        int l = x + (w - n) / 2;
        for (int k = 0; k < 5; k++) {
            rect({l, y + n * k / 4, n, 1}, EDGECLR);
            rect({l + n * k / 4, y, 1, n}, EDGECLR);
        }
        for (int i = 0; i <= 255; i++)
            rect({l + i * n / 255, y + n - lut[0][i] * n / 255, 2, 2}, ACC);
        for (int j = 0; j < 3; j++) {
            int cx = l + (j + 1) * n / 4;
            int cy = y + n - params[j].value * n / 255;
            int id = CURVEPOINT + j;
            bool active = hover == id || drag == id;
            rr({cx - 6, cy - 6, 13, 13}, PANEL, 7);
            rr({cx - 4, cy - 4, 9, 9}, active ? ACC : TXT, 5);
            hit(id, {cx - 11, y - 6, 23, n + 13}, L"上下拖动调节亮度");
        }
        y += n + 16;
    }
    for (int i = 0; i < int(params.size()); i++) {
        auto& p = params[i];
        label({x, y, w - 62, 27}, p.name);
        chip(PARAMNUM + i, {x + w - 56, y, 56, 27}, num(p.value));
        track(PARAM + i, {x + 4, y + 32, w - 9, 26}, p.value - p.lo, p.hi - p.lo, p.name);
        y += 69;
    }
    int half = (w - 10) / 2;
    chip(COMPARE, {x, y + 5, half, 30}, previewBefore ? L"返回预览" : L"查看原图", previewBefore);
    chip(RESETFX, {x + half + 10, y + 5, half, 30}, L"重置");
    y += 56;
    chip(CANCELFX, {x, y, half, 34}, L"取消");
    Box z{x + half + 10, y, half, 34};
    rr(z, ACC);
    label(z, L"应用", ONACC, 1, headFont);
    hit(APPLY, z);
    if (y + 70 <= H - 48)
        label({x, y + 44, w, 26}, L"Ctrl+Enter 应用到副本", MUTED, 1, smallFont);
}
Box textField() {
    return {side + 19, view.y + 72, W - side - 50, clamp(H - view.y - 385, 86, 184)};
}
void textPanel() {
    auto z = textField();
    auto& s = live.spec;
    int x = z.x, w = z.w, half = (w - 8) / 2;
    plate({side, view.y + 12, W - side - 12, H - view.y - 60});
    label({x, view.y + 23, w, 34}, live.replace ? L"编辑文字" : L"新建文字", TXT, 0, logoFont);
    rr({x - 3, z.y - 4, w + 6, z.h + 8}, SOFT);
    int y = z.bottom() + 11;
    label({x, y, w, 23}, L"Enter 换行  ·  Ctrl+Enter 确认", MUTED, 0, smallFont);
    y += 37;
    rr({x, y, half, 32}, SOFT);
    P picked = selectedInk();
    rr({x + 6, y + 5, 22, 22}, alpha(picked, 255), 4);
    label({x + 32, y, half - 33, 32}, hex(picked), TXT, 0, smallFont);
    hit(COLOR, {x, y, half, 32}, L"输入文字色值");
    chip(TYPE_PICK, {x + half + 8, y, half, 32}, live.picking ? L"单击画布" : L"吸管取色", live.picking);
    y += 44;
    chip(TYPE_ALPHA, {x, y, half, 31}, L"不透明度 " + num(rnd(a(s.ink) / 2.55)) + L"%");
    chip(TYPE_SPACING, {x + half + 8, y, half, 31}, L"段落与间距");
    y += 43;
    chip(TYPE_POSITION, {x, y, w, 30}, L"位置    X  " + num(s.x) + L"      Y  " + num(s.y));
    y += 43;
    auto range = textRange();
    label({x,y,w,23}, range.first != range.second ? L"选中字词    可改字体、大小、颜色" :
          L"拖选文字局部排版，Alt 取色", MUTED,0,smallFont);
    y += 37;
    chip(TYPE_CANCEL, {x, y, half, 34}, L"取消  Esc");
    Box apply{x + half + 8, y, half, 34};
    rr(apply, ACC);
    label(apply, L"确认", ONACC, 1, headFont);
    hit(TYPE_APPLY, apply);
}
#include "panels.h"
void drawSearch();
void paint(HDC dest, RECT rc) {
    if (!doc.w || pw <= 0 || ph <= 0 || W < 800 || H < 550)
        return;
    updateArea = {int(rc.left), int(rc.top), int(rc.right - rc.left), int(rc.bottom - rc.top)};
    int bh = min(512, max(64, 1200000 / pw));
    band.make(pw, bh);
    dc = band.dc;
    auto v = dev(view);
    auto area = Box{ox, oy, max(1, sx(doc.w) - ox), max(1, sy(doc.h) - oy)}.cut(v);
    bool entire = !area.empty() && rc.left <= area.x && rc.right >= area.right() &&
                  rc.top <= area.y && rc.bottom >= area.bottom();
    if (gradeComposite && zoom < .9 && !doc.sel.active() && !area.empty() &&
        (entire || lookSamples.ready || previewQueue.active))
        lookSamples.prepare(area, zoom, ox, oy);
    else if (!lookSamples.pixels.empty())
        lookSamples.clear();
    if (!lookSamples.pixels.empty() && !area.cut(updateArea).empty()) {
        LookPass pass{lookSamples, params[0].value, previewBefore ? 0 : params[1].value, max(4,S(9))};
        if (!previewQueue.schedule(pass)) {
            if (entire)
                pass.collect();
            pass.compute();
        }
    }
    if (drag == TOOL + MOVE && doc.cur > 0 && doc.cur + 1 == int(doc.layers.size()) &&
        !doc.masking && !doc.sel.active() && !doc.needsStackComposite() && doc.layer().shown() &&
        any_of(doc.layers.begin(), doc.layers.end(), [](auto& l) {
            return l.visible && (l.mask.w || l.mode || l.opacity != 255);
        }) &&
        !area.empty() && (entire || backdrop.ready))
        backdrop.prepare(area);
    else if (!backdrop.pixels.empty())
        backdrop.clear();
    bool canvasOnly = !tipVisible && !controls.empty() && rc.left >= v.x && rc.right <= v.right() &&
                      rc.top >= v.y && rc.bottom <= v.bottom();
    if (!canvasOnly)
        controls.clear();
    collecting = !canvasOnly;
    for (topY = rc.top; topY < rc.bottom; topY += bh) {
        bottomY = min(int(rc.bottom), topY + bh);
        rawRect(0, topY, pw, bottomY - topY, BACK);
        drawCanvas();
        if (perspective.active)
            perspective.draw();
        else
            xf.draw();
        if (!canvasOnly) {
            toolbar();
            dock();
            status();
            tooltip();
        }
        drawSearch();
        collecting = false;
        BitBlt(dest, rc.left, topY, rc.right - rc.left, bottomY - topY, dc, rc.left, 0, SRCCOPY);
    }
    if (entire) {
        backdrop.ready = !backdrop.pixels.empty();
        if (!previewQueue.active)
            lookSamples.ready = !lookSamples.pixels.empty();
    }
}

// Disjoint damage (e.g. title, active thumbnail and canvas) should not force a full repaint.
// Fall back to BeginPaint's bounding rectangle if the region is complex or unavailable.
struct PaintDamage {
    struct Region {
        RGNDATAHEADER header;
        RECT rects[20];
    } data{};
    DWORD count = 0;
    explicit PaintDamage(HWND hwnd) {
        HRGN region = CreateRectRgn(0, 0, 0, 0);
        if (!region)
            return;
        if (GetUpdateRgn(hwnd, region, FALSE) == COMPLEXREGION &&
            GetRegionData(region, sizeof(data), reinterpret_cast<RGNDATA*>(&data)) != 0 &&
            data.header.nCount <= size(data.rects))
            count = data.header.nCount;
        DeleteObject(region);
    }
    void draw(HDC dst, RECT fallback) const {
        if (!count || tipVisible) {
            paint(dst, fallback);
            return;
        }
        for (DWORD i = 0; i < count; ++i)
            paint(dst, data.rects[i]);
    }
};

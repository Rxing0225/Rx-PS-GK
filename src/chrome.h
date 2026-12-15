#pragma once
// Filled paths from the provided independent symbol, in its original 86 x 80 coordinate space.
void symbol(int cx, int cy, int width) {
    if (S(cy + width / 2) < topY || S(cy - width / 2) >= bottomY)
        return;
    using namespace Gdiplus;
    Graphics gfx(dc);
    gfx.SetSmoothingMode(SmoothingModeAntiAlias);
    gfx.TranslateTransform(float(S(cx)), float(Y(cy)));
    float factor = float(S(width)) / 86.f;
    gfx.ScaleTransform(factor, factor);
    gfx.TranslateTransform(-51.f, -50.f);
    SolidBrush fill(Color(theme == 1 ? 0xff171a17 : 0xfffaf8f1));
    auto polygon = [&](initializer_list<Point> p) {
        gfx.FillPolygon(&fill, p.begin(), int(p.size()), FillModeAlternate);
    };
    polygon({{8, 10}, {86, 10}, {55, 41}, {38, 26}, {26, 38}, {8, 22}});
    polygon({{8, 39}, {28, 57}, {39, 46}, {58, 64}, {35, 90}, {8, 90}});
    polygon({{65, 45}, {94, 16}, {94, 39}, {79, 54}, {94, 67}, {94, 90}, {51, 90}, {73, 65}, {55, 49}});
}
void plate(Box z, int rad = 13) {
    rr({z.x, z.y + 2, z.w, z.h}, SHADOW, rad);
    rr(z, EDGECLR, rad);
    rr({z.x + 1, z.y + 1, z.w - 2, z.h - 2}, PANEL, rad - 1);
}
int menuLeft(int index) {
    return 76 + index * (W < 1050 ? 45 : 51);
}
void header() {
    rect({0, 0, W, 52}, BAR);
    symbol(35, 26, 32);
    rect({67, 15, 1, 22}, EDGECLR);
    for (int i = 0; i < 8; i++) {
        Box z{menuLeft(i), 9, W < 1050 ? 44 : 49, 34};
        if (hover == MENU + i)
            rr(z, HOVER, 8);
        label(z, menus[i], TXT, 1);
        hit(MENU + i, z, Str(menus[i]) + L"菜单");
    }
    int q = W - 443;
    int free = menuLeft(8) + 13;
    if (tabCount == 1 && q - free > 90) {
        int left = free, span = q - free - 8;
        Str name = origin.empty() ? L"未命名" : leaf(origin);
        label({left, 5, span, 42}, (dirty() ? Str(L"●  ") : Str()) + name, dirty() ? ACC : MUTED, 1,
              smallFont);
    } else if (dirty())
        icon(IC_DOT, (free + q) / 2, 26, ACC, 15);
    auto action = [&](int id, int x, int ic, const wchar_t* desc, bool enabled = true) {
        Box z{x, 9, 34, 34};
        if (hover == id && enabled)
            rr(z, HOVER, 7);
        icon(ic, x + 17, 26, enabled ? TXT : mix(PANEL, TXT, 85), 19);
        hit(id, z, desc);
    };
    action(NEW, q + 3, IC_PLUS, L"新建画布    Ctrl+N");
    action(OPEN, q + 39, IC_FOLDER, L"打开图片    Ctrl+O");
    action(SAVE, q + 75, IC_SAVE, L"保存分层工程    Ctrl+S");
    rect({q + 119, 16, 1, 20}, EDGECLR);
    action(UNDO, q + 129, IC_UNDO, L"撤销    Ctrl+Z", !past.empty());
    action(REDO, q + 165, IC_REDO, L"重做    Ctrl+Shift+Z", !future.empty());
    Box ex{q + 211, 9, 88, 34};
    rr(ex, hover == EXPORT ? mix(ACC, TXT, 45) : ACC, 9);
    icon(IC_OUT, ex.x + 22, 26, ONACC, 17);
    label({ex.x + 38, ex.y, 43, ex.h}, L"导出", ONACC, 0, headFont);
    hit(EXPORT, ex, L"导出图片    Ctrl+Shift+E");
    rect({W - 132, 15, 1, 22}, EDGECLR);
    for (int j = 0; j < 3; j++) {
        int id = WIN_MIN + j;
        Box z{W - 126 + 42 * j, 0, 42, 52};
        if (hover == id)
            rect(z, j == 2 ? 0xffbc3947 : HOVER);
        icon(j == 0   ? IC_MINI
             : j == 1 ? (IsZoomed(win) ? IC_RESTORE : IC_MAXI)
                      : IC_CLOSE,
             z.x + 21, 26, hover == id && j == 2 ? ~0u : TXT, 16);
        hit(id, z, j == 0 ? L"最小化" : j == 1 ? (IsZoomed(win) ? L"还原" : L"最大化") : L"关闭");
    }
}
void workspaceStrip() {
    int step = W >= 1140 ? 78 : 61;
    int x = W - 3 * step - 18;
    rr({x - 3, 58, step * 3 + 6, 38}, BACK, 10);
    for (int i = 0; i < 3; i++) {
        Box z{x + i * step, 61, step, 32};
        bool on = workspace == i;
        P col = on ? ACC : hover == WORK + i ? TXT : MUTED;
        if (on || hover == WORK + i)
            rr(z, on ? TINT : SOFT, 8);
        if (step > 70) {
            icon(i == 0 ? IC_STANDARD : i == 1 ? IC_PHOTO : IC_FOCUS, z.x + 18, 77, col, 17);
            label({z.x + 32, 61, 44, 32}, layoutLabels[i], col, 0, headFont);
        } else
            label(z, layoutLabels[i], col, 1, headFont);
        hit(WORK + i, z,
            i == 0   ? L"标准工作区    F7"
            : i == 1 ? L"修图工作区    F7"
                     : L"专注画布    Tab");
    }
}
void settingsBar() {
    rect({0, 52, W, 50}, PANEL);
    rect({0, 52, W, 1}, EDGECLR);
    rect({0, 101, W, 1}, EDGECLR);
    workspaceStrip();
    int end = W - 3 * (W >= 1140 ? 78 : 61) - 39;
    if (previewActive) {
        icon(IC_BALANCE, 32, 77, ACC, 21);
        label({56, 53, end - 385, 48}, Str(L"调整    /    ") + effectNames[adjustment], TXT, 0,
              headFont);
        chip(COPYFX, {end - 312, 61, 124, 32}, L"应用到副本");
        label({end - 180, 53, 180, 48}, L"Enter 应用    Esc 取消", MUTED, 2, smallFont);
        return;
    }
    icon(tool, 30, 77, ACC, 21);
    label({51, 53, 77, 48}, toolNames[tool], TXT, 0, headFont);
    rect({131, 66, 1, 22}, EDGECLR);
    int x = 153;
    auto opt = [&](int id, Str s, int w, bool on = false) {
        chip(id, {x, 62, w, 30}, s, on);
        x += w + 18;
    };
    auto txt = [&](Str s, int w) {
        label({x, 53, min(w, end - x), 48}, s, MUTED, 0, smallFont);
        x += w;
    };
    auto slider = [&](int id, int val, int len, Str hint) {
        track(id, {x, 63, len, 28}, val, 100, hint);
        x += len + 26;
    };
    if (tool == BRUSH || tool == STAMP || tool == HEAL || tool == ERASE) {
        txt(L"大小", 39);
        opt(BRUSHSIZE, num(brush) + L" px", 74);
        if (end > 690)
            slider(SLIDE_SIZE, rnd(100 * sqrt(brush / 1000.)), W >= 1190 ? 120 : 92,
                   L"画笔大小    [  ]");
        txt(L"硬度", 39);
        opt(HARDNESS, num(hardness) + L"%", 60);
        if (end > 920)
            slider(SLIDE_HARD, hardness, 99, L"边缘硬度");
    }
    if (tool == FILL || tool == WAND) {
        txt(L"容差", 41);
        opt(TOLERANCE, num(tolerance), 62);
    }
    if (tool == GRAD)
        opt(RADIAL, radial ? L"径向渐变" : L"线性渐变", 102, true);
    if (tool == TEXTTOOL) {
        opt(FONTNAME, typeface, 125);
        opt(FONTSIZE, num(fontSize) + L" px", 77);
        opt(BOLD, L"粗体", 62, bold);
        if (doc.layer().img.type && x + 282 < end)
            opt(EDITTYPE, L"编辑当前文字", 116, true);
    }
    if (tool == RECTANGLE || tool == ELLIPSE)
        opt(SHAPEFILL, solid ? L"填充" : L"描边", 72, true);
    if (tool == LINE || tool == RECTANGLE || tool == ELLIPSE) {
        txt(L"线宽", 41);
        opt(THICKNESS, num(lineSize) + L" px", 74);
    }
    if ((tool >= BRUSH && tool <= ELLIPSE) || tool == HEAL) {
        txt(L"不透明度", 68);
        opt(STRENGTH, num(strength) + L"%", 62);
        if (x + 122 < end)
            slider(SLIDE_POWER, strength, 105, L"绘制不透明度");
    }
    if (tool == MOVE) {
        opt(TRANSFORM, L"数值变换", 90);
        if (doc.layer().img.obj && !doc.masking) {
            opt(REPLACEOBJ, L"替换内容", 88);
            opt(COPYRASTER, L"像素副本", 88);
            if (x + 120 < end)
                opt(PROOFTOGGLE, L"软打样", 78, studio::displayView && studio::displayView->proof);
        } else
            txt(L"Ctrl 单击选层，拖动角点缩放，圆点旋转", 352);
    }
    if (tool == CROP)
        txt(L"拖出裁剪范围    Enter 应用    Esc 取消", 350);
    if (tool == PEN_TOOL) {
        opt(PATH_SELECT, L"转为选区", 90);
        opt(PATH_CLEAR, L"清空路径", 90);
        txt(L"拖出手柄 · Ctrl 移点 · 回车闭合", 240);
    }
    if (tool == PICK)
        txt(L"单击采样颜色    X 交换前景与背景", 355);
    if (tool == HAND || tool == ZOOM) {
        opt(FIT, L"适合窗口", 97);
        opt(ACTUAL, L"100%", 74);
    }
    if (tool >= RECTSEL && tool <= WAND) {
        opt(NONE, L"取消选择", 96);
        opt(INVERSE, L"反选", 68);
        opt(CROPNOW, L"裁剪到选区", 106);
    }
    if (doc.masking && end - x > 75)
        label({x, 53, end - x, 48}, L"编辑蒙版", ACC, 2, headFont);
}
void toolRail() {
    int step = clamp((H - 288 - (view.y - 102)) / 10, 27, 43), y0 = view.y + 23;
    int yb = y0 + 10 * step + 38;
    plate({12, view.y + 12, 86, yb + 74 - (view.y + 12)}, 14);
    for (int i = 0; i < TOOLCOUNT; i++) {
        int row = i / 2, y = y0 + step * row + (row >= 3 ? 14 : 0) + (row >= 6 ? 14 : 0);
        if (i == 6 || i == 12)
            rect({26, y - 9, 58, 1}, EDGECLR);
        int id = TOOL + i;
        Box z{18 + i % 2 * 38, y, 36, min(40, step - 2)};
        bool on = i == tool;
        if (on || id == hover)
            rr(z, on ? ACC : HOVER, 9);
        icon(i, z.x + 18, z.y + z.h / 2, on ? ONACC : id == hover ? TXT : mix(MUTED, TXT, 174), 21);
        hit(id, z, Str(toolNames[i]) + L"    " + wchar_t(shortcuts[i]));
    }
    rect({26, yb - 4, 58, 1}, EDGECLR);
    rr({46, yb + 26, 36, 36}, RAIL);
    rr({48, yb + 28, 32, 32}, bg, 5);
    hit(SECOND, {46, yb + 26, 36, 36}, L"背景色");
    rr({27, yb + 10, 38, 38}, PANEL);
    rr({29, yb + 12, 34, 34}, RAIL);
    rr({30, yb + 13, 32, 32}, fg, 5);
    hit(COLOR, {27, yb + 10, 38, 38}, L"前景色");
    btn(SWAP, {64, yb + 4, 21, 21}, IC_SWAP, L"交换颜色    X", false, 15);
}
void toolbar() {
    header();
    settingsBar();
    if (tabCount > 1) {
        rect({0, 102, W, 32}, BAR);
        int width = min(190, (W - 28) / tabCount);
        for (int i = 0; i < tabCount; ++i) {
            Box z{14 + i * width, 105, width - 3, 26};
            if (i == activeTab || hover == TAB_HIT + i || hover == TAB_X + i)
                rr(z, i == activeTab ? TINT : HOVER, 6);
            auto name = tabTitle(i);
            label({z.x + 8, z.y, z.w - 35, z.h}, (tabDirty(i) ? L"● " : L"") + name,
                  i == activeTab ? ACC : TXT, 0, smallFont);
            hit(TAB_HIT + i, z, name);
            Box close{z.right() - 25, z.y, 25, z.h};
            label(close, L"×", hover == TAB_X + i ? TXT : MUTED, 1);
            hit(TAB_X + i, close, L"关闭 " + name);
        }
    }
    if (!hideUI)
        toolRail();
}

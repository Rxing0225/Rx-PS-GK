#pragma once
// A small, stratified preview of the current composite. Reuse while the document is unchanged.
struct Histogram {
    uint64_t stamp = 0;
    int bins[128]{}, peak = 1;
    void update() {
        if (doc.id == stamp || pending || drag)
            return;
        fill_n(bins, 128, 0);
        peak = 1;
        int w = min(240, doc.w), h = min(128, doc.h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                P p = doc.pix((2 * x + 1) * doc.w / (w * 2), (2 * y + 1) * doc.h / (h * 2));
                if (a(p))
                    peak = max(peak, ++bins[lum(p) / 2]);
            }
        stamp = doc.id;
    }
    void draw(Box z) {
        if (S(z.bottom()) < topY || S(z.y) >= bottomY)
            return;
        update();
        rr(z, BACK, 7);
        for (int i = 1; i < 4; i++) {
            rect({z.x + i * z.w / 4, z.y + 6, 1, z.h - 12}, EDGECLR);
            rect({z.x + 6, z.y + i * z.h / 4, z.w - 12, 1}, EDGECLR);
        }
        int w = z.w - 16;
        for (int i = 0; i < 128; i++) {
            int h = rnd((z.h - 19) * sqrt(double(bins[i]) / peak));
            int x = z.x + 8 + w * i / 128;
            P c = mix(MUTED, ACC, 50 + i);
            rect({x, z.bottom() - 10 - h, z.x + 8 + w * (i + 1) / 128 - x, h}, c);
            rect({x, z.bottom() - 7, z.x + 8 + w * (i + 1) / 128 - x, 3}, gray(i * 2));
        }
    }
} histogram;
int inspector() {
    int x = side + 16, w = W - side - 44, y = view.y + 12;
    bool photo = dockPanel == 1;
    auto obj = doc.masking ? nullptr : doc.layer().img.obj;
    int space = max(148, H - view.y - 329);
    int ht = min(space - 94, clamp(H / 6, 96, 165));
    int height = folded ? 46 : !dockPanel ? min(164, space)
        : photo ? min(space, clamp(H / 9, 62, 118) + 159) : ht + 94;
    plate({side, y, W - side - 12, height});
    const wchar_t* tabs[] = {L"设计", L"修图", L"颜色"};
    for (int i = 0; i < 3; ++i) {
        int k = (w - 24) / 3;
        Box z{x + i * k, y + 8, k - 4, 30};
        bool selected = dockPanel == i;
        if (selected || hover == DOCK_DESIGN + i)
            rr(z, selected ? TINT : SOFT, 7);
        label(z, tabs[i], selected ? ACC : MUTED, 1, headFont);
        hit(DOCK_DESIGN + i, z, Str(tabs[i]) + L"面板    保持当前工作区");
    }
    btn(COLLAPSE, {x + w - 18, y + 9, 26, 28}, folded ? IC_DOWN : IC_UP,
        folded ? L"展开面板" : L"收起，给图层留出更多空间", false, 15);
    svRect = {};
    hueRect = {};
    if (folded)
        return y + height + 12;
    int third = (w + 6) / 3, half = (w + 6) / 2;
    auto cell = [&](int i, int row, int cols = 3) {
        int k = cols == 3 ? third : half;
        return Box{x + i * k, y + height - 77 + row * 35,
                   i + 1 == cols ? w - i * k : k - 6, 29};
    };
    bool canRefine = doc.sel.active() && doc.layer().shown() && !doc.layer().mask.w &&
                     !doc.layer().locked && !doc.layer().adjustsExposure();
    if (photo) {
        int graph = height - 163;
        if (graph >= 26)
            histogram.draw({x, y + 46, w, graph});
        chip(EFFECT + PHOTO_LOOK, cell(0, -1, 2), L"照片预设", true);
        chip(canRefine ? EDGE_MASK : obj ? COPYRASTER : TOOL + HEAL, cell(1, -1, 2),
             canRefine ? L"边缘优化" : obj ? L"像素副本" : L"修复画笔");
        if (obj) {
            wchar_t exposure[40]{};
            swprintf_s(exposure, L"%+.2f EV", obj->grade.ev * .01);
            chip(EXDOWN, cell(0, 0), L"− 0.25");
            chip(GRADEOBJ, cell(1, 0), exposure);
            chip(EXUP, cell(2, 0), L"+ 0.25");
            chip(OBJINFO, cell(0, 1), L"源信息");
            chip(obj->input()->cmyk ? INKS : GRADEOBJ, cell(1, 1),
                 obj->input()->cmyk ? L"分色" : L"显影");
            chip(MASTEROUT, cell(2, 1), L"母版");
        } else {
            int ids[] = {LIGHT, LEVEL, CURVES, HSL, BALANCE, GREY};
            const wchar_t* names[] = {L"明暗", L"色阶", L"曲线", L"色相", L"平衡", L"黑白"};
            for (int i = 0; i < 6; i++)
                chip(EFFECT + ids[i], cell(i % 3, i / 3), names[i]);
        }
        return y + height + 12;
    }
    if (!dockPanel) {
        int top = y + (height - 77 - 30 + 42) / 2;
        rr({x, top + 4, 21, 21}, RAIL, 6);
        rr({x + 1, top + 5, 19, 19}, fg, 5);
        hit(COLOR, {x, top, 25, 29}, L"前景色");
        chip(HEXCOLOR, {x + 28, top, 82, 29}, hex(fg));
        chip(TRANSFORM, {x + 116, top, w - 116, 29}, L"自由变换", true);
        if (obj) {
            chip(REPLACEOBJ, cell(0, 0), L"替换");
            chip(GRADEOBJ, cell(1, 0), L"显影");
            chip(OBJINFO, cell(2, 0), L"源信息");
        } else {
            chip(doc.layer().img.type ? EDITTYPE : TOOL + TEXTTOOL, cell(0, 0),
                 doc.layer().img.type ? L"编辑文字" : L"文字");
            chip(TOOL + WAND, cell(1, 0), L"魔棒");
            chip(doc.sel.active() ? REFINE_SELECTION : COLOR_RANGE, cell(2, 0),
                 doc.sel.active() ? L"调整选区" : L"色彩范围");
        }
        chip(MAKE_GROUP, cell(0, 1), L"编组");
        chip(ALIGN_LAYERS, cell(1, 1), L"对齐");
        chip(canRefine ? EDGE_MASK : obj ? COPYRASTER : COLOR_OVERLAY, cell(2, 1),
             canRefine ? L"边缘优化" : obj ? L"像素副本" : L"颜色叠加");
        return y + height + 12;
    }
    svRect = {x, y + 46, w - 28, ht};
    hueRect = {x + w - 15, y + 46, 15, ht};
    auto sv = dev(svRect), hb = dev(hueRect);
    if (sv.y - S(7) < bottomY && sv.bottom() + S(7) > topY) {
        GdiFlush();
        int rad = max(2, S(5));
        for (int j = max(sv.y, topY); j < min(bottomY, sv.bottom()); j++) {
            auto row = band.ptr + (j - topY) * pw;
            int v = 255 - 255 * (j - sv.y) / (sv.h - 1);
            P c = hsv(hue, 1, v / 255.);
            int dy = max(0, rad - min(j - sv.y, sv.bottom() - 1 - j) - 1);
            int margin = rad - rnd(sqrt(double(rad * rad - dy * dy)));
            for (int i = margin; i < sv.w - margin; i++)
                row[sv.x + i] = mix(gray(v), c, i * 255 / (sv.w - 1));
            if (hb.w > 2 * margin)
                fill_n(row + hb.x + margin, hb.w - 2 * margin,
                       hsv(359. * (j - hb.y) / (hb.h - 1), 1, 1));
        }
        int cx = sv.x + rnd(satn * (sv.w - 1)), cy = sv.y + rnd((1 - val) * (sv.h - 1)) - topY;
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        for (int j = 0; j < 2; j++) {
            int n = S(7) - S(j);
            HPEN pen = CreatePen(PS_SOLID, max(1, S(1)), j ? RGB(255, 255, 255) : 0);
            auto old = SelectObject(dc, pen);
            Ellipse(dc, cx - n, cy - n, cx + n, cy + n);
            SelectObject(dc, old);
            DeleteObject(pen);
        }
        int hY = hb.y + rnd(hue / 360. * hb.h);
        frame(hb.x - 3, hY - S(3), hb.w + 6, S(6), 0xff101010);
        frame(hb.x - 2, hY - S(3) + 1, hb.w + 4, S(6) - 2, ~0u);
    }
    hit(SV, svRect, L"饱和度与明度");
    hit(HUE, hueRect, L"色相");
    for (int i = 0; i < 12; i++) {
        int l = x + i * (w + 4) / 12;
        Box z{l, svRect.bottom() + 14, x + (i + 1) * (w + 4) / 12 - l - 4, 18};
        if (hover == SWATCH + i || fg == swatches[i])
            rr({l - 2, z.y - 2, z.w + 4, z.h + 4}, ACC, 7);
        rr(z, swatches[i], 5);
        hit(SWATCH + i, z, hex(swatches[i]));
    }
    return y + height + 12;
}
void dock() {
    if (hideUI)
        return;
    if (live.edit) {
        textPanel();
        return;
    }
    if (previewActive) {
        plate({side, view.y + 12, W - side - 12, H - view.y - 60});
        adjustmentPanel();
        return;
    }
    int y = inspector(), x = side + 14, w = W - side - 40;
    plate({side, y, W - side - 12, H - y - 48});
    int count = historyTab ? int(past.size()) + 1 : int(doc.layers.size());
    for (int j = 0; j < 2; j++) {
        Box z{x + j * 75, y + 5, 70, 33};
        bool on = j == int(historyTab);
        int id = j ? HISTORY : LAYERS;
        if (hover == id)
            rr(z, SOFT, 7);
        icon(j ? IC_HIST : IC_LAYER, z.x + 15, z.y + 17, on ? ACC : MUTED, 16);
        label({z.x + 30, z.y, 39, z.h}, j ? L"历史" : L"图层", on ? TXT : MUTED, 0, headFont);
        if (on)
            rr({z.x + 5, z.bottom() + 2, z.w - 13, 3}, ACC, 2);
        hit(id, z);
    }
    int k = historyTab ? int(past.size()) : int(doc.layers.size());
    label({x + w - 68, y + 1, 67, 42}, num(k) + (historyTab ? L" 步" : L" 层"), MUTED, 2, smallFont);
    y += 44;
    rect({x, y, w, 1}, EDGECLR);
    y += 9;
    if (!historyTab) {
        auto& current = doc.layer();
        modeAnchor = {x, y, w - 42, 30};
        rr(modeAnchor, hover == MODES ? HOVER : SOFT, 7);
        label({x + 11, y, w - 80, 30}, modes[current.mode]);
        icon(IC_DROP, modeAnchor.right() - 16, y + 15, MUTED, 14);
        hit(MODES, modeAnchor, L"混合模式");
        btn(LOCKL, {x + w - 32, y, 32, 30}, current.locked ? IC_LOCK : IC_UNLOCK, L"锁定或解锁当前图层",
            current.locked, 18);
        y += 35;
        label({x, y, 62, 29}, L"不透明度", MUTED, 0, smallFont);
        track(ALPHA, {x + 72, y, w - 128, 29}, current.opacity, 255, L"图层不透明度");
        Box value{x + w - 45, y + 2, 47, 25};
        if (hover == OPACITYVAL)
            rr(value, HOVER, 5);
        label(value, num(rnd(current.opacity / 2.55)) + L"%", TXT, 1, smallFont);
        hit(OPACITYVAL, value, L"精确输入不透明度");
        y += 36;
    }
    rowsRect = {side + 6, y, W - side - 24, H - 97 - y};
    rowH = historyTab ? 36 : clamp(rowsRect.h / max(1, min(8, count)), 41, 52);
    visibleRows = max(1, rowsRect.h / rowH);
    scrollY = clamp(scrollY, 0, max(0, count - visibleRows));
    if (historyTab) {
        auto iter = past.rbegin();
        int i = 0;
        for (; i < scrollY && iter != past.rend(); i++)
            ++iter;
        for (int j = 0; j < visibleRows && i < count; j++, i++) {
            Box z{side + 8, y + j * rowH, W - side - 29, rowH - 2};
            if (i == 0 || hover == HIST + i)
                rr(z, i == 0 ? TINT : SOFT, 7);
            icon(i == 0 ? IC_CHECK : IC_DOT, x + 10, z.y + z.h / 2, i == 0 ? ACC : MUTED, 14);
            label({x + 27, z.y, w - 30, z.h}, iter == past.rend() ? L"起始状态" : iter->name,
                  i ? MUTED : TXT);
            hit(HIST + i, z, L"回到这个步骤");
            if (iter != past.rend())
                ++iter;
        }
        chip(EMPTYHISTORY, {x, H - 87, w, 29}, L"清空历史记录");
    } else {
        for (int j = 0; j < visibleRows && j + scrollY < count; j++) {
            int i = count - 1 - j - scrollY;
            auto& lay = doc.layers[i];
            int t = y + j * rowH;
            bool active = i == doc.cur;
            Box z{side + 7, t, W - side - 27, rowH - 2};
            if (doc.selected(i) || hover == LAYER + i)
                rr(z, doc.selected(i) ? TINT : SOFT, 8);
            if (active)
                rr({z.x, t + 8, 3, rowH - 18}, ACC, 2);
            hit(LAYER + i, z,
                lay.img.obj    ? L"双击缩略图显影    图层菜单可替换内容"
                : lay.img.type ? L"双击缩略图编辑文字    双击名称改名"
                               : L"Shift 连选    Ctrl 点名称多选，点缩略图载入选区");
            icon(lay.visible ? IC_EYE : IC_HIDE, side + 26, t + rowH / 2,
                 lay.visible ? (active ? ACC : TXT) : MUTED, 17);
            hit(EYE + i, {side + 8, t, 34, rowH}, L"显示或隐藏图层");
            int left = side + 46;
            Box pic{left, t + (rowH - 32) / 2, 44, 31};
            thumb(lay.img, pic, active && !doc.masking, i * 2);
            if (lay.img.type || lay.img.obj || lay.adjustsExposure()) {
                Box tag{pic.x + pic.w - 15, pic.bottom() - 16, 17, 17};
                rr(tag, ACC, 5);
                label(tag, lay.adjustsExposure() ? L"E" : lay.img.obj ? L"S" : L"T", ONACC, 1, smallFont);
            }
            left += 55;
            if (lay.mask.w) {
                Box maskBox{left - 5, pic.y, 38, 31};
                thumb(lay.mask, maskBox, active && doc.masking, i * 2 + 1);
                hit(LMASK + i, maskBox, L"编辑蒙版，黑色隐藏，白色显示");
                left += 42;
            }
            Str title = (lay.clipped ? Str(L"↳ ") : Str()) + (a(lay.overlay) ? L"fx " : L"") + lay.name;
            if (!lay.group.empty())
                label({left, t, W - left - 43, rowH / 2}, (lay.groupHidden ? L"隐藏组 · " : L"组 · ") + lay.group,
                      lay.groupHidden ? MUTED : ACC, 0, smallFont);
            int offset = lay.group.empty() ? 0 : rowH / 2;
            label({left, t + offset, W - left - 43, rowH - offset}, title, lay.shown() ? TXT : MUTED, 0, smallFont);
            if (lay.locked)
                icon(IC_LOCK, W - 37, t + rowH / 2, MUTED, 15);
            else if (active || hover == LAYER + i)
                icon(IC_DRAG, W - 36, t + rowH / 2, MUTED, 17);
            if (movingRow && i == overLayer && i != movingLayer)
                rr({z.x + 6, t + (i > movingLayer ? 0 : rowH - 3), z.w - 12, 3}, ACC, 2);
        }
        rect({x, H - 93, w, 1}, EDGECLR);
        int ids[] = {ADD, DUP, MASK, UP, DOWN, DEL};
        int icons[] = {IC_PLUS, IC_DUP, IC_MASK, IC_UP, IC_DOWN, IC_DEL};
        const wchar_t* tips[] = {L"新建图层    Ctrl+Shift+N",
                                 L"复制图层    Ctrl+J",
                                 L"添加或切换蒙版",
                                 L"图层上移",
                                 L"图层下移",
                                 L"删除当前图层"};
        for (int i = 0; i < 6; i++)
            btn(ids[i], {x + i * w / 6, H - 87, w / 6 - 2, 32}, icons[i], tips[i], i == 0, 18);
    }
    if (count > visibleRows)
        rr({W - 17, y + scrollY * rowsRect.h / count, 3, max(13, visibleRows * rowsRect.h / count)},
           RAIL, 2);
}
void status() {
    int y = H - 36;
    rect({0, y, W, 36}, BAR);
    rect({0, y, W, 1}, EDGECLR);
    btn(MINUS, {10, y + 5, 25, 26}, IC_MINUS, L"缩小    Ctrl+−", false, 15);
    Box z{36, y + 4, 57, 28};
    if (hover == ACTUAL)
        rr(z, SOFT);
    label(z, pct(), TXT, 1, smallFont);
    hit(ACTUAL, z, L"实际像素    Ctrl+1");
    btn(PLUS, {94, y + 5, 25, 26}, IC_PLUS, L"放大    Ctrl++", false, 15);
    btn(FIT, {126, y + 5, 28, 26}, IC_FIT, L"适合窗口    Ctrl+0", false, 16);
    rect({166, y + 10, 1, 16}, EDGECLR);
    auto opt = studio::outputOf(doc);
    bool proof = studio::displayView && studio::displayView->proof;
    label({180, y, 215, 36},
          num(doc.w) + L" × " + num(doc.h) + L"   ·   " + (opt.space->cmyk ? L"CMYK " : L"RGB ") +
              num(opt.bits) + (opt.bits == 32 ? L"F" : L"") + (proof ? L"  校样" : L""),
          proof ? ACC : MUTED, 0, smallFont);
    hit(COLORSET, {180, y, 215, 36}, L"合成与输出  ·  " + opt.space->name + L"    单击更改空间与位深");
    Control c;
    testHit(mx, my, &c);
    bool prompt = GetTickCount64() < feedbackTime;
    Str s = prompt ? feedback : c.tip;
    if (s.empty() && studio::proofRaster.current())
        s = L"母版预览    ·    F8 返回编辑预览";
    if (s.empty()) {
        if (perspective.active)
            s = L"拖动角点    Enter 确认    Esc 取消";
        else if (live.edit)
            s = live.picking ? L"点画布取色，Esc 退出吸管" : L"Ctrl+Enter 确认    Esc 取消";
        else if (refining)
            s = L"Alt 反向涂抹    Ctrl+Z 撤回笔迹";
        else if (previewQueue.active)
            s = L"正在细化预览    ·    可继续调整";
        else if (previewActive)
            s = L"Enter 应用    Esc 取消    \\ 对照原图";
        else if (tool == STAMP || tool == HEAL)
            s = tool == STAMP ? L"Alt + 单击设置仿制源，再拖动画笔" : L"Alt + 单击设置修复源，再涂抹目标";
        else if (tool == CROP)
            s = L"拖出范围后按 Enter 应用裁剪";
        else if (tool == TEXTTOOL)
            s = L"单击画布放置文字";
        else if (hideUI)
            s = L"按 Tab 恢复面板";
        else
            s = W > 1240 ? L"滚轮缩放    ·    空格平移    ·    Alt 取色    ·    Tab 专注"
                         : L"滚轮缩放    ·    空格平移";
    }
    bool coords = W > 1250 && view.inside(mx, my) && doc.area().inside(ix(px), iy(py));
    label({398, y, W - 650 - (coords ? 147 : 0), 36}, s, prompt ? ACC : MUTED, 1, smallFont);
    if (coords)
        label({W - 405, y, 153, 36}, L"X  " + num(ix(px)) + L"     Y  " + num(iy(py)), MUTED, 2,
              smallFont);
    icon(IC_DOT, W - 221, y + 18, hardWS && hardPriv ? ACC : 0xffffa650, 17);
    label({W - 211, y, 81, 36}, num(int((workingSet + 500000) / 1000000)) + L" MB", MUTED, 1, smallFont);
    hit(ABOUT, {W - 236, y, 105, 36}, L"内存用量与上限");
    rect({W - 125, y + 9, 1, 18}, EDGECLR);
    for (int i = 0; i < 3; i++) {
        int xx = W - 110 + i * 33;
        Box box{xx, y + 4, 30, 28};
        auto p = schemes[i];
        if (theme == i || hover == SKIN + i)
            rr({xx + 1, y + 6, 28, 24}, theme == i ? ACC : RAIL, 7);
        rr({xx + 3, y + 8, 24, 20}, RAIL, 6);
        rr({xx + 4, y + 9, 22, 18}, p.bar, 5);
        rr({xx + 8, y + 14, 14, 3}, p.accent, 1);
        rr({xx + 8, y + 20, 8, 2}, p.muted, 1);
        hit(SKIN + i, box, Str(themeLabels[i]) + L"外观    F6");
    }
}
void tooltip() {
    if (!tipVisible || drag || !hover)
        return;
    Control c;
    if (testHit(mx, my, &c) != hover || c.tip.empty())
        return;
    int w = min(W - 20, int(min<size_t>(c.tip.size(), 4096) * 12) + 28), x = clamp(c.box.x + c.box.w / 2 - w / 2, 7, W - w - 8),
        y = c.box.bottom() + 7;
    if (y > H - 39)
        y = c.box.y - 40;
    if (c.id >= TOOL && c.id < TOOL + TOOLCOUNT) {
        x = 104;
        y = c.box.y + 1;
    }
    rr({x, y + 2, w, 32}, SHADOW, 8);
    rr({x, y, w, 32}, TXT, 8);
    label({x + 7, y, w - 14, 32}, c.tip, PANEL, 1, smallFont);
}

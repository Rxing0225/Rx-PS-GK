#pragma once
#include "commands.h"
#ifdef MZ_GUI_TEST
bool useLiveModifiers = true;
int testModifiers = 0;
#endif
bool down(int key) {
#ifdef MZ_GUI_TEST
    if (!useLiveModifiers && (key == VK_CONTROL || key == VK_SHIFT || key == VK_MENU))
        return (testModifiers & (key == VK_CONTROL ? 1 : key == VK_SHIFT ? 2 : 4)) != 0;
#endif
    return GetKeyState(key) < 0;
}
void damage(int x, int y, int w, int h) {
    RECT z{x, y, x + w, y + h};
    InvalidateRect(win, &z, FALSE);
}
void nudge(int dx, int dy) {
    if (!canTranslate()) {
        transformPixels(1., 1., 0., dx, dy);
        changed();
        return;
    }
    bool wasProof = studio::proofRaster.current();
    auto z = translatePixels(dx, dy);
    if (wasProof) {
        changed();
        return;
    }
    int previous = scrollY;
    focusLayer();
    titleBar();
    if (tipVisible || previous != scrollY || previewActive || controls.empty()) {
        refresh();
        return;
    }
    damage(0, 0, pw, S(52));
    if (!hideUI) {
        int k = int(doc.layers.size()) - 1 - doc.cur - scrollY;
        if (dockPanel == 1 || historyTab || k < 0 || k >= visibleRows)
            damage(S(side), S(102), pw - S(side), ph - S(102));
        else {
            int t = rowsRect.y + k * rowH;
            damage(S(side), S(t) - 2, pw - S(side), S(t + rowH) - S(t) + 4);
        }
    }
    auto v = dev(view);
    if (tool == MOVE) {
        // Handles can jump to document bounds if the last opaque pixel leaves the canvas.
        if (xf.bounds().w == doc.w || xf.bounds().h == doc.h || z.empty() || z.x == 0 || z.y == 0 ||
            z.right() == doc.w || z.bottom() == doc.h) {
            damage(v.x, v.y, v.w, v.h);
            return;
        }
    }
    if (z.empty())
        return;
    int margin = 4 + (tool == MOVE ? S(30) : 0);
    int l = sx(z.x) - margin, t = sy(z.y) - margin;
    auto q = Box{l, t, sx(z.right()) + margin - l, sy(z.bottom()) + margin - t}.cut(v);
    if (!q.empty())
        damage(q.x, q.y, q.w, q.h);
}
void pointer(int x, int y) {
    px = x;
    py = y;
    mx = int(floor(x / dpi));
    my = int(floor(y / dpi));
}
void adjust() {
    auto z = dev(dragging.box);
    double t = clamp((px - z.x) / double(max(1, z.w - 1)), 0., 1.),
           v = clamp((py - z.y) / double(max(1, z.h - 1)), 0., 1.);
    if (drag >= CURVEPOINT && drag < CURVEPOINT + 3) {
        int top = S(dragging.box.y + 6), bottom = S(dragging.box.bottom() - 7);
        double f = (bottom - py) / double(max(1, bottom - top));
        setParam(drag - CURVEPOINT, clamp(rnd(f * 255), 0, 255));
        return;
    }
    if (drag >= PARAM && drag < PARAM + 3) {
        auto& p = params[drag - PARAM];
        setParam(drag - PARAM, p.lo + rnd(t * (p.hi - p.lo)));
        return;
    }
    if (drag == HUE || drag == SV) {
        if (drag == HUE)
            hue = v * 359.9;
        else {
            satn = t;
            val = 1. - v;
        }
        fg = hsv(hue, satn, val);
    }
    if (drag == ALPHA) {
        if (doc.layer().opacity == rnd(t * 255))
            return;
        doc.layer().opacity = rnd(t * 255);
        invalidate(doc.area());
    }
    if (drag == SLIDE_HARD)
        hardness = rnd(t * 100);
    if (drag == SLIDE_POWER)
        strength = max(1, rnd(t * 100));
    if (drag == SLIDE_SIZE)
        brush = max(1, rnd(t * t * 1000));
    if (drag == ALPHA)
        refresh();
    else if (drag == HUE || drag == SV) {
        damage(S(side), S(114), pw - S(side), S(285));
        damage(0, S(370), S(100), S(310));
    } else
        damage(0, S(51), pw, S(51));
}
void abortDrag() {
    int t = drag;
    if (t == EDGE_BRUSH)
        edgePreview.abort();
    if (xf.active && t == TOOL + MOVE)
        xf = dragOrigin;
    backdrop.clear();
    drag = 0;
    if (t == QUAD_DRAG) {
        perspective.update(perspective.previous);
        perspective.corner = -1;
    }
    movingRow = false;
    movingLayer = overLayer = -1;
    coverage = {};
    points.clear();
    rollback();
    if (GetCapture() == win)
        ReleaseCapture();
    if (t == TOOL + HAND) {
        ox = offx;
        oy = offy;
    }
    refresh();
}
void mouseStart(bool middle = false) {
    if (drag)
        return;
    tipVisible = false;
    KillTimer(win, 2);
    int id = testHit(mx, my, &dragging);
    if (id == WORK || id == WORK + 1) {
        switchLayout(id - WORK);
        if (live.edit)
            SetFocus(live.edit);
        return;
    }
    if (xf.active) {
        if (id && !middle) {
            command(id);
            return;
        }
        if (!view.inside(mx, my))
            return;
        ax = bx = ix(px);
        ay = by = iy(py);
        screenX = px;
        screenY = py;
        offx = ox;
        offy = oy;
        dragOrigin = xf;
        xf.handle = xf.hoverNode();
        selectionGesture = REPLACE_SELECTION;
        drag = TOOL + ((middle || holdingSpace) ? HAND : MOVE);
        SetCapture(win);
        return;
    }
    if (perspective.active && !middle && (!holdingSpace || id)) {
        if (id)
            command(id);
        else if (view.inside(mx, my) && perspective.handle() >= 0) {
            perspective.corner = perspective.handle();
            perspective.previous = perspective.points;
            screenX = px;
            screenY = py;
            drag = QUAD_DRAG;
            SetCapture(win);
            refresh();
        }
        return;
    }
    if (live.edit) {
        int x = ix(px), y = iy(py);
        if (id)
            textCommand(id);
        else if (view.inside(mx, my) && doc.area().inside(x, y)) {
            if (live.picking || down(VK_MENU))
                sampleText(sample(x, y));
            else if (!selectCanvasText(x,y)) {
                live.spec.x = x;
                live.spec.y = y;
                redrawText();
            }
            SetFocus(live.edit);
        }
        return;
    }
    if (refining && !middle && !holdingSpace && !id && view.inside(mx,my) &&
        doc.area().inside(ix(px),iy(py))) {
        edgePreview.startStroke(down(VK_MENU));
        drag = EDGE_BRUSH;
        SetCapture(win);
        edgePreview.dab(bx=ix(px),by=iy(py));
        refresh();
        return;
    }
    if (previewActive && !middle && (!holdingSpace || id)) {
        if ((id >= PARAM && id < PARAM + int(params.size())) ||
            (id >= CURVEPOINT && id < CURVEPOINT + 3)) {
            drag = id;
            SetCapture(win);
            adjust();
        } else if (id)
            command(id);
        return;
    }
    if (id && !middle) {
        if (down(VK_CONTROL) && ((id >= LAYER && id < LAYER + 40) || (id >= LMASK && id < LMASK + 40))) {
            bool mask = id >= LMASK;
            if (!mask && mx >= side + 90) {
                doc.toggleLayer(id - LAYER);
                refresh();
                return;
            }
            auto& l = doc.layers.at(id - (mask ? LMASK : LAYER));
            loadAlpha(mask ? l.mask : l.img, mask);
            notice(mask ? L"已选择蒙版中非黑色区域" : L"已选择图层中所有非透明像素");
            return;
        }
        if (id >= LAYER && id < LAYER + 40) {
            if (down(VK_SHIFT)) {
                doc.extendLayers(id - LAYER);
                refresh();
                return;
            }
            doc.select(id - LAYER);
            movingLayer = overLayer = doc.cur;
            startRowY = py;
            movingRow = false;
            drag = DRAGROW;
            SetCapture(win);
            refresh();
            return;
        }
        if (id == HUE || id == SV || id == ALPHA || id == SLIDE_SIZE || id == SLIDE_POWER ||
            id == SLIDE_HARD) {
            if (id == ALPHA) {
                check(!doc.layer().locked, L"请先解锁图层。");
                beginEdit(L"图层不透明度");
            }
            drag = id;
            SetCapture(win);
            adjust();
            return;
        }
        command(id);
        return;
    }
    if (!view.inside(mx, my))
        return;
    int t = middle || holdingSpace ? HAND : tool;
    ax = bx = ix(px);
    ay = by = iy(py);
    screenX = px;
    screenY = py;
    offx = ox;
    offy = oy;
    xf.reset();
    if (t == MOVE && down(VK_CONTROL) && !down(VK_MENU) && !doc.sel.active() &&
        doc.area().inside(ax, ay)) {
        for (int k = int(doc.layers.size()) - 1; k >= 0; --k) {
            auto& lay = doc.layers[k];
            if (lay.shown() && !lay.locked && a(lay.composite(0, ax, ay))) {
                doc.select(k);
                focusLayer();
                break;
            }
        }
    } else if (t == MOVE)
        xf.handle = xf.hoverNode();
    if (t == ZOOM) {
        scaleAt(zoom * (down(VK_MENU) ? .8 : 1.25), px, py);
        return;
    }
    if (t != HAND && !xf.handle && !doc.area().inside(ax, ay))
        return;
    if ((t == STAMP || t == HEAL) && down(VK_MENU)) {
        srcX = ax;
        srcY = ay;
        notice(t == HEAL ? L"已设定修复源" : L"已设定仿制源");
        return;
    }
    bool combining = doc.sel.active() && t >= RECTSEL && t <= WAND;
    selectionGesture = !combining ? REPLACE_SELECTION :
                       down(VK_MENU) ? (down(VK_SHIFT) ? INTERSECT_SELECTION : SUBTRACT_SELECTION) :
                       down(VK_SHIFT) ? EXTEND_SELECTION : REPLACE_SELECTION;
    if ((!combining && down(VK_MENU) || t == PICK) && t != HAND && doc.area().inside(ax, ay)) {
        if (t == PICK && down(VK_SHIFT)) {
            studio::readout(ax, ay);
            return;
        }
        if (((t == PICK && !down(VK_MENU)) || t == TEXTTOOL) && !doc.masking &&
            doc.layer().img.type && !doc.layer().locked && doc.layer().shown()) {
            sampleText(sample(ax, ay));
            return;
        }
        color(sample(ax, ay));
        notice(L"已采样  " + hex(fg));
        return;
    }
    if (t == PEN_TOOL) {
        startNode(ax, ay, down(VK_CONTROL));
        drag = TOOL + t;
        SetCapture(win);
        refresh();
        return;
    }
    if (t == HEAL && (doc.masking || doc.target().type)) {
        notice(L"修复画笔需要普通像素图层，请先复制并转为像素。");
        return;
    }
    if (t == TEXTTOOL) {
        auto& layer = doc.layer();
        bool onText = layer.img.type && layer.shown() && !layer.locked && a(layer.img.get(ax, ay));
        editTypeDialog(ax, ay, onText);
        if (onText)
            selectCanvasText(ax,ay);
        changed();
        return;
    }
    if (doc.target().obj && (t == FILL || (t == STAMP || t == HEAL) || t == ERASE || t == BRUSH || t == GRAD ||
                             t == LINE || t == RECTANGLE || t == ELLIPSE)) {
        notice(L"请新建图层绘制，或使用「图层 → 创建 8 位像素副本」。");
        return;
    }
    if (t == WAND || t == FILL) {
        flood(ax, ay, t == WAND, selectionGesture);
        changed();
        return;
    }
    if (t == MOVE || (t == STAMP || t == HEAL) || t == ERASE || t == BRUSH || t == GRAD || t == LINE ||
        t == RECTANGLE || t == ELLIPSE)
        doc.editable();
    if ((t == STAMP || t == HEAL)) {
        check(srcX >= 0, L"请先按住 Alt 并单击画布，设置仿制源。");
        cloneX = srcX - ax;
        cloneY = srcY - ay;
    }
    if ((t == STAMP || t == HEAL) || t == ERASE || t == BRUSH) {
        if (studio::proofRaster.current()) {
            studio::proofRaster.off();
            refresh();
        }
        beginEdit(toolNames[t]);
        coverage = Grid(doc.w, doc.h);
        dab(ax, ay);
    }
    if (t == LASSO) {
        points.clear();
        points.push_back({ax, ay});
    }
    drag = TOOL + t;
    SetCapture(win);
    refresh();
}
void mouseMove(int x, int y) {
    int xp = px, yp = py;
    pointer(x, y);
    if (live.edit && live.anchor >= 0) {
        selectCanvasText(ix(px),iy(py),true);
        return;
    }
    int t = drag - TOOL;
    if (drag == QUAD_DRAG) {
        auto q = perspective.previous;
        POINT& p = q[perspective.corner];
        p.x = clamp(int(p.x) + rnd((x - screenX) / zoom), -32768, 32768);
        p.y = clamp(int(p.y) + rnd((y - screenY) / zoom), -32768, 32768);
        if (!perspective.update(q))
            notice(L"边线不能交叉或凹陷，保留上一个有效位置");
        return;
    }
    int radius = min(20000, rnd(zoom * ((refining ? params[2].value : brush) + 4) / 2) + 7);
    auto region = [&]() {
        damage(min(xp, px) - radius, min(yp, py) - radius, abs(xp - px) + 2 * radius + 2,
               abs(yp - py) + 2 * radius + 2);
    };
    if (drag == EDGE_BRUSH) {
        int u = clamp(ix(px),-300,doc.w+300), v = clamp(iy(py),-300,doc.h+300);
        int count = int(ceil(hypot(u-bx,v-by)/max(1.,params[2].value*.16)));
        for (int j=1;j<=count;++j)
            edgePreview.dab(bx+rnd(double(u-bx)*j/count),by+rnd(double(v-by)*j/count));
        bx=u; by=v;
        region();
        return;
    }
    if (!drag) {
        int id = testHit(mx, my);
        if (id != hover) {
            int old = hover;
            hover = id;
            bool hadTip = tipVisible;
            tipVisible = false;
            KillTimer(win, 2);
            if (id && id != SV && id != HUE && id != ALPHA && id != SLIDE_SIZE && id != SLIDE_POWER &&
                id != SLIDE_HARD && !(id >= MENU && id < MENU + 8) &&
                !(id >= LAYER && id < LAYER + 40) && !(id >= WIN_MIN && id <= WIN_CLOSE))
                SetTimer(win, 2, 510, nullptr);
            if (hadTip || dev(view).inside(xp, yp) || view.inside(mx, my))
                refresh();
            else
                for (auto& c : controls)
                    if (c.id == old || c.id == id)
                        damage(S(c.box.x) - 3, S(c.box.y) - 3, S(c.box.w) + 7, S(c.box.h) + 7);
        } else if ((refining || tool == BRUSH || tool == ERASE || tool == STAMP || tool == HEAL) && !holdingSpace &&
                   (view.inside(mx, my) || dev(view).inside(xp, yp)))
            region();
        return;
    }
    if (drag == DRAGROW) {
        if (abs(py - startRowY) >= S(5))
            movingRow = true;
        if (movingRow) {
            int count = int(doc.layers.size());
            if (my < rowsRect.y && scrollY > 0)
                --scrollY;
            if (my >= rowsRect.bottom() && scrollY + visibleRows < count)
                ++scrollY;
            int k = clamp((my - rowsRect.y) / rowH, 0, visibleRows - 1);
            overLayer = clamp(count - 1 - scrollY - k, 0, count - 1);
            damage(S(side), S(rowsRect.y - 2), pw - S(side), S(rowsRect.h + 5));
        }
        return;
    }
    if (drag < TOOL || drag >= PARAM) {
        adjust();
        return;
    }
    int i = clamp(ix(px), -doc.w, doc.w * 2), j = clamp(iy(py), -doc.h, doc.h * 2);
    if (t == HAND) {
        ox = offx + px - screenX;
        oy = offy + py - screenY;
        refresh();
        return;
    }
    if (i == bx && j == by)
        return;
    if (t == BRUSH || t == ERASE || (t == STAMP || t == HEAL)) {
        stroke(bx, by, i, j);
        bx = i;
        by = j;
        region();
        return;
    }
    if (t == LASSO && points.size() < 9000)
        points.push_back({i, j});
    if (down(VK_SHIFT) && selectionGesture == REPLACE_SELECTION) {
        if (t == RECTSEL || t == OVALSEL || t == RECTANGLE || t == ELLIPSE) {
            int n = max(abs(i - ax), abs(j - ay));
            i = ax + (i < ax ? -n : n);
            j = ay + (j < ay ? -n : n);
        } else if (t == LINE || t == GRAD || (t == MOVE && !xf.handle)) {
            if (abs(i - ax) > abs(j - ay))
                j = ay;
            else
                i = ax;
        }
    }
    bx = i;
    by = j;
    if (t == PEN_TOOL)
        dragNode(i, j);
    if (t == MOVE)
        xf.calculate(down(VK_SHIFT), dragOrigin);
    refresh();
}
void mouseEnd(int x, int y) {
    if (live.edit && live.anchor >= 0) {
        mouseMove(x,y);
        live.anchor = -1;
        ReleaseCapture();
        return;
    }
    if (!drag)
        return;
    mouseMove(x, y);
    int id = drag, t = drag - TOOL;
    backdrop.clear();
    drag = 0;
    ReleaseCapture();
    if (id == EDGE_BRUSH) {
        edgePreview.redo.clear();
        refresh();
        return;
    }
    if (id == QUAD_DRAG) {
        perspective.corner = -1;
        refresh();
        return;
    }
    if (id == DRAGROW) {
        if (movingRow && movingLayer != overLayer && mx >= side && mx < W && my >= rowsRect.y - 18 &&
            my < rowsRect.bottom() + 18) {
            beginEdit(L"图层排序");
            auto& layers = doc.layers;
            if (movingLayer < overLayer)
                rotate(layers.begin() + movingLayer, layers.begin() + movingLayer + 1,
                       layers.begin() + overLayer + 1);
            else
                rotate(layers.begin() + overLayer, layers.begin() + movingLayer,
                       layers.begin() + movingLayer + 1);
            doc.select(overLayer);
            commit();
        }
        movingRow = false;
        movingLayer = overLayer = -1;
        changed();
        return;
    }
    if (id < TOOL || id >= PARAM) {
        if (id == ALPHA)
            commit(false);
        changed();
        return;
    }
    auto box = between(ax, ay, bx, by).cut(doc.area());
    if (t == BRUSH || t == ERASE || (t == STAMP || t == HEAL)) {
        coverage = {};
        commit(false);
    }
    if (t == PEN_TOOL)
        commit(false);
    if (t == RECTSEL || t == CROP || t == OVALSEL) {
        if (box.w > 1 || box.h > 1) {
            if (t == OVALSEL)
                ellipseSelect(box, selectionGesture);
            else
                finishSelection({box}, toolNames[t], selectionGesture);
            if (t == CROP)
                notice(L"按 Enter 应用裁剪，按 Esc 取消");
        } else if (selectionGesture == REPLACE_SELECTION)
            setSelection({}, L"取消选择");
    } else if (t == LASSO) {
        lassoSelect(points, false, selectionGesture);
        points.clear();
    } else if (t == MOVE && !xf.active && (ax != bx || ay != by))
        transformPixels(xf.scale, xf.scale, xf.angle * 180 / PI, xf.dx, xf.dy);
    else if (t == GRAD || t == LINE || t == RECTANGLE || t == ELLIPSE)
        shape(ax, ay, bx, by);
    changed();
}
void keypress(int key) {
    bool ctrl = down(VK_CONTROL), shift = down(VK_SHIFT), alt = down(VK_MENU);
    if (key == VK_F7 && !drag && (live.edit || previewActive || perspective.active || xf.active)) {
        switchLayout(1 - dockMode());
        return;
    }
    if (xf.active) {
        if (key == VK_ESCAPE) {
            if (drag)
                abortDrag();
            command(TRANS_CANCEL);
        } else if (key == VK_SPACE)
            holdingSpace = true;
        else if (!drag && key == VK_RETURN)
            command(TRANS_APPLY);
        else if (!drag && ctrl && key == '0')
            command(FIT);
        else if (!drag && key >= VK_LEFT && key <= VK_DOWN) {
            xf.dx += ((key == VK_RIGHT) - (key == VK_LEFT)) * (shift ? 10 : 1);
            xf.dy += ((key == VK_DOWN) - (key == VK_UP)) * (shift ? 10 : 1);
            refresh();
        }
        return;
    }
    if (perspective.active) {
        if (key == VK_ESCAPE) {
            if (drag)
                abortDrag();
            command(QUAD_CANCEL);
        } else if (!drag && key == VK_RETURN)
            command(QUAD_APPLY);
        else if (key == VK_SPACE)
            holdingSpace = true;
        else if (ctrl && key == '0')
            command(FIT);
        return;
    }
    if (live.edit) {
        if (!textKey(key, ctrl))
            SetFocus(live.edit);
        return;
    }
    if (ctrl && key == 'Z' && selecting()) {
        abortDrag();
        return;
    }
    if (refining && drag == EDGE_BRUSH && (key == VK_ESCAPE || (ctrl && key == 'Z'))) {
        abortDrag();
        return;
    }
    if (refining && !drag) {
        if (ctrl && (key == 'Z' || key == 'Y')) {
            command(shift || key == 'Y' ? EDGE_REDO : EDGE_UNDO);
            return;
        }
        if (key == VK_OEM_4 || key == VK_OEM_6) {
            int d = params[2].value;
            setParam(2,clamp(d+(key == VK_OEM_4 ? -1 : 1)*max(1,d/8),1,300));
            return;
        }
        if (ctrl && key == '1') {
            command(ACTUAL);
            return;
        }
    }
    if (previewActive && !drag) {
        if (adjustment == PHOTO_LOOK && key >= VK_LEFT && key <= VK_DOWN) {
            int step = key == VK_LEFT ? -4 : key == VK_RIGHT ? 4 : key == VK_UP ? -1 : 1;
            setParam(0, studio::lookStep(params[0].value, step));
        } else if (key == VK_ESCAPE)
            command(CANCELFX);
        else if (key == VK_OEM_5)
            command(COMPARE);
        else if (key == VK_RETURN)
            command(ctrl ? COPYFX : APPLY);
        else if (key == VK_SPACE)
            holdingSpace = true;
        else if (ctrl && key == '0')
            command(FIT);
        return;
    }
    if (key == VK_ESCAPE) {
        if (drag)
            abortDrag();
        else
            command(NONE);
        return;
    }
    if (drag)
        return;
    if (ctrl && alt && !shift && key == 'R') {
        command(EDGE_MASK);
        return;
    }
    if (ctrl && alt && !shift && key >= '1' && key <= '6') {
        int slot = quickKeys[key - '1'];
        if (slot > 0 && slot < int(size(keyChoices)))
            command(keyChoices[slot].id);
        else
            configureKeys();
        return;
    }
    int id = 0;
    if (ctrl) {
        switch (key) {
        case VK_TAB:
            id = shift ? TAB_PREV : TAB_NEXT;
            break;
        case 'G':
            id = shift ? BREAK_GROUP : MAKE_GROUP;
            break;
        case 'F':
        case 'K':
            id = COMMAND_SEARCH;
            break;
        case 'W':
            id = TAB_CLOSE;
            break;
        case 'O':
            id = alt ? PLACESTUDIO : shift ? PLACE : OPEN;
            break;
        case 'P':
            id = shift ? PROOFSET : PROOFTOGGLE;
            break;
        case 'N':
            id = shift ? ADD : NEW;
            break;
        case 'S':
            id = shift ? SAVEAS : SAVE;
            break;
        case 'Z':
            id = shift ? REDO : UNDO;
            break;
        case 'Y':
            id = REDO;
            break;
        case 'X':
            id = CUT;
            break;
        case 'C':
            id = alt ? CANVASSIZE : shift ? COPYALL : COPY;
            break;
        case 'V':
            id = PASTE;
            break;
        case 'E':
            id = shift && alt ? STAMPVISIBLE : alt ? MASTEROUT : shift ? EXPORT : MERGE;
            break;
        case VK_RETURN:
            id = doc.layer().adjustsExposure() ? EDIT_EXPOSURE : doc.layer().img.obj ? GRADEOBJ : EDITTYPE;
            break;
        case 'J':
            id = DUP;
            break;
        case 'T':
            id = TRANSFORM;
            break;
        case 'A':
            id = shift ? EFFECT + PHOTO_LOOK : ALL;
            break;
        case 'D':
            id = NONE;
            break;
        case 'I':
            id = alt ? RESIZE : shift ? INVERSE : EFFECT + NEG;
            break;
        case 'L':
            id = EFFECT + LEVEL;
            break;
        case 'U':
            id = EFFECT + HSL;
            break;
        case 'B':
            id = EFFECT + BALANCE;
            break;
        case 'M':
            id = EFFECT + CURVES;
            break;
        case VK_OEM_4:
            id = DOWN;
            break;
        case VK_OEM_6:
            id = UP;
            break;
        case VK_BACK:
            id = FILLBG;
            break;
        case '0':
            id = FIT;
            break;
        case '1':
            id = ACTUAL;
            break;
        case VK_OEM_PLUS:
        case VK_ADD:
            id = PLUS;
            break;
        case VK_OEM_MINUS:
        case VK_SUBTRACT:
            id = MINUS;
            break;
        }
    } else if (alt) {
        if (key == VK_BACK)
            id = FILLFG;
    } else {
        if (shift && key == 'M') {
            setTool(tool == OVALSEL ? RECTSEL : OVALSEL);
            return;
        }
        if (key >= 'A' && key <= 'Z') {
            auto k = strchr(shortcuts, key);
            if (k) {
                setTool(int(k - shortcuts));
                return;
            }
        }
        switch (key) {
        case VK_SPACE:
            holdingSpace = true;
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            refresh();
            return;
        case VK_BACK:
        case VK_DELETE:
            if (tool == PEN_TOOL && !doc.path.empty()) {
                beginEdit(L"撤销末尾锚点");
                doc.path.pop_back();
                commit(false);
                changed();
                return;
            }
            id = CLEAR;
            break;
        case VK_RETURN:
            if (tool == CROP)
                id = CROPNOW;
            if (tool == PEN_TOOL)
                id = PATH_SELECT;
            break;
        case VK_TAB:
            id = TOGGLEUI;
            break;
        case 'X':
            id = SWAP;
            break;
        case 'D':
            color(gray(0));
            bg = ~0u;
            refresh();
            return;
        case VK_F8:
            id = PROOFRASTER;
            break;
        case VK_F6:
            id = SKIN + (theme + 1) % 3;
            break;
        case VK_F7:
            id = WORK + (workspace + 1) % 3;
            break;
        case VK_F1:
            id = HELP;
            break;
        case VK_F2:
            id = RENAME;
            break;
        case VK_OEM_4:
        case VK_OEM_6:
            brush = clamp(brush + (key == VK_OEM_4 ? -1 : 1) * max(1, rnd(brush * .12)), 1, 1000);
            refresh();
            return;
        case VK_LEFT:
        case VK_UP:
        case VK_RIGHT:
        case VK_DOWN: {
            int t = shift ? 10 : 1;
            nudge(t * ((key == VK_RIGHT) - (key == VK_LEFT)), t * ((key == VK_DOWN) - (key == VK_UP)));
            return;
        }
        }
    }
    if (id)
        command(id);
}

#pragma once
#include "io.h"
enum Tool {
    MOVE,
    RECTSEL,
    OVALSEL,
    LASSO,
    WAND,
    CROP,
    PICK,
    BRUSH,
    ERASE,
    STAMP,
    FILL,
    GRAD,
    TEXTTOOL,
    LINE,
    RECTANGLE,
    ELLIPSE,
    HAND,
    ZOOM,
    HEAL,
    PEN_TOOL,
    TOOLCOUNT
};
const wchar_t* toolNames[] = {L"移动", L"矩形选框", L"椭圆选框", L"套索",     L"魔棒",   L"裁剪",
                              L"吸管", L"画笔",     L"橡皮擦",   L"仿制图章", L"油漆桶", L"渐变",
                              L"文字", L"直线",     L"矩形",     L"椭圆",     L"抓手",   L"缩放", L"修复画笔", L"钢笔路径"};
const char shortcuts[] = "VMOLWCIBESGUTKRYHZJP";
int tool = BRUSH, brush = 34, strength = 100, hardness = 78, tolerance = 28, fontSize = 80, lineSize = 5;
bool solid = false, radial = false;
P fg = 0xff48ad82, bg = ~0u;
double hue = 0, satn = 0, val = 0;
void color(P p) {
    fg = p | 0xff000000;
    toHSV(fg, hue, satn, val);
}
int opacity() {
    return rnd(2.55 * strength);
}
P ink(P c) {
    return doc.masking ? gray(lum(c)) : c;
}
void fillSelection(P c, bool clear = false) {
    doc.editable();
    beginEdit(clear ? L"清除" : L"填充");
    P q = clear ? (doc.masking ? gray(0) : 0) : ink(c);
    doc.target().each(doc.sel.box(doc.area()), [&](int x, int y, P& p) {
        if (doc.sel.has(x, y))
            p = q;
    });
    commit();
}
Grid extract(const Grid& im, const Selection& s) {
    auto z = s.box(im.area());
    Grid cut(z.w, z.h);
    if (!s.active())
        return im;
    cut.each(cut.area(), [&](int x, int y, P& p) {
        if (s.has(x + z.x, y + z.y))
            p = im.get(x + z.x, y + z.y);
    });
    return cut;
}
Grid shifted(const Grid& im, int x, int y, int w, int h, P back = 0) {
    Grid out(w, h, back);
    out.each({x, y, im.w, im.h}, [&](int i, int j, P& p) { p = im.get(i - x, j - y); });
    return out;
}
P linear(const Grid& im, double x, double y) {
    int i = int(floor(x)), j = int(floor(y));
    double dx = x - i, dy = y - j;
    int x0 = clamp(i, 0, im.w - 1), x1 = min(i + 1, im.w - 1), y0 = clamp(j, 0, im.h - 1),
        y1 = min(j + 1, im.h - 1);
    P c[4]{im.get(x0, y0), im.get(x1, y0), im.get(x0, y1), im.get(x1, y1)};
    double f[4]{(1 - dx) * (1 - dy), dx * (1 - dy), (1 - dx) * dy, dx * dy};
    double al = 0, red = 0, green = 0, blue = 0;
    for (int k = 0; k < 4; k++) {
        double t = f[k] * a(c[k]);
        al += t;
        red += t * r(c[k]);
        green += t * g(c[k]);
        blue += t * b(c[k]);
    }
    return al > 0.001 ? rgb(rnd(red / al), rnd(green / al), rnd(blue / al), rnd(al)) : 0;
}
void reshape(int w, int h, int action, int dx = 0, int dy = 0) {
    dimensions(w, h);
    beginEdit(action == 0 ? L"裁剪 / 画布大小" : action == 1 ? L"图像大小" : L"旋转 / 翻转");
    auto apply = [&](Grid& im, bool mask) {
        if (!action) {
            im = shifted(im, dx, dy, w, h, mask ? ~0u : 0);
            return;
        }
        Grid out(w, h);
        out.each(out.area(), [&](int x, int y, P& p) {
            if (action == 1)
                p = linear(im, (x + .5) * im.w / w - .5, (y + .5) * im.h / h - .5);
            if (action == 2)
                p = im.get(y, im.h - 1 - x);
            if (action == 3)
                p = im.get(im.w - 1 - y, x);
            if (action == 4)
                p = im.get(im.w - 1 - x, y);
            if (action == 5)
                p = im.get(x, im.h - 1 - y);
        });
        im = move(out);
    };
    for (auto& l : doc.layers) {
        if (l.img.obj) {
            using A = studio::Affine;
            A matrix;
            if (!action)
                matrix = A::shift(dx, dy);
            if (action == 1)
                matrix = {double(w) / doc.w, 0, 0, double(h) / doc.h, 0, 0};
            if (action == 2)
                matrix = {0, -1, 1, 0, double(w), 0};
            if (action == 3)
                matrix = {0, 1, -1, 0, 0, double(h)};
            if (action == 4)
                matrix = {-1, 0, 0, 1, double(w), 0};
            if (action == 5)
                matrix = {1, 0, 0, -1, 0, double(h)};
            l.img = studio::reframe(l.img, matrix, w, h);
        } else
            apply(l.img, false);
        if (l.mask.w)
            apply(l.mask, true);
    }
    auto transformPoint = [&](int x, int y) -> POINT {
        switch (action) {
        case 1: return {rnd(double(x)*w/doc.w), rnd(double(y)*h/doc.h)};
        case 2: return {w-y, x};
        case 3: return {y, h-x};
        case 4: return {w-x, y};
        case 5: return {x, h-y};
        default: return {x+dx, y+dy};
        }
    };
    auto guides = [&](vector<int>& lines, bool vertical) {
        for (auto& pos : lines) {
            auto q = transformPoint(vertical ? pos : 0, vertical ? 0 : pos);
            pos = vertical != (action == 2 || action == 3) ? q.x : q.y;
        }
        int limit = vertical != (action == 2 || action == 3) ? w : h;
        lines.erase(remove_if(lines.begin(), lines.end(), [&](int v) { return v < 0 || v > limit; }), lines.end());
        sort(lines.begin(), lines.end());
        lines.erase(unique(lines.begin(), lines.end()), lines.end());
    };
    guides(doc.verticalGuides, true);
    guides(doc.horizontalGuides, false);
    if (action == 2 || action == 3)
        swap(doc.verticalGuides, doc.horizontalGuides);
    for (auto& p : doc.path) {
        auto q = transformPoint(p.x, p.y), r = transformPoint(p.x+p.dx, p.y+p.dy);
        p = {int(q.x), int(q.y), int(r.x-q.x), int(r.y-q.y)};
        for (int value : {p.x, p.y, p.dx, p.dy})
            check(abs(value) <= 65536, L"变换后路径超出范围，请先调整路径。");
    }
    doc.w = w;
    doc.h = h;
    doc.sel = {};
    commit();
}
// Only unmasked, transparent-base layers with no selection can be translated this way.
bool canTranslate() {
    return !doc.masking && !doc.layer().mask.w && !doc.sel.active() && !doc.target().base &&
           !doc.target().obj;
}
Box translatePixels(int dx, int dy) {
    doc.editable();
    check(canTranslate(), L"当前内容需使用完整变换。");
    beginEdit(L"变换");
    auto& src = doc.target();
    Grid out(src.w, src.h);
    int left = src.w, top = src.h, right = 0, bottom = 0;
    for (int k = 0; k < int(src.data.size()); ++k) {
        const P* ptr = src.read(k);
        if (!ptr)
            continue;
        struct Pin {
            Slot* s;
            explicit Pin(Slot* slot) : s(slot) { s->pinned = true; }
            ~Pin() { s->pinned = false; }
        } pin(src.data[k]->slot);
        int x0 = k % src.nx * T, y0 = k / src.nx * T;
        Box old = Box{x0, y0, T, T}.cut(src.area());
        Box next{x0 + dx, y0 + dy, old.w, old.h};
        left = min(left, min(x0, next.x));
        top = min(top, min(y0, next.y));
        right = max(right, max(old.right(), next.right()));
        bottom = max(bottom, max(old.bottom(), next.bottom()));
        invalidate(old);
        invalidate(next);
        Box z = next.cut(out.area());
        for (int y = z.y; !z.empty() && y < z.bottom(); ++y)
            for (int x = z.x; x < z.right();) {
                int len = min(T - x % T, z.right() - x);
                const P* row = ptr + Grid::off(x - dx, y - dy);
                P* dest = nullptr;
                for (int i = 0; i < len; ++i) {
                    // over(0, q) in the general transform clears RGB for zero alpha.
                    if (!a(row[i]))
                        continue;
                    if (!dest)
                        dest = out.write(out.idx(x, y)) + Grid::off(x, y);
                    dest[i] = row[i];
                }
                x += len;
            }
    }
    out.type = translatedType(src.type, dx, dy);
    src = move(out);
    commit(false);
    return Box{left, top, right - left, bottom - top}.cut(doc.area());
}
void transformPixels(double sx, double sy, double deg, double dx = 0, double dy = 0) {
    if (sx == 1 && sy == 1 && deg == 0 && dx == floor(dx) && dy == floor(dy) && canTranslate()) {
        translatePixels(int(dx), int(dy));
        return;
    }
    doc.editable();
    check(sx >= .01 && sx <= 100 && sy >= .01 && sy <= 100, L"缩放请输入 1 到 10000 之间的百分比。");
    beginEdit(L"变换");
    auto z = doc.sel.box(doc.area());
    double cx = z.x + z.w * .5, cy = z.y + z.h * .5, t = deg * PI / 180., co = cos(t), si = sin(t);
    auto apply = [&](Grid& im, bool mask) {
        Grid tmp = extract(im, doc.sel), out = doc.sel.active() ? im : Grid(im.w, im.h, mask ? ~0u : 0);
        out.each(out.area(), [&](int x, int y, P& p) {
            if (doc.sel.has(x, y))
                p = mask ? ~0u : 0;
            double u = x + .5 - cx - dx, v = y + .5 - cy - dy;
            double xx = (u * co + v * si) / sx + z.w * .5, yy = (v * co - u * si) / sy + z.h * .5;
            if (xx >= 0 && yy >= 0 && xx < z.w && yy < z.h) {
                P q = (sx == 1 && sy == 1 && deg == 0) ? tmp.get(int(xx), int(yy))
                                                       : linear(tmp, xx - .5, yy - .5);
                p = over(p, q);
            }
        });
        im = move(out);
    };
    auto recipe = doc.target().type;
    if (doc.target().obj) {
        check(!doc.sel.active(), L"智能对象只能整体变换。请先取消选区。");
        auto matrix = studio::Affine::around(sx, sy, t, cx, cy, dx, dy);
        doc.target() = studio::reframe(doc.target(), matrix, doc.w, doc.h);
    } else
        apply(doc.target(), doc.masking);
    if (recipe && !doc.sel.active() && !doc.masking && sx == 1 && sy == 1 && deg == 0 &&
        floor(dx) == dx && floor(dy) == dy)
        doc.target().type = translatedType(recipe, int(dx), int(dy));
    if (!doc.masking && doc.layer().mask.w && !doc.sel.active())
        apply(doc.layer().mask, true);
    doc.sel = {};
    commit();
}
void setExposure(int value, bool adding) {
    check(value >= -1200 && value <= 1200, L"曝光应在 −12 到 +12 EV 之间。");
    if (!adding) {
        doc.editable(true);
        check(doc.layer().adjustsExposure(), L"请选择曝光调整层。");
    }
    beginEdit(L"曝光调整");
    try {
        if (adding) {
            // Insert above the whole clipping stack to preserve its existing base.
            while (doc.cur + 1 < int(doc.layers.size()) && doc.layers[doc.cur + 1].clipped)
                doc.select(doc.cur + 1);
            doc.add(Layer(L"曝光调整", doc.w, doc.h));
        }
        doc.layer().exposure = value;
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}
void newMask() {
    doc.editable(true);
    check(!doc.layer().mask.w, L"当前图层已有蒙版。");
    beginEdit(L"添加蒙版");
    auto& m = doc.layer().mask;
    m = Grid(doc.w, doc.h, doc.sel.active() ? gray(0) : ~0u);
    if (doc.sel.active())
        m.each(doc.sel.bounds, [&](int x, int y, P& p) {
            if (doc.sel.has(x, y))
                p = ~0u;
        });
    doc.sel = {};
    doc.masking = true;
    commit();
    color(gray(0));
    bg = ~0u;
}
void mergeDown() {
    doc.editable();
    check(doc.cur > 0, L"已经是最底层。");
    check(!doc.needsStackComposite(), L"文档含剪贴或调整层。可盖印可见图层生成合成副本。");
    auto& l = doc.layer();
    auto& d = doc.layers[doc.cur - 1];
    check(!d.locked && d.visible, L"请先显示并解锁下方图层。");
    beginEdit(L"向下合并");
    Grid out(doc.w, doc.h);
    if (l.img.obj || d.img.obj) {
        Doc pair;
        pair.w = doc.w;
        pair.h = doc.h;
        pair.layers = {d, l};
        auto opt = studio::outputOf(doc);
        opt.bits = 32;
        auto src = studio::mergedSource(pair, opt, L"合并结果");
        out = studio::preview(studio::Object{src}, doc.w, doc.h);
    } else
        out.each(out.area(), [&](int x, int y, P& p) { p = l.composite(d.composite(0, x, y), x, y); });
    d.img = move(out);
    d.mask = {};
    d.opacity = 255;
    d.mode = 0;
    doc.layers.erase(doc.layers.begin() + doc.cur);
    doc.select(doc.cur - 1);
    commit();
}
// Binary selection, consistent with the existing selection and painting model.
void loadAlpha(const Grid& im, bool mask = false) {
    Selection next{{}, Grid(im.w, im.h)};
    int left = im.w, top = im.h, right = -1, bottom = -1;
    for (int k = 0; k < int(im.data.size()); ++k) {
        if (!im.data[k] && !(mask ? lum(im.base) : a(im.base)))
            continue;
        int x0 = k % im.nx * T, y0 = k / im.nx * T;
        for (int y = y0; y < min(y0 + T, im.h); ++y)
            for (int x = x0; x < min(x0 + T, im.w); ++x) {
                P c = im.get(x, y);
                if (!(mask ? lum(c) : a(c)))
                    continue;
                next.mask.put(x, y, 1);
                left = min(left, x);
                right = max(right, x);
                top = min(top, y);
                bottom = max(bottom, y);
            }
    }
    check(right >= left, L"该图层没有可选的内容，原选区已保留。");
    next.bounds = between(left, top, right, bottom);
    setSelection(move(next), L"载入非透明像素");
}
void stampVisible() {
    check(doc.layers.size() < 40, L"最多支持 40 个图层。");
    bake();
    Layer result(L"盖印可见图层", doc.w, doc.h);
    if (studio::special(doc)) {
        auto opt = studio::outputOf(doc);
        opt.bits = 32;
        result.img =
            studio::preview(studio::Object{studio::mergedSource(doc, opt, result.name)}, doc.w, doc.h);
    } else
        result.img = flat;
    beginEdit(L"盖印可见图层");
    doc.select(int(doc.layers.size()) - 1);
    doc.add(move(result));
    commit();
}
void applyLayerMask() {
    doc.editable();
    auto& l = doc.layer();
    check(!l.adjustsExposure(), L"曝光调整层的蒙版可继续编辑或移除。");
    check(l.mask.w != 0, L"当前图层没有蒙版。");
    beginEdit(L"应用图层蒙版");
    // Preserve coverage including the existing opacity, then restore full layer opacity.
    if (l.img.obj) {
        Doc d;
        d.w = doc.w;
        d.h = doc.h;
        d.layers = {l};
        d.layer().clipped = false;
        d.layer().overlay = 0; // Keep the editable style outside the baked mask.
        auto opt = studio::outputOf(doc);
        opt.bits = 32;
        l.img = studio::preview(studio::Object{studio::mergedSource(d, opt, l.name)}, doc.w, doc.h);
    } else
        l.img.each(doc.area(), [&](int x, int y, P& p) { p = alpha(p, mul(a(p), l.coverage(x, y))); });
    l.opacity = 255;
    l.mask = {};
    doc.masking = false;
    commit();
}
void inverseSelection() {
    auto s = doc.sel;
    Selection out{doc.area()};
    if (s.active()) {
        out.mask = Grid(doc.w, doc.h, 1);
        if (!s.mask.w && s.bounds.w == doc.w && s.bounds.h == doc.h) {
            setSelection({}, L"反选");
            return;
        }
        int removed = 0;
        out.mask.each(s.bounds, [&](int x, int y, P& p) {
            if (s.has(x, y)) {
                p = 0;
                ++removed;
            }
        });
        if (removed == doc.w * doc.h)
            out = {};
    }
    setSelection(move(out), L"反选");
}
enum SelectMode { REPLACE_SELECTION, EXTEND_SELECTION, SUBTRACT_SELECTION, INTERSECT_SELECTION };
SelectMode selectionGesture = REPLACE_SELECTION;
void notice(Str text);
void finishSelection(Selection next, Str label, SelectMode mode) {
    if (mode == REPLACE_SELECTION || !doc.sel.active())
        return setSelection(move(next), move(label));
    if (!next.active())
        return;
    auto v = doc.sel.bounds, w = next.bounds;
    Box area = v;
    if (mode == INTERSECT_SELECTION)
        area = v.cut(w);
    if (mode == EXTEND_SELECTION) {
        area.x = min(v.x, w.x);
        area.y = min(v.y, w.y);
        area.w = max(v.right(), w.right()) - area.x;
        area.h = max(v.bottom(), w.bottom()) - area.y;
    }
    int left = doc.w, right = -1, top = doc.h, bottom = -1;
    Selection out{{}, Grid(doc.w, doc.h)};
    out.mask.each(area, [&](int x, int y, P& p) {
        bool a = doc.sel.has(x,y), b = next.has(x,y);
        if (mode == EXTEND_SELECTION ? a || b : mode == SUBTRACT_SELECTION ? a && !b : a && b) {
            p = 1;
            left = min(left, x); top = min(top, y);
            right = max(right, x); bottom = max(bottom, y);
        }
    });
    if (right < 0) {
        notice(L"结果为空，已保留原选区。Ctrl+D 可取消选择。");
        return;
    }
    out.bounds = between(left, top, right, bottom);
    setSelection(move(out), mode == EXTEND_SELECTION ? L"添加到选区" :
                 mode == SUBTRACT_SELECTION ? L"从选区减去" : L"选区交集");
}
void ellipseSelect(Box box, SelectMode mode = REPLACE_SELECTION) {
    Selection out{box, Grid(doc.w, doc.h)};
    out.mask.each(box, [&](int x, int y, P& p) {
        double u = (x - box.x + .5) * 2 / box.w - 1, v = (y - box.y + .5) * 2 / box.h - 1;
        p = u * u + v * v <= 1;
    });
    finishSelection(move(out), L"椭圆选框", mode);
}
void lassoSelect(vector<POINT> pts, bool path = false, SelectMode mode = REPLACE_SELECTION) {
    if (pts.size() < 3)
        return finishSelection({}, L"取消选择", mode);
    int l = doc.w, t = doc.h, rr = -1, bb = -1;
    for (auto p : pts) {
        l = min(l, int(p.x));
        t = min(t, int(p.y));
        rr = max(rr, int(p.x));
        bb = max(bb, int(p.y));
    }
    auto z = between(l, t, rr, bb).cut(doc.area());
    if (z.empty()) {
        check(!path, L"路径未围出画布内区域，原选区已保留。");
        return;
    }
    Selection out{z, Grid(doc.w, doc.h)};
    pts.push_back(pts[0]);
    vector<int> hits;
    for (int y = z.y; y < z.bottom(); y++) {
        hits.clear();
        for (size_t i = 1; i < pts.size(); i++) {
            auto p = pts[i - 1], q = pts[i];
            if ((p.y > y) != (q.y > y))
                hits.push_back(rnd(p.x + double(y - p.y) * (q.x - p.x) / (q.y - p.y)));
        }
        sort(hits.begin(), hits.end());
        for (size_t i = 1; i < hits.size(); i += 2)
            for (int x = max(0, hits[i - 1]); x < min(doc.w, hits[i]); x++)
                out.mask.put(x, y, 1);
    }
    bool filled = any_of(out.mask.data.begin(), out.mask.data.end(), [](auto& b) { return bool(b); });
    check(filled || !path, L"路径未围出画布内区域，原选区已保留。");
    if (filled)
        finishSelection(move(out), path ? L"路径转选区" : L"套索", mode);
}
void flood(int x, int y, bool wand, SelectMode mode = REPLACE_SELECTION) {
    if (!wand) {
        doc.editable();
        if (!doc.sel.has(x, y))
            return;
    }
    Grid seen(doc.w, doc.h);
    auto& im = doc.target();
    P src = im.get(x, y);
    auto test = [&](int i, int j) {
        if (!doc.area().inside(i, j) || seen.get(i, j) || (!wand && !doc.sel.has(i, j)))
            return false;
        P p = im.get(i, j);
        return abs(a(p) - a(src)) <= tolerance &&
               ((!a(p) && !a(src)) ||
                max({abs(r(p) - r(src)), abs(g(p) - g(src)), abs(b(p) - b(src))}) <= tolerance);
    };
    vector<POINT> todo{{x, y}};
    int l = x, t = y, rr = x, bb = y;
    while (!todo.empty()) {
        auto q = todo.back();
        todo.pop_back();
        int i = q.x, j = q.y;
        if (!test(i, j))
            continue;
        while (test(i - 1, j))
            i--;
        l = min(l, i);
        t = min(t, j);
        bb = max(bb, j);
        bool up = false, down = false;
        while (test(i, j)) {
            seen.put(i, j, 1);
            bool u = test(i, j - 1), v = test(i, j + 1);
            if (u && !up)
                todo.push_back({i, j - 1});
            if (v && !down)
                todo.push_back({i, j + 1});
            up = u;
            down = v;
            i++;
        }
        check(todo.size() < 250000, L"选区过于复杂，请降低容差或缩小选区。");
        rr = max(i - 1, rr);
    }
    auto z = between(l, t, rr, bb);
    if (wand)
        finishSelection({z, move(seen)}, L"魔棒", mode);
    else {
        beginEdit(L"油漆桶");
        im.each(z, [&](int xx, int yy, P& p) {
            if (seen.get(xx, yy))
                p = over(p, ink(fg), opacity());
        });
        commit();
    }
}
int srcX = -1, srcY = 0, cloneX = 0, cloneY = 0;
Grid coverage;
void dab(double x, double y) {
    double rad = brush * .5;
    int left = int(floor(x - rad)), top = int(floor(y - rad));
    Box z{left, top, brush + 3, brush + 3};
    auto& original = past.back().doc.target();
    // Estimate the local color difference from paired pixels around the brush perimeter.
    int dr = 0, dg = 0, db = 0, weight = 0;
    if (tool == HEAL) {
        for (int k = 0; k < 48; ++k) {
            double angle = k * PI / 24;
            int u = rnd(x + (rad+1)*cos(angle)), v = rnd(y + (rad+1)*sin(angle));
            P src = original.get(u + cloneX, v + cloneY), dst = original.get(u, v);
            int w = min(a(src), a(dst));
            dr += w * (r(dst) - r(src));
            dg += w * (g(dst) - g(src));
            db += w * (b(dst) - b(src));
            weight += w;
        }
        if (weight) {
            dr = rnd(double(dr) / weight);
            dg = rnd(double(dg) / weight);
            db = rnd(double(db) / weight);
        }
    }
    doc.target().each(z, [&](int i, int j, P& p) {
        double d = hypot(i - x, j - y);
        if (d >= rad + .5 || !doc.sel.has(i, j))
            return;
        int op = rnd(opacity() * min(1., (rad + .5 - d) / max(1., rad * (1 - hardness * .01))));
        if (op <= int(coverage.get(i, j)))
            return;
        coverage.put(i, j, op);
        P q = original.get(i, j);
        if (tool == HEAL) {
            P src = original.get(i + cloneX, j + cloneY);
            P corrected = rgb(sat(r(src)+dr), sat(g(src)+dg), sat(b(src)+db), a(q));
            p = mix(q, corrected, mul(op, a(src)));
        } else if (tool == ERASE)
            p = doc.masking ? mix(q, gray(0), op) : alpha(q, mul(a(q), 255 - op));
        else
            p = over(q, tool == STAMP ? original.get(i + cloneX, j + cloneY) : ink(fg), op);
    });
    invalidate(z);
}
void stroke(int x, int y, int xx, int yy) {
    int n = max(1, int(ceil(hypot(xx - x, yy - y) / max(1., brush * .095))));
    for (int i = 1; i <= n; i++)
        dab(x + (xx - x) * double(i) / n, y + (yy - y) * double(i) / n);
}
void shape(int x, int y, int xx, int yy) {
    doc.editable();
    beginEdit(toolNames[tool]);
    Box z = between(x, y, xx, yy);
    int pad = lineSize + 2;
    Box bounds =
        tool == GRAD ? doc.sel.box(doc.area()) : Box{z.x - pad, z.y - pad, z.w + 2 * pad, z.h + 2 * pad};
    double dx = xx - x, dy = yy - y, len = max(1., dx * dx + dy * dy);
    doc.target().each(bounds, [&](int i, int j, P& p) {
        if (!doc.sel.has(i, j))
            return;
        double u = i - x, v = j - y, k = (u * dx + v * dy) / len;
        if (tool == GRAD) {
            if (radial)
                k = sqrt((u * u + v * v) / len);
            p = over(p, ink(mix(fg, bg, sat(rnd(k * 255)))), opacity());
            return;
        }
        double d = 0;
        if (tool == LINE) {
            k = clamp(k, 0., 1.);
            d = hypot(u - k * dx, v - k * dy) - lineSize * .5;
        } else {
            double w = z.w * .5, h = z.h * .5, tx = abs(i - z.x + .5 - w), ty = abs(j - z.y + .5 - h);
            d = tool == RECTANGLE ? max(tx - w, ty - h) : (hypot(tx / w, ty / h) - 1) * min(w, h);
            if (!solid)
                d = abs(d) - lineSize * .5;
        }
        if (d < .5)
            p = over(p, ink(fg), rnd(opacity() * min(1., .5 - d)));
    });
    commit();
}
const wchar_t* effectNames[] = {L"亮度 / 对比度", L"色相 / 饱和度", L"色阶",     L"黑白",
                                L"反相",          L"复古色调",      L"阈值",     L"模糊",
                                L"锐化",          L"查找边缘",      L"浮雕",     L"马赛克",
                                L"添加杂色",      L"色调分离",      L"色彩平衡", L"曲线 · 三点调节",
                                L"照片预设"};
struct Param {
    Str name;
    int lo, hi, value;
};
vector<Param> params;
int adjustment = 0;
int lut[3][256];
void rebuildLut() {
    int u = params[0].value, v = params.size() > 1 ? params[1].value : 0,
        w = params.size() > 2 ? params[2].value : 0;
    for (int t = 0; t < 256; t++) {
        int n = t;
        switch (adjustment) {
        case LIGHT:
            n = sat(rnd((t - 127.5) * ((101. + v) / (101. - v)) + 127.5 + u * 2.55));
            break;
        case LEVEL:
            n = sat(rnd(255 * pow(clamp((t - u) / double(max(1, v - u)), 0., 1.), 100. / w)));
            break;
        case THRESH:
            n = t >= u ? 255 : 0;
            break;
        case POSTER:
            n = rnd(rnd(t * (u - 1) / 255.) * 255. / (u - 1));
            break;
        case CURVES: {
            int c[7] = {-u, 0, u, v, w, 255, 510 - w};
            int k = t / 64;
            double x = (t - k * 64) / (k == 3 ? 63. : 64.);
            double x0 = c[k], x1 = c[k + 1], x2 = c[k + 2], x3 = c[k + 3];
            n = sat(
                rnd(x1 + .5 * x *
                             (x2 - x0 +
                              x * (2 * x0 - 5 * x1 + 4 * x2 - x3 + x * (3 * x1 - 3 * x2 + x3 - x0)))));
            break;
        }
        }
        for (int k = 0; k < 3; k++)
            lut[k][t] = adjustment == BALANCE ? sat(t + params[k].value) : n;
    }
}
P previewPixel(P p) {
    if (adjustment == PHOTO_LOOK)
        return studio::lookPixel(p, params[0].value, params[1].value);
    if (adjustment == HSL) {
        double h = 0, s, v;
        toHSV(p, h, s, v);
        return alpha(hsv(h + params[0].value, clamp(s * (1 + params[1].value / 100.), 0., 1.),
                         clamp(v + params[2].value * .01, 0., 1.)),
                     a(p));
    }
    if (adjustment == THRESH)
        return alpha(gray(lut[0][lum(p)]), a(p));
    return alpha(ink(rgb(lut[0][r(p)], lut[1][g(p)], lut[2][b(p)])), a(p));
}
constexpr int thumbW = 120, thumbH = 80;
array<P, thumbW * thumbH> lookSource{};
array<array<P, thumbW * thumbH>, 4> lookThumbs{};
void updateLookThumbs(int index) {
    const auto& group = studio::lookGroups[studio::lookPosition(index) / 4];
    for (int k = 0; k < 4; ++k)
        for (size_t p = 0; p < lookSource.size(); ++p)
            lookThumbs[k][p] = studio::lookPixel(lookSource[p], group.ids[k], 100);
}
// The original composite and the four subpixel samples per output pixel stay
// invariant as the user changes presets. Keep the working set bounded.
void cancelLookWork();
struct ViewSamples {
    struct QuadPixel { P source[4]; };
    vector<QuadPixel> pixels;
    vector<P> reduced;
    int lastLook = -1, lastAmount = -1, lastChecker = -1;
    double scale = 0;
    int x = 0, y = 0;
    Box frame{};
    bool ready = false;
    int stripX = 0, rowY = 0;
    void clear() {
        cancelLookWork();
        stripX = rowY = 0;
        vector<QuadPixel>().swap(pixels);
        vector<P>().swap(reduced);
        lastLook = -1;
        ready = false;
    }
    void prepare(Box area, double zoom, int left, int top) {
        if (scale == zoom && x == left && y == top && frame.x == area.x && frame.y == area.y &&
            frame.w == area.w && frame.h == area.h && !pixels.empty())
            return;
        clear();
        scale = zoom; x = left; y = top; frame = area;
        size_t n = size_t(area.w) * area.h;
        memory();
        if (n && n <= 1600000 && priv + n * (sizeof(QuadPixel) + sizeof(P)) < 73000000)
            try {
                pixels.resize(n);
                reduced.resize(n);
            } catch (const bad_alloc&) { clear(); }
    }
} lookSamples;
void lookScope(bool whole) {
    if (!whole) {
        doc.editable();
        check(!doc.masking, L"请选择图层的图像缩略图，或用全图副本。");
        check(!doc.target().obj || !doc.sel.active(), L"智能对象局部调色请用全图副本或蒙版。");
    }
    bool post = whole || (doc.layers.size() == 1 && !doc.needsStackComposite() &&
                           !doc.layer().mask.w && !doc.layer().mode && doc.layer().opacity == 255);
    bool wasLayer = previewActive && !gradeComposite;
    auto z = doc.sel.box(doc.area());
    // Fill the preview frame with an undistorted center crop.
    int width = max(1, min(z.w, z.h * thumbW / thumbH));
    int height = max(1, min(z.h, z.w * thumbH / thumbW));
    z = {z.x + (z.w - width) / 2, z.y + (z.h - height) / 2, width, height};
    for (int y = 0; y < thumbH; ++y)
        for (int x = 0; x < thumbW; ++x) {
            int u = z.x + (2 * x + 1) * z.w / (2 * thumbW);
            int v = z.y + (2 * y + 1) * z.h / (2 * thumbH);
            lookSource[y * thumbW + x] = !whole ? doc.target().get(u, v)
                : !wasLayer && valid[flat.idx(u, v)] ? flat.get(u, v) : doc.pix(u, v);
        }
    updateLookThumbs(params[0].value);
    lookSamples.clear();
    gradeComposite = post;
    previewWhole = whole;
    previewBefore = false;
    if (wasLayer || !post)
        invalidate(doc.area());
}
void startPreview(int id) {
    if (id != PHOTO_LOOK) {
        doc.editable();
        check(!doc.target().obj || !doc.sel.active(), L"请先取消选区。局部显影可使用智能副本和蒙版。");
    }
    adjustment = id;
    switch (id) {
    case PHOTO_LOOK:
        params = {{L"预设", 0, studio::lookCount - 1, 10}, {L"强度", 0, 100, 100}};
        lookScope(doc.masking || !doc.layer().shown() || doc.layer().locked || doc.layer().adjustsExposure() ||
                  (doc.target().obj && doc.sel.active()) ||
                  (doc.layers.size() > 1 && !doc.target().obj && doc.layers.size() < 40));
        break;
    case LIGHT:
        params = {{L"亮度", -100, 100, 0}, {L"对比度", -100, 100, 0}};
        break;
    case LEVEL:
        params = {{L"黑场", 0, 254, 0}, {L"白场", 1, 255, 255}, {L"中间调 × 100", 10, 400, 100}};
        break;
    case BALANCE:
        params = {{L"青色    /    红色", -100, 100, 0},
                  {L"洋红    /    绿色", -100, 100, 0},
                  {L"黄色    /    蓝色", -100, 100, 0}};
        break;
    case HSL:
        params = {{L"色相", -180, 180, 0}, {L"饱和度", -100, 100, 0}, {L"明度", -100, 100, 0}};
        break;
    case CURVES:
        params = {{L"阴影    /    输入 64", 0, 255, 64},
                  {L"中间调  /  输入 128", 0, 255, 128},
                  {L"高光    /    输入 192", 0, 255, 192}};
        break;
    case THRESH:
        params = {{L"阈值", 0, 255, 128}};
        break;
    case POSTER:
        params = {{L"色阶数", 2, 64, 6}};
        break;
    }
    previewActive = true;
    previewBefore = false;
    rebuildLut();
    if (!gradeComposite)
        invalidate(doc.area());
}
void endPreview(bool apply, bool duplicate = false) {
    bool photo = adjustment == PHOTO_LOOK;
    if (photo && params[1].value == 0)
        apply = false;
    Str name = effectNames[adjustment];
    if (photo)
        name = Str(studio::photoLooks[params[0].value].name) + L" " + to_wstring(params[1].value) + L"%";
    if (previewWhole && apply) {
        check(doc.layers.size() < 40, L"全图副本需要一个空余图层位置。");
        lookSamples.clear();
        bake();
        Layer result(name + L" · 全图", doc.w, doc.h);
        result.img = flat;
        result.img.each(doc.sel.box(doc.area()), [](int x, int y, P& p) {
            if (doc.sel.has(x, y))
                p = previewPixel(p);
        });
        beginEdit(name);
        try {
            doc.select(int(doc.layers.size()) - 1);
            doc.add(move(result));
            // Avoid double compositing transparent areas. Keep every original in the stack.
            for (int i = 0; i < doc.cur; ++i)
                doc.layers[i].visible = false;
            commit();
            previewActive = previewWhole = gradeComposite = false;
        } catch (...) {
            rollback();
            throw;
        }
        return;
    }
    if (photo && apply && doc.target().type) {
        check(doc.layers.size() < 40, L"保留可编辑文字需要一个空余图层位置。");
        duplicate = true;
    }
    if (apply && duplicate)
        check(doc.layers.size() < 40, L"图层已满。仍可按 Enter 应用到原图层。");
    lookSamples.clear();
    if (!gradeComposite)
        invalidate(doc.area());
    previewActive = previewWhole = gradeComposite = previewBefore = false;
    if (apply) {
        beginEdit(name);
        if (duplicate) {
            // Replace the source in the visible stack to avoid blending translucent pixels twice.
            auto copy = doc.layer();
            bool mask = doc.masking;
            copy.name = copy.name.substr(0, 90) + L" · " + name;
            doc.layer().visible = false;
            doc.add(move(copy));
            doc.masking = mask;
        }
        if (doc.target().obj) {
            auto o = *doc.target().obj;
            check(o.adjustments.size() < 32, L"智能调整已满，最多 32 个。");
            o.adjustments.push_back({adjustment, params[0].value,
                                     params.size() > 1 ? params[1].value : 0,
                                     params.size() > 2 ? params[2].value : 0});
            doc.target() = studio::preview(move(o), doc.w, doc.h);
        } else
            doc.target().each(doc.sel.box(doc.area()), [](int x, int y, P& p) {
                if (doc.sel.has(x, y))
                    p = previewPixel(p);
            });
        commit();
    }
}
void effect(int id, int u = 0, int v = 0, int w = 0) {
    doc.editable();
    if (doc.target().obj && (id == NEG || id == GREY || id == SEPIA)) {
        check(!doc.sel.active(), L"请先取消选区。局部调整可使用智能副本和蒙版。");
        auto o = *doc.target().obj;
        check(o.adjustments.size() < 32, L"智能调整已满，最多 32 个。");
        o.adjustments.push_back({id});
        studio::replaceObject(move(o), effectNames[id]);
        return;
    }
    check(!doc.target().obj, L"请先创建像素副本，保留智能对象。");
    beginEdit(effectNames[id]);
    auto& im = doc.target();
    Grid old = im;
    auto box = doc.sel.box(doc.area());
    auto get = [&](int x, int y) { return old.get(clamp(x, 0, doc.w - 1), clamp(y, 0, doc.h - 1)); };
    unsigned seed = 732;
    if (id == BLUR) {
        int radius = clamp(u, 1, 60);
        struct Sum {
            int red, green, blue, aa;
            void add(P p, int sign) {
                int weight = sign * a(p);
                red += r(p) * weight;
                green += g(p) * weight;
                blue += b(p) * weight;
                aa += weight;
            }
        };
        for (int pass = 0; pass < 2; pass++) {
            // In pass two, preserve unselected pixels from the source, not the horizontal
            // halo. For a full image there is no need to read back the destination at all.
            Grid result = doc.sel.active() ? im : Grid(im.w, im.h, im.base);
            Box work = pass ? box : Box{box.x, box.y - radius, box.w, box.h + 2 * radius};
            work = work.cut(doc.area());
            // Grid::each is tile-major. Restart at tile boundaries and at the selection edge.
            Sum sums[T];
            result.each(work, [&](int x, int y, P& p) {
                int u = pass ? y : x;
                auto& c = sums[(pass ? x : y) % T];
                auto fetch = [&](int j) { return pass ? get(x, j) : get(j, y); };
                if (u % T == 0 || u == (pass ? work.y : work.x)) {
                    c = {};
                    for (int j = u - radius; j <= u + radius; ++j)
                        c.add(fetch(j), 1);
                } else {
                    c.add(fetch(u - radius - 1), -1);
                    c.add(fetch(u + radius), 1);
                }
                if (!pass || doc.sel.has(x, y))
                    p = c.aa ? rgb(c.red / c.aa, c.green / c.aa, c.blue / c.aa, c.aa / (radius * 2 + 1))
                             : 0;
            });
            old = move(result);
        }
        im = move(old);
        commit();
        return;
    }
    im.each(box, [&](int x, int y, P& p) {
        if (!doc.sel.has(x, y))
            return;
        int al = a(p), l = lum(p);
        P q = p;
        if (id == HSL) {
            double h = 0, s, val;
            toHSV(p, h, s, val);
            q = hsv(h + u, clamp(s * (1 + v / 100.), 0., 1.), clamp(val + w * .01, 0., 1.));
        } else if (id == GREY)
            q = gray(l);
        else if (id == NEG)
            q = ~p;
        else if (id == SEPIA)
            q = rgb(sat(rnd(1.17 * l + 12)), sat(rnd(1.02 * l)), sat(rnd(.79 * l)));
        else if (id == THRESH)
            q = gray(l >= u ? 255 : 0);
        else if (id == MOSAIC) {
            q = get(x / u * u + u / 2, y / u * u + u / 2);
            al = a(q);
        } else {
            int noise = 0;
            if (id == NOISE) {
                seed = 1664525 * seed + 1013904223;
                noise = int((seed >> 8) % (u * 2 + 1)) - u;
            }
            auto channel = [&](int shift) {
                auto val = [&](int i, int j) { return int((get(i, j) >> shift) & 255); };
                int t = (p >> shift) & 255;
                switch (id) {
                case LIGHT:
                    return sat(rnd((t - 127.5) * ((101. + v) / (101. - v)) + 127.5 + u * 2.55));
                case LEVEL:
                    return sat(rnd(255 * pow(clamp((t - u) / double(v - u), 0., 1.), 100. / w)));
                case POSTER:
                    return rnd(rnd(t * (u - 1) / 255.) * 255. / (u - 1));
                case NOISE:
                    return sat(t + noise);
                case EMBOSS:
                    return sat(128 + t - val(x - 1, y - 1));
                default: {
                    int k = t * 4 - val(x - 1, y) - val(x + 1, y) - val(x, y - 1) - val(x, y + 1);
                    return sat(id == EDGE ? abs(k) : t + k * u / 100);
                }
                }
            };
            q = rgb(channel(16), channel(8), channel(0));
        }
        p = alpha(ink(q), al);
    });
    commit();
}

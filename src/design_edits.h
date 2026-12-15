#pragma once
void assignGroup(const Str& name) {
    check(!name.empty() && name.size() <= 120, L"组名需要 1 至 120 个字符。");
    for (int i = 0; i < int(doc.layers.size()); ++i) {
        auto& l = doc.layers[i];
        check(doc.selected(i) || l.group != name, L"这个组名已被其他图层使用，请换一个名字。");
        check(!doc.selected(i) || !l.groupHidden, L"请先显示原组。");
    }
    beginEdit(L"编组");
    try {
        for (int i = 0; i < int(doc.layers.size()); ++i)
            if (doc.selected(i))
                doc.layers[i].group = name;
        commit(false);
    } catch (...) {
        rollback();
        throw;
    }
}
void groupCommand(int id) {
    Str name = doc.layer().group;
    check(!name.empty(), L"当前图层不在组内。");
    if (id == SELECT_GROUP) {
        doc.select(doc.cur);
        for (int i = 0; i < int(doc.layers.size()); ++i)
            if (doc.layers[i].group == name)
                doc.layerSelection |= 1ull << i;
        return;
    }
    bool hide = !doc.layer().groupHidden;
    beginEdit(id == SHOW_GROUP ? L"切换组显示" : L"取消编组");
    for (auto& layer : doc.layers)
        if (layer.group == name) {
            if (id == BREAK_GROUP)
                layer.group.clear();
            layer.groupHidden = id == SHOW_GROUP && hide;
        }
    commit();
}
void setOverlay(P color) {
    doc.editable();
    check(!doc.masking && !doc.layer().adjustsExposure(), L"请选择图像或文字缩略图。");
    beginEdit(L"图层样式 · 颜色叠加");
    doc.layer().overlay = a(color) ? color : 0;
    commit();
}
// Invert the unit square -> quadrilateral homography once. Pixel centers are
// sampled in premultiplied alpha, and the original layer remains in the stack.
using Quad = array<POINT, 4>;
void perspectiveCopy(const Quad& q) {
    doc.editable();
    check(!doc.sel.active() && !doc.masking, L"请先取消选区并退出蒙版编辑。");
    check(!doc.layer().clipped &&
              (doc.cur + 1 == int(doc.layers.size()) || !doc.layers[doc.cur + 1].clipped),
          L"请先解除当前图层与相邻图层的剪贴关系。");
    check(doc.layers.size() < 40, L"需要一个空余图层位置。");
    auto edge = [&](int i, int j) { return POINT{q[i].x - q[j].x, q[i].y - q[j].y}; };
    auto cross = [](POINT a, POINT b) { return double(a.x) * b.y - double(b.x) * a.y; };
    for (int i = 0; i < 4; ++i)
        check(cross(edge((i + 1) % 4, i), edge((i + 2) % 4, i)) >= 1,
              L"从左上开始顺时针输入四个角，四边形应为凸形且不能交叉。");
    auto a = edge(1, 2), b = edge(3, 2);
    POINT delta{q[0].x - q[1].x + q[2].x - q[3].x, q[0].y - q[1].y + q[2].y - q[3].y};
    double den = cross(a, b), g = cross(delta, b) / den, h = cross(a, delta) / den;
    double A = q[1].x * (1 + g) - q[0].x, B = q[3].x * (1 + h) - q[0].x, C = q[0].x;
    double D = q[1].y * (1 + g) - q[0].y, E = q[3].y * (1 + h) - q[0].y, F = q[0].y;
    double ia = E - F * h, ib = C * h - B, ic = B * F - C * E;
    double id = F * g - D, ie = A - C * g, iff = C * D - A * F;
    double ig = D * h - E * g, ih = B * g - A * h, ii = A * E - B * D;
    auto warp = [&](const Grid& src, bool mask) {
        Grid out(doc.w, doc.h, mask ? gray(0) : 0);
        out.each(out.area(), [&](int x, int y, P& p) {
            double X = x + .5, Y = y + .5, w = ig * X + ih * Y + ii;
            if (abs(w) < 1e-10)
                return;
            double u = (ia * X + ib * Y + ic) / w, v = (id * X + ie * Y + iff) / w;
            if (u >= 0 && v >= 0 && u < 1 && v < 1)
                p = linear(src, u * doc.w - .5, v * doc.h - .5);
        });
        return out;
    };
    auto result = doc.layer();
    result.name = result.name.substr(0, 110) + L" · 透视";
    result.img = warp(result.img, false);
    if (result.mask.w)
        result.mask = warp(result.mask, true);
    beginEdit(L"四角透视副本");
    try {
        doc.layer().visible = false;
        doc.add(move(result));
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}
void perspectiveDialog() {
    Quad q{{{0, 0}, {doc.w, 0}, {doc.w, doc.h}, {0, doc.h}}};
    vector<Field> fields;
    const wchar_t* labels[] = {L"左上", L"右上", L"右下", L"左下"};
    for (int i = 0; i < 4; ++i) {
        fields.push_back({Str(labels[i]) + L" X", num(q[i].x)});
        fields.push_back({Str(labels[i]) + L" Y", num(q[i].y)});
    }
    if (!form(L"四角透视 · 8 位副本", fields, L"以画布四角为源。原层隐藏保留，画布外部分裁掉。"))
        return;
    for (int i = 0; i < 4; ++i)
        q[i] = {number(fields[2 * i].value, -32768, 32768),
                number(fields[2 * i + 1].value, -32768, 32768)};
    perspectiveCopy(q);
}

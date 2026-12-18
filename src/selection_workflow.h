#pragma once
void selectColorRange(P target, int tolerance) {
    bake();
    Selection next{{}, Grid(doc.w, doc.h)};
    int left = doc.w, top = doc.h, right = -1, bottom = -1;
    vector<P> row(doc.w);
    const int distance = tolerance * tolerance;
    for (int y = 0; y < doc.h; ++y) {
        flat.row(y, row.data());
        for (int x = 0; x < doc.w; ++x) {
            auto pixel = row[x];
            int red = r(pixel) - r(target), green = g(pixel) - g(target), blue = b(pixel) - b(target);
            if (!a(pixel) || red * red + green * green + blue * blue > distance)
                continue;
            next.mask.put(x, y, 1);
            left = min(left, x);
            right = max(right, x);
            top = min(top, y);
            bottom = max(bottom, y);
        }
    }
    check(right >= left, L"找不到匹配颜色，原选区已保留。");
    next.bounds = between(left, top, right, bottom);
    setSelection(move(next), L"颜色范围");
}
// Sum the selected pixels in a square with zero coverage outside the canvas.
template <class Visit> void visitSelectionNeighborhood(int radius, Visit visit) {
    check(doc.sel.active(), L"请先建立选区。");
    check(radius >= 1 && radius <= 60, L"请输入 1 至 60 像素。");
    auto bounds = doc.sel.bounds;
    auto area = Box{bounds.x - radius, bounds.y - radius, bounds.w + 2 * radius,
                    bounds.h + 2 * radius}.cut(doc.area());
    // Horizontal counts fit in a byte. Keep only the active window of rows.
    int n = radius * 2 + 1;
    vector<unsigned char> ring(size_t(area.w) * n);
    vector<int> sums(area.w);
    auto append = [&](int y) {
        auto row = ring.data() + size_t((y + n) % n) * area.w;
        int count = 0;
        const bool valid = y >= bounds.y && y < bounds.bottom();
        if (valid)
            for (int x = area.x - radius; x <= area.x + radius; ++x)
                count += doc.sel.has(x, y);
        for (int k = 0; k < area.w; ++k) {
            sums[k] += count - row[k];
            row[k] = static_cast<unsigned char>(count);
            if (valid)
                count += int(doc.sel.has(area.x + k + radius + 1, y)) -
                         int(doc.sel.has(area.x + k - radius, y));
        }
    };
    for (int y = area.y - radius; y < area.y + radius; ++y)
        append(y);
    for (int y = area.y; y < area.bottom(); ++y) {
        append(y + radius);
        for (int x = 0; x < area.w; ++x)
            visit(area.x + x, y, sums[x]);
    }
}
void refineSelection(int radius, bool contract) {
    Selection next{{}, Grid(doc.w, doc.h)};
    int left = doc.w, top = doc.h, right = -1, bottom = -1;
    int diameter = radius * 2 + 1;
    int minimum = contract ? diameter * diameter : 1;
    visitSelectionNeighborhood(radius, [&](int x, int y, int selected) {
        if (selected < minimum)
            return;
        next.mask.put(x, y, 1);
        left = min(left, x);
        top = min(top, y);
        right = max(right, x);
        bottom = max(bottom, y);
    });
    check(right >= left, L"收缩后选区为空。已保留原选区，请减小收缩像素数。");
    next.bounds = between(left, top, right, bottom);
    setSelection(move(next), contract ? L"收缩选区" : L"扩张选区");
}
// Only sample the transition band. Nearby pixels with a similar RGBA value
// vote for membership, so a strand across a high-contrast edge stays sharp.
int edgeCoverage(int x, int y, int radius, int selected, int total) {
    if (!selected || selected == total)
        return selected ? 255 : 0;
    const auto& image = doc.layer().img;
    auto center = image.get(x,y);
    double inside = 0, weights = 0;
    int step = max(1, (radius + 2) / 3);
    for (int dy = -(radius / step)*step; dy <= radius; dy += step)
        for (int dx = -(radius / step)*step; dx <= radius; dx += step) {
            int u = x + dx, v = y + dy;
            if (!doc.area().inside(u,v))
                continue;
            auto p = image.get(u,v);
            int dr = r(p)-r(center), dg = g(p)-g(center), db = b(p)-b(center), da = a(p)-a(center);
            double weight = 1. / (1. + (dr*dr + dg*dg + db*db + da*da) / 2400.);
            weight *= weight;
            weights += weight;
            if (doc.sel.has(u,v))
                inside += weight;
        }
    return rnd(255 * inside / weights);
}
void featherSelectionToMask(int radius, bool edges = false) {
    doc.editable(true);
    check(!doc.layer().mask.w, L"请选择没有蒙版的图层。");
    if (edges)
        check(!doc.layer().adjustsExposure() && radius <= 12, L"边缘优化需要图像图层，半径 1 至 12 像素。");
    Grid mask(doc.w, doc.h, gray(0));
    const int diameter = radius * 2 + 1;
    const int windowSize = diameter * diameter;
    visitSelectionNeighborhood(radius, [&](int x, int y, int selected) {
        int value = edges ? edgeCoverage(x, y, radius, selected, windowSize)
                          : (selected * 255 + windowSize / 2) / windowSize;
        if (value)
            mask.put(x, y, gray(value));
    });
    beginEdit(edges ? L"边缘优化为蒙版" : L"选区羽化为蒙版");
    doc.layer().mask = move(mask);
    doc.masking = true;
    doc.sel = {};
    try {
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}

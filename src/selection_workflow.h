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
    doc.sel = move(next);
}
// Sum the selected pixels in a square with zero coverage outside the canvas.
template <class Visit> void visitSelectionNeighborhood(int radius, Visit visit) {
    check(doc.sel.active(), L"请先建立选区。");
    check(radius >= 1 && radius <= 60, L"请输入 1 至 60 像素。");
    auto bounds = doc.sel.bounds;
    auto area = Box{bounds.x - radius, bounds.y - radius, bounds.w + 2 * radius,
                    bounds.h + 2 * radius}.cut(doc.area());
    // Store horizontal sums in tiled memory before the vertical pass.
    Grid horizontal(area.w, bounds.h);
    for (int y = bounds.y; y < bounds.bottom(); ++y) {
        int sum = 0;
        auto selected = [&](int x) { return int(doc.sel.has(x, y)); };
        for (int x = area.x - radius; x <= area.x + radius; ++x)
            sum += selected(x);
        for (int x = area.x; x < area.right(); ++x) {
            if (sum)
                horizontal.put(x - area.x, y - bounds.y, P(sum));
            sum += selected(x + radius + 1) - selected(x - radius);
        }
    }
    vector<int> sums(area.w);
    vector<P> row(area.w);
    auto addRow = [&](int y, int sign) {
        if (y < bounds.y || y >= bounds.bottom())
            return;
        horizontal.row(y - bounds.y, row.data());
        for (int x = 0; x < area.w; ++x)
            sums[x] += int(row[x]) * sign;
    };
    for (int y = area.y - radius; y <= area.y + radius; ++y)
        addRow(y, 1);
    for (int y = area.y; y < area.bottom(); ++y) {
        for (int x = 0; x < area.w; ++x)
            visit(area.x + x, y, sums[x]);
        addRow(y + radius + 1, 1);
        addRow(y - radius, -1);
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
    doc.sel = move(next);
}
void featherSelectionToMask(int radius) {
    doc.editable(true);
    check(!doc.layer().mask.w, L"请选择没有蒙版的图层。");
    Grid mask(doc.w, doc.h, gray(0));
    const int diameter = radius * 2 + 1;
    const int windowSize = diameter * diameter;
    visitSelectionNeighborhood(radius, [&](int x, int y, int selected) {
        int value = (selected * 255 + windowSize / 2) / windowSize;
        if (value)
            mask.put(x, y, gray(value));
    });
    beginEdit(L"选区羽化为蒙版");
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

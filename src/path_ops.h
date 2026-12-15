#pragma once
// One editable cubic contour per document. Drag sets the two symmetric tangents.
int penIndex = -1;
bool movingNode = false;
void startNode(int x, int y, bool moveNode) {
    int index = int(doc.path.size());
    if (moveNode) {
        double nearest = 10 * dpi;
        for (int k = 0; k < int(doc.path.size()); ++k) {
            auto& p = doc.path[k];
            double distance = hypot(double(x - p.x), double(y - p.y)) * zoom;
            if (distance <= nearest) {
                nearest = distance;
                index = k;
            }
        }
        check(index < int(doc.path.size()), L"请在锚点上按住 Ctrl 拖动。");
    } else
        check(index < 256, L"工作路径最多 256 个锚点。");
    beginEdit(moveNode ? L"移动锚点" : L"添加锚点");
    if (!moveNode)
        doc.path.push_back({x, y});
    movingNode = moveNode;
    penIndex = index;
}
void dragNode(int x, int y) {
    auto& p = doc.path.at(penIndex);
    if (movingNode) {
        p.x = x;
        p.y = y;
    } else {
        p.dx = x - p.x;
        p.dy = y - p.y;
    }
}
vector<POINT> contour() {
    vector<POINT> result;
    for (size_t k = 0; k < doc.path.size(); ++k) {
        const auto& p = doc.path[k];
        const auto& q = doc.path[(k + 1) % doc.path.size()];
        int steps = p.dx || p.dy || q.dx || q.dy ? 48 : 1;
        for (int i = 0; i < steps; ++i) {
            double t = double(i) / steps, s = 1 - t;
            auto cubic = [&](int x, int u, int y, int v) {
                return rnd(s * s * s * x + 3 * s * s * t * (x + u) + 3 * s * t * t * (y - v) +
                           t * t * t * y);
            };
            result.push_back({cubic(p.x, p.dx, q.x, q.dx), cubic(p.y, p.dy, q.y, q.dy)});
        }
    }
    return result;
}
void selectContour() {
    check(doc.path.size() >= 3, L"请先用钢笔添加至少三个锚点。");
    auto previous = doc.sel;
    doc.sel = {};
    try {
        lassoSelect(contour());
        check(doc.sel.active() && any_of(doc.sel.mask.data.begin(), doc.sel.mask.data.end(),
                                         [](const auto& block) { return bool(block); }),
              L"路径未围出画布内区域，原选区已保留。");
    } catch (...) {
        doc.sel = move(previous);
        throw;
    }
}
void drawContour() {
    if (tool != PEN_TOOL || doc.path.empty())
        return;
    auto pts = contour();
    auto pen = CreatePen(PS_SOLID, max(1, S(2)), RGB(34, 161, 255));
    auto old = SelectObject(dc, pen);
    auto brush = SelectObject(dc, GetStockObject(WHITE_BRUSH));
    for (size_t i = 0; i <= pts.size(); ++i) {
        auto p = pts[i % pts.size()];
        if (i)
            LineTo(dc, sx(p.x), sy(p.y) - topY);
        else
            MoveToEx(dc, sx(p.x), sy(p.y) - topY, nullptr);
    }
    for (auto p : doc.path) {
        int x = sx(p.x), y = sy(p.y) - topY, d = S(4);
        if (p.dx || p.dy) {
            MoveToEx(dc, sx(p.x - p.dx), sy(p.y - p.dy) - topY, nullptr);
            LineTo(dc, sx(p.x + p.dx), sy(p.y + p.dy) - topY);
            for (int sign : {-1, 1}) {
                int u = sx(p.x + sign * p.dx), v = sy(p.y + sign * p.dy) - topY;
                Ellipse(dc, u - d, v - d, u + d, v + d);
            }
        }
        Rectangle(dc, x - d, y - d, x + d + 1, y + d + 1);
    }
    SelectObject(dc, brush);
    SelectObject(dc, old);
    DeleteObject(pen);
}

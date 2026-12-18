#pragma once
using Quad = array<POINT, 4>;
enum { QUAD_NUM = 1150, QUAD_RESET, QUAD_APPLY, QUAD_CANCEL, QUAD_DRAG };
Quad canvasCorners() {
    return {{{0, 0}, {doc.w, 0}, {doc.w, doc.h}, {0, doc.h}}};
}
// Share the inverse homography and premultiplied sampling between preview and commit.
struct Projection {
    double ia, ib, ic, id, ie, iff, ig, ih, ii;
    bool set(const Quad& q) {
        auto edge = [&](int i, int j) { return POINT{q[i].x - q[j].x, q[i].y - q[j].y}; };
        auto cross = [](POINT a, POINT b) { return double(a.x) * b.y - double(b.x) * a.y; };
        for (int i = 0; i < 4; ++i)
            if (cross(edge((i + 1) % 4, i), edge((i + 2) % 4, i)) < 1)
                return false;
        auto a = edge(1, 2), b = edge(3, 2);
        POINT delta{q[0].x - q[1].x + q[2].x - q[3].x, q[0].y - q[1].y + q[2].y - q[3].y};
        double den = cross(a, b), g = cross(delta, b) / den, h = cross(a, delta) / den;
        double A = q[1].x * (1 + g) - q[0].x, B = q[3].x * (1 + h) - q[0].x, C = q[0].x;
        double D = q[1].y * (1 + g) - q[0].y, E = q[3].y * (1 + h) - q[0].y, F = q[0].y;
        ia = E - F * h; ib = C * h - B; ic = B * F - C * E;
        id = F * g - D; ie = A - C * g; iff = C * D - A * F;
        ig = D * h - E * g; ih = B * g - A * h; ii = A * E - B * D;
        return true;
    }
    P at(const Grid& src, int x, int y, P outside = 0) const {
        double X = x + .5, Y = y + .5, w = ig * X + ih * Y + ii;
        if (abs(w) < 1e-10)
            return outside;
        double u = (ia * X + ib * Y + ic) / w, v = (id * X + ie * Y + iff) / w;
        return u >= 0 && v >= 0 && u < 1 && v < 1
                   ? linear(src, u * doc.w - .5, v * doc.h - .5) : outside;
    }
};
struct PerspectiveMode {
    bool active = false;
    int corner = -1;
    Quad points{}, previous{};
    Projection projection{};
    bool update(Quad q) {
        if (!projection.set(q))
            return false;
        points = q;
        refresh();
        return true;
    }
    int handle() const {
        for (int k = 0; k < 4; ++k)
            if (abs(px - sx(points[k].x)) <= S(11) && abs(py - sy(points[k].y)) <= S(11))
                return k;
        return -1;
    }
    P pixel(int x, int y, bool stack, const float* gains) const {
        auto read = [&](const Layer& layer) -> pair<P, int> {
            if (&layer != &doc.layer())
                return {layer.img.get(x, y), layer.coverage(x, y)};
            return {projection.at(layer.img, x, y),
                    layer.mask.w ? mul(layer.opacity, lum(projection.at(layer.mask, x, y))) : layer.opacity};
        };
        if (stack)
            return doc.stackPixel(read, gains);
        P p = 0;
        for (const auto& layer : doc.layers)
            if (layer.visible && layer.opacity) {
                auto pair = read(layer);
                p = over(p, pair.first, pair.second, layer.mode);
            }
        return p;
    }
    void draw() const {
        auto v = dev(view);
        if (v.bottom() <= topY || v.y >= bottomY)
            return;
        int save = SaveDC(dc);
        IntersectClipRect(dc, v.x, v.y - topY, v.right(), v.bottom() - topY);
        POINT path[5]{};
        for (int i = 0; i < 4; ++i)
            path[i] = {sx(points[i].x), sy(points[i].y) - topY};
        path[4] = path[0];
        for (int i = 0; i < 2; ++i) {
            auto pen = CreatePen(PS_SOLID, max(1, S(i ? 1 : 3)), ref(i ? ACC : 0xff12251a));
            auto old = SelectObject(dc, pen);
            Polyline(dc, path, 5);
            SelectObject(dc, old);
            DeleteObject(pen);
        }
        for (int i = 0; i < 4; ++i) {
            int x = path[i].x, y = path[i].y + topY;
            rawRect(x - S(7), y - S(7), S(14), S(14), 0xff142519);
            rawRect(x - S(5), y - S(5), S(10), S(10), i == corner ? ACC : ~0u);
        }
        RestoreDC(dc, save);
    }
} perspective;

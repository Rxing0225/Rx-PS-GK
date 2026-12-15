#pragma once
#include "color_engine.h"
#include "tone.h"
namespace studio {
// Source values are straight, native RGB/CMYK with normalized ink and a separate alpha.
// 128*25*20 fits in a 64 KiB block. The same LRU and scratch budget cover all sources.
struct Source {
    static constexpr int sx = 128, sy = 25;
    int w, h, cols, bits;
    bool raw = false, opaque = true;
    Str label;
    Profile profile;
    vector<shared_ptr<Block>> tiles;
    Source(int x, int y, int depth, Profile p, Str text)
        : w(x), h(y), cols((x + sx - 1) / sx), bits(depth), label(move(text)), profile(move(p)) {
        dimensions(w, h);
        tiles.resize(cols * ((h + sy - 1) / sy));
    }
    void append(int y, const Sample* row) {
        if (opaque)
            opaque = all_of(row, row + w, [](const Sample& s) { return s.alpha == 1; });
        for (int x = 0; x < w; x += sx) {
            auto& block = tiles[y / sy * cols + x / sx];
            if (!block)
                block = make_shared<Block>();
            auto d = reinterpret_cast<BYTE*>(block->access(true)) + (y % sy) * sx * sizeof(Sample);
            memcpy(d, row + x, min(sx, w - x) * sizeof(Sample));
        }
    }
    void row(int x, int y, Sample* out, int n) const {
        while (n > 0) {
            int len = min(n, sx - x % sx);
            auto& block = tiles[y / sy * cols + x / sx];
            auto p = reinterpret_cast<const BYTE*>(block->access()) +
                     ((y % sy) * sx + x % sx) * sizeof(Sample);
            memcpy(out, p, len * sizeof(Sample));
            x += len;
            out += len;
            n -= len;
        }
    }
    Sample at(int x, int y) const {
        Sample v;
        row(x, y, &v, 1);
        return v;
    }
    Sample interpolate(double x, double y) const {
        if (x < 0 || y < 0 || x >= w || y >= h)
            return {};
        x = max(0., x - .5);
        y = max(0., y - .5);
        int x0 = int(x), y0 = int(y), x1 = min(w - 1, x0 + 1), y1 = min(h - 1, y0 + 1);
        if (x == x0 && y == y0)
            return at(x0, y0);
        float u = float(x - x0), v = float(y - y0);
        float weights[] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
        Sample pixels[] = {at(x0, y0), at(x1, y0), at(x0, y1), at(x1, y1)}, out;
        for (int i = 0; i < 4; i++) {
            float a = pixels[i].alpha * weights[i];
            out.alpha += a;
            for (int c = 0; c < 4; c++)
                out.c[c] += a * pixels[i].c[c];
        }
        if (out.alpha > 0)
            for (auto& c : out.c)
                c /= out.alpha;
        out.alpha = clamp01(out.alpha);
        return out;
    }
};
struct Affine {
    // Source edge coordinates -> canvas edge coordinates.
    double a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;
    Affine after(const Affine& s) const {
        return {a * s.a + b * s.c, a * s.b + b * s.d,     c * s.a + d * s.c,
                c * s.b + d * s.d, a * s.x + b * s.y + x, c * s.x + d * s.y + y};
    }
    Affine inverse() const {
        for (double v : {a, b, c, d, x, y})
            check(isfinite(v) && abs(v) <= 1e9, L"变换超出有效范围。");
        double k = a * d - b * c;
        check(abs(k) > 1e-12, L"对象缩放比例过小。");
        return {d / k, -b / k, -c / k, a / k, (b * y - d * x) / k, (c * x - a * y) / k};
    }
    static Affine shift(double u, double v) { return {1, 0, 0, 1, u, v}; }
    static Affine around(double sx, double sy, double rad, double cx, double cy, double dx, double dy) {
        double co = cos(rad), si = sin(rad);
        return shift(cx + dx, cy + dy)
            .after(Affine{sx * co, -sy * si, sx * si, sy * co}.after(shift(-cx, -cy)));
    }
};
struct Grade {
    int ev = 0, temp = 0, tint = 0, saturation = 0, contrast = 0;
    int ink[4]{};
    bool active() const { return ev || temp || tint || saturation || contrast; }
    void validate() const {
        check(ev >= -1200 && ev <= 1200, L"曝光范围为 -12 至 +12 EV。");
        for (int n : {temp, tint, saturation, contrast, ink[0], ink[1], ink[2], ink[3]})
            check(n >= -100 && n <= 100, L"调色参数超出范围。");
    }
};
struct Object {
    shared_ptr<const Source> source;
    Affine matrix;
    Grade grade;
    Profile assigned;
    vector<Tone> adjustments;
    Profile input() const { return assigned ? assigned : source->profile; }
};
struct Render {
    const Object& obj;
    const Source& s;
    Affine inv;
    Convert first, last, finish;
    bool inks;
    float gain[3];
    Render(const Object& o, const Output& out)
        : obj(o), s(*o.source), inv(o.matrix.inverse()), inks(o.input()->cmyk) {
        const auto& g = o.grade;
        g.validate();
        auto target = o.adjustments.empty() ? out.space : srgb();
        for (auto& op : o.adjustments)
            op.validate();
        if (!o.adjustments.empty())
            finish.init(srgb(), out.space, out.intent, out.bpc);
        if (g.active()) {
            first.init(o.input(), linearRGB(), out.intent, out.bpc);
            last.init(linearRGB(), target, out.intent, out.bpc);
        } else
            first.init(o.input(), target, out.intent, out.bpc);
        gain[0] = exp2f((g.ev + g.temp) * .01f);
        gain[1] = exp2f((g.ev - g.tint) * .01f);
        gain[2] = exp2f((g.ev - g.temp) * .01f);
    }
    void row(int y, Sample* p, int w) {
        if (inv.a == 1 && inv.b == 0 && inv.c == 0 && inv.d == 1 && inv.x == floor(inv.x) &&
            inv.y == floor(inv.y)) {
            int left = clamp(-int(inv.x), 0, w), end = clamp(s.w - int(inv.x), 0, w), v = y + int(inv.y);
            if (v < 0 || v >= s.h || end <= left)
                fill_n(p, w, Sample{});
            else {
                fill_n(p, left, Sample{});
                s.row(left + int(inv.x), v, p + left, end - left);
                fill_n(p + end, w - end, Sample{});
            }
        } else {
            for (int i = 0; i < w; i++)
                p[i] = s.interpolate(inv.a * (i + .5) + inv.b * (y + .5) + inv.x,
                                     inv.c * (i + .5) + inv.d * (y + .5) + inv.y);
        }
        const auto& g = obj.grade;
        if (inks)
            for (int j = 0; j < 4; ++j)
                if (g.ink[j])
                    for (int i = 0; i < w; ++i)
                        p[i].c[j] = clamp01(p[i].c[j] + g.ink[j] * .01f);
        first.apply(p, w);
        if (g.active()) {
            for (int i = 0; i < w; i++) {
                auto c = p[i].c;
                for (int k = 0; k < 3; k++)
                    c[k] *= gain[k];
                float l = .2126f * c[0] + .7152f * c[1] + .0722f * c[2];
                for (int k = 0; k < 3; k++) {
                    c[k] = l + (c[k] - l) * (1.f + g.saturation * .01f);
                    c[k] = .18f + (c[k] - .18f) * (1.f + g.contrast * .01f);
                }
            }
            last.apply(p, w);
        }
        if (!obj.adjustments.empty()) {
            for (auto& step : obj.adjustments)
                for (int i = 0; i < w; i++)
                    step.apply(p[i]);
            finish.apply(p, w);
        }
    }
};
Grid preview(Object o, int w, int h) {
    Render pipe(o, Output{});
    vector<Sample> buf(w);
    Grid im(w, h);
    for (int y = 0; y < h; y++) {
        pipe.row(y, buf.data(), w);
        for (int x = 0; x < w; x += T) {
            int n = min(T, w - x);
            P* dst = nullptr;
            for (int k = 0; k < n; k++) {
                P p = packed(buf[x + k]);
                if (!a(p))
                    continue;
                if (!dst)
                    dst = im.write(im.idx(x, y)) + Grid::off(x, y);
                dst[k] = p;
            }
        }
    }
    im.obj = make_shared<Object>(move(o));
    return im;
}
Grid reframe(const Grid& im, Affine after, int w, int h) {
    auto o = *im.obj;
    o.matrix = after.after(o.matrix);
    return preview(move(o), w, h);
}
Object center(shared_ptr<const Source> src, int w, int h, bool fit = false) {
    Object o{src};
    double k = fit ? min({1., w / double(src->w), h / double(src->h)}) : 1.;
    o.matrix = {k, 0, 0, k, floor((w - k * src->w) * .5), floor((h - k * src->h) * .5)};
    return o;
}
Doc fromSource(shared_ptr<const Source> s, Affine matrix = {}, int width = 0, int height = 0) {
    Doc d;
    d.w = width ? width : s->w;
    d.h = height ? height : s->h;
    d.output = make_shared<Output>(Output{s->profile, s->bits});
    d.layers.emplace_back(s->label, d.w, d.h);
    d.layer().img = preview(Object{s, matrix}, d.w, d.h);
    return d;
}
shared_ptr<const Source> capture(const Grid& im, Str name) {
    auto s = make_shared<Source>(im.w, im.h, 8, srgb(), move(name));
    vector<Sample> buf(im.w);
    vector<P> v(im.w);
    for (int y = 0; y < im.h; y++) {
        im.row(y, v.data());
        for (int x = 0; x < im.w; x++)
            buf[x] = unpack(v[x]);
        s->append(y, buf.data());
    }
    return s;
}
void convertCurrent() {
    doc.editable();
    check(!doc.masking && !doc.layer().img.obj, L"请选择普通图层。");
    auto& im = doc.layer().img;
    auto s = capture(im, doc.layer().name);
    beginEdit(L"转换为智能对象");
    im.type.reset();
    im.obj = make_shared<Object>(Object{s});
    commit();
}
void replaceObject(Object o, Str name) {
    doc.editable();
    check(!doc.masking, L"请先选中图层缩略图。");
    auto img = preview(move(o), doc.w, doc.h);
    beginEdit(move(name));
    doc.layer().img = move(img);
    commit();
}
float blendFloat(float x, float y, int mode) {
    switch (mode) {
    case 1:
        return x * y;
    case 2:
        return x + y - x * y;
    case 3:
        return x < .5f ? 2 * x * y : 1 - 2 * (1 - x) * (1 - y);
    case 4:
        return min(x, y);
    case 5:
        return max(x, y);
    case 6:
        return y < .5f ? 2 * x * y : 1 - 2 * (1 - x) * (1 - y);
    case 7:
        return y < .5f ? x - (1 - 2 * y) * x * (1 - x)
                       : x + (2 * y - 1) * ((x < .25f ? ((16 * x - 12) * x + 4) * x : sqrtf(x)) - x);
    case 8:
        return abs(x - y);
    case 9:
        return min(1.f, x + y);
    case 10:
        return x == 1 ? 1 : y > 0 ? max(0.f, 1 - (1 - x) / y) : 0;
    case 11:
        return x == 0 ? 0 : y < 1 ? min(1.f, x / (1 - y)) : 1;
    default:
        return y;
    }
}
void composite(Sample& d, const Sample& s, float factor, int mode, bool inks) {
    float sa = s.alpha * factor;
    if (sa <= 0)
        return;
    if (!d.alpha || (!mode && sa >= 1)) {
        d = s;
        d.alpha = sa;
        return;
    }
    float da = d.alpha, oa = sa + da * (1 - sa);
    for (int j = 0; j < (inks ? 4 : 3); j++) {
        float x = d.c[j], y = s.c[j];
        if (mode) {
            float m = inks ? 1 - blendFloat(1 - x, 1 - y, mode) : blendFloat(x, y, mode);
            y += da * (m - y);
        }
        d.c[j] = (y * sa + x * da * (1 - sa)) / oa;
    }
    d.alpha = oa;
}
struct Composite {
    const Doc& d;
    Output out;
    vector<unique_ptr<Render>> renders;
    vector<Sample> stage;
    vector<Sample> clipGroup;
    vector<P> pixels, mask;
    Convert normal, toLinear, fromLinear;
    array<Sample, 40> overlays{};
    Composite(const Doc& original, Output opt)
        : d(original), out(move(opt)), stage(d.w), pixels(d.w), mask(d.w) {
        bool needNormal = false;
        for (auto& l : d.layers) {
            renders.emplace_back();
            if (!l.shown() || !l.opacity || l.adjustsExposure())
                continue;
            if (l.img.obj)
                renders.back() = make_unique<Render>(*l.img.obj, out);
            else
                needNormal = true;
        }
        if (needNormal || d.hasStyles())
            normal.init(srgb(), out.space, out.intent, out.bpc);
        for (size_t i = 0; i < d.layers.size(); ++i)
            if (a(d.layers[i].overlay)) {
                overlays[i] = unpack(d.layers[i].overlay);
                normal.apply(&overlays[i], 1);
            }
        if (d.needsStackComposite())
            clipGroup.resize(d.w);
        if (d.hasExposure()) {
            toLinear.init(out.space, linearRGB(), out.intent, out.bpc);
            fromLinear.init(linearRGB(), out.space, out.intent, out.bpc);
        }
    }
    void readLayer(size_t k, int y) {
        const auto& layer = d.layers[k];
        if (renders[k])
            renders[k]->row(y, stage.data(), d.w);
        else {
            layer.img.row(y, pixels.data());
            for (int i = 0; i < d.w; i++)
                stage[i] = unpack(pixels[i]);
            normal.apply(stage.data(), d.w);
        }
        if (a(layer.overlay)) {
            float amount = a(layer.overlay) / 255.f;
            for (auto& pixel : stage)
                for (int c = 0; c < (out.space->cmyk ? 4 : 3); ++c)
                    pixel.c[c] += (overlays[k].c[c] - pixel.c[c]) * amount;
        }
        if (layer.mask.w)
            layer.mask.row(y, mask.data());
    }
    void exposeRow(const Layer& layer, int y, Sample* result) {
        if (!layer.exposure)
            return;
        if (layer.mask.w)
            layer.mask.row(y, mask.data());
        copy_n(result, d.w, stage.data());
        toLinear.apply(stage.data(), d.w);
        float gain = exp2f(layer.exposure * .01f);
        auto coverage = [&](int i) {
            return layer.opacity * (layer.mask.w ? lum(mask[i]) : 255);
        };
        for (int i = 0; i < d.w; ++i) {
            float factor = 1.f + (gain - 1.f) * (coverage(i) / 65025.f);
            for (int channel = 0; channel < 3; ++channel)
                stage[i].c[channel] *= factor;
        }
        fromLinear.apply(stage.data(), d.w);
        for (int i = 0; i < d.w; ++i)
            if (result[i].alpha > 0 && coverage(i))
                result[i] = stage[i];
    }
    void stackRow(int y, Sample* result) {
        fill(clipGroup.begin(), clipGroup.end(), Sample{});
        int baseMode = 0;
        bool inks = out.space->cmyk;
        auto finishGroup = [&] {
            for (int i = 0; i < d.w; ++i)
                composite(result[i], clipGroup[i], 1.f, baseMode, inks);
        };
        for (size_t k = 0; k < d.layers.size(); ++k) {
            const auto& layer = d.layers[k];
            if (!layer.clipped) {
                finishGroup();
                fill(clipGroup.begin(), clipGroup.end(), Sample{});
                baseMode = layer.mode;
            }
            if (!layer.shown() || !layer.opacity)
                continue;
            if (layer.adjustsExposure()) {
                exposeRow(layer, y, result);
                continue;
            }
            readLayer(k, y);
            for (int i = 0; i < d.w; ++i) {
                float amount = stage[i].alpha * (layer.opacity / 255.f);
                if (layer.mask.w)
                    amount *= lum(mask[i]) / 255.f;
                auto& base = clipGroup[i];
                if (!layer.clipped) {
                    base = stage[i];
                    base.alpha = amount;
                } else if (amount > 0 && base.alpha > 0) {
                    for (int channel = 0; channel < (inks ? 4 : 3); ++channel) {
                        float& current = base.c[channel];
                        float source = stage[i].c[channel];
                        float blended = inks ? 1 - blendFloat(1 - current, 1 - source, layer.mode)
                                             : blendFloat(current, source, layer.mode);
                        current += amount * (blended - current);
                    }
                }
            }
        }
        finishGroup();
    }
    void row(int y, Sample* result) {
        fill_n(result, d.w, Sample{});
        if (!clipGroup.empty()) {
            stackRow(y, result);
            return;
        }
        bool bottom = true;
        for (size_t k = 0; k < d.layers.size(); k++) {
            auto& l = d.layers[k];
            if (!l.shown() || !l.opacity)
                continue;
            readLayer(k, y);
            for (int i = 0; i < d.w; i++) {
                float op = l.opacity / 255.f;
                if (l.mask.w)
                    op *= lum(mask[i]) / 255.f;
                if (bottom) {
                    result[i] = stage[i];
                    result[i].alpha *= op;
                } else
                    composite(result[i], stage[i], op, l.mode, out.space->cmyk);
            }
            bottom = false;
        }
    }
};
shared_ptr<Source> mergedSource(const Doc& d, Output out, Str text) {
    auto s = make_shared<Source>(d.w, d.h, out.bits, out.space, move(text));
    Composite comp(d, out);
    vector<Sample> row(d.w);
    for (int y = 0; y < d.h; y++) {
        comp.row(y, row.data());
        s->append(y, row.data());
    }
    return s;
}
} // namespace studio

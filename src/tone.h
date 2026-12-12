#pragma once
enum Effect {
    LIGHT,
    HSL,
    LEVEL,
    GREY,
    NEG,
    SEPIA,
    THRESH,
    BLUR,
    SHARP,
    EDGE,
    EMBOSS,
    MOSAIC,
    NOISE,
    POSTER,
    BALANCE,
    CURVES
};
namespace studio {
// Creative operations work on floating-point sRGB. The non-destructive development stage precedes these.
struct Tone {
    int op = 0, u = 0, v = 0, w = 0;
    void validate() const {
        bool ok = false;
        switch (op) {
        case LIGHT:
        case BALANCE:
            ok = u >= -100 && u <= 100 && v >= -100 && v <= 100 && w >= -100 && w <= 100;
            break;
        case HSL:
            ok = u >= -180 && u <= 180 && v >= -100 && v <= 100 && w >= -100 && w <= 100;
            break;
        case LEVEL:
            ok = u >= 0 && u < v && v <= 255 && w >= 10 && w <= 400;
            break;
        case THRESH:
            ok = u >= 0 && u <= 255;
            break;
        case POSTER:
            ok = u >= 2 && u <= 64;
            break;
        case CURVES:
            ok = u >= 0 && u <= 255 && v >= 0 && v <= 255 && w >= 0 && w <= 255;
            break;
        case NEG:
        case GREY:
        case SEPIA:
            ok = true;
            break;
        }
        check(ok, L"智能调整参数无效。");
    }
    float curve(float x) const {
        if ((u == 64 && v == 128 && w == 192) || x <= 0 || x >= 1)
            return x;
        int pts[] = {-u, 0, u, v, w, 255, 510 - w};
        int k = min(3, int(x * 255) / 64);
        float t = (x * 255 - k * 64) / (k == 3 ? 63.f : 64.f);
        float a = float(pts[k]), b = float(pts[k + 1]), c = float(pts[k + 2]), d = float(pts[k + 3]);
        return (b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * b - 3 * c + d - a)))) /
               255.f;
    }
    void apply(Sample& px) const {
        auto z = px.c;
        float l = (54 * z[0] + 183 * z[1] + 19 * z[2]) / 256.f;
        if (op == HSL) {
            float hi = max({z[0], z[1], z[2]}), lo = min({z[0], z[1], z[2]}), delta = hi - lo;
            float h = delta == 0   ? 0
                      : hi == z[0] ? (z[1] - z[2]) / delta
                      : hi == z[1] ? 2 + (z[2] - z[0]) / delta
                                   : 4 + (z[0] - z[1]) / delta;
            h = fmodf(12 + h + u / 60.f, 6.f);
            float value = hi + w * .01f;
            float chroma = delta * (1 + v * .01f);
            if (hi > 0)
                chroma = clamp01(chroma / hi) * value;
            for (int i = 0; i < 3; i++) {
                float k = fmodf(h + 6 - 2 * i, 6.f);
                z[i] = value - chroma * clamp01(2 - abs(k - 3));
            }
            return;
        }
        if (op == SEPIA) {
            z[0] = l * 1.17f + 12.f / 255;
            z[1] = l * 1.02f;
            z[2] = l * .79f;
            return;
        }
        for (int i = 0; i < 3; i++) {
            float& x = z[i];
            switch (op) {
            case GREY:
                x = l;
                break;
            case NEG:
                x = 1 - x;
                break;
            case LIGHT:
                x = (x - .5f) * (101.f + v) / (101.f - v) + .5f + u * .01f;
                break;
            case BALANCE:
                x += (i == 0 ? u : i == 1 ? v : w) / 255.f;
                break;
            case CURVES:
                x = curve(x);
                break;
            case LEVEL:
                x = powf(clamp01((x * 255 - u) / (v - u)), 100.f / w);
                break;
            case POSTER:
                x = roundf(clamp01(x) * (u - 1)) / (u - 1);
                break;
            case THRESH:
                x = l >= u / 255.f ? 1.f : 0.f;
                break;
            }
        }
    }
};
} // namespace studio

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
    CURVES,
    PHOTO_LOOK
};
namespace studio {
// Indices persist in RXP7. Append new recipes without reordering existing ones.
struct PhotoLook {
    const wchar_t* name;
    float contrast, midtone, saturation;
    float shadows[3], highlights[3];
};
constexpr PhotoLook photoLooks[] = {
    {L"晴日", 1.10f, .044f, 1.22f, {-.020f, .005f, .032f}, {.031f, .022f, -.026f}},
    {L"柔光人像", .90f, .067f, .86f, {.018f, -.012f, -.006f}, {.061f, .028f, .006f}},
    {L"青橙电影", 1.16f, .006f, .91f, {-.035f, .092f, .123f}, {.096f, .033f, -.083f}},
    {L"褪色胶片", .81f, -.012f, .74f, {.051f, .026f, .067f}, {.046f, .011f, -.058f}},
    {L"日系清透", .86f, .078f, .76f, {-.027f, .036f, .052f}, {.020f, .062f, .073f}},
    {L"琥珀暮色", 1.06f, .014f, 1.09f, {.084f, .006f, .014f}, {.095f, .018f, -.124f}},
    {L"冷调夜景", 1.14f, -.045f, .83f, {.004f, .018f, .111f}, {-.071f, .032f, .092f}},
    {L"银盐黑白", 1.24f, .003f, 0.f, {.028f, .028f, .028f}, {-.028f, -.028f, -.028f}},
    {L"逆光提亮", .98f, .054f, 1.03f, {}, {}},
    {L"柔化高光", .98f, -.012f, 1.01f, {}, {}},
    {L"通透去灰", 1.00f, .008f, 1.09f, {}, {}},
    {L"室内去黄", 1.01f, .012f, .99f, {}, {}},
    {L"自然肤色", 1.00f, .022f, .99f, {}, {}},
    {L"暖调婚礼", .95f, .049f, .88f, {.024f, .003f, -.004f}, {.019f, .001f, -.036f}},
    {L"山林层次", 1.07f, .016f, 1.03f, {-.019f, .014f, .022f}, {.022f, .009f, -.018f}},
    {L"海岸蓝调", 1.04f, .024f, 1.03f, {-.022f, .007f, .031f}, {.004f, .018f, .029f}},
    {L"白底商品", 1.00f, .017f, 1.00f, {}, {}},
    {L"美食暖鲜", 1.04f, .038f, 1.04f, {.013f, .001f, -.011f}, {.018f, .005f, -.018f}},
    {L"建筑冷灰", 1.12f, -.008f, .48f, {-.023f, .004f, .038f}, {-.018f, .008f, .018f}},
    {L"霓虹街景", 1.04f, -.028f, 1.13f, {.020f, -.005f, .063f}, {.051f, -.018f, .031f}}
};
constexpr int lookCount = int(size(photoLooks));
struct LookGroup {
    const wchar_t* name;
    int ids[4];
};
constexpr LookGroup lookGroups[] = {
    {L"修光", {10, 8, 9, 11}}, {L"人像", {12, 1, 13, 4}}, {L"风光", {0, 14, 15, 5}},
    {L"商拍", {16, 17, 18, 19}}, {L"氛围", {2, 3, 6, 7}}
};
constexpr int lookGroupCount = int(size(lookGroups));
constexpr const wchar_t* lookHints[] = {
    L"晴天旅行 · 加深蓝天和亮色", L"柔和反差 · 适合窗边人像", L"冷阴影与暖高光 · 电影感", L"抬高黑位 · 降低饱和度",
    L"淡青高光 · 明亮日常", L"夕阳和街灯 · 强化金色", L"压暗中间调 · 深蓝夜色", L"高反差黑白 · 纪实街拍",
    L"提起暗部 · 保留亮部层次", L"压低亮部 · 缓和强光反差", L"增加中间调反差 · 改善灰雾", L"抑制暖灯偏黄 · 白墙更中性",
    L"提亮暖色中间调 · 减弱橙红", L"柔和暖调 · 保护浅色衣物", L"分离黄绿 · 加深林荫", L"增强蓝青 · 提亮浅水色",
    L"提亮浅灰背景 · 保留主体色", L"提亮橙红 · 适合暖色餐食", L"降低杂色饱和度 · 冷灰线条", L"冷暖分色 · 保留灯牌层次"
};
static_assert(size(lookHints) == lookCount && lookGroupCount * 4 == lookCount);
int lookPosition(int id) {
    for (int pos = 0; pos < lookCount; ++pos)
        if (lookGroups[pos / 4].ids[pos % 4] == id)
            return pos;
    return 0;
}
int lookStep(int id, int step) {
    int pos = (lookPosition(id) + step + lookCount) % lookCount;
    return lookGroups[pos / 4].ids[pos % 4];
}
inline void applyLook(Sample& pixel, int index, int strength) {
    if (!strength)
        return;
    const auto& look = photoLooks[index];
    float* c = pixel.c;
    float lum = (54 * c[0] + 183 * c[1] + 19 * c[2]) / 256.f;
    float t = clamp01(lum), high = t * t * (3.f - 2.f * t);
    float base = .5f + (lum - .5f) * look.contrast + look.midtone * 4.f * t * (1.f - t);
    // Smooth luminance and chroma weights, not semantic masks. Preserve the
    // original eight recipes exactly, including their behavior in float masters.
    if (index >= 8) {
        float mid = 4.f * t * (1.f - t), sat = look.saturation;
        float chroma = max({c[0], c[1], c[2]}) - min({c[0], c[1], c[2]});
        float neutral = clamp01(1.f - chroma * 4.f);
        float warm = clamp01((c[0] - c[2]) * 3.f) * clamp01((c[0] - c[1]) * 6.f);
        float shift[3]{};
        switch (index) {
        case 8: base += .25f * mid * (1.f - high); break;
        case 9: base -= .135f * high * (.35f + mid); break;
        case 10: base += .44f * mid * (t - .5f); break;
        case 11: {
            float yellow = clamp01((min(c[0], c[1]) - c[2]) * 5.f);
            float amount = (.13f + .87f * yellow) * (.35f + .65f * mid);
            shift[0] = -.061f * amount;
            shift[1] = -.015f * amount;
            shift[2] = .112f * amount;
            break;
        }
        case 12:
            base += .047f * warm * mid;
            sat -= .23f * warm;
            shift[1] = .012f * warm * mid;
            break;
        case 13: base -= .048f * high * mid; break;
        case 14: {
            float leaf = clamp01((c[1] - c[2]) * 4.f);
            float green = leaf * clamp01((c[1] - c[0]) * 5.f);
            base += .043f * (leaf - 2.f * green) * mid;
            shift[0] = -.042f * green;
            shift[1] = .026f * green;
            sat += .11f * leaf;
            break;
        }
        case 15: {
            float blue = clamp01((c[2] - c[0]) * 4.f);
            shift[1] = .064f * blue * mid;
            base += .034f * blue * mid;
            sat += .17f * blue;
            break;
        }
        case 16:
            base += .134f * high * neutral * mid;
            sat -= .74f * high * neutral;
            break;
        case 17: base += .028f * warm * mid; sat += .21f * warm; break;
        case 18: base += .16f * mid * (t - .5f); break;
        case 19:
            base -= .066f * high * high;
            shift[1] = .045f * mid * clamp01((c[2] - c[0]) * 4.f);
            sat += .13f * clamp01(1.f - chroma);
            break;
        }
        for (int i = 0; i < 3; ++i) {
            float target = base + (c[i] - lum) * sat + shift[i] +
                           look.shadows[i] * (1 - high) + look.highlights[i] * high;
            c[i] += (target - c[i]) * (strength * .01f);
        }
        return;
    }
    for (int i = 0; i < 3; i++) {
        float target = base + (c[i] - lum) * look.saturation +
                       look.shadows[i] * (1 - high) + look.highlights[i] * high;
        c[i] += (target - c[i]) * (strength * .01f);
    }
}
inline P lookPixel(P p, int index, int strength) {
    if (!a(p) || !strength)
        return p;
    auto s = unpack(p);
    applyLook(s, index, strength);
    return packed(s);
}
// Creative operations work on floating-point sRGB. The non-destructive development stage precedes these.
struct Tone {
    int op = 0, u = 0, v = 0, w = 0;
    void validate() const {
        bool ok = false;
        switch (op) {
        case PHOTO_LOOK:
            ok = u >= 0 && u < lookCount && v >= 0 && v <= 100 && !w;
            break;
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
        if (op == PHOTO_LOOK)
            return applyLook(px, u, v);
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

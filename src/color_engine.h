#pragma once
#include <lcms2.h>
#include <cstring>
namespace studio {
using Bytes = vector<BYTE>;
constexpr unsigned maxProfile = 8u * 1024 * 1024;
struct ICC {
    Bytes bytes;
    Str name;
    cmsHPROFILE handle = nullptr;
    bool cmyk = false;
    ~ICC() {
        if (handle)
            cmsCloseProfile(handle);
    }
    ICC() = default;
    ICC(const ICC&) = delete;
};
using Profile = shared_ptr<const ICC>;
Profile decodeICC(Bytes bytes) {
    check(bytes.size() >= 128 && bytes.size() <= maxProfile,
          L"ICC 文件长度不合法，支持 128 字节至 8 MiB。");
    auto p = make_shared<ICC>();
    p->bytes = move(bytes);
    p->handle = cmsOpenProfileFromMem(p->bytes.data(), cmsUInt32Number(p->bytes.size()));
    check(p->handle != nullptr, L"ICC 文件损坏或不受支持。");
    auto space = cmsGetColorSpace(p->handle);
    auto cls = cmsGetDeviceClass(p->handle);
    check((space == cmsSigRgbData || space == cmsSigCmykData) &&
              (cls == cmsSigDisplayClass || cls == cmsSigInputClass || cls == cmsSigOutputClass ||
               cls == cmsSigColorSpaceClass),
          L"请使用 RGB 或 CMYK 的设备或空间配置文件。");
    p->cmyk = space == cmsSigCmykData;
    wchar_t name[256]{};
    cmsGetProfileInfo(p->handle, cmsInfoDescription, "en", "US", name, sizeof(name));
    name[255] = 0;
    p->name = *name ? name : (p->cmyk ? L"CMYK" : L"RGB");
    return p;
}
Profile fromHandle(cmsHPROFILE h) {
    check(h != nullptr, L"无法创建色彩空间。");
    unique_ptr<void, decltype(&cmsCloseProfile)> guard(h, cmsCloseProfile);
    cmsUInt32Number size = 0;
    check(cmsSaveProfileToMem(h, nullptr, &size) && size <= maxProfile, L"无法计算 ICC 长度。");
    Bytes b(size);
    check(cmsSaveProfileToMem(h, b.data(), &size) != 0, L"无法编码 ICC。");
    // Generated working spaces have a stable header so reopening on another day
    // does not insert an unnecessary ICC transform. Embedded profiles are never edited.
    if (b.size() >= 128) {
        const BYTE epoch[12] = {7, 208, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0};
        memcpy(b.data() + 24, epoch, 12);
        fill_n(b.data() + 84, 16, 0);
    }
    return decodeICC(move(b));
}
Profile srgb() {
    static Profile p = fromHandle(cmsCreate_sRGBProfile());
    return p;
}
Profile workingRGB(bool linear) {
    cmsCIExyY wp{0.3127, 0.3290, 1};
    cmsCIExyYTRIPLE prim = linear ? cmsCIExyYTRIPLE{{.64, .33, 1}, {.30, .60, 1}, {.15, .06, 1}}
                                  : cmsCIExyYTRIPLE{{.68, .32, 1}, {.265, .69, 1}, {.15, .06, 1}};
    const double params[] = {2.4, 1 / 1.055, .055 / 1.055, 1 / 12.92, .04045};
    auto curve = linear ? cmsBuildGamma(nullptr, 1) : cmsBuildParametricToneCurve(nullptr, 4, params);
    check(curve != nullptr, L"无法创建色调曲线。");
    cmsToneCurve* trc[3] = {curve, curve, curve};
    auto h = cmsCreateRGBProfile(&wp, &prim, trc);
    cmsFreeToneCurve(curve);
    if (h) {
        auto title = cmsMLUalloc(nullptr, 1);
        if (title) {
            cmsMLUsetASCII(title, "en", "US", linear ? "Linear sRGB D65" : "Display P3 D65");
            cmsWriteTag(h, cmsSigProfileDescriptionTag, title);
            cmsMLUfree(title);
        }
    }
    return fromHandle(h);
}
Profile linearRGB() {
    static Profile p = workingRGB(true);
    return p;
}
Profile displayP3() {
    static Profile p = workingRGB(false);
    return p;
}
bool same(const Profile& a, const Profile& b) {
    return a == b || (a && b && a->bytes == b->bytes);
}
Profile loadICC(const Str& path) {
    Bin f(path);
    check(f.length >= 128 && f.length <= maxProfile, L"ICC 文件过大或无效。");
    Bytes buf(size_t(f.length));
    f.get(buf.data(), buf.size());
    return decodeICC(move(buf));
}
Str colorDir() {
    wchar_t root[MAX_PATH]{};
    GetSystemDirectoryW(root, MAX_PATH);
    return Str(root) + L"\\spool\\drivers\\color\\";
}
Profile defaultPress() {
    for (auto name : {L"USWebCoatedSWOP.icc", L"RSWOP.icm", L"CoatedFOGRA39.icc"}) {
        auto path = colorDir() + name;
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        try {
            auto p = loadICC(path);
            if (p->cmyk)
                return p;
        } catch (const Error&) {
        }
    }
    throw Error{L"系统没有可用的 CMYK 配置文件。请在色彩管理中选择印厂提供的 ICC。"};
}
struct Transform {
    cmsHTRANSFORM h = nullptr;
    Transform() = default;
    Transform(const Transform&) = delete;
    Transform& operator=(const Transform&) = delete;
    ~Transform() {
        if (h)
            cmsDeleteTransform(h);
    }
    void create(const Profile& src, const Profile& dst, int intent, bool bpc) {
        if (same(src, dst))
            return;
        h = cmsCreateTransform(src->handle, src->cmyk ? TYPE_CMYK_FLT : TYPE_RGB_FLT, dst->handle,
                               dst->cmyk ? TYPE_CMYK_FLT : TYPE_RGB_FLT, intent,
                               cmsFLAGS_NOCACHE | (bpc ? cmsFLAGS_BLACKPOINTCOMPENSATION : 0));
        check(h != nullptr, L"ICC 变换不受支持，请检查输入和输出配置。");
    }
};
struct View {
    Profile monitor, proof;
    Transform display;
    int intent = 1;
    bool bpc = true, gamut = false;
    void setup(Profile dst, Profile paper, int rendering, bool black, bool alarm) {
        check(dst && !dst->cmyk, L"显示器需要 RGB 配置文件。");
        monitor = dst;
        proof = paper;
        intent = rendering;
        bpc = black;
        gamut = alarm && bool(proof);
        unsigned flags =
            cmsFLAGS_COPY_ALPHA | cmsFLAGS_NOCACHE | (black ? cmsFLAGS_BLACKPOINTCOMPENSATION : 0);
        if (proof) {
            cmsUInt16Number warning[cmsMAXCHANNELS] = {65535, 0, 65535};
            cmsSetAlarmCodes(warning);
            display.h = cmsCreateProofingTransform(srgb()->handle, TYPE_BGRA_8, dst->handle, TYPE_BGRA_8,
                                                   proof->handle, INTENT_RELATIVE_COLORIMETRIC, intent,
                                                   flags | cmsFLAGS_SOFTPROOFING |
                                                       (gamut ? cmsFLAGS_GAMUTCHECK : 0));
        } else if (!same(dst, srgb()))
            display.h =
                cmsCreateTransform(srgb()->handle, TYPE_BGRA_8, dst->handle, TYPE_BGRA_8, intent, flags);
        check(display.h || (!proof && same(dst, srgb())), L"无法创建显示校正或软打样变换。");
    }
};
unique_ptr<View> displayView;
void displaySpan(P* p, int n) {
    if (displayView && displayView->display.h)
        cmsDoTransform(displayView->display.h, p, p, n);
}
Profile currentMonitor(HWND hwnd) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    check(GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi) != 0,
          L"无法识别显示器。");
    auto dc = CreateDCW(mi.szDevice, mi.szDevice, nullptr, nullptr);
    check(dc != nullptr, L"无法访问显示器。");
    wchar_t path[1024]{};
    DWORD n = 1024;
    auto ok = GetICMProfileW(dc, &n, path);
    DeleteDC(dc);
    check(ok && path[0], L"当前显示器没有可读取的 ICC，请手动选取。");
    return loadICC(path);
}
struct Output {
    Profile space = srgb();
    int bits = 16, intent = 1;
    bool bpc = true;
};
Output outputOf(const Doc& d) {
    return d.output ? *d.output : Output{srgb(), 8, 1, true};
}
bool special(const Doc& d) {
    return d.output ||
           any_of(d.layers.begin(), d.layers.end(), [](const Layer& l) { return bool(l.img.obj); });
}
struct Sample {
    float c[4]{};
    float alpha = 0;
};
static_assert(sizeof(Sample) == 20);
float clamp01(float x) {
    return clamp(x, 0.f, 1.f);
}
float linearize(float x) {
    return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f);
}
float encode(float x) {
    return x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - .055f;
}
inline Sample unpack(P q) {
    return {{r(q) / 255.f, g(q) / 255.f, b(q) / 255.f, 0}, a(q) / 255.f};
}
inline P packed(const Sample& q) {
    auto c = [](float x) { return isfinite(x) ? rnd(clamp01(x) * 255) : 0; };
    return rgb(c(q.c[0]), c(q.c[1]), c(q.c[2]), c(q.alpha));
}
struct Convert {
    Transform map;
    int in = 0, out = 0;
    vector<float> src, dst;
    void init(Profile from, Profile to, int intent = 1, bool bpc = true) {
        map.create(from, to, intent, bpc);
        in = from->cmyk ? 4 : 3;
        out = to->cmyk ? 4 : 3;
    }
    void apply(Sample* p, int n) {
        if (!map.h)
            return;
        src.resize(n * in);
        dst.resize(n * out);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < in; ++j)
                src[i * in + j] = p[i].c[j] * (in == 4 ? 100.f : 1.f);
        cmsDoTransform(map.h, src.data(), dst.data(), n);
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < out; ++j) {
                float v = dst[i * out + j] * (out == 4 ? .01f : 1.f);
                check(isfinite(v), L"ICC 变换产生无效数值。");
                p[i].c[j] = v;
            }
            if (out == 3)
                p[i].c[3] = 0;
        }
    }
};
} // namespace studio

#pragma once
#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <commdlg.h>
#include <shellapi.h>
#include <psapi.h>
#include <wincodec.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <memory>
#include <list>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cwctype>
using namespace std;
using Str = wstring;
using P = uint32_t;
constexpr double PI = 3.141592653589793;
inline int rnd(double x) {
    return int(floor(x + 0.5));
}
inline int sat(int v) {
    return clamp(v, 0, 255);
}
inline int a(P p) {
    return p >> 24;
}
inline int r(P p) {
    return p >> 16 & 255;
}
inline int g(P p) {
    return p >> 8 & 255;
}
inline int b(P p) {
    return p & 255;
}
inline P rgb(int red, int green, int blue, int alpha = 255) {
    return P(alpha) << 24 | red << 16 | green << 8 | blue;
}
inline P gray(int v) {
    return rgb(v, v, v);
}
inline P alpha(P p, int v) {
    return (p & 0xffffff) | (P(v) << 24);
}
inline int lum(P p) {
    return (r(p) * 54 + g(p) * 183 + b(p) * 19) >> 8;
}
inline int mul(int v, int k) {
    return (v * k + 127) / 255;
}
inline int lerp8(int x, int y, int k) {
    return (x * (255 - k) + y * k + 127) / 255;
}
inline P mix(P p, P q, int f) {
    return rgb(lerp8(r(p), r(q), f), lerp8(g(p), g(q), f), lerp8(b(p), b(q), f), lerp8(a(p), a(q), f));
}
const wchar_t* modes[] = {L"正常", L"正片叠底", L"滤色", L"叠加",     L"变暗",     L"变亮",
                          L"强光", L"柔光",     L"差值", L"线性减淡", L"颜色加深", L"颜色减淡"};
const char* keys[] = {"norm", "mul ", "scrn", "over", "dark", "lite",
                      "hLit", "sLit", "diff", "lddg", "idiv", "div "};
constexpr int modeCount = int(size(modes));
inline int blendChannel(int d, int s, int mode) {
    switch (mode) {
    case 1:
        return mul(d, s);
    case 2:
        return 255 - mul(255 - d, 255 - s);
    case 3:
        return d < 128 ? mul(2 * d, s) : 255 - mul(510 - 2 * d, 255 - s);
    case 4:
        return min(d, s);
    case 5:
        return max(d, s);
    case 6:
        return s < 128 ? mul(2 * s, d) : 255 - mul(510 - 2 * s, 255 - d);
    case 7: {
        double x = d / 255., t = s / 255.;
        return sat(rnd(
            255 * (t < .5 ? x - (1 - 2 * t) * x * (1 - x)
                          : x + (2 * t - 1) * ((x < .25 ? ((16 * x - 12) * x + 4) * x : sqrt(x)) - x))));
    }
    case 8:
        return abs(d - s);
    case 9:
        return min(255, d + s);
    case 10:
        return d == 255 ? 255 : s ? max(0, 255 - (255 - d) * 255 / s) : 0;
    case 11:
        return d == 0 ? 0 : s < 255 ? min(255, d * 255 / (255 - s)) : 255;
    default:
        return s;
    }
}
inline P over(P d, P s, int op = 255, int mode = 0) {
    int sa = op == 255 ? a(s) : mul(op, a(s)), da = a(d);
    if (!sa)
        return d;
    if (!da)
        return alpha(s, sa);
    if (mode) {
        auto c = [&](int x, int y) { return lerp8(y, blendChannel(x, y, mode), da); };
        s = rgb(c(r(d), r(s)), c(g(d), g(s)), c(b(d), b(s)), sa);
    }
    if (sa == 255)
        return s;
    if (da == 255)
        return rgb(lerp8(r(d), r(s), sa), lerp8(g(d), g(s), sa), lerp8(b(d), b(s), sa));
    int out = sa + mul(da, 255 - sa);
    return alpha(mix(d, s, (sa * 255 + out / 2) / out), out);
}
inline P hsv(double h, double s, double v) {
    h = fmod(h + 360, 360) / 60;
    int i = int(h);
    double f = h - i;
    int x = rnd(255 * v), y = rnd(x * (1 - s)), u = rnd(x * (1 - s * f)), t = rnd(x * (1 - s * (1 - f)));
    switch (i) {
    case 0:
        return rgb(x, t, y);
    case 1:
        return rgb(u, x, y);
    case 2:
        return rgb(y, x, t);
    case 3:
        return rgb(y, u, x);
    case 4:
        return rgb(t, y, x);
    default:
        return rgb(x, y, u);
    }
}
inline void toHSV(P p, double& h, double& s, double& v) {
    int hi = max({r(p), g(p), b(p)}), lo = min({r(p), g(p), b(p)}), d = hi - lo;
    v = hi / 255.;
    s = hi ? double(d) / hi : 0;
    if (d)
        h = fmod(360 + 60. * (hi == r(p)   ? double(g(p) - b(p)) / d
                              : hi == g(p) ? 2. + double(b(p) - r(p)) / d
                                           : 4. + double(r(p) - g(p)) / d),
                 360.);
}
struct Error {
    Str msg;
};
void check(bool ok, const wchar_t* msg) {
    if (!ok)
        throw Error{msg};
}
void dimensions(int w, int h) {
    check(w >= 1 && h >= 1 && w <= 16384 && h <= 16384 && int64_t(w) * h <= 36000000,
          L"画布单边应在 1 至 16384 像素内，总面积最多 3600 万像素。");
}
struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    int right() const { return x + w; }
    int bottom() const { return y + h; }
    bool inside(int i, int j) const { return i >= x && i < right() && j >= y && j < bottom(); }
    bool empty() const { return w <= 0 || h <= 0; }
    Box cut(Box t) const {
        int l = max(x, t.x), u = max(y, t.y);
        return {l, u, min(right(), t.right()) - l, min(bottom(), t.bottom()) - u};
    }
    RECT rect() const { return {x, y, right(), bottom()}; }
};
Box between(int x, int y, int i, int j) {
    return {min(x, i), min(y, j), abs(i - x) + 1, abs(j - y) + 1};
}
// One sparse tile store for all versions of all layers. Identical snapshots share blocks.
constexpr int T = 128, N = T * T, B = N * 4, CACHE = 144;
struct Block;
struct Slot {
    P px[N];
    Block* owner;
    uint64_t stamp;
    bool dirty;
    bool pinned;
};
Slot tileCache[CACHE]{};
struct Pool {
    HANDLE file = INVALID_HANDLE_VALUE;
    uint64_t tick = 0;
    vector<int> freeList;
    int top = 0;
    void start() {
        wchar_t dir[MAX_PATH + 1]{}, fn[MAX_PATH + 1]{};
        check(GetTempPathW(MAX_PATH, dir) && GetTempFileNameW(dir, L"Moz", 0, fn),
              L"无法创建临时文件。");
        file = CreateFileW(
            fn, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_RANDOM_ACCESS, nullptr);
        check(file != INVALID_HANDLE_VALUE, L"无法打开临时存储。");
        freeList.reserve(32768);
    }
    void io(int id, P* p, bool write) {
        LARGE_INTEGER pos;
        pos.QuadPart = int64_t(id) * B;
        DWORD count = 0;
        check(SetFilePointerEx(file, pos, nullptr, FILE_BEGIN) &&
                  (write ? WriteFile(file, p, B, &count, nullptr)
                         : ReadFile(file, p, B, &count, nullptr)) &&
                  count == B,
              L"暂存盘读写失败，请检查系统盘空间并保存工程。");
    }
    ~Pool() {
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
    }
} pool;
struct Block {
    int disk = -1;
    Slot* slot = nullptr;
    Block() = default;
    Block(const Block&) = delete;
    ~Block() {
        if (slot)
            slot->owner = nullptr;
        if (disk >= 0)
            pool.freeList.push_back(disk);
    }
    P* access(bool wr = false) {
        if (!slot) {
            Slot* dest = nullptr;
            for (auto& s : tileCache) {
                if (!s.owner) {
                    dest = &s;
                    break;
                }
                if (!s.pinned && (!dest || s.stamp < dest->stamp))
                    dest = &s;
            }
            check(dest != nullptr, L"暂存块已全部占用。");
            if (auto old = dest->owner) {
                if (dest->dirty) {
                    if (old->disk < 0) {
                        if (pool.freeList.empty()) {
                            check(pool.top < 32768, L"暂存数据已达 2 GiB，请清理历史记录或合并图层。");
                            old->disk = pool.top++;
                        } else {
                            old->disk = pool.freeList.back();
                            pool.freeList.pop_back();
                        }
                    }
                    pool.io(old->disk, dest->px, true);
                }
                old->slot = nullptr;
                dest->owner = nullptr;
            }
            if (disk >= 0)
                pool.io(disk, dest->px, false);
            dest->owner = this;
            dest->dirty = false;
            slot = dest;
        }
        slot->stamp = ++pool.tick;
        if (wr)
            slot->dirty = true;
        return slot->px;
    }
};
struct TypeSpec {
    Str content, face;
    int x, y, size;
    bool bold;
    P ink;
};
shared_ptr<const TypeSpec> translatedType(const shared_ptr<const TypeSpec>& old, int dx, int dy) {
    if (!old)
        return {};
    auto spec = make_shared<TypeSpec>(*old);
    spec->x += dx;
    spec->y += dy;
    if (spec->x < -65536 || spec->x > 65536 || spec->y < -65536 || spec->y > 65536)
        return {};
    return spec;
}
uint64_t nextRasterKey = 0;
namespace studio {
struct Object;
struct Output;
} // namespace studio
struct Grid {
    shared_ptr<const studio::Object> obj;
    // Copies share a read-only text recipe and thumbnail until their first pixel write.
    shared_ptr<const TypeSpec> type;
    mutable uint64_t rasterKey = 0;
    uint64_t key() const {
        if (!rasterKey)
            rasterKey = ++nextRasterKey;
        return rasterKey;
    }
    int w = 0, h = 0, nx = 0, ny = 0;
    P base = 0;
    vector<shared_ptr<Block>> data;
    Grid() = default;
    Grid(int W, int H, P fill = 0)
        : w(W), h(H), nx((W + T - 1) / T), ny((H + T - 1) / T), base(fill), data(nx * ny) {}
    Box area() const { return {0, 0, w, h}; }
    int idx(int x, int y) const { return (y / T) * nx + x / T; }
    static int off(int x, int y) { return (y % T) * T + x % T; }
    const P* read(int i) const {
        auto& q = data[i];
        return q ? q->access() : nullptr;
    }
    P* write(int i) {
        check(!obj, L"智能对象保留原始数据。请在新图层绘制，或通过「图层」创建像素副本。");
        rasterKey = 0;
        if (type)
            type.reset();
        auto& q = data[i];
        if (!q || q.use_count() != 1) {
            auto t = make_shared<Block>();
            P* d = t->access(true);
            if (q)
                memcpy(d, q->access(), B);
            else
                fill_n(d, N, base);
            q = move(t);
            return d;
        }
        return q->access(true);
    }
    P get(int x, int y) const {
        if (unsigned(x) >= unsigned(w) || unsigned(y) >= unsigned(h))
            return 0;
        auto p = read(idx(x, y));
        return p ? p[off(x, y)] : base;
    }
    void put(int x, int y, P p) {
        if (unsigned(x) < unsigned(w) && unsigned(y) < unsigned(h))
            write(idx(x, y))[off(x, y)] = p;
    }
    template <class F> void each(Box box, F f) {
        box = box.cut(area());
        if (box.empty())
            return;
        for (int j = box.y / T; j <= (box.bottom() - 1) / T; ++j)
            for (int i = box.x / T; i <= (box.right() - 1) / T; ++i) {
                Box z = box.cut({i * T, j * T, T, T});
                P* p = write(j * nx + i);
                struct Pin {
                    Slot* s;
                    Pin(Slot* q) : s(q) { s->pinned = true; }
                    ~Pin() { s->pinned = false; }
                } guard(data[j * nx + i]->slot);
                for (int y = z.y; y < z.bottom(); y++)
                    for (int x = z.x; x < z.right(); x++)
                        f(x, y, p[off(x, y)]);
            }
    }
    void row(int y, P* d) const {
        for (int x = 0; x < w; x += T) {
            auto s = read(idx(x, y));
            int n = min(T, w - x);
            if (s)
                copy_n(s + off(x, y), n, d + x);
            else
                fill_n(d + x, n, base);
        }
    }
};
struct Selection {
    Box bounds;
    Grid mask;
    bool active() const { return !bounds.empty(); }
    bool has(int x, int y) const {
        return !active() || (bounds.inside(x, y) && (!mask.w || mask.get(x, y)));
    }
    Box box(Box all) const { return active() ? bounds : all; }
};
struct Layer {
    Str name;
    Grid img, mask;
    bool visible = true, locked = false;
    int opacity = 255, mode = 0;
    Layer() = default;
    Layer(Str n, int w, int h, P p = 0) : name(move(n)), img(w, h, p) {}
    // Match PSD export: combine mask and opacity once, then apply source alpha.
    int coverage(int x, int y) const { return mask.w ? mul(opacity, lum(mask.get(x, y))) : opacity; }
    P composite(P under, int x, int y) const { return over(under, img.get(x, y), coverage(x, y), mode); }
    P pixel(int x, int y) const {
        P p = img.get(x, y);
        return mask.w ? alpha(p, mul(a(p), lum(mask.get(x, y)))) : p;
    }
};
struct Doc {
    shared_ptr<const studio::Output> output;
    int w = 0, h = 0, cur = 0;
    vector<Layer> layers;
    Selection sel;
    bool masking = false;
    uint64_t id = 0;
    Box area() const { return {0, 0, w, h}; }
    Layer& layer() { return layers.at(cur); }
    Grid& target() { return masking && layer().mask.w ? layer().mask : layer().img; }
    void select(int i) {
        cur = clamp(i, 0, int(layers.size()) - 1);
        masking = false;
    }
    void add(Layer t) {
        check(layers.size() < 40, L"最多支持 40 个图层。");
        layers.insert(layers.begin() + cur + 1, move(t));
        select(cur + 1);
    }
    void editable() {
        check(!layer().locked, L"当前图层已锁定，请先解锁。");
        check(layer().visible, L"当前图层已隐藏，请先显示图层。");
    }
    P pix(int x, int y) const {
        P p = 0;
        for (auto& l : layers)
            if (l.visible)
                p = l.composite(p, x, y);
        return p;
    }
} doc;
Grid flat;
vector<unsigned char> valid;
bool previewActive = false, previewBefore = false;
P previewPixel(P p);
void resetFlat() {
    flat = Grid(doc.w, doc.h);
    valid.assign(flat.data.size(), 0);
}
void invalidate(Box area) {
    Box z = area.cut(doc.area());
    if (z.empty())
        return;
    for (int y = z.y / T; y <= (z.bottom() - 1) / T; y++)
        for (int x = z.x / T; x <= (z.right() - 1) / T; x++)
            valid[y * flat.nx + x] = 0;
}
void renderTile(int i) {
    P* dst = flat.write(i);
    fill_n(dst, N, 0);
    for (auto& l : doc.layers)
        if (l.visible && l.opacity) {
            auto s = l.img.read(i);
            if (!s && !a(l.img.base))
                continue;
            auto m = l.mask.w ? l.mask.read(i) : nullptr;
            int op = l.mask.w && !m ? mul(l.opacity, lum(l.mask.base)) : l.opacity;
            if (previewActive && !previewBefore && &l == &doc.layer()) {
                int left = i % flat.nx * T, top = i / flat.nx * T;
                for (int k = 0; k < N; k++) {
                    P q = s ? s[k] : l.img.base;
                    if (!a(q))
                        continue;
                    int amount = m ? lum(m[k]) : l.mask.w ? lum(l.mask.base) : 255;
                    if (doc.sel.has(left + k % T, top + k / T)) {
                        if (doc.masking)
                            amount = lum(previewPixel(gray(amount)));
                        else
                            q = previewPixel(q);
                    }
                    dst[k] = over(dst[k], q, mul(amount, l.opacity), l.mode);
                }
                continue;
            }
            if (!m && !s && op == 255 && a(l.img.base) == 255 && !l.mode) {
                fill_n(dst, N, l.img.base);
                continue;
            }
            for (int k = 0; k < N; k++) {
                P q = s ? s[k] : l.img.base;
                if (a(q))
                    dst[k] = over(dst[k], q, m ? mul(op, lum(m[k])) : op, l.mode);
            }
        }
    valid[i] = 1;
}
P sample(int x, int y) {
    int i = flat.idx(x, y);
    if (!valid[i])
        renderTile(i);
    return flat.read(i)[Grid::off(x, y)];
}
void bake() {
    for (int i = 0; i < int(valid.size()); i++)
        if (!valid[i])
            renderTile(i);
}
struct State {
    Doc doc;
    Str name;
};
list<State> past, future;
uint64_t serial = 0, saved = 0;
Str project, origin;
bool dirty() {
    return doc.id != saved;
}
bool pending = false;
void beginEdit(Str name) {
    check(!pending, L"上一步操作尚未完成。");
    past.push_back({doc, move(name)});
    pending = true;
}
void commit(bool repaint = true) {
    if (!pending)
        return;
    if (repaint)
        resetFlat();
    doc.id = ++serial;
    future.clear();
    pending = false;
    while (past.size() > 40)
        past.pop_front();
    while (!past.empty() && pool.top - int(pool.freeList.size()) > 21500)
        past.pop_front();
    size_t refs = 0;
    auto it = past.end();
    while (it != past.begin()) {
        --it;
        for (auto& l : it->doc.layers)
            refs += l.img.data.size() + l.mask.data.size();
        refs += it->doc.sel.mask.data.size();
        if (refs > 350000) {
            past.erase(past.begin(), next(it));
            break;
        }
    }
}
void rollback() {
    if (pending) {
        doc = move(past.back().doc);
        past.pop_back();
        pending = false;
        resetFlat();
    }
}
// Keep valid composite tiles only if all potentially contributing inputs match.
void reuseComposite(const Doc& prev) {
    if (prev.w != doc.w || prev.h != doc.h || prev.layers.size() != doc.layers.size()) {
        resetFlat();
        return;
    }
    for (size_t j = 0; j < doc.layers.size(); ++j) {
        auto& l = doc.layers[j];
        auto& old = prev.layers[j];
        if (l.visible != old.visible || l.opacity != old.opacity || l.mode != old.mode ||
            l.img.base != old.img.base || l.mask.w != old.mask.w || l.mask.base != old.mask.base) {
            fill(valid.begin(), valid.end(), 0);
            return;
        }
        for (size_t k = 0; k < valid.size(); ++k)
            if (l.img.data[k] != old.img.data[k] || (l.mask.w && l.mask.data[k] != old.mask.data[k]))
                valid[k] = 0;
    }
}
void undo(bool forward = false) {
    if (pending) {
        rollback();
        return;
    }
    auto& from = forward ? future : past;
    auto& to = forward ? past : future;
    if (from.empty())
        return;
    to.push_back({move(doc), move(from.back().name)});
    doc = move(from.back().doc);
    from.pop_back();
    reuseComposite(to.back().doc);
}
void install(Doc d, Str path = L"", bool isProject = false) {
    past.clear();
    future.clear();
    pending = false;
    doc = move(d);
    origin = path;
    project = isProject ? path : L"";
    saved = doc.id = ++serial;
    resetFlat();
}
uint64_t workingSet = 0, peakWS = 0, priv = 0, peakPriv = 0;
void memory() {
    PROCESS_MEMORY_COUNTERS_EX q{sizeof(q)};
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PPROCESS_MEMORY_COUNTERS)&q, sizeof(q))) {
        workingSet = q.WorkingSetSize;
        peakWS = q.PeakWorkingSetSize;
        priv = q.PrivateUsage;
        peakPriv = q.PeakPagefileUsage;
    }
}
bool hardWS = false, hardPriv = false;
HANDLE job;
void limitMemory() {
    HANDLE proc = GetCurrentProcess();
    hardWS = SetProcessWorkingSetSizeEx(proc, 2 * 1024 * 1024, 92000000,
                                        QUOTA_LIMITS_HARDWS_MAX_ENABLE |
                                            QUOTA_LIMITS_HARDWS_MIN_DISABLE) != 0;
    job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    info.ProcessMemoryLimit = 88000000;
    hardPriv = job &&
               SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info)) &&
               AssignProcessToJobObject(job, proc);
}

#pragma once
#include "edit.h"
HWND win = nullptr;
HINSTANCE inst = nullptr;
Grid clip;
DWORD clipSeq = 0;
struct Clipboard {
    bool opened;
    Clipboard() : opened(OpenClipboard(win) != FALSE) {}
    ~Clipboard() {
        if (opened)
            CloseClipboard();
    }
};
bool copyImage(bool merged) {
    if (merged)
        bake();
    clip = extract(merged ? flat : doc.target(), doc.sel);
    clipSeq = GetClipboardSequenceNumber();
    if (int64_t(clip.w) * clip.h > 3500000)
        return false;
    Clipboard cb;
    if (!cb.opened)
        return false;
    HGLOBAL h =
        GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(BITMAPV5HEADER) + size_t(clip.w) * clip.h * 4);
    if (!h)
        return false;
    auto head = (BITMAPV5HEADER*)GlobalLock(h);
    if (!head) {
        GlobalFree(h);
        return false;
    }
    head->bV5Size = sizeof(*head);
    head->bV5Width = clip.w;
    head->bV5Height = clip.h;
    head->bV5Planes = 1;
    head->bV5BitCount = 32;
    head->bV5Compression = BI_BITFIELDS;
    head->bV5RedMask = 0xff0000;
    head->bV5GreenMask = 0xff00;
    head->bV5BlueMask = 255;
    head->bV5AlphaMask = 0xff000000;
    head->bV5CSType = LCS_sRGB;
    for (int y = 0; y < clip.h; y++)
        clip.row(y, (P*)(head + 1) + (clip.h - y - 1) * clip.w);
    GlobalUnlock(h);
    if (!EmptyClipboard() || !SetClipboardData(CF_DIBV5, h)) {
        GlobalFree(h);
        return false;
    }
    clipSeq = GetClipboardSequenceNumber();
    return true;
}
Grid pasted() {
    if (clip.w && GetClipboardSequenceNumber() == clipSeq)
        return clip;
    Clipboard cb;
    check(cb.opened, L"剪贴板暂时无法访问。");
    HANDLE h = GetClipboardData(CF_DIB);
    if (!h)
        h = GetClipboardData(CF_DIBV5);
    check(h != nullptr, L"剪贴板中没有可用的位图。");
    auto q = (BITMAPINFOHEADER*)GlobalLock(h);
    check(q != nullptr, L"无法读取位图。");
    struct Unlock {
        HANDLE h;
        ~Unlock() { GlobalUnlock(h); }
    } lock{h};
    auto n = GlobalSize(h);
    check(n >= 40 && q->biSize >= 40 && (q->biBitCount == 24 || q->biBitCount == 32) &&
              (q->biCompression == BI_RGB || q->biCompression == BI_BITFIELDS) && q->biHeight != INT_MIN,
          L"暂不支持此剪贴板格式。");
    int w = q->biWidth, ht = abs(q->biHeight), step = q->biBitCount / 8;
    dimensions(w, ht);
    size_t offset = size_t(q->biSize) + (q->biCompression == BI_BITFIELDS && q->biSize == 40 ? 12 : 0),
           stride = (w * step + 3) & ~3;
    check(offset + stride * ht <= n && stride * ht <= 30000000,
          L"剪贴板图像过大或不完整，请使用打开或置入。");
    Grid out(w, ht);
    bool alphaUsed = false;
    out.each(out.area(), [&](int x, int y, P& p) {
        BYTE* ptr = (BYTE*)q + offset + (q->biHeight > 0 ? ht - y - 1 : y) * stride + x * step;
        p = rgb(ptr[2], ptr[1], ptr[0], step == 4 ? ptr[3] : 255);
        if (a(p))
            alphaUsed = true;
    });
    if (!alphaUsed)
        out.each(out.area(), [](int, int, P& p) { p |= 0xff000000; });
    return out;
}
void place(Grid im, Str name) {
    auto z = doc.sel.box(doc.area());
    int x = z.x + (z.w - im.w) / 2, y = z.y + (z.h - im.h) / 2;
    beginEdit(L"置入图层");
    Layer l(name, doc.w, doc.h);
    l.img = (im.w == doc.w && im.h == doc.h) ? move(im) : shifted(im, x, y, doc.w, doc.h);
    doc.add(move(l));
    doc.sel = {};
    commit();
}
struct Buffer {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ prev = nullptr;
    P* ptr = nullptr;
    int w = 0, h = 0;
    void release() {
        if (dc) {
            SelectObject(dc, prev);
            DeleteObject(bmp);
            DeleteDC(dc);
            dc = nullptr;
        }
    }
    ~Buffer() { release(); }
    void make(int W, int H) {
        if (dc && w == W && h == H)
            return;
        release();
        w = W;
        h = H;
        BITMAPINFO bi{};
        auto& head = bi.bmiHeader;
        head.biSize = sizeof(head);
        head.biWidth = w;
        head.biHeight = -h;
        head.biPlanes = 1;
        head.biBitCount = 32;
        head.biCompression = BI_RGB;
        dc = CreateCompatibleDC(nullptr);
        bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&ptr, nullptr, 0);
        check(dc && bmp, L"显示缓冲区不足，请缩小窗口。");
        prev = SelectObject(dc, bmp);
        SetBkMode(dc, TRANSPARENT);
    }
};
Str typeface = L"微软雅黑";
bool bold = false;
// GDI measures the same face and tracking used by renderType. Keep UTF-16
// offsets for the native EDIT control, including its extra CR per newline.
struct PointMap {
    struct Line {
        int begin;
        vector<int> offsets;
        int top = 0, left = 0, height = 1, baseline = 0, breaks = 0;
    };
    vector<Line> lines;
    int step = 1, height = 1;
    void measure(HDC dc, const TypeSpec& s) {
        lines.clear();
        if (!s.pointText())
            return;
        TEXTMETRICW tm{};
        check(GetTextMetricsW(dc, &tm), L"无法测量文字。");
        height = tm.tmHeight;
        step = height + s.leading;
        for (size_t pos = 0; pos <= s.content.size();) {
            auto end = s.content.find(L'\n',pos);
            if (end == Str::npos)
                end = s.content.size();
            int n = int(end-pos);
            Line line{int(pos),vector<int>(n+1)};
            line.breaks = int(lines.size());
            line.top = line.breaks*step;
            line.height = height;
            SIZE sz{};
            if (n)
                check(GetTextExtentExPointW(dc, s.content.data()+pos, n, INT_MAX, nullptr,
                    line.offsets.data()+1,&sz), L"无法测量字距。");
            lines.push_back(move(line));
            pos = end+1;
        }
    }
    P colorAt(const TypeSpec& s, int x, int y) const {
        if (lines.empty() || s.inks.empty())
            return s.ink;
        auto& line = lines[min(int(lines.size())-1, (y-s.y)/step)];
        if (line.offsets.size() < 2)
            return s.ink;
        int i = int(upper_bound(line.offsets.begin(),line.offsets.end(), x-s.x) - line.offsets.begin());
        i = line.begin + clamp(i-1,0,int(line.offsets.size())-2);
        return alpha(s.inks[i],a(s.ink));
    }
    int hit(const TypeSpec& s, int x, int y, bool extend) const {
        if (lines.empty())
            return -1;
        int row = 0;
        while (row+1 < int(lines.size()) && y-s.y >= lines[row+1].top)
            ++row;
        auto& line = lines[row];
        x -= line.left;
        if (!extend && (y < s.y || y >= s.y+line.top+line.height+s.leading || x < s.x-3 ||
                        x > s.x+line.offsets.back()+4))
            return -1;
        int i = 0;
        while (i+1 < int(line.offsets.size()) && (x-s.x)*2 >= line.offsets[i]+line.offsets[i+1])
            ++i;
        if (i && i+1 < int(line.offsets.size()) && IS_LOW_SURROGATE(s.content[line.begin+i]))
            ++i;
        return line.begin+i+line.breaks;
    }
};
#include "type_layout.h"
Grid renderType(const TypeSpec& t, PointMap* liveMap = nullptr) {
    if (t.styled() || (t.paragraphWidth && t.content.find(L"\\n")==Str::npos)) {
        PointMap lines;
        return layoutType(t,liveMap ? *liveMap : lines);
    }
    Grid img(doc.w, doc.h);
    Str str = t.content;
    for (size_t i = 0; (i = str.find(L"\\n", i)) != Str::npos; i++)
        str.replace(i, 2, L"\n");
    Buffer buf;
    buf.make(min(doc.w, 2048), min(doc.h, 192));
    HFONT font = CreateFontW(-t.size, 0, 0, 0, t.bold ? 700 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, t.face.c_str());
    check(font != nullptr, L"无法创建字体。");
    struct FontScope {
        HDC dc;
        HFONT font;
        HGDIOBJ prev;
        ~FontScope() {
            SelectObject(dc, prev);
            DeleteObject(font);
        }
    } scope{buf.dc, font, SelectObject(buf.dc, font)};
    SetTextColor(buf.dc, RGB(255, 255, 255));
    const bool paragraph = t.paragraphWidth > 0;
    if (t.tracking)
        SetTextCharacterExtra(buf.dc, t.tracking);
    PointMap map;
    auto& positions = liveMap ? *liveMap : map;
    if (liveMap || !t.inks.empty()) {
        check(t.inks.empty() || (t.inks.size() == t.content.size() && t.pointText()), L"局部字色无效。");
        positions.measure(buf.dc, t);
    }
    UINT flags = DT_NOPREFIX;
    if (paragraph) {
        flags |= DT_WORDBREAK;
        if (t.paragraphAlign == 1)
            flags |= DT_CENTER;
        else if (t.paragraphAlign == 2)
            flags |= DT_RIGHT;
    }
    RECT rc{0, 0, t.paragraphWidth, 0};
    DrawTextW(buf.dc, str.c_str(), -1, &rc, DT_CALCRECT | flags);
    const int right = paragraph ? t.paragraphWidth : int(rc.right) + t.size;
    // Extra leading uses explicit baselines. Keep the original DrawText layout for older recipes.
    vector<Str> lines;
    TEXTMETRICW metrics{};
    int lineStep = 0;
    if (t.leading) {
        check(GetTextMetricsW(buf.dc, &metrics) != 0, L"无法测量行高。");
        lineStep = metrics.tmHeight + t.leading;
        for (size_t pos = 0; pos <= str.size();) {
            auto end = str.find(L'\n', pos);
            if (end == Str::npos)
                end = str.size();
            if (pos == end)
                lines.emplace_back();
            while (pos < end) {
                int n = int(end - pos);
                if (paragraph) {
                    SIZE size{};
                    check(GetTextExtentExPointW(buf.dc, str.data() + pos, n, right, &n, nullptr, &size) != 0,
                          L"无法测量文字宽度。");
                    n = max(1, n);
                    if (pos + n < end && IS_HIGH_SURROGATE(str[pos + n - 1]) && IS_LOW_SURROGATE(str[pos + n]))
                        n = n > 1 ? n - 1 : 2;
                }
                lines.push_back(str.substr(pos, n));
                pos += n;
            }
            pos = end + 1;
        }
        rc.bottom = int(lines.size()) * lineStep;
    }
    int x = t.x, y = t.y;
    for (int j = max(0, y); j < min(doc.h, y + int(rc.bottom) + 10); j += buf.h)
        for (int i = max(0, x); i < min(doc.w, x + right); i += buf.w) {
            GdiFlush();
            fill_n(buf.ptr, buf.w * buf.h, 0);
            RECT z{x - i, y - j, x - i + right, y - j + rc.bottom + 10};
            if (!lineStep)
                DrawTextW(buf.dc, str.c_str(), -1, &z, paragraph ? flags : flags | DT_NOCLIP);
            else
                for (int k = max(0, (j - y) / lineStep); k < int(lines.size()) && y + k * lineStep < j + buf.h; ++k) {
                    RECT line{x - i, y + k * lineStep - j, x - i + right, y + (k + 1) * lineStep - j};
                    DrawTextW(buf.dc, lines[k].c_str(), -1, &line, (flags & ~DT_WORDBREAK) | DT_SINGLELINE);
                }
            GdiFlush();
            for (int yy = j; yy < min(img.h, j + buf.h); ++yy)
                for (int xx = i; xx < min(img.w, i + buf.w); ++xx) {
                    int v = mul(lum(buf.ptr[(yy - j) * buf.w + xx - i]), a(t.ink));
                    if (v)
                        img.put(xx, yy, alpha(positions.colorAt(t,xx,yy), v));
                }
        }
    img.type = make_shared<TypeSpec>(t);
    return img;
}
void setType(TypeSpec spec, bool replace) {
    check(!spec.content.empty() && !spec.face.empty(), L"请输入文字和字体。");
    check(spec.tracking >= 0 && spec.tracking <= 300 && spec.leading >= 0 && spec.leading <= 1500 &&
              spec.paragraphWidth >= 0 && spec.paragraphWidth <= 16384 && spec.paragraphAlign >= 0 &&
              spec.paragraphAlign <= 2, L"文字段落参数无效。");
    if (replace) {
        doc.editable();
        check(doc.layer().img.type != nullptr, L"该图层没有可编辑文字。");
    }
    auto next = renderType(spec);
    beginEdit(replace ? L"编辑文字" : L"文字图层");
    try {
        if (!replace)
            doc.add(Layer(spec.content.substr(0, 26), doc.w, doc.h));
        else if (doc.layer().name == doc.layer().img.type->content.substr(0, 26))
            doc.layer().name = spec.content.substr(0, 26);
        doc.layer().img = move(next);
        doc.masking = false;
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}
void addText(int x, int y, Str str) {
    if (!str.empty())
        setType({str, typeface, x, y, fontSize, bold, alpha(fg, opacity())}, false);
}
Doc demo() {
    Doc d;
    d.w = 1440;
    d.h = 960;
    auto layer = [&](Str name) -> Grid& {
        d.layers.emplace_back(name, d.w, d.h);
        return d.layers.back().img;
    };
    auto& sky = layer(L"暮色 · 天光");
    sky.each(d.area(), [](int x, int y, P& p) {
        double v = y / 960., t = min(1., v / .63);
        P c = t < .54 ? mix(0xff263966, 0xffbc90ac, rnd(t / .54 * 255))
                      : mix(0xffbc90ac, 0xffffce93, rnd((t - .54) / .46 * 255));
        double glow = max(0., 1. - hypot(x - 964., y - 366.) / 520);
        p = mix(c, 0xffffb475, rnd(138 * glow * glow));
    });
    auto& sun = layer(L"落日与流云");
    sun.each({0, 40, d.w, 520}, [](int x, int y, P& p) {
        double dist = hypot(x - 964., y - 366.);
        if (dist < 130)
            p = alpha(0xfffff0bf, sat(rnd(255 * (130 - dist))));
        for (int k = 0; k < 6; k++) {
            double u = x - (k % 2 ? 1070 : 320) - sin(k * 8.) * 195,
                   v = y - 165 - k * 47 + 8 * sin(.006 * x + k);
            double f = 1. - abs(v) / (5 + k % 3 * 3) - abs(u) / 360;
            if (f > 0)
                p = over(p, 0xffffcdaf, rnd(108 * f));
        }
    });
    auto noise = [](int x, int y) {
        unsigned t = unsigned(x) * 1597334677u + unsigned(y) * 3812015801u;
        t = (t ^ (t >> 15)) * 2246822519u;
        return ((t ^ (t >> 13)) & 65535) / 65535.;
    };
    for (int k = 0; k < 3; k++) {
        auto& hill = layer(k == 0 ? L"远山" : k == 1 ? L"山脊" : L"近岸");
        P colors[] = {0xffac7489, 0xff805d81, 0xff514871};
        for (int x = 0; x < d.w; x++) {
            double h = 376 + k * 87 + 65 * sin(x * .006 + k * 2) + 31 * sin(x * .015 + k) +
                       11 * sin(x * .042 + k) + 5 * sin(x * .082) + noise(x, k) * 4;
            if (k == 2)
                h += 25 * sin(.009 * x);
            for (int y = int(h); y < 639; y++)
                hill.put(x, y, mix(colors[k], 0xffec9e92, sat(rnd((y - h) * .45))));
        }
    }
    auto& water = layer(L"湖面 · 倒影");
    water.each({0, 631, d.w, 329}, [&](int x, int y, P& p) {
        double k = (y - 631.) / 330, shift = sin(y * 87.7) * 31 + sin(y * .49) * 13;
        P c = mix(0xffd78f94, 0xff374672, rnd(k * 255));
        double back = abs(x - 961. + shift * 3);
        p = mix(c, 0xffffc28b, rnd(168 * max(0., 1 - back / 480) * (1 - k)));
        if (abs(x - 966. + shift) < (28 + 120 * k) * noise(y / 2, 8) && noise(y, 7) > .48)
            p = mix(p, 0xffffdd94, rnd(234 * (1 - k)));
        else if (noise(x / 66, y) > .93)
            p = mix(p, 0xffffb894, 55);
    });
    auto& forest = layer(L"松林剪影");
    for (int x = 0; x < d.w; x++) {
        double cut = min(1., min(x / 685., (1440. - x) / 400.));
        int v = rnd(653 + 315 * cut + 23 * sin(x * .016) + 12 * sin(x * .045));
        for (int y = v; y < d.h; y++)
            forest.put(x, y, 0xff17253f);
        if (noise(x, 19) < .056) {
            int h = rnd((1. - cut * .86) * (102 + 410 * noise(x, 12)));
            for (int j = 0; j < h + 12; j++) {
                int wide = int(1 + (.12 * j) * (1 - ((j / 14) % 3) * .13) * (.56 + noise(j, x) * .65));
                for (int i = -wide; i <= wide; i++)
                    forest.put(x + i, v - h + j + abs(i) / 2, 0xff17253f);
            }
        }
    }
    auto& birds = layer(L"飞鸟");
    for (int k = 0; k < 6; k++) {
        int x = 540 + k * 51, y = 227 + int(44 * sin(k * 1.3)), w = 8 + int(noise(k, 3) * 17);
        for (int i = -w; i <= w; i++) {
            double t = abs(i) / double(w);
            int top = y + int(i * .17 - 10 * sin(2 * t));
            for (int j = 0; j <= int((1 - t) * 4); j++)
                birds.put(x + i, top + j, 0xff3a304e);
        }
    }
    d.select(int(d.layers.size()) - 1);
    return d;
}

#pragma once
#include "core.h"
Str lower(Str t) {
    for (auto& c : t)
        c = towlower(c);
    return t;
}
Str ext(const Str& name) {
    auto i = name.find_last_of(L'.');
    return i == Str::npos ? L"" : lower(name.substr(i));
}
Str leaf(const Str& name) {
    return name.substr(name.find_last_of(L"\\/") + 1);
}
Str stem(Str name) {
    name = leaf(name);
    return name.substr(0, name.find_last_of(L'.'));
}
template <class T> struct Com {
    T* obj = nullptr;
    ~Com() {
        if (obj)
            obj->Release();
    }
    operator T*() const { return obj; }
    T** out() { return &obj; }
    T* operator->() { return obj; }
};
IWICImagingFactory* wic = nullptr;
void ok(HRESULT s) {
    check(SUCCEEDED(s), L"图像编解码失败。请检查文件格式、剩余空间或缩小图像尺寸。");
}
Doc readBitmap(const Str& path) {
    Com<IWICBitmapDecoder> dec;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> conv;
    ok(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                      WICDecodeMetadataCacheOnDemand, dec.out()));
    ok(dec->GetFrame(0, frame.out()));
    UINT w, h;
    ok(frame->GetSize(&w, &h));
    dimensions(w, h);
    ok(wic->CreateFormatConverter(conv.out()));
    ok(conv->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                        WICBitmapPaletteTypeCustom));
    Doc d;
    d.w = w;
    d.h = h;
    d.layers.emplace_back(stem(path), w, h);
    auto& im = d.layer().img;
    vector<P> rows(w * 16);
    for (UINT y = 0; y < h; y += 16) {
        int n = min(16, int(h - y));
        WICRect z{0, int(y), int(w), n};
        ok(conv->CopyPixels(&z, w * 4, w * 4 * n, (BYTE*)rows.data()));
        for (int j = 0; j < n; j++)
            for (int x = 0; x < int(w); x += T)
                copy_n(&rows[j * w + x], min(T, int(w) - x),
                       im.write(im.idx(x, y + j)) + Grid::off(x, y + j));
    }
    return d;
}
namespace studio { inline P lookPixel(P, int, int); }
void writeBitmap(Str path, Str suffix, int quality, const Doc* isolated = nullptr,
                 int recipe = -1, int amount = 100) {
    const Doc& image = isolated ? *isolated : doc;
    bool jpg = suffix == L".jpg" || suffix == L".jpeg", bmp = suffix == L".bmp",
         tif = suffix == L".tif" || suffix == L".tiff";
    check(jpg || bmp || tif || suffix == L".png", L"导出扩展名应为 .png、.jpg、.bmp 或 .tif。");
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> encoder;
    Com<IWICBitmapFrameEncode> frame;
    Com<IPropertyBag2> opts;
    ok(wic->CreateStream(stream.out()));
    ok(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    ok(wic->CreateEncoder(jpg   ? GUID_ContainerFormatJpeg
                          : bmp ? GUID_ContainerFormatBmp
                          : tif ? GUID_ContainerFormatTiff
                                : GUID_ContainerFormatPng,
                          nullptr, encoder.out()));
    ok(encoder->Initialize(stream, WICBitmapEncoderNoCache));
    ok(encoder->CreateNewFrame(frame.out(), opts.out()));
    if (jpg && opts) {
        PROPBAG2 prop{};
        prop.pstrName = const_cast<wchar_t*>(L"ImageQuality");
        VARIANT v{};
        v.vt = VT_R4;
        v.fltVal = quality / 100.f;
        ok(opts->Write(1, &prop, &v));
    }
    ok(frame->Initialize(opts));
    ok(frame->SetSize(image.w, image.h));
    ok(frame->SetResolution(96, 96));
    WICPixelFormatGUID fmt = jpg || bmp ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
    auto want = fmt;
    ok(frame->SetPixelFormat(&fmt));
    check(fmt == want, L"编码器不支持这个像素格式。");
    if (!isolated)
        bake();
    vector<P> row(image.w);
    vector<BYTE> buf(image.w * 3);
    for (int y = 0; y < image.h; y++) {
        if (!isolated)
            flat.row(y, row.data());
        else if (image.layers.size() == 1 && !image.needsStackComposite() &&
                 image.layers[0].visible && !image.layers[0].mask.w && image.layers[0].opacity == 255)
            image.layers[0].img.row(y, row.data());
        else
            for (int x = 0; x < image.w; ++x)
                row[x] = image.pix(x,y);
        if (recipe >= 0 && amount > 0)
            for (auto& pixel : row)
                pixel = studio::lookPixel(pixel, recipe, amount);
        if (jpg || bmp) {
            for (int x = 0; x < image.w; x++) {
                P p = over(~0u, row[x]);
                buf[x * 3] = b(p);
                buf[x * 3 + 1] = g(p);
                buf[x * 3 + 2] = r(p);
            }
            ok(frame->WritePixels(1, image.w * 3, image.w * 3, buf.data()));
        } else
            ok(frame->WritePixels(1, image.w * 4, image.w * 4, (BYTE*)row.data()));
    }
    ok(frame->Commit());
    ok(encoder->Commit());
}
struct Bin {
    FILE* f = nullptr;
    int64_t length = 0;
    Bin(const Str& path, bool writing = false) {
        _wfopen_s(&f, path.c_str(), writing ? L"wb" : L"rb");
        check(f != nullptr, L"无法访问这个文件。");
        if (!writing) {
            _fseeki64(f, 0, SEEK_END);
            length = tell();
            go(0);
        }
    }
    ~Bin() {
        if (f)
            fclose(f);
    }
    int64_t tell() { return _ftelli64(f); }
    void go(int64_t p) {
        check(p >= 0 && (!length || p <= length) && _fseeki64(f, p, SEEK_SET) == 0,
              L"PSD 文件偏移无效。");
    }
    void skip(int64_t n) { go(tell() + n); }
    void get(void* p, size_t n) { check(fread(p, 1, n, f) == n, L"PSD 文件数据不完整。"); }
    void put(const void* p, size_t n) { check(fwrite(p, 1, n, f) == n, L"无法写入，请检查磁盘空间。"); }
    void close() {
        int status = fclose(f);
        f = nullptr;
        check(!status, L"文件写入失败。");
    }
    unsigned byte() {
        unsigned char t;
        get(&t, 1);
        return t;
    }
    unsigned u16() {
        auto t = byte();
        return t * 256 + byte();
    }
    unsigned u32() {
        auto t = u16();
        return t * 65536 + u16();
    }
    int64_t end() {
        auto n = u32();
        int64_t e = tell() + n;
        check(e <= length, L"PSD 数据段长度无效。");
        return e;
    }
    string str(size_t n) {
        string t(n, ' ');
        get(t.data(), n);
        return t;
    }
    void one(unsigned x) {
        unsigned char c = x;
        put(&c, 1);
    }
    void two(unsigned x) {
        one(x >> 8);
        one(x);
    }
    void four(unsigned x) {
        two(x >> 16);
        two(x);
    }
    void tag(const char* p) { put(p, 4); }
    int64_t mark() {
        auto p = tell();
        four(0);
        return p;
    }
    void patch(int64_t p) {
        auto e = tell();
        go(p);
        four(unsigned(e - p - 4));
        go(e);
    }
};
#include "psd_zip.h"
void packRow(const vector<BYTE>& raw, vector<BYTE>& enc) {
    enc.clear();
    int n = int(raw.size()), i = 0;
    while (i < n) {
        int j = i + 1;
        while (j < n && j - i < 128 && raw[j] == raw[i])
            j++;
        if (j - i >= 3) {
            enc.push_back(BYTE(257 - (j - i)));
            enc.push_back(raw[i]);
            i = j;
            continue;
        }
        int start = i++;
        while (i < n && i - start < 128) {
            if (i + 2 < n && raw[i] == raw[i + 1] && raw[i] == raw[i + 2])
                break;
            i++;
        }
        enc.push_back(BYTE(i - start - 1));
        enc.insert(enc.end(), raw.begin() + start, raw.begin() + i);
    }
}
// rxTx is private layer metadata. The standard pixel channels are always the source of truth.
// A raster fingerprint prevents applying a stale recipe after editing in another application.
uint64_t typeFingerprint(const Grid& im) {
    uint64_t hash = uint64_t(im.w) << 32 | im.h;
    for (int k = 0; k < int(im.data.size()); ++k) {
        const P* p = im.read(k);
        if (!p && im.base == 0)
            continue;
        int w = min(T, im.w - k % im.nx * T), h = min(T, im.h - k / im.nx * T);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                P q = p ? p[y * T + x] : im.base;
                if (q) {
                    hash = (hash ^ unsigned(k * N + y * T + x)) * 1099511628211ull;
                    hash = (hash ^ q) * 1099511628211ull;
                }
            }
    }
    return hash;
}
void writeType(Bin& f, const Grid& im) {
    const auto& t = *im.type;
    auto hash = typeFingerprint(im);
    f.tag("8BIM");
    f.tag("rxTx");
    auto length = f.mark();
    bool rich = !t.inks.empty();
    bool spacing = t.styled() || rich || t.tracking || t.leading;
    f.four(t.styled() ? 5 : rich ? 4 : spacing ? 3 : t.paragraphWidth ? 2 : 1);
    f.four(unsigned(hash >> 32));
    f.four(unsigned(hash));
    f.four(t.x);
    f.four(t.y);
    f.four(t.size);
    f.four(t.bold);
    f.four(t.ink);
    if (t.paragraphWidth || spacing) {
        f.four(t.paragraphWidth);
        f.four(t.paragraphAlign);
    }
    if (spacing) {
        f.four(t.tracking);
        f.four(t.leading);
    }
    for (auto* str : {&t.face, &t.content}) {
        f.four(unsigned(str->size()));
        for (wchar_t c : *str)
            f.two(c);
    }
    if (t.styled())
        f.four(unsigned(t.inks.size()));
    if (rich) {
        check(t.inks.size() == t.content.size(), L"局部字色记录不完整。");
        for (P ink : t.inks)
            f.four(ink);
    }
    if (t.styled()) {
        check(t.validRuns(),L"局部排版无效。");
        auto runs = t.runs();
        f.four(unsigned(runs.size()));
        for (const auto& run : runs) {
            f.four(run.first);
            f.four(run.second.size);
            f.four(run.second.bold);
            f.four(unsigned(run.second.face.size()));
            for (auto ch : run.second.face)
                f.two(ch);
        }
    }
    if ((f.tell() - length) % 4)
        f.two(0);
    f.patch(length);
}
shared_ptr<TypeSpec> readType(Bin& f, int64_t end, uint64_t& hash) {
    if (end - f.tell() < 40)
        return {};
    auto revision = f.u32();
    if (revision < 1 || revision > 5 || end - f.tell() < 36 + (min(3u,revision) - 1) * 8)
        return {};
    auto spec = make_shared<TypeSpec>();
    hash = uint64_t(f.u32()) << 32;
    hash |= f.u32();
    spec->x = int(f.u32());
    spec->y = int(f.u32());
    spec->size = int(f.u32());
    spec->bold = f.u32() != 0;
    spec->ink = f.u32();
    if (revision >= 2) {
        spec->paragraphWidth = int(f.u32());
        spec->paragraphAlign = int(f.u32());
        if (spec->paragraphWidth < (revision == 2 ? 1 : 0) || (!spec->paragraphWidth && spec->paragraphAlign) || spec->paragraphWidth > 16384 ||
            spec->paragraphAlign < 0 || spec->paragraphAlign > 2)
            return {};
    }
    if (revision >= 3) {
        spec->tracking = int(f.u32());
        spec->leading = int(f.u32());
        if (spec->tracking < 0 || spec->tracking > 300 || spec->leading < 0 || spec->leading > 1500)
            return {};
    }
    if (spec->x < -65536 || spec->x > 65536 || spec->y < -65536 || spec->y > 65536 || spec->size < 1 ||
        spec->size > 1500)
        return {};
    for (auto* str : {&spec->face, &spec->content}) {
        if (end - f.tell() < 4)
            return {};
        unsigned n = f.u32();
        if (!n || n > 1024 || end - f.tell() < 2 * n)
            return {};
        for (unsigned i = 0; i < n; ++i) {
            auto ch = wchar_t(f.u16());
            if (!ch)
                return {};
            str->push_back(ch);
        }
    }
    if (revision == 4) {
        if (!spec->pointText() || end - f.tell() < int64_t(4*spec->content.size()))
            return {};
        for (size_t i = 0; i < spec->content.size(); ++i)
            spec->inks.push_back(f.u32());
    }
    if (revision == 5) {
        if (end-f.tell()<8)
            return {};
        auto n = f.u32();
        if ((n && n != spec->content.size()) || end-f.tell() < 4LL*n+4)
            return {};
        for (unsigned i=0; i<n; ++i)
            spec->inks.push_back(f.u32());
        unsigned count = f.u32();
        if (count > spec->content.size())
            return {};
        for (unsigned i=0; i<count; ++i) {
            if (end-f.tell()<16)
                return {};
            unsigned len=f.u32(), pixels=f.u32(), heavy=f.u32(), size=f.u32();
            if (!len || len > spec->content.size()-spec->letters.size() || !pixels || pixels>1500 ||
                heavy>1 || !size || size>=LF_FACESIZE || end-f.tell()<2LL*size)
                return {};
            LetterStyle font{L"",int(pixels),bool(heavy)};
            for (unsigned k=0;k<size;++k) {
                auto c=f.u16();
                if (!c)
                    return {};
                font.face.push_back(wchar_t(c));
            }
            spec->letters.insert(spec->letters.end(),len,font);
        }
        if (!spec->validRuns())
            return {};
    }
    return spec;
}
// PSD section dividers surround contiguous, single-level pass-through groups.
struct PsdEntry {
    const Layer* layer;
    int divider;
};
vector<PsdEntry> structuredLayers(const Doc& d) {
    check(!d.hasStyles() && !d.hasExposure(), L"请先移除颜色叠加和曝光调整，或使用 PSD 像素副本。");
    check(int64_t(d.w)*d.h*d.layers.size() <= 24000000, L"超过分层预览核对上限，请用 RXP 保留结构。");
    vector<PsdEntry> entries;
    vector<Str> names;
    for (int i = 0; i < int(d.layers.size()); ++i) {
        const auto& l = d.layers[i];
        check(!l.mode, L"结构副本仅支持正常混合模式。");
        bool first = i == 0 || d.layers[i-1].group != l.group;
        check(!l.clipped || !first, L"剪贴层与基底需要位于同一组。");
        if (!l.group.empty() && first) {
            check(find(names.begin(),names.end(),l.group) == names.end(), L"同组图层需连续排列才能导出 PSD 结构。");
            names.push_back(l.group);
            entries.push_back({&l,3});
        }
        entries.push_back({&l,0});
        if (!l.group.empty() && (i+1 == int(d.layers.size()) || d.layers[i+1].group != l.group))
            entries.push_back({&l,1});
    }
    return entries;
}
void writePSD(const Str& path, bool structured = false) {
    vector<Layer> flattened;
    if (!structured && (doc.needsStackComposite() || doc.hasGroups())) {
        bake();
        flattened.emplace_back(L"合成图", doc.w, doc.h);
        flattened.front().img = flat;
    }
    vector<PsdEntry> layers;
    if (structured)
        layers = structuredLayers(doc);
    else
        for (auto& l : flattened.empty() ? doc.layers : flattened)
            layers.push_back({&l,0});
    Bin f(path, true);
    f.tag("8BPS");
    f.two(1);
    f.four(0);
    f.two(0);
    f.two(4);
    f.four(doc.h);
    f.four(doc.w);
    f.two(8);
    f.two(3);
    f.four(0);
    f.four(0);
    auto outer = f.mark(), info = f.mark();
    f.two(-int(layers.size()));
    vector<int64_t> channelSizes;
    size_t chanIndex = 0;
    for (auto [source, divider] : layers) {
        Layer marker;
        if (divider) {
            marker.name = divider == 3 ? L"</Layer group>" : source->group;
            marker.visible = divider == 3 || !source->groupHidden;
        }
        const auto& l = divider ? marker : *source;
        f.four(0);
        f.four(0);
        f.four(divider ? 0 : doc.h);
        f.four(divider ? 0 : doc.w);
        f.two(l.mask.w ? 5 : 4);
        for (int c : {0, 1, 2, -1, -2}) {
            if (c == -2 && !l.mask.w)
                break;
            f.two(c);
            if (divider)
                f.four(2);
            else
                channelSizes.push_back(f.mark());
        }
        f.tag("8BIM");
        f.tag(keys[l.mode]);
        f.one(l.opacity);
        f.one(l.clipped ? 1 : 0);
        f.one((l.visible ? 0 : 2) | (l.locked ? 1 : 0));
        f.one(0);
        auto len = f.mark();
        if (l.mask.w) {
            f.four(20);
            f.four(0);
            f.four(0);
            f.four(doc.h);
            f.four(doc.w);
            f.one(lum(l.mask.base));
            f.one(0);
            f.two(0);
        } else
            f.four(0);
        f.four(0);
        Str n = l.name.substr(0, 120);
        f.one(unsigned(n.size()));
        for (wchar_t c : n)
            f.one(c < 128 ? c : '?');
        for (int k = int(n.size()) + 1; k % 4; k++)
            f.one(0);
        f.tag("8BIM");
        f.tag("luni");
        f.four(4 + unsigned(n.size()) * 2);
        f.four(unsigned(n.size()));
        for (wchar_t c : n)
            f.two(c);
        if (divider) {
            f.tag("8BIM");
            f.tag("lsct");
            f.four(divider == 3 ? 4 : 12);
            f.four(divider);
            if (divider != 3) {
                f.tag("8BIM");
                f.tag("pass");
            }
        }
        if (l.img.type)
            writeType(f, l.img);
        f.patch(len);
    }
    vector<P> row(doc.w);
    vector<BYTE> buf(doc.w), packed;
    vector<uint16_t> lengths;
    auto plane = [&](const Grid& im, int c, bool matte) {
        for (int y = 0; y < doc.h; y++) {
            im.row(y, row.data());
            for (int x = 0; x < doc.w; x++) {
                P p = row[x];
                if (matte && c != -1)
                    p = over(~0u, p);
                buf[x] = c == 0 ? r(p) : c == 1 ? g(p) : c == 2 ? b(p) : c == -1 ? a(p) : lum(p);
            }
            packRow(buf, packed);
            lengths.push_back(uint16_t(packed.size()));
            f.put(packed.data(), packed.size());
        }
    };
    auto startRle = [&](int n) {
        lengths.clear();
        f.two(1);
        auto table = f.tell();
        lengths.resize(doc.h * n);
        f.put(lengths.data(), lengths.size() * 2);
        lengths.clear();
        return table;
    };
    auto finishRle = [&](int64_t table) {
        auto end = f.tell();
        f.go(table);
        for (auto len : lengths)
            f.two(len);
        f.go(end);
    };
    for (auto [source, divider] : layers) {
        if (divider) {
            for (int channel = 0; channel < 4; ++channel)
                f.two(0);
            continue;
        }
        const auto& l = *source;
        for (int c : {0, 1, 2, -1, -2}) {
            if (c == -2 && !l.mask.w)
                break;
            auto start = f.tell(), table = startRle(1);
            plane(c == -2 ? l.mask : l.img, c, false);
            finishRle(table);
            auto end = f.tell();
            f.go(channelSizes[chanIndex++]);
            f.four(unsigned(end - start));
            f.go(end);
        }
    }
    if (f.tell() % 2)
        f.one(0);
    f.patch(info);
    f.four(0);
    f.patch(outer);
    bake();
    auto table = startRle(4);
    for (int c : {0, 1, 2, -1})
        plane(flat, c, true);
    finishRle(table);
    f.close();
}
bool compatibility = false;
struct PsdReport {
    int bits = 8, mode = 3, groupMarkers = 0, clipLayers = 0, zipChannels = 0;
    bool fallback = false, limited = false, hasICC = false, editableClipping = false, editableGroups = false;
};
PsdReport psdReport;
struct Rec {
    int divider = 0;
    shared_ptr<TypeSpec> type;
    uint64_t hash = 0;
    Box z, m;
    vector<pair<int, unsigned>> chan;
    int base = 255;
    bool disabled = false;
};
Box psdBox(Bin& f) {
    int top = f.u32(), left = f.u32(), bottom = f.u32(), right = f.u32();
    check(left >= -65536 && top >= -65536 && right <= 65536 && bottom <= 65536 && left <= right &&
              top <= bottom,
          L"图层范围过大。");
    Box z{left, top, right - left, bottom - top};
    if (!z.empty())
        dimensions(z.w, z.h);
    return z;
}
void psdPlane(Bin& f, Grid& im, Box z, int c, int comp, const uint16_t* sizes,
              PsdZip* zip = nullptr, int64_t end = INT64_MAX) {
    vector<BYTE> line(z.w), enc, scratch;
    for (int y = 0; y < z.h; y++) {
        if (zip)
            zip->row(line, 8, comp == 3, scratch);
        else if (!comp) {
            check(z.w <= end - f.tell(), L"PSD 原始行数据超出通道范围。");
            f.get(line.data(), z.w);
        } else {
            int n = sizes[y];
            check(n <= end - f.tell(), L"PSD RLE 数据超出通道范围。");
            enc.resize(n);
            f.get(enc.data(), n);
            int k = 0;
            for (int j = 0; j < n;) {
                int s = (int8_t)enc[j++];
                if (s == -128)
                    continue;
                int len = 1 + abs(s);
                check(k + len <= z.w && j + (s < 0 ? 1 : len) <= n, L"PSD 压缩行损坏。");
                if (s < 0)
                    fill_n(&line[k], len, enc[j++]);
                else {
                    copy_n(&enc[j], len, &line[k]);
                    j += len;
                }
                k += len;
            }
            check(k == z.w, L"PSD 解压长度不匹配。");
        }
        int yy = y + z.y;
        if (yy < 0 || yy >= im.h)
            continue;
        for (int xx = max(0, z.x); xx < min(im.w, z.right());) {
            int count = min({T - xx % T, im.w - xx, z.right() - xx});
            int sh = c < 0 ? 24 : 16 - c * 8;
            int tile = im.idx(xx, yy);
            if (!im.data[tile]) {
                int base = c == -2 ? lum(im.base) : (im.base >> sh) & 255;
                auto first = line.data() + (xx - z.x);
                if (all_of(first, first + count, [=](BYTE v) { return v == base; })) {
                    xx += count;
                    continue;
                }
            }
            P* d = im.write(tile) + Grid::off(xx, yy);
            for (int k = 0; k < count; k++, xx++) {
                int v = line[xx - z.x];
                d[k] = c == -2 ? gray(v) : ((d[k] & ~(255u << sh)) | (P(v) << sh));
            }
        }
    }
}
Doc readPSD(const Str& path) {
    Bin f(path);
    check(f.str(4) == "8BPS" && f.u16() == 1, L"仅支持标准 PSD 文件。");
    f.skip(6);
    int channels = f.u16(), h = f.u32(), w = f.u32();
    dimensions(w, h);
    check(channels >= 3 && channels <= 56 && f.u16() == 8 && f.u16() == 3,
          L"当前支持 8 位 RGB 的 PSD。");
    f.go(f.end());
    f.go(f.end());
    auto end = f.end();
    Doc d;
    d.w = w;
    d.h = h;
    bool trans = false;
    bool unverifiedClippingRecords = false;
    compatibility = false;
    psdReport = {};
    try {
        if (f.tell() < end) {
            auto info = f.end();
            check(info <= end, L"PSD 图层数据段超出范围。");
            if (f.tell() < info) {
                int count = (int16_t)f.u16();
                trans = count < 0;
                count = abs(count);
                check(count <= 120, L"图层记录数量超过上限。");
                int contentLayers = 0;
                vector<Rec> recs(count);
                for (auto& q : recs) {
                    auto z = q.z = psdBox(f);
                    int n = f.u16();
                    check(n <= 56, L"PSD 通道过多。");
                    bool alphaChannel = false;
                    for (int i = 0; i < n; i++) {
                        int c = (int16_t)f.u16();
                        unsigned len = f.u32();
                        q.chan.emplace_back(c, len);
                        alphaChannel |= c == -1;
                    }
                    check(f.str(4) == "8BIM", L"PSD 图层混合签名无效。");
                    string key = f.str(4);
                    Layer l(L"图层", w, h);
                    bool known = false;
                    for (int i = 0; i < modeCount; i++)
                        if (key == keys[i]) {
                            l.mode = i;
                            known = true;
                        }
                    if (!known)
                        compatibility = true;
                    l.opacity = f.byte();
                    int clipping = f.byte();
                    if (clipping) {
                        ++psdReport.clipLayers;
                        l.clipped = clipping == 1;
                        compatibility |= !l.clipped;
                    }
                    int flags = f.byte();
                    f.skip(1);
                    l.visible = !(flags & 2);
                    l.locked = flags & 1;
                    auto extra = f.end();
                    check(extra <= info && extra - f.tell() >= 9, L"PSD 图层附加段无效。");
                    auto maskEnd = f.end();
                    check(maskEnd <= extra, L"PSD 蒙版数据段超出范围。");
                    int64_t maskSize = maskEnd - f.tell();
                    if (maskSize >= 18) {
                        q.m = psdBox(f);
                        q.base = f.byte();
                        int flags2 = f.byte();
                        q.disabled = flags2 & 2;
                        if (flags2 || maskSize > 20)
                            compatibility = true;
                    }
                    f.go(maskEnd);
                    auto blendEnd = f.end();
                    check(blendEnd < extra, L"PSD 混合范围数据超出图层记录。");
                    bool extraBlend = blendEnd != f.tell();
                    f.go(blendEnd);
                    int len = f.byte();
                    check(len + (3 - len % 4) % 4 <= extra - f.tell(), L"PSD 图层名称数据不完整。");
                    string name = f.str(len);
                    l.name.assign(name.begin(), name.end());
                    f.skip((3 - len % 4) % 4);
                    while (f.tell() + 12 <= extra) {
                        auto signature = f.str(4);
                        string key2 = f.str(4);
                        auto pos = f.end();
                        check(pos <= extra, L"图层附加信息不完整。");
                        if (key2 == "rxTx") {
                            q.type = readType(f, pos, q.hash);
                            if (!q.type)
                                compatibility = true;
                        }
                        if (key2 == "luni") {
                            check(pos - f.tell() >= 4, L"PSD Unicode 名称数据不完整。");
                            auto length = f.u32();
                            check(2ull * length <= uint64_t(pos - f.tell()), L"PSD Unicode 名称长度无效。");
                            int len = min(120u, length);
                            l.name.clear();
                            while (len--)
                                l.name += wchar_t(f.u16());
                        }
                        if (key2 == "lsct" || key2 == "lsdk") {
                            ++psdReport.groupMarkers;
                            auto size = pos - f.tell();
                            check(!q.divider && (size == 4 || size == 12), L"组结构超出支持范围。");
                            q.divider = f.u32();
                            check(q.divider >= 1 && q.divider <= 3, L"组标记无效。");
                            if (size == 12)
                                check(f.str(4) == "8BIM" && f.str(4) == "pass", L"仅可保留穿透组。");
                            else
                                check(q.divider == 3, L"组混合方式未确认。");
                        }
                        // For clipping imports, decline unverified extra records which can change appearance.
                        if (signature != "8BIM" || (key2 != "luni" && key2 != "rxTx" && key2 != "lsct" &&
                            key2 != "lsdk" && key2 != "lyid" && key2 != "lclr" && key2 != "lyvr"))
                            extraBlend = true;
                        if (key2 == "lrFX" || key2 == "lfx2" || key2 == "TySh" ||
                            key2 == "SoLd" || key2 == "vmsk" || key2 == "SoCo" || key2 == "curv" ||
                            key2 == "levl")
                            compatibility = true;
                        f.go(pos);
                    }
                    unverifiedClippingRecords |= extraBlend || f.tell() != extra;
                    f.go(extra);
                    if (q.divider)
                        check(z.empty() && !maskSize && !q.type && !l.clipped && !l.mode && l.opacity == 255,
                              L"组蒙版或效果暂不支持。");
                    else
                        check(++contentLayers <= 40, L"图层数超过上限。");
                    if (!alphaChannel && !z.empty())
                        l.img.each(z, [](int, int, P& p) { p = 0xff000000; });
                    d.layers.push_back(move(l));
                }
                for (int i = 0; i < count; i++) {
                    auto& q = recs[i];
                    auto& l = d.layers[i];
                    for (auto [c, len] : q.chan) {
                        auto nextPos = f.tell() + len;
                        check(nextPos <= info, L"PSD 通道超出图层段。");
                        Box z = c == -2 ? q.m : q.z;
                        if (len > 2 && !z.empty() && c >= -2 && c <= 2 && !(c == -2 && q.disabled)) {
                            if (c == -2)
                                l.mask = Grid(w, h, gray(q.base));
                            int comp = f.u16();
                            check(comp <= 3, L"PSD 图层压缩类型不支持。");
                            Grid& pixels = c == -2 ? l.mask : l.img;
                            if (comp >= 2) {
                                PsdZip zip(f, nextPos);
                                psdPlane(f, pixels, z, c, comp, nullptr, &zip);
                                zip.finish(true);
                                ++psdReport.zipChannels;
                            } else {
                                vector<uint16_t> sizes(z.h);
                                if (comp == 1) {
                                    check(2ll * z.h <= nextPos - f.tell(), L"PSD RLE 行表不完整。");
                                    for (auto& size : sizes)
                                        size = f.u16();
                                }
                                psdPlane(f, pixels, z, c, comp, sizes.data(), nullptr, nextPos);
                            }
                        }
                        f.go(nextPos);
                    }
                    if (q.type) {
                        if (q.hash == typeFingerprint(l.img))
                            l.img.type = move(q.type);
                        else
                            compatibility = true;
                    }
                }
                if (psdReport.groupMarkers) {
                    vector<Layer> content;
                    int start = -1;
                    for (int i=0; i<count; ++i) {
                        auto& layer = d.layers[i];
                        int type = recs[i].divider;
                        if (type == 3) {
                            check(start == -1, L"嵌套组需要合成预览。");
                            start = int(content.size());
                        } else if (type) {
                            check(start >= 0 && start < int(content.size()) && !layer.name.empty() &&
                                  layer.name.find(wchar_t(0)) == Str::npos &&
                                  none_of(content.begin(),content.end(),[&](auto& v) { return v.group == layer.name; }),
                                  L"组边界或名称有歧义。");
                            for (int k = start; k < int(content.size()); ++k) {
                                content[k].group = layer.name;
                                content[k].groupHidden = !layer.visible;
                            }
                            start = -1;
                        } else
                            content.push_back(move(layer));
                    }
                    check(start == -1 && !content.empty(), L"组未闭合。");
                    for (int i=0; i<int(content.size()); ++i)
                        check(!content[i].clipped || (i && content[i-1].group == content[i].group),
                              L"跨组剪贴关系不支持。");
                    d.layers = move(content);
                }
            }
        }
    } catch (const Error&) {
        d.layers.clear();
        compatibility = true;
    }
    bool structured = psdReport.clipLayers || psdReport.groupMarkers;
    bool verifyClip = structured && !compatibility &&
                      !unverifiedClippingRecords &&
                      !d.layers.empty() && channels <= 4 &&
                      int64_t(w) * h * d.layers.size() <= 24000000 &&
                      all_of(d.layers.begin(), d.layers.end(), [](const Layer& layer) { return !layer.mode; });
    if (structured && !verifyClip)
        d.layers.clear();
    psdReport.limited = compatibility;
    if (d.layers.empty() || verifyClip) {
        f.go(end);
        int comp = f.u16();
        check(comp <= 3, L"无法读取 PSD 的分层数据或合成预览。");
        Layer l(L"合成图", w, h, 0xff000000);
        int n = trans && channels >= 4 ? 4 : 3;
        if (comp >= 2) {
            PsdZip zip(f, f.length);
            for (int c = 0; c < n; c++)
                psdPlane(f, l.img, d.area(), c == 3 ? -1 : c, comp, nullptr, &zip);
            vector<BYTE> row(w), scratch;
            for (int c = n; c < channels; c++)
                for (int y = 0; y < h; y++)
                    zip.row(row, 8, false, scratch);
            zip.finish(true);
            psdReport.zipChannels += n;
        } else {
            vector<uint16_t> sizes(h * channels);
            if (comp == 1)
                for (auto& size : sizes)
                    size = f.u16();
            for (int c = 0; c < n; c++)
                psdPlane(f, l.img, d.area(), c == 3 ? -1 : c, comp, &sizes[c * h], nullptr, f.length);
        }
        if (verifyClip) {
            // Test both stack orders when layout alone cannot identify the base. An editable import
            // requires agreement with the embedded preview in its stored, white-matted channels.
            auto matchesPreview = [&] {
                if (d.layers.front().clipped)
                    return false;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        P pixel = d.pix(x, y), stored = l.img.get(x, y);
                        P matte = over(~0u, pixel);
                        if (abs(a(pixel) - a(stored)) > 1 || abs(r(matte) - r(stored)) > 1 ||
                            abs(g(matte) - g(stored)) > 1 || abs(b(matte) - b(stored)) > 1)
                            return false;
                    }
                return true;
            };
            bool bottomFirst = matchesPreview();
            if (psdReport.groupMarkers && bottomFirst) {
                psdReport.editableGroups = true;
                psdReport.editableClipping = psdReport.clipLayers > 0;
                d.select(int(d.layers.size()) - 1);
                return d;
            }
            reverse(d.layers.begin(), d.layers.end());
            bool topFirst = !psdReport.groupMarkers && matchesPreview();
            if (bottomFirst != topFirst) {
                if (bottomFirst)
                    reverse(d.layers.begin(), d.layers.end());
                d.select(int(d.layers.size()) - 1);
                psdReport.editableClipping = true;
                return d;
            }
            d.layers.clear();
        }
        psdReport.fallback = true;
        if (n == 4)
            l.img.each(d.area(), [](int, int, P& p) {
                int k = a(p);
                if (k && k != 255) {
                    auto ch = [&](int v) { return sat(255 - (255 - v) * 255 / k); };
                    p = rgb(ch(r(p)), ch(g(p)), ch(b(p)), k);
                }
            });
        d.layers.push_back(move(l));
        compatibility = true;
    }
    d.select(int(d.layers.size()) - 1);
    return d;
}
#include "rxp.h"
Str uniqueSuffix() {
    GUID id;
    wchar_t buffer[40]{};
    check(SUCCEEDED(CoCreateGuid(&id)) && StringFromGUID2(id, buffer, int(size(buffer))),
          L"无法分配临时文件名。");
    return buffer;
}
struct FileRevision {
    enum State { Unavailable, Missing, Present } state = Unavailable;
    BY_HANDLE_FILE_INFORMATION info{};
};
FileRevision fileRevision(HANDLE handle) {
    FileRevision revision;
    if (GetFileInformationByHandle(handle, &revision.info) &&
        !(revision.info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        revision.state = FileRevision::Present;
    return revision;
}
FileRevision fileRevision(const Str& path) {
    FileRevision revision;
    HANDLE handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            revision.state = FileRevision::Missing;
        return revision;
    }
    revision = fileRevision(handle);
    CloseHandle(handle);
    return revision;
}
bool sameRevision(const FileRevision& expected, const FileRevision& current) {
    if (expected.state != current.state || current.state == FileRevision::Unavailable)
        return false;
    if (current.state == FileRevision::Missing)
        return true;
    const auto& a = expected.info;
    const auto& b = current.info;
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow && a.nFileSizeHigh == b.nFileSizeHigh &&
           a.nFileSizeLow == b.nFileSizeLow && CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0;
}
constexpr wchar_t projectConflict[] = L"目标文件已被其他程序修改、替换或移动，请另存为新文件。";
template<class Write> void safeReplace(const Str& path, Write write, bool noReplace = false,
                                      const FileRevision* expected = nullptr, FileRevision* written = nullptr) {
    auto split = path.find_last_of(L"\\/");
    Str tmp = (split == Str::npos ? Str() : path.substr(0, split + 1)) + L".rxps-" + uniqueSuffix() + L".tmp";
    HANDLE h =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    check(h != INVALID_HANDLE_VALUE, L"无法创建输出文件，请选择可写的文件夹。");
    CloseHandle(h);
    try {
        write(tmp);
        HANDLE output = CreateFileW(tmp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
        check(output != INVALID_HANDLE_VALUE, L"无法打开暂存输出以确认写入。");
        BOOL flushed = FlushFileBuffers(output);
        CloseHandle(output);
        check(flushed, L"暂存输出未能写入磁盘，原文件已保留。");
        auto staged = written ? fileRevision(tmp) : FileRevision{};
        if (written)
            check(staged.state == FileRevision::Present, L"无法核对暂存工程，原文件已保留。");
        if (expected)
            check(sameRevision(*expected, fileRevision(path)), projectConflict);
        bool mayReplace = !noReplace && (!expected || expected->state == FileRevision::Present);
        DWORD flags = MOVEFILE_WRITE_THROUGH | (mayReplace ? MOVEFILE_REPLACE_EXISTING : 0);
        check(MoveFileExW(tmp.c_str(), path.c_str(), flags),
              L"无法替换文件，请检查目标文件是否正在使用。");
        if (written)
            *written = staged;
    } catch (...) {
        DeleteFileW(tmp.c_str());
        throw;
    }
}
void saveFile(Str path, int quality = 92, const studio::Output* custom = nullptr,
              const FileRevision* expected = nullptr, FileRevision* written = nullptr) {
    Str suffix = ext(path);
    safeReplace(path, [&](const Str& tmp) {
        if (suffix == L".rxp")
            studio::writeProject(tmp);
        else if ((suffix == L".tif" || suffix == L".tiff") && (custom || studio::special(doc)))
            studio::writeTiff(tmp, doc, custom ? *custom : studio::outputOf(doc));
        else if (suffix == L".png" && custom)
            studio::writePNG16(tmp, doc, *custom);
        else if (suffix == L".psd")
            writePSD(tmp);
        else
            writeBitmap(tmp, suffix, quality);
    }, false, expected, written);
}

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
void writeBitmap(Str path, Str suffix, int quality) {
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
    ok(frame->SetSize(doc.w, doc.h));
    ok(frame->SetResolution(96, 96));
    WICPixelFormatGUID fmt = jpg || bmp ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
    auto want = fmt;
    ok(frame->SetPixelFormat(&fmt));
    check(fmt == want, L"编码器不支持这个像素格式。");
    bake();
    vector<P> row(doc.w);
    vector<BYTE> buf(doc.w * 3);
    for (int y = 0; y < doc.h; y++) {
        flat.row(y, row.data());
        if (jpg || bmp) {
            for (int x = 0; x < doc.w; x++) {
                P p = over(~0u, row[x]);
                buf[x * 3] = b(p);
                buf[x * 3 + 1] = g(p);
                buf[x * 3 + 2] = r(p);
            }
            ok(frame->WritePixels(1, doc.w * 3, doc.w * 3, buf.data()));
        } else
            ok(frame->WritePixels(1, doc.w * 4, doc.w * 4, (BYTE*)row.data()));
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
    f.four(1);
    f.four(unsigned(hash >> 32));
    f.four(unsigned(hash));
    f.four(t.x);
    f.four(t.y);
    f.four(t.size);
    f.four(t.bold);
    f.four(t.ink);
    for (auto* str : {&t.face, &t.content}) {
        f.four(unsigned(str->size()));
        for (wchar_t c : *str)
            f.two(c);
    }
    if ((f.tell() - length) % 4)
        f.two(0);
    f.patch(length);
}
shared_ptr<TypeSpec> readType(Bin& f, int64_t end, uint64_t& hash) {
    if (end - f.tell() < 40 || f.u32() != 1)
        return {};
    auto spec = make_shared<TypeSpec>();
    hash = uint64_t(f.u32()) << 32;
    hash |= f.u32();
    spec->x = int(f.u32());
    spec->y = int(f.u32());
    spec->size = int(f.u32());
    spec->bold = f.u32() != 0;
    spec->ink = f.u32();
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
    return spec;
}
void writePSD(const Str& path) {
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
    f.two(-int(doc.layers.size()));
    vector<int64_t> channelSizes;
    size_t chanIndex = 0;
    for (auto& l : doc.layers) {
        f.four(0);
        f.four(0);
        f.four(doc.h);
        f.four(doc.w);
        f.two(l.mask.w ? 5 : 4);
        for (int c : {0, 1, 2, -1, -2}) {
            if (c == -2 && !l.mask.w)
                break;
            f.two(c);
            channelSizes.push_back(f.mark());
        }
        f.tag("8BIM");
        f.tag(keys[l.mode]);
        f.one(l.opacity);
        f.one(0);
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
    for (auto& l : doc.layers)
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
struct Rec {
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
void psdPlane(Bin& f, Grid& im, Box z, int c, int comp, const uint16_t* sizes) {
    vector<BYTE> line(z.w), enc;
    for (int y = 0; y < z.h; y++) {
        if (!comp)
            f.get(line.data(), z.w);
        else {
            int n = sizes[y];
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
    compatibility = false;
    try {
        if (f.tell() < end) {
            auto info = f.end();
            if (f.tell() < info) {
                int count = (int16_t)f.u16();
                trans = count < 0;
                count = abs(count);
                check(count <= 40, L"图层数量超过上限。");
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
                    f.skip(4);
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
                    if (f.byte())
                        compatibility = true;
                    int flags = f.byte();
                    f.skip(1);
                    l.visible = !(flags & 2);
                    l.locked = flags & 1;
                    auto extra = f.end();
                    auto maskEnd = f.end();
                    if (maskEnd >= f.tell() + 18) {
                        q.m = psdBox(f);
                        q.base = f.byte();
                        int flags2 = f.byte();
                        q.disabled = flags2 & 2;
                        if (flags2)
                            compatibility = true;
                    }
                    f.go(maskEnd);
                    f.go(f.end());
                    int len = f.byte();
                    string name = f.str(len);
                    l.name.assign(name.begin(), name.end());
                    f.skip((3 - len % 4) % 4);
                    while (f.tell() + 12 <= extra) {
                        f.skip(4);
                        string key2 = f.str(4);
                        auto pos = f.end();
                        check(pos <= extra, L"图层附加信息不完整。");
                        if (key2 == "rxTx") {
                            q.type = readType(f, pos, q.hash);
                            if (!q.type)
                                compatibility = true;
                        }
                        if (key2 == "luni") {
                            int len = min(120u, f.u32());
                            l.name.clear();
                            while (len--)
                                l.name += wchar_t(f.u16());
                        }
                        if (key2 == "lsct" || key2 == "lrFX" || key2 == "lfx2" || key2 == "TySh" ||
                            key2 == "SoLd" || key2 == "vmsk" || key2 == "SoCo" || key2 == "curv" ||
                            key2 == "levl")
                            compatibility = true;
                        f.go(pos);
                    }
                    f.go(extra);
                    if (!alphaChannel && !z.empty())
                        l.img.each(z, [](int, int, P& p) { p = 0xff000000; });
                    d.layers.push_back(move(l));
                }
                for (int i = 0; i < count; i++) {
                    auto& q = recs[i];
                    auto& l = d.layers[i];
                    for (auto [c, len] : q.chan) {
                        auto nextPos = f.tell() + len;
                        Box z = c == -2 ? q.m : q.z;
                        if (len > 2 && !z.empty() && c >= -2 && c <= 2 && !(c == -2 && q.disabled)) {
                            if (c == -2)
                                l.mask = Grid(w, h, gray(q.base));
                            int comp = f.u16();
                            check(comp < 2, L"该图层使用了 ZIP 压缩。");
                            vector<uint16_t> sizes(z.h);
                            if (comp)
                                for (auto& n : sizes)
                                    n = f.u16();
                            psdPlane(f, c == -2 ? l.mask : l.img, z, c, comp, sizes.data());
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
            }
        }
    } catch (const Error&) {
        d.layers.clear();
        compatibility = true;
    }
    if (d.layers.empty()) {
        f.go(end);
        int comp = f.u16();
        check(comp < 2, L"无法读取 PSD 分层数据及合成预览。请先转换成兼容模式的 8 位 RGB PSD。");
        vector<uint16_t> sizes(h * channels);
        if (comp)
            for (auto& n : sizes)
                n = f.u16();
        Layer l(L"合成图", w, h, 0xff000000);
        int n = trans && channels >= 4 ? 4 : 3;
        for (int c = 0; c < n; c++)
            psdPlane(f, l.img, d.area(), c == 3 ? -1 : c, comp, &sizes[c * h]);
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
void saveFile(Str path, int quality = 92, const studio::Output* custom = nullptr) {
    Str suffix = ext(path);
    Str tmp = path + L"." + to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE h =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    check(h != INVALID_HANDLE_VALUE, L"无法创建输出文件，请选择可写的文件夹。");
    CloseHandle(h);
    try {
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
        check(MoveFileExW(tmp.c_str(), path.c_str(),
                          MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0,
              L"无法替换文件，请检查目标文件是否正在使用。");
    } catch (...) {
        DeleteFileW(tmp.c_str());
        throw;
    }
}

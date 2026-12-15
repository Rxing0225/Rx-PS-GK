#pragma once
#include "smart.h"
#include <tiffio.h>
#define LIBRAW_NODLL
#include <libraw/libraw.h>
#include <zlib.h>
namespace studio {
inline void validValue(float v) {
    check(isfinite(v) && abs(v) <= 1e15f, L"图像含 NaN、无穷或超范围数值，已停止导入。");
}
inline void validDepth(int n) {
    check(n == 8 || n == 16 || n == 32, L"仅支持 8 / 16 位整数或 32 位浮点。");
}
inline void validateSample(const Sample& p) {
    for (auto x : p.c)
        validValue(x);
    check(p.alpha >= 0 && p.alpha <= 1, L"透明度超出 [0,1]。");
}
using Tif = unique_ptr<TIFF, decltype(&TIFFClose)>;
Tif imageTIFF(const Str& path, bool write) {
    auto opts = TIFFOpenOptionsAlloc();
    check(opts != nullptr, L"TIFF 资源不足。");
    TIFFOpenOptionsSetMaxSingleMemAlloc(opts, 16 * 1024 * 1024);
    TIFFOpenOptionsSetMaxCumulatedMemAlloc(opts, 24 * 1024 * 1024);
    auto t = TIFFOpenWExt(path.c_str(), write ? "w" : "rm", opts);
    TIFFOpenOptionsFree(opts);
    check(t != nullptr, L"无法打开 TIFF 文件。");
    return Tif(t, TIFFClose);
}
void writeTiff(const Str& path, const Doc& d, Output opt) {
    validDepth(opt.bits);
    auto handle = imageTIFF(path, true);
    auto t = handle.get();
    bool cmyk = opt.space->cmyk;
    bool opaque = any_of(d.layers.begin(), d.layers.end(), [&](const Layer& l) {
        if (!l.shown() || l.clipped || l.adjustsExposure() || l.mask.w || l.opacity != 255)
            return false;
        auto obj = l.img.obj;
        if (!obj)
            return a(l.img.base) == 255 &&
                   all_of(l.img.data.begin(), l.img.data.end(), [](auto& ptr) { return !ptr; });
        auto& m = obj->matrix;
        return obj->source->opaque && obj->source->w == d.w && obj->source->h == d.h && m.a == 1 &&
               m.d == 1 && m.b == 0 && m.c == 0 && m.x == 0 && m.y == 0;
    });
    int ch = cmyk ? 4 : 3, count = ch + !opaque, bits = opt.bits;
    auto set = [&](uint32_t tag, auto... args) {
        check(TIFFSetField(t, tag, args...) == 1, L"TIFF 标记写入失败。");
    };
    set(TIFFTAG_IMAGEWIDTH, d.w);
    set(TIFFTAG_IMAGELENGTH, d.h);
    set(TIFFTAG_SAMPLESPERPIXEL, count);
    set(TIFFTAG_BITSPERSAMPLE, bits);
    set(TIFFTAG_SAMPLEFORMAT, bits == 32 ? SAMPLEFORMAT_IEEEFP : SAMPLEFORMAT_UINT);
    set(TIFFTAG_PHOTOMETRIC, cmyk ? PHOTOMETRIC_SEPARATED : PHOTOMETRIC_RGB);
    if (cmyk)
        set(TIFFTAG_INKSET, INKSET_CMYK);
    set(TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    set(TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);
    uint16_t alpha = EXTRASAMPLE_UNASSALPHA;
    if (!opaque)
        set(TIFFTAG_EXTRASAMPLES, 1, &alpha);
    set(TIFFTAG_COMPRESSION, COMPRESSION_ADOBE_DEFLATE);
    if (bits < 32)
        set(TIFFTAG_PREDICTOR, PREDICTOR_HORIZONTAL);
    set(TIFFTAG_ROWSPERSTRIP, max(1, 131072 / (d.w * count * (bits / 8))));
    auto& icc = opt.space->bytes;
    set(TIFFTAG_ICCPROFILE, unsigned(icc.size()), icc.data());
    Composite comp(d, opt);
    vector<Sample> row(d.w);
    Bytes data(d.w * count * bits / 8);
    for (int y = 0; y < d.h; y++) {
        comp.row(y, row.data());
        for (int x = 0; x < d.w; x++)
            for (int j = 0; j < count; j++) {
                float v = j == ch ? row[x].alpha : row[x].c[j];
                validValue(v);
                int pos = x * count + j;
                if (bits == 8)
                    data[pos] = BYTE(rnd(clamp01(v) * 255.));
                if (bits == 16) {
                    uint16_t q = uint16_t(rnd(clamp01(v) * 65535.));
                    memcpy(&data[pos * 2], &q, 2);
                }
                if (bits == 32)
                    memcpy(&data[pos * 4], &v, 4);
            }
        check(TIFFWriteScanline(t, data.data(), y, 0) == 1, L"TIFF 写入失败，请检查磁盘。");
    }
    check(TIFFWriteDirectory(t) && TIFFFlush(t), L"TIFF 写入未完成。");
}
Doc readTiff(const Str& path) {
    auto handle = imageTIFF(path, false);
    auto t = handle.get();
    uint32_t w = 0, h = 0;
    uint16_t photo = 0, channels = 0, bits = 0, fmt = 0, planar = 0, orient = 0, ink = 0;
    TIFFGetField(t, TIFFTAG_IMAGEWIDTH, &w);
    TIFFGetField(t, TIFFTAG_IMAGELENGTH, &h);
    dimensions(w, h);
    TIFFGetField(t, TIFFTAG_PHOTOMETRIC, &photo);
    TIFFGetFieldDefaulted(t, TIFFTAG_SAMPLESPERPIXEL, &channels);
    TIFFGetFieldDefaulted(t, TIFFTAG_BITSPERSAMPLE, &bits);
    TIFFGetFieldDefaulted(t, TIFFTAG_SAMPLEFORMAT, &fmt);
    TIFFGetFieldDefaulted(t, TIFFTAG_PLANARCONFIG, &planar);
    TIFFGetFieldDefaulted(t, TIFFTAG_ORIENTATION, &orient);
    TIFFGetFieldDefaulted(t, TIFFTAG_INKSET, &ink);
    bool cmyk = photo == PHOTOMETRIC_SEPARATED;
    int ch = cmyk ? 4 : 3;
    uint32_t len = 0;
    BYTE* bytes = nullptr;
    TIFFGetField(t, TIFFTAG_ICCPROFILE, &len, &bytes);
    check(len <= maxProfile && (!len || bytes), L"TIFF 色彩配置无效。");
    if (bits <= 8 && !cmyk && !len)
        return readBitmap(path);
    validDepth(bits);
    check((photo == PHOTOMETRIC_RGB || (cmyk && ink == INKSET_CMYK)) &&
              (channels == ch || channels == ch + 1) &&
              fmt == (bits == 32 ? SAMPLEFORMAT_IEEEFP : SAMPLEFORMAT_UINT) && !TIFFIsTiled(t) &&
              planar == PLANARCONFIG_CONTIG && orient == ORIENTATION_TOPLEFT,
          L"高精度 TIFF 需要左上原点、连续通道、分条 RGB 或 CMYK，可含 Alpha。未降位读取。");
    uint16_t extraCount = 0, *extra = nullptr;
    TIFFGetField(t, TIFFTAG_EXTRASAMPLES, &extraCount, &extra);
    bool assoc = extraCount && extra && *extra == EXTRASAMPLE_ASSOCALPHA;
    auto icc = len ? decodeICC(Bytes(bytes, bytes + len)) : (cmyk ? defaultPress() : srgb());
    check(icc->cmyk == cmyk, L"TIFF 通道与 ICC 不匹配。");
    auto s = make_shared<Source>(w, h, bits, icc, stem(path));
    if (!len && cmyk)
        s->label += L" · 假定印刷 ICC";
    Bytes buf(w * channels * (bits / 8));
    vector<Sample> row(w);
    check(TIFFScanlineSize64(t) == buf.size(), L"TIFF 行长度无效。");
    for (uint32_t y = 0; y < h; y++) {
        check(TIFFReadScanline(t, buf.data(), y, 0) == 1, L"TIFF 数据缺失或压缩不受支持。");
        for (uint32_t x = 0; x < w; x++) {
            auto& q = row[x];
            q = {};
            q.alpha = 1;
            for (int j = 0; j < channels; j++) {
                int pos = x * channels + j;
                float v;
                if (bits == 8)
                    v = buf[pos] / 255.f;
                else if (bits == 16) {
                    uint16_t u;
                    memcpy(&u, &buf[pos * 2], 2);
                    v = u / 65535.f;
                } else
                    memcpy(&v, &buf[pos * 4], 4);
                if (j == ch)
                    q.alpha = v;
                else
                    q.c[j] = v;
            }
            if (assoc && q.alpha > 0)
                for (auto& v : q.c)
                    v /= q.alpha;
            validateSample(q);
        }
        s->append(y, row.data());
    }
    handle.reset();
    return fromSource(s);
}
Profile frameICC(IWICBitmapFrameDecode* frame) {
    UINT n = 0;
    if (FAILED(frame->GetColorContexts(0, nullptr, &n)) || !n)
        return {};
    check(n <= 16, L"文件中颜色配置过多。");
    Com<IWICColorContext> ctx[16];
    IWICColorContext* buf[16]{};
    for (UINT i = 0; i < n; i++) {
        ok(wic->CreateColorContext(ctx[i].out()));
        buf[i] = ctx[i];
    }
    UINT used = 0;
    ok(frame->GetColorContexts(n, buf, &used));
    for (UINT i = 0; i < min(n, used); i++) {
        WICColorContextType type;
        ok(ctx[i]->GetType(&type));
        if (type != WICColorContextProfile)
            continue;
        UINT size = 0;
        ok(ctx[i]->GetProfileBytes(0, nullptr, &size));
        check(size >= 128 && size <= maxProfile, L"嵌入的 ICC 超出限制。");
        Bytes b(size);
        ok(ctx[i]->GetProfileBytes(size, b.data(), &size));
        return decodeICC(move(b));
    }
    return {};
}
Doc readManaged(const Str& path) {
    Com<IWICBitmapDecoder> dec;
    Com<IWICBitmapFrameDecode> frame;
    ok(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                      WICDecodeMetadataCacheOnDemand, dec.out()));
    ok(dec->GetFrame(0, frame.out()));
    UINT w, h;
    ok(frame->GetSize(&w, &h));
    dimensions(w, h);
    WICPixelFormatGUID fmt;
    ok(frame->GetPixelFormat(&fmt));
    auto profile = frameICC(frame);
    bool ink = fmt == GUID_WICPixelFormat32bppCMYK || fmt == GUID_WICPixelFormat64bppCMYK;
    bool deep = fmt == GUID_WICPixelFormat48bppRGB || fmt == GUID_WICPixelFormat64bppRGBA ||
                fmt == GUID_WICPixelFormat16bppGray || fmt == GUID_WICPixelFormat64bppCMYK;
    if (!deep && !ink && !profile)
        return readBitmap(path);
    bool assumed = ink && !profile;
    if (!profile)
        profile = ink ? defaultPress() : srgb();
    check(ink == profile->cmyk, L"图片的通道与 ICC 不一致，已停止以避免错色。");
    auto s = make_shared<Source>(w, h, deep ? 16 : 8, profile, stem(path));
    if (assumed)
        s->label += L" · 假定印刷 ICC";
    Com<IWICFormatConverter> conv;
    IWICBitmapSource* src = frame.obj;
    auto target = deep ? GUID_WICPixelFormat64bppRGBA : GUID_WICPixelFormat32bppRGBA;
    if (!ink && fmt != target) {
        ok(wic->CreateFormatConverter(conv.out()));
        ok(conv->Initialize(frame, target, WICBitmapDitherTypeNone, nullptr, 0,
                            WICBitmapPaletteTypeCustom));
        src = conv.obj;
    }
    int pitch = w * (deep ? 8 : 4);
    Bytes raw(pitch * 8);
    vector<Sample> row(w);
    for (int y = 0; y < int(h); y += 8) {
        WICRect rect{0, y, int(w), min(8, int(h) - y)};
        ok(src->CopyPixels(&rect, pitch, pitch * rect.Height, raw.data()));
        for (int j = 0; j < rect.Height; j++) {
            for (UINT x = 0; x < w; x++) {
                auto& q = row[x];
                q = {};
                q.alpha = 1;
                for (int c = 0; c < 4; c++) {
                    int k = (j * w + x) * 4 + c;
                    float v;
                    if (deep) {
                        uint16_t u;
                        memcpy(&u, &raw[2 * k], 2);
                        v = u / 65535.f;
                    } else
                        v = raw[k] / 255.f;
                    if (c == 3 && !ink)
                        q.alpha = v;
                    else
                        q.c[c] = v;
                }
            }
            s->append(y + j, row.data());
        }
    }
    return fromSource(s);
}
void writePNG16(const Str& path, const Doc& d, Output out) {
    check(!out.space->cmyk, L"PNG 需要 RGB 配置文件。");
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> enc;
    Com<IWICBitmapFrameEncode> frame;
    ok(wic->CreateStream(stream.out()));
    ok(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    ok(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.out()));
    ok(enc->Initialize(stream, WICBitmapEncoderNoCache));
    ok(enc->CreateNewFrame(frame.out(), nullptr));
    ok(frame->Initialize(nullptr));
    ok(frame->SetSize(d.w, d.h));
    WICPixelFormatGUID fmt = GUID_WICPixelFormat64bppRGBA;
    ok(frame->SetPixelFormat(&fmt));
    check(fmt == GUID_WICPixelFormat64bppRGBA, L"PNG 编码器不支持 16 位。");
    Com<IWICColorContext> ctx;
    ok(wic->CreateColorContext(ctx.out()));
    ok(ctx->InitializeFromMemory(const_cast<BYTE*>(out.space->bytes.data()),
                                 UINT(out.space->bytes.size())));
    ok(frame->SetColorContexts(1, &ctx.obj));
    Composite comp(d, out);
    vector<Sample> row(d.w);
    vector<uint16_t> data(d.w * 4);
    for (int y = 0; y < d.h; y++) {
        comp.row(y, row.data());
        for (int i = 0; i < d.w; i++)
            for (int k = 0; k < 4; k++) {
                float v = k == 3 ? row[i].alpha : row[i].c[k];
                validValue(v);
                data[4 * i + k] = uint16_t(rnd(clamp01(v) * 65535.));
            }
        ok(frame->WritePixels(1, d.w * 8, d.w * 8, (BYTE*)data.data()));
    }
    ok(frame->Commit());
    ok(enc->Commit());
}
} // namespace studio

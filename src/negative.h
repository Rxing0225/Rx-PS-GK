#pragma once
#include "pro_io.h"
namespace studio {
bool isRaw(const Str& s) {
    static const Str formats =
        L"|.dng|.nef|.nrw|.cr2|.cr3|.arw|.rw2|.orf|.raf|.pef|.srw|.raw|.3fr|.iiq|.rwl|";
    return !s.empty() && formats.find(L"|" + s + L"|") != Str::npos;
}
// Decode the mosaic once. Demosaic in three rows to avoid LibRaw's four-channel full-size frame.
Doc readNegative(const Str& path) {
    unique_ptr<libraw_data_t, decltype(&libraw_close)> raw(libraw_init(0), libraw_close);
    auto r = raw.get();
    check(r != nullptr, L"无法启动 RAW 解码。");
    r->rawparams.max_raw_memory_mb = 70;
    check(libraw_open_wfile(r, path.c_str()) == LIBRAW_SUCCESS, L"无法识别相机 RAW 文件。");
    auto& size = r->sizes;
    dimensions(size.width, size.height);
    memory();
    check(int64_t(size.raw_width) * size.raw_height * 2 + int64_t(priv) + 3700000 < 88000000,
          L"传感器原始平面超出当前 100 MB 预算。请在重启后尝试较小的 RAW。");
    check(r->idata.filters >= 1000 && r->idata.colors == 3,
          L"当前 RAW 显影支持三色 Bayer 马赛克。无法读取此传感器排列。");
    check(libraw_unpack(r) == LIBRAW_SUCCESS && r->rawdata.raw_image,
          L"RAW 解压失败，压缩类型不支持、文件损坏或内存不足。");
    check(static_cast<LibRaw*>(r->parent_class)->error_count() == 0,
          L"RAW 数据存在损坏。已停止导入，未使用异常像素。");
    const int w = size.width, h = size.height;
    dimensions(w, h);
    int pitch = size.raw_pitch ? size.raw_pitch / 2 : size.raw_width;
    check(pitch >= size.raw_width && w >= 2 && h >= 2 && w + size.left_margin <= size.raw_width &&
              h + size.top_margin <= size.raw_height,
          L"无效的 RAW 像素范围。");
    auto& info = r->color;
    int pattern[2][2]{}, counts[3]{};
    auto channel = [](int c) { return c == 3 ? 1 : c; };
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 2; x++) {
            int c = libraw_COLOR(r, y, x);
            check(c >= 0 && c <= 3, L"RAW 滤色阵列无效。");
            if (y < 2) {
                pattern[y][x] = c;
                counts[channel(c)]++;
            } else
                check(channel(pattern[y % 2][x]) == channel(c), L"不支持此滤色阵列。");
        }
    check(counts[0] == 1 && counts[1] == 2 && counts[2] == 1, L"需要标准 Bayer 阵列。");
    auto s = make_shared<Source>(w, h, 32, linearRGB(), stem(path) + L" · RAW");
    s->raw = true;
    float wb[4] = {1, 1, 1, 1};
    auto mul = info.cam_mul;
    if (!(mul[0] > 0 && mul[1] > 0 && mul[2] > 0))
        mul = info.pre_mul;
    for (int i = 0; i < 3; i++)
        if (mul[1] > 0 && mul[i] > 0)
            wb[i] = clamp(mul[i] / mul[1], .05f, 16.f);
    wb[3] = (mul[3] > 0 && mul[1] > 0) ? clamp(mul[3] / mul[1], .05f, 16.f) : wb[1];
    float white = info.maximum ? float(info.maximum) : 65535.f;
    auto cb = info.cblack;
    check(uint64_t(cb[4]) * cb[5] + 6 <= LIBRAW_CBLACK_SIZE, L"黑电平表超出范围。");
    for (int j = 0; j < 4; j++)
        check(float(info.black) + cb[j] < white, L"RAW 黑白电平异常。");
    vector<float> rawRows(3 * w);
    vector<Sample> line(w);
    auto decode = [&](int y) {
        auto p = r->rawdata.raw_image + size_t(y + size.top_margin) * pitch + size.left_margin;
        for (int x = 0; x < w; x++) {
            int c = pattern[y & 1][x & 1];
            float black = float(info.black) + cb[c];
            if (cb[4] && cb[5])
                black += cb[6 + (y % cb[4]) * cb[5] + x % cb[5]];
            check(black < white, L"RAW 黑白电平异常。");
            rawRows[(y % 3) * w + x] = (float(p[x]) - black) * wb[c] / (white - black);
        }
    };
    decode(0);
    float matrix[3][3]{};
    for (int k = 0; k < 3; k++) {
        float norm = 0;
        for (int j = 0; j < 3; j++) {
            matrix[k][j] = info.rgb_cam[k][j];
            norm += abs(matrix[k][j]);
        }
        check(isfinite(norm), L"相机色彩矩阵无效。");
        if (norm < .001f)
            matrix[k][k] = 1;
    }
    for (int y = 0; y < h; y++) {
        if (y + 1 < h)
            decode(y + 1);
        for (int x = 0; x < w; x++) {
            float sum[3]{};
            int n[3]{};
            int native = channel(pattern[y & 1][x & 1]);
            for (int j = max(0, y - 1); j <= min(h - 1, y + 1); j++)
                for (int i = max(0, x - 1); i <= min(w - 1, x + 1); i++) {
                    int c = channel(pattern[j & 1][i & 1]);
                    sum[c] += rawRows[(j % 3) * w + i];
                    ++n[c];
                }
            for (int k = 0; k < 3; ++k)
                sum[k] /= max(1, n[k]);
            sum[native] = rawRows[(y % 3) * w + x];
            Sample q;
            q.alpha = 1;
            for (int k = 0; k < 3; k++)
                for (int j = 0; j < 3; j++)
                    q.c[k] += matrix[k][j] * sum[j];
            validateSample(q);
            line[x] = q;
        }
        s->append(y, line.data());
    }
    int flip = size.flip;
    raw.reset();
    Affine f;
    if (flip >= 0 && flip < 8) {
        if (flip & 1)
            f = Affine{-1, 0, 0, 1, double(w), 0}.after(f);
        if (flip & 2)
            f = Affine{1, 0, 0, -1, 0, double(h)}.after(f);
        if (flip & 4)
            f = Affine{0, 1, 1, 0, 0, 0}.after(f);
    }
    bool swap = flip >= 4 && flip < 8;
    return fromSource(s, f, swap ? h : w, swap ? w : h);
}
} // namespace studio

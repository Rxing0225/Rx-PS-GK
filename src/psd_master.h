#pragma once
// Standard PSD composite planes, without interpreting Photoshop's editable objects.
namespace studio {
Profile psdResources(Bin& f) {
    f.go(f.end());
    auto end = f.end();
    Profile p;
    while (f.tell() + 12 <= end) {
        if (f.str(4) != "8BIM")
            break;
        auto id = f.u16();
        int name = f.byte();
        f.skip(name + ((name + 1) & 1));
        auto n = f.u32();
        check(f.tell() + n <= end, L"PSD 图像资源不完整。");
        if (id == 1039) {
            check(n <= maxProfile, L"PSD ICC 过大。");
            Bytes bytes(n);
            f.get(bytes.data(), n);
            p = decodeICC(move(bytes));
        } else
            f.skip(n);
        if (n & 1)
            f.skip(1);
    }
    f.go(end);
    return p;
}
void readPackBits(Bin& f, Bytes& row, int count) {
    Bytes data(count);
    f.get(data.data(), data.size());
    size_t k = 0;
    for (int i = 0; i < count;) {
        int v = int(int8_t(data[i++]));
        if (v == -128)
            continue;
        int n = 1 + abs(v);
        check(k + n <= row.size() && i + (v < 0 ? 1 : n) <= count, L"PSD RLE 长度错误。");
        if (v < 0)
            fill_n(row.data() + k, n, data[i++]);
        else {
            memcpy(row.data() + k, &data[i], n);
            i += n;
        }
        k += n;
    }
    check(k == row.size(), L"PSD RLE 数据不完整。");
}
// ZIP composites are channel-major. Spool decoded planes so row composition needs little RAM.
struct PlaneFile {
    FILE* handle = nullptr;
    PlaneFile() { check(tmpfile_s(&handle) == 0 && handle, L"无法创建 PSD 合成暂存文件。"); }
    ~PlaneFile() { fclose(handle); }
    void put(const Bytes& data) {
        check(fwrite(data.data(), 1, data.size(), handle) == data.size(), L"PSD 合成暂存写入失败。");
    }
    void get(int64_t offset, Bytes& data) {
        check(_fseeki64(handle, offset, SEEK_SET) == 0 &&
                  fread(data.data(), 1, data.size(), handle) == data.size(), L"PSD 合成暂存读取失败。");
    }
};
Doc loadPSD(const Str& path) {
    Bin f(path);
    check(f.str(4) == "8BPS" && f.u16() == 1, L"需要标准 PSD。");
    f.skip(6);
    int channels = f.u16(), h = f.u32(), w = f.u32(), bits = f.u16(), mode = f.u16();
    dimensions(w, h);
    validDepth(bits);
    bool ink = mode == 4;
    int base = ink ? 4 : 3;
    check((mode == 3 || mode == 4) && channels >= base && channels <= 56,
          L"支持 RGB / CMYK 的标准 PSD。");
    Profile p = psdResources(f);
    if (p)
        check(p->cmyk == ink, L"PSD 色彩模式与 ICC 不匹配。");
    if (bits == 8 && !ink) {
        Doc d = readPSD(path);
        psdReport.hasICC = bool(p);
        if (!p)
            return d;
        d.output = make_shared<Output>(Output{p, 8});
        for (auto& l : d.layers) {
            Object o{capture(l.img, l.name)};
            o.assigned = p;
            l.img = preview(move(o), d.w, d.h);
        }
        return d;
    }
    psdReport = {};
    psdReport.bits = bits;
    psdReport.mode = mode;
    psdReport.hasICC = bool(p);
    psdReport.fallback = true;
    auto end = f.end();
    bool alpha = false;
    if (end >= f.tell() + 6) {
        auto layers = f.u32();
        if (layers >= 2 && f.tell() + layers <= end)
            alpha = int16_t(f.u16()) < 0 && channels > base;
    }
    f.go(end);
    int comp = f.u16();
    check(comp <= 3, L"高位深 PSD 合成预览使用了不支持的压缩。");
    int pitch = w * (bits / 8), planes = base + int(alpha);
    vector<int> lengths;
    vector<int64_t> offset;
    unique_ptr<PlaneFile> spool;
    if (comp >= 2) {
        spool = make_unique<PlaneFile>();
        PsdZip zip(f, f.length);
        Bytes bytes(pitch), scratch;
        for (int channel = 0; channel < channels; ++channel)
            for (int y = 0; y < h; ++y) {
                zip.row(bytes, bits, comp == 3 && channel < planes, scratch);
                if (channel < planes)
                    spool->put(bytes);
            }
        zip.finish(true);
        psdReport.zipChannels = planes;
    } else {
        lengths.assign(channels * h, pitch);
        if (comp == 1)
            for (auto& n : lengths)
                n = f.u16();
        offset.resize(lengths.size());
        int64_t next = f.tell();
        for (size_t i = 0; i < offset.size(); i++) {
            offset[i] = next;
            next += lengths[i];
        }
        check(next <= f.length, L"PSD 合成图损坏。");
    }
    auto s = make_shared<Source>(w, h, bits,
                                 p     ? p
                                 : ink ? defaultPress()
                                       : srgb(),
                                 stem(path) + L" · 合成图");
    if (ink && !p)
        s->label += L" · 假定印刷 ICC";
    vector<Sample> row(w);
    Bytes line(pitch);
    for (int y = 0; y < h; y++) {
        for (auto& v : row) {
            v = {};
            v.alpha = 1;
        }
        for (int c = 0; c < planes; c++) {
            int j = c * h + y;
            if (spool)
                spool->get(int64_t(j) * pitch, line);
            else {
                f.go(offset[j]);
                if (comp == 1)
                    readPackBits(f, line, lengths[j]);
                else
                    f.get(line.data(), pitch);
            }
            for (int x = 0; x < w; x++) {
                float v;
                if (bits == 8)
                    v = line[x] / 255.f;
                else if (bits == 16)
                    v = (int(line[x * 2]) * 256 + line[x * 2 + 1]) / 65535.f;
                else {
                    unsigned raw;
                    memcpy(&raw, &line[x * 4], 4);
                    raw = _byteswap_ulong(raw);
                    memcpy(&v, &raw, 4);
                }
                if (c == base)
                    row[x].alpha = v;
                else
                    row[x].c[c] = ink ? 1 - v : v;
            }
        }
        for (auto& v : row)
            validateSample(v);
        s->append(y, row.data());
    }
    compatibility = true;
    return fromSource(s);
}
} // namespace studio

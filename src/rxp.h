#pragma once
#include "negative.h"
#include "psd_master.h"
#include "master_preview.h"
namespace studio {
// Project revisions use network-order fields and little-endian pixel grids.
// Each independent zlib record has an Adler32. A CRC covers metadata and row payloads.
struct Archive {
    Bin f;
    bool writing;
    vector<shared_ptr<const Source>> sources;
    Bytes temp;
    unsigned long crc = 0;
    Archive(const Str& path, bool save) : f(path, save), writing(save) {}
    void bytes(void* ptr, unsigned n) {
        if (!n)
            return;
        if (writing)
            f.put(ptr, n);
        else
            f.get(ptr, n);
        crc = crc32(crc, static_cast<const BYTE*>(ptr), n);
    }
    void field(int& v, int lo, int hi) {
        unsigned u = writing ? _byteswap_ulong(unsigned(v)) : 0;
        bytes(&u, 4);
        if (!writing)
            v = int(_byteswap_ulong(u));
        check(v >= lo && v <= hi, L"工程字段超出范围。");
    }
    void flag(bool& v) {
        int i = v;
        field(i, 0, 1);
        v = i != 0;
    }
    void text(Str& s) {
        int n = int(s.size());
        field(n, 0, 4096);
        if (!writing)
            s.resize(n);
        bytes(s.data(), n * 2);
        check(s.find(wchar_t(0)) == Str::npos, L"工程名称无效。");
    }
    void profile(Profile& p) {
        int n = p && writing ? int(p->bytes.size()) : 0;
        field(n, 128, maxProfile);
        if (writing)
            bytes(const_cast<BYTE*>(p->bytes.data()), n);
        else {
            Bytes b(n);
            bytes(b.data(), n);
            p = decodeICC(move(b));
        }
    }
    void record(void* ptr, int len) {
        int n = int(compressBound(len));
        temp.resize(n);
        if (writing) {
            unsigned long size = n;
            check(compress2(temp.data(), &size, (BYTE*)ptr, len, 1) == Z_OK, L"工程压缩失败。");
            n = int(size);
        }
        field(n, 1, int(temp.size()));
        bytes(temp.data(), n);
        if (!writing) {
            unsigned long size = len, input = n;
            check(uncompress2((BYTE*)ptr, &size, temp.data(), &input) == Z_OK && size == unsigned(len) &&
                      input == unsigned(n),
                  L"工程压缩数据损坏。");
        }
    }
    void grid(Grid& im, int w, int h) {
        if (!writing)
            im = Grid(w, h);
        bytes(&im.base, 4);
        for (int i = 0; i < int(im.data.size()); i++) {
            bool occupied = bool(im.data[i]);
            flag(occupied);
            if (occupied)
                record(writing ? const_cast<P*>(im.read(i)) : im.write(i), B);
        }
    }
    void master(shared_ptr<const Source>& src) {
        int id = writing ? int(find(sources.begin(), sources.end(), src) - sources.begin()) : 0;
        field(id, 0, int(sources.size()));
        if (id < int(sources.size())) {
            src = sources[id];
            return;
        }
        int w = src ? src->w : 0, h = src ? src->h : 0, bits = src ? src->bits : 0;
        field(w, 1, 16384);
        field(h, 1, 16384);
        dimensions(w, h);
        field(bits, 8, 32);
        validDepth(bits);
        auto name = src ? src->label : Str();
        text(name);
        auto p = src ? src->profile : Profile{};
        profile(p);
        bool raw = src && src->raw;
        flag(raw);
        auto target = writing ? shared_ptr<Source>{} : make_shared<Source>(w, h, bits, p, move(name));
        if (target)
            target->raw = raw;
        vector<Sample> row(w);
        for (int y = 0; y < h; y++) {
            if (writing)
                src->row(0, y, row.data(), w);
            record(row.data(), int(w * sizeof(Sample)));
            if (!writing) {
                for (auto& v : row)
                    validateSample(v);
                target->append(y, row.data());
            }
        }
        if (target)
            src = target;
        sources.push_back(src);
    }
    void object(Grid& im, int w, int h, bool looks, bool expanded) {
        Object o = im.obj ? *im.obj : Object{};
        master(o.source);
        bool assign = bool(o.assigned);
        flag(assign);
        if (assign) {
            profile(o.assigned);
            check(o.assigned->cmyk == o.source->profile->cmyk, L"ICC 与源对象不匹配。");
        }
        static_assert(sizeof(Affine) == 48 && sizeof(Grade) == 36);
        bytes(&o.matrix, sizeof(o.matrix));
        bytes(&o.grade, sizeof(o.grade));
        o.matrix.inverse();
        o.grade.validate();
        int count = int(o.adjustments.size());
        field(count, 0, 32);
        if (!writing)
            o.adjustments.resize(count);
        for (auto& tone : o.adjustments) {
            field(tone.op, 0, looks ? PHOTO_LOOK : CURVES);
            field(tone.u, -255, 255);
            field(tone.v, -255, 255);
            field(tone.w, -255, 400);
            tone.validate();
            check(expanded || tone.op != PHOTO_LOOK || tone.u < 8, L"工程预设与版本不符。");
        }
        if (!writing)
            im = preview(move(o), w, h);
    }
    void run(Doc& d) {
        bool styled = false, rich = false, paragraphFields = false;
        bool layerFlags = false;
        bool exposureFields = false, design = false, looks = false, expanded = false;
        if (writing) {
            paragraphFields = any_of(d.layers.begin(), d.layers.end(), [](const Layer& layer) {
                return layer.img.type && layer.img.type->paragraphWidth > 0;
            });
            for (const auto& layer : d.layers)
                if (auto& obj = layer.img.obj)
                    for (auto& step : obj->adjustments) {
                        looks |= step.op == PHOTO_LOOK;
                        expanded |= step.op == PHOTO_LOOK && step.u >= 8;
                    }
            styled = any_of(d.layers.begin(), d.layers.end(), [](const Layer& l) {
                return l.img.type && l.img.type->styled();
            });
            rich = styled || any_of(d.layers.begin(), d.layers.end(), [](const Layer& l) {
                return l.img.type && !l.img.type->inks.empty();
            });
            design = rich || looks || d.hasGroups() || d.hasStyles() || d.snapGuides || !d.path.empty() ||
                     !d.verticalGuides.empty() || !d.horizontalGuides.empty() ||
                     any_of(d.layers.begin(), d.layers.end(), [](const Layer& l) {
                         return l.img.type && (l.img.type->tracking || l.img.type->leading);
                     });
            exposureFields = design || d.hasExposure();
            layerFlags = exposureFields || d.hasClipping();
            paragraphFields |= layerFlags;
            f.tag(styled ? "RXPA" : rich ? "RXP9" : expanded ? "RXP8" : looks ? "RXP7" : design ? "RXP6" : exposureFields ? "RXP5" :
                  layerFlags ? "RXP4" : paragraphFields ? "RXP3" : "RXP2");
        } else {
            auto signature = f.str(4);
            styled = signature == "RXPA";
            rich = styled || signature == "RXP9";
            expanded = rich || signature == "RXP8";
            looks = expanded || signature == "RXP7";
            design = looks || signature == "RXP6";
            exposureFields = design || signature == "RXP5";
            layerFlags = exposureFields || signature == "RXP4";
            paragraphFields = layerFlags || signature == "RXP3";
            check(paragraphFields || signature == "RXP2", L"工程文件版本不支持。");
        }
        field(d.w, 1, 16384);
        field(d.h, 1, 16384);
        dimensions(d.w, d.h);
        int count = int(d.layers.size());
        field(count, 1, 40);
        field(d.cur, 0, count - 1);
        if (!writing)
            d.layers.resize(count);
        if (design) {
            flag(d.snapGuides);
            auto guides = [&](vector<int>& lines, int limit) {
                int n = int(lines.size());
                field(n, 0, 32);
                if (!writing)
                    lines.resize(n);
                for (auto& position : lines)
                    field(position, 0, limit);
            };
            guides(d.verticalGuides, d.w);
            guides(d.horizontalGuides, d.h);
            int nodes = int(d.path.size());
            field(nodes, 0, 256);
            if (!writing)
                d.path.resize(nodes);
            for (auto& p : d.path)
                for (int* v : {&p.x, &p.y, &p.dx, &p.dy})
                    field(*v, -65536, 65536);
        }
        bool configured = bool(d.output);
        flag(configured);
        if (configured) {
            auto o = outputOf(d);
            field(o.bits, 8, 32);
            validDepth(o.bits);
            field(o.intent, 0, 3);
            flag(o.bpc);
            profile(o.space);
            if (!writing)
                d.output = make_shared<Output>(o);
        }
        for (auto& l : d.layers) {
            text(l.name);
            flag(l.visible);
            flag(l.locked);
            if (layerFlags)
                flag(l.clipped);
            field(l.mode, 0, modeCount - 1);
            field(l.opacity, 0, 255);
            if (exposureFields) {
                field(l.exposure, -1200, Layer::noExposure);
                check(!l.adjustsExposure() || (!l.clipped && !l.mode), L"曝光调整层参数无效。");
            }
            if (design) {
                text(l.group);
                flag(l.groupHidden);
                bytes(&l.overlay, 4);
                check(l.group.size() <= 120 && (!l.groupHidden || !l.group.empty()) &&
                          (!l.adjustsExposure() || !l.overlay), L"图层组或图层样式参数无效。");
                for (const auto& previous : d.layers) {
                    if (&previous == &l)
                        break;
                    check(previous.group != l.group || previous.groupHidden == l.groupHidden,
                          L"同一组的显示状态不一致。");
                }
            }
            if (l.adjustsExposure()) {
                if (!writing)
                    l.img = Grid(d.w, d.h);
            } else {
                bool obj = bool(l.img.obj);
                flag(obj);
                if (obj)
                    object(l.img, d.w, d.h, looks, expanded);
                else {
                    grid(l.img, d.w, d.h);
                    bool type = bool(l.img.type);
                    flag(type);
                    if (type) {
                        TypeSpec spec = l.img.type ? *l.img.type : TypeSpec{};
                        text(spec.face);
                        text(spec.content);
                        field(spec.size, 1, 1500);
                        field(spec.x, -65536, 65536);
                        field(spec.y, -65536, 65536);
                        flag(spec.bold);
                        bytes(&spec.ink, 4);
                        if (paragraphFields) {
                            field(spec.paragraphWidth, 0, 16384);
                            field(spec.paragraphAlign, 0, 2);
                            check(spec.paragraphWidth || !spec.paragraphAlign, L"文字段落参数无效。");
                        }
                        if (design) {
                            field(spec.tracking, 0, 300);
                            field(spec.leading, 0, 1500);
                        }
                        if (rich) {
                            int n = int(spec.inks.size());
                            field(n, 0, int(spec.content.size()));
                            check(!n || (n == int(spec.content.size()) && (styled || spec.pointText())),
                                  L"局部字色记录不完整。");
                            if (!writing)
                                spec.inks.resize(n);
                            if (n)
                                bytes(spec.inks.data(), 4*n);
                        }
                        if (styled) {
                            auto runs = spec.runs();
                            int count = int(runs.size()), left = int(spec.content.size());
                            field(count,0,left);
                            if (!writing)
                                runs.resize(count);
                            for (auto& run : runs) {
                                auto& font = run.second;
                                field(run.first,1,left);
                                text(font.face);
                                check(!font.face.empty() && font.face.size()<LF_FACESIZE,L"局部字体名无效。");
                                field(font.size,1,1500);
                                flag(font.bold);
                                if (!writing)
                                    spec.letters.insert(spec.letters.end(),run.first,font);
                                left -= run.first;
                            }
                            check((!count || !left) && spec.validRuns(), L"局部排版记录无效。");
                        }
                        if (!writing)
                            l.img.type = make_shared<TypeSpec>(move(spec));
                    }
                }
            }
            bool mask = l.mask.w != 0;
            flag(mask);
            if (mask)
                grid(l.mask, d.w, d.h);
        }
        if (writing) {
            f.four(crc);
            f.close();
        } else
            check(f.u32() == crc && f.tell() == f.length, L"工程校验失败，保留当前文档。");
    }
};
Doc readProject(const Str& path) {
    Doc d;
    Archive(path, false).run(d);
    return d;
}
void writeProject(const Str& path, const Doc& data = doc) {
    // Writing uses a value snapshot. Layer buffers and source blocks are shared.
    Doc snapshot = data;
    Archive(path, true).run(snapshot);
}
Doc load(const Str& path) {
    auto s = ext(path);
    if (s == L".rxp")
        return readProject(path);
    if (s == L".psd")
        return loadPSD(path);
    if (s == L".tiff" || s == L".tif")
        return readTiff(path);
    if (isRaw(s))
        return readNegative(path);
    return readManaged(path);
}
} // namespace studio

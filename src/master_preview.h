#pragma once
namespace studio {
// A separate proof cache. It contains monitor RGB pixels. Never attach this cache to a layer or encoder.
struct ProofRaster {
    Grid im;
    uint64_t version = 0;
    bool current() const { return version && version == doc.id && !pending && !previewActive; }
    void off() {
        im = {};
        version = 0;
    }
    void compute() {
        auto opt = outputOf(doc);
        auto monitor = displayView ? displayView->monitor : srgb();
        auto paper = displayView ? displayView->proof : Profile{};
        int intent = displayView ? displayView->intent : opt.intent;
        bool bpc = displayView ? displayView->bpc : opt.bpc;
        bool gamut = displayView && displayView->gamut;
        unsigned flags = cmsFLAGS_NOCACHE | (bpc ? cmsFLAGS_BLACKPOINTCOMPENSATION : 0);
        bool ink = opt.space->cmyk;
        auto input = ink ? TYPE_CMYK_FLT : TYPE_RGB_FLT;
        Transform map;
        if (paper && (!same(paper, opt.space) || gamut))
            map.h = cmsCreateProofingTransform(opt.space->handle, input, monitor->handle, TYPE_RGB_8,
                                               paper->handle, INTENT_RELATIVE_COLORIMETRIC, intent,
                                               flags | cmsFLAGS_SOFTPROOFING |
                                                   (gamut ? cmsFLAGS_GAMUTCHECK : 0));
        else
            map.h =
                cmsCreateTransform(opt.space->handle, input, monitor->handle, TYPE_RGB_8, intent, flags);
        check(map.h != nullptr, L"所选 ICC 不支持母版预览。");
        Composite composite(doc, opt);
        Grid next(doc.w, doc.h);
        vector<Sample> row(doc.w);
        int c = ink ? 4 : 3;
        vector<float> native(c * doc.w);
        Bytes rgb8(doc.w * 3);
        for (int y = 0; y < doc.h; y++) {
            composite.row(y, row.data());
            for (int x = 0; x < doc.w; x++)
                for (int k = 0; k < c; k++) {
                    float v = row[x].c[k];
                    validValue(v);
                    if (opt.bits != 32) {
                        float maxcode = opt.bits == 8 ? 255.f : 65535.f;
                        v = roundf(clamp01(v) * maxcode) / maxcode;
                    }
                    native[c * x + k] = ink ? v * 100 : v;
                }
            cmsDoTransform(map.h, native.data(), rgb8.data(), doc.w);
            for (int x = 0; x < doc.w; x += T) {
                auto dst = next.write(next.idx(x, y)) + Grid::off(x, y);
                for (int j = x; j < min(x + T, doc.w); j++)
                    dst[j - x] = rgb(rgb8[3 * j], rgb8[3 * j + 1], rgb8[3 * j + 2],
                                     rnd(clamp01(row[j].alpha) * 255));
            }
        }
        im = move(next);
        version = doc.id;
    }
} proofRaster;
void makeSeparation(Profile press) {
    check(press && press->cmyk, L"请选择 CMYK 印刷 ICC。");
    check(doc.layers.size() < 40, L"请先留出一个图层位置。");
    auto out = outputOf(doc);
    out.space = press;
    out.bits = 32;
    auto master = mergedSource(doc, out, L"CMYK 合成分色");
    Layer l(master->label, doc.w, doc.h);
    l.img = preview(Object{master}, doc.w, doc.h);
    beginEdit(L"创建 CMYK 分色副本");
    for (auto& layer : doc.layers)
        layer.visible = false;
    doc.select(int(doc.layers.size()) - 1);
    doc.add(move(l));
    out.bits = 16;
    doc.output = make_shared<Output>(out);
    commit();
}
} // namespace studio

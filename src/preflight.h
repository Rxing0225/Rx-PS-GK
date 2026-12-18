#pragma once
struct ExportCheck {
    int hidden = 0, masks = 0, text = 0, objects = 0, visible = 0;
    bool white = false, flattened = false, reduced = false, warning = false;
    Str summary;
};
ExportCheck inspectExport(Str suffix = {}, const studio::Output* custom = nullptr, bool structure = false) {
    ExportCheck info;
    for (auto& l : doc.layers) {
        info.hidden += !l.shown();
        info.visible += l.shown() && l.opacity && !l.adjustsExposure();
        info.text += bool(l.img.type);
        info.objects += bool(l.img.obj);
        info.masks += l.mask.w != 0;
    }
    bool psd = suffix == L".psd";
    bool loss = psd && !structure && (doc.needsStackComposite() || doc.hasGroups());
    bool master = custom || (studio::special(doc) && (suffix == L".tif" || suffix == L".tiff"));
    auto out = custom ? *custom : studio::outputOf(doc);
    auto& s = info.summary;
    s = num(doc.w) + L" × " + num(doc.h) + L" px    " + num(int(doc.layers.size())) +
        L" 层，隐藏 " + num(info.hidden) + L" 层\n文字 " + num(info.text) +
        L"    智能对象 " + num(info.objects) + L"    蒙版 " + num(info.masks);
    if (!info.visible)
        s += L"\n没有可见的图像层，请先检查可见性及不透明度。";
    if (suffix.empty()) {
        s += L"\n\n合成设置    " + out.space->name + L"    " + num(out.bits) + L" 位";
        s += doc.needsStackComposite() || doc.hasGroups()
            ? L"\n普通 PSD 将合成一层。组和剪贴可尝试「导出 PSD 组与剪贴结构」。"
            : L"\nPSD 输出 8 位 RGB 像素层，第三方软件无法继续编辑文字。";
        s += L"\nPNG 保留透明度。JPEG 和 BMP 会将透明区铺白。"
             L"\n高精度输出用「导出母版」，保留可编辑内容用 Ctrl+S 保存 RXP。";
        return info;
    }
    info.flattened = loss || (!psd && (doc.layers.size() > 1 || info.text || info.masks || info.objects));
    info.reduced = !master && studio::special(doc);
    s += L"\n输出    " + (master ? out.space->name + L"    " + num(out.bits) + L" 位"
                             : Str(psd ? L"RGB    8 位" : L"sRGB    8 位"));
    if (suffix == L".jpg" || suffix == L".jpeg" || suffix == L".bmp") {
        // Scan the exact composite that the encoder will reuse, including masks.
        bake();
        vector<P> row(doc.w);
        for (int y = 0; y < doc.h && !info.white; ++y) {
            flat.row(y, row.data());
            info.white = any_of(row.begin(), row.end(), [](P p){ return a(p) != 255; });
        }
        if (info.white)
            s += L"\n检测到透明或半透明像素，将铺白底。要保留透明度请选 PNG。";
    }
    if (info.flattened)
        s += loss ? L"\n此 PSD 只保留一个合成图层。" : L"\n只输出可见合成图，图层无法分开编辑。";
    if (psd && !loss) {
        s += structure ? L"\n保留受支持的单级组、剪贴关系及像素层。" : L"\n保留像素图层。";
        if (info.hidden)
            s += L"文件包含隐藏图层，请留意隐藏素材。";
        if (info.text)
            s += L"\n第三方软件读取的是文字像素，不能继续改字。";
    }
    if (info.reduced)
        s += L"\n将使用 8 位预览。高精度交付请用「导出母版」。";
    if (info.objects || info.text || info.flattened || psd)
        s += L"\n需要继续编辑请另存 RXP，当前工程保持不变。";
    info.warning = !info.visible || info.white || info.reduced || loss || structure ||
                   (psd && (info.hidden || info.text)) || (info.flattened && dirty());
    return info;
}
bool approveExport(const Str& path, FileRevision& revision, const studio::Output* custom = nullptr,
                   bool structure = false) {
    check(!protectedExport(path), L"请保留原件和已打开的工程，另选文件名。");
    revision = fileRevision(path);
    check(revision.state != FileRevision::Unavailable, L"无法核对输出目标，另选文件名后重试。");
    auto info = inspectExport(ext(path), custom, structure);
    return !info.warning || ask(leaf(path) + L"\n\n" + info.summary + L"\n\n继续导出？") == IDYES;
}

#pragma once
#include "native_fill.h"
namespace studio {
Str desc(Profile p) {
    return (p->cmyk ? Str(L"CMYK  ·  ") : Str(L"RGB  ·  ")) + p->name;
}
Str depth(int n) {
    return n == 32 ? L"32F" : num(n);
}
Str evText(int ev) {
    wchar_t t[40]{};
    swprintf_s(t, L"%+.2f EV", ev * .01);
    return t;
}
Profile browseICC() {
    wchar_t file[4096]{};
    OPENFILENAMEW f{sizeof(f)};
    auto path = colorDir();
    f.hwndOwner = win;
    f.lpstrInitialDir = path.c_str();
    f.lpstrTitle = L"选择 ICC 色彩配置文件";
    f.lpstrFile = file;
    f.nMaxFile = 4096;
    f.lpstrFilter = L"ICC / ICM\0*.icc;*.icm\0";
    f.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_DONTADDTORECENT;
    if (!GetOpenFileNameW(&f))
        return {};
    return loadICC(file);
}
vector<Str> intents() {
    return {L"感知", L"相对比色", L"饱和度", L"绝对比色"};
}
Profile choose(int choice, Profile keep) {
    switch (choice) {
    case 0:
        return keep;
    case 1:
        return srgb();
    case 2:
        return displayP3();
    case 3:
        return linearRGB();
    case 4:
        return defaultPress();
    default:
        return browseICC();
    }
}
vector<Str> spaces(const Profile& keep) {
    return {L"沿用 · " + keep->name, L"sRGB", L"Display P3", L"线性 sRGB", L"CMYK · 系统印刷配置",
            L"浏览 ICC / ICM 文件…"};
}
bool configure(Output& opt, bool exporting) {
    vector<Field> f{{L"目标空间", L"0", spaces(opt.space)},
                    {L"每通道精度",
                     num(opt.bits == 32   ? 2
                         : opt.bits == 16 ? 1
                                          : 0),
                     {L"8 位整数", L"16 位整数", L"32 位浮点 · HDR"}},
                    {L"渲染意图", num(opt.intent), intents()},
                    {L"黑点补偿", num(opt.bpc), {L"关闭", L"开启"}}};
    if (!form(exporting ? L"输出母版  /  TIFF" : L"色彩管理  /  合成与输出", f,
              L"在目标空间合成，保留对象原始数据。整数输出截断越界值。"))
        return false;
    auto next = choose(_wtoi(f[0].value.c_str()), opt.space);
    if (!next)
        return false;
    opt.space = next;
    opt.bits = 8 << _wtoi(f[1].value.c_str());
    opt.intent = _wtoi(f[2].value.c_str());
    opt.bpc = f[3].value == L"1";
    Convert a, b;
    a.init(srgb(), next, opt.intent, opt.bpc);
    b.init(next, srgb(), opt.intent, opt.bpc);
    return true;
}
Profile lastPaper;
void installView(Profile monitor, Profile proof, int intent, bool bpc, bool alarm) {
    auto v = make_unique<View>();
    v->setup(monitor, proof, intent, bpc, alarm);
    if (proof)
        lastPaper = proof;
    proofRaster.off();
    displayView = move(v);
}
void proofSettings(bool toggle) {
    auto opt = outputOf(doc);
    auto monitor = displayView ? displayView->monitor : srgb();
    Profile proof = displayView ? displayView->proof : nullptr;
    auto intent = displayView ? displayView->intent : opt.intent;
    bool bpc = displayView ? displayView->bpc : opt.bpc;
    if (toggle && (proof || lastPaper || opt.space->cmyk)) {
        installView(monitor, proof ? Profile{} : lastPaper ? lastPaper : opt.space, intent, bpc, false);
    } else {
        vector<Field> f{
            {L"屏幕 ICC",
             L"0",
             {L"当前 · " + monitor->name, L"读取窗口所在显示器", L"sRGB", L"手动选择 ICC…"}},
            {L"软打样",
             num(proof ? 1 : 2),
             {L"关闭", L"上次打样配置", L"当前文档输出空间", L"系统 CMYK", L"手动选择印刷 ICC…"}},
            {L"渲染意图", num(intent), intents()},
            {L"黑点补偿", num(bpc), {L"关闭", L"开启"}},
            {L"色域警告", num(displayView && displayView->gamut), {L"关闭", L"品红色标记越界"}}};
        if (!form(L"显示器与软打样", f, L"仅改变画布显示。屏幕配置切换后需重新读取。"))
            return;
        int m = _wtoi(f[0].value.c_str()), p = _wtoi(f[1].value.c_str());
        if (m == 1)
            monitor = currentMonitor(win);
        if (m == 2)
            monitor = srgb();
        if (m == 3)
            monitor = browseICC();
        if (!monitor)
            return;
        if (p == 1)
            check(bool(lastPaper), L"尚未设置过打样配置。");
        proof = p == 1   ? lastPaper
                : p == 2 ? opt.space
                : p == 3 ? defaultPress()
                : p == 4 ? browseICC()
                         : Profile{};
        if (p && !proof)
            return;
        installView(monitor, proof, _wtoi(f[2].value.c_str()), f[3].value == L"1", f[4].value == L"1");
    }
    if (displayView->proof)
        proofRaster.compute();
    notice(displayView->proof ? L"正在软打样    " + displayView->proof->name
                              : L"显示校正    " + displayView->monitor->name);
}
void objectInfo() {
    auto obj = doc.layer().img.obj;
    auto out = outputOf(doc);
    Str msg = L"合成输出   " + desc(out.space) + L"  /  " + depth(out.bits) + L"\n" + L"渲染意图   " +
              intents()[out.intent] + (out.bpc ? L" · 黑点补偿" : L"") + L"\n屏幕校正   " +
              (displayView ? displayView->monitor->name : Str(L"sRGB")) + L"\n软打样       " +
              (displayView && displayView->proof ? displayView->proof->name : Str(L"关"));
    if (obj) {
        auto& s = *obj->source;
        msg += L"\n\n嵌入源   " + s.label + L"\n" + num(s.w) + L" × " + num(s.h) + L"   /   " +
               depth(s.bits) + L"   /   " + desc(obj->input()) + L"\n" + evText(obj->grade.ev);
        for (auto& op : obj->adjustments)
            msg += L"   ·   " + (op.op == PHOTO_LOOK ? Str(photoLooks[op.u].name) + L" " + num(op.v) + L"%"
                                                     : Str(effectNames[op.op]));
        if (s.raw)
            msg += L"\n保留已去马赛克的线性 RGB。请单独留存相机底片。";
    } else
        msg += L"\n\n本层使用 RGB 8 位绘图。";
    message(msg + L"\n\n画布采用 8 位预览。高精度输出请使用「导出母版」。");
}
void rebind(Object& o, const Doc& d, const Str& path) {
    Object replacement;
    if (d.layers.size() == 1 && d.layers[0].img.obj && !d.layers[0].mask.w &&
        d.layers[0].opacity == 255 && d.layers[0].visible && ext(path) != L".rxp")
        replacement = *d.layers[0].img.obj;
    else
        replacement.source = mergedSource(d, outputOf(d), stem(path));
    auto& old = *o.source;
    o.matrix = o.matrix.after(Affine{old.w / double(d.w), 0, 0, old.h / double(d.h), 0, 0})
                   .after(replacement.matrix);
    o.source = replacement.source;
    o.assigned = replacement.assigned;
    if (!o.input()->cmyk)
        fill_n(o.grade.ink, 4, 0);
}
void develop(int id) {
    auto ptr = doc.layer().img.obj;
    check(ptr != nullptr, L"请先选中智能对象。");
    Object o = *ptr;
    auto& g = o.grade;
    if (id == GRADEOBJ) {
        vector<Field> f{{L"曝光 (0.01 EV)", num(g.ev)},
                        {L"冷暖", num(g.temp)},
                        {L"色调", num(g.tint)},
                        {L"饱和度", num(g.saturation)},
                        {L"对比度", num(g.contrast)}};
        if (!form(o.source->raw ? L"RAW 显影  /  线性光" : L"智能显影  /  线性光", f,
                  L"曝光 −1200 至 1200，其他 −100 至 100。填 0 复原。"))
            return;
        g.ev = number(f[0].value, -1200, 1200);
        g.temp = number(f[1].value, -100, 100);
        g.tint = number(f[2].value, -100, 100);
        g.saturation = number(f[3].value, -100, 100);
        g.contrast = number(f[4].value, -100, 100);
    } else if (id == POPADJUST) {
        check(!o.adjustments.empty(), L"此对象没有额外调整。");
        o.adjustments.pop_back();
    } else if (id == INKS) {
        check(o.input()->cmyk, L"请先打开 CMYK 图像，或将合成结果转为 CMYK 对象。");
        vector<Field> f{{L"青色 C", num(g.ink[0])},
                        {L"品红 M", num(g.ink[1])},
                        {L"黄色 Y", num(g.ink[2])},
                        {L"黑色 K", num(g.ink[3])}};
        if (!form(L"分色调整  /  CMYK", f, L"增减网点百分比，范围 ±100。请核对印厂总墨量限制。"))
            return;
        for (int i = 0; i < 4; i++)
            g.ink[i] = number(f[i].value, -100, 100);
    } else if (id == ASSIGNICC) {
        vector<Field> f{{L"指定配置", L"0", spaces(o.source->profile)}};
        if (!form(L"指定源 ICC", f, L"保持源数值不变，重新解释颜色。首项恢复原始配置。"))
            return;
        auto p = choose(_wtoi(f[0].value.c_str()), o.source->profile);
        if (!p)
            return;
        check(p->cmyk == o.source->profile->cmyk, L"指定 ICC 时必须与源通道一致。转换请用色彩管理。");
        o.assigned = p;
    } else if (id == EXUP || id == EXDOWN)
        g.ev = clamp(g.ev + (id == EXUP ? 25 : -25), -1200, 1200);
    else if (id == RESETOBJ) {
        o.grade = {};
        o.adjustments.clear();
        o.assigned.reset();
        o.matrix = center(o.source, doc.w, doc.h).matrix;
    } else if (id == REPLACEOBJ) {
        auto path = pathDialog(0);
        if (path.empty())
            return;
        Doc d = load(path);
        rebind(o, d, path);
    }
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    replaceObject(move(o), id == REPLACEOBJ  ? L"替换内容"
                           : id == RESETOBJ  ? L"恢复智能对象"
                           : id == INKS      ? L"CMYK 分色"
                           : id == ASSIGNICC ? L"指定配置"
                                             : L"智能显影");
}
void rasterCopy() {
    doc.editable();
    check(bool(doc.layer().img.obj), L"请先选中智能对象。");
    auto l = doc.layer();
    l.img.obj.reset();
    l.name += L" · 像素副本";
    beginEdit(L"创建像素副本");
    doc.layer().visible = false;
    doc.add(move(l));
    commit();
    notice(L"当前是 8 位像素副本。原始对象已保留并隐藏。");
}
void saveMaster() {
    Output out = outputOf(doc);
    vector<Field> f{{L"交付格式", L"0", {L"TIFF  ·  RGB / CMYK", L"PNG  ·  RGB 16 位"}}};
    if (!form(L"导出母版", f, L"保留嵌入 ICC。需要可编辑图层时请保存 RXP。"))
        return;
    bool png = f[0].value == L"1";
    if (png) {
        vector<Field> p{{L"RGB 配置", out.space->cmyk ? L"1" : L"0", spaces(out.space)}};
        if (!form(L"16 位 PNG", p, L"透明背景保留，超范围数值将被裁切。"))
            return;
        out.space = choose(_wtoi(p[0].value.c_str()), out.space);
        if (!out.space)
            return;
        check(!out.space->cmyk, L"PNG 需要 RGB 配置。");
        out.bits = 16;
    } else if (!configure(out, true))
        return;
    auto path = pathDialog(png ? 5 : 4);
    if (path.empty())
        return;
    FileRevision revision;
    if (!approveExport(path, revision, &out))
        return;
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    saveFile(path, 92, &out, &revision);
    notice(L"母版已导出    " + depth(out.bits) + L"  ·  " + out.space->name);
}
} // namespace studio

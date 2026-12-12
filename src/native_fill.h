#pragma once
namespace studio {
Sample fieldsColor(const Str& text, bool ink, int alpha) {
    Sample out{};
    out.alpha = alpha * .01f;
    auto current = text.c_str();
    for (int j = 0; j < (ink ? 4 : 3); j++) {
        if (j)
            check(*current == L' ' || *current == L'\t', L"请以空格分隔通道数值。");
        wchar_t* end = nullptr;
        double v = wcstod(current, &end);
        check(end != current && isfinite(v) && (ink ? v >= 0 && v <= 100 : v >= -64 && v <= 64),
              L"CMYK 使用 0 至 100，RGB 浮点值使用 −64 至 64。");
        out.c[j] = float(ink ? v / 100. : v);
        current = end;
    }
    while (iswspace(*current))
        ++current;
    check(!*current, L"请按提示输入正确的通道数。");
    return out;
}
void fillNative(Sample from, Sample to, int mode) {
    check(doc.layers.size() < 40, L"已达到图层上限。");
    auto out = outputOf(doc);
    auto box = doc.sel.box(doc.area());
    auto s = make_shared<Source>(doc.w, doc.h, 32, out.space, mode ? L"浮点渐变" : L"浮点填充");
    vector<Sample> row(doc.w);
    for (int y = 0; y < doc.h; y++) {
        for (int x = 0; x < doc.w; x++) {
            auto& q = row[x];
            q = {};
            if (!doc.sel.has(x, y))
                continue;
            float u = float(x - box.x) / max(1, box.w - 1), v = float(y - box.y) / max(1, box.h - 1);
            float t = mode == 1   ? u
                      : mode == 2 ? v
                      : mode == 3 ? min(1.f, 2 * hypotf(u - .5f, v - .5f))
                                  : 0;
            for (int k = 0; k < 4; k++)
                q.c[k] = (1 - t) * from.c[k] + t * to.c[k];
            q.alpha = (1 - t) * from.alpha + t * to.alpha;
        }
        s->append(y, row.data());
    }
    Layer l(s->label, doc.w, doc.h);
    l.img = preview(Object{s}, doc.w, doc.h);
    beginEdit(s->label);
    doc.add(move(l));
    if (!doc.output) {
        out.bits = 32;
        doc.output = make_shared<Output>(out);
    }
    doc.sel = {};
    commit();
}
void gradientDialog() {
    auto opt = outputOf(doc);
    bool ink = opt.space->cmyk;
    vector<Field> f{{L"填充方式", L"1", {L"纯色", L"从左到右", L"从上到下", L"从中心向外"}},
                    {L"起点", ink ? L"82 18 0 12" : L"0.03 0.16 0.32"},
                    {L"起点不透明度 (%)", L"100"},
                    {L"终点", ink ? L"0 34 76 0" : L"1.15 0.72 0.31"},
                    {L"终点不透明度 (%)", L"100"}};
    if (!form(L"新增浮点图层  /  " + opt.space->name, f,
              ink ? L"依次输入 C M Y K 百分比，以空格分隔。"
                  : L"依次输入 R G B 浮点值，1 为白点，支持超白与负值。"))
        return;
    auto a = fieldsColor(f[1].value, ink, number(f[2].value, 0, 100));
    auto b = fieldsColor(f[3].value, ink, number(f[4].value, 0, 100));
    fillNative(a, b, _wtoi(f[0].value.c_str()));
}
void readout(int x, int y) {
    auto opt = outputOf(doc);
    Composite c(doc, opt);
    vector<Sample> line(doc.w);
    c.row(y, line.data());
    auto q = line[x];
    wchar_t msg[512]{};
    if (opt.space->cmyk)
        swprintf_s(msg,
                   L"C   %.3f%%       M   %.3f%%\nY   %.3f%%       K   %.3f%%\n\n总墨量    "
                   L"%.2f%%\nAlpha    %.3f%%",
                   q.c[0] * 100, q.c[1] * 100, q.c[2] * 100, q.c[3] * 100,
                   100 * (q.c[0] + q.c[1] + q.c[2] + q.c[3]), 100 * q.alpha);
    else
        swprintf_s(msg, L"R    %.8g\nG    %.8g\nB    %.8g\nAlpha    %.8g", q.c[0], q.c[1], q.c[2],
                   q.alpha);
    message(opt.space->name + L"\nX  " + num(x) + L"     Y  " + num(y) + L"\n\n" + msg +
            L"\n\n输出前浮点值，未应用显示器校正或打样。");
}
} // namespace studio

#pragma once
void configureGuides() {
    auto spec = [](const vector<int>& guide) {
        Str text;
        for (int coordinate : guide)
            text += (text.empty() ? L"" : L",") + num(coordinate);
        return text;
    };
    auto parse = [](Str text, int limit) {
        for (auto& ch : text)
            if (ch == L'，' || ch == L'、')
                ch = L',';
        vector<int> guides;
        size_t from = 0;
        while (from < text.size()) {
            auto until = text.find(L',', from);
            auto part = text.substr(from, until == Str::npos ? Str::npos : until - from);
            auto tail = part.find_last_not_of(L" \t");
            if (tail != Str::npos) {
                part.resize(tail + 1);
                guides.push_back(number(part, 0, limit));
                check(guides.size() <= 32, L"每个方向最多 32 条参考线。");
            }
            if (until == Str::npos)
                break;
            from = until + 1;
        }
        sort(guides.begin(), guides.end());
        guides.erase(unique(guides.begin(), guides.end()), guides.end());
        return guides;
    };
    vector<Field> fields{{L"垂直参考线 X", spec(doc.verticalGuides)},
                         {L"水平参考线 Y", spec(doc.horizontalGuides)}};
    if (!form(L"参考线", fields, L"像素坐标用逗号分隔。清空该栏可移除参考线。"))
        return;
    auto vertical = parse(fields[0].value, doc.w), horizontal = parse(fields[1].value, doc.h);
    if (vertical == doc.verticalGuides && horizontal == doc.horizontalGuides)
        return;
    beginEdit(L"设置参考线");
    doc.verticalGuides.swap(vertical);
    doc.horizontalGuides.swap(horizontal);
    commit(false);
    titleBar();
    refresh();
}
void alignLayers(int action) {
    check(!doc.sel.active() && !doc.masking, L"请先取消像素选区并退出蒙版编辑。");
    struct Placement {
        int index, dx = 0, dy = 0;
        Box box;
    };
    vector<Placement> items;
    TransformFrame measure;
    auto current = doc.cur;
    for (int i = 0; i < int(doc.layers.size()); ++i)
        if (doc.selected(i)) {
            auto& layer = doc.layers[i];
            check(!layer.locked && layer.shown(), L"请显示并解锁参与对齐的图层。");
            check(!layer.adjustsExposure(), L"曝光调整层没有图像边界，请从对齐范围中排除。");
            items.push_back({i});
        }
    for (auto& item : items) {
        doc.cur = item.index;
        try {
            item.box = measure.bounds();
        } catch (...) {
            doc.cur = current;
            throw;
        }
    }
    doc.cur = current;
    if (action <= 5) {
        for (auto& item : items) {
            auto z = item.box;
            if (action == 0)
                item.dx = -z.x;
            if (action == 1)
                item.dx = (doc.w - z.w) / 2 - z.x;
            if (action == 2)
                item.dx = doc.w - z.right();
            if (action == 3)
                item.dy = -z.y;
            if (action == 4)
                item.dy = (doc.h - z.h) / 2 - z.y;
            if (action == 5)
                item.dy = doc.h - z.bottom();
        }
    } else {
        check(items.size() >= 3, L"平均分布需要至少三个图层。");
        auto center2 = [&](const Placement& item) {
            return action == 6 ? 2 * item.box.x + item.box.w : 2 * item.box.y + item.box.h;
        };
        stable_sort(items.begin(), items.end(),
                    [&](const auto& a, const auto& b) { return center2(a) < center2(b); });
        int first = center2(items.front()), last = center2(items.back());
        for (int i = 1; i + 1 < int(items.size()); ++i) {
            int offset =
                rnd((first + (last - first) * i / double(items.size() - 1) - center2(items[i])) * .5);
            if (action == 6)
                items[i].dx = offset;
            else
                items[i].dy = offset;
        }
    }
    if (none_of(items.begin(), items.end(), [](const auto& item) { return item.dx || item.dy; }))
        return;
    beginEdit(L"对齐与分布图层");
    try {
        for (const auto& item : items) {
            if (!item.dx && !item.dy)
                continue;
            auto& layer = doc.layers[item.index];
            if (layer.img.obj)
                layer.img =
                    studio::reframe(layer.img, studio::Affine::shift(item.dx, item.dy), doc.w, doc.h);
            else {
                auto recipe = translatedType(layer.img.type, item.dx, item.dy);
                layer.img = shifted(layer.img, item.dx, item.dy, doc.w, doc.h);
                layer.img.type = move(recipe);
            }
            if (layer.mask.w)
                layer.mask = shifted(layer.mask, item.dx, item.dy, doc.w, doc.h, gray(0));
        }
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}

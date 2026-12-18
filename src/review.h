#pragma once
void updateFonts();

namespace review {
void expectGrid(const Grid& x, const Grid& y) {
    check(x.w == y.w && x.h == y.h, L"Grid size");
    vector<P> a(x.w), b(x.w);
    for (int j = 0; j < x.h; ++j) {
        x.row(j, a.data());
        y.row(j, b.data());
        check(a == b, L"Grid pixels");
    }
}
void scene(int w, int h, P base = 0) {
    Doc d;
    d.w = w;
    d.h = h;
    d.layers.emplace_back(L"内容", w, h, base);
    fresh(move(d), L"Test");
    feedbackTime = 0;
    pointer(-40, -40);
}
void fillSample(Grid& im) {
    im.each(im.area(), [](int x, int y, P& p) {
        p = rgb((x * 73 + y * 5) % 256, (y * 37 + x * 157) % 256, (x ^ y) % 256,
                (x * 67 + y * 41) % 256);
    });
}
void alphaTest() {
    scene(129, 131);
    auto& l = doc.layer();
    l.img.base = rgb(245, 29, 21, 128);
    l.mask = Grid(doc.w, doc.h, gray(128));
    l.opacity = 33;
    check(a(sample(0, 0)) == 9 && sample(0, 0) == doc.pix(0, 0), L"Mask rounding");
    l.mask.put(0, 0, gray(128));
    invalidate(doc.area());
    startPreview(CURVES);
    check(a(sample(0, 0)) == 9, L"Alpha preview");
    endPreview(false);
    saveFile(L"alpha.psd");
    auto back = readPSD(L"alpha.psd");
    check(!compatibility && a(back.pix(0, 0)) == 9, L"Alpha reopen");
    fillSample(doc.target());
    doc.layer().mask.each(doc.area(), [](int x, int y, P& p) { p = gray((x + y) % 256); });
    doc.layers.insert(doc.layers.begin(), Layer(L"背景", doc.w, doc.h, rgb(42, 47, 88, 197)));
    doc.select(1);
    for (int j = 0; j < modeCount; ++j) {
        doc.layer().mode = j;
        invalidate(doc.area());
        for (int y = 0; y < doc.h; ++y)
            for (int x = 0; x < doc.w; ++x)
                check(doc.pix(x, y) == sample(x, y), L"Direct and tiled composite");
    }
    bake();
    Grid before = flat;
    command(APPLYMASK);
    bake();
    expectGrid(before, flat);
    undo();
    bake();
    expectGrid(before, flat);
    check(doc.layer().mask.w == 129, L"Mask undo");
    command(STAMPVISIBLE);
    expectGrid(before, doc.target());
    check(doc.layers.size() == 3, L"Stamp preserves layers");
    fillSelection(0xff121314);
    undo();
    expectGrid(before, doc.target());
    undo();
    check(doc.layers.size() == 2, L"Stamp undo");
}
void blurReference(int radius) {
    Grid ref = doc.target();
    auto z = doc.sel.box(doc.area());
    for (int pass = 0; pass < 2; ++pass) {
        Grid next = ref;
        // Direct original sum over the entire image. Selection applied after the second pass.
        next.each(ref.area(), [&](int x, int y, P& p) {
            int rr = 0, gg = 0, bb = 0, aa = 0;
            for (int d = -radius; d <= radius; ++d) {
                P q = ref.get(clamp(x + (pass ? 0 : d), 0, ref.w - 1),
                              clamp(y + (pass ? d : 0), 0, ref.h - 1));
                aa += a(q);
                rr += r(q) * a(q);
                gg += g(q) * a(q);
                bb += b(q) * a(q);
            }
            p = aa ? rgb(rr / aa, gg / aa, bb / aa, aa / (2 * radius + 1)) : 0;
        });
        ref = move(next);
    }
    Grid orig = doc.target(), expected = orig;
    expected.each(z, [&](int x, int y, P& p) {
        if (doc.sel.has(x, y))
            p = ref.get(x, y);
    });
    effect(BLUR, radius);
    expectGrid(expected, doc.target());
    undo();
    expectGrid(orig, doc.target());
    undo(true);
    expectGrid(expected, doc.target());
    undo();
    future.clear();
}
void allBlurs() {
    for (int radius = 1; radius <= 60; radius++) {
        scene(3 + radius % 8, 5 + radius % 7);
        fillSample(doc.target());
        blurReference(radius);
    }
    for (auto sz : {1, 127, 128, 129, 267}) {
        scene(sz, 133);
        fillSample(doc.target());
        blurReference(60);
        if (sz > 10) {
            ellipseSelect({2, 3, sz - 6, 125});
            blurReference(17);
            doc.sel = {{1, 2, sz - 3, 129}};
            blurReference(1);
            doc.layer().mask = Grid(sz, 133, gray(122));
            doc.masking = true;
            doc.target().put(9, 50, gray(10));
            blurReference(12);
        }
    }
}
void translation() {
    scene(389, 289);
    doc.target().each({118, 115, 159, 145},
                      [](int x, int y, P& p) { p = rgb(x % 256, y % 256, 10, (x + y) % 256); });
    Grid original = doc.target();
    bake();
    Grid originalFlat = flat;
    for (int dx : {-400, -128, -17, 0, 1, 10, 128, 379})
        for (int dy : {-189, -1, 1, 137, 270}) {
            translatePixels(dx, dy);
            bake();
            for (int y = 0; y < doc.h; y++)
                for (int x = 0; x < doc.w; x++) {
                    auto q = over(0, original.get(x - dx, y - dy));
                    check(doc.target().get(x, y) == q && sample(x, y) == q, L"Translation mismatch");
                }
            undo();
            bake();
            expectGrid(doc.target(), original);
            expectGrid(flat, originalFlat);
        }
    scene(3840, 2160);
    doc.target().put(1320, 800, 0xff226633);
    for (int i = 0; i < 1000; ++i) {
        translatePixels(1, 0);
        check(count_if(doc.target().data.begin(), doc.target().data.end(),
                       [](const auto& q) { return bool(q); }) == 1,
              L"Unexpected empty tile growth");
        undo();
        check(doc.target().get(1320, 800) == 0xff226633, L"Undo position");
    }
    command(LOADALPHA);
    check(doc.sel.has(1320, 800) && !doc.sel.has(1321, 800), L"Load alpha");
    command(NONE);
    command(CENTERLAYER);
    check(doc.target().get(1919, 1079) == 0xff226633, L"Center layer");
}
void typography() {
    scene(853, 510, 0xff152623);
    setType({L"夜色\\nStudio 01", L"微软雅黑", 55, 32, 68, true, 0xe8bdebb5}, false);
    auto old = doc.target();
    check(typeFingerprint(old) != typeFingerprint(Grid(853, 510)), L"Text is empty");
    nudge(10, 1);
    check(doc.target().type && doc.target().type->x == 65, L"Type move");
    command(DUP);
    check(doc.target().type != nullptr, L"Copy type");
    auto spec = *doc.target().type;
    spec.content = L"日常影像";
    spec.ink = 0xfff2be85;
    spec.y = 305;
    setType(spec, true);
    saveFile(L"text.psd");
    saveFile(L"text.png");
    auto expected = doc.target(), bg = doc.layers[1].img;
    auto d = readPSD(L"text.psd");
    check(!compatibility && d.layers.size() == 3 && d.layer().img.type &&
              d.layer().img.type->content == spec.content && d.layers[1].img.type &&
              d.layers[1].img.type->content == L"夜色\\nStudio 01",
          L"Editable type PSD");
    expectGrid(d.layer().img, expected);
    expectGrid(d.layers[1].img, bg);
    fresh(move(d), L"text.psd");
    command(RASTERIZE);
    check(!doc.target().type, L"Rasterize");
    command(UNDO);
    check(bool(doc.target().type), L"Restore editable type");
    spec.content = L"春日";
    setType(spec, true);
    check(doc.target().type->content == L"春日", L"Reedit after PSD reopen");
    fillSelection(0xfff1a615);
    check(!doc.target().type, L"Raster invalidation");
    undo();
    check(doc.target().type && doc.target().type->content == L"春日", L"Edit undo");
    undo();
    expectGrid(doc.target(), expected);
    check(doc.target().type && doc.target().type->content == L"日常影像", L"Original type");
    protectedPSD = L"text.psd";
    check(originalDocument(L".\\text.psd") && !originalDocument(L"text.png"), L"Original protection");
    protectedPSD.clear();
    HANDLE locked =
        CreateFileW(L"text.psd", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    check(locked != INVALID_HANDLE_VALUE, L"Failed to lock test file");
    bool rejected = false;
    try {
        saveFile(L"text.psd");
    } catch (Error&) {
        rejected = true;
    }
    CloseHandle(locked);
    check(rejected, L"Sharing conflict");
    auto prior = readPSD(L"text.psd");
    expectGrid(prior.layer().img, expected);
    check(GetFileAttributesW((L"text.psd." + to_wstring(GetCurrentProcessId()) + L".tmp").c_str()) ==
              INVALID_FILE_ATTRIBUTES,
          L"Temporary file remained");
    bool failed = false;
    try {
        saveFile(L"text.unsupported");
    } catch (Error&) {
        failed = true;
    }
    check(failed && GetFileAttributesW(L"text.unsupported") == INVALID_FILE_ATTRIBUTES, L"Failed save");
}
// Compare a live integer translation with the actual rendered composite after commit.
// An independent reference is needed where old builds had different alpha rounding.
void movingReference() {
    dpi = 1;
    updateFonts();
    SetWindowPos(win, 0, 0, 0, 1152, 760, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    layout();
    Buffer surface;
    surface.make(pw, ph);
    for (int kind : {0, 1, 2}) {
        scene(269, 187, 0xff282848);
        doc.add(Layer(L"A", doc.w, doc.h));
        fillSample(doc.target());
        doc.add(Layer(L"B", doc.w, doc.h));
        fillSample(doc.target());
        if (kind == 1) {
            doc.layer().mask = Grid(doc.w, doc.h);
            doc.layer().mask.each(doc.area(), [](int x, int y, P& p) { p = gray((x + y) % 256); });
            doc.layer().opacity = 161;
            doc.layer().mode = 2;
        }
        if (kind == 2) {
            ellipseSelect({13, 15, 192, 159});
            doc.layer().opacity = 208;
        }
        zoom = 1;
        center();
        tool = BRUSH; // Suppress transform handles to compare the complete pixel plane.
        drag = TOOL + MOVE;
        xf.reset();
        xf.dx = 9;
        xf.dy = -11;
        paint(surface.dc, {0, 0, pw, ph});
        GdiFlush();
        auto selection = doc.sel;
        drag = 0;
        xf.reset();
        transformPixels(1, 1, 0, 9, -11);
        bake();
        for (int y = 0; y < doc.h; ++y)
            for (int x = 0; x < doc.w; ++x) {
                if (kind == 2 && selection.has(x, y) &&
                    (!selection.has(x - 1, y) || !selection.has(x + 1, y) || !selection.has(x, y - 1) ||
                     !selection.has(x, y + 1)))
                    continue;
                P q = surface.ptr[(oy + y) * pw + ox + x];
                check(((q ^ sample(x, y)) & 0xffffff) == 0, L"Move preview vs commit");
            }
    }
}
void renderAndCheck() {
    Buffer buffer;
    auto drawAll = [&] {
        paint(buffer.dc, {0, 0, pw, ph});
        GdiFlush();
    };
    scene(1334, 811, 0xff425062);
    doc.add(Layer(L"标记", doc.w, doc.h));
    doc.target().each({405, 272, 68, 71},
                      [](int x, int y, P& p) { p = rgb(223, 154, 132, (x + y) % 256); });
    recordedDamage = CreateRectRgn(0, 0, 0, 0);
    for (double scale : {1., 1.25, 1.5, 2.}) {
        dpi = scale;
        updateFonts();
        SetWindowPos(win, 0, 0, 0, S(1030), S(680), SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
        layout();
        fit();
        buffer.make(pw, ph);
        vector<P> snapshot(size_t(pw) * ph);
        for (int layoutIndex : {0, 1, 2}) {
            switchLayout(layoutIndex, false);
            for (int useTool : {int(BRUSH), int(MOVE)}) {
                tool = useTool;
                pointer(-20, -20);
                feedbackTime = 0;
                drawAll();
                SetRectRgn(recordedDamage, 0, 0, 0, 0);
                nudge(1, -1);
                RECT bbox{};
                check(GetRgnBox(recordedDamage, &bbox) > NULLREGION, L"No repaint");
                PaintDamage damage(win);
                damage.draw(buffer.dc, bbox);
                GdiFlush();
                copy_n(buffer.ptr, snapshot.size(), snapshot.data());
                auto hits = controls;
                for (auto& m : mini)
                    m.revision = 0;
                histogram.stamp = 0;
                drawAll();
                if (memcmp(snapshot.data(), buffer.ptr, snapshot.size() * sizeof(P))) {
                    size_t i = 0;
                    while (i < snapshot.size() && snapshot[i] == buffer.ptr[i])
                        ++i;
                    throw Error{L"Region pixels, dpi " + num(rnd(scale * 100)) + L", layout " +
                                num(layoutIndex) + L", tool " + num(useTool) + L", at " +
                                num(int(i % pw)) + L"," + num(int(i / pw))};
                }
                check(hits.size() == controls.size(), L"Control count");
                for (size_t i = 0; i < hits.size(); ++i)
                    check(hits[i].id == controls[i].id && hits[i].tip == controls[i].tip &&
                              !memcmp(&hits[i].box, &controls[i].box, sizeof(Box)),
                          L"Control hit test");
                undo();
            }
        }
        switchLayout(0, false);
        command(EFFECT + PHOTO_LOOK);
        for (int group = 0; group < studio::lookGroupCount; ++group) {
            command(LOOK_GROUP + group);
            drawAll();
            auto target = [&](int id) {
                auto hit = find_if(controls.begin(), controls.end(), [&](auto& c){return c.id == id;});
                check(hit != controls.end(), L"Control unavailable");
                auto box = hit->box;
                check(testHit(box.x + box.w/2, box.y + box.h/2) == id && box.right() <= W && box.bottom() <= H - 36,
                      L"Unreachable or overlapping control");
                return box;
            };
            auto search = target(COMMAND_SEARCH);
            check(search.x >= target(MENU+7).right() && search.right() < target(NEW).x, L"Search next to Help");
            for (int id : studio::lookGroups[group].ids)
                target(LOOK_FIRST + id);
            target(LOOK_GROUP + group);
            target(APPLY); target(CANCELFX); target(PARAM + 1); target(COMPARE);
        }
        command(CANCELFX);
        doc.sel = {{412,280,32,41}};
        command(EDGE_MASK);
        drawAll();
        for (int id : {int(EDGE_CHECKER),int(EDGE_OVERLAY),int(EDGE_MORE),int(EDGE_ADD),int(EDGE_SUB),
                       int(PARAM),PARAM+2,int(COMPARE),int(RESETFX),int(CANCELFX),int(APPLY)}) {
            auto it = find_if(controls.begin(),controls.end(),[&](auto& c){return c.id==id;});
            check(it!=controls.end(),L"Missing edge control");
            Box z=it->box;
            check(testHit(z.x+z.w/2,z.y+z.h/2)==id && z.right()<=W && z.bottom()<=H-36,
                  L"Unreachable edge control");
        }
        command(CANCELFX);
        doc.sel={};
        startPreview(CURVES);
        drawAll();
        auto point =
            find_if(controls.begin(), controls.end(), [](auto& c) { return c.id == CURVEPOINT + 1; });
        check(point != controls.end(), L"Curve point missing");
        int x = S(point->box.x + 11), y = S(point->box.y + 6);
        pointer(x, y);
        mouseStart();
        mouseEnd(x, y);
        check(params[1].value == 255 && previewActive, L"Curve drag");
        bake();
        int before = int(count(valid.begin(), valid.end(), 1));
        setParam(1, 255);
        check(before == count(valid.begin(), valid.end(), 1), L"Redundant parameter");
        command(COMPARE);
        setParam(1, 255);
        check(!previewBefore, L"Before state");
        auto original = doc.target();
        auto layers = doc.layers.size();
        int index = doc.cur;
        bake();
        Grid target = flat;
        command(COPYFX);
        check(!doc.layers[index].visible && doc.layers.size() == layers + 1, L"Adjustment copy");
        expectGrid(original, doc.layers[index].img);
        bake();
        expectGrid(target, flat);
        command(UNDO);
        check(doc.layers.size() == layers && doc.layer().visible, L"Undo adjustment copy");
        expectGrid(original, doc.target());
        startPreview(CURVES);
        command(CANCELFX);
    }
    DeleteObject(recordedDamage);
    recordedDamage = nullptr;
    dpi = 1;
    updateFonts();
    SetWindowPos(win, 0, 0, 0, 1380, 868, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    layout();
    fresh(demo(), L"分层示例");
    tool = TEXTTOOL;
    setType({L"晚风入画", L"微软雅黑", 96, 86, 78, true, 0xfffaf2d7}, false);
    feedbackTime = 0;
    pointer(-20, -20);
    screenShot(L"typography.png");
    saveFile(L"workshop.psd");
    doc.select(0);
    tool = BRUSH;
    startPreview(CURVES);
    setParam(1, 168);
    screenShot(L"curves.png");
    endPreview(false);
}
int run() {
    FILE* log = nullptr;
    _wfopen_s(&log, L"review.txt", L"wb");
    if (!log)
        return 2;
    auto report = [&](const char* label) {
        memory();
        fprintf(log, "%s PASS  peakWS=%llu peakCommit=%llu GDI=%lu\n", label, peakWS, peakPriv,
                GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
        fflush(log);
    };
    try {
        alphaTest();
        report("Alpha / 12 blend modes / apply mask / stamp and undo");
        allBlurs();
        report("Box blur radii 1-60 / tile edges / selection / mask / undo redo");
        translation();
        report("40 offset combinations / 1000 translations with undo / alpha selection / center");
        typography();
        report("Type layer edit duplicate nudge PSD reopen rasterize undo / save error and file "
               "protection");
        movingReference();
        report("Movement preview vs commit, normal / mask / elliptical selection");
        renderAndCheck();
        report("4 DPI x 3 workspaces x 2 tools, full DIB and hit list parity / edge panel / curve handles and "
               "adjustment copies");
        check(peakWS < 100000000 && peakPriv < 100000000, L"Memory");
        fprintf(log, "WS limit %d private limit %d\nPASS\n", hardWS, hardPriv);
        fclose(log);
        return 0;
    } catch (Error& e) {
        char msg[1024]{};
        WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, msg, sizeof(msg), nullptr, nullptr);
        fprintf(log, "ERROR %s\n", msg);
    } catch (...) {
        fprintf(log, "ERROR exception\n");
    }
    fclose(log);
    return 1;
}
} // namespace review

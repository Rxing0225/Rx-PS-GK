#pragma once
template<class Log> void interactionTests(Log report) {
    useLiveModifiers = false;
    auto key = [](int k, int mods = 0) {
        testModifiers = mods;
        SendMessageW(win, WM_KEYDOWN, k, 0);
        SendMessageW(win, WM_KEYUP, k, 0);
        testModifiers = 0;
    };
    auto mouse = [](int msg, double x, double y) {
        SendMessageW(win, msg, msg == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(sx(x), sy(y)));
    };
    auto click = [&](int x, int y) {
        mouse(WM_LBUTTONDOWN, x + .5, y + .5);
        mouse(WM_LBUTTONUP, x + .5, y + .5);
    };
    auto control = [](int id) {
        for (auto item : controls)
            if (item.id == id) {
                auto z = dev(item.box);
                auto pt = MAKELPARAM(z.x + z.w / 2, z.y + z.h / 2);
                SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, pt);
                SendMessageW(win, WM_LBUTTONUP, 0, pt);
                return;
            }
        throw Error{L"Missing interaction control " + num(id)};
    };
    P base = rgb(44, 105, 175), accent = rgb(241, 191, 112);
    auto scene = testScene(base, 320, 190);
    scene.layer().img.each({0, 0, 80, 190}, [&](int, int, P& p) { p = accent; });
    fresh(move(scene), L"测试");
    key('W');
    click(14, 42);
    check(!dirty() && past.size() == 1 && doc.sel.active() && !doc.sel.has(82, 1), L"Wand step");
    click(28, 36);
    check(past.size() == 1, L"Repeated wand did not add a step");
    key('Z', 1);
    check(!doc.sel.active() && !dirty(), L"Ctrl+Z wand");
    key('Z', 3);
    check(doc.sel.has(14, 42) && !doc.sel.has(85, 18), L"Ctrl+Shift+Z wand");
    for (int k : {'M','O','L'}) {
        key(k);
        mouse(WM_LBUTTONDOWN, 90.5, 20.5);
        if (k == 'L') {
            mouse(WM_MOUSEMOVE, 180.5, 20.5);
            mouse(WM_MOUSEMOVE, 180.5, 120.5);
        }
        mouse(WM_LBUTTONUP, k == 'L' ? 90.5 : 180.5, 120.5);
        check(doc.sel.active() && doc.sel.has(121, 63) && !doc.sel.has(8, 5), L"Mouse selection");
        mouse(WM_LBUTTONDOWN, 24.5, 34.5);
        mouse(WM_MOUSEMOVE, 110.5, 86.5);
        key(VK_ESCAPE);
        check(!drag && !doc.sel.has(12, 3) && doc.sel.has(121, 63), L"Escape keeps selection");
        key('D', 1);
        check(!doc.sel.active(), L"Deselect");
        key('Z', 1);
        check(doc.sel.active() && doc.sel.has(121, 63), L"Restore deselection");
        key('Z', 1);
        check(!doc.sel.has(121, 63) && doc.sel.has(14, 42) && !dirty(), L"Selection undo order");
    }
    key('A', 1);
    key('I', 3);
    check(!doc.sel.active(), L"Invert full selection");
    key('Z', 1);
    check(doc.sel.active() && doc.sel.has(319, 189), L"Invert undo");
    key('Z', 1);
    fillSelection(gray(60));
    key('D', 1);
    key('Z', 1);
    check(doc.pix(0, 0) == gray(60) && doc.sel.active(), L"Undo selection before pixels");
    key('Z', 1);
    check(doc.pix(0, 0) == accent && !dirty(), L"Undo pixels");
    key('Z', 1);
    check(past.empty() && !doc.sel.active() && !dirty(), L"Undo first wand");
    report("Ctrl+Z / Ctrl+Shift+Z across wand, rectangle, ellipse, lasso, cancel, Ctrl+D, invert, pixel edit");
    key('T');
    fontSize = 31;
    strength = 77;
    color(gray(246));
    click(112, 18);
    check(live.edit && pending && doc.layers.size() == 2, L"Click T");
    SendMessageW(live.edit, WM_CHAR, L'测', 0);
    check(live.spec.content == L"测" && doc.layer().img.type, L"Native keystroke live preview");
    SendMessageW(live.edit, WM_UNDO, 0, 0);
    check(live.spec.content.empty() && pending && !doc.layer().img.type, L"Local typing undo");
    SendMessageW(live.edit, EM_REPLACESEL, TRUE, LPARAM(L"晚风"));
    auto first = typeFingerprint(doc.layer().img);
    check(doc.layer().img.type && doc.layer().img.type->content == L"晚风" &&
              first != typeFingerprint(Grid(doc.w, doc.h)), L"Immediate Chinese preview");
    SendMessageW(live.edit, EM_REPLACESEL, TRUE, LPARAM(L"\r\n日落"));
    check(doc.layer().img.type->content == L"晚风\n日落" && typeFingerprint(doc.layer().img) != first,
          L"Multiline preview");
    screenShot(L"draft.png");
    control(TYPE_PICK);
    check(live.picking, L"Pick button");
    click(22, 70);
    check(live.spec.ink == alpha(accent, opacity()) && !live.picking, L"Text color and alpha");
    testModifiers = 4;
    click(311, 171);
    testModifiers = 0;
    check(live.spec.ink == alpha(base, opacity()), L"Alt sample");
    control(TOOL + PICK);
    click(15, 115);
    auto ink = doc.layer().img.type->ink;
    check(ink == alpha(accent, opacity()), L"Tool rail sample");
    textKey(VK_RETURN, true);
    check(!pending && !live.edit && past.size() == 1 && dirty(), L"Text committed once");
    auto raster = typeFingerprint(doc.layer().img);
    key('I');
    click(310, 180);
    check(doc.layer().img.type && doc.layer().img.type->ink == alpha(base, opacity()) &&
          typeFingerprint(doc.layer().img) != raster, L"I recolors editable type");
    key('Z', 1);
    check(doc.layer().img.type->ink == ink && typeFingerprint(doc.layer().img) == raster, L"Undo recolor");
    key(VK_RETURN, 1);
    SendMessageW(live.edit, EM_REPLACESEL, TRUE, LPARAM(L"取消"));
    textKey(VK_ESCAPE, false);
    check(!live.edit && !pending && typeFingerprint(doc.layer().img) == raster && past.size() == 1 &&
          future.size() == 1, L"Cancel preserves redo and old text");
    saveFile(L"live.rxp");
    auto restored = studio::readProject(L"live.rxp");
    check(restored.layer().img.type && restored.layer().img.type->content == L"晚风\n日落" &&
              restored.layer().img.type->ink == ink, L"Live text RXP");
    key('Z', 1);
    check(doc.layers.size() == 1 && !dirty(), L"Undo text insertion");
    report("Native edit: CJK input, multiline live raster, Alt/eyedropper, opacity, commit, Esc, undo, RXP");
    strength = 100;
    setTool(MOVE);
    command(PERSPECTIVE);
    mouse(WM_LBUTTONDOWN, 0, 0);
    mouse(WM_MOUSEMOVE, 55, 14);
    mouse(WM_LBUTTONUP, 55, 14);
    check(perspective.active && perspective.points[0].x == 55 && !dirty(), L"Perspective corner drag");
    auto expected = perspective.pixel(74, 37, false, nullptr);
    key(VK_RETURN);
    check(!perspective.active && !doc.pix(0, 0) && doc.pix(74, 37) == expected && doc.layers.size() == 2,
          L"Commit perspective preview");
    key('Z', 1);
    command(PERSPECTIVE);
    key(VK_ESCAPE);
    check(!perspective.active && !dirty() && doc.layers.size() == 1, L"Cancel perspective preview");
    report("Direct perspective handles, Enter, sampled preview vs copy, Ctrl+Z and Esc");
    setSelection({{0, 0, 80, doc.h}}, L"选区");
    key('A', 3);
    check(previewActive && !previewWhole, L"Single layer look");
    array<P, studio::lookCount> colors{};
    for (int i = 0; i < studio::lookCount; ++i) {
        command(LOOK_FIRST + i);
        colors[i] = sample(27, 50);
        check(colors[i] != accent && sample(160, 109) == base, L"Preset selection isolation");
        check(find(colors.begin(), colors.begin() + i, colors[i]) == colors.begin() + i, L"Distinct looks");
    }
    check(r(colors[7]) == g(colors[7]) && r(colors[7]) == b(colors[7]), L"Silver mono");
    setParam(1, 0);
    command(APPLY);
    check(!dirty() && sample(27, 50) == accent, L"Strength zero is a no-op");
    command(EFFECT + PHOTO_LOOK);
    command(LOOK_FIRST + 3);
    setParam(1, 65);
    auto adjusted = sample(27, 50);
    key(VK_OEM_5);
    check(sample(27, 50) == accent, L"Before");
    command(APPLY);
    check(sample(27, 50) == adjusted && sample(160, 109) == base, L"Selected preview consistency");
    key('Z', 1);
    key('D', 1);
    auto multi = testScene(alpha(base, 83), 320, 190);
    multi.add(Layer(L"光", 320, 190, alpha(accent, 96)));
    fresh(move(multi), L"半透明合成");
    P original = sample(113, 52);
    command(EFFECT + PHOTO_LOOK);
    check(previewWhole, L"Multiple visible layers default to full copy");
    screenShot(L"presets.png");
    control(LOOK_GROUP + 4);
    screenShot(L"cinema.png");
    control(LOOK_FIRST + 2);
    check(params[0].value == 2, L"Click photo look");
    control(LOOK_LAYER);
    check(!previewWhole, L"Layer scope");
    control(LOOK_WHOLE);
    auto graded = sample(113, 52);
    command(COMPARE);
    command(APPLY);
    check(graded != original && a(graded) == a(original) && graded == doc.pix(113, 52) &&
          doc.layers.size() == 3 && !doc.layers[0].visible, L"Composite preview and no alpha doubling");
    key('Z', 1);
    check(doc.layers.size() == 2 && sample(113, 52) == original && !dirty(), L"Original stack restored");
    command(EFFECT + PHOTO_LOOK);
    key(VK_ESCAPE);
    check(!previewActive && !previewWhole && !dirty(), L"Cancel whole look");
    report("20 photo looks, scope, preview, compare, selection, zero strength, full-stack alpha, cancel and undo");
    fresh(testScene(base), L"智能预设");
    studio::convertCurrent();
    command(EFFECT + PHOTO_LOOK);
    command(LOOK_FIRST + 4);
    setParam(1, 72);
    auto smartPreview = sample(6, 4);
    command(APPLY);
    check(doc.layer().img.obj && doc.pix(6, 4) == smartPreview, L"Smart look preview");
    saveFile(L"smart-look.rxp");
    auto smart = studio::readProject(L"smart-look.rxp");
    auto obj = smart.layer().img.obj;
    check(Bin(L"smart-look.rxp", false).str(4) == "RXP7" && obj && obj->adjustments.size() == 1 &&
              obj->adjustments[0].op == PHOTO_LOOK && obj->adjustments[0].u == 4 &&
              obj->adjustments[0].v == 72 && smart.pix(6, 4) == smartPreview, L"RXP7 smart look");
    bool rejected = false;
    try {
        studio::Tone{PHOTO_LOOK, studio::lookCount, 100, 0}.validate();
    } catch (const Error&) { rejected = true; }
    check(rejected, L"Unknown look rejected");
    report("Smart preset, RXP7 reopen, parameter validation and preview parity");
    command(EFFECT + PHOTO_LOOK);
    command(LOOK_FIRST + 17);
    setParam(1, 62);
    command(APPLY);
    saveFile(L"smart-expanded.rxp");
    auto newer = studio::readProject(L"smart-expanded.rxp");
    auto last = newer.layer().img.obj->adjustments.back();
    check(Bin(L"smart-expanded.rxp", false).str(4) == "RXP8" && last.u == 17 && last.v == 62 &&
          newer.pix(4,4) == doc.pix(4,4), L"Smart look RXP8 reopen");
    report("RXP8 combined original + new recipes, amount, preview and reopen");
    auto field = testScene(base, 320, 190);
    field.layer().img.each({0, 0, 80, 190}, [&](int, int, P& p) { p = accent; });
    fresh(move(field), L"交互");
    key('W');
    click(2,2);
    key('M');
    auto marquee = [&](int mods, double x, double y, double xx, double yy) {
        testModifiers = mods;
        mouse(WM_LBUTTONDOWN, x + .5, y + .5);
        mouse(WM_LBUTTONUP, xx + .5, yy + .5);
        testModifiers = 0;
    };
    marquee(2, 65, 15, 161, 40);
    check(doc.sel.has(9, 90) && doc.sel.has(141, 32) && !doc.sel.has(141, 49), L"Shift union");
    P keep = fg;
    key('W');
    testModifiers = 4;
    click(7, 3);
    testModifiers = 0;
    check(!doc.sel.has(7,3) && doc.sel.has(150,28) && fg == keep, L"Alt wand subtraction");
    key('Z', 1);
    key('M');
    key('M', 2);
    check(tool == OVALSEL, L"Shift M ellipse");
    marquee(6, 100, 20, 185, 74);
    check(doc.sel.has(130,33) && !doc.sel.has(130,58) && !doc.sel.has(7,3), L"Ellipse intersection");
    size_t steps = past.size();
    marquee(6, 2, 1, 15, 12);
    check(past.size() == steps && doc.sel.has(130,33), L"Empty intersection preserved");
    key('M', 2);
    check(tool == RECTSEL && !dirty(), L"Shift M rectangle");
    command(NONE);
    report("Selection modifiers: Shift union, Alt wand subtraction, Shift+Alt intersection, empty guard, Shift+M");
    screenShot(L"header.png");
    control(COMMAND_SEARCH);
    check(finder.edit != nullptr, L"Top search button");
    SetWindowTextW(finder.edit, L"无结果abcdefgh");
    check(finder.matches.empty(), L"No match");
    searchKey(VK_RETURN, false);
    check(finder.edit && !dirty(), L"Do not run missing results");
    SetWindowTextW(finder.edit, L" Camera RAW ");
    check(!finder.matches.empty() && finder.matches.front().id == EFFECT + PHOTO_LOOK, L"English alias");
    SetWindowTextW(finder.edit, L"ctrl + shift + a");
    check(!finder.matches.empty() && finder.matches.front().id == EFFECT + PHOTO_LOOK, L"Normalized shortcut");
    SetWindowTextW(finder.edit, L"美食");
    searchKey(VK_RETURN, false);
    check(!finder.edit && previewActive && params[0].value == 17, L"Search launches exact recipe");
    setParam(1, 42);
    array<int, studio::lookCount> visits{};
    for (int i = 0; i < studio::lookCount; ++i) {
        visits[params[0].value]++;
        key(VK_DOWN);
    }
    check(all_of(visits.begin(), visits.end(), [](int count){return count == 1;}) &&
          params[0].value == 17 && params[1].value == 42, L"Traverse 20 recipes; keep amount");
    key(VK_LEFT);
    check(studio::lookPosition(params[0].value)/4 == 2, L"Previous group");
    key(VK_RIGHT);
    key(VK_ESCAPE);
    key('F', 1);
    check(finder.edit && finder.matches.size() > 100, L"Ctrl+F search");
    searchKey(VK_DOWN, false);
    check(finder.index == 1, L"Arrow navigation");
    searchKey(VK_ESCAPE, false);
    key('K', 1);
    check(finder.edit && !dirty(), L"Ctrl+K legacy search");
    SetWindowTextW(finder.edit, L"magic wand");
    auto panel = finder.panel();
    finder.click(panel.x + 25, panel.y + 71);
    check(tool == WAND && !finder.edit && !dirty(), L"Search result mouse activation");
    report("Header search, Ctrl+F/K, live results, English, CJK, no-match, click, arrows, 20 styles, group and amount");
    check(lum(studio::lookPixel(gray(60),8,100)) > 80 && lum(studio::lookPixel(gray(220),9,100)) < 205 &&
          lum(studio::lookPixel(gray(202),16,100)) > 215, L"Lift shadows, soften highlights and brighten background");
    auto tungsten = studio::lookPixel(rgb(222,201,141),11,100);
    check(r(tungsten)-b(tungsten) < 65, L"Reduce tungsten cast");
    for (int i = 0; i < studio::lookCount; ++i)
        for (int v = 0; v < 256; v++) {
            auto test = rgb(v, 255-v, (v*47)%256, v);
            check(studio::lookPixel(test, i, 0) == test && a(studio::lookPixel(test, i, 100)) == v,
                  L"No-op strength / alpha");
        }
    report("Light and cast corrections, 5120 samples for transparency and zero strength");
    auto present = [](int id) {
        return any_of(controls.begin(), controls.end(), [&](const Control& c){return c.id == id;});
    };
    fresh(testScene(base, 320, 190), L"智能工作区");
    studio::convertCurrent();
    command(WORK);
    screenShot(L"design-object.png");
    check(present(REPLACEOBJ) && present(TRANSFORM) && present(OBJINFO), L"Design smart object");
    command(WORK+1);
    screenShot(L"photo-object.png");
    check(present(EXUP) && present(EXDOWN) && present(EFFECT+PHOTO_LOOK) && present(MASTEROUT) &&
          inspectExport(L".png").reduced && !inspectExport(L".tif").reduced, L"Photo smart object");
    report("Smart object context, photo exposure/looks, design replacement, PNG depth vs master TIFF");
    auto scene24 = testScene(0, 320, 190);
    scene24.layer().img.each({50, 40, 80, 56}, [&](int, int, P& p){ p = accent; });
    fresh(move(scene24), L"工作区");
    setTool(BRUSH);
    command(WORK);
    screenShot(L"standard24.png");
    check(present(TRANSFORM) && present(ALIGN_LAYERS) && !present(EFFECT+CURVES), L"Design priority");
    auto designOps = findCommands(L"");
    auto version = doc.id;
    double magnification = zoom;
    control(WORK + 1);
    screenShot(L"photo24.png");
    check(dockPanel == 1 && present(EFFECT+CURVES) && present(EFFECT+PHOTO_LOOK) &&
          present(TOOL+HEAL) && present(LAYERS), L"Photo priority with layers");
    auto photoOps = findCommands(L"");
    check(designOps.size() == photoOps.size() &&
          equal(designOps.begin(), designOps.end(), photoOps.begin(), [](auto& u, auto& v){return u.id == v.id;}),
          L"All commands available in both workspaces");
    control(DOCK_COLOR);
    screenShot(L"color24.png");
    check(workspace == 1 && present(SV) && present(HUE), L"Color in photo workspace");
    control(DOCK_DESIGN);
    screenShot(L"cross24.png");
    check(workspace == 1 && present(ALIGN_LAYERS), L"Design in photo workspace");
    control(COLLAPSE);
    command(WORK);
    check(!folded && !dockPanel && tool == BRUSH && zoom == magnification, L"Separate folding state");
    command(WORK+1);
    check(folded && dockPanel == 1 && doc.id == version && past.empty(), L"Folded state restored");
    command(DOCK_PHOTO);
    key('F',1);
    check(finder.matches.front().id == EFFECT+PHOTO_LOOK, L"Photo search priority");
    finder.close();
    command(WORK);
    key('K',1);
    check(finder.matches.front().id == TRANSFORM, L"Design search priority");
    SetWindowTextW(finder.edit,L"mo bang");
    check(finder.matches.front().id == TOOL + WAND, L"Common pinyin aliases");
    finder.close();
    quickKeys[0] = 1;
    key('1',5);
    check(xf.active && tool == MOVE, L"Assigned shortcut");
    key(VK_ESCAPE);
    quickKeys[0] = 0;
    report("Shared command IDs, panel access, independent folding, view, mode priority, custom keys and pinyin");
    key('T',1);
    mouse(WM_LBUTTONDOWN, 90, 65);
    mouse(WM_LBUTTONUP, 110, 75);
    check(xf.active && xf.dx == 20 && xf.dy == 10 && doc.id == version && past.empty(), L"Transform preview");
    auto nodeDrag = [&](int index, int x, int y) {
        auto node = xf.nodes()[index];
        SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(node.x, node.y));
        SendMessageW(win, WM_LBUTTONUP, 0, MAKELPARAM(sx(x), sy(y)));
    };
    nodeDrag(2, 170, 120);
    check(xf.scale > 1.3 && past.empty(), L"Transform scale");
    nodeDrag(5, 190, 78);
    check(abs(xf.angle) > 1 && past.empty(), L"Transform rotation");
    key(VK_F7);
    key(VK_RETURN);
    check(workspace == 1 && !xf.active && tool == BRUSH && past.size() == 1 && a(doc.pix(110,78)), L"Combined transform");
    key('Z',1);
    key('T',1);
    key(VK_RIGHT,2);
    check(xf.dx == 10, L"Transform nudge");
    key(VK_ESCAPE);
    check(doc.id == version && past.empty() && future.size() == 1 && tool == BRUSH, L"Cancel preserves redo");
    report("Ctrl+T move, scale, rotate, switch mode, Enter commits once, undo, Shift nudge and Esc");
    check(inspectExport(L".jpg").white && inspectExport(L".bmp").warning && !inspectExport(L".png").white,
          L"Exact transparency preflight");
    fresh(testScene(base, 320, 190), L"调色");
    check(!inspectExport(L".jpg").warning, L"No unnecessary warnings");
    command(EFFECT + PHOTO_LOOK);
    command(LOOK_FIRST + 17);
    setParam(1, 61);
    command(TOGGLE_FAVORITE);
    key(VK_F7);
    check(previewActive && params[0].value == 17 && params[1].value == 61 && favorites[17] == 61, L"Preview survives switch");
    command(APPLY);
    command(REPEAT_LOOK);
    check(previewActive && params[0].value == 17 && params[1].value == 61, L"Repeat recipe");
    command(CANCELFX);
    check(CreateDirectoryW(L"graded", nullptr) != FALSE, L"Folder for color copies");
    auto batch = convertFolder(absolutePath(L"to-convert"), absolutePath(L"graded"), 0, {L"clip.png"},
                               [](int, const Str&) {return true;},17,61);
    check(batch.written == 1 && readBitmap(L"graded\\clip.png.png").pix(3,3) ==
          studio::lookPixel(readBitmap(L"to-convert\\clip.png").pix(3,3),17,61), L"Batch look parity");
    report("Transparent JPEG/BMP vs PNG, opaque JPEG, favorite strength, repeat and batch pixel match");
    auto edge = testScene(base, 100, 60);
    edge.layer().img.each({0,0,50,60},[&](int,int,P& p){p=accent;});
    fresh(move(edge), L"边缘");
    setSelection({{0,0,50,60}},L"选区");
    featherSelectionToMask(3,true);
    check(lum(doc.layer().mask.get(49,25)) > 250 && lum(doc.layer().mask.get(50,25)) < 5 &&
          lum(doc.layer().mask.get(0,0)) == 255 && inspectExport(L".png").flattened, L"Contrast mask");
    undo();
    check(!doc.layer().mask.w && doc.sel.active(), L"Undo edge refinement");
    report("Color edge mask protects contrasting boundaries and canvas edge, undo restores selection");
    fresh(testScene(base, 1600, 1000), L"渐进式预览");
    zoom = .25;
    ox = S(view.x + 12);
    oy = S(view.y + 12);
    previewQueue.enabled = true;
    command(EFFECT+PHOTO_LOOK);
    screenShot(L"progressive.png");
    check(previewQueue.active && !lookSamples.ready, L"Proxy first");
    auto deadline = GetTickCount64() + 12000;
    while (!previewQueue.work && GetTickCount64() < deadline)
        previewQueue.tick();
    check(previewQueue.work != nullptr, L"Async submitted");
    setParam(0,17);
    setParam(1,31);
    key(VK_F7);
    while (previewQueue.active && GetTickCount64() < deadline) {
        previewQueue.tick();
        Sleep(1);
    }
    check(!previewQueue.active && lookSamples.lastLook == 17 && lookSamples.lastAmount == 31 &&
          lookSamples.reduced.at(1) == studio::lookPixel(base,17,31), L"Latest frame wins");
    setParam(0,11);
    screenShot(L"cancel-worker.png");
    previewQueue.tick();
    command(CANCELFX);
    check(!previewQueue.work && !previewQueue.active && lookSamples.pixels.empty() && !dirty(), L"Stop before release");
    previewQueue.enabled = false;
    report("Progressive first paint, background recipe switch, exact pixel, cancellation and teardown");
    fresh(testScene(base,500,320),L"局部字色");
    setTool(TEXTTOOL);
    color(accent);
    fontSize = 48;
    editTypeDialog(40,40,false);
    SendMessageW(live.edit, EM_REPLACESEL, TRUE, LPARAM(L"Ab\r\n修图体验"));
    auto& map = live.map;
    check(map.lines.size() == 2 && map.lines[1].offsets.size() == 5, L"Measure text lines");
    int row = 40+map.step+10;
    mouse(WM_LBUTTONDOWN,40,row);
    mouse(WM_LBUTTONUP,40+map.lines[1].offsets[2],row);
    auto originalLetters = typeFingerprint(doc.layer().img);
    textKey(VK_F7, false);
    testModifiers = 4;
    click(430,260);
    testModifiers = 0;
    check(live.spec.inks.size() == 7 && live.spec.inks[3] == base && live.spec.inks[4] == base &&
          live.spec.inks[5] == accent && originalLetters != typeFingerprint(doc.layer().img), L"Canvas selection color");
    screenShot(L"inline-type.png");
    SendMessageW(live.edit,EM_SETSEL,0,0);
    SendMessageW(live.edit,EM_REPLACESEL,TRUE,LPARAM(L"Z"));
    check(live.spec.inks[4] == base && live.spec.inks[6] == accent, L"Keep colors after insertion");
    auto palette = live.spec.inks;
    finishText(true);
    check(past.size() == 1 && !pending, L"Text after switching mode");
    saveFile(L"mixed.rxp");
    saveFile(L"mixed.psd");
    auto rich = studio::readProject(L"mixed.rxp"), psd = readPSD(L"mixed.psd");
    check(Bin(L"mixed.rxp",false).str(4) == "RXP9" && rich.layer().img.type &&
          rich.layer().img.type->inks == palette && psd.layers.back().img.type &&
          psd.layers.back().img.type->inks == palette &&
          typeFingerprint(renderType(*rich.layer().img.type)) == typeFingerprint(doc.layer().img),
          L"Color text round trip");
    undo();
    check(doc.layers.size() == 1, L"Undo mixed text");
    report("Canvas drag, CRLF offsets, partial eyedropper, typing, F7, undo, RXP9 and PSD text metadata");
    {
        auto image25=testScene(base,320,190);
        image25.layer().img.each({0,0,125,190},[&](int,int,P& p){p=accent;});
        fresh(move(image25),L"修边");
        setSelection({{0,0,125,doc.h}},L"选区");
        command(WORK);
        screenShot(L"edge-start.png");
        check(present(EDGE_MASK), L"Standard edge entry");
        control(EDGE_MASK);
        check(refining && previewActive && edgePreview.value(124,30)>250 && edgePreview.value(125,30)<5,
              L"Guided cutout");
        key(VK_F7);
        screenShot(L"edge.png");
        check(workspace==1 && refining && present(EDGE_WHITE) && present(EDGE_ADD) && present(PARAM+2),
              L"Edge panel survives mode switch");
        control(EDGE_WHITE);
        check(edgePreview.pixel(200,80)==~0u,L"White preview");
        command(EDGE_BLACK);
        check(edgePreview.pixel(200,80)==gray(0),L"Black preview");
        command(EDGE_OVERLAY);
        check(edgePreview.pixel(20,80)==accent && edgePreview.pixel(200,80)!=base,L"Red overlay");
        command(EDGE_GRAY);
        setParam(1,50);
        check(edgePreview.value(125,90)>60,L"Expand even protected hard boundaries");
        setParam(1,0);
        setParam(0,0);
        int feathered=edgePreview.value(124,90);
        check(feathered>120 && feathered<185 && edgePreview.value(0,0)==255,L"Feather and canvas border");
        setParam(1,30);
        check(edgePreview.value(124,90)>feathered,L"Soft edge expansion");
        command(EDGE_MORE);
        check(edgePreview.radius==4 && !dirty() && !doc.layer().mask.w,L"Non destructive radius");
        setParam(2,18);
        mouse(WM_LBUTTONDOWN,161,50);
        mouse(WM_LBUTTONUP,194,50);
        check(edgePreview.value(175,50)==255,L"Add manual edge");
        testModifiers=4;
        click(34,93);
        testModifiers=0;
        check(edgePreview.value(34,93)==0,L"Alt reverse");
        key('Z',1);
        check(edgePreview.value(34,93)==255 && edgePreview.value(175,50)==255,L"Edge local undo");
        key('Z',3);
        key(VK_OEM_5);
        check(edgePreview.pixel(34,93)==~0u && edgePreview.pixel(175,50)==gray(0),L"Compare original selection");
        key(VK_OEM_5);
        command(RESETFX);
        check(edgePreview.value(34,93)==0 && edgePreview.value(175,50)==255,L"Reset protects strokes");
        key(VK_RETURN);
        check(!refining && !previewActive && doc.masking && past.size()==2 && !doc.sel.active() &&
              doc.pix(34,93)==0 && doc.pix(175,50)==base && doc.layer().img.get(34,93)==accent,
              L"Apply mask preserves layer pixels");
        key('Z',1);
        screenShot(L"edge-return.png");
        check(present(EDGE_MASK) && doc.sel.active() && !doc.layer().mask.w,L"Photo edge entry");
        key('R',5);
        check(refining,L"Edge shortcut");
        click(240,80);
        key(VK_ESCAPE);
        check(!refining && !dirty() && doc.sel.has(34,93) && !doc.layer().mask.w && future.size()==1,
              L"Cancel keeps original and redo");
        report("Edge view modes, workspaces, sliders, stroke +/- and undo, compare, confirm, cancel and redo retention");
        ellipseSelect({44,60,79,63},REPLACE_SELECTION);
        for (int rad:{1,3,12}) {
            bool sums=true;
            visitSelectionNeighborhood(rad,[&](int x,int y,int count){
                int expected=0;
                for (int v=y-rad;v<=y+rad;++v)
                    for (int u=x-rad;u<=x+rad;++u)
                        expected+=doc.sel.has(u,v);
                sums &= expected==count;
            });
            check(sums,L"Ring sum vs naive");
        }
        report("Mask rolling neighborhood vs brute-force ellipse at radii 1, 3 and 12");
    }
    {
        fresh(testScene(base,640,420),L"混合段落");
        setTool(TEXTTOOL);
        fontSize=32;
        bold=false;
        color(accent);
        editTypeDialog(20,20,false);
        SendMessageW(live.edit,EM_REPLACESEL,TRUE,LPARAM(L"ABCD HELLO WORLD STUDIO\r\n海报排版"));
        live.spec.paragraphWidth=184;
        live.spec.paragraphAlign=1;
        live.spec.leading=5;
        redrawText();
        check(live.map.lines.size()>=4,L"Soft wrapping");
        SendMessageW(live.edit,EM_SETSEL,0,2);
        setTextStyle(FONTNAME,{L"Arial",58,true});
        redrawText();
        auto colored=rgb(215,247,215);
        sampleText(colored);
        check(live.spec.letters.size()==live.spec.content.size() && live.spec.inks.size()==live.spec.content.size()
              && selectedFont().size==58 && selectedInk()==colored && live.spec.letters[2].size==32,L"Local size and ink");
        auto hash=typeFingerprint(doc.layer().img);
        key('Z',1);
        check(live.spec.inks.empty() && live.spec.letters[0].size==58,L"Undo only color edit");
        key('Z',3);
        check(typeFingerprint(doc.layer().img)==hash && selectedInk()==colored,L"Restore local color");
        auto last=live.map.lines.back();
        int begin=last.begin;
        int x=20+last.left,y=20+last.top+5;
        mouse(WM_LBUTTONDOWN,x,y);
        mouse(WM_LBUTTONUP,x+last.offsets[2],y);
        auto sel=textRange();
        check(sel.first==begin && sel.second==begin+2,L"Hit test soft lines plus CRLF");
        key('B',1);
        check(live.spec.letters[begin].bold && !live.spec.letters[begin+2].bold,L"Selected bold");
        key(VK_F7);
        screenShot(L"styled.png");
        finishText(true);
        check(doc.layer().img.type && doc.layer().img.type->validRuns() && past.size()==1,L"Commit mixed paragraph");
        saveFile(L"styled.rxp");
        saveFile(L"styled.psd");
        auto reopened=studio::readProject(L"styled.rxp"), ps=readPSD(L"styled.psd");
        check(Bin(L"styled.rxp",false).str(4)=="RXPA",L"RXP10 header");
        for (auto* im:{&reopened.layer().img,&ps.layers.back().img}) {
            check(im->type && sameText(*im->type,*doc.layer().img.type) &&
                  typeFingerprint(renderType(*im->type))==typeFingerprint(doc.layer().img),
                  L"Styled paragraph round trip");
        }
        key(VK_RETURN,1);
        SendMessageW(live.edit,EM_SETSEL,1,2);
        SendMessageW(live.edit,EM_REPLACESEL,TRUE,LPARAM(L"文字"));
        check(live.spec.letters.size()==live.spec.content.size() && live.spec.letters[2].size==58 &&
              live.spec.inks[1]==colored && live.spec.letters[3].size==32,L"Inherit font and color");
        key(VK_ESCAPE);
        check(doc.layer().img.type->content==reopened.layer().img.type->content,L"Cancel mixed edit");
        report("Rich paragraphs, aligned wraps, selected face, size, color, bold, local history, insertion, RXP10 and PSD");
        TypeSpec repeat{L"AAA",L"Arial",0,0,20,false,accent};
        repeat.inks={accent,base,accent};
        updateTextRuns(repeat,L"AAAA",1);
        check(repeat.inks==vector<P>{accent,accent,base,accent},L"Repeated character offsets");
        TypeSpec emoji{L"X\U0001F310Y",L"Arial",0,0,20,false,accent};
        emoji.letters.assign(emoji.content.size(),emoji.baseStyle());
        emoji.letters[2].size=35;
        check(!emoji.validRuns(),L"Refuse split UTF16 style");
        report("Repeated-character formatting and UTF16 surrogate style validation");
    }
    {
        auto complex=testScene(rgb(41,37,220,160),720,460);
        complex.layer().img.each(complex.area(),[](int x,int y,P& p){p=rgb(x%256,y%256,(x+y)%256,150);});
        complex.layer().overlay=rgb(128,255,130,80);
        fresh(move(complex),L"合成预览");
        zoom=.625;
        ox=S(view.x+9);oy=S(view.y+9);
        previewQueue.enabled=true;
        command(EFFECT+PHOTO_LOOK);
        command(LOOK_WHOLE);
        command(LOOK_FIRST+11);
        screenShot(L"stack-proxy.png");
        check(previewQueue.active && previewQueue.quickLook==11,L"Stack preview");
        command(LOOK_FIRST+4);
        screenShot(L"stack-change.png");
        check(previewQueue.quickLook==4 && previewQueue.quickPixel(ox,oy)==
              studio::lookPixel(previewQueue.proxy[0],4,100),L"Coarse frame follows latest look");
        auto limit=GetTickCount64()+15000;
        while(previewQueue.active && GetTickCount64()<limit) {
            previewQueue.tick();
            Sleep(1);
        }
        check(!previewQueue.active && lookSamples.lastLook==4,L"Stack settled");
        for(int yy=0;yy<lookSamples.frame.h;yy+=7)
            for(int xx=0;xx<lookSamples.frame.w;xx+=9) {
                double u=(xx+.5)/zoom-.5,v=(yy+.5)/zoom-.5;
                int x0=int(floor(u)),y0=int(floor(v));
                int kx=rnd((u-x0)*255),ky=rnd((v-y0)*255);
                auto read=[&](int i,int j){
                    P p=doc.pix(clamp(i,0,doc.w-1),clamp(j,0,doc.h-1));
                    return over(checker(xx,yy,max(4,S(9))),studio::lookPixel(p,4,100));
                };
                P reference=mix(mix(read(x0,y0),read(x0+1,y0),kx),mix(read(x0,y0+1),read(x0+1,y0+1),kx),ky);
                check(lookSamples.reduced[yy*lookSamples.frame.w+xx]==reference,L"Interpolated alpha reference");
            }
        command(CANCELFX);
        previewQueue.enabled=false;
        report("62.5 percent zoom styled layer, proxy refresh and interpolated checker RGB vs reference");
    }
}

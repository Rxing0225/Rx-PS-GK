#pragma once
bool recoveryWorker = false;
Doc testScene(P color, int width = 32, int height = 24) {
    Doc data;
    data.w = width;
    data.h = height;
    data.layers.emplace_back(L"底稿", width, height, color);
    return data;
}
void colorEdit(P pixel) {
    beginEdit(L"测试修改");
    doc.layer().img.put(0, 0, pixel);
    commit();
}
Str oneBackup() {
    WIN32_FIND_DATAW file;
    auto handle = FindFirstFileW(L"project.rxp.previous.*.rxp", &file);
    check(handle != INVALID_HANDLE_VALUE, L"Backup missing");
    FindClose(handle);
    return file.cFileName;
}
void testRecoveryWorker() {
    wchar_t image[32768]{};
    check(GetModuleFileNameW(nullptr, image, DWORD(size(image))) > 0, L"Worker path");
    Str cmd = Str(L"\"") + image + L"\" --recovery-worker";
    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION child{};
    check(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
                         &child),
          L"Start recovery worker");
    CloseHandle(child.hThread);
    struct Stop {
        HANDLE process;
        ~Stop() {
            if (WaitForSingleObject(process, 0) == WAIT_TIMEOUT) {
                TerminateProcess(process, 19);
                WaitForSingleObject(process, 10000);
            }
            CloseHandle(process);
        }
    } stop{child.hProcess};
    for (int attempt = 0;
         GetFileAttributesW(L"worker-ready") == INVALID_FILE_ATTRIBUTES && attempt < 300; ++attempt) {
        check(WaitForSingleObject(child.hProcess, 25) == WAIT_TIMEOUT, L"Worker failed before snapshot");
    }
    auto files = recovery::entries();
    check(files.size() == 1 && !recovery::available(files[0].path),
          L"Active process holds snapshot lock");
    check(TerminateProcess(child.hProcess, 17) &&
              WaitForSingleObject(child.hProcess, 5000) == WAIT_OBJECT_0,
          L"Simulated abnormal exit");
    check(recovery::available(files[0].path), L"Snapshot lock should release after abnormal exit");
    auto restored = studio::readProject(files[0].path);
    check(restored.w == 32 && restored.layer().img.get(0, 0) == rgb(50, 26, 123),
          L"Crash recovery pixel");
}
void testPSDZip() {
    for (int depth : {8, 16, 32})
        for (int mode : {3, 4}) {
            auto prefix = L"composite-" + num(depth) + L"-" + num(mode) + L"-";
            auto raw = studio::loadPSD(prefix + L"0.psd");
            for (int compression : {2, 3}) {
                auto zipped = studio::loadPSD(prefix + num(compression) + L".psd");
                check(psdReport.zipChannels == mode && psdReport.fallback, L"ZIP composite report");
                for (int y = 0; y < raw.h; ++y)
                    for (int x = 0; x < raw.w; ++x) {
                        if (!raw.layer().img.obj) {
                            check(raw.pix(x, y) == zipped.pix(x, y), L"ZIP RGB 8 composite pixel");
                            continue;
                        }
                        auto a = raw.layer().img.obj->source->at(x, y);
                        auto b = zipped.layer().img.obj->source->at(x, y);
                        check(a.alpha == b.alpha && std::equal(a.c, a.c + 4, b.c), L"ZIP native sample");
                    }
            }
        }
    for (const auto& name : {L"layer-2-0-0-0.psd", L"layer-3-0-0-0.psd", L"layer-3-1-0-0.psd",
                             L"layer-3-0-1-0.psd", L"layer-2-0-0-1.psd"}) {
        auto image = studio::loadPSD(name);
        Str file(name);
        bool clip = file == L"layer-3-1-0-0.psd", group = file == L"layer-3-0-1-0.psd";
        check(psdReport.clipLayers == int(clip) && psdReport.groupMarkers == int(group) &&
                  psdReport.fallback == (clip || group || file == L"layer-2-0-0-1.psd"),
              L"PSD report");
        for (int y = 0; y < image.h; ++y)
            for (int x = 0; x < image.w; ++x) {
                auto v = [=](int c) { return (c * 29 + x * 79 + y * 11) % 256; };
                check(image.pix(x, y) == rgb(v(0), v(1), v(2)), L"ZIP layer or fallback pixel");
            }
    }
    for (const auto& name : {L"invalid.psd", L"overlong.psd"}) {
        bool rejected = false;
        try {
            studio::loadPSD(name);
        } catch (const Error&) {
            rejected = true;
        }
        check(rejected, L"Malformed ZIP must be rejected");
    }
}
#include "interaction_test.h"
int commercialTest() {
    try {
        if (recoveryWorker) {
            recovery::rootOverride = absolutePath(L"worker-recovery");
            newTab(testScene(rgb(1, 2, 3)), L"崩溃工作进程");
            colorEdit(rgb(50, 26, 123));
            // Invoke the real window timer dispatch instead of waiting a minute in the suite.
            SendMessageW(win, WM_TIMER, recovery::timer, 0);
            check(recovery::active.version == doc.id, L"Timer failed to write a snapshot");
            Bin readyFile(L"worker-ready", true);
            readyFile.close();
            Sleep(15000);
            return 4;
        }
        Bin out(L"commercial.txt", true);
        auto report = [&](const char* item) {
            fprintf(out.f, "%s PASS\n", item);
            fflush(out.f);
        };
        recovery::rootOverride = absolutePath(L"worker-recovery");
        testRecoveryWorker();
        report("Abnormal process termination, lock release and restored RXP pixels");
        recovery::rootOverride = absolutePath(L"local-recovery");
        auto first = rgb(23, 49, 177), changed = rgb(100, 200, 49), second = rgb(5, 100, 200);
        newTab(testScene(first), L"原件.rxp");
        colorEdit(changed);
        newTab(testScene(second), L"第二个稿件.rxp");
        colorEdit(rgb(231, 24, 50));
        bool wrote = recoveryTick();
        check(wrote && !recoveryTick() && recovery::entries().size() == 2,
              L"Inactive tab autosave/dedup");
        auto independent = recovery::directory() + L"\\独立工程.rxp";
        studio::writeProject(independent, testScene(first));
        auto otherSnapshot = recovery::active.path;
        safeReplace(otherSnapshot,
                    [&](const Str& tmp) { studio::writeProject(tmp, testScene(changed)); });
        colorEdit(rgb(231, 24, 50));
        check(recoveryTick() && recovery::active.path != otherSnapshot &&
                  recovery::entries().size() == 3,
              L"Recovery ignores manually placed projects and saves to a fresh name on external "
              L"replacement");
        check(studio::readProject(otherSnapshot).pix(0, 0) == changed &&
                  studio::readProject(independent).pix(0, 0) == first,
              L"External recovery files preserved");
        check(tabCount == 2 && activeTab == 1 && tabDirty(0), L"New tab");
        zoom = 1.25;
        ox = 127;
        oy = 46;
        command(TAB_HIT);
        switchTab(1);
        check(zoom == 1.25 && ox == 127 && oy == 46, L"Independent per-tab zoom and pan");
        switchTab(0);
        report("Per-tab zoom and pan");
        check(doc.pix(0, 0) == changed && past.size() == 1, L"Restore first tab");
        undo();
        check(doc.pix(0, 0) == first && !dirty(), L"Independent undo");
        undo(true);
        check(doc.pix(0, 0) == changed, L"Independent redo");
        copyLayerTo(1);
        check(doc.layers.size() == 2 && doc.layer().img.get(0, 0) == changed, L"Complete layer copy");
        undo();
        check(doc.layers.size() == 1 && doc.pix(0, 0) == rgb(231, 24, 50), L"Cross-document copy undo");
        switchTab(0);
        saveProjectAsPath(L"project.rxp");
        colorEdit(second);
        saveProjectAsPath(L"project.rxp");
        check(studio::readProject(oneBackup()).pix(0, 0) == changed, L"Previous project pixels");
        check(studio::readProject(L"project.rxp").pix(0, 0) == second, L"Saved project pixels");
        check(recovery::entries().size() == 2, L"Saved document recovery cleaned");
        openPath(L"project.rxp");
        check(tabCount == 2 && activeTab == 0, L"Reuse existing project tab");
        report("Two independent histories, inactive recovery, copy layer, project deduplication and "
               "backups");
        check(CreateDirectoryW(L"batch-output", nullptr), L"Create batch test folder");
        auto result = exportTabs(absolutePath(L"batch-output"), 0);
        check(result.written == 2 && !result.stopped && activeTab == 0 && !dirty(),
              L"Batch export status");
        auto png = readBitmap(L"batch-output\\1 - project.png");
        check(png.pix(0, 0) == second, L"Batch export pixel");
        result = exportTabs(absolutePath(L"batch-output"), 0);
        check(!result.written && result.stopped == 2, L"Batch must never replace existing output");
        auto stable = studio::readProject(L"project.rxp").pix(0, 0);
        HANDLE locked = CreateFileW(L"project.rxp", GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, 0, nullptr);
        check(locked != INVALID_HANDLE_VALUE, L"Lock project");
        colorEdit(first);
        bool blocked = false;
        try {
            saveProjectAsPath(L"project.rxp");
        } catch (const Error&) {
            blocked = true;
        }
        CloseHandle(locked);
        check(blocked && dirty() && studio::readProject(L"project.rxp").pix(0, 0) == stable,
              L"Save failure preserved old project and dirty state");
        safeReplace(L"project.rxp",
                    [&](const Str& tmp) { studio::writeProject(tmp, testScene(changed)); });
        switchTab(1);
        switchTab(0);
        blocked = false;
        try {
            saveProjectAsPath(L"project.rxp");
        } catch (const Error& e) {
            blocked = e.msg == projectConflict;
        }
        check(blocked && dirty() && studio::readProject(L"project.rxp").pix(0, 0) == changed,
              L"An external replacement survives stale save after switching tabs");
        saveProjectAsPath(L"alternate.rxp");
        check(studio::readProject(L"alternate.rxp").pix(0, 0) == first && !dirty() &&
                  studio::readProject(L"project.rxp").pix(0, 0) == changed,
              L"Save As after conflict");
        report("External project replacements and unrelated files in the recovery directory preserved");
        auto before = doc.id;
        try {
            openPath(L"invalid.psd");
        } catch (const Error&) {
        }
        check(doc.id == before && tabCount == 2, L"Failed open preserves tabs");
        report("Batch PNG pixels, no overwrite, locked project and failed open");
        openPath(L"layer-3-0-0-0.psd");
        check(!compatibilityReport.empty() && originalDocument(L".\\layer-3-0-0-0.psd"),
              L"Imported original protection");
        closeTab();
        check(tabCount == 2 && activeTab == 1, L"Close last tab and restore previous");
        newTab(testScene(gray(0), 24, 24), L"选区测试");
        doc.layer().img.each({6, 7, 8, 9}, [](int, int, P& p) { p = gray(255); });
        resetFlat();
        selectColorRange(gray(255), 0);
        check(doc.sel.has(6, 7) && !doc.sel.has(5, 7), L"Global exact color range");
        refineSelection(1, true);
        check(!doc.sel.has(6, 7) && doc.sel.has(7, 8) && !doc.sel.has(13, 14), L"Contract selection");
        bool rejectedEmpty = false;
        try {
            refineSelection(30, true);
        } catch (const Error&) {
            rejectedEmpty = true;
        }
        check(rejectedEmpty && doc.sel.has(7, 8), L"Empty contraction preserves prior selection");
        refineSelection(1, false);
        check(doc.sel.has(6, 7) && !doc.sel.has(5, 7), L"Expand rectangular selection");
        featherSelectionToMask(1);
        check(a(doc.pix(9, 9)) == 255 && a(doc.pix(5, 10)) == 85 && a(doc.pix(2, 2)) == 0,
              L"Feather coverage at center, edge and outside");
        undo();
        check(!doc.layer().mask.w && doc.sel.active(), L"Feather rollback");
        doc.add(Layer(L"Top", doc.w, doc.h));
        doc.extendLayers(0);
        command(LOCKL);
        check(doc.layers[0].locked && doc.layers[1].locked, L"Range lock");
        command(EYE + 1);
        check(!doc.layers[0].visible && !doc.layers[1].visible, L"Range visibility");
        undo();
        check(doc.layers[0].visible && doc.layers[1].visible, L"Range visibility rollback");
        report("Imported source protection, tab close, color range, expand and contract, soft mask and "
               "multi-layer operations");
        auto initialCount = tabCount;
        writeWorkflowTemplate(L"workflow.rxpt");
        openPath(L"workflow.rxpt");
        check(tabCount == initialCount + 1 && project.empty() && dirty() && doc.layers.size() == 2 &&
                  originalDocument(L"workflow.rxpt"),
              L"Open template as new protected document");
        colorEdit(rgb(90, 65, 25));
        bool refused = false;
        try {
            writeWorkflowTemplate(L"workflow.rxpt");
        } catch (const Error&) {
            refused = true;
        }
        check(refused && studio::readProject(L"workflow.rxpt").layer().img.get(0, 0) == 0,
              L"Template cannot be overwritten by saving the derived document");
        saveProjectAsPath(L"from-template.rxp");
        check(studio::readProject(L"from-template.rxp").layer().img.get(0, 0) == rgb(90, 65, 25),
              L"Save and read a project derived from the template");
        closeTab();
        report("Reusable layered template, original protection and save derived RXP");
        newTab(testScene(0, 24, 24), L"设计验证");
        doc.layer().img.put(3, 5, rgb(88, 99, 111));
        alignLayers(2);
        check(doc.layer().img.get(23, 5) == rgb(88, 99, 111), L"Align right");
        undo();
        check(doc.layer().img.get(3, 5) == rgb(88, 99, 111), L"Undo align");
        doc.verticalGuides = {9};
        doc.snapGuides = true;
        ax = ay = by = 0;
        bx = 4;
        zoom = 2;
        xf.reset();
        xf.calculate(false, dragOrigin);
        check(xf.dx == 5 || xf.dx == 6, L"Guide snapping");
        report("Canvas alignment, alignment undo and guide snapping");
        newTab(testScene(0, 460, 360), L"段落实测");
        TypeSpec paragraph{L"ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN",
                           L"Arial",
                           14,
                           18,
                           30,
                           false,
                           ~0u,
                           148,
                           0};
        setType(paragraph, false);
        auto boundsOfInk = [](const Grid& pixels) {
            int left = pixels.w, top = pixels.h, right = -1, bottom = -1;
            for (int y = 0; y < pixels.h; ++y)
                for (int x = 0; x < pixels.w; ++x)
                    if (a(pixels.get(x, y))) {
                        left = min(left, x);
                        top = min(top, y);
                        right = max(right, x);
                        bottom = max(bottom, y);
                    }
            return between(left, top, right, bottom);
        };
        auto wrapped = boundsOfInk(doc.layer().img);
        check(wrapped.w <= 148 && wrapped.h > 60 && wrapped.x >= 14, L"Paragraph wraps inside width");
        paragraph.content = L"ONE";
        setType(paragraph, true);
        auto left = boundsOfInk(doc.layer().img);
        paragraph.paragraphAlign = 2;
        setType(paragraph, true);
        auto right = boundsOfInk(doc.layer().img);
        check(right.x > left.x + 45 && right.right() <= 162, L"Right aligned paragraph pixel position");
        undo();
        check(!doc.layer().img.type->paragraphAlign && boundsOfInk(doc.layer().img).x == left.x,
              L"Paragraph undo");
        undo(true);
        saveFile(L"paragraph.rxp");
        saveFile(L"paragraph.psd");
        check(Bin(L"paragraph.rxp", false).str(4) == "RXP3" &&
                  Bin(L"from-template.rxp", false).str(4) == "RXP2",
              L"RXP header version gating");
        auto verifyParagraph = [&](Doc parsed) {
            auto& image = parsed.layer().img;
            check(image.type && image.type->paragraphWidth == 148 && image.type->paragraphAlign == 2 &&
                      image.type->content == L"ONE" &&
                      typeFingerprint(image) == typeFingerprint(doc.layer().img),
                  L"Paragraph parameters and exact pixels round trip");
        };
        verifyParagraph(studio::readProject(L"paragraph.rxp"));
        verifyParagraph(readPSD(L"paragraph.psd"));
        openPath(L"paragraph.rxp");
        auto restored = *doc.layer().img.type;
        restored.paragraphAlign = 1;
        setType(restored, true);
        auto centered = boundsOfInk(doc.layer().img);
        check(centered.x > left.x && centered.x < right.x, L"Re-edit reopened paragraph centered");
        report("Paragraph wrapping, alignment, undo, RXP3 and PSD round trip, and reopen editing");
        fresh(testScene(0), L"剪贴实测");
        doc.layer().img.put(3, 3, rgb(200, 60, 40, 130));
        doc.layer().mask = Grid(doc.w, doc.h, gray(128));
        doc.add(Layer(L"剪贴层", doc.w, doc.h, rgb(20, 180, 220)));
        resetFlat();
        command(TOGGLE_CLIPPING);
        const auto expected = rgb(20, 180, 220, mul(130, 128));
        check(doc.layer().clipped && doc.pix(3, 3) == expected && sample(3, 3) == expected &&
                  !sample(2, 3),
              L"Clipping preserves base alpha, color and transparent outside");
        undo();
        check(sample(2, 3) == rgb(20, 180, 220), L"Clipping undo refreshes tiles");
        undo(true);
        check(sample(3, 3) == expected && !sample(2, 3), L"Clipping redo refreshes tiles");
        vector<studio::Sample> native(doc.w);
        studio::Composite(doc, studio::outputOf(doc)).row(3, native.data());
        check(studio::packed(native[3]) == expected && !native[2].alpha, L"Clipping master row alpha");
        saveFile(L"clipping.rxp");
        saveFile(L"clipping.png");
        saveFile(L"clipping.psd");
        auto reopenedClip = studio::readProject(L"clipping.rxp");
        check(Bin(L"clipping.rxp", false).str(4) == "RXP4" && reopenedClip.layer().clipped &&
                  reopenedClip.pix(3, 3) == expected,
              L"Clipping project round trip");
        check(readBitmap(L"clipping.png").pix(3, 3) == expected, L"Clipping PNG exact pixel");
        auto flattenedClip = readPSD(L"clipping.psd");
        check(flattenedClip.layers.size() == 1 && flattenedClip.pix(3, 3) == expected,
              L"Clipping PSD flattened exact pixel");
        doc.layers.front().visible = false;
        resetFlat();
        check(!sample(3, 3), L"Hidden clipping base hides clipped layers");
        doc.layers.front().visible = true;
        auto source = studio::capture(doc.layer().img, L"测试素材");
        doc.layer().img = studio::preview(studio::Object{source}, doc.w, doc.h);
        doc.layer().mask = Grid(doc.w, doc.h, gray(128));
        resetFlat();
        auto beforeMaskApply = sample(3, 3);
        applyLayerMask();
        check(doc.layer().clipped && !doc.layer().mask.w &&
                  abs(r(sample(3, 3)) - r(beforeMaskApply)) <= 1 &&
                  abs(g(sample(3, 3)) - g(beforeMaskApply)) <= 1 &&
                  a(sample(3, 3)) == a(beforeMaskApply),
              L"Applying clip layer mask keeps the embedded object and its visual contribution");
        report("Native clipping, masked alpha, hidden base, mask apply, undo, RXP4, PNG, PSD and master "
               "row");
        fresh(testScene(0), L"曝光实测");
        P mid = rgb(100, 100, 100, 130);
        doc.layer().img.each({0, 0, 5, 1}, [&](int, int, P& pixel) { pixel = mid; });
        doc.add(Layer(L"不受调整影响的上方像素", doc.w, doc.h));
        doc.layer().img.put(4, 0, gray(91));
        doc.select(0);
        resetFlat();
        setExposure(100, true);
        check(sample(0, 0) == rgb(138, 138, 138, 130) && sample(4, 0) == gray(91) && !sample(5, 0) &&
                  doc.layers[0].img.get(0, 0) == mid,
              L"Exposure order, alpha and original pixels");
        setExposure(-100, false);
        check(sample(0, 0) == rgb(71, 71, 71, 130), L"Negative exposure");
        undo();
        check(sample(0, 0) == rgb(138, 138, 138, 130), L"Exposure undo refreshed tiles");
        undo(true);
        check(sample(0, 0) == rgb(71, 71, 71, 130), L"Exposure redo refreshed tiles");
        setExposure(100, false);
        newMask();
        beginEdit(L"测试蒙版");
        doc.layer().mask.put(1, 0, gray(0));
        doc.layer().mask.put(2, 0, gray(128));
        doc.layer().opacity = 128;
        commit();
        P whiteMask = sample(0, 0), halfMask = sample(2, 0);
        check(r(whiteMask) == 121 && sample(1, 0) == mid && r(halfMask) == 111 && a(halfMask) == a(mid),
              L"Exposure mask and opacity in linear RGB");
        studio::Composite(doc, studio::outputOf(doc)).row(0, native.data());
        check(abs(r(studio::packed(native[0])) - r(whiteMask)) <= 1 &&
                  studio::packed(native[1]) == mid &&
                  abs(r(studio::packed(native[2])) - r(halfMask)) <= 1 &&
                  a(studio::packed(native[2])) == a(mid),
              L"Float master agrees with sRGB canvas within one 8-bit level");
        saveFile(L"exposure.rxp");
        saveFile(L"exposure.png");
        saveFile(L"exposure.psd");
        auto reopenedExposure = studio::readProject(L"exposure.rxp");
        check(Bin(L"exposure.rxp", false).str(4) == "RXP5" && reopenedExposure.layer().exposure == 100 &&
                  reopenedExposure.pix(2, 0) == halfMask &&
                  reopenedExposure.layers[0].img.get(0, 0) == mid,
              L"RXP5 exposure parameters, mask coverage and original round trip");
        auto psdExposure = readPSD(L"exposure.psd");
        check(readBitmap(L"exposure.png").pix(2, 0) == halfMask && psdExposure.layers.size() == 1 &&
                  psdExposure.pix(2, 0) == halfMask,
              L"Lossy-format flatten paths match canvas exactly");
        fresh(move(reopenedExposure), L"重开后曝光实测");
        setExposure(0, false);
        check(sample(2, 0) == mid, L"Re-edit reopened exposure");
        bool rejectedAlign = false;
        try {
            alignLayers(2);
        } catch (const Error&) {
            rejectedAlign = true;
        }
        check(rejectedAlign && doc.layer().adjustsExposure(),
              L"Exposure is rejected by pixel-layer alignment");
        fresh(studio::readProject(L"clipping.rxp"), L"剪贴与曝光顺序");
        doc.select(0);
        setExposure(0, true);
        check(doc.cur == 2 && doc.layers[1].clipped && sample(3, 3) == expected,
              L"Exposure insertion preserves existing clipping stack");
        auto linear = studio::linearRGB();
        auto sourceHDR = make_shared<studio::Source>(2, 1, 32, linear, L"浮点样本");
        studio::Sample samples[] = {{{1.25f, .125f, .75f, 0}, .5f}, {{.3f, .4f, .5f, 0}, 0}};
        sourceHDR->append(0, samples);
        fresh(studio::fromSource(sourceHDR), L"浮点曝光");
        setExposure(100, true);
        auto options = studio::outputOf(doc);
        saveFile(L"exposure-float.tif", 92, &options);
        auto hdr = studio::readTiff(L"exposure-float.tif");
        auto bright = hdr.layer().img.obj->source->at(0, 0);
        check(hdr.output->bits == 32 && abs(bright.c[0] - 2.5f) < .00001f &&
                  abs(bright.c[1] - .25f) < .00001f && abs(bright.c[2] - 1.5f) < .00001f &&
                  bright.alpha == .5f && hdr.layer().img.obj->source->at(1, 0).alpha == 0 &&
                  sourceHDR->at(0, 0).c[0] == 1.25f,
              L"Float TIFF preserves boosted values above one, alpha and original HDR samples");
        fprintf(out.f,
                "Exposure samples: RGB %d -> %d (mask 255), %d (mask 128), %d (mask 0) at +1 EV, "
                "opacity 128; float %.2f -> %.2f\n",
                r(mid), r(whiteMask), r(halfMask), r(mid), sourceHDR->at(0, 0).c[0], bright.c[0]);
        report("Exposure order, alpha, mask, undo, RXP5 re-edit, clipping interaction, PNG, PSD and RGB "
               "float TIFF");
        testPSDZip();
        auto verifiedClip = studio::loadPSD(L"clipping-preview-0.psd");
        check(psdReport.editableClipping && !psdReport.fallback && verifiedClip.layers.size() == 2 &&
                  verifiedClip.layers[0].name == L"low" && verifiedClip.layers[1].clipped &&
                  verifiedClip.pix(0, 0) == rgb(20, 180, 220) && a(verifiedClip.pix(1, 0)) == 0,
              L"External clipped layers match stored preview and are editable");
        auto mismatchedClip = studio::loadPSD(L"clipping-preview-1.psd");
        check(!psdReport.editableClipping && psdReport.fallback && mismatchedClip.layers.size() == 1 &&
                  mismatchedClip.pix(0, 0) == rgb(120, 180, 220),
              L"Clipping disagreement falls back to preview");
        report("External PSD clipping accepted on full preview match and flattened on mismatch");
        auto externalGroup = studio::loadPSD(L"group-preview-0.psd");
        check(psdReport.editableGroups && psdReport.editableClipping &&
                  externalGroup.layers.size() == 2 && externalGroup.layers[0].group == L"art" &&
                  externalGroup.layer().clipped && externalGroup.pix(0, 0) == rgb(20, 180, 220),
              L"Independent group with clipping");
        auto badGroup = studio::loadPSD(L"group-preview-1.psd");
        check(psdReport.fallback && !psdReport.editableGroups && badGroup.layers.size() == 1 &&
                  badGroup.pix(0, 0) == rgb(120, 180, 220),
              L"Mismatch of group preview");
        report("Independent PSD pass-through group plus clipping; mismatch falls back");
        fresh(studio::readProject(L"clipping.rxp"), L"结构测试");
        doc.toggleLayer(0);
        assignGroup(L"产品");
        doc.select(1);
        command(SELECT_GROUP);
        check(doc.selected(0) && doc.selected(1), L"Group select");
        writePSD(L"structured.psd", true);
        auto structured = studio::loadPSD(L"structured.psd");
        check(psdReport.editableGroups && psdReport.editableClipping && structured.layers.size() == 2 &&
                  structured.layer().group == L"产品" && structured.layer().clipped &&
                  structured.pix(3, 3) == expected,
              L"Native PSD group and clipping round trip");
        auto tiffOutput = studio::outputOf(doc);
        tiffOutput.bits = 16;
        saveFile(L"clip-alpha.tif", 92, &tiffOutput);
        auto alphaImage = studio::readTiff(L"clip-alpha.tif");
        check(!a(alphaImage.pix(0, 0)) && abs(a(alphaImage.pix(3, 3)) - a(expected)) <= 1,
              L"Clip TIFF alpha");
        command(SHOW_GROUP);
        check(!sample(3, 3) && doc.layers[0].visible && doc.layer().groupHidden,
              L"Group suppresses individual layers");
        saveFile(L"hidden-alpha.tif", 92, &tiffOutput);
        check(!a(studio::readTiff(L"hidden-alpha.tif").pix(3, 3)), L"Hidden group TIFF alpha");
        undo();
        check(sample(3, 3) == expected, L"Undo group visibility");
        setOverlay(rgb(80, 90, 100));
        P styled = rgb(80, 90, 100, a(expected));
        studio::Composite(doc, studio::outputOf(doc)).row(3, native.data());
        check(sample(3, 3) == styled && studio::packed(native[3]) == styled && !sample(0, 0),
              L"Overlay in clip and master");
        undo();
        check(sample(3, 3) == expected, L"Undo overlay");
        undo(true);
        doc.verticalGuides = {4, 21};
        doc.horizontalGuides = {9};
        doc.snapGuides = true;
        doc.path = {{2, 2, 1, 0}, {26, 2}, {26, 21}, {2, 21}};
        saveFile(L"design.rxp");
        auto design = studio::readProject(L"design.rxp");
        check(Bin(L"design.rxp", false).str(4) == "RXP6" && design.snapGuides &&
                  design.verticalGuides == doc.verticalGuides &&
                  design.horizontalGuides == doc.horizontalGuides && design.path.size() == 4 &&
                  design.path[0].dx == 1 && design.pix(3, 3) == styled &&
                  design.layer().group == L"产品" && design.layer().overlay == rgb(80, 90, 100),
              L"RXP6 design round trip");
        command(BREAK_GROUP);
        check(!doc.hasGroups() && sample(3, 3) == styled, L"Ungroup preserves pixels");
        reshape(24, 32, 2);
        check(doc.horizontalGuides == vector<int>({4, 21}) && doc.verticalGuides == vector<int>({15}) &&
                  doc.path[0].x == 22 && doc.path[0].y == 2 && doc.path[0].dy == 1,
              L"Rotate guides and path");
        report("Group, Ctrl multi-select state, style, hidden alpha, 16-bit TIFF, structured PSD, RXP6, "
               "rotate");
        fresh(testScene(0, 460, 360), L"间距测试");
        TypeSpec spaced{L"ITEM\\nITEM", L"Arial", 4, 4, 32, false, ~0u};
        setType(spaced, false);
        auto normal = boundsOfInk(doc.layer().img);
        spaced.tracking = 6;
        spaced.leading = 10;
        setType(spaced, true);
        auto custom = boundsOfInk(doc.layer().img);
        check(custom.w > normal.w && custom.h >= normal.h + 9, L"Tracking and leading change raster");
        saveFile(L"spacing.rxp");
        saveFile(L"spacing.psd");
        auto spacedRx = studio::readProject(L"spacing.rxp"), spacedPsd = readPSD(L"spacing.psd");
        for (auto* image : {&spacedRx, &spacedPsd}) {
            auto recipe = image->layer().img.type;
            check(recipe && recipe->tracking == 6 && recipe->leading == 10 &&
                      typeFingerprint(image->layer().img) == typeFingerprint(doc.layer().img),
                  L"Spacing recipe and raster");
        }
        report("Tracking and leading raster, RXP6 and Rx-PS PSD");
        fresh(testScene(gray(110), 64, 48), L"工具测试");
        useLiveModifiers = false;
        fit();
        auto gesture = [](int x, int y, int endX, int endY) {
            auto point = [](int i, int j) { return MAKELPARAM(sx(i + .5), sy(j + .5)); };
            SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(x, y));
            SendMessageW(win, WM_MOUSEMOVE, MK_LBUTTON, point(endX, endY));
            SendMessageW(win, WM_LBUTTONUP, 0, point(endX, endY));
        };
        keypress('P');
        gesture(5, 5, 8, 5);
        gesture(50, 5, 50, 5);
        gesture(50, 40, 50, 40);
        gesture(5, 40, 5, 40);
        check(doc.path.size() == 4 && doc.path[0].dx == 3 && !pending, L"Pen mouse events");
        startNode(5, 5, true);
        dragNode(6, 6);
        commit(false);
        check(doc.path[0].x == 6, L"Move path anchor");
        undo();
        keypress(VK_RETURN);
        check(doc.sel.active() && doc.sel.has(20, 20) && !doc.sel.has(2, 2), L"Cubic selection");
        command(NONE);
        command(PATH_CLEAR);
        check(doc.path.empty(), L"Remove path");
        undo();
        check(doc.path.size() == 4, L"Undo remove path");
        report("Pen mouse drag, curve handle, anchor move, path selection and undo");
        doc.layer().img.each({0, 0, 28, 48}, [](int, int, P& p) { p = gray(50); });
        doc.layer().img.put(12, 20, gray(72));
        doc.layer().img.put(42, 20, gray(240));
        keypress('J');
        brush = 10;
        strength = 100;
        srcX = 12;
        srcY = 20;
        gesture(42, 20, 42, 20);
        check(doc.layer().img.get(42, 20) == gray(132) && doc.layer().img.get(12, 20) == gray(72),
              L"Heal keeps source detail and matches destination tone");
        undo();
        check(doc.layer().img.get(42, 20) == gray(240), L"Heal undo");
        report("Healing brush mouse event: source 72 over 50, destination 110, repaired 132, undo");
        perspectiveCopy({{{0, 0}, {64, 0}, {64, 48}, {0, 48}}});
        check(doc.layers.size() == 2 && !doc.layers.front().visible && doc.pix(42, 20) == gray(240),
              L"Identity homography");
        undo();
        perspectiveCopy({{{12, 0}, {52, 0}, {64, 48}, {0, 48}}});
        check(!doc.pix(0, 0) && doc.pix(32, 24) == gray(110) &&
                  doc.layers.front().img.get(42, 20) == gray(240),
              L"Keystone sample and original protection");
        undo();
        bool invalidQuad = false;
        try {
            perspectiveCopy({{{0, 0}, {64, 48}, {64, 0}, {0, 48}}});
        } catch (const Error&) {
            invalidQuad = true;
        }
        check(invalidQuad && doc.layers.size() == 1 && !pending, L"Reject crossing quad");
        report("Perspective copy identity, keystone, undo and self-intersection");
        auto choices = findCommands(L"");
        auto matches = [](Str term, int id) {
            auto result = findCommands(term);
            return any_of(result.begin(), result.end(), [&](auto& entry) { return entry.id == id; });
        };
        check(choices.size() > 90 && matches(L"Ctrl+Shift+E", EXPORT) &&
                  matches(L"钢笔", TOOL + PEN_TOOL) && matches(L"工具", TOOL + HEAL) &&
                  matches(L"滤镜", EFFECT + BLUR) && matches(L"文件夹", BATCH_FOLDER) &&
                  !matches(L"取消编组", BREAK_GROUP),
              L"Menu search");
        fprintf(out.f, "Searchable commands in test document: %zu\n", choices.size());
        report("Search menus, shortcuts, tools, filters, disabled-state exclusion");
        check(CreateDirectoryW(L"to-convert", nullptr) && CreateDirectoryW(L"converted", nullptr),
              L"Folder fixtures");
        auto from = absolutePath(L"to-convert"), to = absolutePath(L"converted");
        auto keepId = doc.id;
        auto keepSteps = past.size();
        check(CopyFileW(L"design.rxp", L"to-convert\\产品.rxp", TRUE) &&
                  CopyFileW(L"clipping.png", L"to-convert\\clip.png", TRUE) &&
                  CopyFileW(L"clipping.png", L"to-convert\\damaged.rxp", TRUE),
              L"Folder inputs");
        auto listFiles = folderInputs(from);
        check(listFiles.size() == 3, L"Whitelist regular files");
        auto proceed = [](int, const Str&) { return true; };
        auto converted = convertFolder(from, to, 0, listFiles, proceed);
        check(converted.written == 2 && converted.stopped == 1 && doc.id == keepId &&
                  past.size() == keepSteps && readBitmap(to + L"\\产品.rxp.png").pix(3, 3) == styled &&
                  readBitmap(to + L"\\clip.png.png").pix(3, 3) == expected,
              L"Folder export and failed-input isolation");
        auto again = convertFolder(from, to, 0, listFiles, proceed);
        check(!again.written && again.stopped == 3, L"Folder must not overwrite");
        auto partial = convertFolder(from, to, 1, listFiles, [](int i, const Str&) { return i == 0; });
        check(partial.written == 1 && !partial.stopped && readBitmap(to + L"\\clip.png.jpg").w == 32,
              L"Batch cancellation");
        report("Folder conversion: Unicode RXP, PNG, JPEG, malformed input, no replacement, "
               "cancellation, editor state");
        report("Independent PSD fixtures: ZIP and predictor RGB/CMYK 8/16/32, layer decode and "
               "malformed streams");
        interactionTests(report);
        memory();
        fprintf(out.f, "peakWS=%llu peakCommit=%llu\nPASS\n", peakWS, peakPriv);
        return 0;
    } catch (const Error& e) {
        FILE* error = nullptr;
        _wfopen_s(&error, L"commercial.txt", L"ab");
        if (error) {
            char text[2048]{};
            WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, text, int(size(text)), nullptr, nullptr);
            fprintf(error, "ERROR %s\n", text);
            fclose(error);
        }
        return 1;
    }
}

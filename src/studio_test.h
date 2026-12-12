#pragma once
namespace studio {
int runTests() {
    FILE* fp = nullptr;
    _wfopen_s(&fp, L"studio.txt", L"wb");
    if (!fp)
        return 2;
    auto report = [&](const char* label) {
        memory();
        fprintf(fp, "%s PASS peakWS=%llu peakCommit=%llu\n", label, peakWS, peakPriv);
        fflush(fp);
    };
    auto equal = [](const Source& a, const Source& b, float tolerance = 0) {
        check(a.w == b.w && a.h == b.h, L"size");
        for (int y = 0; y < a.h; y++)
            for (int x = 0; x < a.w; x++) {
                auto u = a.at(x, y), v = b.at(x, y);
                for (int j = 0; j < 4; ++j)
                    check(abs(u.c[j] - v.c[j]) <= tolerance, L"channel mismatch");
                check(abs(u.alpha - v.alpha) <= tolerance, L"alpha mismatch");
            }
    };
    try {
        if (GetFileAttributesW(L"camera.raw") != INVALID_FILE_ATTRIBUTES) {
            auto start = GetTickCount64();
            if (GetFileAttributesW(L"expect-damaged") != INVALID_FILE_ATTRIBUTES) {
                bool rejected = false;
                try {
                    readNegative(L"camera.raw");
                } catch (const Error& e) {
                    rejected = e.msg.find(L"损坏") != Str::npos;
                }
                check(rejected, L"Invalid RAW should be rejected");
                report("Corrupt RAW refused");
                fprintf(fp, "PASS\n");
                fclose(fp);
                return 0;
            }
            install(readNegative(L"camera.raw"));
            memory();
            fprintf(fp, "RAW %dx%d ms=%llu\n", doc.w, doc.h, GetTickCount64() - start);
            auto s = doc.layer().img.obj->source;
            check(s->raw, L"mosaic");
            float low = 1e9f, high = -1e9f;
            for (int i = 0; i < s->w; i += 11)
                for (int y = 0; y < s->h; y += 17) {
                    auto sample = s->at(i, y);
                    low = min(low, sample.c[1]);
                    high = max(high, sample.c[1]);
                }
            check(high > low + .02f && low > -1.f && high < 10.f, L"raw range");
            fprintf(fp, "linear green low=%f high=%f\n", low, high);
            fit();
            Buffer canvas;
            canvas.make(pw, ph);
            SendMessageW(win, WM_PRINTCLIENT, (WPARAM)canvas.dc, PRF_CLIENT);
            report("LibRaw full mosaic / linear RGB / display");
        } else {
            {
                auto s = make_shared<Source>(271, 145, 32, srgb(), L"Test");
                vector<Sample> row(s->w);
                for (int y = 0; y < s->h; y++) {
                    for (int x = 0; x < s->w; x++)
                        row[x] = {{x / 133.f - .25f, y / 223.f, (x + y) / 65535.f, 0}, (x % 11) / 10.f};
                    s->append(y, row.data());
                }
                install(fromSource(s));
                saveFile(L"float.tif");
                auto again = load(L"float.tif");
                equal(*s, *again.layer().img.obj->source);
                report("Float alpha and extended range");
                transformPixels(.25, .25, 0);
                transformPixels(4, 4, 0);
                transformPixels(1, 1, 0, 190, 0);
                transformPixels(1, 1, 0, -190, 0);
                check(doc.layer().img.obj->source == s, L"source shared");
                saveFile(L"recovered.tif");
                auto rec = load(L"recovered.tif");
                equal(*s, *rec.layer().img.obj->source);
                report("Rescale / off-canvas / back, exact");
                auto prior = doc.layer().img.obj;
                command(EXDOWN);
                check(doc.layer().img.obj->grade.ev == -25, L"exposure");
                undo();
                check(doc.layer().img.obj == prior, L"undo");
                undo(true);
                reshape(145, 271, 2);
                reshape(271, 145, 3);
                check(doc.layer().img.obj->source == s, L"rotate");
                auto altered = *doc.layer().img.obj;
                Doc replacementDoc;
                replacementDoc.w = 40;
                replacementDoc.h = 53;
                replacementDoc.layers.emplace_back(L"alt", 40, 53, rgb(10, 20, 30));
                rebind(altered, replacementDoc, L"alt.jpg");
                check(altered.source->w == 40 && altered.grade.ev == -25 &&
                          abs(altered.matrix.a * 40 - 271) < .001,
                      L"replace bounds");
                replaceObject(altered, L"replace");
                undo();
                check(doc.layer().img.obj->source == s, L"undo replace");
                report("Rotate and inverse / replace source / undo");
                command(DUP);
                check(doc.layer().img.obj->source == s, L"dup");
                newMask();
                doc.layer().mask.put(2, 2, gray(26));
                doc.masking = false;
                doc.layer().mode = 3;
                doc.layer().opacity = 96;
                saveFile(L"stack.rxp");
                auto d = load(L"stack.rxp");
                check(d.layers.size() == 2 && d.layer().img.obj->source == d.layers[0].img.obj->source &&
                          d.layer().opacity == 96 && d.layer().mode == 3 &&
                          d.layer().mask.get(2, 2) == gray(26) && d.layer().img.obj->grade.ev == -25,
                      L"project");
                equal(*s, *d.layer().img.obj->source);
                bool blocked = false;
                try {
                    doc.layer().img.put(3, 3, 0);
                } catch (Error&) {
                    blocked = true;
                }
                check(blocked, L"protection");
                command(COPYRASTER);
                check(!doc.layer().img.obj && !doc.layers[1].visible, L"copy");
                undo();
                report("Object metadata / copy / undo redo / RXP source sharing / write guard");
                Bin in(L"stack.rxp");
                Bytes damaged(size_t(in.length));
                in.get(damaged.data(), damaged.size());
                damaged.back() ^= 1;
                Bin out(L"damaged.rxp", true);
                out.put(damaged.data(), damaged.size());
                out.close();
                bool corrupt = false;
                try {
                    load(L"damaged.rxp");
                } catch (Error&) {
                    corrupt = true;
                }
                check(corrupt, L"crc");
                report("Corrupt project rejected");
            }
            if (GetFileAttributesW(L"precise.tif") != INVALID_FILE_ATTRIBUTES) {
                for (auto name : {L"precise", L"hdr", L"ink", L"wide"}) {
                    install(load(Str(name) + L".tif"));
                    auto src = doc.layer().img.obj->source;
                    saveFile(Str(name) + L"-out.tif");
                    auto copy = load(Str(name) + L"-out.tif");
                    check(same(src->profile, copy.output->space), L"ICC");
                    equal(*src, *copy.layer().img.obj->source);
                    if (Str(name) == L"precise") {
                        auto opt = outputOf(doc);
                        saveFile(L"deep.png", 92, &opt);
                        auto png = load(L"deep.png");
                        check(png.layer().img.obj && png.output->bits == 16, L"PNG precision");
                        equal(*src, *png.layer().img.obj->source);
                        report("16 bit PNG 65536 steps");
                    }
                    if (Str(name) == L"ink") {
                        auto o = *doc.layer().img.obj;
                        o.grade.ink[3] = 10;
                        replaceObject(o, L"墨量");
                        saveFile(L"ink-changed.tif");
                        undo();
                        auto rgb = Output{srgb(), 16};
                        saveFile(L"to-rgb.tif", 92, &rgb);
                    }
                    if (Str(name) == L"hdr") {
                        auto o = *doc.layer().img.obj;
                        o.grade.ev = -100;
                        replaceObject(o, L"曝光");
                        saveFile(L"ev.tif");
                        undo();
                    }
                    report(Str(name) == L"precise" ? "16 bit TIFF 65536 distinct values"
                           : Str(name) == L"hdr"   ? "32F HDR TIFF"
                           : Str(name) == L"ink"   ? "16 bit CMYK TIFF native black"
                                                   : "Adobe RGB tagged TIFF");
                }
                if (GetFileAttributesW(L"psd16.psd") != INVALID_FILE_ATTRIBUTES) {
                    for (auto test : {L"psd16", L"psd32", L"psdink", L"psdrle"}) {
                        install(load(Str(test) + L".psd"));
                        check(compatibility && doc.layer().img.obj, L"flat PSD");
                        saveFile(Str(test) + L"-out.tif");
                    }
                    report("Composite PSD RGB16 RGB32 CMYK16 RGB16 RLE");
                }
                install(load(L"precise.tif"));
                startPreview(CURVES);
                setParam(1, 172);
                endPreview(true);
                check(doc.layer().img.obj->adjustments.size() == 1, L"adjustment stack");
                saveFile(L"curve.rxp");
                saveFile(L"curve.tif");
                install(load(L"curve.rxp"));
                saveFile(L"curve-copy.tif");
                command(POPADJUST);
                saveFile(L"curve-reset.tif");
                for (int k : {LIGHT, LEVEL, HSL, BALANCE, THRESH, POSTER}) {
                    startPreview(k);
                    endPreview(true, true);
                    check(doc.layers.size() == 2 && doc.layer().img.obj && !doc.layers[0].visible,
                          L"smart clone adjustment");
                    undo();
                }
                for (int k : {NEG, GREY, SEPIA}) {
                    effect(k);
                    undo();
                }
                report("Ten floating point adjustments and RXP curve");
                auto press = defaultPress();
                makeSeparation(press);
                check(doc.output->space->cmyk && doc.layer().img.obj->input()->cmyk &&
                          !doc.layers[0].visible,
                      L"CMYK separation");
                installView(srgb(), press, 1, true, false);
                proofRaster.compute();
                check(proofRaster.current(), L"master preview");
                command(EXUP);
                check(!proofRaster.current(), L"cache stale");
                proofRaster.off();
                displayView.reset();
                undo();
                undo();
                check(doc.layers.size() == 1 && !doc.output->space->cmyk, L"undo CMYK");
                report("Separations and full precision proof invalidation");
                bool invalid = false;
                try {
                    load(L"bad.tif");
                } catch (Error&) {
                    invalid = true;
                }
                check(invalid, L"NaN");
                install(load(L"wide.jpg"));
                check(doc.layer().img.obj && !doc.output->space->cmyk, L"RGB ICC JPEG");
                install(load(L"ink.jpg"));
                check(doc.layer().img.obj && doc.output->space->cmyk, L"CMYK JPEG");
                saveFile(L"ink-jpeg.tif");
                report("Bad float rejected / tagged RGB and CMYK JPEG");
                auto paper = doc.output->space;
                for (int k = 0; k < 4; k++) {
                    auto out = Output{paper, 16, k, k % 2 == 1};
                    Convert t;
                    t.init(srgb(), paper, k, out.bpc);
                    installView(displayP3(), paper, k, out.bpc, k == 2);
                    P p = rgb(255, 90, 10);
                    displaySpan(&p, 1);
                    check(a(p) == 255, L"alpha");
                }
                displayView.reset();
                report("Four intents / BPC / proof / gamut warning");
                try {
                    auto screen = currentMonitor(win);
                    installView(screen, {}, 1, true, false);
                    displayView.reset();
                    report("Current screen ICC");
                } catch (const Error&) {
                    fprintf(fp, "Current screen ICC unavailable on this machine\n");
                }
                install(load(L"synthetic.dng"));
                check(doc.w == 640 && doc.h == 384 && doc.layer().img.obj->source->raw, L"RAW size");
                saveFile(L"linear.tif");
                saveFile(L"raw.rxp");
                auto reopen = load(L"raw.rxp");
                equal(*doc.layer().img.obj->source, *reopen.layer().img.obj->source);
                report("Bayer DNG -> linear float -> RXP / TIFF");
            }
            fresh(demo(), L"光影练习.rxp");
            setTool(MOVE);
            doc.select(0);
            auto p1 = fieldsColor(L"0.15 0.22 0.40", false, 100);
            auto p2 = fieldsColor(L"1.16 0.78 0.56", false, 100);
            fillNative(p1, p2, 2);
            check(doc.layer().img.obj->source->at(0, doc.h - 1).c[0] > 1, L"HDR gradient");
            doc.layers.erase(doc.layers.begin());
            doc.select(0);
            doc.layer().name = L"暮色 · 浮点天光";
            auto src = doc.layer().img.obj->source;
            doc.sel = {{0, 0, 100, 100}};
            command(DUP);
            check(doc.layer().mask.w && doc.layer().img.obj->source == src &&
                      lum(doc.layer().mask.get(300, 200)) == 0,
                  L"copy precision selection");
            undo();
            doc.sel = {};
            report("Native gradient and mask copy");
            doc.output = make_shared<Output>(Output{displayP3(), 32});
            command(EXUP);
            fit();
            feedbackTime = 0;
            pointer(-1, -1);
            screenShot(L"studio.png");
            saveFile(L"practice.rxp");
            auto d = load(L"practice.rxp");
            check(d.layers.size() == doc.layers.size() && d.output->bits == 32, L"practice");
            for (int y = 0; y < doc.h; y += 17)
                for (int x = 0; x < doc.w; x += 17)
                    check(d.pix(x, y) == doc.pix(x, y), L"reopen");
            report("Object panel / demo layers / practice");
        }
        memory();
        check(peakWS < 100000000 && peakPriv < 100000000, L"memory");
        fprintf(fp, "WS limit %d private limit %d\nPASS\n", hardWS, hardPriv);
        fclose(fp);
        return 0;
    } catch (Error& e) {
        char m[2048]{};
        WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, m, 2048, nullptr, nullptr);
        fprintf(fp, "ERROR %s\n", m);
    } catch (const bad_alloc&) {
        fprintf(fp, "Out of memory\n");
    } catch (...) {
        fprintf(fp, "unexpected exception\n");
    }
    fclose(fp);
    return 1;
}
} // namespace studio

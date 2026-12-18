#pragma once
void updateFonts();
// Manual micro-benchmark. Record the application damage requests and render to a DIB.
int perfTest() {
    FILE* report = nullptr;
    _wfopen_s(&report, L"timings.csv", L"wb");
    if (!report)
        return 2;
    fprintf(report, "task,trial,ms,readB,writeB,peakWS,peakCommit,signature,rectangles\n");
    try {
        dpi = 1;
        updateFonts();
        SetWindowPos(win, 0, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
        layout();
        check(pw == 1280 && ph == 800, L"Benchmark window");
        Buffer buffer;
        buffer.make(pw, ph);
        pointer(-20, -20);
        auto full = [&]() {
            paint(buffer.dc, {0, 0, pw, ph});
            GdiFlush();
        };
        auto dense = [&](int n, int w, int h) {
            install(Doc{});
            Doc d;
            d.w = w;
            d.h = h;
            for (int k = 0; k < n; ++k) {
                d.layers.emplace_back(L"Layer", w, h);
                auto& layer = d.layers.back();
                layer.mode = k % 3;
                layer.opacity = k ? 161 : 255;
                layer.img.each(d.area(), [k](int x, int y, P& p) {
                    unsigned v = (unsigned(x) * 1664525u + unsigned(y) * 1013904223u) ^ (k * 33650217u);
                    v ^= v >> 13;
                    p = k ? v : v | 0xff000000;
                });
            }
            d.select(n - 1);
            fresh(move(d), L"Benchmark");
            feedbackTime = 0;
        };
        auto visibleHash = [&]() {
            uint64_t h = 1469598103934665603ull;
            auto v = dev(view);
            for (int y = v.y; y < v.bottom(); ++y)
                for (int x = v.x; x < v.right(); ++x)
                    h = (h ^ buffer.ptr[y * pw + x]) * 1099511628211ull;
            return h;
        };
        int rects = 0;
        auto measure = [&](const char* key, int trial, auto run, auto digest) {
            IO_COUNTERS before{}, after{};
            LARGE_INTEGER start, end, hz;
            QueryPerformanceFrequency(&hz);
            GetProcessIoCounters(GetCurrentProcess(), &before);
            QueryPerformanceCounter(&start);
            run();
            QueryPerformanceCounter(&end);
            GetProcessIoCounters(GetCurrentProcess(), &after);
            memory();
            auto sig = digest();
            fprintf(report, "%s,%d,%.6f,%llu,%llu,%llu,%llu,%016llx,%d\n", key, trial,
                    (end.QuadPart - start.QuadPart) * 1000. / hz.QuadPart,
                    after.ReadTransferCount - before.ReadTransferCount,
                    after.WriteTransferCount - before.WriteTransferCount, peakWS, peakPriv, sig, rects);
            fflush(report);
        };
        dense(1, 3840, 2160);
        doc.add(Layer(L"badge", doc.w, doc.h));
        doc.target().each({1550, 1050, 80, 76},
                          [](int x, int y, P& p) { p = rgb(x % 256, y % 256, 121, (x + y) % 256); });
        vector<P> pixels(pw * ph);
        recordedDamage = CreateRectRgn(0, 0, 0, 0);
        for (int i = -1; i < 20; ++i) {
            full();
            SetRectRgn(recordedDamage, 0, 0, 0, 0);
            auto oldWs = workingSet;
            measure(
                "nudge", i,
                [&] {
                    // Keep positions deterministic even if a modifier is held in another window.
                    int step = i % 2 ? 1 : -1;
#ifdef RX_OPTIMIZED
                    nudge(step, 0);
#else
                    transformPixels(1., 1., 0., step, 0.);
                    changed();
#endif
                    RECT rc{};
                    check(GetRgnBox(recordedDamage, &rc) > NULLREGION, L"No damage requested");
#ifdef RX_OPTIMIZED
                    PaintDamage areas(win);
                    rects = areas.count ? int(areas.count) : 1;
                    areas.draw(buffer.dc, rc);
#else
                    rects = 1;
                    paint(buffer.dc, rc);
#endif
                    GdiFlush();
                },
                visibleHash);
            copy_n(buffer.ptr, pw * ph, pixels.data());
            auto newWs = workingSet;
            workingSet = oldWs;
            full();
            workingSet = newWs;
            check(!memcmp(buffer.ptr, pixels.data(), pw * ph * 4), L"Nudge repaint differs");
            undo();
            future.clear();
        }
        DeleteObject(recordedDamage);
        recordedDamage = nullptr;
        rects = 0;
        auto moveCase = [&](const char* name) {
            tool = MOVE;
            drag = TOOL + MOVE;
            xf.reset();
            xf.bounds();
            feedbackTime = 0;
            for (int i = -1; i < 5; ++i) {
                xf.dx = 17 + i * 3;
                xf.dy = -11 + i;
                measure(name, i, full, visibleHash);
            }
            drag = 0;
            tool = BRUSH;
        };
        fresh(demo(), L"demo");
        moveCase("demo");
        dense(5, 3840, 2160);
        moveCase("5L");
        doc.layers.pop_back();
        doc.select(3);
        doc.layer().mask = Grid(doc.w, doc.h);
        doc.layer().mask.each(doc.area(), [](int x, int y, P& p) { p = gray((x + y) & 255); });
        moveCase("4Lmask");
        auto audition = [&](const char* key) {
            startPreview(PHOTO_LOOK);
            setParam(0, 2);
            for (int i = -1; i < 7; ++i)
                measure(key, i, [&] { setParam(1, 30 + (i + 1) * 8); full(); }, visibleHash);
            endPreview(false);
        };
        audition("looks4L");
        dense(1, 3840, 2160);
        audition("looks1L");
        dense(1, 1024, 768);
        doc.target().each(doc.area(), [](int x, int y, P& p) { p = alpha(p, (x * 31 + y * 13) % 256); });
        auto layerHash = [&]() {
            uint64_t h = 1469598103934665603ull;
            for (int y = 0; y < doc.h; y++)
                for (int x = 0; x < doc.w; x++)
                    h = (h ^ doc.target().get(x, y)) * 1099511628211ull;
            return h;
        };
        for (int radius : {1, 12, 60}) {
            string name = "blur" + to_string(radius);
            for (int i = -1; i < 5; i++) {
                measure(name.c_str(), i, [&] { effect(BLUR, radius); }, layerHash);
                undo();
                future.clear();
            }
        }
        check(peakWS < 100000000 && peakPriv < 100000000, L"Memory exceeded");
        fclose(report);
        return 0;
    } catch (Error& e) {
        char msg[512]{};
        WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, msg, sizeof(msg), nullptr, nullptr);
        fprintf(report, "ERROR %s\n", msg);
    } catch (...) {
        fprintf(report, "ERROR unexpected exception\n");
    }
    fclose(report);
    return 1;
}

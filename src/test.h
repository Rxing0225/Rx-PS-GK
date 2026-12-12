#pragma once
#include "form.h"
uint64_t digest(const Grid& im) {
    uint64_t h = 1469598103934665603ull;
    vector<P> row(im.w);
    for (int y = 0; y < im.h; y++) {
        im.row(y, row.data());
        for (P p : row)
            h = (h ^ p) * 1099511628211ull;
    }
    return h;
}
int testRun() {
    FILE* log = nullptr;
    _wfopen_s(&log, L"results.txt", L"wb");
    if (!log)
        return 2;
    auto report = [&](const char* s) {
        memory();
        fprintf(log, "%-28s ws=%llu peakWS=%llu private=%llu peakCommit=%llu ticks=%llu\n", s,
                workingSet, peakWS, priv, peakPriv, GetTickCount64());
        fflush(log);
    };
    try {
        fprintf(log, "WS hard limit: %d  private hard limit: %d\n", hardWS, hardPriv);
        report("startup");
        install(demo());
        bake();
        auto hash = digest(flat);
        report("8 layers 1440x960");
        saveFile(L"lake.psd");
        saveFile(L"lake.png");
        report("PSD and PNG export");
        auto d = readPSD(L"lake.psd");
        check(!compatibility && d.layers.size() == doc.layers.size(), L"PSD 层数");
        for (int i = 0; i < int(d.layers.size()); i++)
            check(d.layers[i].name == doc.layers[i].name &&
                      digest(d.layers[i].img) == digest(doc.layers[i].img),
                  L"PSD 名称或图层像素");
        install(move(d));
        bake();
        check(digest(flat) == hash, L"PSD 合成");
        report("PSD round trip");
        auto png = readBitmap(L"lake.png");
        check(digest(png.layer().img) == hash, L"PNG 像素往返");
        install(move(png));
        ellipseSelect({200, 200, 840, 600});
        newMask();
        doc.masking = false;
        doc.add(Layer(L"笔刷测试", doc.w, doc.h));
        doc.layer().mode = 2;
        doc.layer().opacity = 180;
        beginEdit(L"stroke");
        coverage = Grid(doc.w, doc.h);
        stroke(40, 60, 1380, 860);
        commit();
        coverage = {};
        bake();
        auto after = digest(flat);
        undo();
        bake();
        check(digest(flat) != after, L"撤销");
        undo(true);
        bake();
        check(digest(flat) == after, L"重做");
        saveFile(L"mask.psd");
        install(readPSD(L"mask.psd"));
        bake();
        check(digest(flat) == after && doc.layers[0].mask.w && doc.layer().opacity == 180 &&
                  doc.layer().mode == 2,
              L"蒙版往返");
        report("brush mask undo PSD");
        install(readBitmap(L"lake.png"));
        reshape(3840, 2160, 1);
        report("resize 4K");
        saveFile(L"4k.png");
        saveFile(L"4k.jpg");
        report("4K png jpg export");
        install(readBitmap(L"4k.jpg"));
        report("4K jpeg open");
        install(readBitmap(L"4k.png"));
        report("4K png open");
        for (int i = 0; i < 12; i++) {
            beginEdit(L"复制图层");
            doc.add(doc.layer());
            doc.layer().opacity = 140;
            doc.layer().mode = i % 3;
            commit();
        }
        bake();
        report("4K 13 layers");
        effect(GREY);
        effect(LIGHT, 10, 10);
        undo();
        undo(true);
        bake();
        report("4K filters undo redo");
        saveFile(L"merged.jpg");
        report("4K 13 layers export");
        install(readBitmap(L"lake.png"));
        flood(80, 80, true);
        inverseSelection();
        fillSelection(fg);
        doc.sel = {};
        tool = GRAD;
        shape(1, 1, 1400, 600);
        tool = LINE;
        shape(520, 600, 1230, 400);
        addText(400, 260, L"图像测试");
        transformPixels(.8, .9, 10);
        reshape(960, 1440, 2);
        reshape(900, 1250, 0, -20, -20);
        saveFile(L"result.tif");
        saveFile(L"result.bmp");
        install(readBitmap(L"result.tif"));
        report("rotate text bmp tif");
        check(peakWS < 100000000 && peakPriv < 100000000, L"超过内存预算");
        fprintf(log, "PASS\n");
        fclose(log);
        return 0;
    } catch (Error& e) {
        report("ERROR");
        char str[1024];
        WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, str, 1024, 0, 0);
        fprintf(log, "%s\n", str);
    } catch (...) {
        report("EXCEPTION");
    }
    fclose(log);
    return 1;
}

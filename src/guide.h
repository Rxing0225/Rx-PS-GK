#pragma once
#include "uitest.h"

// Exercise the same commands as the walkthrough. Capture only the editor's client area.
int captureGuide() {
    try {
        useLiveModifiers = false;
        auto capture = [](const wchar_t* name) {
            feedbackTime = 0;
            hover = 0;
            tipVisible = false;
            pointer(-20, -20);
            screenShot(name);
        };
        capture(L"standard.png");
        setTool(MOVE);
        auto origin = MAKELPARAM(sx(640), sy(227));
        auto destination = MAKELPARAM(sx(890), sy(319));
        SendMessageW(win, WM_LBUTTONDOWN, 1, origin);
        SendMessageW(win, WM_MOUSEMOVE, 1, destination);
        SendMessageW(win, WM_LBUTTONUP, 0, destination);
        check(doc.cur == 7 && xf.bounds().x > 720, L"Move");
        capture(L"birds.png");

        setTool(BRUSH);
        command(SKIN + 1);
        command(WORK + 1);
        doc.select(0);
        changed();
        capture(L"photo.png");
        auto before = sample(60, 100);
        command(EFFECT + CURVES);
        setParam(1, 160);
        auto preview = sample(60, 100);
        check(preview != before, L"Preview");
        capture(L"curves.png");
        command(COMPARE);
        check(sample(60, 100) == before, L"Compare");
        command(COMPARE);
        command(APPLY);
        check(sample(60, 100) == preview, L"Apply");
        command(SKIN + 2);
        command(WORK + 2);
        capture(L"focus.png");
        saveFile(L"evening.psd");
        saveFile(L"evening.png");
        auto layers = readPSD(L"evening.psd");
        check(layers.layers.size() == 8 && layers.pix(60, 100) == preview, L"PSD");
        auto image = readBitmap(L"evening.png");
        check(image.pix(60, 100) == preview, L"PNG");
        command(WORK);
        command(SKIN);
        doc.select(7);
        doc.extendLayers(6);
        assignGroup(L"飞鸟与远山");
        doc.select(7);
        doc.verticalGuides = {480,960};
        doc.horizontalGuides = {320,640};
        doc.path = {{677,435,0,-70},{790,322,70,0},{903,435,0,70},{790,548,-70,0}};
        setTool(PEN_TOOL);
        capture(L"design.png");
        return 0;
    } catch (const Error& e) {
        FILE* report = nullptr;
        if (_wfopen_s(&report, L"guide-error.txt", L"w, ccs=UTF-8") == 0) {
            fwprintf(report, L"%ls\n", e.msg.c_str());
            fclose(report);
        }
        return 1;
    } catch (...) {
        return 1;
    }
}

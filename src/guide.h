#pragma once
#include "uitest.h"
#ifdef RX_PREVIEW_TEST
#include "../tests/preview_parity.h"
#endif

// Exercise the same commands as the walkthrough. Capture only the editor's client area.
void updateFonts();
int captureGuide() {
#ifdef RX_PREVIEW_TEST
    return previewParity();
#endif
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
        fresh(demo(), L"分层示例");
        setTool(TEXTTOOL);
        fontSize = 96;
        bold = true;
        color(rgb(255, 241, 205));
        editTypeDialog(110, 126, false);
        SendMessageW(live.edit, EM_REPLACESEL, TRUE, LPARAM(L"暮色来信"));
        check(doc.layer().img.type && pending, L"Live text");
        capture(L"live-text.png");
        SendMessageW(live.edit, EM_SETSEL, 2, 4);
        sampleText(rgb(171,241,217));
        capture(L"mixed-text.png");
        finishText(false);
        setTool(MOVE);
        command(COMMAND_SEARCH);
        capture(L"search.png");
        SendMessageW(finder.edit, EM_REPLACESEL, TRUE, LPARAM(L"预设"));
        check(GetWindowTextLengthW(finder.edit) == 2 && finder.matches.size() >= 20, L"Search input");
        capture(L"search-filtered.png");
        finder.close();
        command(EFFECT + PHOTO_LOOK);
        command(LOOK_FIRST + 2);
        setParam(1, 78);
        capture(L"looks.png");
        command(LOOK_GROUP);
        capture(L"light.png");
        command(LOOK_GROUP + 3);
        capture(L"commercial-looks.png");
        command(CANCELFX);
        doc.select(0);
        command(PERSPECTIVE);
        perspective.update({{{172, 68}, {1280, 100}, {1440, 960}, {0, 960}}});
        capture(L"perspective.png");
        command(QUAD_CANCEL);
        dpi=1;
        updateFonts();
        SetWindowPos(win,nullptr,0,0,1280,820,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOZORDER);
        layout();
        fit();
        command(WORK);
        setTool(TEXTTOOL);
        doc.select(7);
        fontSize=44;
        color(rgb(255,248,229));
        editTypeDialog(94,90,false);
        SendMessageW(live.edit,EM_REPLACESEL,TRUE,LPARAM(L"暮色来信\r\n傍晚六点，湖边起风了。"));
        live.spec.paragraphWidth=570;
        live.spec.tracking=3;
        live.spec.leading=22;
        live.spec.bold=false;
        SendMessageW(live.edit,EM_SETSEL,0,4);
        setTextStyle(FONTNAME,{live.spec.face,106,true});
        redrawText();
        SendMessageW(live.edit,EM_SETSEL,2,4);
        sampleText(rgb(175,245,216));
        capture(L"paragraph-style.png");
        finishText(false);
        command(WORK+1);
        setTool(OVALSEL);
        doc.select(1);
        ellipseSelect({834,236,260,260},REPLACE_SELECTION);
        zoom=1.78;
        ox=S(view.x+view.w/2)-rnd(964*zoom);
        oy=S(view.y+view.h/2)-rnd(366*zoom);
        command(EDGE_MASK);
        command(EDGE_BLACK);
        setParam(0,88);
        capture(L"edge-preview.png");
        command(CANCELFX);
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

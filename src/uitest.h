#pragma once
#include "input.h"
void screenShot(const wchar_t* path) {
    Buffer buf;
    buf.make(pw, ph);
    SendMessageW(win, WM_PRINTCLIENT, (WPARAM)buf.dc, PRF_CLIENT);
    if (finder.edit) {
        auto z = dev(finder.field());
        Buffer child;
        child.make(z.w,z.h);
        if (PrintWindow(finder.edit,child.dc,PW_CLIENTONLY)) {
            GdiFlush();
            if (any_of(child.ptr, child.ptr + z.w*z.h, [](P p) { return (p & 0xffffff) == (TXT & 0xffffff); }))
                BitBlt(buf.dc, z.x,z.y,z.w,z.h,child.dc,0,0,SRCCOPY);
        }
    }
    if (live.edit) {
        auto z = dev(textField());
        int save = SaveDC(buf.dc);
        SetViewportOrgEx(buf.dc, z.x, z.y, nullptr);
        SendMessageW(live.edit, WM_PRINTCLIENT, (WPARAM)buf.dc, PRF_CLIENT | PRF_ERASEBKGND);
        RestoreDC(buf.dc, save);
    }
    GdiFlush();
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> enc;
    Com<IWICBitmapFrameEncode> f;
    ok(wic->CreateStream(stream.out()));
    ok(stream->InitializeFromFilename(path, GENERIC_WRITE));
    ok(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.out()));
    ok(enc->Initialize(stream, WICBitmapEncoderNoCache));
    ok(enc->CreateNewFrame(f.out(), nullptr));
    ok(f->Initialize(nullptr));
    ok(f->SetSize(pw, ph));
    auto fmt = GUID_WICPixelFormat32bppBGRA;
    ok(f->SetPixelFormat(&fmt));
    for (int i = 0; i < pw * ph; i++)
        buf.ptr[i] |= 0xff000000;
    ok(f->WritePixels(ph, pw * 4, pw * ph * 4, (BYTE*)buf.ptr));
    ok(f->Commit());
    ok(enc->Commit());
}
void CALLBACK stopDialog(HWND h, UINT, UINT_PTR id, DWORD) {
    HWND top = GetLastActivePopup(win);
    if (top != win) {
        KillTimer(h, id);
        PostMessageW(top, WM_COMMAND, IDCANCEL, 0);
    }
}
int guiTest() {
    FILE* out = nullptr;
    _wfopen_s(&out, L"ui-test.txt", L"wb");
    if (!out)
        return 2;
    auto log = [&](const char* label) {
        memory();
        fprintf(out, "%s %dx%d layers=%d ws=%llu peakWS=%llu private=%llu peakCommit=%llu\n", label, pw,
                ph, int(doc.layers.size()), workingSet, peakWS, priv, peakPriv);
        fflush(out);
    };
    try {
        useLiveModifiers = false;
        fprintf(out, "Native avatar: %d\n", GetClassLongPtrW(win, GCLP_HICON) != 0);
        log("Window");
        screenShot(L"interface.png");
        log("Demo");
        auto click = [&](int id) {
            for (auto item : controls)
                if (item.id == id) {
                    auto z = dev(item.box);
                    LPARAM pt = MAKELPARAM(z.x + z.w / 2, z.y + z.h / 2);
                    SendMessageW(win, WM_LBUTTONDOWN, 1, pt);
                    SendMessageW(win, WM_LBUTTONUP, 0, pt);
                    return;
                }
            throw Error{L"Missing control"};
        };
        auto postKey = [](int k) {
            SendMessageW(win, WM_KEYDOWN, k, 0);
            SendMessageW(win, WM_KEYUP, k, 0);
        };
        auto renderNow = []() {
            Buffer tmp;
            tmp.make(pw, ph);
            SendMessageW(win, WM_PRINTCLIENT, (WPARAM)tmp.dc, PRF_CLIENT);
            GdiFlush();
        };
        auto pos = [](int id) {
            for (auto& c : controls)
                if (c.id == id) {
                    auto q = dev(c.box);
                    return MAKELPARAM(q.x + q.w / 2, q.y + q.h / 2);
                }
            return LPARAM(0);
        };
        check(GetWindowTextLengthW(win) == 4, L"Document title");
        click(SKIN + 1);
        check(theme == 1, L"Warm theme");
        click(WORK + 1);
        check(workspace == 1, L"Photo workspace");
        feedbackTime = 0;
        screenShot(L"photo.png");
        click(EFFECT + CURVES);
        check(previewActive, L"Open curves");
        postKey(VK_ESCAPE);
        check(!previewActive, L"Cancel quick adjustments");
        renderNow();
        click(WORK + 2);
        postKey(VK_F6);
        check(hideUI && theme == 2, L"Focus");
        feedbackTime = 0;
        screenShot(L"focus.png");
        postKey(VK_TAB);
        check(workspace == 1 && !hideUI, L"Remember previous workspace");
        postKey(VK_F7);
        postKey(VK_F7);
        check(workspace == 0, L"Cycle workspaces");
        feedbackTime = 0;
        screenShot(L"graphite.png");
        postKey(VK_F6);
        check(theme == 0, L"Cycle themes");
        click(COLLAPSE);
        renderNow();
        check(folded && visibleRows >= 8, L"Layer expansion");
        auto z = pos(LAYER + 7), dest = pos(LAYER + 5);
        check(z && dest, L"Drag targets");
        auto before = doc.layer().name;
        SendMessageW(win, WM_LBUTTONDOWN, 1, z);
        SendMessageW(win, WM_MOUSEMOVE, 1, dest);
        SendMessageW(win, WM_LBUTTONUP, 0, dest);
        check(doc.cur == 5 && doc.layer().name == before, L"Layer drag");
        command(UNDO);
        check(doc.cur == 7 && doc.layer().name == before, L"Undo layer drag");
        click(COLLAPSE);
        renderNow();
        check(!folded, L"Show palette");
        auto header = [](int x, int y) {
            POINT p{S(x), S(y)};
            ClientToScreen(win, &p);
            return SendMessageW(win, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y));
        };
        check(header(35, 26) == HTCAPTION && header(95, 25) == HTCLIENT &&
                  header(W - 23, 27) == HTCLIENT,
              L"Header targets");
        check(pos(SLIDE_HARD) != 0, L"Hardness control");
        click(SLIDE_HARD);
        check(abs(hardness - 50) <= 1, L"Set hardness");
        hardness = 78;
        log("Themes workspaces fold layer-drag header slider");
        SetTimer(win, 519, 400, stopDialog);
        command(NEW);
        KillTimer(win, 519);
        check(doc.layers.size() == 8, L"Cancel new document");
        log("Native new document dialog");
        click(ADD);
        check(doc.layers.size() == 9, L"Add failed");
        SendMessageW(win, WM_KEYDOWN, 'B', 0);
        auto gesture = [&](int x, int y, int u, int v) {
            SendMessageW(win, WM_LBUTTONDOWN, 1, MAKELPARAM(sx(x), sy(y)));
            for (int i = 1; i < 15; i++)
                SendMessageW(win, WM_MOUSEMOVE, 1,
                             MAKELPARAM(sx(x + (u - x) * i / 15), sy(y + (v - y) * i / 15)));
            SendMessageW(win, WM_LBUTTONUP, 0, MAKELPARAM(sx(u), sy(v)));
        };
        gesture(150, 140, 740, 430);
        check(doc.layer().img.get(150, 140) == fg, L"Brush failed");
        click(UNDO);
        check(doc.layer().img.get(150, 140) == 0, L"Undo failed");
        click(REDO);
        check(doc.layer().img.get(150, 140) == fg, L"Redo failed");
        click(TOOL + OVALSEL);
        gesture(200, 140, 950, 730);
        click(MASK);
        check(doc.layer().mask.w && doc.layer().mask.get(500, 400) == ~0u, L"Mask failed");
        log("Interact");
        screenShot(L"editing.png");
        click(HISTORY);
        screenShot(L"history.png");
        command(LAYERS);
        doc.select(0);
        P original = sample(60, 100);
        command(EFFECT + CURVES);
        setParam(1, 190);
        screenShot(L"curve.png");
        P adjusted = sample(60, 100);
        check(adjusted != original, L"Preview failed");
        command(COMPARE);
        check(sample(60, 100) == original, L"Compare");
        command(APPLY);
        check(sample(60, 100) == adjusted, L"Apply");
        command(UNDO);
        check(sample(60, 100) == original, L"Undo preview");
        command(EFFECT + BALANCE);
        setParam(0, 72);
        command(CANCELFX);
        check(sample(60, 100) == original, L"Cancel");
        log("Curves and balance");
        doc.select(7);
        setTool(MOVE);
        auto orig = xf.bounds();
        auto node = xf.nodes()[2];
        pointer(node.x, node.y);
        check(view.inside(mx, my) && xf.hoverNode() == 3 && testHit(mx, my) == 0,
              L"Corner is not an accessible canvas target");
        SendMessageW(win, WM_LBUTTONDOWN, 1, MAKELPARAM(node.x, node.y));
        check(xf.handle == 3, L"Corner missing");
        SendMessageW(win, WM_LBUTTONUP, 0, MAKELPARAM(node.x + S(85), node.y + S(24)));
        check(xf.bounds().w > orig.w, L"Corner drag failed");
        node = xf.nodes()[5];
        SendMessageW(win, WM_LBUTTONDOWN, 1, MAKELPARAM(node.x, node.y));
        check(xf.handle == 6, L"Rotation handle");
        SendMessageW(win, WM_LBUTTONUP, 0, MAKELPARAM(node.x + S(26), node.y));
        check(abs(xf.angle) > .01, L"Rotate failed");
        log("Resize rotate handles");
        setTool(OVALSEL);
        install(readBitmap(L"4k.png"), L"4k.png");
        historyTab = false;
        fit();
        SetWindowPos(win, 0, 0, 0, S(964), S(672), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        screenShot(L"small.png");
        click(WORK + 1);
        screenShot(L"small-photo.png");
        click(WORK);
        renderNow();
        log("4K");
        command(ADD);
        setTool(BRUSH);
        gesture(200, 300, 3000, 1600);
        saveFile(L"ui-export.png");
        log("4K paint export");
        for (int i = 0; i < 65; i++)
            command(VIS);
        check(past.size() == 40, L"History limit");
        log("65 actions");
        fprintf(out, "HARD_WS=%d HARD_PRIVATE=%d\n", hardWS, hardPriv);
        fflush(out);
        SetTimer(win, 513, 900, stopDialog);
        pathDialog(0);
        KillTimer(win, 513);
        log("Windows open dialog");
        auto testFace = typeface;
        int testSize = fontSize;
        bool testBold = bold;
        SetTimer(win, 516, 450, stopDialog);
        check(!chooseTextFont(testFace, testSize, testBold) && testFace == typeface &&
                  testSize == fontSize && testBold == bold, L"Native font dialog cancel");
        KillTimer(win, 516);
        log("Windows font preview dialog and cancel");
        SetTimer(win, 514, 900, stopDialog);
        pathDialog(2);
        KillTimer(win, 514);
        log("Windows export dialog");
        Doc large;
        large.w = 7200;
        large.h = 5000;
        large.layers.emplace_back(L"大图", large.w, large.h);
        large.layer().img.each(large.area(), [](int x, int y, P& p) {
            p = rgb(x * 255 / 7200, y * 255 / 5000, (x + y) / 48);
        });
        install(move(large));
        fit();
        log("36MP initial");
        command(ADD);
        setTool(BRUSH);
        color(0xffb33265);
        gesture(192, 380, 6040, 4820);
        saveFile(L"large.png");
        log("36MP two layers export");
        P checkPixel = sample(350, 2890);
        install(readBitmap(L"large.png"));
        check(sample(350, 2890) == checkPixel, L"36MP verify");
        log("36MP reopen");
        for (int j = 0; j < 35; j++)
            command(DUP);
        log("36MP 36 layers metadata");
        SetTimer(win, 515, 350, stopDialog);
        check(!replaceDoc(), L"Close cancel");
        KillTimer(win, 515);
        log("Cancel unsaved close");
        check(peakWS < 100000000 && peakPriv < 100000000, L"Memory");
        fprintf(out, "PASS\n");
        fclose(out);
        return 0;
    } catch (Error& e) {
        char buf[400];
        WideCharToMultiByte(CP_UTF8, 0, e.msg.c_str(), -1, buf, 400, 0, 0);
        fprintf(out, "ERROR: %s\n", buf);
    } catch (...) {
        fprintf(out, "EXCEPTION\n");
    }
    fclose(out);
    return 1;
}

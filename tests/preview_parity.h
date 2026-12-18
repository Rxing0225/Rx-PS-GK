#ifdef RX_PREVIEW_TEST
// Run the production timer and threadpool, then compare every visible pixel
// against a synchronous four-sample pass with the same scale and checkerboard.
void updateFonts();
int previewParity() {
    FILE* log = nullptr;
    _wfopen_s(&log,L"parity.txt",L"w");
    if (!log) return 2;
    try {
        useLiveModifiers = false;
        fresh(readBitmap(L"4k.png"),L"4k.png");
        dpi = 1;
        updateFonts();
        SetWindowPos(win, nullptr,0,0,1400,900, SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
        layout();
        fit();
        Buffer pixels;
        pixels.make(pw,ph);
        auto render = [&] {
            SendMessageW(win,WM_PRINTCLIENT,WPARAM(pixels.dc),PRF_CLIENT);
            GdiFlush();
        };
        render();
        fprintf(log,"Input %dx%d zoom %.4f\n",doc.w,doc.h,zoom);
        for (int recipe : {8,17,7}) {
            previewQueue.enabled = true;
            auto start = GetTickCount64();
            command(EFFECT+PHOTO_LOOK);
            setParam(0,recipe);
            setParam(1,73);
            render();
            auto first = GetTickCount64();
            check(previewQueue.active, L"Expected preview proxy");
            while (previewQueue.active && GetTickCount64() - start < 20000) {
                MSG msg;
                if (PeekMessageW(&msg,win,WM_TIMER,WM_TIMER,PM_REMOVE))
                    DispatchMessageW(&msg);
                else Sleep(1);
            }
            check(!previewQueue.active && lookSamples.lastLook == recipe, L"Timer preview timeout");
            render();
            auto complete = GetTickCount64();
            Box z = lookSamples.frame;
            vector<P> settled;
            settled.reserve(z.w*z.h);
            for (int y=z.y; y<z.bottom(); ++y)
                settled.insert(settled.end(),pixels.ptr+y*pw+z.x,pixels.ptr+y*pw+z.right());
            previewQueue.enabled = false;
            lookSamples.clear();
            render();
            for (int y=z.y; y<z.bottom(); ++y)
                check(!memcmp(&settled[(y-z.y)*z.w],pixels.ptr+y*pw+z.x,z.w*sizeof(P)),L"Settled preview mismatch");
            fprintf(log,"recipe=%d strength=73 first_ms=%llu settled_ms=%llu matching_pixels=%d\n",
                    recipe,first-start,complete-start,z.w*z.h);
            command(CANCELFX);
        }
        fprintf(log,"PASS\n");
        fclose(log);
        return 0;
    } catch (const Error& e) {
        fprintf(log,"ERROR %ls\n",e.msg.c_str());
        fclose(log);
        return 1;
    }
}
#endif

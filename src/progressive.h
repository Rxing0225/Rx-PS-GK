#pragma once
// Keep the tile pool on the window thread. Workers see only immutable RGBA
// samples and a private destination. A timer coalesces rapid slider changes.
struct PreviewQueue {
    static constexpr UINT_PTR timer = 74;
#ifdef MZ_GUI_TEST
    bool enabled = false;
#else
    bool enabled = true;
#endif
    bool active = false;
    PTP_WORK work = nullptr;
    volatile LONG remaining = 0;
    LookPass task{lookSamples, 0, 0, 0};
    vector<P> result, proxy, graded;
    int quickLook = -1, quickAmount = -1;
    static constexpr int step = 5;
    void stop() {
        if (work) {
            InterlockedExchange(&task.stop, 1);
            WaitForThreadpoolWorkCallbacks(work, TRUE);
            CloseThreadpoolWork(work);
            work = nullptr;
        }
        if (active)
            KillTimer(win, timer);
        active = false;
        vector<P>().swap(result);
        vector<P>().swap(proxy);
        vector<P>().swap(graded);
        quickLook = quickAmount = -1;
    }
    ~PreviewQueue() { stop(); }
    static void CALLBACK run(PTP_CALLBACK_INSTANCE, void* ctx, PTP_WORK) {
        auto& queue = *static_cast<PreviewQueue*>(ctx);
        queue.task.run();
        InterlockedDecrement(&queue.remaining);
    }
    P quickPixel(int x, int y) const {
        auto z = lookSamples.frame;
        return graded[(y - z.y) / step * ((z.w + step - 1) / step) + (x - z.x) / step];
    }
    void recolor(const LookPass& pass) {
        if (quickLook == pass.index && quickAmount == pass.amount)
            return;
        for (size_t i = 0; i < proxy.size(); ++i)
            graded[i] = studio::lookPixel(proxy[i], pass.index, pass.amount);
        quickLook = pass.index;
        quickAmount = pass.amount;
    }
    bool schedule(const LookPass& pass) {
        auto& cache = lookSamples;
        if (active) {
            recolor(pass);
            return true;
        }
        if (!enabled || cache.reduced.size() < 60000 ||
            (cache.lastLook == pass.index && cache.lastAmount == pass.amount && cache.lastChecker == pass.square))
            return false;
        memory();
        auto z = cache.frame;
        size_t cells = size_t((z.w + step - 1) / step) * ((z.h + step - 1) / step);
        if (priv + (cache.reduced.size() + cells * 2) * sizeof(P) > 76500000)
            return false;
        try {
            result.resize(cache.reduced.size());
            proxy.reserve(cells);
            graded.resize(cells);
            for (int y = 0; y < z.h; y += step)
                for (int x = 0; x < z.w; x += step) {
                    int u = min(x + step/2,z.w-1), v = min(y + step/2,z.h-1);
                    if (cache.ready) {
                        proxy.push_back(cache.pixels[v * z.w + u].source[0]);
                        continue;
                    }
                    int i = clamp(ix(z.x+u),0,doc.w-1), j = clamp(iy(z.y+v),0,doc.h-1);
                    proxy.push_back(valid[flat.idx(i,j)] ? flat.get(i,j) : doc.pix(i,j));
                }
            recolor(pass);
        } catch (const bad_alloc&) { stop(); return false; }
        active = SetTimer(win, timer, 10, nullptr) != 0;
        if (!active)
            stop();
        return active;
    }
    void tick() {
        if (!active)
            return;
        if (!gradeComposite || !previewActive || adjustment != PHOTO_LOOK) {
            stop();
            return;
        }
        auto& cache = lookSamples;
        if (work) {
            if (InterlockedCompareExchange(&remaining, 0, 0))
                return;
            WaitForThreadpoolWorkCallbacks(work, FALSE);
            CloseThreadpoolWork(work);
            work = nullptr;
            if (task.index == params[0].value && task.amount == (previewBefore ? 0 : params[1].value)
                && task.square == max(4, S(9))) {
                cache.reduced.swap(result);
                cache.lastLook = task.index;
                cache.lastAmount = task.amount;
                cache.lastChecker = task.square;
                stop();
                refresh();
                return;
            }
        }
        task.index = params[0].value;
        task.amount = previewBefore ? 0 : params[1].value;
        task.square = max(4, S(9));
        if (!cache.ready) {
            task.collect(true);
            if (!cache.ready)
                return;
        }
        if (task.index == cache.lastLook && task.amount == cache.lastAmount && task.square == cache.lastChecker) {
            stop();
            refresh();
            return;
        }
        task.next = task.stop = 0;
        task.output = result.data();
        work = CreateThreadpoolWork(run, this, nullptr);
        if (!work) {
            task.output = nullptr;
            task.compute();
            stop();
            refresh();
            return;
        }
        remaining = 3;
        for (int i = 0; i < 3; ++i)
            SubmitThreadpoolWork(work);
    }
} previewQueue;
void cancelLookWork() { previewQueue.stop(); }

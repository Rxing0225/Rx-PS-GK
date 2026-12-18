#pragma once
// Keep the hard selection and original layer untouched until the user confirms.
// Store the guided and plain coverage together to make both sliders inexpensive.
struct EdgePreview {
    Grid coverage, paint;
    list<Grid> undo, redo;
    int radius = 3, background = EDGE_CHECKER;
    bool erase = false, strokeErase = false;
    void calculate(int next) {
        next = clamp(next,1,12);
        if (coverage.w && radius == next)
            return;
        Grid output(doc.w,doc.h);
        visitSelectionNeighborhood(next,[&](int x,int y,int count) {
            if (!count)
                return;
            int total = (min(doc.w-1,x+next) - max(0,x-next) + 1) *
                        (min(doc.h-1,y+next) - max(0,y-next) + 1);
            int guided = edgeCoverage(x,y,next,count,total);
            int soft = (count*255 + total/2) / total;
            output.put(x,y,P(guided | (soft << 8)));
        });
        coverage = move(output);
        radius = next;
    }
    void start() {
        doc.editable();
        check(doc.sel.active(),L"请先用魔棒、选框或套索建立选区。");
        check(!doc.layer().mask.w,L"当前图层已有蒙版，请先选中没有蒙版的图层。");
        *this = {};
        paint = Grid(doc.w,doc.h);
        calculate(3);
        params = {{L"边缘保护 (%)",0,100,100},{L"收缩 / 扩张",-100,100,0},{L"修边笔直径 (px)",1,300,24}};
        adjustment = -1;
        previewWhole = gradeComposite = previewBefore = false;
        previewActive = refining = true;
    }
    int value(int x, int y) const {
        P c = coverage.get(x,y);
        int amount = params[0].value;
        int base = ((c & 255)*amount + (c >> 8)*(100-amount) + 50)/100;
        // Change only the transition zone. Flat foreground/background stay put.
        int shift = params[1].value;
        int soft = int(c>>8);
        int target = shift > 0 ? max(base,min(255,soft*2)) : min(base,max(0,soft*2-255));
        base = lerp8(base,target,(abs(shift)*255+50)/100);
        P brushMark = paint.get(x,y);
        return a(brushMark) ? mul(base,255-a(brushMark))+mul(r(brushMark),a(brushMark)) : base;
    }
    P pixel(int x,int y) const {
        int mask = previewBefore ? (doc.sel.has(x,y) ? 255 : 0) : value(x,y);
        if (background == EDGE_GRAY)
            return gray(mask);
        P p = doc.layer().img.get(x,y);
        if (background == EDGE_OVERLAY)
            return over(p,rgb(255,51,76),mul(255-mask,150));
        P cutout = alpha(p,mul(a(p),mask));
        if (background == EDGE_WHITE || background == EDGE_BLACK)
            return over(background == EDGE_WHITE ? ~0u : gray(0),cutout);
        return cutout;
    }
    void dab(int x,int y) {
        double rad = params[2].value*.5;
        int half = int(ceil(rad));
        for (int v=max(0,y-half);v<=min(doc.h-1,y+half);++v)
            for (int u=max(0,x-half);u<=min(doc.w-1,x+half);++u) {
                double d = hypot(u-x,v-y);
                if (d >= rad)
                    continue;
                int opacity = min(255,rnd(255*(rad-d)/max(.5,rad*.3)));
                paint.put(u,v,over(paint.get(u,v),strokeErase ? gray(0) : ~0u,opacity));
            }
    }
    void startStroke(bool alt) {
        undo.push_back(paint);
        if (undo.size()>8)
            undo.pop_front();
        strokeErase = erase != alt;
        previewBefore = false;
    }
    void abort() {
        if (!undo.empty()) {
            paint = move(undo.back());
            undo.pop_back();
        }
    }
    void step(bool forward) {
        auto& from = forward ? redo : undo;
        auto& to = forward ? undo : redo;
        if (!from.empty()) {
            to.push_back(paint);
            paint = move(from.back());
            from.pop_back();
            previewBefore = false;
        }
    }
    void finish(bool apply) {
        if (apply) {
            Grid mask(doc.w,doc.h,gray(0));
            for (int i = 0; i < int(mask.data.size()); ++i) {
                if (!coverage.data[i] && !paint.data[i])
                    continue;
                int left = i%mask.nx*T, top = i/mask.nx*T;
                mask.each({left,top,T,T},[&](int x,int y,P& p) { p=gray(value(x,y)); });
            }
            beginEdit(L"边缘优化为蒙版");
            try {
                doc.layer().mask = move(mask);
                doc.masking = true;
                doc.sel = {};
                commit();
            } catch (...) {
                rollback();
                throw;
            }
        }
        *this = {};
        previewActive = previewBefore = refining = false;
        params.clear();
    }
} edgePreview;

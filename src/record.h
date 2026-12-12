#pragma once
// Hidden HWNDs have no OS update region. Mirror this program's invalidations into a test HRGN.
// The requested rectangles, production region splitter, drawing code and GDI flush stay intact.
HRGN recordedDamage = nullptr;
BOOL recordDamage(HWND hwnd, const RECT* area, BOOL erase) {
    if (recordedDamage) {
        RECT r{};
        if (area)
            r = *area;
        else
            GetClientRect(hwnd, &r);
        HRGN q = CreateRectRgnIndirect(&r);
        CombineRgn(recordedDamage, recordedDamage, q, RGN_OR);
        DeleteObject(q);
    }
    return InvalidateRect(hwnd, area, erase);
}
#define InvalidateRect recordDamage
#define GetUpdateRgn(hwnd, region, erase) CombineRgn(region, recordedDamage, nullptr, RGN_COPY)

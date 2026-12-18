#pragma once
// The edit is a native child for clipboard, accessibility and Chinese IME.
// Results use the same command ids and enabled-state checks as the menu.
struct QuickSearch {
    HWND edit = nullptr;
    vector<CommandChoice> matches;
    int index = 0, first = 0;
    static constexpr int rows = 7;
    Box panel() const { return {min(menuLeft(8), W - 458), 52, 440, 101 + max(1, min(rows, int(matches.size()))) * 37}; }
    Box field() const {
        auto p = panel();
        return {p.x + 47, p.y + 21, p.w - 115, 24};
    }
    void place() {
        if (!edit)
            return;
        auto z = dev(field());
        SendMessageW(edit, WM_SETFONT, WPARAM(uiFont), FALSE);
        MoveWindow(edit, z.x, z.y, z.w, z.h, TRUE);
    }
    void repaint() const {
        Box p = panel();
        p.h = 101 + 37 * rows + 4;
        auto r = dev(p).rect();
        InvalidateRect(win, &r, FALSE);
    }
    void query() {
        wchar_t term[128]{};
        GetWindowTextW(edit, term, int(size(term)));
        matches = findCommands(term);
        index = first = 0;
        if (!term[0]) {
            int design[] = {TRANSFORM, TOOL + WAND, TOOL + TEXTTOOL, ALIGN_LAYERS,
                            RESIZE, PERSPECTIVE, EXPORT};
            int photo[] = {EFFECT + PHOTO_LOOK, EFFECT + CURVES, TOOL + HEAL, EFFECT + LEVEL,
                           EFFECT + HSL, EFFECT + BALANCE, MASTEROUT};
            auto common = dockMode() ? photo : design;
            for (int i = 0; i < int(size(design)); ++i) {
                auto it = find_if(matches.begin(), matches.end(), [&](auto& entry) {return entry.id == common[i];});
                if (it != matches.end() && it > matches.begin() + i)
                    rotate(matches.begin() + i, it, next(it));
            }
        }
        repaint();
    }
    void close() {
        if (!edit)
            return;
        auto h = edit;
        edit = nullptr;
        DestroyWindow(h);
        matches.clear();
        SetFocus(win);
        hover = 0;
        refresh();
    }
    void run() {
        if (matches.empty())
            return;
        int id = matches[index].id;
        close();
        if (id >= LOOK_FIRST && id < LOOK_FIRST + studio::lookCount)
            command(EFFECT + PHOTO_LOOK);
        command(id);
    }
    void step(int delta) {
        if (matches.empty())
            return;
        index = clamp(index + delta, 0, int(matches.size()) - 1);
        first = clamp(first, max(0, index - rows + 1), index);
        repaint();
    }
    int rowAt(int x, int y) const {
        auto p = panel();
        int offset = y - p.y - 59;
        if (x < p.x + 10 || x >= p.right() - 10 || offset < 0 || offset >= rows * 37)
            return -1;
        int i = first + offset / 37;
        return i < int(matches.size()) ? i : -1;
    }
    void click(int x, int y) {
        int i = rowAt(x, y);
        if (i >= 0) {
            index = i;
            run();
        } else if (!panel().inside(x,y) || (y < panel().y + 55 && x > panel().right() - 62))
            close();
        else
            SetFocus(edit);
    }
} finder;
void commandSearch() {
    if (!finder.edit) {
        holdingSpace = tipVisible = false;
        KillTimer(win, 2);
        hover = 0;
        auto z = dev(finder.field());
        finder.edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                       z.x,z.y,z.w,z.h,win,nullptr,inst,nullptr);
        check(finder.edit != nullptr, L"无法打开搜索框。");
        finder.place();
        SetWindowTextW(finder.edit, L"");
        SendMessageW(finder.edit, EM_SETLIMITTEXT, 120, 0);
        finder.query();
        refresh();
    }
    SetFocus(finder.edit);
}
void drawSearch() {
    if (!finder.edit)
        return;
    auto p = finder.panel();
    if (S(p.y) >= bottomY || S(p.bottom() + 3) <= topY)
        return;
    plate(p);
    rr({p.x + 11, p.y + 11, p.w - 22, 40}, SOFT, 8);
    icon(ZOOM, p.x + 29, p.y + 31, ACC, 17);
    label({p.right() - 62,p.y + 11,48,40}, L"Esc", MUTED, 1, smallFont);
    int n = int(finder.matches.size());
    if (!n)
        label({p.x + 15, p.y + 59, p.w - 30, 37}, L"没有匹配的可用命令，试试「曲线」或「取色」", MUTED, 1);
    for (int j = 0; j < QuickSearch::rows && finder.first + j < n; ++j) {
        int i = finder.first + j;
        bool selected = finder.index == i;
        Box row{p.x + 11, p.y + 59 + j * 37, p.w - 22, 35};
        if (selected)
            rr(row, TINT);
        label({row.x + 11, row.y, row.w - 22, row.h}, finder.matches[i].title, selected ? ACC : TXT);
    }
    label({p.x + 19,p.bottom() - 39,p.w - 107,30},
          L"工具、命令、预设    ↑ ↓ 选择    Enter 执行", MUTED, 0, smallFont);
    label({p.right() - 92,p.bottom() - 39,72,30},num(n ? finder.index + 1 : 0) + L" / " + num(n),MUTED,2,smallFont);
}
constexpr UINT searchMessage = WM_APP + 57;
bool searchKey(int k, bool ctrl) {
    if (!finder.edit)
        return false;
    if (k == VK_ESCAPE || k == VK_RETURN || k == VK_UP || k == VK_DOWN || k == VK_PRIOR || k == VK_NEXT)
        SendMessageW(win, searchMessage, k, 0);
    else if (ctrl && (k == 'A' || k == 'F' || k == 'K'))
        SendMessageW(finder.edit, EM_SETSEL, 0, -1);
    else
        return false;
    return true;
}

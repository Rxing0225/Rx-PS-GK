#pragma once
// Keep the native multiline control for IME, selection, clipboard and typing undo.
// The provisional layer is a single open transaction, including every style change.
void positionTextField() {
    if (!live.edit)
        return;
    auto z = dev(textField());
    SendMessageW(live.edit, WM_SETFONT, WPARAM(uiFont), FALSE);
    MoveWindow(live.edit, z.x, z.y, z.w, z.h, TRUE);
}
void drawTextCursor() {
    auto& s = live.spec;
    DWORD lo = 0, hi = 0;
    SendMessageW(live.edit, EM_GETSEL, WPARAM(&lo), LPARAM(&hi));
    auto caret = [](int x, int y, int h) {
        rawRect(x-1,y,3,h,0xff161616);
        rawRect(x,y,1,h,~0u);
    };
    if (s.content.empty()) {
        caret(sx(s.x),sy(s.y),max(S(12),rnd(s.size*zoom)));
        return;
    }
    for (int k = 0; k < int(live.map.lines.size()); ++k) {
        auto& line = live.map.lines[k];
        int begin = line.begin+line.breaks, last = int(line.offsets.size())-1;
        int u = clamp(int(lo)-begin,0,last), v = clamp(int(hi)-begin,0,last);
        int y = sy(s.y+line.top), h = max(2,rnd(line.height*zoom));
        int x = sx(s.x+line.left+line.offsets[u]);
        bool softEnd = u==last && k+1<int(live.map.lines.size()) &&
                       live.map.lines[k+1].begin==line.begin+last;
        if (lo == hi && int(lo) == begin+u && !softEnd)
            caret(x,y,h);
        else if (u < v)
            frame(x,y,max(2,sx(s.x+line.left+line.offsets[v])-x),h,ACC);
    }
}
bool selectCanvasText(int x, int y, bool extend = false) {
    int pos = live.map.hit(live.spec,x,y,extend);
    if (pos < 0)
        return false;
    if (!extend) {
        live.anchor = pos;
        SetCapture(win);
    }
    SendMessageW(live.edit, EM_SETSEL, live.anchor, pos);
    SendMessageW(live.edit, EM_SCROLLCARET, 0, 0);
    refresh();
    return true;
}
pair<int,int> textRange() {
    auto& s = live.spec;
    DWORD lo = 0, hi = 0;
    SendMessageW(live.edit, EM_GETSEL, WPARAM(&lo), LPARAM(&hi));
    auto offset = [&](DWORD at) {
        DWORD k = 0;
        for (int i = 0; i < int(s.content.size()); ++i) {
            if (k >= at) return i;
            k += s.content[i] == L'\n' ? 2 : 1;
        }
        return int(s.content.size());
    };
    int u=offset(lo), v=offset(hi);
    if (u < v) {
        if (u && IS_LOW_SURROGATE(s.content[u])) --u;
        if (v < int(s.content.size()) && IS_LOW_SURROGATE(s.content[v])) ++v;
    }
    return {u,v};
}
int selectedIndex() {
    auto [u,v] = textRange();
    return u==v ? max(0,u-1) : u;
}
LetterStyle selectedFont() {
    auto& s=live.spec;
    return s.letters.empty() ? s.baseStyle() : s.letters[selectedIndex()];
}
P selectedInk() {
    auto& s=live.spec;
    return s.inks.empty() ? s.ink : alpha(s.inks[selectedIndex()],a(s.ink));
}
void setTextStyle(int field, const LetterStyle& font) {
    auto& s=live.spec;
    auto [u,v] = textRange();
    auto change = [&](LetterStyle& f) {
        if (field == FONTNAME)
            f=font;
        else if (field == FONTSIZE)
            f.size=font.size;
        else if (field == BOLD)
            f.bold=font.bold;
    };
    if (u<v && (u || v<int(s.content.size()))) {
        if (s.letters.empty())
            s.letters.assign(s.content.size(),s.baseStyle());
        for (int i=u;i<v;++i)
            change(s.letters[i]);
    } else {
        auto base=s.baseStyle();
        change(base);
        s.face=base.face; s.size=base.size; s.bold=base.bold;
        for (auto& f:s.letters)
            change(f);
    }
    auto base=s.baseStyle();
    if (all_of(s.letters.begin(),s.letters.end(),[&](const auto& f){return f==base;}))
        s.letters.clear();
}
bool colorTextRange(P color) {
    auto& s = live.spec;
    auto [u,v] = textRange();
    if (u < v && (u || v<int(s.content.size()))) {
        if (!s.paragraphWidth && !s.pointText() && s.letters.empty()) {
            notice(L"这段旧文字使用转义换行，请先用 Enter 替换换行符。");
            return false;
        }
        if (s.inks.empty())
            s.inks.assign(s.content.size(), alpha(s.ink,255));
        fill(s.inks.begin()+u,s.inks.begin()+v,alpha(color,255));
    } else {
        s.ink = alpha(color,a(s.ink));
        s.inks.clear();
    }
    return true;
}
void updateTextRuns(TypeSpec& s, const Str& next, size_t caret) {
    if (s.inks.empty() && s.letters.empty())
        return;
    size_t front=0, tail=0;
    auto& old=s.content;
    // For repeated letters, the native caret distinguishes inserting before
    // the first occurrence from appending after the last.
    if (caret <= next.size() && next.size()-caret <= old.size() &&
        old.compare(old.size()-(next.size()-caret),Str::npos,next,caret,Str::npos)==0)
        tail=next.size()-caret;
    while (front+tail < min(old.size(),next.size()) && old[front]==next[front])
        ++front;
    while (front+tail < min(old.size(),next.size()) && old[old.size()-tail-1]==next[next.size()-tail-1])
        ++tail;
    if (front && front<old.size() && IS_LOW_SURROGATE(old[front]))
        --front;
    if (tail && tail<old.size() && IS_LOW_SURROGATE(old[old.size()-tail]))
        --tail;
    auto splice=[&](auto& values) {
        if (values.empty()) return;
        auto inherit=values[front==old.size()-tail && front ? front-1 : min(front,old.size()-1)];
        values.erase(values.begin()+front,values.end()-tail);
        values.insert(values.begin()+front,next.size()-front-tail,inherit);
    };
    splice(s.inks);
    splice(s.letters);
}
bool sameText(const TypeSpec&,const TypeSpec&);
LiveText::Version textSnapshot(const TypeSpec& spec) {
    DWORD lo=0,hi=0;
    SendMessageW(live.edit,EM_GETSEL,WPARAM(&lo),LPARAM(&hi));
    return {spec,lo,hi};
}
void redrawText() {
    if (!live.restoring && !sameText(live.last,live.spec)) {
        live.undo.push_back(textSnapshot(live.last));
        if (live.undo.size()>16)
            live.undo.pop_front();
        live.redo.clear();
        live.richHistory |= live.last.content==live.spec.content || live.spec.styled() ||
                            !live.spec.inks.empty();
    }
    live.last=live.spec;
    Grid& old = doc.layer().img;
    live.map.lines.clear();
    auto next = live.spec.content.empty() ? Grid(doc.w, doc.h) : renderType(live.spec,&live.map);
    for (size_t k = 0; k < valid.size(); ++k)
        if (old.data[k] || next.data[k] || old.base)
            valid[k] = 0;
    old = move(next);
    refresh();
}
void undoLiveText(bool forward) {
    auto& from=forward ? live.redo : live.undo;
    auto& to=forward ? live.undo : live.redo;
    if (from.empty()) return;
    to.push_back(textSnapshot(live.spec));
    auto previous=move(from.back());
    from.pop_back();
    live.restoring=true;
    live.spec=move(previous.spec);
    Str native;
    for (auto c:live.spec.content) {
        if (c==L'\n') native+=L'\r';
        native+=c;
    }
    SetWindowTextW(live.edit,native.c_str());
    SendMessageW(live.edit,EM_SETSEL,min(previous.lo,DWORD(native.size())),min(previous.hi,DWORD(native.size())));
    redrawText();
    live.restoring=false;
    color(selectedInk());
}
void textChanged() {
    if (live.restoring)
        return;
    Str input(GetWindowTextLengthW(live.edit) + 1, 0);
    input.resize(GetWindowTextW(live.edit, input.data(), int(input.size())));
    input.erase(remove(input.begin(), input.end(), L'\r'), input.end());
    if (input != live.spec.content) {
        DWORD rawPos=0;
        SendMessageW(live.edit,EM_GETSEL,0,LPARAM(&rawPos));
        size_t pos=0;
        for (DWORD j=0;pos<input.size() && j<rawPos;++pos)
            j+=input[pos]==L'\n' ? 2 : 1;
        updateTextRuns(live.spec,input,pos);
        live.spec.content = move(input);
        redrawText();
    }
}
void destroyTextField() {
    if (live.anchor >= 0 && GetCapture() == win)
        ReleaseCapture();
    live.anchor = -1;
    HWND edit = live.edit;
    live.edit = nullptr;
    live.undo.clear();
    live.redo.clear();
    if (edit) {
        DestroyWindow(edit);
        SetFocus(win);
    }
}
void editTypeDialog(int x, int y, bool replace) {
    TypeSpec spec{L"", typeface, x, y, fontSize, bold, alpha(fg, opacity())};
    if (replace) {
        doc.editable();
        check(doc.layer().img.type != nullptr, L"请选择带有 T 标识的文字图层。");
        spec = *doc.layer().img.type;
    } else {
        check(doc.layers.size() < 40, L"需要一个空余图层位置。");
    }
    if (hideUI)
        switchLayout(prevWorkspace, false);
    Str input = spec.content;
    for (size_t i = 0; (i = input.find(L'\n', i)) != Str::npos; i += 2)
        if (i == 0 || input[i - 1] != L'\r')
            input.insert(i, 1, L'\r');
    beginEdit(replace ? L"编辑文字" : L"文字图层");
    try {
        if (!replace) {
            doc.add(Layer(L"文字", doc.w, doc.h));
            // Keep the preview stack correct even when inserting beneath a clipping layer.
            invalidate(doc.area());
        }
        doc.masking = false;
        holdingSpace = false;
        live = {nullptr, spec, replace, false, fg};
        live.last=spec;
        live.richHistory=spec.styled() || !spec.inks.empty();
        live.edit = CreateWindowExW(0, L"EDIT", input.c_str(),
                        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
                        0, 0, 0, 0, win, nullptr, inst, nullptr);
        check(live.edit != nullptr, L"无法创建文字输入框。");
        positionTextField();
        SendMessageW(live.edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(S(7), S(6)));
        SendMessageW(live.edit, EM_SETLIMITTEXT, max<size_t>(1024, input.size()), 0);
        SendMessageW(live.edit, EM_SETSEL, 0, -1);
        SetFocus(live.edit);
        if (replace && (spec.styled() || (spec.paragraphWidth && spec.content.find(L"\\n")==Str::npos)))
            layoutType(spec,live.map,true);
        else if (replace && spec.pointText())
            renderType(spec,&live.map);
        color(spec.ink);
        notice(L"直接输入文字，Alt + 单击画布取色，Ctrl+Enter 确认");
    } catch (...) {
        destroyTextField();
        rollback();
        throw;
    }
}
bool sameText(const TypeSpec& t, const TypeSpec& s) {
    return t.content == s.content && t.face == s.face && t.size == s.size && t.bold == s.bold &&
           t.ink == s.ink && t.inks == s.inks && t.letters == s.letters &&
           t.x == s.x && t.y == s.y && t.paragraphWidth == s.paragraphWidth &&
           t.paragraphAlign == s.paragraphAlign && t.tracking == s.tracking && t.leading == s.leading;
}
void finishText(bool apply) {
    if (!live.edit)
        return;
    auto& s = live.spec;
    if (apply)
        textChanged();
    auto& old = past.back().doc.layer();
    bool modified = apply && !s.content.empty() && (!live.replace || !sameText(*old.img.type, s));
    if (modified) {
        if (!live.replace || old.name == old.img.type->content.substr(0, 26)) {
            Str name = s.content.substr(0, 26);
            replace(name.begin(), name.end(), L'\n', L' ');
            doc.layer().name = move(name);
        }
        typeface = s.face;
        fontSize = s.size;
        bold = s.bold;
        historyTab = false;
        commit();
    } else {
        color(live.oldColor);
        rollback();
    }
    destroyTextField();
    changed();
    notice(modified ? L"已保存可编辑文字，按 I 取色可直接改字色" : L"未改动文字图层");
}
void sampleText(P pixel) {
    if (!a(pixel)) {
        notice(L"这里完全透明，请在有颜色的位置取样");
        return;
    }
    if (live.edit) {
        if (!colorTextRange(pixel))
            return;
        live.picking = false;
        redrawText();
    } else {
        auto s = *doc.layer().img.type;
        P ink = alpha(pixel, a(s.ink));
        if (s.ink != ink || !s.inks.empty()) {
            s.inks.clear();
            s.ink = ink;
            setType(move(s), true);
            changed();
        }
    }
    color(pixel);
    notice(a(doc.layer().overlay) ? L"已改字色，颜色叠加样式仍生效" : L"文字颜色  " + hex(fg));
}
bool paragraphSettings(TypeSpec& s) {
    vector<Field> f{{L"文本框宽度 (px)", num(s.paragraphWidth)},
                    {L"段落对齐", num(s.paragraphAlign), {L"左对齐", L"居中", L"右对齐"}},
                    {L"附加字距 (px)", num(s.tracking)}, {L"附加行距 (px)", num(s.leading)}};
    if (!form(L"段落宽度与对齐", f, L"字距 0–300，行距 0–1500。宽度为 0 只按手动换行。"))
        return false;
    auto next = s;
    next.tracking = number(f[2].value, 0, 300);
    next.leading = number(f[3].value, 0, 1500);
    next.paragraphWidth = number(f[0].value, 0, 16384);

    next.paragraphAlign = next.paragraphWidth ? number(f[1].value, 0, 2) : 0;
    s = move(next);
    return true;
}
void textCommand(int id) {
    auto& s = live.spec;
    if (id == TYPE_CANCEL || id == TYPE_APPLY)
        return finishText(id == TYPE_APPLY);
    if ((id == UNDO || id == REDO) && live.richHistory)
        undoLiveText(id==REDO);
    else if (id == UNDO)
        SendMessageW(live.edit, WM_UNDO, 0, 0);
    else if (id == TYPE_PICK || id == TOOL + PICK)
        live.picking = !live.picking;
    else if (id == TOOL + TEXTTOOL)
        live.picking = false;
    else if (id == WIN_MIN)
        ShowWindow(win, SW_MINIMIZE);
    else if (id == WIN_MAX)
        ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE);
    else if (id == WIN_CLOSE)
        PostMessageW(win, WM_CLOSE, 0, 0);
    else if (id >= TOOL && id < TOOL + TOOLCOUNT) {
        finishText(true);
        setTool(id - TOOL);
        return;
    } else {
        try {
            if (id == FONTNAME || id == FONTSIZE || id == BOLD) {
                auto font=selectedFont();
                if (id==FONTNAME) {
                    if (chooseTextFont(font.face,font.size,font.bold))
                        setTextStyle(id,font);
                } else if (id==FONTSIZE) {
                    font.size=input(L"字号 (px)",font.size,1,1500);
                    setTextStyle(id,font);
                } else {
                    font.bold=!font.bold;
                    setTextStyle(id,font);
                }
            } else if (id == TYPE_ALPHA) {
                int old = rnd(a(s.ink) / 2.55);
                int value = input(L"文字不透明度 (%)", old, 0, 100);
                if (old != value)
                    s.ink = alpha(s.ink, rnd(value * 2.55));
            } else if (id == COLOR) {
                vector<Field> f{{L"文字颜色", hex(selectedInk())}};
                if (form(L"文字颜色", f, L"请输入六位十六进制颜色，例如 #FAE7BD。")) {
                    P picked = parseRGB(f[0].value);
                    if (colorTextRange(picked))
                        color(picked);
                }
            } else if (id == TYPE_SPACING)
                paragraphSettings(s);
            else if (id == TYPE_POSITION) {
                vector<Field> f{{L"横坐标 X", num(s.x)}, {L"纵坐标 Y", num(s.y)}};
                if (form(L"文字位置", f)) {
                    int x = number(f[0].value, -65536, 65536);
                    s.y = number(f[1].value, -65536, 65536);
                    s.x = x;
                }
            } else {
                notice(L"请先确认或取消文字编辑");
                SetFocus(live.edit);
                return;
            }
        } catch (const Error& err) {
            message(err.msg);
            SetFocus(live.edit);
            return;
        }
        redrawText();
    }
    SetFocus(live.edit);
    refresh();
}
// Plain typing and IME remain native. Rich drafts also track changes to formatting.
bool down(int key);
bool textKey(int key, bool ctrl) {
    if (!live.edit)
        return false;
    if (ctrl && live.richHistory && (key=='Z' || key=='Y'))
        SendMessageW(win,WM_COMMAND,key=='Y' || down(VK_SHIFT) ? REDO : UNDO,0);
    else if (ctrl && key=='B')
        SendMessageW(win,WM_COMMAND,BOLD,0);
    else if (key == VK_F7)
        switchLayout(1 - dockMode());
    else if (key == VK_ESCAPE && live.picking) {
        live.picking = false;
        refresh();
    } else if (key == VK_ESCAPE || (ctrl && key == VK_RETURN))
        SendMessageW(win, WM_COMMAND, key == VK_ESCAPE ? TYPE_CANCEL : TYPE_APPLY, 0);
    else if (ctrl && key == 'A')
        SendMessageW(live.edit, EM_SETSEL, 0, -1);
    else
        return false;
    return true;
}

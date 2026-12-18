#pragma once
// Layout, hit testing and rasterization share these line origins and baselines.
// Native EDIT positions count CRLF pairs, soft wraps add no code units.
struct TypeCanvas {
    HDC dc;
    HGDIOBJ original;
    HFONT font = nullptr;
    LetterStyle selected;
    TEXTMETRICW metrics{};
    explicit TypeCanvas(HDC h) : dc(h), original(GetCurrentObject(h,OBJ_FONT)) {}
    TypeCanvas(const TypeCanvas&) = delete;
    ~TypeCanvas() {
        SelectObject(dc,original);
        if (font) DeleteObject(font);
    }
    void use(const LetterStyle& style) {
        if (font && selected == style)
            return;
        selected = style;
        auto next = CreateFontW(-style.size,0,0,0,style.bold ? 700 : 400,0,0,0,DEFAULT_CHARSET,
                                0,0,ANTIALIASED_QUALITY,0,style.face.c_str());
        check(next != nullptr,L"无法创建文字字体。");
        SelectObject(dc,next);
        if (font) DeleteObject(font);
        font = next;
        check(GetTextMetricsW(dc,&metrics),L"无法测量文字。");
    }
};
Grid layoutType(const TypeSpec& s, PointMap& map, bool measureOnly = false) {
    check(s.validRuns() && (s.inks.empty() || s.inks.size() == s.content.size()),L"局部排版无效。");
    Grid img(doc.w,doc.h);
    Buffer buf;
    buf.make(min(doc.w,2048),min(doc.h,192));
    TypeCanvas fonts(buf.dc);
    SetBkMode(buf.dc,TRANSPARENT);
    SetTextColor(buf.dc,RGB(255,255,255));
    if (s.tracking)
        SetTextCharacterExtra(buf.dc,s.tracking);
    auto base = s.baseStyle();
    fonts.use(base);
    map.lines.clear();
    map.height = fonts.metrics.tmHeight;
    map.step = map.height+s.leading;
    const int n = int(s.content.size());
    auto style = [&](int i) -> const LetterStyle& { return s.letters.empty() ? base : s.letters[i]; };
    auto endRun = [&](int i,int end) {
        int next = i+1;
        while (next<end && style(i)==style(next))
            ++next;
        return next;
    };
    vector<int> widths(n), asc(n), desc(n);
    for (int i=0; i<n;) {
        int end = endRun(i,n);
        fonts.use(style(i));
        SIZE size{};
        check(GetTextExtentExPointW(buf.dc,s.content.data()+i,end-i,INT_MAX,nullptr,widths.data()+i,&size),
              L"无法测量文字宽度。");
        for (int k=end-1;k>=i;--k) {
            widths[k] = max(0,widths[k]-(k==i ? 0 : widths[k-1]));
            asc[k] = fonts.metrics.tmAscent;
            desc[k] = fonts.metrics.tmDescent;
        }
        i=end;
    }
    int top = 0, breaks = 0;
    for (int i=0; i<=n;) {
        int end=i, width=0, lastBreak=i;
        while (end<n && s.content[end]!=L'\n') {
            int j=end+1;
            if (j<n && IS_HIGH_SURROGATE(s.content[end]) && IS_LOW_SURROGATE(s.content[j]))
                ++j;
            int advance = widths[end]+(j==end+2 ? widths[end+1] : 0);
            if (s.paragraphWidth && end>i && width+advance>s.paragraphWidth) {
                if (lastBreak>i && s.content[end]<128 && iswalnum(s.content[end]))
                    end=lastBreak;
                break;
            }
            width+=advance;
            if (iswspace(s.content[end]) || s.content[end]>=0x2e80 || s.content[end]==L'-')
                lastBreak=j;
            end=j;
        }
        PointMap::Line line{i,vector<int>(end-i+1)};
        int up=0, down=0;
        for (int j=i;j<end;++j) {
            line.offsets[j-i+1]=line.offsets[j-i]+widths[j];
            up=max(up,asc[j]);
            down=max(down,desc[j]);
        }
        int extra=max(0,s.paragraphWidth-line.offsets.back());
        line.left = s.paragraphAlign==2 ? extra : s.paragraphAlign==1 ? extra/2 : 0;
        line.top=top;
        line.height = end==i ? map.height : max(1,up+down);
        line.baseline=up;
        line.breaks=breaks;
        top+=line.height+s.leading;
        map.lines.push_back(move(line));
        if (end==n)
            break;
        if (s.content[end]==L'\n') {
            ++breaks;
            ++end;
        }
        i=end;
    }
    if (measureOnly)
        return img;
    for (auto& line:map.lines) {
        int left=s.x+line.left, y=s.y+line.top, end=line.begin+int(line.offsets.size())-1;
        int right=min(doc.w, s.paragraphWidth ? s.x+s.paragraphWidth : left+line.offsets.back()+line.height);
        if (end==line.begin || y+line.height<=0 || y>=doc.h || right<=0)
            continue;
        for (int v=max(0,y);v<min(doc.h,y+line.height);v+=buf.h)
            for (int u=max(0,left);u<right;u+=buf.w) {
                GdiFlush();
                fill_n(buf.ptr,buf.w*buf.h,0);
                for (int i=line.begin;i<end;) {
                    int last=endRun(i,end);
                    fonts.use(style(i));
                    check(TextOutW(buf.dc,left+line.offsets[i-line.begin]-u,
                          y+line.baseline-fonts.metrics.tmAscent-v,s.content.data()+i,last-i),L"无法绘制文字。");
                    i=last;
                }
                GdiFlush();
                for (int yy=v; yy<min({v+buf.h,y+line.height,doc.h}); ++yy)
                    for (int xx=u; xx<min(right,u+buf.w); ++xx) {
                        int coverage = mul(lum(buf.ptr[(yy-v)*buf.w+xx-u]),a(s.ink));
                        if (!coverage)
                            continue;
                        P ink=s.ink;
                        if (!s.inks.empty()) {
                            int idx=int(upper_bound(line.offsets.begin(),line.offsets.end(),xx-left)-line.offsets.begin())-1;
                            ink=s.inks[min(end-1,line.begin+max(0,idx))];
                        }
                        img.put(xx,yy,alpha(ink,coverage));
                    }
            }
    }
    img.type=make_shared<TypeSpec>(s);
    return img;
}

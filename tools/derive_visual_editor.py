"""Apply the custom layout to Instant's derived Win32 editor, not static editors."""
def transform(c):
    def replace(a,b):
        nonlocal c
        if c.count(a)!=1:raise ValueError('Reviewed editor anchor changed: '+a)
        c=c.replace(a,b)
    replace('static unsigned hit(Point p)noexcept{', '''static std::array<std::uint32_t,capacity> visualIds()noexcept{
        std::array<std::uint32_t,capacity> ids{};for(unsigned i=0;i<controlCount;++i)ids[i]=controls[i].id;return ids;
    }
    static unsigned hit(Point p)noexcept{
        if(forgeVisual.enabled){const auto ids=visualIds();return forge_visual::hit(forgeVisual,ids.data(),controlCount,p.x,p.y);}''')
    replace('owner_.addRef();setRect(ViewRect(0,0,W,H));last_.fill(-1.);', '''owner_.addRef();setRect(ViewRect(0,0,W,H));last_.fill(-1.);
    if(forgeVisual.enabled){const auto ids=visualIds();focus_=forge_visual::next(forgeVisual,ids.data(),controlCount,controlCount,true);}''')
    replace('focus_=parameterAt(static_cast<unsigned>((slotOf(focus_)+(w==VK_RIGHT?1:controlCount-1))%controlCount));redraw();return 0;', '''if(forgeVisual.enabled){const auto ids=visualIds();focus_=forge_visual::next(forgeVisual,ids.data(),controlCount,focus_,w==VK_RIGHT);}else focus_=parameterAt(static_cast<unsigned>((slotOf(focus_)+(w==VK_RIGHT?1:controlCount-1))%controlCount));redraw();return 0;''')
    # Use the exact original parameter delegate/gesture path for both widgets.
    # The fader is a relative vertical drag like the rotary control; wheel and
    # keyboard edits use the same host gestures. Native coordinate mapping is
    # already based on W/H; only this optional layout changes those dimensions.
    anchor='    labels_.draw(dc,forgeCatalogStyle==1?L"EMBER"'
    if c.count(anchor)!=1:raise ValueError('Reviewed custom paint insertion anchor changed')
    block=r'''    if(forgeVisual.enabled){
        const auto ids=visualIds();
        const auto& theme=forgeVisual.appearance;
        const auto colour=[&](unsigned i)noexcept{const auto& c=theme.colours[i];return RGB(c[0],c[1],c[2]);};
        const COLORREF face=theme.enabled?colour(0):RGB(8,11,10);
        const COLORREF accent=theme.enabled?colour(1):green;
        const COLORREF ink=theme.enabled?colour(2):white;
        const COLORREF surface=theme.enabled?colour(3):RGB(32,39,39);
        if(theme.enabled){
            fill(dc,0,0,W,H,face);
            line(dc,0,0,W,0,accent,2);line(dc,0,H-1,W,H-1,accent,2);
            line(dc,0,0,0,H,accent,2);line(dc,W-1,0,W-1,H,accent,2);
            line(dc,5,5,W-5,5,surface);line(dc,5,H-5,W-5,H-5,surface);
            if(theme.finish==2){for(int y=10;y<=20;y+=5)line(dc,5,y,W-5,y,surface);}
            else if(theme.finish==0)line(dc,5,10,W-5,10,accent);
            for(int x:{9,W-9})for(int y:{9,H-9})ellipse(dc,x-2,y-2,x+2,y+2,surface,accent);
        }
        const auto drawText=[&](const wchar_t* text,int size,int weight,int x,int y,int a,int b)noexcept{
            if(!theme.enabled){labels_.draw(dc,text,size,weight,x,y,a,b,white);return;}
            const wchar_t* family=theme.font==1?L"Georgia":theme.font==2?L"Consolas":L"Segoe UI";
            HFONT font=CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,family);
            if(!font){labels_.draw(dc,text,size,weight,x,y,a,b,ink);return;}
            HGDIOBJ old=SelectObject(dc,font);
            if(!old||old==HGDI_ERROR){DeleteObject(font);labels_.draw(dc,text,size,weight,x,y,a,b,ink);return;}
            const auto previous=SetTextColor(dc,ink);const int mode=SetBkMode(dc,TRANSPARENT);
            RECT area{x,y,x+a,y+b};
            DrawTextW(dc,text,-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
            if(mode)SetBkMode(dc,mode);if(previous!=CLR_INVALID)SetTextColor(dc,previous);
            SelectObject(dc,old);DeleteObject(font);
        };
        for(unsigned i=0;i<controlCount;++i)last_[i]=delegate_.get(controls[i].id);
        if(forgeCatalogStyle==6)lastMeter_=owner_.getParamNormalized(forgeMeterId);
        for(unsigned j=0;j<forgeVisual.count;++j){
            const auto& item=forgeVisual.items[j];const int x=item.x,y=item.y,a=item.w,b=item.h;
            wchar_t caption[97]{};for(unsigned k=0;k<96&&item.text[k];++k)caption[k]=static_cast<wchar_t>(item.text[k]);
            const int saved=SaveDC(dc);if(!saved)continue;
            IntersectClipRect(dc,x,y,x+a,y+b);
            const int fs=std::max(7,std::min(14,b/7));
            if(item.kind==forge_visual::Kind::label){
                const int labelSize=std::max(10,std::min(18,b/2));
                drawText(caption,labelSize,FW_SEMIBOLD,x+2,y,a-4,b);
                RestoreDC(dc,saved);continue;
            }
            const auto slot=forge_visual::parameterIndex(ids.data(),controlCount,item.param);
            if(slot>=controlCount){RestoreDC(dc,saved);continue;}
            const double n=std::clamp(last_[slot],0.,1.);
            const int cx=x+a/2,cy=y+b*43/100;
            if(item.kind==forge_visual::Kind::knob){
                const int d=std::max(4,std::min(a,b)*55/100),r=d/2;
                ellipse(dc,cx-r,cy-r,cx+r,cy+r,surface,theme.enabled?accent:RGB(84,112,79));
                if(theme.enabled){
                    for(int j=1;j<=6;++j){
                        const int radius=r*(100-7*j)/100;
                        if(radius<2)break;
                        const auto& rgb=theme.colours[3];
                        const int delta=(4-j)*9;
                        const COLORREF shade=RGB(std::clamp(int(rgb[0])+delta,0,255),std::clamp(int(rgb[1])+delta,0,255),std::clamp(int(rgb[2])+delta,0,255));
                        ellipse(dc,cx-radius,cy-radius,cx+radius,cy+radius,shade,shade);
                    }
                    const int rr=r+3;
                    for(int k=0;k<static_cast<int>(36*n);++k){
                        const double a0=(225.-270.*k/36.)*3.14159265358979323846/180.;
                        const double a1=(225.-270.*(k+1)/36.)*3.14159265358979323846/180.;
                        line(dc,cx+static_cast<int>(rr*std::cos(a0)),cy-static_cast<int>(rr*std::sin(a0)),
                            cx+static_cast<int>(rr*std::cos(a1)),cy-static_cast<int>(rr*std::sin(a1)),accent,2);
                    }
                }
                const double theta=(225.-270.*n)*3.14159265358979323846/180.;
                line(dc,cx,cy,cx+static_cast<int>(std::cos(theta)*r*.84),cy-static_cast<int>(std::sin(theta)*r*.84),accent,2);
            }else{
                const int y0=y+b*18/100,y1=y+b*70/100;
                line(dc,cx,y0,cx,y1,theme.enabled?surface:muted,2);
                const int py=y1-static_cast<int>(n*(y1-y0)+.5),half=std::max(3,a*18/100);
                fill(dc,cx-half,py-3,2*half,6,accent);
            }
            if(theme.enabled&&b>=60){
                drawText(caption,fs,FW_NORMAL,x+2,y+b*70/100,a-4,std::max(1,b*19/100));
                wchar_t value[24]{};std::swprintf(value,24,L"%.0f%%",n*100.);
                drawText(value,std::max(7,fs-2),FW_NORMAL,x+2,y+b*89/100,a-4,std::max(1,b*11/100));
            }else drawText(caption,fs,FW_NORMAL,x+2,y+b*76/100,a-4,std::max(1,b*24/100));
            if(slot==focus_)line(dc,x+2,y+b-1,x+a-2,y+b-1,accent,1);
            RestoreDC(dc,saved);
        }
        SetMapMode(dc,MM_TEXT);SetWindowOrgEx(dc,0,0,nullptr);SetViewportOrgEx(dc,0,0,nullptr);
        BitBlt(screen,0,0,width,height,dc,0,0,SRCCOPY);return;
    }
'''
    c=c.replace(anchor,block+anchor)
    return c

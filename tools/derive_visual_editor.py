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
                labels_.draw(dc,caption,labelSize,FW_SEMIBOLD,x+2,y,a-4,b,white);
                RestoreDC(dc,saved);continue;
            }
            const auto slot=forge_visual::parameterIndex(ids.data(),controlCount,item.param);
            if(slot>=controlCount){RestoreDC(dc,saved);continue;}
            const double n=std::clamp(last_[slot],0.,1.);
            const int cx=x+a/2,cy=y+b*43/100;
            if(item.kind==forge_visual::Kind::knob){
                const int d=std::max(4,std::min(a,b)*55/100),r=d/2;
                ellipse(dc,cx-r,cy-r,cx+r,cy+r,RGB(32,39,39),RGB(84,112,79));
                const double theta=(225.-270.*n)*3.14159265358979323846/180.;
                line(dc,cx,cy,cx+static_cast<int>(std::cos(theta)*r*.84),cy-static_cast<int>(std::sin(theta)*r*.84),green,2);
            }else{
                const int y0=y+b*18/100,y1=y+b*70/100;
                line(dc,cx,y0,cx,y1,muted,2);
                const int py=y1-static_cast<int>(n*(y1-y0)+.5),half=std::max(3,a*18/100);
                fill(dc,cx-half,py-3,2*half,6,green);
            }
            labels_.draw(dc,caption,fs,FW_NORMAL,x+2,y+b*76/100,a-4,std::max(1,b*24/100),white);
            if(slot==focus_)line(dc,x+2,y+b-1,x+a-2,y+b-1,green,1);
            RestoreDC(dc,saved);
        }
        SetMapMode(dc,MM_TEXT);SetWindowOrgEx(dc,0,0,nullptr);SetViewportOrgEx(dc,0,0,nullptr);
        BitBlt(screen,0,0,width,height,dc,0,0,SRCCOPY);return;
    }
'''
    c=c.replace(anchor,block+anchor)
    return c

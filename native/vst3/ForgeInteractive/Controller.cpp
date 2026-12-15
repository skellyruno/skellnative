#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <SkellDraw/Win32Painter.h>
#include <SkellDraw/GeneratedKnobs.h>
#include "public.sdk/source/common/pluginview.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "pluginterfaces/base/ibstream.h"
#include "InteractiveContract.h"
#include "GeneratedControls.h"
#include "GeneratedIdentity.h"
#ifdef FORGE_HYBRID_LAYOUT
#include "HybridLayout.h"
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace Skelly::ForgeInteractive {
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace forge_generated;
using namespace skelldraw;
using Codec=forgehost::State<controlCount>;
#ifdef FORGE_HYBRID_LAYOUT
using namespace forge_layout;
#else
static_assert(controlCount>=1&&controlCount<=8,"This native editor supports one or two rows of controls");
constexpr unsigned columns=controlCount<4?static_cast<unsigned>(controlCount):4u;
constexpr unsigned rows=(static_cast<unsigned>(controlCount)+columns-1)/columns;
constexpr int W=30+190*static_cast<int>(columns),H=340+240*static_cast<int>(rows-1);
static constexpr int center(unsigned slot){return 110+190*static_cast<int>(slot%columns);}
static constexpr int rowY(unsigned slot){return 240*static_cast<int>(slot/columns);}
#endif
static constexpr unsigned parameterAt(unsigned slot){
#ifdef FORGE_PARALLEL_LAYOUT
    return forgeDisplayOrder[slot];
#else
    return slot;
#endif
}
static unsigned slotOf(unsigned parameter) noexcept {
    for(unsigned i=0;i<controlCount;++i)if(parameterAt(i)==parameter)return i;
    return 0;
}
static double plain(const Control& p,double n) noexcept {
    n=std::clamp(std::isfinite(n)?n:p.normalizedDefault,0.,1.);
    if(n==p.normalizedDefault)return p.initial;
    if(n==0)return p.low;if(n==1)return p.high;
    return p.logarithmic?p.low*std::pow(p.high/p.low,n):p.low+(p.high-p.low)*n;
}
static double normalized(const Control& p,double v) noexcept {
    v=std::clamp(std::isfinite(v)?v:p.initial,p.low,p.high);
    if(v==p.initial)return p.normalizedDefault;
    return p.logarithmic?std::log(v/p.low)/std::log(p.high/p.low):(v-p.low)/(p.high-p.low);
}
static void ascii(String128 out,const char* text) {
    std::fill_n(out,128,TChar{});
    for(unsigned i=0;i<127&&text[i];++i)out[i]=static_cast<TChar>(text[i]);
}
class GeneratedParameter final:public Parameter {
public:
    explicit GeneratedParameter(const Control& c):c_(c) {
        ascii(info.title,c.title);ascii(info.shortTitle,c.title);ascii(info.units,c.unit);
        info.id=c.id;info.flags=ParameterInfo::kCanAutomate;info.stepCount=0;
        info.defaultNormalizedValue=c.normalizedDefault;setNormalized(c.normalizedDefault);
    }
    ParamValue toPlain(ParamValue n)const override{return Skelly::ForgeInteractive::plain(c_,n);}
    ParamValue toNormalized(ParamValue p)const override{return Skelly::ForgeInteractive::normalized(c_,p);}
    void toString(ParamValue n,String128 out)const override{
        char text[64]{};std::snprintf(text,sizeof(text),"%.6g",toPlain(n));ascii(out,text);
    }
    bool fromString(const TChar* text,ParamValue& n)const override{
        if(!text)return false;char buf[128]{};unsigned i=0;
        for(;i<127&&text[i];++i){if(text[i]>127)return false;buf[i]=static_cast<char>(text[i]);}
        if(text[i])return false;char* end=nullptr;const auto v=std::strtod(buf,&end);
        if(end==buf||*end||!std::isfinite(v))return false;n=toNormalized(v);return true;
    }
private:const Control& c_;
};
class Controller;
class Editor final:public CPluginView {
public:
    explicit Editor(Controller& c);
    ~Editor() override;
    tresult PLUGIN_API isPlatformTypeSupported(FIDString type)override{
        return type&&std::strcmp(type,kPlatformTypeHWND)==0?kResultTrue:kResultFalse;
    }
    tresult PLUGIN_API attached(void* parent,FIDString type)override;
    tresult PLUGIN_API removed()override;
    tresult PLUGIN_API onSize(ViewRect* size)override{
        if(!size||size->getWidth()<=0||size->getHeight()<=0||size->getWidth()>std::max(2400,W*2)||size->getHeight()>std::max(1200,H*2))return kInvalidArgument;
        auto result=CPluginView::onSize(size);
        if(window_)MoveWindow(window_,0,0,size->getWidth(),size->getHeight(),TRUE);return result;
    }
    tresult PLUGIN_API canResize()override{return kResultTrue;}
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r)override{
        if(!r)return kInvalidArgument;const auto w=std::clamp(static_cast<int>(r->getWidth()),W*4/5,W*2);
        r->right=r->left+w;r->bottom=r->top+w*H/W;return kResultTrue;
    }
    tresult PLUGIN_API onWheel(float distance)override{
        if(focus_>=controlCount||!knobs_.wheel(focus_,distance))return kResultFalse;redraw();return kResultTrue;
    }
private:
    struct Delegate {
        Controller& owner;
        double get(std::uint32_t id)const noexcept;
        bool begin(std::uint32_t id)noexcept;
        bool edit(std::uint32_t id,double n)noexcept;
        void end(std::uint32_t id)noexcept;
    };
    static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l);
    LRESULT dispatch(HWND hwnd,UINT m,WPARAM w,LPARAM l);
    void paint(HWND hwnd,HDC screen)noexcept;
    void redraw()noexcept{if(window_)InvalidateRect(window_,nullptr,FALSE);}
    void finish()noexcept{knobs_.finish();drag_=false;if(window_&&GetCapture()==window_)ReleaseCapture();}
    void freeBuffer()noexcept{
        if(buffer_){if(old_)SelectObject(buffer_,old_);if(bitmap_)DeleteObject(bitmap_);DeleteDC(buffer_);}
        buffer_=nullptr;bitmap_=nullptr;old_=nullptr;bw_=bh_=0;
    }
    Point logical(int x,int y)const noexcept{
        RECT r{};GetClientRect(window_,&r);
        return {x*W/std::max(1,static_cast<int>(r.right)),y*H/std::max(1,static_cast<int>(r.bottom))};
    }
    static unsigned hit(Point p)noexcept{
        for(unsigned slot=0;slot<controlCount;++slot){
#ifdef FORGE_HYBRID_LAYOUT
            if(Rect{center(slot)-half,118+rowY(slot),2*half,110}.contains(p))return parameterAt(slot);
#else
            if(Rect{center(slot)-86,93+rowY(slot),172,174}.contains(p))return parameterAt(slot);
#endif
        }
        return static_cast<unsigned>(controlCount);
    }
    Controller& owner_;Delegate delegate_;
    GeneratedKnobs<Control,controlCount,Delegate> knobs_;
    HWND window_=nullptr;WNDPROC previous_=nullptr;
    unsigned focus_=parameterAt(0);int startY_=0;bool drag_=false;
    std::array<double,controlCount> last_{};
    win32::LabelFontCache labels_;win32::KnobPens pens_;
    HDC buffer_=nullptr;HBITMAP bitmap_=nullptr;HGDIOBJ old_=nullptr;int bw_=0,bh_=0;
};
class Controller final:public EditController {
public:
    tresult PLUGIN_API initialize(FUnknown* context)override{
        auto result=EditController::initialize(context);if(result!=kResultOk)return result;
        for(const auto& c:controls)parameters.addParameter(new GeneratedParameter(c));return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream* s)override{
        Codec::Bytes bytes{};Codec::Values v{};int32 n=0;
        if(!s||s->read(bytes.data(),static_cast<int32>(bytes.size()),&n)!=kResultOk||
           n!=static_cast<int32>(bytes.size())||!Codec::decode(bytes,forgeFingerprint,v))return kResultFalse;
        for(std::size_t i=0;i<controlCount;++i)setParamNormalized(controls[i].id,v[i]);return kResultOk;
    }
    IPlugView* PLUGIN_API createView(FIDString name)override{
        return name&&std::strcmp(name,ViewType::kEditor)==0?new Editor(*this):nullptr;
    }
    bool gestureBegin(ParamID id)noexcept{return beginEdit(id)==kResultOk;}
    bool gestureEdit(ParamID id,double n)noexcept{
        if(!forgehost::valid(n))return false;
        return setParamNormalized(id,n)==kResultOk&&performEdit(id,n)==kResultOk;
    }
    void gestureEnd(ParamID id)noexcept{endEdit(id);}
};
double Editor::Delegate::get(std::uint32_t id)const noexcept{return owner.getParamNormalized(id);}
bool Editor::Delegate::begin(std::uint32_t id)noexcept{return owner.gestureBegin(id);}
bool Editor::Delegate::edit(std::uint32_t id,double n)noexcept{return owner.gestureEdit(id,n);}
void Editor::Delegate::end(std::uint32_t id)noexcept{owner.gestureEnd(id);}
Editor::Editor(Controller& c):owner_(c),delegate_{c},knobs_(controls,delegate_){
    owner_.addRef();setRect(ViewRect(0,0,W,H));last_.fill(-1.);
}
Editor::~Editor(){removed();owner_.release();}
tresult PLUGIN_API Editor::attached(void* parent,FIDString type){
    if(window_||!parent||isPlatformTypeSupported(type)!=kResultTrue)return kResultFalse;
    window_=CreateWindowExW(0,L"STATIC",L"Skell Forge",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|SS_NOTIFY|WS_TABSTOP,
        0,0,getRect().getWidth(),getRect().getHeight(),static_cast<HWND>(parent),nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!window_)return kResultFalse;
    SetWindowLongPtrW(window_,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
    SetLastError(0);previous_=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window_,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(&proc)));
    if(!previous_){SetWindowLongPtrW(window_,GWLP_USERDATA,0);DestroyWindow(window_);window_=nullptr;return kResultFalse;}
    SetTimer(window_,17,40,nullptr);redraw();return CPluginView::attached(parent,type);
}
tresult PLUGIN_API Editor::removed(){
    finish();freeBuffer();
    if(window_){auto hwnd=window_;window_=nullptr;KillTimer(hwnd,17);
        SetWindowLongPtrW(hwnd,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previous_));
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);previous_=nullptr;DestroyWindow(hwnd);}
    return CPluginView::removed();
}
LRESULT CALLBACK Editor::proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
    auto* self=reinterpret_cast<Editor*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    return self?self->dispatch(hwnd,m,w,l):DefWindowProcW(hwnd,m,w,l);
}
LRESULT Editor::dispatch(HWND hwnd,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_NCHITTEST:return HTCLIENT;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(hwnd,&ps);paint(hwnd,dc);EndPaint(hwnd,&ps);return 0;}
    case WM_PRINTCLIENT:paint(hwnd,reinterpret_cast<HDC>(w));return 0;
    case WM_SIZE:freeBuffer();redraw();return 0;
    case WM_TIMER:if(w==17){for(unsigned i=0;i<controlCount;++i)if(delegate_.get(controls[i].id)!=last_[i]){redraw();break;}return 0;}break;
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
        auto p=logical(GET_X_LPARAM(l),GET_Y_LPARAM(l));auto i=hit(p);if(i>=controlCount)return 0;
        finish();focus_=i;SetFocus(hwnd);
        if(m==WM_LBUTTONDBLCLK)knobs_.reset(i);
        else if(knobs_.begin(i)){drag_=true;startY_=p.y;SetCapture(hwnd);}
        redraw();return 0;
    }
    case WM_MOUSEMOVE:if(drag_){knobs_.drag(startY_-logical(GET_X_LPARAM(l),GET_Y_LPARAM(l)).y);redraw();}return 0;
    case WM_LBUTTONUP:case WM_CAPTURECHANGED:finish();return 0;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(hwnd,&p);
        auto i=hit(logical(p.x,p.y));if(i<controlCount){focus_=i;onWheel(static_cast<float>(GET_WHEEL_DELTA_WPARAM(w))/WHEEL_DELTA);}return 0;
    }
    case WM_KEYDOWN:if(w==VK_LEFT||w==VK_RIGHT){focus_=parameterAt(static_cast<unsigned>((slotOf(focus_)+(w==VK_RIGHT?1:controlCount-1))%controlCount));redraw();return 0;}
        if(w==VK_UP||w==VK_DOWN){onWheel(w==VK_UP?1.f:-1.f);return 0;}break;
    case WM_NCDESTROY:{finish();KillTimer(hwnd,17);freeBuffer();auto prior=previous_;window_=nullptr;previous_=nullptr;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);return prior?CallWindowProcW(prior,hwnd,m,w,l):DefWindowProcW(hwnd,m,w,l);}
    default:break;}
    return previous_?CallWindowProcW(previous_,hwnd,m,w,l):DefWindowProcW(hwnd,m,w,l);
}
void Editor::paint(HWND hwnd,HDC screen)noexcept{
    if(!screen)return;RECT r{};GetClientRect(hwnd,&r);const int width=r.right,height=r.bottom;
    if(width<1||height<1)return;
    if(!buffer_||bw_!=width||bh_!=height){
        freeBuffer();buffer_=CreateCompatibleDC(screen);if(!buffer_)return;
        bitmap_=CreateCompatibleBitmap(screen,width,height);if(!bitmap_){freeBuffer();return;}
        old_=SelectObject(buffer_,bitmap_);if(!old_||old_==HGDI_ERROR){old_=nullptr;freeBuffer();return;}bw_=width;bh_=height;
    }
    auto dc=buffer_;SetMapMode(dc,MM_ANISOTROPIC);SetWindowOrgEx(dc,0,0,nullptr);
    SetViewportOrgEx(dc,0,0,nullptr);SetWindowExtEx(dc,W,H,nullptr);SetViewportExtEx(dc,width,height,nullptr);
    using namespace win32;
    const COLORREF green=RGB(141,255,68),muted=RGB(142,157,143),white=RGB(241,246,240);
    fill(dc,0,0,W,H,RGB(8,11,10));fill(dc,0,0,W,3,green);
    labels_.draw(dc,L"SKELL FORGE",26,FW_BOLD,20,14,280,38,white,DT_LEFT);
    #if defined(FORGE_GENERIC_LAYOUT)
    labels_.draw(dc,L"GENERATED / DEV",12,FW_NORMAL,W-200,18,180,30,green,DT_RIGHT);
#elif defined(FORGE_LIVE_LAYOUT)
    labels_.draw(dc,L"VOCAL SUITE / LIVE DEV",12,FW_NORMAL,W-250,18,230,30,green,DT_RIGHT);
#elif defined(FORGE_HYBRID_LAYOUT)
    labels_.draw(dc,L"VOCAL SUITE / DEV",12,FW_NORMAL,W-250,18,230,30,green,DT_RIGHT);
#elif defined(FORGE_PARALLEL_LAYOUT)
    labels_.draw(dc,L"PARALLEL COLOR / DEV",12,FW_NORMAL,W-250,18,230,30,green,DT_RIGHT);
#else
    labels_.draw(dc,L"NATIVE / GRAPH DEV",12,FW_NORMAL,W-250,18,230,30,green,DT_RIGHT);
#endif
    line(dc,20,58,W-20,58,RGB(57,77,64));
#ifdef FORGE_HYBRID_LAYOUT
    for(unsigned g=0;g<modules;++g){
        const int x=panelX(g),y=panelY(g),panelWidth=panelWidthAt(g);
        fill(dc,x,y,panelWidth,190,RGB(19,25,22));
        fill(dc,x,y,panelWidth,31,RGB(30,39,33));
        line(dc,x,y,x+panelWidth,y,RGB(84,105,90));
        line(dc,x,y+31,x+panelWidth,y+31,RGB(7,12,9));
        labels_.draw(dc,forgeModules[g].title,14,FW_BOLD,x+12,y+1,panelWidth-60,29,white,DT_LEFT);
        ellipse(dc,x+panelWidth-22,y+11,x+panelWidth-14,y+19,green,RGB(70,120,45));
    }
#endif
    for(unsigned slot=0;slot<controlCount;++slot){
        const unsigned i=parameterAt(slot);const int cx=center(slot),dy=rowY(slot);
        const auto& p=controls[i];const double n=delegate_.get(p.id);last_[i]=n;
#ifdef FORGE_HYBRID_LAYOUT
        const int saved=SaveDC(dc);
        if(saved){
            SetGraphicsMode(dc,GM_ADVANCED);
            const XFORM transform{knobScale,0.f,0.f,knobScale,static_cast<float>(cx)-knobScale*237.f,static_cast<float>(173+dy)-knobScale*155.f};
            if(SetWorldTransform(dc,&transform))knob(dc,static_cast<float>(n),green,&pens_);
            RestoreDC(dc,saved);
        }
        if(i==focus_)line(dc,cx-25,252+dy,cx+25,252+dy,green,2);
#else
        fill(dc,cx-87,68+dy,174,224,RGB(15,22,18));
        if(i==focus_)line(dc,cx-87,68+dy,cx+87,68+dy,green);
        SetWindowOrgEx(dc,237-cx,-22-dy,nullptr);knob(dc,static_cast<float>(n),green,&pens_);SetWindowOrgEx(dc,0,0,nullptr);
#endif
        wchar_t title[64]{},unit[16]{},value[64]{};
        for(unsigned j=0;j<63&&p.title[j];++j)title[j]=static_cast<wchar_t>(p.title[j]);
        for(unsigned j=0;j<15&&p.unit[j];++j)unit[j]=static_cast<wchar_t>(p.unit[j]);
        const double physical=plain(p,n);
        if(p.logarithmic&&physical>=1000)std::swprintf(value,64,L"%.2f kHz",physical/1000.);
        else std::swprintf(value,64,L"%.2f %ls",physical,unit);
#ifdef FORGE_HYBRID_LAYOUT
        const auto* shortTitle=std::wcschr(title,L' ');shortTitle=shortTitle?shortTitle+1:title;
        if(std::strcmp(p.unit,"ratio")==0)std::swprintf(value,64,L"%.0f%%",physical*100.);
        labels_.draw(dc,shortTitle,12,FW_BOLD,cx-half,captionY+dy,2*half,captionHeight,white);
        labels_.draw(dc,value,14,FW_BOLD,cx-half,230+dy,2*half,20,green);
#else
        labels_.draw(dc,title,13,FW_BOLD,cx-84,78+dy,168,19,white);
        labels_.draw(dc,value,15,FW_BOLD,cx-84,265+dy,168,24,green);
#endif
    }
#if defined(FORGE_GENERIC_LAYOUT)
    labels_.draw(dc,L"GENERATED ORIGINAL DSP  /  DEV",12,FW_NORMAL,20,H-61,W-40,19,muted,DT_LEFT);
#elif defined(FORGE_LIVE_LAYOUT)
    labels_.draw(dc,L"21 AUTOMATABLE CONTROLS  /  ORIGINAL EQ, COMP & COLOR",12,FW_NORMAL,20,H-61,W-40,19,muted,DT_LEFT);
#elif defined(FORGE_HYBRID_LAYOUT)
    labels_.draw(dc,L"FIXED RESEARCH:  TPT EQ / LUT COMP / ADAA COLOR",12,FW_NORMAL,20,459,W-40,22,muted,DT_LEFT);
#endif
    labels_.draw(dc,W<600?L"DRAG / SCROLL / RESET: 2X":L"DRAG / SCROLL  |  DOUBLE-CLICK TO RESET",11,FW_NORMAL,20,H-42,W-220,27,muted,DT_LEFT);
    labels_.draw(dc,L"JUCE-FREE VST3",11,FW_NORMAL,W-190,H-42,170,27,muted,DT_RIGHT);
    SetMapMode(dc,MM_TEXT);SetWindowOrgEx(dc,0,0,nullptr);SetViewportOrgEx(dc,0,0,nullptr);
    BitBlt(screen,0,0,width,height,dc,0,0,SRCCOPY);
}
FUnknown* createController(void*){return static_cast<IEditController*>(new Controller());}
} // namespace Skelly::ForgeInteractive

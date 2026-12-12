#include "spectacle.h"
#ifdef DEMO_EMBEDDED
#define Display RastaDisplay
#include <esp_heap_caps.h>
#endif
#if defined(DEMO_EMBEDDED) || defined(DEMO_WEB)
#include "color_logo_svg.h"
#endif
#include "rasta.h"
#include "kehmra.h"
#include <tinyxml2.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {
constexpr float PI=3.14159265358979323846f;
struct Point {float x,y;};
struct RGB {float r,g,b;};
RGB mix(RGB a,RGB b,float t){return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};}
RGB color(const char* s){
    unsigned c=s && *s=='#'?std::strtoul(s+1,nullptr,16):0;
    return {float((c>>16)&255),float((c>>8)&255),float(c&255)};
}
uint32_t rgba(RGB c){
    auto b=[](float v){return uint32_t(std::clamp(v,0.f,255.f)+.5f);};
    return b(c.r)<<24 | b(c.g)<<16 | b(c.b)<<8 | 255u;
}
struct HueRotation {
    float cosine,sine_weight,amount;
    explicit HueRotation(float t):cosine(std::cos(.55f*t)),
        sine_weight(.577350269f*std::sin(.55f*t)),amount(.65f+.25f*std::sin(t*.19f)){}
    RGB apply(RGB c)const{
        float l=(c.r+c.g+c.b)/3;
        RGB h={l+(c.r-l)*cosine+(c.g-c.b)*sine_weight,
               l+(c.g-l)*cosine+(c.b-c.r)*sine_weight,
               l+(c.b-l)*cosine+(c.r-c.g)*sine_weight};
        return mix(c,h,amount);
    }
};
static uint16_t rgb565_pack(uint32_t c){return uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));}
struct Stop {float offset;RGB c;};
struct Gradient {
    bool radial=false;
    float x1=0,y1=0,x2=1,y2=0,cx=0,cy=0,r=1,fx=0,fy=0;
    std::vector<Stop> stops;
#ifdef SPECTACLE_CARDPUTER
    // Twelve gradients: smaller palettes save about 63 KiB of internal RAM.
    static constexpr int LUT=128;
#else
    static constexpr int LUT=1024;
#endif
    std::unique_ptr<uint32_t,decltype(&std::free)> palette{nullptr,&std::free};
    std::unique_ptr<uint16_t,decltype(&std::free)> palette565{nullptr,&std::free};
    std::unique_ptr<uint16_t,decltype(&std::free)> row565{nullptr,&std::free};
    static void* hot_alloc(size_t bytes){
#ifdef DEMO_EMBEDDED
        if(auto p=heap_caps_malloc(bytes,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT))return p;
#endif
        return std::malloc(bytes);
    }
    std::unique_ptr<uint16_t,decltype(&std::free)> positions{nullptr,&std::free};
    int cache_w=0,cache_axis=0; // 1: column, 2: row, 3: full surface
    static unsigned index(float t){return unsigned(std::clamp(t,0.f,1.f)*LUT+.5f);}
    float ax=0,ay=0,bias=0;
    void prepare(float scale,float ox,float oy){
        float dx=x2-x1,dy=y2-y1;
        float den=std::max(dx*dx+dy*dy,1e-8f);
        ax=dx/(scale*den);ay=dy/(scale*den);
        bias=(-ox/scale-x1)*dx/den+(-oy/scale-y1)*dy/den;
    }
    bool update(const HueRotation& hue){
        if(!palette)palette.reset(static_cast<uint32_t*>(hot_alloc((LUT+1)*sizeof(uint32_t))));
        if(!palette565)palette565.reset(static_cast<uint16_t*>(hot_alloc((LUT+1)*sizeof(uint16_t))));
        if(!palette || !palette565)return false;
        auto store=[&](int i,RGB c){
            palette.get()[i]=rgba(c);
            palette565.get()[i]=rgb565_pack(palette.get()[i]);
        };
        int i=0;
        RGB left{255,255,255};
        if(!stops.empty()){
            left=hue.apply(stops.front().c);
            for(;i<=LUT && float(i)/LUT<=stops.front().offset;++i)store(i,left);
            for(size_t j=1;j<stops.size();++j){
                const float offset=stops[j-1].offset,end=stops[j].offset;
                const float width=std::max(end-offset,1e-8f);
                const RGB right=hue.apply(stops[j].c);
                for(;i<=LUT && float(i)/LUT<=end;++i)
                    store(i,mix(left,right,(float(i)/LUT-offset)/width));
                left=right;
            }
        }
        for(;i<=LUT;++i)store(i,left);
        if(row565)for(int x=0;x<cache_w;++x)row565.get()[x]=palette565.get()[positions.get()[x]];
        return true;
    }
    uint32_t lookup(float t)const{return palette?palette.get()[index(t)]:0xffffffffu;}
    float screen_position(int x,int y,float inv,float ox,float oy)const{
        return radial?position((x-ox)*inv,(y-oy)*inv):ax*x+ay*y+bias;
    }
    void cache(int w,int h,bool portrait,float scale,float ox,float oy){
        const int pw=portrait?h:w,ph=portrait?w:h;
        const float dx=portrait?-ay:ax,dy=portrait?ax:ay;
        cache_axis=!radial && dy==0?1:!radial && dx==0?2:3;
        cache_w=pw;
        size_t count=cache_axis==1?size_t(pw):cache_axis==2?size_t(ph):size_t(pw)*ph;
#ifdef DEMO_EMBEDDED
        positions.reset(static_cast<uint16_t*>(cache_axis!=3?hot_alloc(count*sizeof(uint16_t)):heap_caps_malloc(count*sizeof(uint16_t),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
        positions.reset(static_cast<uint16_t*>(std::malloc(count*sizeof(uint16_t))));
#endif
        if(!positions)return;
        if(cache_axis==1)row565.reset(static_cast<uint16_t*>(hot_alloc(count*sizeof(uint16_t))));
        const float inv=1/scale;
        for(int py=0;py<(cache_axis==1?1:ph);++py)
            for(int px=0;px<(cache_axis==2?1:pw);++px){
                int x=portrait?py:px,y=portrait?h-1-px:py;
                size_t i=cache_axis==1?size_t(px):cache_axis==2?size_t(py):size_t(py)*pw+px;
                positions.get()[i]=uint16_t(index(screen_position(x,y,inv,ox,oy)));
            }
    }
    uint32_t cached(int x,int y)const{
        size_t i=cache_axis==1?size_t(x):cache_axis==2?size_t(y):size_t(y)*cache_w+x;
        return palette?palette.get()[positions.get()[i]]:0xffffffffu;
    }
    float position(float x,float y)const{
        float t=0;
        if(radial){
            float dx=x-fx,dy=y-fy,ox=fx-cx,oy=fy-cy;
            float a=dx*dx+dy*dy,b=ox*dx+oy*dy,c=ox*ox+oy*oy-r*r;
            float q=b*b-a*c;
            if(a>1e-8f && q>=0){float lambda=(-b+std::sqrt(q))/a;if(lambda>0)t=1/lambda;}
        }else{
            float dx=x2-x1,dy=y2-y1;
            t=((x-x1)*dx+(y-y1)*dy)/std::max(dx*dx+dy*dy,1e-8f);
        }
        return std::clamp(t,0.f,1.f);
    }
    RGB sample(float t)const{
        if(stops.empty())return {255,255,255};
        if(t<=stops.front().offset)return stops.front().c;
        for(size_t i=1;i<stops.size();++i)if(t<=stops[i].offset){
            auto a=stops[i-1],b=stops[i];
            return mix(a.c,b.c,(t-a.offset)/std::max(b.offset-a.offset,1e-8f));
        }
        return stops.back().c;
    }
};
struct Command {char kind;Point p[3];};
struct Shape {
    std::vector<Command> cmds;
    bool circle=false,evenodd=false;
    Point center{};float radius=0;
    RGB solid{};std::string gradient;
};
bool path(const char* s,std::vector<Command>& out){
    if(!s)return false;
    auto skip=[&]{while(*s && (std::isspace(static_cast<unsigned char>(*s))||*s==','))++s;};
    auto number=[&](float& x){skip();char* e=nullptr;x=std::strtof(s,&e);if(e==s)return false;s=e;return std::isfinite(x);};
    char op=0;
    while(true){
        skip();if(!*s)return !out.empty();
        if(std::isalpha(static_cast<unsigned char>(*s)))op=*s++;
        Command c{};c.kind=op;
        int n=op=='C'?3:op=='M'||op=='L'?1:op=='Z'?0:-1;
        if(n<0)return false;
        for(int i=0;i<n;++i)if(!number(c.p[i].x)||!number(c.p[i].y))return false;
        out.push_back(c);
        if(op=='M')op='L';else if(op=='Z')op=0;
    }
}
// KEHMRA blends white coverage against a transparent virtual surface.
// Each path is filled once per pixel by its scanline coverage rasterizer.
// Return transparent for coverage reads; composite the emitted alpha onto
// the actual RGB565 frame in SVG painting order.
class Surface final:public Display {
    int w,h;
    bool portrait;
    uint16_t* data=nullptr;
    const Gradient* gradient=nullptr;
    uint32_t solid=0;
    float inv=1,ox=0,oy=0;
    bool use_cache=true;
    bool fast565=true;
    Spectacle::Clock clock=nullptr;
    uint64_t span_us=0;
    int first_row=0,end_row=0;
    void include_row(int y){first_row=std::min(first_row,y);end_row=std::max(end_row,y+1);}
    static uint16_t pack(uint32_t c){
        return uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));
    }
    uint32_t shade(int x,int y)const{
        if(!gradient)return solid;
        if(use_cache && gradient->positions)return gradient->cached(x,y);
        if(portrait){int px=x;x=y;y=w-1-px;}
        return gradient->lookup(gradient->radial?
            gradient->position((x-ox)*inv,(y-oy)*inv):
            gradient->ax*x+gradient->ay*y+gradient->bias);
    }
public:
    Surface(int w,int h,bool portrait):Display(w,h,PixelFormat::RGBA8888),w(w),h(h),portrait(portrait){}
    void begin(uint16_t* out,float scale,float x,float y){
        data=out;inv=1/scale;ox=x;oy=y;first_row=h;end_row=0;
    }
    Spectacle::FrameInfo frame_info(uint16_t background) const {
        return {background,std::min(first_row,end_row),end_row};
    }
    void paint(const Gradient* g,uint32_t c){gradient=g;solid=c;}
    void enable_cache(bool enabled){use_cache=enabled;}
    void enable_fast565(bool enabled){fast565=enabled;}
    void profile(Spectacle::Clock c){clock=c;span_us=0;}
    uint64_t span_time()const{return span_us;}
    void set_pixel(int x,int y,uint32_t c)override{
        if(x<0||x>=w||y<0||y>=h)return;
        unsigned a=c&255;if(!a)return;
        include_row(y);
        auto& dst=data[size_t(y)*w+x];
        uint32_t p=shade(x,y);
        if(a==255){dst=pack(p);return;}
        unsigned r=(dst>>11)&31,g=(dst>>5)&63,b=dst&31;
        r=(r<<3)|(r>>2);g=(g<<2)|(g>>4);b=(b<<3)|(b>>2);
        unsigned ia=255-a;
        r=(((p>>24)*a+r*ia+127)/255);
        g=((((p>>16)&255)*a+g*ia+127)/255);
        b=((((p>>8)&255)*a+b*ia+127)/255);
        dst=uint16_t((r>>3)<<11|(g>>2)<<5|(b>>3));
    }
    uint32_t get_pixel(int,int)const override{return 0;}
    const void* pixels()const override{return nullptr;}
    void fill_span(int x,int y,int n,uint32_t c)override{
        struct Timer {Spectacle::Clock clock;uint64_t& total;uint64_t start;~Timer(){if(clock)total+=clock()-start;}} timer{clock,span_us,clock?clock():0};
        if(y<0||y>=h||n<=0)return;
        int a=std::max(0,x),b=std::min(w,x+n);
        if(a>=b)return;
        if((c&255)!=255){for(int i=a;i<b;++i)set_pixel(i,y,c);return;}
        include_row(y);
        auto dst=data+size_t(y)*w+a;
        if(!gradient){std::fill(dst,dst+(b-a),pack(solid));return;}
        if(!gradient->radial && (portrait?gradient->ay:gradient->ax)==0){
            std::fill(dst,dst+(b-a),pack(shade(a,y)));return;
        }
        if(fast565 && use_cache && gradient->positions && gradient->palette565 && gradient->palette){
            const auto* colors=gradient->palette565.get();
            if(gradient->row565){
                std::memcpy(dst,gradient->row565.get()+a,size_t(b-a)*sizeof *dst);
                return;
            }
            const auto* indices=gradient->positions.get()+(gradient->cache_axis==1?0:size_t(y)*gradient->cache_w)+a;
            for(int i=a;i<b;++i)*dst++=colors[*indices++];
            return;
        }
        for(int i=a;i<b;++i)*dst++=pack(shade(i,y));
    }
    void clear(uint32_t c)override{std::fill(data,data+size_t(w)*h,pack(c));}
};
}
struct Spectacle::Impl {
    int w,h;bool portrait;Surface surface;Kehmra vector;
    std::vector<Shape> shapes;std::map<std::string,Gradient> gradients;
    bool ready=false;
    float scale,ox,oy;
    Impl(int width,int height,bool rotate):w(width),h(height),portrait(rotate),surface(rotate?h:w,rotate?w:h,rotate),vector(surface){
        if(vector.status()!=KehmraStatus::ok)return;
        tinyxml2::XMLDocument doc;
#if defined(DEMO_EMBEDDED) || defined(DEMO_WEB)
        if(doc.Parse(color_logo_svg,sizeof(color_logo_svg)-1)!=tinyxml2::XML_SUCCESS)return;
#else
        if(doc.LoadFile(COLOR_LOGO_PATH)!=tinyxml2::XML_SUCCESS)return;
#endif
        auto root=doc.RootElement();if(!root)return;
        auto defs=root->FirstChildElement("defs");if(!defs)return;
        for(auto g=defs->FirstChildElement();g;g=g->NextSiblingElement()){
            const char* id=g->Attribute("id");if(!id)continue;
            Gradient v;v.radial=std::strcmp(g->Name(),"radialGradient")==0;
            v.x1=g->FloatAttribute("x1");v.y1=g->FloatAttribute("y1");
            v.x2=g->FloatAttribute("x2",1);v.y2=g->FloatAttribute("y2");
            v.cx=g->FloatAttribute("cx");v.cy=g->FloatAttribute("cy");v.r=g->FloatAttribute("r",1);
            v.fx=g->FloatAttribute("fx",v.cx);v.fy=g->FloatAttribute("fy",v.cy);
            for(auto stop=g->FirstChildElement("stop");stop;stop=stop->NextSiblingElement("stop"))
                v.stops.push_back({stop->FloatAttribute("offset"),color(stop->Attribute("stop-color"))});
            gradients.emplace(id,std::move(v));
        }
        for(auto el=root->FirstChildElement();el;el=el->NextSiblingElement()){
            std::string tag=el->Name();if(tag=="defs")continue;
            Shape s;const char* fill=el->Attribute("fill");if(!fill)return;
            std::string f=fill;
            if(f.rfind("url(#",0)==0 && f.back()==')'){
                s.gradient=f.substr(5,f.size()-6);if(!gradients.count(s.gradient))return;
            }else s.solid=color(fill);
            const char* rule=el->Attribute("fill-rule");s.evenodd=rule&&std::strcmp(rule,"evenodd")==0;
            if(tag=="circle"){s.circle=true;s.center={el->FloatAttribute("cx"),el->FloatAttribute("cy")};s.radius=el->FloatAttribute("r");}
            else if(tag=="path"){if(!path(el->Attribute("d"),s.cmds))return;}
            else return;
            shapes.push_back(std::move(s));
        }
        // Keep the entire artwork on screen, with a small margin for motion.
        scale=std::min(w/1040.f,h/1000.f)*.94f;
        ox=w*.5f-743.f*scale;oy=h*.5f-512.f*scale;
        for(auto& entry:gradients){
            entry.second.prepare(scale,ox,oy);
#if defined(SPECTACLE_POSITION_CACHE)
            entry.second.cache(w,h,portrait,scale,ox,oy);
#endif
        }
        ready=!shapes.empty();
    }
    Point warp(Point p,float t)const{
        // A shared smooth vector field: coincident points stay coincident.
        float x=p.x,y=p.y;
        float dx=25*std::sin(y*.012f+t*.85f)+12*std::sin(x*.018f-y*.008f-t*.61f);
        float dy=20*std::sin(x*.011f-t*.76f)+13*std::sin(y*.016f+x*.005f+t*.53f);
        float breath=1+.025f*std::sin(t*.7f);
        Point q={ox+(743+(x-743)*breath+dx)*scale,oy+(512+(y-512)*breath+dy)*scale};
        return portrait?Point{float(h)-q.y,q.x}:q;
    }
    void shape(const Shape& s,float t,Spectacle::Timing& result,Spectacle::Clock clock){
        uint64_t start=clock?clock():0;
        vector.begin_path();
        auto move=[&](Point p){p=warp(p,t);vector.move_to(p.x,p.y);};
        auto line=[&](Point p){p=warp(p,t);vector.line_to(p.x,p.y);};
        auto cubic=[&](Point a,Point b,Point c){a=warp(a,t);b=warp(b,t);c=warp(c,t);vector.cubic_to(a.x,a.y,b.x,b.y,c.x,c.y);};
        if(s.circle){
            // Four cubic arcs; their anchors and handles deform just like paths.
            float x=s.center.x,y=s.center.y,r=s.radius,k=r*.55228475f;
            move({x+r,y});cubic({x+r,y+k},{x+k,y+r},{x,y+r});
            cubic({x-k,y+r},{x-r,y+k},{x-r,y});
            cubic({x-r,y-k},{x-k,y-r},{x,y-r});
            cubic({x+k,y-r},{x+r,y-k},{x+r,y});vector.close_path();
        }else for(auto& c:s.cmds){
            if(c.kind=='M')move(c.p[0]);else if(c.kind=='L')line(c.p[0]);
            else if(c.kind=='C')cubic(c.p[0],c.p[1],c.p[2]);else vector.close_path();
        }
        KehmraPaint paint;paint.fill=0xffffffff;paint.rule=s.evenodd?FillRule::evenodd:FillRule::nonzero;
        if(clock)result.geometry+=clock()-start;
        start=clock?clock():0;
        vector.draw_path(paint);
        if(clock)result.raster+=clock()-start;
    }
    bool frame(float t,uint16_t* out,Spectacle::Timing* timing,Spectacle::Clock clock,Spectacle::Clear clear,
               Spectacle::FrameInfo* info){
        Spectacle::Timing result{};
        auto now=[&](){return clock?clock():uint64_t(0);};
        auto start=now();
        // Deep, slowly breathing background. Use original gradients on every shape.
        RGB bg=mix({5,5,16},{22,5,32},.5f+.5f*std::sin(t*.22f));
        surface.begin(out,scale,ox,oy);
        uint32_t packed=rgba(bg);
        uint16_t rgb565=uint16_t(((packed>>16)&0xf800)|((packed>>13)&0x07e0)|((packed>>11)&0x001f));
        if(!clear || !clear(rgb565))surface.clear(packed);
#ifdef SPECTACLE_SPAN_PROFILE
        surface.profile(clock);
#else
        surface.profile(nullptr);
#endif
        result.clear+=now()-start;
        start=now();
        const HueRotation hue(t);
#ifndef SPECTACLE_FLAT
        for(auto& entry:gradients)if(!entry.second.update(hue))return false;
#endif
        result.gradient+=now()-start;
        for(auto& s:shapes){
            start=now();
            const Gradient* g=s.gradient.empty()?nullptr:&gradients.at(s.gradient);
#ifdef SPECTACLE_FLAT
            surface.paint(nullptr,rgba(hue.apply(g?g->sample(.5f):s.solid)));
#else
            surface.paint(g,g?0:rgba(hue.apply(s.solid)));
#endif
            shape(s,t,result,clock);
            if(vector.status()!=KehmraStatus::ok)return false;
            result.vector+=now()-start; // includes direct gradient shading
        }
        result.spans=surface.span_time();
        result.convert=0;
        if(timing)*timing=result;
        if(info)*info=surface.frame_info(rgb565);
        return true;
    }
};
Spectacle::Spectacle(int w,int h,bool portrait):impl(new Impl(w,h,portrait)){}
Spectacle::~Spectacle(){delete impl;}
bool Spectacle::valid()const{return impl->ready;}
void Spectacle::enable_position_cache(bool enabled){impl->surface.enable_cache(enabled);}
void Spectacle::enable_fast565(bool enabled){impl->surface.enable_fast565(enabled);}
bool Spectacle::frame(double seconds,uint16_t* output,Timing* timing,Clock clock,Clear clear,FrameInfo* info){
    return valid()&&output&&impl->frame(float(seconds),output,timing,clock,clear,info);
}

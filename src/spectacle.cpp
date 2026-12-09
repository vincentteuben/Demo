#include "spectacle.h"
#ifdef DEMO_EMBEDDED
#define Display RastaDisplay
#include <esp_heap_caps.h>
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
RGB fade(RGB c,float t){
    // Smooth hue rotation with a small luminance modulation; no random jumps.
    float a=0.55f*t, co=std::cos(a),si=std::sin(a);
    float l=(c.r+c.g+c.b)/3;
    float k=.577350269f*si;
    RGB h={l+(c.r-l)*co+(c.g-c.b)*k,
           l+(c.g-l)*co+(c.b-c.r)*k,
           l+(c.b-l)*co+(c.r-c.g)*k};
    return mix(c,h,.65f+.25f*std::sin(t*.19f));
}
struct Stop {float offset;RGB c;};
struct Gradient {
    bool radial=false;
    float x1=0,y1=0,x2=1,y2=0,cx=0,cy=0,r=1,fx=0,fy=0;
    std::vector<Stop> stops;
    static constexpr int LUT=1024;
    std::vector<uint32_t> palette;
    float ax=0,ay=0,bias=0;
    void prepare(float scale,float ox,float oy){
        float dx=x2-x1,dy=y2-y1;
        float den=std::max(dx*dx+dy*dy,1e-8f);
        ax=dx/(scale*den);ay=dy/(scale*den);
        bias=(-ox/scale-x1)*dx/den+(-oy/scale-y1)*dy/den;
    }
    void update(float time){
        Gradient g;g.stops=stops;
        palette.resize(LUT+1);
        for(auto& stop:g.stops)stop.c=fade(stop.c,time);
        for(int i=0;i<=LUT;++i)palette[i]=rgba(g.sample(float(i)/LUT));
    }
    uint32_t lookup(float t)const{return palette[int(std::clamp(t,0.f,1.f)*LUT+.5f)];}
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
class Surface final:public Display {
    int w,h;
public:
    uint32_t* data;
    size_t count;
    std::vector<int> left,right;
    bool track;
    int top,bottom;
    Surface(int w,int h,bool track=false):Display(w,h,PixelFormat::RGBA8888),w(w),h(h),data(nullptr),count(size_t(w)*h),left(h,w),right(h,0),track(track),top(h),bottom(0){
#ifdef DEMO_EMBEDDED
        data=static_cast<uint32_t*>(heap_caps_calloc(count,sizeof(uint32_t),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
        data=static_cast<uint32_t*>(std::calloc(count,sizeof(uint32_t)));
#endif
    }
    ~Surface() override {std::free(data);}
    bool valid()const{return data!=nullptr;}
    void mark(int x,int y,int end){
        if(!track)return;
        left[y]=std::min(left[y],x);right[y]=std::max(right[y],end);
        top=std::min(top,y);bottom=std::max(bottom,y+1);
    }
    void reset_mask(){
        for(int y=top;y<bottom;++y){
            if(left[y]<right[y])std::fill(data+size_t(y)*w+left[y],data+size_t(y)*w+right[y],0u);
            left[y]=w;right[y]=0;
        }
        top=h;bottom=0;
    }
    void set_pixel(int x,int y,uint32_t c)override{if(x>=0&&x<w&&y>=0&&y<h){data[size_t(y)*w+x]=c;mark(x,y,x+1);}}
    uint32_t get_pixel(int x,int y)const override{return x>=0&&x<w&&y>=0&&y<h?data[size_t(y)*w+x]:0;}
    const void* pixels()const override{return nullptr;} // numeric access only
    void fill_span(int x,int y,int n,uint32_t c)override{
        if(y<0||y>=h||n<=0)return;
        int a=std::max(0,x),b=std::min(w,x+n);
        if(a<b){std::fill(data+size_t(y)*w+a,data+size_t(y)*w+b,c);mark(a,y,b);}
    }
    void clear(uint32_t c)override{std::fill(data,data+count,c);}
};
}
struct Spectacle::Impl {
    int w,h;Surface mask;Kehmra vector;Surface canvas;Rasta raster;
    std::vector<Shape> shapes;std::map<std::string,Gradient> gradients;
    bool ready=false;
    float scale,ox,oy;
    Impl(int width,int height):w(width),h(height),mask(w,h,true),vector(mask),canvas(w,h),raster(canvas){
        if(!mask.valid() || !canvas.valid() || vector.status()!=KehmraStatus::ok)return;
        tinyxml2::XMLDocument doc;
#ifdef DEMO_EMBEDDED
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
        for(auto& entry:gradients)entry.second.prepare(scale,ox,oy);
        ready=!shapes.empty();
    }
    Point warp(Point p,float t)const{
        // A shared smooth vector field: coincident points stay coincident.
        float x=p.x,y=p.y;
        float dx=25*std::sin(y*.012f+t*.85f)+12*std::sin(x*.018f-y*.008f-t*.61f);
        float dy=20*std::sin(x*.011f-t*.76f)+13*std::sin(y*.016f+x*.005f+t*.53f);
        float breath=1+.025f*std::sin(t*.7f);
        return {ox+(743+(x-743)*breath+dx)*scale,oy+(512+(y-512)*breath+dy)*scale};
    }
    void shape(const Shape& s,float t){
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
        vector.draw_path(paint);
    }
    bool frame(float t,uint16_t* out,Spectacle::Timing* timing,Spectacle::Clock clock){
        Spectacle::Timing result{};
        auto now=[&](){return clock?clock():uint64_t(0);};
        auto start=now();
        // Deep, slowly breathing background. Use original gradients on every shape.
        RGB bg=mix({5,5,16},{22,5,32},.5f+.5f*std::sin(t*.22f));
        raster.clear(rgba(bg));
        result.clear+=now()-start;
        start=now();
        for(auto& entry:gradients)entry.second.update(t);
        result.gradient+=now()-start;
        for(auto& s:shapes){
            start=now();mask.reset_mask();shape(s,t);
            result.vector+=now()-start;
            start=now();
            if(vector.status()!=KehmraStatus::ok)return false;
            const Gradient* g=s.gradient.empty()?nullptr:&gradients.at(s.gradient);
            const uint32_t solid=rgba(fade(s.solid,t));
            for(int y=mask.top;y<mask.bottom;++y)for(int x=mask.left[y];x<mask.right[y];++x){
                size_t i=size_t(y)*w+x;
                unsigned alpha=mask.data[i]&255;if(!alpha)continue;
                uint32_t packed=g?g->lookup(g->radial?g->position((x-ox)/scale,(y-oy)/scale):g->ax*x+g->ay*y+g->bias):solid;
                if(alpha==255){canvas.data[i]=packed;continue;}
                RGB c={float(packed>>24),float((packed>>16)&255),float((packed>>8)&255)};
                {
                    uint32_t d=canvas.data[i];RGB base={float(d>>24),float((d>>16)&255),float((d>>8)&255)};
                    c=mix(base,c,alpha/255.f);
                }
                canvas.data[i]=rgba(c);
            }
            result.gradient+=now()-start;
        }
        start=now();
        for(size_t i=0;i<canvas.count;++i){
            uint32_t c=canvas.data[i];out[i]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));
        }
        result.convert=now()-start;
        if(timing)*timing=result;
        return true;
    }
};
Spectacle::Spectacle(int w,int h):impl(new Impl(w,h)){}
Spectacle::~Spectacle(){delete impl;}
bool Spectacle::valid()const{return impl->ready;}
bool Spectacle::frame(double seconds,uint16_t* output,Timing* timing,Clock clock){return valid()&&output&&impl->frame(float(seconds),output,timing,clock);}

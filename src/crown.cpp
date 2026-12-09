#include "crown.h"
#ifdef DEMO_EMBEDDED
#define Display RastaDisplay
#include "crown_svg.h"
#include <esp_heap_caps.h>
#else
#include <fstream>
#include <iterator>
#endif
#include "kehmra.h"
#include "rasta.h"
#include "system_font.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <memory>

namespace {
// RASTA text uses logical coordinates on the final RGB565 frame.
class CaptionDisplay final : public Display {
    int w,h;
    bool portrait;
    uint16_t* data;
    size_t index(int x,int y) const {
        return portrait?size_t(x)*h+(h-1-y):size_t(y)*w+x;
    }
public:
    CaptionDisplay(int width,int height,bool rotate,uint16_t* output):
        Display(width,height,PixelFormat::RGBA8888),w(width),h(height),portrait(rotate),data(output){}
    void set_pixel(int x,int y,uint32_t c) override{
        if(x<0||x>=w||y<0||y>=h)return;
        data[index(x,y)]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));
    }
    uint32_t get_pixel(int x,int y) const override{
        if(x<0||x>=w||y<0||y>=h)return 0;
        const unsigned c=data[index(x,y)],r=c>>11,g=(c>>5)&63,b=c&31;
        return ((r<<3|r>>2)<<24)|((g<<2|g>>4)<<16)|((b<<3|b>>2)<<8)|255u;
    }
    const void* pixels() const override{return nullptr;}
};
class CrownDisplay final : public Display {
    int w,h;
    uint8_t* data;
public:
    CrownDisplay(int width,int height):Display(width,height,PixelFormat::RGBA8888),w(width),h(height),
#ifdef DEMO_EMBEDDED
        data(static_cast<uint8_t*>(heap_caps_malloc(size_t(w)*h*4,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT))){}
#else
        data(static_cast<uint8_t*>(std::malloc(size_t(w)*h*4))){}
#endif
    ~CrownDisplay() override {std::free(data);}
    bool valid() const{return data!=nullptr;}
    const void* pixels() const override{return data;}
    void set_pixel(int x,int y,uint32_t c) override{
        if(x<0||x>=w||y<0||y>=h)return;
        auto p=data+4*(size_t(y)*w+x);
        p[0]=c>>24;p[1]=c>>16;p[2]=c>>8;p[3]=c;
    }
    uint32_t get_pixel(int x,int y) const override{
        if(x<0||x>=w||y<0||y>=h)return 0;
        auto p=data+4*(size_t(y)*w+x);
        return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
    }
    void clear(uint32_t c) override{
        if(c==0xffffffffu)std::fill(data,data+size_t(w)*h*4,uint8_t(255));
        else Display::clear(c);
    }
};
}
struct Crown::Impl {
    int w,h,side;
    bool portrait;
    CrownDisplay surface;
    Kehmra renderer;
    std::string svg;
    size_t first=0,last=0;
    bool ready=false;
    Impl(int width,int height,bool rotate):w(width),h(height),side(std::max(1,std::min(w,h)*3/4)),
        portrait(rotate),surface(side,side),renderer(surface){
#ifdef DEMO_EMBEDDED
        svg.assign(crown_svg,sizeof(crown_svg)-1);
#else
        std::ifstream in(CROWN_PATH,std::ios::binary);
        svg.assign(std::istreambuf_iterator<char>(in),{});
#endif
        // Inkscape editor metadata is not part of KEHMRA's drawing subset.
        const auto named=svg.find("<sodipodi:namedview");
        if(named!=std::string::npos){
            const auto end=svg.find("/>",named);
            if(end==std::string::npos)return;
            svg.erase(named,end+2-named);
        }
        auto root=svg.find("<svg");
        if(root==std::string::npos)return;
        auto attr=svg.find("viewBox=\"",root);
        if(attr==std::string::npos)return;
        first=attr+9;last=svg.find('"',first);
        ready=last!=std::string::npos && surface.valid() && renderer.status()==KehmraStatus::ok;
    }
    bool frame(double t,uint16_t* output){
        // Animate the SVG viewport: slow breathing, preserving the original path and colors.
        const double extent=122.50537*(1.08+0.025*std::sin(t*.7));
        const double x=(122.50537-extent)*.5+1.5*std::sin(t*.53);
        const double y=(122.5051-extent)*.5+1.2*std::sin(t*.67);
        char view[128];
        std::snprintf(view,sizeof view,"%.7f %.7f %.7f %.7f",x,y,extent,extent);
        std::string animated=svg;
        animated.replace(first,last-first,view);
        surface.clear(0xffffffffu);
        const auto status=renderer.render_svg(animated.data(),animated.size());
        if(status!=KehmraStatus::ok){std::printf("Crown SVG status: %d\n",int(status));return false;}
        std::fill(output,output+size_t(w)*h,uint16_t(0xffff));
        const int ox=(w-side)/2,oy=(h-side)/2;
        const auto* src=static_cast<const uint8_t*>(surface.pixels());
        for(int sy=0;sy<side;++sy)for(int sx=0;sx<side;++sx){
            const auto* p=src+4*(size_t(sy)*side+sx);
            const uint16_t color=uint16_t((p[0]>>3)<<11|(p[1]>>2)<<5|(p[2]>>3));
            const int px=ox+sx,py=oy+sy;
            output[portrait?size_t(px)*h+(h-1-py):size_t(py)*w+px]=color;
        }
        CaptionDisplay captions(w,h,portrait,output);
        Rasta text(captions);
        const int unit=std::max(1,h/180);
        auto centered=[&](const char* label,int y,int scale,uint32_t color){
            text.text((w-text.text_width(label,font_system,scale))/2,y,label,color,font_system,scale);
        };
        Kehmra lettering(captions);
        const float size=float(unit*10);
        if(lettering.text((w-Kehmra::text_width("KEHMRA",size))*.5f,
                          oy+side+unit*9,"KEHMRA",size)!=KehmraStatus::ok)return false;
        centered("Vector graphics / RASTA text / RAITH display",
                 oy+side+unit*11,std::max(1,unit/2),0x555555ffu);
        return true;
    }
};
Crown::Crown(int w,int h,bool portrait):impl(new Impl(w,h,portrait)){}
Crown::~Crown(){delete impl;}
bool Crown::valid() const{return impl->ready;}
bool Crown::frame(double seconds,uint16_t* output){return valid()&&output&&impl->frame(seconds,output);}

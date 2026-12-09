#include "logo.h"
#ifdef DEMO_EMBEDDED
#define Display RastaDisplay
#include "logo_svg.h"
#endif
#include "rasta.h"
#include "kehmra.h"
#include <vector>
#ifndef DEMO_EMBEDDED
#include <fstream>
#include <iterator>
#include <string>
#endif
#ifdef DEMO_EMBEDDED
#include <Arduino.h>
#include <cstring>
#endif
class LogoDisplay final : public Display {
    #ifdef DEMO_EMBEDDED
    uint8_t* data;
#else
    std::vector<uint8_t> data;
#endif
public:
    LogoDisplay(): Display(LOGO_W, LOGO_H, PixelFormat::RGBA8888), data(
#ifdef DEMO_EMBEDDED
        static_cast<uint8_t*>(ps_malloc(LOGO_W*LOGO_H*4))
#else
        LOGO_W*LOGO_H*4
#endif
    ) {}
#ifdef DEMO_EMBEDDED
    ~LogoDisplay() override { free(data); }
    bool valid() const { return data != nullptr; }
#endif
    void set_pixel(int x,int y,uint32_t c) override {
        if(x<0 || y<0 || x>=LOGO_W || y>=LOGO_H) return;
        auto p=&data[4*(y*LOGO_W+x)];
        p[0]=c>>24; p[1]=c>>16; p[2]=c>>8; p[3]=c;
    }
    uint32_t get_pixel(int x,int y) const override {
        if(x<0 || y<0 || x>=LOGO_W || y>=LOGO_H) return 0;
        auto p=&data[4*(y*LOGO_W+x)];
        return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
    }
    const void* pixels() const override { 
#ifdef DEMO_EMBEDDED
        return data;
#else
        return data.data();
#endif
     }
};
bool render_logo(uint16_t* output) {
    if(!output) return false;
#ifndef DEMO_EMBEDDED
    std::ifstream file(LOGO_PATH);
    if(!file || !output) return false;
    const std::string svg((std::istreambuf_iterator<char>(file)), {});
    #endif
    LogoDisplay display;
#ifdef DEMO_EMBEDDED
    if(!display.valid()) return false;
#endif
    Rasta raster(display);
    raster.clear(0xffffffffu);
    Kehmra vector(display);
    #ifdef DEMO_EMBEDDED
    if(vector.render_svg(embedded_svg,sizeof(embedded_svg)-1)!=KehmraStatus::ok) return false;
#else
    if(vector.render_svg(svg.data(),svg.size())!=KehmraStatus::ok) return false;
#endif
    for(int y=0;y<LOGO_H;++y) for(int x=0;x<LOGO_W;++x) {
        uint32_t c=display.get_pixel(x,y);
        output[y*LOGO_W+x]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));
    }
    return true;
}

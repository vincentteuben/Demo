#include "logo.h"
#include "rasta.h"
#include "kehmra.h"
#include <vector>
#include <fstream>
#include <iterator>
#include <string>
class LogoDisplay final : public Display {
    std::vector<uint8_t> data;
public:
    LogoDisplay(): Display(LOGO_W, LOGO_H, PixelFormat::RGBA8888), data(LOGO_W*LOGO_H*4) {}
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
    const void* pixels() const override { return data.data(); }
};
bool render_logo(uint16_t* output) {
    std::ifstream file(LOGO_PATH);
    if(!file || !output) return false;
    const std::string svg((std::istreambuf_iterator<char>(file)), {});
    LogoDisplay display;
    Rasta raster(display);
    raster.clear(0xffffffffu);
    Kehmra vector(display);
    if(vector.render_svg(svg.data(),svg.size())!=KehmraStatus::ok) return false;
    for(int y=0;y<LOGO_H;++y) for(int x=0;x<LOGO_W;++x) {
        uint32_t c=display.get_pixel(x,y);
        output[y*LOGO_W+x]=uint16_t(((c>>16)&0xf800)|((c>>13)&0x07e0)|((c>>11)&0x001f));
    }
    return true;
}

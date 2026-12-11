// Same pipeline as src/spectacle_main.cpp, without SDL or browser drawing.
#include "raith.h"
#include "spectacle.h"
#include "show.h"
#include <cmath>
static constexpr int W=1280,H=720;
static uint8_t bytes[W*H*2];
static uint16_t native[W*H];
static Framebuffer display(W,H,bytes);
static Spectacle* spectacle=nullptr;
extern "C" {
int demo_width(){return W;}
int demo_height(){return H;}
const void* demo_pixels(){return display.pixels();}
int demo_init(){
    if(!spectacle)spectacle=new Spectacle(W,H);
    return spectacle->valid()?0:1;
}
int demo_original_frame(double seconds){
    if(!spectacle||!std::isfinite(seconds)||seconds<0||seconds>86400)return 1;
    if(!spectacle->frame(seconds,native))return 2;
    display.blit_rgb565(0,0,W,H,native);
    return 0;
}
}

extern "C" {
int demo_duration(){return Show::duration;}
int demo_chapter(double seconds){
    if(!std::isfinite(seconds)||seconds<0||seconds>86400)return -1;
    return int(std::fmod(seconds,double(Show::duration)))/Show::chapter_seconds;
}
int demo_frame(double seconds){
    if(!spectacle||!std::isfinite(seconds)||seconds<0||seconds>86400)return 1;
    if(!Show::frame(*spectacle,seconds,native))return 2;
    display.blit_rgb565(0,0,W,H,native);
    return 0;
}
}

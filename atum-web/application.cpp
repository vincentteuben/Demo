// The original Spectacle renderer, compiled as a separate application.
// Native-word artwork is handed to RAITH; no RAITH or ATUM code is linked here.
#include "spectacle.h"
#include "show.h"
#include <cmath>

static uint16_t artwork[Show::W*Show::H];
static Spectacle* spectacle=nullptr;
extern "C" {
int demo_width(){return Show::W;}
int demo_height(){return Show::H;}
const void* demo_pixels(){return artwork;}
int demo_init(){
    if(!spectacle)spectacle=new Spectacle(Show::W,Show::H);
    return spectacle->valid()?0:1;
}
int demo_original_frame(double seconds){
    if(!spectacle||!std::isfinite(seconds)||seconds<0||seconds>86400)return 1;
    return spectacle->frame(seconds,artwork)?0:2;
}
int demo_duration(){return Show::duration;}
int demo_chapter(double seconds){
    if(!std::isfinite(seconds)||seconds<0||seconds>86400)return -1;
    return int(std::fmod(seconds,double(Show::duration)))/Show::chapter_seconds;
}
int demo_frame(double seconds){
    if(!spectacle||!std::isfinite(seconds)||seconds<0||seconds>86400)return 1;
    return Show::frame(*spectacle,seconds,artwork)?0:2;
}
}

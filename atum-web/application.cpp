// The original Spectacle renderer, compiled as a separate application.
// Native-word artwork is handed to RAITH; no RAITH or ATUM code is linked here.
#include "spectacle.h"
#include "show.h"
#include <cmath>
#include "irie.h"

// Original 150 BPM score; IRIE produces all PCM. Each beat is seekable.
static int16_t pcm[19200];

static uint16_t artwork[Show::W*Show::H];
static Spectacle* spectacle=nullptr;
extern "C" {
int demo_audio_rate(){return 48000;}
int demo_audio_count(){return 19200;}
const void* demo_audio_beat(int beat){
    if(beat<0||!Irie::init(48000,4))return nullptr;
    static const uint8_t melody[]={69,72,76,74,67,71,74,76,65,69,72,74,67,71,74,71};
    const uint8_t root=uint8_t(33+(beat/8)%4*2), lead=melody[beat%16];
    Irie::set_patch(0);Irie::note_on(root,115);
    Irie::set_patch(2);Irie::note_on(root+12,65);
    Irie::set_patch(1);Irie::note_on(lead,45);
    Irie::render(pcm,7200);
    Irie::note_off(lead);Irie::note_off(root);Irie::note_off(root+12);
    Irie::set_patch(2);Irie::note_on(root,100);
    Irie::set_patch(0);Irie::note_on(melody[(beat+1)%16],70);
    Irie::render(pcm+7200,10200);
    Irie::note_off(root);Irie::note_off(melody[(beat+1)%16]);
    Irie::render(pcm+17400,1800);
    return pcm;
}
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

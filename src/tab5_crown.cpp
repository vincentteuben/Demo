#include <M5Unified.h>
#include "tab5_framebuffer.h"
#include "crown.h"
#include <esp_timer.h>
#include <new>
static constexpr int W=1280,H=720;
static Tab5Framebuffer* display=nullptr;
static Crown* crown=nullptr;
static uint16_t* frame=nullptr;
static int64_t start,last;
static unsigned frames=0;
void setup(){
    M5.begin(M5.config());
    Serial.begin(115200);
    M5.Display.setRotation(1);
    display=new(std::nothrow) Tab5Framebuffer();
    if(!display||!display->valid()){Serial.println("Framebuffer unavailable");return;}
    frame=display->begin_native_frame();
    crown=new(std::nothrow) Crown(W,H,true);
    if(!frame||!crown||!crown->valid()){Serial.println("Crown unavailable");return;}
    start=last=esp_timer_get_time();
}
void loop(){
    if(!display||!frame||!crown||!crown->valid()){delay(100);return;}
    M5.update();
    if(!crown->frame(double(esp_timer_get_time()-start)/1e6,frame)){
        Serial.println("Crown render failed");delete crown;crown=nullptr;return;
    }
    display->end_native_frame();
    if(display->present()!=ESP_OK){Serial.println("Present failed");delay(100);return;}
    ++frames;
    auto now=esp_timer_get_time();
    if(now-last>=1000000){Serial.printf("Crown: %.2f FPS\n",frames*1e6/double(now-last));frames=0;last=now;}
    yield();
}

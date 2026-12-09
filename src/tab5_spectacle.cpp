#include <M5Unified.h>
#include "tab5_framebuffer.h"
#include "spectacle.h"
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <new>

static constexpr int W=1280,H=720;
static Tab5Framebuffer* display=nullptr;
static Spectacle* show=nullptr;
static uint16_t* frame=nullptr;
static int64_t start=0,last=0;
static uint64_t render_us=0,blit_us=0,present_us=0;
static unsigned frames=0;
static Spectacle::Timing totals{};
static uint64_t clock_us(){return uint64_t(esp_timer_get_time());}

void setup(){
    M5.begin(M5.config());
    Serial.begin(115200);
    M5.Display.setRotation(1);
    Serial.printf("Organic Spectacle: free PSRAM %lu bytes\n",(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    display=new(std::nothrow) Tab5Framebuffer();
    if(!display || !display->valid()){
        Serial.println("RAITH framebuffer unavailable");delete display;display=nullptr;return;
    }
    frame=static_cast<uint16_t*>(heap_caps_aligned_alloc(128,size_t(W)*H*2,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if(!frame){Serial.println("RGB565 frame allocation failed");return;}
    show=new(std::nothrow) Spectacle(W,H);
    if(!show || !show->valid()){Serial.println("Spectacle allocation or SVG parsing failed");delete show;show=nullptr;return;}
    Serial.println(display->rotation_active()?"PPA SRM registered":"PPA SRM unavailable");
    start=last=esp_timer_get_time();
    Serial.printf("Ready: %dx%d | free PSRAM %lu bytes\n",W,H,(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
void loop(){
    if(!display || !frame || !show){delay(100);return;}
    M5.update();
    int64_t a=esp_timer_get_time();
    Spectacle::Timing timing{};
    if(!show->frame(double(a-start)/1e6,frame,&timing,clock_us)){
        Serial.println("KEHMRA render failed");delete show;show=nullptr;return;
    }
    int64_t b=esp_timer_get_time();
    display->blit_rgb565(0,0,W,H,frame);
    int64_t c=esp_timer_get_time();
    if(display->present()!=ESP_OK){Serial.println("RAITH present failed");delay(100);return;}
    int64_t d=esp_timer_get_time();
    totals.clear+=timing.clear;totals.vector+=timing.vector;totals.gradient+=timing.gradient;totals.convert+=timing.convert;
    render_us+=b-a;blit_us+=c-b;present_us+=d-c;++frames;
    if(d-last>=1000000){
        Serial.printf("Spectacle: %.2f FPS | render %.2f ms | blit %.2f ms | present %.2f ms\n",
            frames*1e6/double(d-last),render_us/1000.0/frames,blit_us/1000.0/frames,present_us/1000.0/frames);
        Serial.printf("  clear %.2f | vector %.2f | gradient %.2f | convert %.2f ms | SRM %s\n",
            totals.clear/1000.0/frames,totals.vector/1000.0/frames,totals.gradient/1000.0/frames,totals.convert/1000.0/frames,
            display->rotation_active()?"available":"fallback");
        totals={};frames=0;render_us=blit_us=present_us=0;last=d;
    }
    yield();
}

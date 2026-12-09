#include <M5Unified.h>
#include "tab5_framebuffer.h"
#include "spectacle.h"
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <new>
#ifndef KEHMRA_AA_GRID
#define KEHMRA_AA_GRID 6
#endif

static constexpr int W=1280,H=720;
static Tab5Framebuffer* display=nullptr;
static Spectacle* show=nullptr;
static uint16_t* frame=nullptr;
static int64_t start=0,last=0;
static uint64_t render_us=0,blit_us=0,present_us=0;
static unsigned frames=0;
static bool pipeline=false;
static Spectacle::Timing totals{};
static bool hardware_clear(uint16_t c){return display->clear_native_frame(c);}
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
    frame=display->begin_native_frame();
    if(!frame){Serial.println("RGB565 frame allocation failed");return;}
    show=new(std::nothrow) Spectacle(W,H,true);
    if(!show || !show->valid()){Serial.println("Spectacle allocation or SVG parsing failed");delete show;show=nullptr;return;}
    Serial.printf("Native portrait rendering | AA %dx%d\n",KEHMRA_AA_GRID,KEHMRA_AA_GRID);
#ifdef SPECTACLE_FLAT
    Serial.println("Benchmark: flat colors");
#else
    Serial.println("Benchmark: animated gradients");
#endif
#ifdef SPECTACLE_SPAN_PROFILE
    Serial.println("Span profiling enabled");
#endif
#ifdef SPECTACLE_AUTO_BENCH
    // Identical 30 frames in both modes. Keep display work in both tests.
    for(int mode=0;mode<3;++mode){
        show->enable_position_cache(mode!=0);
        show->enable_fast565(mode==2);
        uint64_t render=0,present=0;
        for(int i=0;i<32;++i){
            M5.update();
            auto a=esp_timer_get_time();
            if(!show->frame(double(i%30)/10.0,frame,nullptr,nullptr,hardware_clear)){
                Serial.println("Benchmark render failed");delete show;show=nullptr;return;
            }
            auto b=esp_timer_get_time();
            display->end_native_frame();
            if(display->present()!=ESP_OK){
                Serial.println("Benchmark present failed");delete show;show=nullptr;return;
            }
            auto c=esp_timer_get_time();
            // The first two iterations warm the renderer and are excluded.
            if(i>=2){render+=b-a;present+=c-b;}
            yield();
        }
        Serial.printf("BENCH AA3 O3 mode=%s | %.2f FPS | render %.2f ms | present %.2f ms\n",
            mode==0?"uncached":mode==1?"cached RGBA":"cached RGB565",30e6/double(render+present),render/30000.0,present/30000.0);
    }
    show->enable_position_cache(true);
    show->enable_fast565(true);
    // Compare steady-state presentation modes with identical animation frames.
    double rates[3]={0,0,0};
    const unsigned pauses[]={0,80,200};
    for(int mode=0;mode<3;++mode){
        if(mode && !display->enable_native_pipeline(16384,pauses[mode])){
            Serial.println("BENCH pipeline unavailable; using synchronous presentation");break;
        }
        uint64_t render=0,submit=0;
        auto begin=esp_timer_get_time();
        bool ok=true;
        for(int i=0;i<30;++i){
            frame=display->begin_native_frame();
            auto a=esp_timer_get_time();
            if(!show->frame(double(i)/10.0,frame,nullptr,nullptr,hardware_clear)){ok=false;break;}
            auto b=esp_timer_get_time();
            esp_err_t err;
            if(mode)err=display->submit_native_frame();
            else {display->end_native_frame();err=display->present();}
            auto c=esp_timer_get_time();
            if(err!=ESP_OK){ok=false;break;}
            render+=b-a;submit+=c-b;
            yield();
        }
        if(mode && display->drain_native_pipeline()!=ESP_OK)ok=false;
        auto end=esp_timer_get_time();
        if(ok){
            rates[mode]=30e6/double(end-begin);
            Serial.printf("BENCH pipeline=%s pause=%u us | %.2f FPS | render %.2f ms | submit %.2f ms\n",
                mode?"ON":"OFF",pauses[mode],rates[mode],render/30000.0,submit/30000.0);
        } else Serial.println("BENCH presentation failed");
        if(mode)display->disable_native_pipeline();
        if(!ok)break;
    }
    // FPS alone cannot certify DSI scanout health. Keep the known-good path.
    pipeline=false;
    Serial.println("Paced modes are experimental; check DSI log for underruns. Live uses synchronous presentation.");
    Serial.printf("Benchmark complete; live pipeline %s\n",pipeline?"ON":"OFF");
    frame=display->begin_native_frame();
#endif
    start=last=esp_timer_get_time();
    Serial.printf("Ready: %dx%d | free PSRAM %lu bytes\n",W,H,(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
void loop(){
    if(!display || !frame || !show){delay(100);return;}
    M5.update();
    frame=display->begin_native_frame();
    int64_t a=esp_timer_get_time();
    Spectacle::Timing timing{};
    if(!show->frame(double(a-start)/1e6,frame,&timing,clock_us,hardware_clear)){
        Serial.println("KEHMRA render failed");delete show;show=nullptr;return;
    }
    int64_t b=esp_timer_get_time();
    if(!pipeline)display->end_native_frame();
    int64_t c=esp_timer_get_time();
    auto err=pipeline?display->submit_native_frame():display->present();
    if(err!=ESP_OK){Serial.println("RAITH present failed; stopping pipeline");display->disable_native_pipeline();pipeline=false;delay(100);return;}
    int64_t d=esp_timer_get_time();
    totals.geometry+=timing.geometry;totals.raster+=timing.raster;totals.spans+=timing.spans;
    totals.clear+=timing.clear;totals.vector+=timing.vector;totals.gradient+=timing.gradient;totals.convert+=timing.convert;
    render_us+=b-a;blit_us+=c-b;present_us+=d-c;++frames;
    if(d-last>=1000000){
        Serial.printf("Spectacle: %.2f FPS | render %.2f ms | blit %.2f ms | present %.2f ms\n",
            frames*1e6/double(d-last),render_us/1000.0/frames,blit_us/1000.0/frames,present_us/1000.0/frames);
        Serial.printf("  clear %.2f | vector %.2f | gradient %.2f | convert %.2f ms | SRM %s\n",
            totals.clear/1000.0/frames,totals.vector/1000.0/frames,totals.gradient/1000.0/frames,totals.convert/1000.0/frames,
            "bypassed");
        Serial.printf("  geometry %.2f | raster+shade %.2f | opaque spans %.2f (0 if disabled) ms | clear %s | present %s\n",
            totals.geometry/1000.0/frames,totals.raster/1000.0/frames,totals.spans/1000.0/frames,
            display->ppa_active()?"PPA":"CPU",pipeline?"dual-core":display->last_present_dma()?"AXI GDMA":"CPU memcpy");
        totals={};frames=0;render_us=blit_us=present_us=0;last=d;
    }
    yield();
}

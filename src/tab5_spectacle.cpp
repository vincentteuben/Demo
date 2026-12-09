#include <M5Unified.h>
#include "tab5_framebuffer.h"
#include "spectacle.h"
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <cstring>
#include <new>
#ifndef KEHMRA_AA_GRID
#define KEHMRA_AA_GRID 6
#endif

static constexpr int W=1280,H=720;
static Tab5Framebuffer* display=nullptr;
static Spectacle* show=nullptr;
static uint16_t* frame=nullptr;
static int64_t start=0,last=0;
static uint64_t render_us=0,present_us=0,max_frame_us=0,presented_bytes=0;
static unsigned frames=0;
static Spectacle::Timing totals{};
static Spectacle::FrameInfo previous{};
static bool have_previous=false,partial_rows=false;
static bool can_reuse_background(uint16_t color){
    return partial_rows && have_previous && previous.background==color;
}
static bool hardware_clear(uint16_t color){
    if(can_reuse_background(color))
        return display->clear_native_rows(color,previous.first_row,previous.end_row);
    return display->clear_native_frame(color);
}
static esp_err_t present(const Spectacle::FrameInfo& current){
    if(can_reuse_background(current.background)){
        display->end_native_rows(std::min(previous.first_row,current.first_row),
                                 std::max(previous.end_row,current.end_row));
    }else{
        display->end_native_frame();
    }
    const auto status=display->present();
    previous=current;
    have_previous=status==ESP_OK;
    return status;
}
static uint64_t clock_us(){return uint64_t(esp_timer_get_time());}

#ifdef SPECTACLE_VERIFY_SCANOUT
static bool verify_scanout(){
    constexpr size_t bytes=size_t(W)*H*sizeof(uint16_t);
    auto expected=static_cast<uint16_t*>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!expected)return false;
    const auto* panel=static_cast<const lgfx::Panel_DSI*>(M5.Display.panel());
    const void* scanout=panel->config_detail().buffer;
    have_previous=false;
    partial_rows=true;
    bool saw_partial=false,saw_background_change=false,match=true;
    for(int i=0;i<30 && match;++i){
        const double seconds=double(i)/10.0;
        Spectacle::FrameInfo current;
        match=show->frame(seconds,expected) &&
              show->frame(seconds,frame,nullptr,nullptr,hardware_clear,&current);
        if(match){
            saw_background_change|=have_previous && previous.background!=current.background;
            match=present(current)==ESP_OK && std::memcmp(frame,expected,bytes)==0 &&
                  std::memcmp(scanout,expected,bytes)==0;
            saw_partial|=display->presented_bytes()<bytes;
        }
        if(!match)Serial.printf("RGB565 readback mismatch at frame %d\n",i);
        yield();
    }
    free(expected);
    return match && saw_partial && saw_background_change;
}
#endif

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
#ifdef SPECTACLE_VERIFY_SCANOUT
    if(!verify_scanout()){
        Serial.println("RGB565 staging and DSI readback: FAIL");delete show;show=nullptr;return;
    }
    Serial.println("RGB565 staging and DSI readback: PASS (30 frames)");
#endif
#ifdef SPECTACLE_AUTO_BENCH
    for(int mode=0;mode<4;++mode){
        show->enable_position_cache(mode!=0);
        show->enable_fast565(mode>=2);
        partial_rows=mode==3;
        have_previous=false;
        uint64_t render=0,transfer=0,bytes=0;
        for(int i=0;i<32;++i){
            M5.update();
            Spectacle::FrameInfo info;
            auto a=esp_timer_get_time();
            if(!show->frame(double(i%30)/10.0,frame,nullptr,nullptr,hardware_clear,&info)){
                Serial.println("Benchmark render failed");delete show;show=nullptr;return;
            }
            auto b=esp_timer_get_time();
            if(present(info)!=ESP_OK){
                Serial.println("Benchmark present failed");delete show;show=nullptr;return;
            }
            auto c=esp_timer_get_time();
            // The first two iterations warm the renderer and are excluded.
            if(i>=2){render+=b-a;transfer+=c-b;bytes+=display->presented_bytes();}
            yield();
        }
        Serial.printf("BENCH AA3 O3 mode=%s | %.2f FPS | render %.2f ms | present %.2f ms | %lu bytes/frame\n",
            mode==0?"uncached":mode==1?"cached RGBA":mode==2?"cached RGB565":"cached RGB565 + partial rows",
            30e6/double(render+transfer),render/30000.0,transfer/30000.0,(unsigned long)(bytes/30));
    }
    show->enable_position_cache(true);
    show->enable_fast565(true);
    Serial.println("Benchmark complete; live animation with position cache and partial rows");
#endif
    start=last=esp_timer_get_time();
    Serial.printf("Ready: %dx%d | CPU %u MHz | free PSRAM %lu bytes | free internal %lu bytes\n",
        W,H,getCpuFrequencyMhz(),(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
        (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
}
void loop(){
    if(!display || !frame || !show){delay(100);return;}
    M5.update();
    int64_t a=esp_timer_get_time();
    Spectacle::Timing timing{};
    Spectacle::FrameInfo info;
    if(!show->frame(double(a-start)/1e6,frame,&timing,clock_us,hardware_clear,&info)){
        Serial.println("KEHMRA render failed");delete show;show=nullptr;return;
    }
    int64_t b=esp_timer_get_time();
    if(present(info)!=ESP_OK){Serial.println("RAITH present failed");delay(100);return;}
    int64_t d=esp_timer_get_time();
    totals.geometry+=timing.geometry;totals.raster+=timing.raster;totals.spans+=timing.spans;
    totals.clear+=timing.clear;totals.vector+=timing.vector;totals.gradient+=timing.gradient;totals.convert+=timing.convert;
    render_us+=b-a;present_us+=d-b;++frames;
    max_frame_us=std::max(max_frame_us,uint64_t(d-a));
    presented_bytes+=display->presented_bytes();
    if(d-last>=1000000){
        Serial.printf("Spectacle: %.2f FPS | render %.2f ms | present %.2f ms | max frame %.2f ms | %lu bytes/frame\n",
            frames*1e6/double(d-last),render_us/1000.0/frames,present_us/1000.0/frames,
            max_frame_us/1000.0,(unsigned long)(presented_bytes/frames));
        Serial.printf("  clear %.2f | vector %.2f | gradient %.2f | convert %.2f ms | SRM %s\n",
            totals.clear/1000.0/frames,totals.vector/1000.0/frames,totals.gradient/1000.0/frames,totals.convert/1000.0/frames,
            "bypassed");
        Serial.printf("  geometry %.2f | raster+shade %.2f | opaque spans %.2f (0 if disabled) ms | clear %s | present %s\n",
            totals.geometry/1000.0/frames,totals.raster/1000.0/frames,totals.spans/1000.0/frames,
            display->ppa_active()?"PPA":"CPU",display->last_present_dma()?"AXI GDMA":"CPU memcpy");
        totals={};frames=0;render_us=present_us=max_frame_us=presented_bytes=0;last=d;
    }
    yield();
}

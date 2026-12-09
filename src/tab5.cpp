#include <M5Unified.h>
#include "animation.h"
#include "tab5_framebuffer.h"
#include <esp_timer.h>
static constexpr int W=1280,H=720;
static Tab5Framebuffer* direct=nullptr;
static Framebuffer* fallback=nullptr;
static uint16_t* sprite=nullptr;
static Animation animation;
static uint32_t previous;
static uint64_t clock_us(){return uint64_t(esp_timer_get_time());}
static void report(const char* s){Serial.print(s);}
static Profiler profiler(clock_us,report);
static bool ppa_was_active=false;
static uint32_t last_stats=0;
void setup(){
    M5.begin(M5.config());
    Serial.begin(115200);
    M5.Display.setRotation(1);
    if(M5.Display.width()!=W || M5.Display.height()!=H){
        Serial.println("Unexpected display resolution");return;
    }
    sprite=static_cast<uint16_t*>(ps_malloc(LOGO_W*LOGO_H*2));
    if(!sprite || !render_logo(sprite)){
        Serial.println("Sprite allocation or SVG rendering failed");
        free(sprite);sprite=nullptr;return;
    }
    direct=new Tab5Framebuffer();
    if(!direct->valid()){
        delete direct;direct=nullptr;
        auto buffer=static_cast<uint8_t*>(ps_malloc(W*H*2));
        if(!buffer){Serial.println("Fallback framebuffer allocation failed");return;}
        fallback=new Framebuffer(W,H,buffer);
        M5.Display.setSwapBytes(true);
        Serial.println("RAITH fallback: pushImage");
    } else {
        Serial.println("RAITH staged DSI framebuffer / incremental tiles");
        Serial.println(direct->ppa_active()?"PPA fill enabled":"PPA unavailable: CPU fill");
    }
    ppa_was_active=direct && direct->ppa_active();
    previous=millis();
}
void loop(){
    if(!direct && !fallback){delay(100);return;}
    profiler.begin();
    M5.update();
    uint32_t now=millis();
    double dt=(now-previous)*0.001;previous=now;
    // Keep animation speed based on elapsed time; bound long stalls.
    if(dt>0.1)dt=0.1;
    profiler.end(Profiler::Hardware);
    if(direct){
        animation.frame(*direct,sprite,dt,profiler);
        if(ppa_was_active && !direct->ppa_active()){
            Serial.println("PPA rejected fill: switched to CPU fallback");
            ppa_was_active=false;
        }
        if(direct->present()!=ESP_OK){
            Serial.println("DSI cache flush failed");delay(100);
        }
    } else {
        animation.frame(*fallback,sprite,dt,profiler);
        M5.Display.startWrite();
        M5.Display.pushImage(0,0,W,H,reinterpret_cast<const uint16_t*>(fallback->pixels()));
        M5.Display.endWrite();
    }
    profiler.end(Profiler::Transfer);
    delay(1);
    profiler.end(Profiler::Delay);
    profiler.finish();
    if(direct && uint32_t(now-last_stats)>=1000){
        last_stats=now;
        Serial.printf("Dirty tiles: %u | copied: %lu / 1843200 bytes\n",direct->presented_tiles(),(unsigned long)direct->presented_bytes());
    }
}

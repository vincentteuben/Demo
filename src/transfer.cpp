#include <M5Unified.h>
#include <esp_timer.h>
#include <esp_cache.h>
#include <lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>
#include <cstring>

static constexpr int W=1280,H=720;
static constexpr size_t N=W*H, Bytes=N*2;
static uint16_t *native,*swapped;
static uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff};
static void pattern(int frame){
    for(int y=0;y<H;++y) for(int x=0;x<W;++x){
        uint16_t c=colors[((x/(W/4))+frame)%4];
        native[y*W+x]=c;
        swapped[y*W+x]=uint16_t((c<<8)|(c>>8));
    }
}
static void run(int mode,const char* name){
    uint64_t sum=0,lo=UINT64_MAX,hi=0;
    for(int i=0;i<6;++i){
        pattern(i);
        M5.Display.waitDMA();
        auto start=esp_timer_get_time();
        M5.Display.startWrite();
        M5.Display.setSwapBytes(mode==0);
        if(mode==2) M5.Display.pushImageDMA(0,0,W,H,native);
        else M5.Display.pushImage(0,0,W,H,mode==0?swapped:native);
        M5.Display.waitDMA();
        M5.Display.endWrite();
        M5.Display.waitDisplay();
        uint64_t us=esp_timer_get_time()-start;
        if(i){sum+=us;if(us<lo)lo=us;if(us>hi)hi=us;}
    }
    double ms=sum/5000.0;
    Serial.printf("%s: avg %.3f ms | min %.3f | max %.3f | %.2f MB/s\n",name,ms,lo/1000.,hi/1000.,Bytes/ms/1000.);
}
static void direct(){
    // Physical framebuffer is portrait; this test measures raw memory copy,
    // not logical landscape rotation. Use solid alternating colors.
    auto panel=static_cast<lgfx::Panel_DSI*>(M5.Display.panel());
    const auto& cfg=panel->config_detail();
    if(!cfg.buffer || cfg.buffer_length<Bytes){
        Serial.println("D: skipped (no accessible full-size DSI framebuffer)");
        return;
    }
    uint64_t sum=0,lo=UINT64_MAX,hi=0;
    for(int i=0;i<6;++i){
        memset(native,(i&1)?0xff:0,Bytes);
        auto start=esp_timer_get_time();
        memcpy(cfg.buffer,native,Bytes);
        esp_err_t err=esp_cache_msync(cfg.buffer,Bytes,ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
        uint64_t us=esp_timer_get_time()-start;
        if(err!=ESP_OK){Serial.printf("D cache sync error: %d\n",int(err));return;}
        if(i){sum+=us;if(us<lo)lo=us;if(us>hi)hi=us;}
        delay(30);
    }
    double ms=sum/5000.0;
    Serial.printf("D raw memcpy + cache flush: avg %.3f ms | min %.3f | max %.3f | %.2f MB/s\n",ms,lo/1000.,hi/1000.,Bytes/ms/1000.);
}
void setup(){
    M5.begin(M5.config());
    Serial.begin(115200);
    if(M5.Display.width()!=W || M5.Display.height()!=H) M5.Display.setRotation(1);
    native=static_cast<uint16_t*>(ps_malloc(Bytes));
    swapped=static_cast<uint16_t*>(ps_malloc(Bytes));
}
void loop(){
    if(!native || !swapped || M5.Display.width()!=W || M5.Display.height()!=H){Serial.println("Allocation/resolution failure");delay(2000);return;}
    Serial.println("\n--- TAB5 FULL FRAME TRANSFER ---");
    Serial.printf("Resolution: %dx%d | bytes: %lu | rotation: %u\n",W,H,(unsigned long)Bytes,(unsigned)M5.Display.getRotation());
    run(0,"A swapped pushImage");
    run(1,"B native pushImage");
    run(2,"C native pushImageDMA");
    direct();
    M5.Display.setSwapBytes(false);
    delay(2000);
}

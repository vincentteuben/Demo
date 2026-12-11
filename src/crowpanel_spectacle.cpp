// Original Organic Spectacle, with the CrowPanel RGB565 presenter.
// ATUM and RAITH are optional only for the isolated LCD diagnostic build.
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#include <algorithm>
#include <cstring>
#include <new>
#include "spectacle.h"
#ifdef CROWPANEL_ATUM
#include "target/esp32s3/bootloader.h"
#include "raith_kernel.h"
#include "crowpanel_raith_image.h"
#endif

namespace {
constexpr int W=800,H=480;
constexpr size_t COUNT=size_t(W)*H,BYTES=COUNT*2;
esp_lcd_panel_handle_t panel=nullptr;
uint16_t* artwork=nullptr;
Spectacle* show=nullptr;
int64_t start=0,last=0;
uint64_t render_us=0,present_us=0;
unsigned frames=0;
bool ready=false;
#ifdef CROWPANEL_ATUM
uint8_t* pixels=nullptr;
constexpr uint32_t image_address=1024;
#endif

bool check(esp_err_t err,const char* operation){
    if(err==ESP_OK)return true;
    Serial.printf("%s | FAIL | %s\n",operation,esp_err_to_name(err));
    return false;
}

bool present_native(const uint16_t* frame){
    // ESP-IDF 4.4 copies into its own DMA scanout buffer. RGB565 native words.
    return check(esp_lcd_panel_draw_bitmap(panel,0,0,W,H,frame),"LCD present");
}

bool lcd_init(){
    pinMode(2,OUTPUT);digitalWrite(2,LOW);
    // GPIO38 is the display-enable line on CrowPanel revisions that use it.
    pinMode(38,OUTPUT);digitalWrite(38,HIGH);
    esp_lcd_rgb_panel_config_t c{};
    c.clk_src=LCD_CLK_SRC_PLL160M;
    c.data_width=16;
    c.sram_trans_align=64;
    c.psram_trans_align=64;
    c.hsync_gpio_num=39;c.vsync_gpio_num=41;
    c.de_gpio_num=40;c.pclk_gpio_num=0;c.disp_gpio_num=-1;
    const int data[]={8,3,46,9,1,5,6,7,15,16,4,45,48,47,21,14};
    for(unsigned i=0;i<16;++i)c.data_gpio_nums[i]=data[i];
    c.flags.fb_in_psram=1;
    c.timings.pclk_hz=15000000;
    c.timings.h_res=W;c.timings.v_res=H;
    c.timings.hsync_front_porch=8;c.timings.hsync_pulse_width=4;c.timings.hsync_back_porch=43;
    c.timings.vsync_front_porch=8;c.timings.vsync_pulse_width=4;c.timings.vsync_back_porch=12;
    c.timings.flags.pclk_active_neg=1;
    if(!check(esp_lcd_new_rgb_panel(&c,&panel),"LCD create") ||
       !check(esp_lcd_panel_reset(panel),"LCD reset") ||
       !check(esp_lcd_panel_init(panel),"LCD init"))return false;
    digitalWrite(2,HIGH);
    Serial.println("LCD RGB565 | 800x480 | 15 MHz | initialized");
    return true;
}

bool color_test(){
    const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000};
    for(unsigned x=0;x<W;++x){
        const auto color=colors[x*5/W];
        for(unsigned y=0;y<H;++y)artwork[y*W+x]=color;
    }
    if(!present_native(artwork))return false;
    Serial.println("LCD | RGB / white / black bars submitted; inspect panel");
    delay(1800);
    return true;
}

bool render_frame(uint16_t* dst){
    const int64_t a=esp_timer_get_time();
    if(!show->frame(double(a-start)/1e6,dst)){
        Serial.println("SPECTACLE render | FAIL");
        return false;
    }
    render_us+=esp_timer_get_time()-a;
    return true;
}

void report(int64_t a){
    const int64_t now=esp_timer_get_time();
    present_us+=now-a;++frames;
    if(now-last>=1000000){
        Serial.printf("SPECTACLE | %.2f FPS | render %.2f ms | present %.2f ms | PSRAM free %u KiB\n",
            frames*1e6/double(now-last),render_us/1000.0/frames,present_us/1000.0/frames,
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)/1024));
        last=now;frames=0;render_us=present_us=0;
    }
    delay(1);
}
#ifdef CROWPANEL_ATUM
int32_t render(void*,uint16_t* dst,uint32_t w,uint32_t h){
    if(w!=W||h!=H||dst!=artwork)return -1;
    return render_frame(dst)?1:-2;
}
int32_t present(void*,const uint8_t* src,uint32_t w,uint32_t h){
    if(w!=W||h!=H||src!=pixels)return -1;
    const int64_t a=esp_timer_get_time();
    // RAITH's native ABI is big-endian RGB565; LCD requires native words.
    // Reuse the artwork buffer after RAITH has finished reading it.
    for(size_t i=0;i<COUNT;++i)artwork[i]=uint16_t(src[2*i])<<8|src[2*i+1];
    if(!present_native(artwork))return -2;
    report(a);return 0;
}
bool boot_raith(){
    RaithKernelContext ctx{1,W,H,pixels,static_cast<uint32_t>(BYTES),artwork,
                           static_cast<uint32_t>(COUNT),nullptr,render,present};
    Esp32S3Bootloader loader(&ctx);
    if(loader.capacity()<=image_address ||
       sizeof(crowpanel_raith_image)>loader.capacity()-image_address-1)return false;
    for(size_t i=0;i<sizeof(crowpanel_raith_image);++i){
        uint8_t old=0;
        if(!loader.read(image_address+i,&old) ||
           (old!=crowpanel_raith_image[i] && !loader.write(image_address+i,crowpanel_raith_image[i])))return false;
        if((i%16)==15)delay(1);
    }
    Serial.printf("ATUM | booting independent RAITH image | %u bytes\n",
                  static_cast<unsigned>(sizeof(crowpanel_raith_image)));
    int32_t result=-99;
    const bool ok=loader.boot(image_address,&result);
    Serial.printf("RAITH kernel returned | %d | %s\n",int(result),ok?"OK":"FAIL");
    return ok&&result==0;
}
#endif
}
void setup(){
    Serial.begin(115200);
    delay(300);
    Serial.printf("CrowPanel / SPECTACLE | free PSRAM %u KiB\n",
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)/1024));
    if(!psramFound()){Serial.println("PSRAM | FAIL");return;}
    artwork=static_cast<uint16_t*>(heap_caps_malloc(BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!artwork||!lcd_init()||!color_test())return;
#ifdef CROWPANEL_ATUM
    pixels=static_cast<uint8_t*>(heap_caps_malloc(BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!pixels){Serial.println("RAITH framebuffer | allocation FAIL");return;}
#endif
    show=new(std::nothrow) Spectacle(W,H,false);
    if(!show||!show->valid()){Serial.println("SPECTACLE | SVG renderer initialization FAIL");return;}
    show->enable_position_cache(true);
    show->enable_fast565(true);
    start=last=esp_timer_get_time();
    Serial.println("SPECTACLE | original animated SVG / gradients | 800x480 native RGB565 | AA 3x3");
    ready=true;
}
void loop(){
    if(!ready){delay(1000);return;}
#ifdef CROWPANEL_ATUM
    // RAITH owns the running frame loop, not ATUM or Arduino.
    if(!boot_raith())Serial.println("ATUM / RAITH / SPECTACLE | FAIL");
    ready=false;
#else
    if(!render_frame(artwork)){ready=false;return;}
    const int64_t a=esp_timer_get_time();
    if(!present_native(artwork)){ready=false;return;}
    report(a);
#endif
}

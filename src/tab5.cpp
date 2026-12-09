#include <M5Unified.h>
#include "animation.h"
#include <cstring>
static constexpr int W=1280,H=720;
static Framebuffer* display=nullptr;
static uint16_t* sprite=nullptr;
static Animation animation;
static uint32_t previous;
void setup(){
    M5.begin(M5.config());
    Serial.begin(115200);
    if(M5.Display.width()!=W || M5.Display.height()!=H) M5.Display.setRotation(1);
    if(M5.Display.width()!=W || M5.Display.height()!=H) {
        Serial.println("Unexpected display resolution");return;
    }
    auto buffer=static_cast<uint8_t*>(ps_malloc(W*H*2));
    sprite=static_cast<uint16_t*>(ps_malloc(LOGO_W*LOGO_H*2));
    if(!buffer || !sprite || !render_logo(sprite)){
        Serial.println("Framebuffer allocation or SVG rendering failed");
        free(buffer);free(sprite);sprite=nullptr;return;
    }
    display=new Framebuffer(W,H,buffer);
    M5.Display.setSwapBytes(true);
    previous=millis();
}
void loop(){
    if(!display){delay(100);return;}
    M5.update();
    uint32_t now=millis();
    double dt=(now-previous)*0.001;previous=now;
    if(dt>0.1)dt=0.1;
    animation.frame(*display,sprite,dt);
    M5.Display.startWrite();
    M5.Display.pushImage(0,0,W,H,reinterpret_cast<const uint16_t*>(display->pixels()));
    M5.Display.endWrite();
    delay(1);
}

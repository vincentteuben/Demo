#include <SDL3/SDL.h>
#include "raith.h"
#include "logo.h"
#include "animation.h"
#include <algorithm>
#include <cstdio>
static constexpr int W=1280,H=720;
static uint8_t buffer[W*H*2];
static uint16_t native[W*H], sprite[LOGO_W*LOGO_H];
int main() {
    if(!render_logo(sprite)) {std::fprintf(stderr,"KEHMRA logo rendering failed\n");return 1;}
    if(!SDL_Init(SDL_INIT_VIDEO)) return 1;
    auto window=SDL_CreateWindow("RAITH + RASTA + KEHMRA",W,H,0);
    auto renderer=window?SDL_CreateRenderer(window,nullptr):nullptr;
    auto texture=renderer?SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STREAMING,W,H):nullptr;
    if(!texture){std::fprintf(stderr,"%s\n",SDL_GetError());SDL_Quit();return 1;}
    Framebuffer display(W,H,buffer);
    SDL_SetRenderVSync(renderer,1);
    Animation animation;
    auto previous=SDL_GetTicksNS();
    bool running=true;
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e))
            if(e.type==SDL_EVENT_QUIT || (e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_ESCAPE)) running=false;
        if(!running) break;
        auto now=SDL_GetTicksNS();
        double dt=std::min(0.1,double(now-previous)/1e9);previous=now;
        animation.frame(display,sprite,dt);
        for(int i=0;i<W*H;++i) native[i]=(uint16_t(buffer[2*i])<<8)|buffer[2*i+1];
        SDL_UpdateTexture(texture,nullptr,native,W*2);
        SDL_RenderClear(renderer);SDL_RenderTexture(renderer,texture,nullptr,nullptr);SDL_RenderPresent(renderer);
        SDL_Delay(1);
    }
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    return 0;
}

#include <SDL3/SDL.h>
#include "raith.h"
#include "spectacle.h"
#include "show.h"
#include <cstdio>
static constexpr int W=Show::W,H=Show::H;
static uint8_t buffer[W*H*2];
static uint16_t native[W*H];
int main(){
    Spectacle show(W,H);
    if(!show.valid()){std::fprintf(stderr,"Cannot load original KEHMRA color SVG\n");return 1;}
    if(!SDL_Init(SDL_INIT_VIDEO))return 1;
    auto window=SDL_CreateWindow("SPECTACLE COMPLETE",W,H,SDL_WINDOW_FULLSCREEN);
    auto renderer=window?SDL_CreateRenderer(window,nullptr):nullptr;
    auto texture=renderer?SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STREAMING,W,H):nullptr;
    if(!texture){std::fprintf(stderr,"%s\n",SDL_GetError());SDL_Quit();return 1;}
    Framebuffer display(W,H,buffer);
    SDL_SetRenderVSync(renderer,1);
    SDL_SetRenderLogicalPresentation(renderer,W,H,SDL_LOGICAL_PRESENTATION_LETTERBOX);
    auto start=SDL_GetTicksNS(),last=start;unsigned frames=0;bool running=true;
    while(running){
        SDL_Event e;
        while(SDL_PollEvent(&e))
            if(e.type==SDL_EVENT_QUIT||(e.type==SDL_EVENT_KEY_DOWN&&e.key.key==SDLK_ESCAPE))running=false;
        if(!running)break;
        double t=double(SDL_GetTicksNS()-start)/1e9;
        if(!Show::frame(show,t,native)){std::fprintf(stderr,"KEHMRA frame failed\n");break;}
        display.blit_rgb565(0,0,W,H,native);
        for(int i=0;i<W*H;++i)native[i]=(uint16_t(buffer[2*i])<<8)|buffer[2*i+1];
        SDL_UpdateTexture(texture,nullptr,native,W*2);
        SDL_RenderClear(renderer);SDL_RenderTexture(renderer,texture,nullptr,nullptr);SDL_RenderPresent(renderer);
        ++frames;auto now=SDL_GetTicksNS();
        if(now-last>=1000000000ull){std::printf("Spectacle: %.2f FPS\n",frames*1e9/double(now-last));frames=0;last=now;}
    }
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    return 0;
}

// The application and presenter live here, outside the bootloader and kernel.
#include "raith_kernel.h"
#include "spectacle.h"
#include "show.h"
#ifdef ATUM_BURNER_WINDOWS
#include "target/windows/adapter.h"
using Adapter = WindowsBootloader;
#else
#include "target/posix/bootloader.h"
using Adapter = PosixBootloader;
#endif
#ifdef DEMO_SDL
#include <SDL3/SDL.h>
#endif
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <vector>

namespace {
constexpr uint32_t W=Show::W,H=Show::H,COUNT=W*H;
struct Application {
    std::vector<uint8_t> pixels=std::vector<uint8_t>(COUNT*2);
    std::vector<uint16_t> artwork=std::vector<uint16_t>(COUNT);
    std::unique_ptr<Spectacle> show;
    unsigned frames=0;
#ifndef DEMO_SDL
    uint64_t first_hash=0;
    std::set<uint64_t> chapters;
#else
    SDL_Window* window=nullptr;
    SDL_Renderer* renderer=nullptr;
    SDL_Texture* texture=nullptr;
    std::vector<uint16_t> native=std::vector<uint16_t>(COUNT);
    uint64_t start=0,last=0;
    unsigned fps_frames=0, frame_limit=0;
    bool sdl=false;
    ~Application(){
        if(texture)SDL_DestroyTexture(texture);
        if(renderer)SDL_DestroyRenderer(renderer);
        if(window)SDL_DestroyWindow(window);
        if(sdl)SDL_Quit();
    }
#endif
};
int32_t render(void* user,uint16_t* dst,uint32_t w,uint32_t h)
{
    auto& a=*static_cast<Application*>(user);
    if(w!=W||h!=H)return -1;
    if(!a.show){
        a.show.reset(new Spectacle(W,H));
        if(!a.show->valid())return -2;
#ifdef DEMO_SDL
        if(!SDL_Init(SDL_INIT_VIDEO))return -3;
        a.sdl=true;
        a.window=SDL_CreateWindow("ATUM / RAITH / SPECTACLE",W,H,SDL_WINDOW_RESIZABLE);
        a.renderer=a.window?SDL_CreateRenderer(a.window,nullptr):nullptr;
        a.texture=a.renderer?SDL_CreateTexture(a.renderer,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STREAMING,W,H):nullptr;
        if(!a.texture)return -4;
        SDL_SetRenderVSync(a.renderer,1);
        SDL_SetRenderLogicalPresentation(a.renderer,W,H,SDL_LOGICAL_PRESENTATION_LETTERBOX);
        a.start=a.last=SDL_GetTicksNS();
#endif
    }
#ifndef DEMO_SDL
    if(a.frames==30)return 0;
    const unsigned chapter=a.frames/3, sample=a.frames%3;
    const double t=chapter*12+4+(sample==1?.25:0.);
#else
    if(a.frame_limit && a.frames>=a.frame_limit)return 0;
    SDL_Event e;
    while(SDL_PollEvent(&e))
        if(e.type==SDL_EVENT_QUIT||(e.type==SDL_EVENT_KEY_DOWN&&e.key.key==SDLK_ESCAPE))return 0;
    const double t=double(SDL_GetTicksNS()-a.start)/1e9;
#endif
    return Show::frame(*a.show,t,dst)?1:-5;
}
int32_t present(void* user,const uint8_t* src,uint32_t w,uint32_t h)
{
    auto& a=*static_cast<Application*>(user);
    if(w!=W||h!=H)return -1;
#ifndef DEMO_SDL
    uint64_t hash=14695981039346656037ull;
    std::set<uint16_t> colors;
    for(uint32_t i=0;i<COUNT;++i){
        const uint16_t p=uint16_t(src[i*2])<<8|src[i*2+1];
        if(p!=a.artwork[i])return -2;
        hash=(hash^src[i*2])*1099511628211ull;
        hash=(hash^src[i*2+1])*1099511628211ull;
        if(i%8==0)colors.insert(p);
    }
    const unsigned chapter=a.frames/3,sample=a.frames%3;
    if(sample==0){
        const unsigned minimum=(chapter==1||chapter==2||chapter==4||chapter==6)?12:400;
        if(colors.size()<=minimum)return -3;
        a.first_hash=hash;a.chapters.insert(hash);
    }else if(sample==1){if(hash==a.first_hash)return -4;}
    else{
        if(hash!=a.first_hash)return -5;
        std::printf("Chapter %u PASS | exact RGB565 framebuffer; animated; deterministic\n",chapter+1);
    }
#else
    for(uint32_t i=0;i<COUNT;++i)a.native[i]=uint16_t(src[i*2])<<8|src[i*2+1];
    if(!SDL_UpdateTexture(a.texture,nullptr,a.native.data(),W*2)||
       !SDL_RenderClear(a.renderer)||!SDL_RenderTexture(a.renderer,a.texture,nullptr,nullptr)||
       !SDL_RenderPresent(a.renderer))return -6;
    ++a.fps_frames;
    const auto now=SDL_GetTicksNS();
    if(now-a.last>=1000000000ull){
        std::printf("ATUM / RAITH / SPECTACLE %.2f FPS\n",a.fps_frames*1e9/double(now-a.last));
        a.last=now;a.fps_frames=0;
    }
#endif
    ++a.frames;
    return 0;
}
}
int main(int argc,char** argv)
{
    if(argc!=3 && argc!=5){std::fprintf(stderr,"Usage: %s raith.img storage.nv\n",argv[0]);return 1;}
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> image((std::istreambuf_iterator<char>(input)),{});
    if(image.size()<=20)return 2;
    Application app;
#ifdef DEMO_SDL
    if(argc==5){if(std::strcmp(argv[3],"--frames"))return 1;app.frame_limit=std::strtoul(argv[4],nullptr,10);if(!app.frame_limit)return 1;}
#else
    if(argc!=3)return 1;
#endif
    RaithKernelContext ctx{1,W,H,app.pixels.data(),COUNT*2,app.artwork.data(),COUNT,&app,render,present};
    Adapter loader(argv[2],&ctx);
    if(image.size()>loader.capacity())return 3;
    // Install only changed bytes. The public write contract is durable.
    for(uint32_t i=0;i<image.size();++i){
        uint8_t old;
        if(!loader.read(i,&old)||(old!=image[i]&&!loader.write(i,image[i])))return 4;
    }
    std::puts("ATUM | CRC-checked native RAITH kernel boot");
    int32_t result=-99;
    if(!loader.boot(0,&result)||result!=0){std::fprintf(stderr,"BOOT/RAITH FAIL: %d\n",result);return 5;}
#ifndef DEMO_SDL
    if(app.frames!=30||app.chapters.size()!=10)return 6;
#endif
    if(!app.frames)return 7;
    std::printf("ATUM -> RAITH -> SPECTACLE PASS | %u frames\n",app.frames);
    return 0;
}

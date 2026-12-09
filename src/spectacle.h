#pragma once
#include <stdint.h>
class Spectacle {
    struct Impl;
    Impl* impl;
public:
    Spectacle(int w,int h,bool portrait=false);
    ~Spectacle();
    Spectacle(const Spectacle&)=delete;
    Spectacle& operator=(const Spectacle&)=delete;
    bool valid() const;
    void enable_position_cache(bool enabled);
    void enable_fast565(bool enabled);
    struct Timing { uint64_t clear=0, vector=0, gradient=0, convert=0, geometry=0, raster=0, spans=0; };
    struct FrameInfo { uint16_t background=0; int first_row=0, end_row=0; };
    using Clock = uint64_t (*)();
    using Clear = bool (*)(uint16_t);
    bool frame(double seconds,uint16_t* output,Timing* timing=nullptr,Clock clock=nullptr,
               Clear clear=nullptr,FrameInfo* info=nullptr);
};

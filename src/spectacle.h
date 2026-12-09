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
    struct Timing { uint64_t clear=0, vector=0, gradient=0, convert=0; };
    using Clock = uint64_t (*)();
    bool frame(double seconds,uint16_t* output,Timing* timing=nullptr,Clock clock=nullptr);
};

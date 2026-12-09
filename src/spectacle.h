#pragma once
#include <stdint.h>
class Spectacle {
    struct Impl;
    Impl* impl;
public:
    Spectacle(int w,int h);
    ~Spectacle();
    Spectacle(const Spectacle&)=delete;
    Spectacle& operator=(const Spectacle&)=delete;
    bool valid() const;
    bool frame(double seconds,uint16_t* output);
};

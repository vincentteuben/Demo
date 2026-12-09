#pragma once
#include <stdint.h>
class Crown {
    struct Impl;
    Impl* impl;
public:
    Crown(int w,int h,bool portrait=false);
    ~Crown();
    Crown(const Crown&)=delete;
    Crown& operator=(const Crown&)=delete;
    bool valid() const;
    bool frame(double seconds,uint16_t* output);
};

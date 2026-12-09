#pragma once
#include "raith.h"
#include "logo.h"
#include "profiler.h"
class Animation {
    double x=100,y=80,vx=240,vy=170;
    static void bounce(double& p,double& v,double limit,double dt) {
        if(limit<=0){p=0;return;}
        p+=v*dt;
        while(p<0 || p>limit) {
            if(p<0){p=-p;v=-v;}
            if(p>limit){p=2*limit-p;v=-v;}
        }
    }
public:
    void frame(Framebuffer& display,const uint16_t* sprite,double dt,Profiler& profiler) {
        bounce(x,vx,display.get_resolution_x()-LOGO_W,dt);
        bounce(y,vy,display.get_resolution_y()-LOGO_H,dt);
        profiler.end(Profiler::Bounce);
        display.clear(0xffff);
        profiler.end(Profiler::Clear);
        for(int j=0;j<LOGO_H;++j) for(int i=0;i<LOGO_W;++i)
            display.set_pixel(int(x)+i,int(y)+j,sprite[j*LOGO_W+i]);
        profiler.end(Profiler::Sprite);
    }
};

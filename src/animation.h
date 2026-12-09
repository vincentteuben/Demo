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
    template<class Surface>
    void frame(Surface& display,const uint16_t* sprite,double dt,Profiler& profiler) {
        bounce(x,vx,display.get_resolution_x()-LOGO_W,dt);
        bounce(y,vy,display.get_resolution_y()-LOGO_H,dt);
        profiler.end(Profiler::Bounce);
        display.clear(0xffff);
        profiler.end(Profiler::Clear);
        display.blit_rgb565(int(x),int(y),LOGO_W,LOGO_H,sprite);
        profiler.end(Profiler::Sprite);
    }
};

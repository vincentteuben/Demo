#include "spectacle.h"
#define Spectacle ReferenceSpectacle
#include "reference/src/spectacle.h"
#undef Spectacle

#include <algorithm>
#include <cstdio>
#include <vector>

namespace {
constexpr int W=1280,H=720;
Spectacle::FrameInfo previous;
bool have_previous;
int stride;
std::vector<uint16_t> staging(W*H),scanout(W*H),expected(W*H);

bool clear_rows(uint16_t background){
    if(!have_previous || previous.background!=background)return false;
    std::fill(staging.begin()+previous.first_row*stride,
              staging.begin()+previous.end_row*stride,background);
    return true;
}

bool compare_frames(bool portrait,int mode){
    Spectacle candidate(W,H,portrait);
    ReferenceSpectacle reference(W,H,portrait);
    if(!candidate.valid() || !reference.valid())return false;
    candidate.enable_position_cache(mode!=0);
    reference.enable_position_cache(mode!=0);
    candidate.enable_fast565(mode==2);
    reference.enable_fast565(mode==2);
    have_previous=false;
    stride=portrait?H:W;
    const int height=portrait?W:H;
    bool saw_partial=false,saw_background_change=false;
    for(int frame=0;frame<100;++frame){
        // Cover the startup benchmark, several background pulses and large times.
        const double seconds=frame<30?frame*.1:frame<96?(frame-30)*.57:1000.+frame;
        Spectacle::FrameInfo current;
        if(!reference.frame(seconds,expected.data()) ||
           !candidate.frame(seconds,staging.data(),nullptr,nullptr,clear_rows,&current))return false;
        if(current.first_row<0 || current.first_row>current.end_row || current.end_row>height)return false;
        int first=0,end=height;
        if(have_previous && previous.background==current.background){
            first=std::min(previous.first_row,current.first_row);
            end=std::max(previous.end_row,current.end_row);
            saw_partial|=end-first<height;
        }else{
            saw_background_change|=have_previous;
        }
        std::copy(staging.begin()+first*stride,staging.begin()+end*stride,scanout.begin()+first*stride);
        auto mismatch=std::mismatch(expected.begin(),expected.end(),scanout.begin());
        if(staging!=expected || mismatch.first!=expected.end()){
            std::fprintf(stderr,"Frame mismatch: portrait=%d mode=%d t=%.2f\n",portrait,mode,seconds);
            return false;
        }
        previous=current;
        have_previous=true;
    }
    return saw_partial && saw_background_change;
}
}

int main(){
    for(bool portrait:{false,true})
        for(int mode=0;mode<3;++mode)
            if(!compare_frames(portrait,mode))return 1;
    std::puts("600 RGB565 AA3 frames match the reference pixel for pixel (staging and scanout)");
}

#include "show.h"
#include "spectacle.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <set>
#include <stdint.h>

int main()
{
    static_assert(Show::W==240 && Show::H==135, "native geometry");
    constexpr size_t count=Show::W*Show::H;
    std::array<uint16_t,count+2> frame{};
    frame.front()=0x1357; frame.back()=0x2468;
    Spectacle show(Show::texture_w,Show::texture_h);
    if(!show.valid())return 1;
    std::set<uint64_t> chapters;
    for(int c=0;c<Show::chapters;++c)
    {
        uint64_t hashes[3]{};
        for(int sample=0;sample<3;++sample)
        {
            const double t=c*Show::chapter_seconds+4+(sample==1?.75:0.);
            if(!Show::frame(show,t,frame.data()+1))return 2;
            if(frame.front()!=0x1357||frame.back()!=0x2468)return 3;
            std::set<uint16_t> colors(frame.begin()+1,frame.end()-1);
            if(colors.size()<8)return 4;
            uint64_t hash=14695981039346656037ull;
            for(size_t i=1;i<=count;++i)hash=(hash^frame[i])*1099511628211ull;
            hashes[sample]=hash;
        }
        if(hashes[0]!=hashes[2]||hashes[0]==hashes[1])return 5;
        chapters.insert(hashes[0]);
        std::printf("Cardputer chapter %d PASS | animated, deterministic, guards intact\n",c+1);
    }
    return chapters.size()==Show::chapters?0:6;
}

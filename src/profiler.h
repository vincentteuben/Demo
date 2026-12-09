#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

class Profiler {
public:
    enum Stage { Hardware, Bounce, Clear, Sprite, Convert, Transfer, Present, Delay, Total, Count };
    using Clock = uint64_t (*)();
    using Output = void (*)(const char*);
private:
    struct Stats {
        uint64_t sum=0, min=0, max=0, count=0;
        void add(uint64_t us) {
            if(!count || us<min) min=us;
            if(!count || us>max) max=us;
            sum+=us; ++count;
        }
    };
    Stats stats[Count]{};
    Clock clock;
    Output output;
    uint64_t window=0, start=0, mark=0, frames=0;
public:
    Profiler(Clock c,Output o):clock(c),output(o) {}
    void begin() {
        start=mark=clock();
        if(!window) window=start;
    }
    void end(Stage stage) {
        const auto now=clock();
        stats[stage].add(now-mark);
        mark=now;
    }
    void finish() {
        const auto now=clock();
        stats[Total].add(now-start);
        ++frames;
        const auto elapsed=now-window;
        if(elapsed<1000000) return;
        static const char* names[]={"Hardware","Bounce","Clear","Sprite","Convert","Transfer","Present","Delay","Total"};
        char line[160];
        output("\n--- PERFORMANCE (ms) ---\nStage              Avg      Min      Max\n");
        for(int i=0;i<Count;++i) {
            const auto& s=stats[i];
            if(!s.count) continue;
            snprintf(line,sizeof(line),"%-12s %9.3f %8.3f %8.3f\n",names[i],double(s.sum)/s.count/1000.,s.min/1000.,s.max/1000.);
            output(line);
        }
        snprintf(line,sizeof(line),"FPS: %.2f | frames: %lu | window: %.1f ms\n",frames*1000000.0/elapsed,(unsigned long)frames,elapsed/1000.);
        output(line);
        for(auto& s:stats) s=Stats{};
        frames=0;
        window=now; // include logging overhead in next wall-clock FPS window
    }
};

#pragma once
#include <stdint.h>
class Spectacle;
namespace Show {
#ifdef SPECTACLE_CARDPUTER
constexpr int W=240,H=135;
constexpr int texture_w=128,texture_h=72;
#elif defined(SPECTACLE_TAB5)
// 2x integer scaling on the 1280x720 display. Scene coordinates stay 720p.
constexpr int W=640,H=360;
constexpr int texture_w=W,texture_h=H;
#else
constexpr int W=1280,H=720;
constexpr int texture_w=W,texture_h=H;
#endif
constexpr int chapter_seconds=12,chapters=10,duration=chapter_seconds*chapters;
bool frame(Spectacle& original,double seconds,uint16_t* output);
#ifdef SPECTACLE_TAB5
// Release PSRAM staging/caches on normal application exit.
void release();
#endif
}

#pragma once
#include <stdint.h>
class Spectacle;
namespace Show {
constexpr int W=1280,H=720,chapter_seconds=12,chapters=10,duration=chapter_seconds*chapters;
bool frame(Spectacle& original,double seconds,uint16_t* output);
}

// The original ten-chapter Show, running through the independent RAITH image.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ST7789.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <new>
#include "spectacle.h"
#include "../web/show.h"
#include "target/esp32s3/bootloader.h"
#include "raith_kernel.h"
#include "cardputer_raith_image.h"

namespace
{
    constexpr uint32_t W = Show::W, H = Show::H, COUNT = W * H, BYTES = COUNT * 2;
    constexpr uint32_t SLOT = 2048, SLOT_SIZE = 1024;
    static_assert(sizeof(cardputer_raith_image) <= SLOT_SIZE, "RAITH slot");
    constexpr uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    Adafruit_ST7789 lcd(&SPI, 37, 34, 33);
    uint16_t* artwork = nullptr;
    uint8_t* pixels = nullptr;
    Spectacle* show = nullptr;
    int64_t start = 0, last = 0;
    uint64_t render_us = 0, present_us = 0;
    unsigned frames = 0;
    int last_chapter = -1;
    bool started = false, first = true;

    void heap(const char* stage)
    {
        Serial.printf("%s | heap %u | largest %u\n", stage,
            unsigned(heap_caps_get_free_size(caps)),
            unsigned(heap_caps_get_largest_free_block(caps)));
    }

    int32_t render(void*, uint16_t* dst, uint32_t w, uint32_t h)
    {
        if (dst != artwork || w != W || h != H) return -1;
        const int64_t now = esp_timer_get_time();
        const double seconds = double(now - start) / 1e6;
        const int chapter = int(seconds / Show::chapter_seconds) % Show::chapters;
        if (chapter != last_chapter)
        {
            Serial.printf("SPECTACLE | chapter %d/%d\n", chapter + 1, Show::chapters);
            last_chapter = chapter;
        }
        if (!Show::frame(*show, seconds, dst)) return -2;
        render_us += esp_timer_get_time() - now;
        return 1;
    }

    int32_t present(void*, const uint8_t* src, uint32_t w, uint32_t h)
    {
        if (src != pixels || w != W || h != H) return -1;
        const int64_t a = esp_timer_get_time();
        // RAITH owns the wire-order RGB565 framebuffer; Adafruit takes words.
        bool varied = false;
        for (uint32_t i = 0; i < COUNT; ++i)
        {
            const uint16_t value = uint16_t(src[2*i]) << 8 | src[2*i+1];
            if (first && value != artwork[i]) return -2;
            if (i && value != artwork[0]) varied = true;
            artwork[i] = value;
        }
        if (first && !varied) return -3;
        lcd.drawRGBBitmap(0, 0, artwork, W, H);
        const int64_t now = esp_timer_get_time();
        present_us += now - a;
        ++frames;
        if (first)
        {
            Serial.println("SPECTACLE | first RAITH frame PASS | 240x135 RGB565");
            first = false;
        }
        if (now - last >= 1000000)
        {
            Serial.printf("SPECTACLE | %.2f FPS | render %.2f ms | present %.2f ms | heap %u\n",
                frames * 1e6 / double(now - last), render_us / 1000.0 / frames,
                present_us / 1000.0 / frames, unsigned(heap_caps_get_free_size(caps)));
            last = now;
            frames = 0;
            render_us = present_us = 0;
        }
        delay(1);
        return 0;
    }

    bool boot()
    {
        RaithKernelContext ctx{1, W, H, pixels, BYTES, artwork, COUNT, nullptr, render, present};
        Esp32S3Bootloader loader(&ctx);
        if (loader.capacity() < SLOT + SLOT_SIZE) return false;
        unsigned writes = 0;
        for (unsigned i = 0; i < sizeof(cardputer_raith_image); ++i)
        {
            uint8_t old;
            if (!loader.read(SLOT+i, &old)) return false;
            if (old != cardputer_raith_image[i])
            {
                if (!loader.write(SLOT+i, cardputer_raith_image[i])) return false;
                ++writes;
            }
            if (!loader.read(SLOT+i, &old) || old != cardputer_raith_image[i]) return false;
            if (i % 16 == 15) delay(1);
        }
        Serial.printf("ATUM | RAITH | %u NVS writes\n", writes);
        heap("ATUM BOOT");
        start = last = esp_timer_get_time();
        int32_t result = -99;
        const bool ok = loader.boot(SLOT, &result);
        Serial.printf("ATUM / RAITH returned | ok %u | result %d\n", unsigned(ok), int(result));
        // A live show has no normal return. A returned kernel is a failure.
        return false;
    }

    void fail()
    {
        lcd.fillScreen(ST77XX_RED);
        Serial.println("ATUM / RAITH / SPECTACLE | FAIL");
        delete show;
        show = nullptr;
        if (artwork) heap_caps_free(artwork);
        if (pixels) heap_caps_free(pixels);
        artwork = nullptr;
        pixels = nullptr;
        started = false;
    }
}

void setup()
{
    Serial.begin(115200);
    pinMode(38, OUTPUT);
    digitalWrite(38, LOW);
    SPI.begin(36, -1, 35, 37);
    lcd.init(135, 240);
    lcd.setRotation(1);
    lcd.fillScreen(ST77XX_BLACK);
    digitalWrite(38, HIGH);
    heap("SPECTACLE START");
    if (lcd.width() != W || lcd.height() != H) { fail(); return; }
    artwork = static_cast<uint16_t*>(heap_caps_malloc(BYTES, caps));
    pixels = static_cast<uint8_t*>(heap_caps_malloc(BYTES, caps));
    if (!artwork || !pixels) { fail(); return; }
    heap("RAITH BUFFERS");
    show = new(std::nothrow) Spectacle(Show::texture_w, Show::texture_h);
    if (!show || !show->valid()) { fail(); return; }
    show->enable_position_cache(false);
    show->enable_fast565(false);
    heap("SPECTACLE READY");
    Serial.println("SPECTACLE COMPLETE | 10 chapters | AA1 | 240x135 | native");
    started = true;
}

void loop()
{
    if (started && !boot()) fail();
    delay(1000);
}

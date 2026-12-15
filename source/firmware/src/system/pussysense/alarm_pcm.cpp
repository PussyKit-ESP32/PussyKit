#include "alarm_pcm.h"
#include "kitty_pcm_data.h"
#include <algorithm>

namespace PussySense {
namespace {
constexpr unsigned ClipFrames = sizeof(KittyPcm) / sizeof(KittyPcm[0]);
constexpr unsigned ClipMs = (ClipFrames * 1000 + PcmAlarm::Rate - 1) / PcmAlarm::Rate;
constexpr unsigned DrainMs = (PcmAlarm::DmaCount * PcmAlarm::DmaFrames * 1000
                             + PcmAlarm::Rate - 1) / PcmAlarm::Rate + 2;
}

bool PcmAlarm::start(uint8_t v, uint32_t g) {
    if (!g || v > 100 || !available() || busy() || !sink.begin()) return false;
    volume = v;
    generation = g;
    frame = pending = offset = 0;
    playing = true;
    clockStarted = draining = false;
    return true;
}

void PcmAlarm::stop() {
    if (playing) sink.end();
    playing = draining = clockStarted = false;
    generation = 0;
    pending = offset = 0;
}

void PcmAlarm::cancel(uint32_t g) {
    if (g && g == generation) stop();
}

void PcmAlarm::fail() {
    if (failed != UINT32_MAX) ++failed;
    stop();
}

void PcmAlarm::generate() {
    pending = std::min(Chunk, ClipFrames - frame);
    offset = 0;
    for (unsigned i = 0; i < pending; ++i) {
        const auto sample = int16_t(int32_t(KittyPcm[frame++]) * volume / 100);
        pcm[i * 2] = pcm[i * 2 + 1] = sample;
    }
}

void PcmAlarm::tick(uint32_t now) {
    if (!playing) return;
    if (!clockStarted) {
        started = now;
        clockStarted = true;
    }
    if (uint32_t(now - started) > ClipMs + DrainMs + 250) {
        fail();
        return;
    }
    if (draining) {
        if (uint32_t(now - drainAt) >= DrainMs) stop();
        return;
    }

    for (unsigned budget = 0; budget < 16; ++budget) {
        if (!pending) generate();
        if (!pending) {
            draining = true;
            drainAt = now;
            return;
        }
        const int written = sink.write(pcm + offset * 2, pending - offset);
        if (written < 0 || unsigned(written) > pending - offset) {
            fail();
            return;
        }
        offset += unsigned(written);
        if (offset != pending) return;
        pending = offset = 0;
    }
}
}

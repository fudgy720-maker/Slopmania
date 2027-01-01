#pragma once

#include "audio.h"
#include <SDL2/SDL.h>
#include <stdint.h>
#include <vector>

struct InputConfig {
    uint32_t lanes[2][4];

    InputConfig();
    bool load();
    bool save() const;
};

struct PadEvent {
    double song;
    uint32_t buttons;
};

class Input {
public:
    ~Input();
    bool init(Audio* audio);
    std::vector<PadEvent> poll();

private:
    Audio* audio = nullptr;
    SDL_GameController* controller = nullptr;
    uint32_t previous = 0;
};

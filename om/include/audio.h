#pragma once

#include <SDL2/SDL_mixer.h>
#include <string>

class Audio {
public:
    ~Audio();
    bool init();
    bool load(const std::string& path);
    const std::string& lastError() const { return failure; }
    void play(int leadInMs);
    void stop();
    void pause(bool paused);
    double now();

private:
    Mix_Music* music = nullptr;
    Uint64 startAt = 0;
    Uint64 startedAt = 0;
    Uint64 pausedAt = 0;
    bool pending = false;
    bool started = false;
    bool paused = false;
    bool initialized = false;
    std::string failure;
};

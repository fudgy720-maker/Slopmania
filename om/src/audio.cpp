#include "audio.h"

#include <SDL2/SDL.h>

Audio::~Audio() {
    stop();
    if (music)
        Mix_FreeMusic(music);
    if (initialized)
        Mix_CloseAudio();
}

bool Audio::init() {
    if (Mix_OpenAudio(48000, AUDIO_S16SYS, 2, 2048) != 0) {
        failure = Mix_GetError();
        return false;
    }
    initialized = true;
    failure.clear();
    return true;
}

bool Audio::load(const std::string& path) {
    stop();
    if (!initialized) {
        if (failure.empty())
            failure = "audio device is not initialized";
        return false;
    }
    Mix_Music* loaded = Mix_LoadMUS(path.c_str());
    if (!loaded) {
        failure = Mix_GetError();
        return false;
    }
    if (music)
        Mix_FreeMusic(music);
    music = loaded;
    failure.clear();
    return true;
}

void Audio::play(int leadInMs) {
    if (!initialized || !music) {
        failure = "audio or song is not initialized";
        return;
    }
    Mix_HaltMusic();
    Uint64 now = SDL_GetTicks64();
    startAt = now + (leadInMs > 0 ? static_cast<Uint64>(leadInMs) : 0);
    startedAt = startAt;
    pending = true;
    started = false;
    paused = false;
}

void Audio::stop() {
    if (initialized)
        Mix_HaltMusic();
    pending = started = paused = false;
}

void Audio::pause(bool shouldPause) {
    if (shouldPause == paused)
        return;
    Uint64 now = SDL_GetTicks64();
    if (shouldPause) {
        pausedAt = now;
        if (started)
            Mix_PauseMusic();
        paused = true;
        return;
    }
    if (started) {
        startedAt += now - pausedAt;
        Mix_ResumeMusic();
    } else if (pending) {
        startAt += now - pausedAt;
    }
    paused = false;
}

double Audio::now() {
    Uint64 now = SDL_GetTicks64();
    if (pending && !paused && now >= startAt) {
        if (Mix_PlayMusic(music, 0) != 0) {
            failure = Mix_GetError();
            pending = false;
            return 0;
        }
        pending = false;
        started = true;
        startedAt = now;
    }
    if (started)
        return static_cast<double>((paused ? pausedAt : now) - startedAt);
    if (pending)
        return -static_cast<double>(startAt > now ? startAt - now : 0);
    return 0;
}

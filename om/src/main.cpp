#include "audio.h"
#include "input.h"
#include "MapInstaller.hpp"
#include "platform.h"
#include "renderer.h"
#include <algorithm>

enum State { MENU, CONTROLS, PLAY, PAUSE, RESULTS };

static uint32_t firstPressedButton(uint32_t buttons) {
    static const uint32_t candidates[] = {
        LEFT, DOWN, TRIANGLE, CIRCLE, UP, RIGHT, CROSS, SQUARE,
        L1, R1, L2, R2, OPTIONS
    };
    for (uint32_t candidate : candidates)
        if (buttons & candidate)
            return candidate;
    return 0;
}

static std::vector<Beatmap> findMaps() {
    std::vector<Beatmap> maps = scanSongs("/data/osumania/Songs");
    for (auto& m : scanSongs("/app0/assets/default_songs")) maps.push_back(m);
    return maps;
}

int main() {
    static Audio audio;
    static Input input;
    static Renderer gfx;
    static GameEngine game;
    static MapInstaller installer;
    if (!gfx.init() || !audio.init() || !input.init(&audio)) for (;;) SDL_Delay(1000);

    const bool libraryReady = installer.prepareLibrary();
    InputConfig controls;
    controls.load();
    std::vector<Beatmap> maps = findMaps();
    State state = MENU;
    int sel = 0, speed = 1400, offset = 0;
    bool alt = false;
    int controlsLayout = 0, selectedLane = 0;
    bool listeningForBinding = false;
    std::string controlsStatus;
    uint32_t prev = 0;
    std::string error = libraryReady ? "" : "WRITABLE SONG STORAGE UNAVAILABLE";
    auto begin = [&](const Beatmap& m) {
        gfx.clear();
        gfx.text(960, 500, "LOADING...", 8, 0xFFFFFF, true);
        gfx.present();
        if (!audio.load(m.dir + "/" + m.audio)) {
            error = "CANNOT LOAD AUDIO: " + m.audio;
            state = MENU;
            return;
        }
        error.clear();
        game.start(m, alt, controls.lanes[alt ? 1 : 0]);
        gfx.setBackground(m.background.empty() ? "" : m.dir + "/" + m.background);
        input.poll();
        audio.play(std::max(1000, m.audioLeadIn));
        state = PLAY;
    };

    for (;;) {          // returning from main() crashes on PS4; close with the PS button
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {}
        double raw = audio.now();
        for (const PadEvent& e : input.poll()) {
            uint32_t hit = e.buttons & ~prev;
            if (state == PLAY) {
                game.buttons(prev, e.buttons, e.song - offset);
                if (hit & OPTIONS) { audio.pause(true); state = PAUSE; }
            } else if (state == PAUSE) {
                if (hit & OPTIONS) { audio.pause(false); state = PLAY; }
                else if (hit & TRIANGLE) { Beatmap m = game.map; begin(m); }
                else if (hit & CIRCLE) { audio.stop(); state = MENU; }
            } else if (state == CONTROLS) {
                if (listeningForBinding) {
                    if (hit & OPTIONS) {
                        listeningForBinding = false;
                        controlsStatus = "REBIND CANCELLED";
                    } else {
                        const uint32_t binding = firstPressedButton(hit);
                        if (binding) {
                            const uint32_t previousBinding =
                                controls.lanes[controlsLayout][selectedLane];
                            for (int lane = 0; lane < 4; ++lane) {
                                if (lane != selectedLane &&
                                    controls.lanes[controlsLayout][lane] == binding)
                                    controls.lanes[controlsLayout][lane] = previousBinding;
                            }
                            controls.lanes[controlsLayout][selectedLane] = binding;
                            listeningForBinding = false;
                            controlsStatus = controls.save()
                                ? "CONTROLS SAVED"
                                : "COULD NOT SAVE CONTROLS";
                        }
                    }
                } else if (hit & CIRCLE) {
                    alt = controlsLayout != 0;
                    state = MENU;
                } else if (hit & UP) {
                    selectedLane = (selectedLane + 3) % 4;
                } else if (hit & DOWN) {
                    selectedLane = (selectedLane + 1) % 4;
                } else if (hit & LEFT) {
                    controlsLayout = 0;
                    alt = false;
                } else if (hit & RIGHT) {
                    controlsLayout = 1;
                    alt = true;
                } else if (hit & CROSS) {
                    listeningForBinding = true;
                    controlsStatus = "PRESS A BUTTON  -  OPTIONS CANCELS";
                }
            } else if (state == RESULTS) {
                if (hit & (CROSS | CIRCLE)) state = MENU;
                else if (hit & OPTIONS) { Beatmap m = game.map; begin(m); }
            } else {
                int n = (int)maps.size();
                if (n && (hit & UP)) sel = (sel + n - 1) % n;
                if (n && (hit & DOWN)) sel = (sel + 1) % n;
                if ((hit & LEFT) && speed > 400) speed -= 100;
                if ((hit & RIGHT) && speed < 3000) speed += 100;
                if (hit & L2) offset -= 5;
                if (hit & R2) offset += 5;
                if (hit & SQUARE) alt = !alt;
                if (hit & R1) {
                    controlsLayout = alt ? 1 : 0;
                    selectedLane = 0;
                    controlsStatus = "CHANGES SAVE AUTOMATICALLY";
                    state = CONTROLS;
                }
                if (hit & TRIANGLE) {
                    int installed = installer.installFromUsb([&](const std::string& message) {
                        gfx.clear();
                        gfx.text(960, 500, message, 4, 0xFFFFFF, true);
                        gfx.present();
                        SDL_PumpEvents();
                        SDL_Delay(1);
                    });
                    maps = findMaps();
                    sel = 0;
                    if (installed == 0) error = "NO USB .OSZ MAPS FOUND";
                    else error.clear();
                }
                if (n && (hit & CROSS)) begin(maps[sel]);
            }
            prev = e.buttons;
        }

        if (state == PLAY) {
            double t = raw - offset;
            game.update(t);
            gfx.gameplay(game, t, speed);
            if (game.failed() || game.finished(t)) { audio.stop(); state = RESULTS; }
        } else if (state == PAUSE) {
            gfx.gameplay(game, raw - offset, speed);
            gfx.panel(480, 360, 960, 340, 0x10111C, 235);
            gfx.panel(480, 360, 6, 340, gfx.accent(), 255);
            gfx.text(960, 414, "PAUSED", 9, 0xFFFFFF, true);
            gfx.text(960, 544, "OPTIONS  RESUME", 4, gfx.accent(), true);
            gfx.text(960, 602, "TRIANGLE  RESTART     CIRCLE  SONG SELECT", 3,
                     0xD5D5E2, true);
        } else if (state == MENU) {
            if (!maps.empty() && (sel < 0 || sel >= static_cast<int>(maps.size())))
                sel = 0;
            gfx.setBackground(maps.empty() ? "" :
                (maps[sel].background.empty() ? "" : maps[sel].dir + "/" + maps[sel].background));
            gfx.songSelect(maps, sel, speed, offset, alt, error);
        } else if (state == CONTROLS) {
            if (!maps.empty()) {
                const Beatmap& selectedMap = maps[std::max(0, std::min(
                    sel, static_cast<int>(maps.size()) - 1))];
                gfx.setBackground(selectedMap.background.empty() ? "" :
                    selectedMap.dir + "/" + selectedMap.background);
            } else {
                gfx.setBackground("");
            }
            gfx.inputSettings(controls, controlsLayout, selectedLane,
                              listeningForBinding, controlsStatus);
        } else {
            gfx.results(game);
        }
        gfx.present();
        SDL_Delay(1);
    }
}

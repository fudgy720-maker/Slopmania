#include "audio.h"
#include "input.h"
#include "MapInstaller.hpp"
#include "platform.h"
#include "renderer.h"
#include <cstdio>
#include <algorithm>

enum State { MENU, PLAY, PAUSE, RESULTS };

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
    std::vector<Beatmap> maps = findMaps();
    State state = MENU;
    int sel = 0, speed = 1400, offset = 0;
    bool alt = false;
    uint32_t prev = 0;
    std::string error = libraryReady ? "" : "WRITABLE SONG STORAGE UNAVAILABLE";
    char buf[128];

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
        game.start(m, alt);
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
            gfx.rect(560, 380, 800, 280, 0x202038);
            gfx.text(960, 420, "PAUSED", 10, 0xFFFFFF, true);
            gfx.text(960, 540, "OPTIONS: RESUME", 4, 0xC0C0E0, true);
            gfx.text(960, 590, "TRIANGLE: RESTART  CIRCLE: QUIT", 4, 0xC0C0E0, true);
        } else if (state == MENU) {
            gfx.clear();
            gfx.text(80, 50, "OSU!MANIA PS4", 8, 0xFF66AA);
            snprintf(buf, sizeof buf, "SPEED %d (LEFT/RIGHT)  OFFSET %+dMS (L2/R2)  LAYOUT %s (SQUARE)",
                     speed, offset, alt ? "B" : "A");
            gfx.text(80, 130, buf, 3, 0xA0A0C0);
            if (maps.empty()) gfx.text(80, 250, "NO MAPS FOUND. TRIANGLE: INSTALL USB .OSZ", 5, 0xFFFFFF);
            int first = sel > 5 ? sel - 5 : 0;
            for (int i = first; i < (int)maps.size() && i < first + 11; i++) {
                const Beatmap& m = maps[i];
                int y = 200 + (i - first) * 75;
                if (i == sel) gfx.rect(60, y - 10, 1800, 68, 0x303058);
                snprintf(buf, sizeof buf, "%dK %.40s - %.40s", m.keys, m.artist.c_str(), m.title.c_str());
                gfx.text(80, y, buf, 4, 0xFFFFFF);
                snprintf(buf, sizeof buf, "[%.40s] OD%.1f %.0fBPM", m.version.c_str(), m.od, m.bpm);
                gfx.text(80, y + 34, buf, 2, 0xA0A0C0);
            }
            if (!error.empty()) gfx.text(80, 1040, error, 3, 0xFF4040);
            gfx.text(80, 1000, "CROSS: PLAY  TRIANGLE: INSTALL MAPS  OPTIONS: PAUSE",
                     3, 0xA0A0C0);
        } else {
            gfx.clear();
            gfx.text(960, 60, game.failed() ? "FAILED" : "RESULTS", 8, 0xFFFFFF, true);
            gfx.text(960, 180, game.failed() ? "D" : game.grade(), 24, 0xFFE040, true);
            static const char* NAMES[] = {"MAX", "300", "200", "100", "50", "MISS"};
            for (int i = 0; i < 6; i++) {
                snprintf(buf, sizeof buf, "%-10s %5d", NAMES[i], game.count[i]);
                gfx.text(960, 400 + i * 60, buf, 5, 0xC0C0E0, true);
            }
            snprintf(buf, sizeof buf, "SCORE %d  MAX COMBO %d  ACC %.2f%%",
                     game.score(), game.maxCombo, game.accuracy());
            gfx.text(960, 800, buf, 5, 0xFFFFFF, true);
            gfx.text(960, 950, "CROSS: BACK  OPTIONS: RETRY", 4, 0xA0A0C0, true);
        }
        gfx.present();
        SDL_Delay(1);
    }
}

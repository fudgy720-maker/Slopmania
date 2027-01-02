#include "renderer.h"
#include "platform.h"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_loadso.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
static const char CHARS[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.:-/%!()[]'+?";
static const unsigned char FONT[][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},
 {31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
 {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
 {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},
 {17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},
 {30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
 {17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {0,0,0,0,0,12,12},{0,12,12,0,12,12,0},{0,0,0,31,0,0,0},{1,1,2,4,8,16,16},{24,25,2,4,8,19,3},
 {4,4,4,4,4,0,4},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{14,8,8,8,8,8,14},{14,2,2,2,2,2,14},{4,4,8,0,0,0,0},
 {0,4,4,31,4,4,0},{14,17,1,2,4,0,4}};

uint32_t mixColor(uint32_t a, uint32_t b, unsigned amount) {
    const unsigned inverse = 255 - amount;
    const unsigned r = (((a >> 16) & 255) * inverse + ((b >> 16) & 255) * amount) / 255;
    const unsigned g = (((a >> 8) & 255) * inverse + ((b >> 8) & 255) * amount) / 255;
    const unsigned bl = ((a & 255) * inverse + (b & 255) * amount) / 255;
    return (r << 16) | (g << 8) | bl;
}

uint32_t sampleAccent(SDL_Surface* surface) {
    if (!surface || !surface->format)
        return 0xA9A1FF;
    if (SDL_MUSTLOCK(surface) && SDL_LockSurface(surface) != 0)
        return 0xA9A1FF;
    Uint64 red = 0, green = 0, blue = 0;
    unsigned count = 0;
    for (int gy = 0; gy < 9; ++gy) {
        const int y = gy * (surface->h - 1) / 8;
        for (int gx = 0; gx < 16; ++gx) {
            const int x = gx * (surface->w - 1) / 15;
            Uint32 pixel = 0;
            const Uint8* p = static_cast<const Uint8*>(surface->pixels) +
                             y * surface->pitch + x * surface->format->BytesPerPixel;
            if (surface->format->BytesPerPixel == 3) {
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
                pixel = (p[0] << 16) | (p[1] << 8) | p[2];
#else
                pixel = p[0] | (p[1] << 8) | (p[2] << 16);
#endif
            } else {
                memcpy(&pixel, p, surface->format->BytesPerPixel);
            }
            Uint8 r, g, b, a;
            SDL_GetRGBA(pixel, surface->format, &r, &g, &b, &a);
            red += r;
            green += g;
            blue += b;
            ++count;
        }
    }
    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
    if (!count)
        return 0xA9A1FF;
    const uint32_t average = (static_cast<uint32_t>(red / count) << 16) |
                             (static_cast<uint32_t>(green / count) << 8) |
                             static_cast<uint32_t>(blue / count);
    return mixColor(average, 0xFFFFFF, 105);
}

const char* buttonName(uint32_t button) {
    switch (button) {
        case UP: return "DPAD UP";
        case RIGHT: return "DPAD RIGHT";
        case DOWN: return "DPAD DOWN";
        case LEFT: return "DPAD LEFT";
        case L2: return "L2";
        case R2: return "R2";
        case L1: return "L1";
        case R1: return "R1";
        case TRIANGLE: return "TRIANGLE";
        case CIRCLE: return "CIRCLE";
        case CROSS: return "CROSS";
        case SQUARE: return "SQUARE";
        case OPTIONS: return "OPTIONS";
        default: return "UNKNOWN";
    }
}
}

bool Renderer::init() {
    SDL_SetMainReady();
    const char* existingLibraryPath = SDL_getenv("LD_LIBRARY_PATH");
    const std::string libraryPath = existingLibraryPath && *existingLibraryPath
        ? std::string("/app0/sce_module:") + existingLibraryPath
        : "/app0/sce_module";
    if (SDL_setenv("LD_LIBRARY_PATH", libraryPath.c_str(), 1) != 0 ||
        SDL_setenv("SDL_VIDEO_GL_DRIVER", "/app0/sce_module/libGLESv2.so.2", 1) != 0 ||
        SDL_setenv("SDL_VIDEO_EGL_DRIVER", "/app0/sce_module/libEGL.so.1", 1) != 0) {
        failure = std::string("Could not configure bundled GLES/EGL drivers: ") + SDL_GetError();
        return false;
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        failure = std::string("SDL_Init(VIDEO): ") + SDL_GetError();
        return false;
    }
    glesProbe = SDL_LoadObject("/app0/sce_module/libGLESv2.so.2");
    if (!glesProbe) {
        failure = std::string("Mesa GLES load failed: ") + SDL_GetError();
        return false;
    }
    if (!SDL_LoadFunction(glesProbe, "glGetString")) {
        failure = std::string("Mesa GLES symbol lookup failed: ") + SDL_GetError();
        return false;
    }
    eglProbe = SDL_LoadObject("/app0/sce_module/libEGL.so.1");
    if (!eglProbe) {
        failure = std::string("Mesa EGL load failed: ") + SDL_GetError();
        return false;
    }
    if (!SDL_LoadFunction(eglProbe, "eglChooseConfig")) {
        failure = std::string("Mesa EGL symbol lookup failed: ") + SDL_GetError();
        return false;
    }
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0) != 0 ||
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) != 0) {
        failure = std::string("SDL_GL_SetAttribute: ") + SDL_GetError();
        return false;
    }
    win = SDL_CreateWindow("osu!mania", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                           1920, 1080,
                           SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) {
        const std::string fullscreenError = SDL_GetError();
        win = SDL_CreateWindow("osu!mania", 0, 0, 1920, 1080,
                               SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
        if (!win) {
            failure = "SDL_CreateWindow failed; fullscreen: " + fullscreenError +
                      "; windowed: " + SDL_GetError();
            return false;
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    std::string rendererErrors;
    if (!ren) {
        rendererErrors = std::string("accelerated: ") + SDL_GetError();
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ren) {
        rendererErrors += std::string("; software: ") + SDL_GetError();
    }
    if (!ren) {
        SDL_Surface* surface = SDL_GetWindowSurface(win);
        if (surface) {
            ren = SDL_CreateSoftwareRenderer(surface);
            surfaceRenderer = ren != nullptr;
        }
        if (!ren)
            rendererErrors += std::string("; surface renderer: ") + SDL_GetError();
    }
    if (!ren) {
        failure = "SDL renderer creation failed: " + rendererErrors;
        return false;
    }
    if (SDL_RenderSetLogicalSize(ren, 1920, 1080) != 0)
        failure = std::string("SDL_RenderSetLogicalSize: ") + SDL_GetError();
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    if (TTF_Init() == 0)
        font = TTF_OpenFont("/app0/assets/font.ttf", 48);
    if (!font && failure.empty())
        failure = std::string("Font unavailable; bitmap fallback active: ") + TTF_GetError();
    return true;
}

Renderer::~Renderer() {
    if (backgroundTexture) SDL_DestroyTexture(backgroundTexture);
    if (font) TTF_CloseFont(font);
    if (TTF_WasInit()) TTF_Quit();
    IMG_Quit();
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    if (glesProbe) SDL_UnloadObject(glesProbe);
    if (eglProbe) SDL_UnloadObject(eglProbe);
}

void Renderer::rect(int x, int y, int w, int h, uint32_t c) {
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(ren, c >> 16 & 255, c >> 8 & 255, c & 255, 255);
    SDL_RenderFillRect(ren, &r);
}

void Renderer::panel(int x, int y, int w, int h, uint32_t c, Uint8 alpha) {
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, c >> 16 & 255, c >> 8 & 255, c & 255, alpha);
    SDL_RenderFillRect(ren, &r);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
}

void Renderer::clear() {
    rect(0, 0, 1920, 1080, 0x10111C);
}

void Renderer::present() {
    SDL_RenderPresent(ren);
    if (surfaceRenderer && SDL_UpdateWindowSurface(win) != 0)
        SDL_Log("SDL_UpdateWindowSurface failed: %s", SDL_GetError());
}

void Renderer::setBackground(const std::string& path) {
    if (path == backgroundPath)
        return;
    if (backgroundTexture) {
        SDL_DestroyTexture(backgroundTexture);
        backgroundTexture = nullptr;
    }
    backgroundPath = path;
    accentColor = 0xA9A1FF;
    if (path.empty())
        return;
    SDL_Surface* image = IMG_Load(path.c_str());
    if (!image)
        return;
    accentColor = sampleAccent(image);
    backgroundTexture = SDL_CreateTextureFromSurface(ren, image);
    SDL_FreeSurface(image);
    if (backgroundTexture)
        SDL_SetTextureBlendMode(backgroundTexture, SDL_BLENDMODE_BLEND);
}

void Renderer::drawBackground(Uint8 shadeAlpha) {
    if (backgroundTexture) {
        int width = 0, height = 0;
        SDL_QueryTexture(backgroundTexture, nullptr, nullptr, &width, &height);
        SDL_Rect source = {0, 0, width, height};
        if (width > 0 && height > 0) {
            const double imageRatio = static_cast<double>(width) / height;
            const double screenRatio = 1920.0 / 1080.0;
            if (imageRatio > screenRatio) {
                source.w = static_cast<int>(height * screenRatio);
                source.x = (width - source.w) / 2;
            } else {
                source.h = static_cast<int>(width / screenRatio);
                source.y = (height - source.h) / 2;
            }
        }
        SDL_SetTextureAlphaMod(backgroundTexture, 150);
        SDL_RenderCopy(ren, backgroundTexture, &source, nullptr);
    } else {
        clear();
    }
    panel(0, 0, 1920, 1080, 0x10111C, shadeAlpha);
}

void Renderer::drawSoftPanel(int x, int y, int w, int h, uint32_t accent) {
    panel(x + 7, y + 9, w, h, 0x05060B, 100);
    panel(x, y, w, h, 0x171925, 222);
    panel(x, y, 5, h, accent, 245);
}

void Renderer::text(int x, int y, const std::string& s, int k, uint32_t color, bool center) {
    if (font && !s.empty()) {
        SDL_Color tint = {
            static_cast<Uint8>(color >> 16),
            static_cast<Uint8>(color >> 8),
            static_cast<Uint8>(color),
            255
        };
        SDL_Surface* surface = TTF_RenderUTF8_Blended(font, s.c_str(), tint);
        if (surface) {
            SDL_Texture* texture = SDL_CreateTextureFromSurface(ren, surface);
            if (texture) {
                SDL_Rect dest = {x, y, surface->w * k / 7, surface->h * k / 7};
                if (center) dest.x -= dest.w / 2;
                SDL_RenderCopy(ren, texture, nullptr, &dest);
                SDL_DestroyTexture(texture);
            }
            SDL_FreeSurface(surface);
            return;
        }
    }
    if (center) x -= static_cast<int>(s.size()) * 6 * k / 2;
    for (unsigned char ch : s) {
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch >= 0x80 && ch < 0xC0) continue;
        if (ch != ' ') {
            const char* p = ch ? strchr(CHARS, ch) : nullptr;
            const unsigned char* glyph = FONT[p ? p - CHARS : sizeof CHARS - 2];
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (glyph[row] & (16 >> col))
                        rect(x + col * k, y + row * k, k, k, color);
        }
        x += 6 * k;
    }
}

void Renderer::songSelect(const std::vector<Beatmap>& maps, int selected, int speed,
                          int offset, bool alt, const std::string& error) {
    drawBackground(135);
    const uint32_t accent = accentColor;
    drawSoftPanel(64, 46, 1792, 112, accent);
    text(104, 70, "OSU!MANIA", 8, 0xFFFFFF);
    text(104, 124, "SONG SELECT", 3, mixColor(accent, 0xFFFFFF, 140));
    text(1730, 86, "4K MANIA", 4, 0xE2E2EF, true);

    text(92, 190, "YOUR LIBRARY", 4, 0xD5D5E4);
    drawSoftPanel(64, 236, 1000, 650, accent);
    if (maps.empty()) {
        text(116, 330, "NO 4K BEATMAPS FOUND", 6, 0xFFFFFF);
        text(116, 402, "ADD SONGS TO /DATA/OSUMANIA/SONGS", 3, 0xD1D1DE);
        text(116, 452, "OR PRESS TRIANGLE TO INSTALL USB .OSZ MAPS", 3, accent);
    } else {
        selected = std::max(0, std::min(selected, static_cast<int>(maps.size()) - 1));
        const int visible = 6;
        int first = std::max(0, std::min(selected - 2,
                                         static_cast<int>(maps.size()) - visible));
        for (int row = 0; row < visible && first + row < static_cast<int>(maps.size()); ++row) {
            const int index = first + row;
            const Beatmap& map = maps[index];
            const int y = 256 + row * 101;
            if (index == selected) {
                panel(88, y, 952, 90, accent, 62);
                panel(88, y, 5, 90, accent, 255);
                text(116, y + 13, map.title.empty() ? "UNTITLED" : map.title.substr(0, 28),
                     5, 0xFFFFFF);
                text(116, y + 53, map.artist.empty() ? "UNKNOWN ARTIST" : map.artist, 3, 0xE3E1EC);
                text(1004, y + 16, ">", 5, 0xFFFFFF, true);
            } else {
                text(116, y + 14, map.title.empty() ? "UNTITLED" : map.title.substr(0, 32),
                     4, 0xE8E8F0);
                text(116, y + 51, map.artist.empty() ? "UNKNOWN ARTIST" : map.artist, 2, 0xB9B9C9);
            }
            char chart[64];
            snprintf(chart, sizeof(chart), "%dK  OD %.1f  %.0f BPM",
                     map.keys, map.od, map.bpm);
            text(784, y + 55, chart, 2, index == selected ? 0xFFFFFF : 0xB9B9C9);
        }
        char position[40];
        snprintf(position, sizeof(position), "%02d / %02d", selected + 1,
                 static_cast<int>(maps.size()));
        text(1012, 840, position, 3, 0xD5D5E2, true);
    }

    drawSoftPanel(1100, 236, 756, 650, accent);
    if (!maps.empty()) {
        const Beatmap& map = maps[std::max(0, std::min(selected,
                                      static_cast<int>(maps.size()) - 1))];
        text(1150, 280, "NOW SELECTED", 3, mixColor(accent, 0xFFFFFF, 145));
        text(1150, 338, map.title.empty() ? "UNTITLED" : map.title.substr(0, 22), 6, 0xFFFFFF);
        text(1150, 414, map.artist.empty() ? "UNKNOWN ARTIST" : map.artist.substr(0, 34),
             4, 0xE2E2ED);
        text(1150, 476, map.creator.empty() ? "CHART BY UNKNOWN" :
             "CHART BY " + map.creator.substr(0, 34),
             3, 0xBDBDCC);
        text(1150, 534, map.version.empty() ? "STANDARD" : "[" + map.version.substr(0, 30) + "]",
             4, 0xFFFFFF);

        panel(1150, 606, 656, 2, 0xFFFFFF, 40);
        char detail[96];
        snprintf(detail, sizeof(detail), "%d KEY   OD %.1f   %.0f BPM",
                 map.keys, map.od, map.bpm);
        text(1150, 634, detail, 4, 0xFFFFFF);
        snprintf(detail, sizeof(detail), "%u NOTES   %s LAYOUT",
                 static_cast<unsigned>(map.notes.size()), alt ? "ALT" : "STANDARD");
        text(1150, 694, detail, 3, 0xD0D0DE);
        text(1150, 756, "SCROLL SPEED", 2, 0xB9B9C9);
        for (int i = 0; i < 12; ++i) {
            const int x = 1150 + i * 54;
            panel(x, 790, 42, 8, 0xFFFFFF, 42);
            if (speed >= 400 + i * 200)
                panel(x, 790, 42, 8, accent, 240);
        }
        snprintf(detail, sizeof(detail), "%d PX/S     OFFSET %+d MS", speed, offset);
        text(1150, 814, detail, 2, 0xD0D0DE);
    } else {
        text(1150, 300, "READY WHEN YOU ARE", 5, 0xFFFFFF);
        text(1150, 370, "YOUR BEATMAP BACKGROUNDS", 3, 0xD0D0DE);
        text(1150, 414, "WILL SET THE MOOD HERE.", 3, 0xD0D0DE);
    }
    if (!error.empty())
        text(1150, 854, error, 2, 0xFFB7C7);

    panel(64, 914, 1792, 116, 0x10111C, 222);
    text(96, 940, "UP / DOWN  SELECT", 3, 0xFFFFFF);
    text(600, 940, "LEFT / RIGHT  SPEED", 3, 0xFFFFFF);
    text(1260, 940, "L2 / R2  OFFSET", 3, 0xFFFFFF);
    text(96, 986, "CROSS  PLAY", 3, accent);
    text(600, 986, "TRIANGLE  INSTALL MAPS", 3, accent);
    text(1260, 986, "R1  INPUTS / SQUARE  LAYOUT", 2, accent);
}

void Renderer::inputSettings(const InputConfig& config, int layout, int selected,
                             bool listening, const std::string& status) {
    drawBackground(135);
    const uint32_t accent = accentColor;
    drawSoftPanel(64, 46, 1792, 112, accent);
    text(104, 70, "INPUT MAPPING", 8, 0xFFFFFF);
    text(104, 124, "MAKE YOUR LANES FEEL RIGHT", 3,
         mixColor(accent, 0xFFFFFF, 140));
    text(1730, 86, layout == 0 ? "STANDARD" : "ALT", 4, 0xE2E2EF, true);

    text(92, 190, "LANE BINDINGS", 4, 0xD5D5E4);
    drawSoftPanel(64, 236, 1000, 650, accent);
    static const char* LANES[] = {"LANE 1", "LANE 2", "LANE 3", "LANE 4"};
    for (int lane = 0; lane < 4; ++lane) {
        const int y = 282 + lane * 132;
        if (lane == selected) {
            panel(92, y - 16, 940, 106, accent, 68);
            panel(92, y - 16, 5, 106, accent, 255);
        }
        text(126, y, LANES[lane], 4, lane == selected ? 0xFFFFFF : 0xD7D7E3);
        text(768, y, buttonName(config.lanes[layout][lane]), 4,
             lane == selected ? accent : 0xC0C0D0);
    }

    drawSoftPanel(1100, 236, 756, 650, accent);
    text(1150, 282, "PROFILE", 3, mixColor(accent, 0xFFFFFF, 145));
    text(1150, 330, layout == 0 ? "STANDARD LAYOUT" : "ALT LAYOUT",
         5, 0xFFFFFF);
    text(1150, 412, "EDIT EACH LANE TO MATCH YOUR", 3, 0xD0D0DE);
    text(1150, 452, "CONTROLLER OR PERSONAL STYLE.", 3, 0xD0D0DE);
    panel(1150, 516, 656, 2, 0xFFFFFF, 40);
    if (listening) {
        text(1150, 554, "LISTENING FOR A BUTTON", 4, accent);
        text(1150, 612, "PRESS THE BUTTON FOR LANE", 3, 0xFFFFFF);
        text(1150, 654, std::to_string(selected + 1), 8, 0xFFFFFF);
        text(1150, 764, "OPTIONS CANCELS REBIND", 3, 0xD0D0DE);
    } else {
        text(1150, 554, "CHANGE PROFILE", 3, accent);
        text(1150, 598, "LEFT / RIGHT  STANDARD OR ALT", 3, 0xFFFFFF);
        text(1150, 672, "REMAP SELECTED LANE", 3, accent);
        text(1150, 716, "CROSS  LISTEN FOR BUTTON", 3, 0xFFFFFF);
    }
    if (!status.empty())
        text(1150, 824, status, 2, 0xE0E0EC);

    panel(64, 914, 1792, 116, 0x10111C, 222);
    text(96, 940, "UP / DOWN  SELECT LANE", 3, 0xFFFFFF);
    text(700, 940, "LEFT / RIGHT  PROFILE", 3, 0xFFFFFF);
    text(1320, 940, listening ? "OPTIONS  CANCEL" : "CIRCLE  BACK",
         3, accent);
    text(96, 986, listening ? "PRESS ANY BUTTON TO BIND" : "CROSS  REBIND",
         3, accent);
    text(700, 986, "SAVED AUTOMATICALLY", 3, 0xD0D0DE);
}

void Renderer::gameplay(const GameEngine& g, double t, int speed) {
    const int keys = g.map.keys, lw = keys == 4 ? 150 : 110, left = 960 - keys * lw / 2;
    const int hitY = 930, noteH = 36;
    drawBackground(175);

    panel(40, 30, 500, 112, 0x10111C, 205);
    text(68, 52, g.map.title.substr(0, 32), 4, 0xFFFFFF);
    text(68, 94, g.map.artist.substr(0, 36), 3, 0xD1D1DE);

    panel(left - 18, 30, keys * lw + 36, 1000, 0x11131D, 124);
    for (int l = 0; l < keys; ++l) {
        const int x = left + l * lw;
        const uint32_t laneColor = mixColor(accentColor, 0xFFFFFF, l % 2 ? 28 : 0);
        panel(x, 42, lw - 3, 966, 0x131522, 142);
        panel(x, 42, 2, 966, laneColor, 34);
        panel(x, hitY + noteH / 2, lw - 3, 60,
              g.down[l] ? laneColor : 0xA8A9BA, g.down[l] ? 210 : 55);
        for (size_t i = g.next[l]; i < g.lanes[l].size(); ++i) {
            const Note& n = g.map.notes[g.lanes[l][i]];
            int y = hitY - static_cast<int>((n.time - t) * speed / 1000);
            if (y < -noteH) break;
            if (g.holding[l] && i == g.next[l]) y = hitY;
            if (n.end) {
                int top = hitY - static_cast<int>((n.end - t) * speed / 1000);
                if (top < -noteH) top = -noteH;
                if (y > top) panel(x + 20, top, lw - 42, y - top, laneColor, 140);
                panel(x + 8, top - 6, lw - 18, 12, laneColor, 245);
            }
            if (y < 1100) {
                panel(x + 1, y - noteH / 2 + 5, lw - 5, noteH, 0x080910, 150);
                panel(x + 4, y - noteH / 2, lw - 10, noteH, laneColor, 245);
            }
        }
        const double age = t - g.flash[l];
        if (age >= 0 && age < 120) {
            const int pulse = static_cast<int>(age) / 3;
            panel(x - pulse / 2, hitY - 5, lw + pulse, 10, 0xFFFFFF, 180);
        }
    }
    panel(left, hitY - 3, keys * lw - 3, 6, 0xFFFFFF, 180);

    static const char* NAMES[] = {"MAX", "300", "200", "100", "50", "MISS"};
    static const uint32_t COLORS[] = {0xA5F3FF, 0xFFE9A8, 0xB7FFC3,
                                      0xBED7FF, 0xE5C5EE, 0xFFB6C2};
    const double age = t - g.lastJudgeAt;
    if (age >= 0 && age < 500)
        text(960, 520 - static_cast<int>(age / 25), NAMES[g.lastJudge], 8,
             COLORS[g.lastJudge], true);
    if (g.combo > 1)
        text(960, 402, std::to_string(g.combo), 10, 0xFFFFFF, true);
    if (g.combo > 1)
        text(960, 500, "COMBO", 2, 0xE3E3ED, true);

    char buf[64];
    panel(1480, 30, 390, 168, 0x10111C, 205);
    snprintf(buf, sizeof(buf), "%07d", g.score());
    text(1510, 52, buf, 7, 0xFFFFFF);
    snprintf(buf, sizeof(buf), "%.2f%%", g.accuracy());
    text(1510, 120, buf, 4, mixColor(accentColor, 0xFFFFFF, 125));

    panel(left + keys * lw + 22, 470, 26, 510, 0x11131D, 220);
    int health = static_cast<int>(510 * (g.health > 0 ? g.health : 0));
    if (health)
        panel(left + keys * lw + 26, 976 - health, 18, health,
              g.health > 0.35 ? accentColor : 0xFF9FAF, 230);
    const double progress = g.endTime
        ? std::max(0.0, std::min(1.0, t / g.endTime)) : 0;
    panel(0, 1068, static_cast<int>(1920 * progress), 12, accentColor, 240);
}

void Renderer::results(const GameEngine& g) {
    drawBackground(150);
    drawSoftPanel(490, 112, 940, 856, accentColor);
    text(960, 154, g.failed() ? "FAILED" : "RESULTS", 8, 0xFFFFFF, true);
    text(960, 252, g.failed() ? "D" : g.grade(), 18,
         mixColor(accentColor, 0xFFFFFF, 150), true);

    static const char* NAMES[] = {"MAX", "300", "200", "100", "50", "MISS"};
    static const uint32_t COLORS[] = {0xA5F3FF, 0xFFE9A8, 0xB7FFC3,
                                      0xBED7FF, 0xE5C5EE, 0xFFB6C2};
    for (int i = 0; i < 6; ++i) {
        const int y = 382 + i * 58;
        panel(650, y - 10, 620, 48, 0xFFFFFF, 24);
        text(692, y, NAMES[i], 4, COLORS[i]);
        text(1150, y, std::to_string(g.count[i]), 4, 0xFFFFFF, true);
    }

    char summary[128];
    snprintf(summary, sizeof(summary), "SCORE  %07d", g.score());
    text(960, 774, summary, 5, 0xFFFFFF, true);
    snprintf(summary, sizeof(summary), "ACCURACY  %.2f%%    MAX COMBO  %d",
             g.accuracy(), g.maxCombo);
    text(960, 836, summary, 3, 0xE0E0EC, true);
    panel(650, 902, 620, 2, 0xFFFFFF, 48);
    text(960, 924, "CROSS  BACK     OPTIONS  RETRY", 3, accentColor, true);
}

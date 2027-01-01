#include "renderer.h"
#include <cstdio>
#include <cstring>

// 5x7 glyphs, one byte per row, bit 4 = leftmost pixel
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

bool Renderer::init() {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return false;
    win = SDL_CreateWindow("osu", 0, 0, 1920, 1080, 0);
    if (!win) return false;
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren)
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) return false;
    SDL_RenderSetLogicalSize(ren, 1920, 1080);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (TTF_Init() == 0)
        font = TTF_OpenFont("/app0/assets/font.ttf", 48);
    return true;
}

Renderer::~Renderer() {
    if (font) TTF_CloseFont(font);
    if (TTF_WasInit()) TTF_Quit();
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
}
void Renderer::rect(int x, int y, int w, int h, uint32_t c) {
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, c >> 16 & 255, c >> 8 & 255, c & 255, 255);
    SDL_RenderFillRect(ren, &r);
}
void Renderer::clear() { rect(0, 0, 1920, 1080, 0x0B0B14); }
void Renderer::present() {
    SDL_RenderPresent(ren);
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
    if (center) x -= (int)s.size() * 6 * k / 2;
    for (unsigned char ch : s) {
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch >= 0x80 && ch < 0xC0) continue;        // UTF-8 continuation byte
        if (ch != ' ') {
            const char* p = ch ? strchr(CHARS, ch) : nullptr;
            const unsigned char* g = FONT[p ? p - CHARS : sizeof CHARS - 2];
            for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                    if (g[r] & (16 >> c)) rect(x + c * k, y + r * k, k, k, color);
        }
        x += 6 * k;
    }
}

void Renderer::gameplay(const GameEngine& g, double t, int speed) {
    const int keys = g.map.keys, lw = keys == 4 ? 150 : 110, left = 960 - keys * lw / 2;
    const int hitY = 930, noteH = 36;
    clear();
    for (int l = 0; l < keys; l++) {
        int x = left + l * lw;
        uint32_t col = (l == keys / 2 && keys == 7) ? 0xFFD040
                     : (l == 0 || l == keys - 1 || l == 2 || l == 4) && keys == 7 ? 0xF0F0F0
                     : keys == 4 && (l == 0 || l == 3) ? 0xF0F0F0 : 0x50B0FF;
        rect(x, 0, lw - 2, 1080, 0x151522);
        rect(x, hitY + noteH / 2, lw - 2, 60, g.down[l] ? col : 0x303048);
        for (size_t i = g.next[l]; i < g.lanes[l].size(); i++) {
            const Note& n = g.map.notes[g.lanes[l][i]];
            int y = hitY - (int)((n.time - t) * speed / 1000);
            if (y < -noteH) break;
            if (g.holding[l] && i == g.next[l]) y = hitY;
            if (n.end) {
                int top = hitY - (int)((n.end - t) * speed / 1000);
                if (top < -noteH) top = -noteH;
                if (y > top) rect(x + 20, top, lw - 42, y - top, 0x2E6E8E);
                rect(x + 8, top - 6, lw - 18, 12, col);
            }
            if (y < 1100) rect(x + 4, y - noteH / 2, lw - 10, noteH, col);
        }
        double age = t - g.flash[l];
        if (age >= 0 && age < 120) {
            int s = (int)age / 3;
            rect(x - s / 2, hitY - 6, lw + s, 12, 0xFFFFFF);
        }
    }
    rect(left, hitY - 2, keys * lw - 2, 4, 0x8080A0);

    static const char* NAMES[] = {"MAX", "300", "200", "100", "50", "MISS"};
    static const uint32_t COLORS[] = {0x80FFFF, 0xFFE040, 0x60E060, 0x60A0FF, 0xC080C0, 0xFF4040};
    double age = t - g.lastJudgeAt;
    if (age >= 0 && age < 500)
        text(960, 520 - (int)(age / 25), NAMES[g.lastJudge], 8, COLORS[g.lastJudge], true);
    if (g.combo > 1) text(960, 400, std::to_string(g.combo), 10, 0xFFFFFF, true);

    char buf[64];
    snprintf(buf, sizeof buf, "%07d", g.score());
    text(1500, 40, buf, 8, 0xFFFFFF);
    snprintf(buf, sizeof buf, "%.2f%%", g.accuracy());
    text(1500, 120, buf, 5, 0xC0C0E0);
    text(40, 40, g.map.title.substr(0, 30), 4, 0xFFFFFF);
    text(40, 90, g.map.version.substr(0, 30), 3, 0xA0A0C0);
    rect(left + keys * lw + 20, 480, 24, 500, 0x303040);     // health
    int h = (int)(500 * (g.health > 0 ? g.health : 0));
    rect(left + keys * lw + 20, 980 - h, 24, h, 0x60E060);
    double p = g.endTime ? t / g.endTime : 0;                // progress
    p = p < 0 ? 0 : p > 1 ? 1 : p;
    rect(0, 1068, (int)(1920 * p), 12, 0x50B0FF);
}

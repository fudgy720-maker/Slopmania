#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include "GameEngine.hpp"
#include "input.h"
#include <string>
class Renderer {
public:
    ~Renderer();
    bool init();
    const std::string& lastError() const { return failure; }
    void clear();
    void present();
    void rect(int x, int y, int w, int h, uint32_t rgb);
    void panel(int x, int y, int w, int h, uint32_t rgb, Uint8 alpha);
    void text(int x, int y, const std::string& s, int scale, uint32_t rgb, bool center = false);
    void setBackground(const std::string& path);
    uint32_t accent() const { return accentColor; }
    void songSelect(const std::vector<Beatmap>& maps, int selected, int speed,
                    int offset, bool alt, const std::string& error);
    void inputSettings(const InputConfig& config, int layout, int selected,
                       bool listening, const std::string& status);
    void gameplay(const GameEngine& g, double t, int speed);
    void results(const GameEngine& g);
private:
    void drawBackground(Uint8 shadeAlpha);
    void drawSoftPanel(int x, int y, int w, int h, uint32_t accent);
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    TTF_Font* font = nullptr;
    SDL_Texture* backgroundTexture = nullptr;
    std::string backgroundPath;
    uint32_t accentColor = 0xA9A1FF;
    bool surfaceRenderer = false;
    void* glesProbe = nullptr;
    void* eglProbe = nullptr;
    std::string failure;
};

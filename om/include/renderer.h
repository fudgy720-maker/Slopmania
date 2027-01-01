#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include "GameEngine.hpp"
#include <string>
class Renderer {
public:
    ~Renderer();
    bool init();
    void clear();
    void present();
    void rect(int x, int y, int w, int h, uint32_t rgb);
    void text(int x, int y, const std::string& s, int scale, uint32_t rgb, bool center = false);
    void gameplay(const GameEngine& g, double t, int speed);
private:
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    TTF_Font* font = nullptr;
};

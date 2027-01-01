#include "input.h"
#include "platform.h"

#include <SDL2/SDL.h>

Input::~Input() {
    if (controller)
        SDL_GameControllerClose(controller);
}

bool Input::init(Audio* a) {
    audio = a;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
        return false;
    SDL_GameControllerEventState(SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller)
                break;
        }
    }
    return controller != nullptr;
}

std::vector<PadEvent> Input::poll() {
    SDL_GameControllerUpdate();
    uint32_t buttons = 0;
    if (controller && SDL_GameControllerGetAttached(controller)) {
        const auto pressed = [this](SDL_GameControllerButton button) {
            return SDL_GameControllerGetButton(controller, button) != 0;
        };
        if (pressed(SDL_CONTROLLER_BUTTON_START)) buttons |= OPTIONS;
        if (pressed(SDL_CONTROLLER_BUTTON_DPAD_UP)) buttons |= UP;
        if (pressed(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) buttons |= RIGHT;
        if (pressed(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) buttons |= DOWN;
        if (pressed(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) buttons |= LEFT;
        if (pressed(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) buttons |= L1;
        if (pressed(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) buttons |= R1;
        if (pressed(SDL_CONTROLLER_BUTTON_Y)) buttons |= TRIANGLE;
        if (pressed(SDL_CONTROLLER_BUTTON_B)) buttons |= CIRCLE;
        if (pressed(SDL_CONTROLLER_BUTTON_A)) buttons |= CROSS;
        if (pressed(SDL_CONTROLLER_BUTTON_X)) buttons |= SQUARE;
        if (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000)
            buttons |= L2;
        if (SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000)
            buttons |= R2;
    }
    if (buttons == previous)
        return {};
    previous = buttons;
    return {{audio->now(), buttons}};
}

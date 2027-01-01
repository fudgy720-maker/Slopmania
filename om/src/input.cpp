#include "input.h"
#include "platform.h"

#include <SDL2/SDL.h>
#include <stdio.h>

namespace {
const uint32_t BUTTONS[] = {
    UP, RIGHT, DOWN, LEFT, L2, R2, L1, R1, TRIANGLE, CIRCLE, CROSS, SQUARE, OPTIONS
};

bool validBinding(uint32_t value) {
    for (uint32_t button : BUTTONS)
        if (value == button)
            return true;
    return false;
}
}

InputConfig::InputConfig() {
    const uint32_t defaults[2][4] = {
        {LEFT, DOWN, TRIANGLE, CIRCLE},
        {L1, LEFT, DOWN, R1}
    };
    for (int layout = 0; layout < 2; ++layout)
        for (int lane = 0; lane < 4; ++lane)
            lanes[layout][lane] = defaults[layout][lane];
}

bool InputConfig::load() {
    FILE* file = fopen("/data/osumania/controls.cfg", "r");
    if (!file)
        return false;
    uint32_t loaded[2][4] = {};
    bool valid = true;
    for (int layout = 0; layout < 2 && valid; ++layout) {
        unsigned values[4];
        if (fscanf(file, "%u %u %u %u", &values[0], &values[1],
                   &values[2], &values[3]) != 4) {
            valid = false;
            break;
        }
        for (int lane = 0; lane < 4; ++lane) {
            loaded[layout][lane] = values[lane];
            if (!validBinding(loaded[layout][lane]))
                valid = false;
            for (int earlier = 0; earlier < lane; ++earlier)
                if (loaded[layout][earlier] == loaded[layout][lane])
                    valid = false;
        }
    }
    fclose(file);
    if (!valid)
        return false;
    for (int layout = 0; layout < 2; ++layout)
        for (int lane = 0; lane < 4; ++lane)
            lanes[layout][lane] = loaded[layout][lane];
    return true;
}

bool InputConfig::save() const {
    FILE* file = fopen("/data/osumania/controls.cfg", "w");
    if (!file)
        return false;
    bool success = true;
    for (int layout = 0; layout < 2; ++layout) {
        if (fprintf(file, "%u %u %u %u\n", lanes[layout][0], lanes[layout][1],
                    lanes[layout][2], lanes[layout][3]) < 0)
            success = false;
    }
    if (fclose(file) != 0)
        success = false;
    return success;
}

Input::~Input() {
    if (controller)
        SDL_GameControllerClose(controller);
}

bool Input::init(Audio* a) {
    audio = a;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0)
        return false;
    initialized = true;
    SDL_GameControllerEventState(SDL_ENABLE);
    openController();
    nextProbeAt = SDL_GetTicks64() + 1000;
    return true;
}

void Input::openController() {
    if (!initialized || controller)
        return;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller)
                return;
        }
    }
}

bool Input::connected() const {
    return controller && SDL_GameControllerGetAttached(controller);
}

std::vector<PadEvent> Input::poll() {
    if (!initialized)
        return {};
    if (controller && !SDL_GameControllerGetAttached(controller)) {
        SDL_GameControllerClose(controller);
        controller = nullptr;
    }
    const Uint64 now = SDL_GetTicks64();
    if (!controller && now >= nextProbeAt) {
        openController();
        nextProbeAt = now + 1000;
    }
    SDL_GameControllerUpdate();
    uint32_t buttons = 0;
    if (connected()) {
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

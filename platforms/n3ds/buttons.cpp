// The buttons of the Nintendo 3DS: their signs in the colours of the console, names and order
#include "../common/signs.inl"
#include "../common/own_pad.inl"

namespace platform {
int buttonSheet(std::vector<uint32_t>& px) {
    static const signs::Set kSet[] = { signs::NINTENDO };
    static const char* const kShoulders[][2] = { { "L", "R" } };
    return signs::sheet(px, kSet, 1, kShoulders);
}
const char* padSign(int b) { return signs::sign(0, b); }
const char* padWord(int b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return "A";
        case SDL_CONTROLLER_BUTTON_B: return "B";
        case SDL_CONTROLLER_BUTTON_X: return "X";
        case SDL_CONTROLLER_BUTTON_Y: return "Y";
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "L";
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "R";
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "ZL";
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "ZR";
        case SDL_CONTROLLER_BUTTON_BACK: return "SELECT";
        default: return nullptr;
    }
}
const int* padLayout() {                                   // jump, whip, weapon, next weapon: as on the Super Nintendo
    static const int d[] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK };
    return d;
}
}

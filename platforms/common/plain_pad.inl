// Answers for a machine that takes any pad: the signs are those of the pad in the hand (Xbox, PlayStation, Nintendo), or as chosen in the menu.
#include "signs.inl"

namespace platform {
namespace {
const signs::Set kSets[] = { signs::PLAYSTATION, signs::XBOX, signs::NINTENDO };
int seenSet = signs::XBOX, chosenSet = -1;                 // an unknown pad is most often a copy of the Xbox one
int padSet() { return chosenSet >= 0 ? chosenSet : seenSet; }
}
const int* padLayout() { return nullptr; }
int buttonSheet(std::vector<uint32_t>& px) {
    static const char* const kShoulders[][2] = { { "L1", "R1" }, { "LB", "RB" }, { "L", "R" } };
    return signs::sheet(px, kSets, 3, kShoulders);
}
const char* padSign(int b) { return signs::sign(padSet(), b); }
const char* padWord(int b) {
    static const char* const kWord[3][6] = { { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1" }, { "A", "B", "X", "Y", "LB", "RB" }, { "A", "B", "X", "Y", "L", "R" } };
    const int k = signs::place(b);
    return k < 0 ? nullptr : kWord[padSet()][k];
}
void padSeen(SDL_GameController* pad) {
    switch (SDL_GameControllerGetType(pad)) {
        case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4: case SDL_CONTROLLER_TYPE_PS5: seenSet = signs::PLAYSTATION; break;
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO: case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: seenSet = signs::NINTENDO; break;
        default: seenSet = signs::XBOX; break;
    }
}
const char* padStyle(int n) {
    static const char* const kName[] = { "AUTO", "PLAYSTATION", "XBOX", "NINTENDO" };
    return n >= 0 && n < 4 ? kName[n] : nullptr;
}
void choosePadStyle(int n) { chosenSet = n >= 1 && n <= 3 ? n - 1 : -1; }
}

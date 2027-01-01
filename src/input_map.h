#pragma once
// Player actions and their bindings, one scheme per device (keyboard / pad). Both schemes work at the same time;
// rebinding one never touches the other. Menus and scenes have one rule everywhere: arrows / d-pad, OK = ENTER, SPACE, the
// jump key / A, back = ESC, BACKSPACE, the whip key / B (Game::handleEvent). Saved in rusty_input.cfg.
#include <SDL.h>
#include "platform.h"
#include "user_file.h"
#include <cstdio>
#include <cctype>
#include <cstring>
#include <string>

enum class Act { UP, DOWN, LEFT, RIGHT, JUMP, WHIP, SUB, OWL, DASH, RUN, PAUSE, MAP, LOOK_UP, LOOK_DOWN, COUNT };
constexpr int kActCount = (int)Act::COUNT;

struct InputMap {
    SDL_Scancode key[kActCount][2];   // [0] main key, [1] second key (SDL_SCANCODE_UNKNOWN = none)
    int pad[kActCount];               // SDL_GameControllerButton

    InputMap() { reset(); }

    void reset() { resetKeys(); resetPad(); }
    void resetKeys() {
        const SDL_Scancode d[kActCount][2] = {
            { SDL_SCANCODE_UP, SDL_SCANCODE_UNKNOWN }, { SDL_SCANCODE_DOWN, SDL_SCANCODE_UNKNOWN },
            { SDL_SCANCODE_LEFT, SDL_SCANCODE_UNKNOWN }, { SDL_SCANCODE_RIGHT, SDL_SCANCODE_UNKNOWN },
            { SDL_SCANCODE_A, SDL_SCANCODE_SPACE }, { SDL_SCANCODE_S, SDL_SCANCODE_LCTRL },
            { SDL_SCANCODE_W, SDL_SCANCODE_UNKNOWN }, { SDL_SCANCODE_Q, SDL_SCANCODE_UNKNOWN },
            { SDL_SCANCODE_Z, SDL_SCANCODE_UNKNOWN }, { SDL_SCANCODE_X, SDL_SCANCODE_LSHIFT },
            { SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN }, { SDL_SCANCODE_TAB, SDL_SCANCODE_M },
            { SDL_SCANCODE_KP_8, SDL_SCANCODE_UNKNOWN }, { SDL_SCANCODE_KP_2, SDL_SCANCODE_UNKNOWN } };
        std::memcpy(key, d, sizeof(key));
        if (platform::traits().pageKeys) {
            key[(int)Act::WHIP][1] = SDL_SCANCODE_UNKNOWN;             // no CTRL there: with W it closes the page
            key[(int)Act::PAUSE][0] = SDL_SCANCODE_RETURN; key[(int)Act::PAUSE][1] = SDL_SCANCODE_ESCAPE;
        }
    }
    void resetPad() {
        static const int d[] = {
            SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
            SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
            SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK };
        const int* own = platform::padLayout();      // a machine with a pad of its own may want another order
        for (int i = 0; i < kActCount; ++i) pad[i] = i < (int)Act::LOOK_UP ? (own ? own : d)[i] : -1;      // to look up and down: the right stick, a button only by choice
    }

    // Held now on either device. Directions also follow the left stick.
    bool held(Act a, const Uint8* ks, SDL_GameController* gc) const {
        const int i = (int)a;
        if (ks && ((key[i][0] != SDL_SCANCODE_UNKNOWN && ks[key[i][0]]) || (key[i][1] != SDL_SCANCODE_UNKNOWN && ks[key[i][1]]))) return true;
        if (!gc) return false;
        if (pad[i] >= 0 && SDL_GameControllerGetButton(gc, (SDL_GameControllerButton)pad[i])) return true;
        if (a == Act::LEFT)  return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX) < -10000;
        if (a == Act::RIGHT) return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX) > 10000;
        if (a == Act::UP)    return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY) < -10000;
        if (a == Act::DOWN)  return SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY) > 10000;
        return false;
    }
    bool isKey(Act a, SDL_Scancode sc) const {
        return sc != SDL_SCANCODE_UNKNOWN && (key[(int)a][0] == sc || key[(int)a][1] == sc);
    }
    bool keyFree(SDL_Scancode sc) const { for (int i = 0; i < kActCount; ++i) if (isKey((Act)i, sc)) return false; return true; }
    bool isPad(Act a, int btn) const { return pad[(int)a] == btn; }

    // New main key for a: the second key is dropped; an action that already used sc gives it up
    // (and gets a's old main key if sc was its main key, so nothing is left unbound).
    void bindKey(Act a, SDL_Scancode sc) {
        const int i = (int)a;
        const SDL_Scancode old = key[i][0];
        for (int j = 0; j < kActCount; ++j) {
            if (j == i) continue;
            if (key[j][0] == sc) key[j][0] = old;
            if (key[j][1] == sc) key[j][1] = SDL_SCANCODE_UNKNOWN;
        }
        key[i][0] = sc;
        key[i][1] = SDL_SCANCODE_UNKNOWN;
    }
    void bindPad(Act a, int btn) {
        const int i = (int)a, old = pad[i];
        if (old < 0) for (int j = 0; j < kActCount; ++j) if (pad[j] == btn && j < (int)Act::LOOK_UP) return;      // nothing to give for it: the button stays where it is needed
        for (int j = 0; j < kActCount; ++j) if (j != i && pad[j] == btn) pad[j] = old;   // swap
        pad[i] = btn;
    }

    std::string keyLabel(Act a) const {
        const int i = (int)a;
        std::string s = scancodeName(key[i][0]);
        if (key[i][1] != SDL_SCANCODE_UNKNOWN) s += " / " + scancodeName(key[i][1]);
        return s;
    }
    static std::string scancodeName(SDL_Scancode sc) {
        if (sc == SDL_SCANCODE_UNKNOWN) return "-";
        std::string s = SDL_GetScancodeName(sc);
        for (auto& c : s) c = (char)std::toupper((unsigned char)c);
        if (s == "ESCAPE") s = "ESC";
        return s.empty() ? "?" : s;
    }
    // short, for a hint in a line: the drawn sign where there is one
    static std::string padSign(int b) { const char* s = platform::padSign(b); return s ? s : padName(b); }
    static std::string padName(int b) {
        if (const char* w = platform::padWord(b)) { const char* s = platform::padSign(b); return !s ? w : std::strlen(w) < 3 ? s : std::string(s) + " " + w; }   // a letter is in its sign already
        switch (b) {
            case SDL_CONTROLLER_BUTTON_A: return "A";
            case SDL_CONTROLLER_BUTTON_B: return "B";
            case SDL_CONTROLLER_BUTTON_X: return "X";
            case SDL_CONTROLLER_BUTTON_Y: return "Y";
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "LB";
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "RB";
            case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "L3";
            case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "R3";
            case SDL_CONTROLLER_BUTTON_START: return "START";
            case SDL_CONTROLLER_BUTTON_BACK: return "SELECT";
            case SDL_CONTROLLER_BUTTON_DPAD_UP: return "D-PAD UP";
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "D-PAD DOWN";
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "D-PAD LEFT";
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "D-PAD RIGHT";
            default: return "-";
        }
    }

    // File: "K <act> <sc0> <sc1>" and "P <act> <button>" lines; unknown lines are ignored.
    void load(const std::string& path) {
        FILE* f = std::fopen(path.c_str(), "r");
        if (!f) return;
        char t; int a, v0, v1;
        char line[64];
        while (std::fgets(line, sizeof(line), f)) {
            if (std::sscanf(line, "%c %d %d %d", &t, &a, &v0, &v1) == 4 && t == 'K' && a >= 0 && a < kActCount
                && v0 >= 0 && v0 < SDL_NUM_SCANCODES && v1 >= 0 && v1 < SDL_NUM_SCANCODES) {
                key[a][0] = (SDL_Scancode)v0; key[a][1] = (SDL_Scancode)v1;
            } else if (std::sscanf(line, "%c %d %d", &t, &a, &v0) == 3 && t == 'P' && a >= 0 && a < kActCount
                       && v0 >= 0 && v0 < SDL_CONTROLLER_BUTTON_MAX) {
                pad[a] = v0;
            }
        }
        std::fclose(f);
        for (int a = (int)Act::LOOK_UP; a < kActCount; ++a)          // a file from before these: their key may have been given to another action
            for (int j = 0; j < (int)Act::LOOK_UP; ++j) if (isKey((Act)j, key[a][0])) key[a][0] = SDL_SCANCODE_UNKNOWN;
    }
    void save(const std::string& path) const {
        std::string f;
        for (int a = 0; a < kActCount; ++a) f += "K " + std::to_string(a) + " " + std::to_string((int)key[a][0]) + " " + std::to_string((int)key[a][1]) + "\n";
        for (int a = 0; a < kActCount; ++a) f += "P " + std::to_string(a) + " " + std::to_string(pad[a]) + "\n";
        userfile::put(path, std::move(f));
    }
};

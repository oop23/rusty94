#pragma once
#include <functional>
#include <string>
// Starts the game and waits for its end, calling idle() meanwhile; show(false) before, show(true) after. False: it could not be started.
bool runGame(const std::string& program, const std::function<void()>& idle, const std::function<void(bool)>& show, bool pretend);

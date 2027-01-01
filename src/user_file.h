// The player's files (progress, settings, buttons): written beside first and then put in place of the old one, so a machine that
// goes dark in the middle never leaves half a save. Where a card is slow (platform writesBehind) a thread of its own does it.
#pragma once
#include "platform.h"
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace userfile {
struct Job { std::string path, data; };
struct Writer {
    SDL_mutex* lock = SDL_CreateMutex();
    SDL_Thread* thread = nullptr;
    std::vector<Job> jobs;
    bool busy = false;                                     // the thread will still look at `jobs`
};
inline Writer& writer() { static Writer w; return w; }
inline void flush() { Writer& w = writer(); if (w.thread) { SDL_WaitThread(w.thread, nullptr); w.thread = nullptr; } }

inline bool store(const std::string& path, const std::string& data) {
    const std::string beside = path + ".tmp";
    std::FILE* f = std::fopen(beside.c_str(), "wb");
    if (!f) return false;
    const bool all = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    if (std::fclose(f) != 0 || !all) { std::remove(beside.c_str()); return false; }
    if (std::rename(beside.c_str(), path.c_str()) == 0) return true;
    std::remove(path.c_str());                             // some systems do not rename over a file that is there
    return std::rename(beside.c_str(), path.c_str()) == 0;
}
inline int work(void*) {
    Writer& w = writer();
    for (;;) {
        SDL_LockMutex(w.lock);
        if (w.jobs.empty()) { w.busy = false; SDL_UnlockMutex(w.lock); return 0; }
        const Job j = std::move(w.jobs.front());
        w.jobs.erase(w.jobs.begin());
        SDL_UnlockMutex(w.lock);
        store(j.path, j.data);
    }
}
// Never waits for the card: what is asked for while the thread writes waits in its list, and a newer text of the same file takes the place of the older one.
inline void put(const std::string& path, std::string data) {
    if (!platform::traits().writesBehind) { store(path, data); return; }
    Writer& w = writer();
    SDL_LockMutex(w.lock);
    bool there = false;
    for (Job& j : w.jobs) if (j.path == path) { j.data = std::move(data); there = true; break; }
    if (!there) w.jobs.push_back({ path, std::move(data) });
    const bool start = !w.busy;
    w.busy = true;
    SDL_UnlockMutex(w.lock);
    if (!start) return;
    flush();                                               // the last one is through: only its name is left
    w.thread = SDL_CreateThread(work, "RustySave", nullptr);
    if (!w.thread) work(nullptr);
}
// before a file is read: everything is on the card, and what was cut off between the two steps is finished
inline const std::string& ready(const std::string& path) {
    flush();
    if (std::FILE* f = std::fopen(path.c_str(), "rb")) std::fclose(f);
    else std::rename((path + ".tmp").c_str(), path.c_str());
    return path;
}
}

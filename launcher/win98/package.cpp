// The whole disc in one file (made by tools/pack_win98.py). Checks itself, unpacks SETUP.EXE alone into the folder for temporary files and
// hands over: SETUP takes the game straight out of this file. A small window in the middle, nothing behind it, as it was then.
#include "dialogs.h"
#include "pack.h"
#include <shellapi.h>
static const Str NAME = L"Rusty '94 Gold";

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    app.start(inst, 500, 344, true); ownLanguage();
    int n = 0; LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n); Str more;                // from the launcher: /update folder process language
    if (n == 5 && !wcscmp(a[1], L"/update") && !wcschr(a[2], L'"')) { pl = a[4][0] == L'1'; more = Str(L" /update \"") + a[2] + L"\" " + std::to_wstring(_wtoi(a[3])) + (pl ? L" 1" : L" 0"); } wchar_t b[2048]; GetModuleFileNameW(nullptr, b, 2048); const fs::path me = b; fs::path dir, to; std::error_code ec; int r = 1;
    const Str title = NAME + L(L" Setup", L" – instalator"), broken = L(L"This file is damaged or incomplete. Please download it again.", L"Ten plik jest uszkodzony albo niekompletny. Pobierz go jeszcze raz.");
    try {
        if (more.empty() && message(nullptr, title, L(L"This will install Rusty '94 Gold on your computer.\n\nDo you wish to continue?", L"Ten program zainstaluje grę Rusty '94 Gold na tym komputerze.\n\nCzy kontynuować?"), { { L(L"&Yes", L"&Tak"), 1 }, { L(L"&No", L"&Nie"), 2 } }, 2, 0, Canvas::ASK) == 2) return 4;
        Pack p; if (!p.open(me) || p.files.empty() || p.files[0].name != L"SETUP.EXE") { sorry(nullptr, title, broken, Canvas::STOP); return 1; }
        GetTempPathW(2048, b); dir = fs::path(b) / (L"~rk" + std::to_wstring(GetCurrentProcessId()) + L".tmp"); to = dir / L"SETUP.EXE"; bool ok = true, stop = false;
        {
            Form f(title, 260, 216, nullptr); f.escape = 2; double t = 0; const wchar_t* what = L(L"Verifying the installer...", L"Sprawdzanie instalatora...");
            f.paint = [&] { f.sunken(12, 30, 236, 134, 0); f.bitmap(L"SMALL", 14, 32); f.text(12, 170, what); wchar_t q[8]; swprintf(q, 8, L"%d%%", (int)(t * 100)); f.text(248 - f.width(q), 170, q); f.bar(12, 188, 156, 18, t); };
            f.button(176, 186, L(L"Cancel", L"Anuluj"), 2); f.show(); const double from = app.now; double drawn = -1;
            for (size_t i = 0; i < p.chunks.size() && ok && !stop; ++i) {
                ok = p.sound(i); t = .6 * (double)(i + 1) / (double)p.chunks.size();
                do if (app.now - drawn > .03 || app.testing) { drawn = app.now; f.again(); stop = f.poll() == 2 || stop; } else if (app.now - from < 1.2 * t) app.tick(); while (ok && !stop && app.now - from < 1.2 * t);
            }
            if (ok && !stop) {
                what = L(L"Extracting Setup...", L"Rozpakowywanie instalatora..."); f.again(); f.poll();
                std::vector<char> d((size_t)p.files[0].size); if (!p.read(0, d.data(), d.size())) ok = false;
                else if (!CreateDirectoryW(dir.c_str(), nullptr) || !std::ofstream(to, std::ios::binary).write(d.data(), (std::streamsize)d.size()).flush()) { f.escape = -1; f.enable(2, false); sorry(&f, title, L(L"Setup cannot write to the temporary folder.", L"Nie można zapisać plików w folderze tymczasowym.")); throw Quit{}; }
                for (const double at = app.now, was = t; t < 1 && !stop && ok;) { t = std::min(1.0, was + (app.now - at) / 1.0 * (1 - was)); f.again(); stop = f.poll() == 2; }
                if (!stop) app.hold(.3);
            }
        }
        if (stop) { r = 4; throw Quit{}; }
        if (!ok) { sorry(nullptr, title, broken, Canvas::STOP); throw Quit{}; }
        Str line = L"\"" + to.wstring() + L"\" /from \"" + me.wstring() + L"\"" + more; STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION q{};
        wchar_t sub[8192]; if (GetEnvironmentVariableW(L"RUSTY98_SCRIPT2", sub, 8192)) SetEnvironmentVariableW(L"RUSTY98_SCRIPT", sub);      // tests: what to press in SETUP
        if (CreateProcessW(to.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, me.parent_path().c_str(), &s, &q)) { AllowSetForegroundWindow(q.dwProcessId); WaitForSingleObject(q.hProcess, INFINITE); DWORD c = 1; GetExitCodeProcess(q.hProcess, &c); r = (int)c; CloseHandle(q.hThread); CloseHandle(q.hProcess); }
        else sorry(nullptr, title, L(L"Setup could not be started.", L"Nie można uruchomić instalatora."));
    } catch (const Quit&) {} catch (const std::exception&) { r = 1; }
    if (!dir.empty()) { for (int i = 0; i < 20 && !DeleteFileW(to.c_str()) && fs::exists(to, ec); ++i) Sleep(100); RemoveDirectoryW(dir.c_str()); }
    return r;
}

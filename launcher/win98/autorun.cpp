// AUTORUN.EXE of the disc, and Rusty94_Launcher.exe beside the installed game: one window to start, set up, install and remove it all.
// The settings go to the game as a note (src/setup_file.h), which it takes over at its next start.
#include "dialogs.h"
#include "../../src/setup_file.h"
#include "../../src/version.h"
#include "update.h"
#include <array>
#include <filesystem>
#include <future>
#include <mmsystem.h>
#include <shellapi.h>
namespace fs = std::filesystem;
static const Str NAME = L"Rusty '94 Gold";
static std::error_code ec;
static fs::path gameIn(const fs::path& d) { for (const wchar_t* n : { L"Rusty94.exe", L"RustyWesternReboot.exe" }) if (!d.empty() && fs::exists(d / n, ec)) return d / n; return {}; }

struct Choice { const char* name; const wchar_t *en, *pl; std::vector<std::array<const wchar_t*, 2>> list; std::vector<int> value; };
static const std::vector<Choice> kChoices{
    { "language", L"Language:", L"Język gry:", { { L"English", L"English" }, { L"Polski", L"Polski" }, { L"日本語", L"日本語" } }, { 0, 1, 2 } },
    { "picture", L"Graphics:", L"Grafika:", { { L"Ultra-HiRez, 400 lines", L"Ultra-HiRez, 400 linii" }, { L"Classic, 200 lines", L"Klasyczna, 200 linii" } }, { 3, 2 } },
    { "aspect", L"Screen shape:", L"Proporcje ekranu:", { { L"4:3", L"4:3" }, { L"Wide", L"Szeroki" } }, { 0, 3 } },
    { "window", L"Window:", L"Okno:", { { L"Normal", L"Zwykłe" }, { L"Largest", L"Największe" }, { L"Full screen", L"Pełny ekran" } }, { 0, 1, 2 } },
    { "crt", L"Monitor lines:", L"Linie monitora:", { { L"Off", L"Wyłączone" }, { L"On", L"Włączone" } }, { 0, 1 } },
    { "music", L"Music:", L"Muzyka:", { { L"CD soundtrack", L"Płyta CD" }, { L"UltimaChip R", L"UltimaChip R" }, { L"PC-98 (YM2608)", L"PC-98 (YM2608)" } }, { 1, 2, 0 } },
    { "effects", L"Sound effects:", L"Efekty:", { { L"Same as the music", L"Jak muzyka" }, { L"UltimaChip R", L"UltimaChip R" }, { L"PC-98", L"PC-98" } }, { 0, 2, 1 } } };

// what the game would start with now: its own files, then the note that waits for it
static setupfile::Wishes present(const fs::path& d) {
    setupfile::Wishes w{ { "language", ja ? 2 : pl }, { "picture", 3 }, { "aspect", 0 }, { "window", 0 }, { "crt", 0 }, { "music", 1 }, { "effects", 0 } };
    { std::ifstream f(d / L"rusty_video.cfg"); std::string s((std::istreambuf_iterator<char>(f)), {}); std::istringstream i(s); std::vector<int> t; for (std::string x; i >> x;) t.push_back(std::atoi(x.c_str())); if (t.size() > 26) { w["picture"] = t[0]; w["crt"] = t[4] != 0; w["effects"] = t[6]; w["window"] = t[26]; } }
    { std::ifstream f(d / L"rusty_save.dat"); std::string a; int west, lang, aspect, music; if (std::getline(f, a) && a.rfind("RSTY1994", 0) == 0 && f >> west >> lang >> aspect >> music) { w["language"] = lang; w["aspect"] = aspect == 3 ? 3 : 0; w["music"] = music; } }
    std::ifstream f(d / L"rusty_setup.cfg"); std::string n; int v; while (f >> n >> v) w[n] = v;
    return w;
}
static void settings(Form& over, const fs::path& d) {
    enum { OK = 1, CANCEL, FIRST = 10 }; using Str8 = std::string; const bool cd = !fs::is_empty(d / L"assets/cd_audio", ec) && !ec;      // the compact installation has no CD: the game plays UltimaChip R then, and so says the list
    auto now = present(d); if (!cd && now["music"] == 1) now["music"] = 2;
    auto kept = setupfile::Wishes{}; { std::ifstream f(d / L"rusty_setup.cfg"); std::string n; int v; while (f >> n >> v) kept[n] = v; }
    Form f(L(L"Rusty '94 Gold Settings", L"Rusty '94 Gold – ustawienia"), 330, 296, &over); f.escape = CANCEL;
    auto row = [](int i) { return i < 5 ? 48 + i * 25 : 194 + (i - 5) * 25; };
    f.paint = [&] { f.frame(12, 34, 306, 144, L(L"Language and Display", L"Język i obraz")); f.frame(12, 180 + 4, 306, 66, L(L"Sound", L"Dźwięk")); for (int i = 0; i < (int)kChoices.size(); ++i) f.text(24, row(i) + 6, L(kChoices[i].en, kChoices[i].pl)); };
    for (int i = 0; i < (int)kChoices.size(); ++i) { const Choice& c = kChoices[i]; Item it{ Item::COMBO, { 130, row(i) + 2, 306, row(i) + 23 }, L"", FIRST + i }; for (const auto& t : c.list) it.list.push_back(L(t[0], t[1])); it.at = 0; for (int k = 0; k < (int)c.value.size(); ++k) if (now.at(c.name) == c.value[k]) it.at = k; if (c.name == Str8("music") && !cd) { it.list.erase(it.list.begin()); it.at = std::max(0, it.at - 1); } f.add(it); }
    f.button(162, 262, L"OK", OK, true); f.button(243, 262, L(L"Cancel", L"Anuluj"), CANCEL); f.focus(FIRST); f.show();
    for (;;) {
        const int id = f.wait(); if (id == CANCEL) return; if (id != OK) continue;
        for (int i = 0; i < (int)kChoices.size(); ++i) { const int v = kChoices[i].value[(size_t)(f.find(FIRST + i)->at + (!cd && kChoices[i].name == Str8("music")))]; if (v != now.at(kChoices[i].name)) kept[kChoices[i].name] = v; }      // only what was changed here
        if (kept.empty()) return;
        std::ofstream o(d / L"rusty_setup.cfg", std::ios::trunc); for (const auto& e : kept) o << e.first << ' ' << e.second << '\n';
        if (o.flush()) return;
        sorry(&f, NAME, L(L"The settings cannot be saved in this folder.", L"W tym folderze nie można zapisać ustawień."));
    }
}

// two sounds and no more: a key that goes down, made here from nothing but sums, and Windows' own chimes when the window opens
static void sound(bool bell) {
    if (app.testing || app.silent) return;
    if (bell) { app.media(L"chimes"); return; }
    static std::vector<char> w;
    if (w.empty()) {
        const int rate = 22050, n = rate / 35; w.resize(44 + (size_t)n * 2); auto put = [&](int at, uint32_t v, int k) { memcpy(&w[(size_t)at], &v, (size_t)k); };
        memcpy(&w[0], "RIFF", 4); put(4, 36 + (uint32_t)n * 2, 4); memcpy(&w[8], "WAVEfmt ", 8); put(16, 16, 4); put(20, 1, 2); put(22, 1, 2); put(24, (uint32_t)rate, 4); put(28, (uint32_t)rate * 2, 4); put(32, 2, 2); put(34, 16, 2); memcpy(&w[36], "data", 4); put(40, (uint32_t)n * 2, 4);
        uint32_t r = 1998; for (int i = 0; i < n; ++i) {
            const double t = (double)i / rate; double v = 0;
            { r = r * 1664525u + 1013904223u; v = ((double)(r >> 16 & 0xFFFF) / 32768 - 1) * std::exp(-t * 700) * .8 + std::sin(6.2831853 * 1500 * t) * std::exp(-t * 260) * .5; }
            const int16_t s = (int16_t)(v * 9000 * std::min(1.0, i / 12.0) * std::min(1.0, (n - i) / 60.0)); memcpy(&w[44 + (size_t)i * 2], &s, 2);
        }
    }
    PlaySoundW((LPCWSTR)w.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// ---- updates
static Str wide(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); Str o((size_t)n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), o.data(), n); return o; }
static fs::path home;                                    // where the game is: beside this program, or where SETUP has put it
static std::string version() { const Str v = !home.empty() && fs::equivalent(home, regText(L"InstallLocation"), ec) ? regText(L"DisplayVersion") : Str(); std::string s; for (const wchar_t c : v) s += (char)c; return s.empty() ? RUSTY_VERSION : s; }
static bool asks() { DWORD v = 0, n = sizeof v; RegGetValueW(HKEY_CURRENT_USER, regKey().c_str(), L"NoUpdateCheck", RRF_RT_REG_DWORD, nullptr, &v, &n); return !v; }
static void asks(bool on) { const DWORD v = !on; RegSetKeyValueW(HKEY_CURRENT_USER, regKey().c_str(), L"NoUpdateCheck", REG_DWORD, &v, sizeof v); }
// the language of this window: the one chosen here last time, else that of Windows
static void speech() {
    if (const Str s = env(L"RUSTY98_PL"); !s.empty()) ja = s == L"2";
    else { ja = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE; DWORD v = 0, n = sizeof v; if (!RegGetValueW(HKEY_CURRENT_USER, regKey().c_str(), L"LauncherLanguage", RRF_RT_REG_DWORD, nullptr, &v, &n) && v < 3) { pl = v == 1; ja = v == 2; } }
    Canvas::japan = ja;
}
// the game, or the computer of 1994, is started and this window steps aside; it is back when they are closed. False: nothing was started
static bool away(Form& f, const fs::path& run, const fs::path& in) {
    SHELLEXECUTEINFOW x{}; x.cbSize = sizeof x; x.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC; x.hwnd = f.h; x.lpVerb = L"open"; x.lpFile = run.c_str(); x.lpDirectory = in.c_str(); x.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&x) || !x.hProcess) return false;
    AllowSetForegroundWindow(GetProcessId(x.hProcess)); ShowWindow(f.h, SW_HIDE);
    while (MsgWaitForMultipleObjects(1, &x.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) app.tick();
    CloseHandle(x.hProcess); f.forget(); return true;
}
template <class T> static bool ready(std::future<T>& f) { return f.valid() && f.wait_for(std::chrono::milliseconds(app.testing ? 33 : 0)) == std::future_status::ready; }      // the clock of a test runs ahead, the server does not

// what is new, and the question; true: the parcel is on the disk, checked
static bool updates(Form& over, update::News& news) {
    enum { YES = 1, NO, START }; const Str title = NAME + L(L" Update", L" – aktualizacja");
    {
        Form w(title, 330, 104, &over, Form::BUSY); w.escape = NO; w.paint = [&] { w.sprite(L"GLOBE", 16, 32, (int)(app.now * 8) % 12 * 32, 32); w.text(62, 42, L(L"Checking for a new version...", L"Sprawdzanie, czy jest nowa wersja...")); }; w.button(127, 72, L(L"Cancel", L"Anuluj"), NO); w.show();
        auto job = std::make_shared<std::future<update::News>>(std::async(std::launch::async, [p = pl] { return update::look(p); }));
        for (const double from = app.now; !ready(*job) || app.now - from < 1.2; w.again()) if (w.poll() == NO) { std::thread([job] { job->wait(); }).detach(); return false; }      // the answer may come when it likes
        news = job->get();
    }
    if (news["version"].empty()) { sorry(&over, title, L(L"The server does not answer. Please try again later.", L"Serwer nie odpowiada. Spróbuj ponownie później.")); return false; }
    const bool have = !update::newer(news["version"], version());
    Form f(title, 440, 330, &over); f.escape = NO; std::vector<Str> lines;
    { std::istringstream i(news["text"]); for (std::string s; std::getline(i, s);) { std::wstringstream words(wide(s)); Str l, q; while (words >> q) { const Str t = l.empty() ? q : l + L" " + q; if (f.width(t) > 380) { lines.push_back(l); l = L"  " + q; } else l = t; } lines.push_back(l); } }
    const uint64_t size = std::strtoull(news["size"].c_str(), nullptr, 10); const int shown = 13;
    f.paint = [&] {
        f.sprite(L"GLOBE", 390, 30, 0, 32); f.text(16, 32, have ? L(L"You have the newest version of the game.", L"Zainstalowana jest najnowsza wersja gry.") : L(L"A new version of the game is available.", L"Dostępna jest nowa wersja gry."), Canvas::BLACK, Canvas::bold);
        f.text(16, 50, Str(L(L"Installed: ", L"Zainstalowana: ")) + wide(version()) + (have ? Str() : Str(L(L"     Newest: ", L"     Najnowsza: ")) + wide(news["version"]) + L(L"     Download: ", L"     Do pobrania: ") + std::to_wstring((size >> 20) + 1) + L" MB"));
        f.text(16, 72, L(L"What is new:", L"Co nowego:")); f.sunken(16, 88, 408, 180, Canvas::WHITE); for (int i = 0; i < shown && f.slide.pos + i < (int)lines.size(); ++i) f.text(22, 92 + i * 13, lines[(size_t)(f.slide.pos + i)]);
    };
    f.scroll(406, 90, 176, (int)lines.size() - shown, shown); f.add({ Item::CHECK, { 16, 276, 330, 292 }, L(L"Check for a new version when this window &opens", L"&Sprawdzaj nową wersję przy uruchomieniu"), START, asks() });
    if (have) f.button(349, 300, L"OK", NO, true); else { f.button(236, 300, L(L"&Update", L"&Aktualizuj"), YES, true, false, 100); f.button(349, 300, L(L"Not Now", L"Nie teraz"), NO); }
    f.show(); for (;;) { const int id = f.wait(); if (id == START) asks(f.find(START)->on); if (id == NO) return false; if (id == YES) break; }
    // ---- bring it
    std::atomic<uint64_t> done{ 0 }; std::atomic<bool> stop{ false }; const auto want = news; auto job = std::async(std::launch::async, [&] { return update::bring(want, done, stop); }); const double from = app.now;
    {
// the window in which files came down from the net in 1998
        Form w(title, 400, 200, &f); w.escape = NO; w.button(309, 168, L(L"Cancel", L"Anuluj"), NO); double speed = 0, seen = from, was = 0; int percent = -1;
        w.paint = [&] {
            const double d = (double)done, all = (double)size; w.sprite(L"GLOBE", 20, 30, 0, 32); w.flight(app.now, 46, 318, 30);
            w.text(16, 72, L(L"Saving:", L"Zapisywanie:")); w.text(16, 86, wide(news["file"]) + L(L" from ", L" z ") + update::host()); w.bar(16, 104, 368, 14, d / all);
            wchar_t b[128]; w.text(16, 126, L(L"Estimated time left:", L"Pozostały czas:")); w.text(16, 141, L(L"Download to:", L"Zapisywanie w:")); w.text(16, 156, L(L"Transfer rate:", L"Szybkość transferu:"));
            if (speed > 0) { const int s = (int)std::ceil((all - d) / speed); if (s > 59) swprintf(b, 128, L(L"%d min %d sec", L"%d min %d s"), s / 60, s % 60); else swprintf(b, 128, L(L"%d sec", L"%d s"), s); } else b[0] = 0;
            wchar_t c[64]; swprintf(c, 64, L(L"%.1f of %.1f MB copied", L"%.1f z %.1f MB"), d / 1048576, all / 1048576); Str left = Str(b) + (b[0] ? L" (" : L"(") + c + L")"; if (pl) std::replace(left.begin(), left.end(), L'.', L','); w.text(126, 126, left);
            Str to = update::parcel().wstring(); if (w.width(to) > 258) { while (w.width(L"..." + to) > 258) to.erase(0, 1); to = L"..." + to; } w.text(126, 141, to);
            if (speed > 0) { if (speed < 1048576) swprintf(b, 128, L"%.1f KB/s", speed / 1024); else swprintf(b, 128, L"%.2f MB/s", speed / 1048576); Str r = b; if (pl) std::replace(r.begin(), r.end(), L'.', L','); w.text(126, 156, r); }
        };
        w.show(); double drawn = 0;
        while (!ready(job)) {
            if (w.poll() == NO) stop = true;
            if (app.now - seen > .5) { const double d = (double)done, v = (d - was) / (app.now - seen); speed = speed > 0 ? speed * .7 + v * .3 : v; seen = app.now; was = d; }
            if (const int p = (int)((double)done / (double)size * 100); p != percent) { percent = p; w.name(std::to_wstring(p) + L(L"% of ", L"% – ") + wide(news["file"]) + L(L" Completed", L"")); }
            if (app.now - drawn > .05) { drawn = app.now; w.again(); }
        }
    }
    const bool ok = job.get(); if (!ok && !stop) sorry(&f, title, L(L"The update could not be downloaded, or it does not match its checksum. Nothing has been changed.", L"Nie udało się pobrać aktualizacji albo nie zgadza się jej suma kontrolna. Nic nie zostało zmienione."));
    return ok && !stop;
}

enum { PLAY = 1, SET, DOS, BOOK, INSTALL, REMOVE, DISC, BYE, SPEECH, NEWS };
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    if (env(L"RUSTY98_SCRIPT").empty()) { CreateMutexW(nullptr, FALSE, L"Rusty94GoldAutorun"); if (GetLastError() == ERROR_ALREADY_EXISTS) { if (HWND h = FindWindowW(L"Rusty98", NAME.c_str())) { if (IsWindowVisible(h)) { ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); } } return 0; } }
    SetProcessDPIAware(); const bool low = App::fit(646, 356) > App::fit(646, 462) || !env(L"RUSTY98_LOW").empty(); const int cut = low ? 106 : 0;      // a flatter picture, where the whole can then be larger
    app.start(inst, 646, 462 - cut); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); ownLanguage(); speech();
    wchar_t b[2048]; GetModuleFileNameW(nullptr, b, 2048); const fs::path here = fs::path(b).parent_path(); const bool disc = fs::exists(here / L"SETUP.EXE", ec);
    bool listed = false;                                     // SETUP has put a game somewhere
    auto look = [&] { const fs::path was = home; const bool l = listed; const Str r = regText(L"InstallLocation"); listed = !r.empty() && fs::exists(fs::path(r) / L"INSTALL.LOG", ec); home = !disc && !gameIn(here).empty() ? here : listed ? fs::path(r) : fs::path(); if (!gameIn(home).empty()) {} else home.clear(); return was != home || l != listed; };
    look(); std::string found;                               // a newer version, when the server has one
    static const wchar_t* t[10][4] = {
        { L"&Play", L"&Graj", L"Start Rusty '94 Gold.", L"Uruchom Rusty '94 Gold." }, { L"&Settings...", L"&Ustawienia...", L"Language, graphics and sound.", L"Język, obraz i dźwięk." },
        { L"&MS-DOS", L"&MS-DOS", L"The MS-DOS edition of 1994.", L"Wydanie dla MS-DOS z 1994 roku." }, { L"Ma&nual", L"&Instrukcja", L"Read the manual (PDF).", L"Podręcznik gry (PDF)." },
        { L"&Install...", L"&Zainstaluj...", L"Install or add components.", L"Instalacja lub nowe składniki." }, { L"&Uninstall...", L"&Odinstaluj...", L"Remove the game.", L"Usunięcie gry z komputera." },
        { L"&Browse", L"&Przeglądaj", L"View the files on the disc.", L"Pliki na płycie." }, { L"E&xit", L"&Koniec", L"", L"" },
        { L"Up&date...", L"&Aktualizuj...", L"Look for a new version.", L"Sprawdź, czy jest nowa wersja." }, { L"&Game folder", L"&Folder gry", L"The game's files and your saves.", L"Pliki gry i zapisy." } };
    // without a disc there is nothing to install from: beside the installed game that place belongs to the updates, and the files are those of the game
    auto line = [&](int i) { return disc ? i : i == 4 ? 8 : i == 6 ? 9 : i; };
    Form f(NAME, 646, 462 - cut, nullptr); f.escape = BYE; const int top = 282 - cut; auto X = [](int i) { return i < 4 ? 14 : 332; }; auto Y = [&](int i) { return top + i % 4 * 37; };
    f.paint = [&] {
        f.bitmap(low ? L"POSTER2" : L"POSTER", 3, 21); f.line(3, 277 - cut, f.W - 6);
        for (int i = 0; i < 8; ++i) { if (i) f.bitmap(L"ICONS", X(i), Y(i) + 2, (line(i) - 1) * 32, 32); else f.icon(L"IDI_ICON1", X(i), Y(i) + 2); const Item* k = f.find(!disc && i == 4 ? (int)NEWS : PLAY + i); f.text(X(i) + 138, Y(i) + 11, L(t[line(i)][2], t[line(i)][3]), k && k->off ? Canvas::SHADE : Canvas::BLACK); }
        f.line(12, 432 - cut, f.W - 24); Str s = home.empty() ? Str(L(L"Not installed", L"Gra nie jest zainstalowana")) : Str(L(L"Installed in: ", L"Zainstalowano w: ")) + home.wstring(); if (!found.empty()) s = Str(L(L"New version: ", L"Nowa wersja: ")) + wide(found); if (f.width(s) > 400) { while (f.width(s + L"...") > 400) s.pop_back(); s += L"..."; } f.text(14, 441 - cut, s, found.empty() ? Canvas::BLACK : Canvas::NAVY, found.empty() ? nullptr : Canvas::bold);
    };
    auto fill = [&] {
                f.clear(); const fs::path book = !home.empty() && fs::exists(home / L(L"Manual.pdf", L"Instrukcja.pdf"), ec) ? home : here;
        const bool off[8] = { home.empty(), home.empty(), home.empty() || !fs::exists(home / L"Rusty94_DOS.exe", ec), !fs::exists(book / L(L"Manual.pdf", L"Instrukcja.pdf"), ec), !disc && home.empty(), !listed || !fs::exists(fs::path(regText(L"InstallLocation")) / L"UNINST.EXE", ec), false, false };
        for (int i = 0; i < 8; ++i) f.button(X(i) + 42, Y(i) + 6, L(t[line(i)][0], t[line(i)][1]), !disc && i == 4 ? (int)NEWS : PLAY + i, i == (home.empty() ? 4 : 0), off[i], 88);
        if (disc) f.button(424, 436 - cut, L(L"Up&date...", L"&Aktualizuj..."), NEWS, false, home.empty(), 96);
        f.add({ Item::COMBO, { 532, 437 - cut, 634, 458 - cut }, L"", SPEECH, false, false, false, L"", { L"English", L"Polski", L"日本語" }, ja ? 2 : pl });
    };
    fill(); f.show(); sound(true); fs::path run, in; Str how; double looked = 0;
    DeleteFileW(update::parcel().c_str()); std::shared_ptr<std::future<update::News>> hint; if (!home.empty() && asks() && (!app.testing || !env(L"RUSTY98_UPDATE").empty())) hint = std::make_shared<std::future<update::News>>(std::async(std::launch::async, [p = pl] { return update::look(p); }));
    try {
        for (;;) {
            const int id = f.poll();
            if (app.now - looked > 1) { looked = app.now; if (look()) fill(); }                 // SETUP may have ended meanwhile
            if (hint && ready(*hint)) { auto n = hint->get(); hint.reset(); if (!n.empty() && update::newer(n["version"], version())) { found = n["version"]; fill(); } }
            if (!id) continue;
            if (id < SPEECH || id == NEWS) sound(false);
            if (id == BYE) break;
            if (id == SPEECH) { const int n = f.find(SPEECH)->at; pl = n == 1; Canvas::japan = ja = n == 2; const DWORD v = (DWORD)n; RegSetKeyValueW(HKEY_CURRENT_USER, regKey().c_str(), L"LauncherLanguage", REG_DWORD, &v, sizeof v); fill(); f.focus(SPEECH); }
            if (id == SET) settings(f, home);
            if (id == NEWS) { update::News n; if (updates(f, n)) { run = update::parcel(); in = run.parent_path(); how = L"/update \"" + home.wstring() + (home.has_relative_path() ? L"\" " : L".\" ") + std::to_wstring(GetCurrentProcessId()) + (pl ? L" 1" : L" 0"); break; } }
            if (id == PLAY || id == DOS) {
                run = id == PLAY ? gameIn(home) : home / L"Rusty94_DOS.exe"; in = home; if (app.testing) break;
                if (away(f, run, in)) { look(); fill(); f.show(); }
                run.clear(); continue;
            }
            if (id == INSTALL) { run = here / L"SETUP.EXE"; in = here; break; }
            if (id == REMOVE) { in = fs::path(regText(L"InstallLocation")); run = in / L"UNINST.EXE"; break; }
            if (app.testing) continue;
            if (id == BOOK) { const fs::path n = L(L"Manual.pdf", L"Instrukcja.pdf"); ShellExecuteW(f.h, L"open", (!home.empty() && fs::exists(home / n, ec) ? home / n : here / n).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
            if (id == DISC) ShellExecuteW(f.h, L"explore", (disc ? here : home).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    } catch (const Quit&) {}
    if (!run.empty() && (!app.testing || !how.empty())) {
        if (how.empty()) ShellExecuteW(f.h, L"open", run.c_str(), nullptr, in.c_str(), SW_SHOWNORMAL);
        else { Str line = L"\"" + run.wstring() + L"\" " + how; STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{}; if (app.testing) { SetEnvironmentVariableW(L"RUSTY98_SCRIPT", L"900 shot x"); SetEnvironmentVariableW(L"RUSTY98_SCRIPT2", L"900 shot x"); } if (CreateProcessW(run.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, in.c_str(), &s, &p)) { AllowSetForegroundWindow(p.dwProcessId); CloseHandle(p.hThread); CloseHandle(p.hProcess); } }
    }
    if (!app.testing && !app.silent) app.hold(.05);
    if (hint) std::_Exit(0);                                 // a server that is slow to answer must not keep the window's process alive
    return 0;
}

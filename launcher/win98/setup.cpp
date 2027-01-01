// SETUP.EXE and UNINST.EXE of the reissue of 1998 (one program, two names): "InstallKnight", our own wizard in the manner of its time.
// This one really installs: unpacks the game from DATA1.PAK (or from the one-file package, /from), makes the shortcuts, writes itself
// down in the list of programs of this user, and can take it all away again. It touches only what it has put there itself (INSTALL.LOG).
// No rights of an administrator, nothing of the system changed, no sound but Windows' own: at a message, at the start and when all is done. A tune
// plays all the while and can be switched off on every page; the drive of those days is there for whoever asks for it.
#include "dialogs.h"
#include "pack.h"
#include "sound.h"
#include "../../src/version.h"
#include "update.h"
#include <chrono>
#include <future>
#include <set>
#include <shellapi.h>

static const Str NAME = L"Rusty '94 Gold", WIZ = L"InstallKnight";
static fs::path self() { wchar_t b[2048]; GetModuleFileNameW(nullptr, b, 2048); return b; }
static const Str kRoot = env(L"RUSTY98_ROOT");               // tests: shortcuts go here
static Str mb(unsigned long long b) { wchar_t t[32]; swprintf(t, 32, L"%.0f MB", (double)b / 1048576 + .5); return t; }
static fs::path folder(int id, const wchar_t* test) { if (!kRoot.empty()) return fs::path(kRoot) / test; wchar_t b[MAX_PATH]{}; SHGetFolderPathW(nullptr, id, nullptr, 0, b); return b; }
static fs::path programs() { return folder(CSIDL_PROGRAMS, L"Programs") / NAME; }
static fs::path desktop() { return folder(CSIDL_DESKTOPDIRECTORY, L"Desktop"); }
static fs::path remover(int n = 0) { wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); return fs::path(t) / (n ? L"rusty_uninst" + std::to_wstring(n + 1) + L".exe" : Str(L"rusty_uninst.exe")); }
static Str atWork(const fs::path& d) { Str s = d.wstring(); for (wchar_t& c : s) c = c == L'\\' || c == L'/' ? L'|' : (wchar_t)towlower(c); return L"Rusty94GoldRemove" + s.substr(s.size() > 200 ? s.size() - 200 : 0); }      // while this game is being removed
static std::unique_ptr<Pack> pack;                           // null: the game lies unpacked in a folder

// ---- the parts
struct File { fs::path rel; unsigned long long size; int part; unsigned long long at = 0; };
struct Part { const wchar_t *en, *pl, *helpEn, *helpPl; unsigned long long size = 0; bool on = true; };
static std::vector<Part> parts{
    { L"Rusty '94 (required)", L"Rusty '94 (wymagane)", L"The game, its graphics, UltimaChip R and PC-98 music.", L"Gra z grafiką oraz muzyką UltimaChip R i PC-98." },
    { L"CD soundtrack", L"Muzyka z płyty CD", L"The album recordings. Without them UltimaChip R plays.", L"Nagrania z albumu. Bez nich gra UltimaChip R." },
    { L"MS-DOS launcher", L"Launcher MS-DOS", L"The MS-DOS edition of 1994 with its setup program.", L"Wydanie z 1994 roku z własnym programem SETUP." },
    { L"Manuals", L"Instrukcje", L"The manual in English and Polish (PDF).", L"Podręcznik po polsku i angielsku (PDF)." } };
static std::vector<File> files;
static fs::path archive;
static Band band;
static int drive = 0;                                        // how many times faster than a player of music the disc is read; 0: as fast as it goes
static fs::path source;
static int partOf(const fs::path& r) {
    const Str s = r.generic_wstring();
    if (s.rfind(L"assets/cd_audio/", 0) == 0) return 1;
    if (s.rfind(L"Rusty94_DOS", 0) == 0 || s.rfind(L"assets/launcher/", 0) == 0) return 2;
    return r.extension() == L".pdf" ? 3 : 0;
}
static unsigned long long chosen() { unsigned long long n = 0; for (const Part& p : parts) if (p.on) n += p.size; return n; }
static fs::path standing(fs::path d) { std::error_code ec; while (!d.empty() && !fs::exists(d, ec) && d != d.parent_path()) d = d.parent_path(); return d; }
static unsigned long long room(const fs::path& d) { std::error_code ec; const fs::path at = standing(d); if (!at.is_absolute()) return 0; const auto s = fs::space(at, ec); return ec ? 0 : s.available; }
static fs::path gameExe(const fs::path& d) { std::error_code ec; for (const wchar_t* n : { L"Rusty94.exe", L"RustyWesternReboot.exe" }) if (fs::exists(d / n, ec)) return d / n; return d / L"Rusty94.exe"; }

// ---- behind the dialogues: night falling from blue to black, the name of the program, the pictures and three gauges while it works
class Night : public Form {
public:
    double level[3] = {}; bool work = false; int bill = -1;
    Night() : Form(NAME + L(L" Setup", L" – instalator"), 0, 0, nullptr, WHOLE) { paint = [this] { sky(); }; }
private:
    void sky() {
        gradient(0, 0, W, H, RGB(0, 0, 232), RGB(0, 0, 8), true); sprite(L"SKY", work ? (W - 640) / 2 : W - 640, H - 400, 0, 0, true);      // the castle in the moonlight, in nothing but blue
        text(27, 19, NAME, 0, big); text(24, 16, NAME, WHITE, big);
        if (!work) return;
        if (bill >= 0 && H >= 516) {                          // on a small screen the window that copies needs the place
            wchar_t n[16]; swprintf(n, 16, L"BILL%d", bill); const int x = W - 400 - 24, y = H < 620 ? 12 : 72;
            fill(x + 4, y + 4, 408, 268, 0); raised(x - 4, y - 4, 408, 268); bitmap(n, x, y);
            static const wchar_t* t[5][2] = { { L"The castle has woken", L"Zamek się obudził" }, { L"A whip, a cape and ten rounds", L"Bicz, peleryna i dziesięć rund" }, { L"Every picture drawn anew", L"Każdy obraz narysowany na nowo" }, { L"Three sound cards in one game", L"Trzy karty dźwiękowe w jednej grze" }, { L"Now for Windows 95 and 98!", L"Teraz dla Windows 95 i 98!" } };
            middle(x + 202, y + 273, t[bill][pl], 0, tall); middle(x + 200, y + 271, t[bill][pl], RGB(255, 255, 128), tall);
        }
        const int gx = 12, gy = H - 176; bitmap(L"GAUGES", gx, gy);       // this file, the whole disc, how full the hard disk is
        static const COLORREF c[3] = { NAVY, RGB(0, 128, 128), RGB(128, 0, 128) };
        for (int i = 0; i < 3; ++i) for (int k = 0, n = (int)std::lround(std::clamp(level[i], 0.0, 1.0) * 10); k < n; ++k) fill(gx + 17 + i * 35, gy + 71 - k * 6, 9, 5, c[i]);
        const bool low = level[2] > .95; const int sx = gx + 78, sy = gy + 129;
        const POINT p[8] = { { sx + 8, sy }, { sx + 18, sy }, { sx + 26, sy + 8 }, { sx + 26, sy + 18 }, { sx + 18, sy + 26 }, { sx + 8, sy + 26 }, { sx, sy + 18 }, { sx, sy + 8 } };
        HPEN pen = CreatePen(PS_SOLID, 1, low ? WHITE : SHADE); HBRUSH br = CreateSolidBrush(low ? RGB(208, 0, 0) : FACE); HGDIOBJ o1 = SelectObject(dc, pen), o2 = SelectObject(dc, br);
        Polygon(dc, p, 8); SelectObject(dc, o1); SelectObject(dc, o2); DeleteObject(pen); DeleteObject(br);
        middle(sx + 13, sy + 7, L(L"Low", L"Mało"), low ? WHITE : SHADE);
    }
};

// ---- dialogues
enum Id { NEXT = 1, BACK, CANCEL, YES, NO, BROWSE, PATH, LANG, T1, T2, T3, C0, C1, C2, C3, DESK, MENU, RUN, README, SAVES, M1, M2, M3, DRIVE, MUSIC };
static bool leave(Form& f) { return message(&f, L(L"Exit Setup", L"Zakończ instalację"), L(L"Setup is not complete. If you exit now, Rusty '94 Gold will not be installed.\n\nDo you want to exit?", L"Instalacja nie została ukończona. Jeśli teraz wyjdziesz, gra Rusty '94 Gold nie zostanie zainstalowana.\n\nCzy zakończyć?"), { { L(L"Resume", L"Wróć"), NO }, { L(L"Exit Setup", L"Zakończ"), YES } }, NO, 0, Canvas::ASK) == YES; }

// the wizard: one window that stays where it was put, and pages in it: the picture on the left, the text, three buttons
class Wizard : public Form {
public:
    static constexpr int X = 158, Y = 34;
    const wchar_t* side = L"SIDE";
    explicit Wizard(Form* over) : Form(L"", 500, 344, over) { escape = CANCEL; }
    // extra() adds controls, draw() paints more; heard() may take an id for itself
    int page(const Str& t, const Str& say, std::function<void()> extra, std::function<void()> draw, std::function<bool(int)> heard = nullptr, bool first = false, bool last = false, const Str& head = L"") {
        clear(); name(t);
        paint = [=, this] { sunken(14, 32, 134, 250, 0); bitmap(last ? L"SIDE2" : side, 16, 34); int y = Y; if (!head.empty()) y = para(X, Y - 2, 326, head, BLACK, tall) + 10; para(X, y, 326, say); if (draw) draw(); const int b = width(WIZ); text(15, 291, WIZ, WHITE); text(14, 290, WIZ, SHADE); line(20 + b, 296, W - 34 - b); };
        if (extra) extra();
        button(238, 308, L(L"< &Back", L"< &Wstecz"), BACK, false, first); button(313, 308, last ? L(L"Finish", L"Zakończ") : L(L"&Next >", L"&Dalej >"), NEXT, true); button(409, 308, L(L"Cancel", L"Anuluj"), CANCEL, false, last);
        if (last) escape = NEXT; else add({ Item::CHECK, { 14, 313, 110, 329 }, L(L"&Music", L"&Muzyka"), MUSIC, band.music() });
        show();
        for (;;) { const int id = wait(); if (id == CANCEL) { if (leave(*this)) throw Quit{}; } else if (id == MUSIC) band.music(find(MUSIC)->on); else if (id == NEXT || id == BACK || (heard && heard(id))) return id; }
    }
};

static void language() {
    Form f(L"Choose Setup Language", 330, 140, nullptr); f.escape = CANCEL;
    f.paint = [&] { f.icon(L"IDI_ICON1", 16, 36); f.para(62, 34, 250, L"Select the language for this installation from the choices below."); };
    f.add({ Item::COMBO, { 62, 66, 312, 87 }, L"", LANG, false, false, false, L"", { L"English", L"Polski" }, PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_POLISH });
    f.button(150, 104, L"OK", NEXT, true); f.button(237, 104, L"Cancel", CANCEL); f.focus(LANG); f.show();
    for (;;) { const int id = f.wait(); if (id == CANCEL) throw Quit{}; if (id == NEXT) break; }
    pl = f.find(LANG)->at == 1;
}
// the picture of the program in the middle, the little window low at the right; what the game consists of is counted meanwhile
static bool prepare(const fs::path& from) {
    std::error_code ec; bool ok = false;
    {
        Form s(NAME, 464, 260, nullptr, Form::PLAIN); s.paint = [&] { s.bitmap(L"SPLASH", 0, 0); s.edge(0, 0, s.W, s.H, Canvas::BLACK, Canvas::BLACK); }; s.show();
        Form f(NAME + L(L" Setup", L" – instalator"), 380, 134, &s, Form::CORNER | Form::BUSY); double t = 0; f.escape = CANCEL;
        f.paint = [&] { f.bitmap(L"MOON", 12, 32); f.edge(11, 31, 82, 92, Canvas::SHADE, Canvas::WHITE); f.para(106, 32, 262, Str(L(L"Setup is preparing the ", L"Trwa przygotowywanie kreatora ")) + WIZ + L(L" Wizard, which will guide you through the rest of the setup process. Please wait.", L", który przeprowadzi przez dalszą część instalacji. Proszę czekać.")); f.bar(106, 98, 218, 18, t); wchar_t b[8]; swprintf(b, 8, L"%d %%", (int)(t * 100)); f.text(332, 101, b); };
        f.show(); const double start = app.now;
        if (!from.empty() && !fs::is_directory(from, ec)) { pack = std::make_unique<Pack>(); if (pack->open(from)) for (const auto& e : pack->files) if (e.name != L"SETUP.EXE") files.push_back({ e.name, e.size, partOf(e.name), e.at }); }
        else for (auto i = fs::recursive_directory_iterator(source, ec); !ec && i != fs::recursive_directory_iterator(); i.increment(ec)) if (i->is_regular_file(ec)) { const fs::path r = fs::relative(i->path(), source, ec); files.push_back({ r, i->file_size(ec), partOf(r) }); }
        for (const File& i : files) { parts[i.part].size += i.size; if (i.rel == L"Rusty94.exe" || i.rel == L"RustyWesternReboot.exe") ok = true; }
        while (t < 1) { if (f.poll() == CANCEL) throw Quit{}; const int was = (int)(t * 100); t = std::min(1.0, (app.now - start) / 1.6); if ((int)(t * 100) != was) f.again(); }
    }
    if (!ok) sorry(nullptr, NAME + L(L" Setup", L" – instalator"), L(L"The file DATA1.PAK is missing or damaged. Please copy the disc again.", L"Brakuje pliku DATA1.PAK albo jest on uszkodzony. Skopiuj płytę jeszcze raz."), Canvas::STOP);
    return ok;
}
static Str browse(Form& f, const Str& now) {
    if (app.testing) return now;
    BROWSEINFOW b{}; b.hwndOwner = f.h; b.lpszTitle = L(L"Select the folder where the Rusty94 folder will be created.", L"Wskaż folder, w którym ma powstać folder Rusty94."); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    Str r = now; if (LPITEMIDLIST l = SHBrowseForFolderW(&b)) { wchar_t t[MAX_PATH]; if (SHGetPathFromIDListW(l, t)) { fs::path p = t; if (p.filename() != L"Rusty94") p /= L"Rusty94"; r = p.wstring(); } CoTaskMemFree(l); }
    return r;
}
// a place we may put the game: a full path, not the root of a disk, not a folder with somebody else's things in it
static Str wrong(const fs::path& d) {
    std::error_code ec;
    if (!d.is_absolute() || d == d.root_path()) return L(L"Please give a full path, for example C:\\Games\\Rusty94.", L"Podaj pełną ścieżkę, na przykład C:\\Gry\\Rusty94.");
    if (d.wstring().find_first_of(L"*?\"<>|") != Str::npos || d.wstring().find(L':', 2) != Str::npos || d.wstring().size() > 150) return L(L"The path is too long or contains characters that are not allowed.", L"Ścieżka jest za długa albo są w niej niedozwolone znaki.");
    if (fs::exists(d, ec) && !fs::is_directory(d, ec)) return L(L"There is a file with this name.", L"Istnieje już plik o tej nazwie.");
    if (fs::exists(d, ec) && !fs::is_empty(d, ec) && !fs::exists(d / L"INSTALL.LOG", ec)) return L(L"This folder is not empty. Please choose a new one, so that your files are not mixed with the game.", L"Ten folder nie jest pusty. Wybierz nowy, aby pliki gry nie pomieszały się z innymi.");
    if (!source.empty() && fs::equivalent(d, source, ec)) return L(L"The game cannot be installed onto its own disc.", L"Nie można zainstalować gry na jej własnej płycie.");
    return L"";
}

static bool link(const fs::path& at, const fs::path& to, const Str& args, const Str& tip) {
    IShellLinkW* l = nullptr; IPersistFile* f = nullptr; bool ok = false; std::error_code ec; fs::create_directories(at.parent_path(), ec);
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&l))) {
        l->SetPath(to.c_str()); l->SetWorkingDirectory(to.parent_path().c_str()); l->SetArguments(args.c_str()); l->SetDescription(tip.c_str());
        if (SUCCEEDED(l->QueryInterface(IID_IPersistFile, (void**)&f))) { ok = SUCCEEDED(f->Save(at.c_str(), TRUE)); f->Release(); }
        l->Release();
    }
    return ok;
}
static bool writeRegistry(const fs::path& d, unsigned long long bytes) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, regKey().c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr)) return false;
    bool ok = true;
    auto s = [&](const wchar_t* n, const Str& v) { ok &= !RegSetValueExW(k, n, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)(v.size() + 1) * 2); }; auto n = [&](const wchar_t* a, DWORD v) { ok &= !RegSetValueExW(k, a, 0, REG_DWORD, (const BYTE*)&v, 4); };
    s(L"DisplayName", NAME); s(L"DisplayVersion", L"" RUSTY_VERSION); s(L"DisplayIcon", gameExe(d).wstring()); s(L"Publisher", L"Nightwick Classics (fan project)"); s(L"InstallLocation", d.wstring()); s(L"UninstallString", L"\"" + (d / L"UNINST.EXE").wstring() + L"\""); n(L"EstimatedSize", (DWORD)(bytes / 1024)); n(L"NoModify", 1); n(L"NoRepair", 1);
    RegCloseKey(k); return ok;
}

static fs::path hub(const fs::path& d) { std::error_code ec; const fs::path p = d / L"Rusty94_Launcher.exe"; return fs::exists(p, ec) ? p : gameExe(d); }      // what the icons open: the launcher, and the game only where there is none
struct Log { std::vector<fs::path> files, links; };          // what we have made, so that it can be taken away
static bool saveLog(const fs::path& d, const Log& l) { std::ofstream f(d / L"INSTALL.LOG", std::ios::binary); f << "InstallKnight 1\n"; for (auto& i : l.files) f << "F " << utf8(i.generic_wstring()) << "\n"; for (auto& i : l.links) f << "L " << utf8(i.wstring()) << "\n"; return (bool)f.flush(); }
static bool ourLink(const fs::path& p) { return p.extension() == L".lnk" && (p.parent_path() == programs() || p.parent_path() == desktop()); }
static Log readLog(const fs::path& d) { Log l; std::ifstream f(d / L"INSTALL.LOG", std::ios::binary); std::string s; if (!std::getline(f, s) || s.rfind("InstallKnight", 0)) return l; while (std::getline(f, s)) { if (s.size() < 3) continue; const fs::path p = wide(s.substr(2)); if (s[0] == 'F' && safe(p)) l.files.push_back(p); if (s[0] == 'L' && ourLink(p)) l.links.push_back(p); } return l; }
static void emptyFolders(const fs::path& d, const std::vector<fs::path>& f) {      // only those that nothing is left in
    std::set<fs::path> s; for (const auto& i : f) for (fs::path p = i.parent_path(); !p.empty(); p = p.parent_path()) s.insert(p);
    std::vector<fs::path> v(s.begin(), s.end()); std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.wstring().size() > b.wstring().size(); });
    for (const auto& p : v) RemoveDirectoryW((d / p).c_str());
    std::error_code ec; for (int i = 0; !RemoveDirectoryW(d.c_str()) && GetLastError() == ERROR_DIR_NOT_EMPTY && fs::is_empty(d, ec) && i < 20; ++i) Sleep(50);
}

// Unpacks straight to where the game will stand. The work goes on beside the windows, so that they can always be moved and answered.
// A disc is not read evenly. The laser runs over the spiral and must first find its place, the motor slows down and picks up again, a
// speck of dust makes it try once more; and a fast drive is only as fast as its name says at the edge, where the track is longest.
class Drive {
public:
    // may it have read n bytes more by now? at: how far on the disc we are, 0..1. Says so by the time at which they will have come
    double read(size_t n, double at, double now) {
        if (now >= next_) {
            const int k = rnd(12); const double lost = k == 0 ? 1.6 : .12 + rnd(30) * .01;
            time_ = std::max(time_, now) + lost; now_ = k == 0 ? .25 : std::min(now_, .55); next_ = now + lost + (k < 5 ? .5 : 2) + rnd(40) * .1; want_ = .72 + rnd(33) * .01;
        }
        const double pace = drive * 153600.0 * now_ * (drive > 10 ? .45 + .55 * at : 1), t = (double)n / pace; now_ += (want_ - now_) * std::min(1.0, t * 1.1); time_ = std::max(time_, now - .4) + t; return time_;
    }
    void start(double now) { time_ = now; next_ = now + 2; now_ = .2; }
private:
    double time_ = 0, next_ = 0, now_ = .2, want_ = 1; unsigned seed_ = 1998;
    int rnd(int n) { seed_ = seed_ * 1664525u + 1013904223u; return (int)(seed_ >> 16) % n; }
};
static const int kDrives[5] = { 0, 24, 8, 3, 2 };
static Str during(int v, unsigned long long bytes) { if (!v) return L(L"Full speed, no waiting", L"Pełna prędkość, bez czekania"); wchar_t b[64]; swprintf(b, 64, L(L"%dx, about %d min", L"%dx, około %d min"), v, std::max(1, (int)std::lround((double)bytes / (v * 153600.0 * (v > 10 ? .57 : .78)) / 60))); return b; }
static bool copyAll(Night* night, const fs::path& d, Log& log, const std::set<fs::path>& mine) {
    std::error_code ec; const unsigned long long all = std::max(1ULL, chosen()); unsigned long long done = 0, mark = 0; Str name; bool stop = false;
    const unsigned long long had = room(d); ULARGE_INTEGER total{}; GetDiskFreeSpaceExW(standing(d).c_str(), nullptr, &total, nullptr); const double whole = std::max(1.0, (double)total.QuadPart);
    Form f(L(L"Copying files", L"Kopiowanie plików"), 440, 206, night, night ? Form::CORNER : 0); f.escape = CANCEL; if (night) night->work = true;
    int nth = 0, many = 0; for (const File& i : files) many += parts[i.part].on; double began = 0, speed = 0, part = 0, seen = 0, was = 0; int left = -1;
    f.paint = [&] {
        if (night) f.bitmap(L"KINDS", 40, 30, 192, 32); else f.full(34, 30);      // out of the disc; an update comes out of a folder of its own
        f.flight(app.now, 58, 362, 30);
        wchar_t n[64]; auto right = [&](int y) { f.text(424 - f.width(n), y, n); }; auto share = [&](int y, double v) { swprintf(n, 64, L"%d%%", (int)(std::clamp(v, 0.0, 1.0) * 100)); right(y); };
        f.text(16, 70, L(L"Copying file:", L"Kopiowany plik:")); swprintf(n, 64, L(L"%d of %d", L"%d z %d"), nth, many); right(70);
        Str s = (d / name).make_preferred().wstring(); if (f.width(s) > 406) { while (f.width(L"..." + s) > 406) s.erase(0, 1); s = L"..." + s; } f.text(16, 85, s);
        f.bar(16, 102, 372, 14, part); share(103, part);                                        // this file, then the whole
        f.text(16, 124, L(L"Total:", L"Całość:")); swprintf(n, 64, L(L"%.0f of %.0f MB", L"%.0f z %.0f MB"), (double)done / 1048576, (double)all / 1048576); right(124);
        f.bar(16, 140, 372, 16, (double)done / (double)all); share(142, (double)done / (double)all);
        f.text(16, 166, L(L"Time remaining:", L"Pozostały czas:")); f.text(16, 181, L(L"Speed:", L"Prędkość:"));
        if (left >= 0) { swprintf(n, 64, L"%d:%02d", left / 60, left % 60); f.text(110, 166, n); if (speed < 1) swprintf(n, 64, L"%.0f KB/s", speed * 1024); else swprintf(n, 64, L"%.1f MB/s", speed); if (pl) for (wchar_t* c = n; *c; ++c) if (*c == L'.') *c = L','; f.text(110, 181, n); }
    };
    if (night) { f.add({ Item::CHECK, { 170, 176, 238, 192 }, L(L"&Music", L"&Muzyka"), MUSIC, band.music() }); if (drive) f.button(240, 172, L(L"&Full speed", L"&Pełna prędkość"), DRIVE, false, false, 104); }
    f.button(349, 172, L(L"Cancel", L"Anuluj"), CANCEL, true); f.show();
    const double from = app.now, pace = 6; double drawn = -1; int marks = -1;                   // at least six seconds: the pictures are there to be seen
    auto look = [&] {
        if (night) {
            night->level[0] = part; night->level[1] = (double)done / (double)all; night->level[2] = 1 - ((double)had - (double)done) / whole; night->bill = drive ? (int)((app.now - from) / 20) % 5 : std::min(4, (int)(night->level[1] * 5));      // who waits long sees them more than once
            int m = night->bill; for (const double l : night->level) m = m * 11 + (int)std::lround(std::clamp(l, 0.0, 1.0) * 10);
            if (m != marks) { marks = m; night->again(); }
        }
        if (const double t = app.now - began, d = (double)(done - mark); t > 1 && d > 0) { left = (int)std::ceil(t / d * (double)(all - done)); if (!drive) speed = d / 1048576 / t; }
        if (drive && app.now - seen > .4) { speed = speed * .45 + (double)(done - was) / 1048576 / (app.now - seen) * .55; seen = app.now; was = (double)done; }      // now, not on the whole: it goes up and down
        f.again(); const int id = f.poll(); if (id == CANCEL && leave(f)) stop = true;
        if (id == MUSIC) band.music(f.find(MUSIC)->on);
        if (id == DRIVE) { drive = 0; f.enable(DRIVE, false); f.focus(CANCEL); began = app.now; mark = done; }      // enough of waiting
        drawn = GetTickCount64() * .001;
    };
    Drive disc;
    if (drive) for (const double t = app.now; app.now - t < 2.4 && !stop && drive;) look();
    began = app.now; disc.start(began); seen = began; std::vector<char> buf(1 << 20);
    for (const File& i : files) {
        if (!parts[i.part].on) continue;
        name = i.rel.wstring(); ++nth; part = 0; const fs::path to = d / i.rel; fs::create_directories(to.parent_path(), ec);
        const bool ours = !fs::exists(to, ec) || mine.count(i.rel) > 0;
        for (bool ok = false; !ok;) {
            unsigned long long at = 0; ok = ours; bool sound = true;
            if (ours) {
                std::ifstream a; if (!pack) { a.open(source / i.rel, std::ios::binary); sound = (bool)a; }
                std::ofstream b(to, std::ios::binary | std::ios::trunc); ok = sound && b; if (b) log.files.push_back(i.rel);
                while (ok && at < i.size && !stop) {
                    const size_t n = (size_t)std::min<unsigned long long>(drive ? 1 << 15 : buf.size(), i.size - at);
                    auto job = std::async(std::launch::async, [&] { if (pack) sound = pack->read(i.at + at, buf.data(), n); else sound = (bool)a.read(buf.data(), (std::streamsize)n); return sound && b.write(buf.data(), (std::streamsize)n); });
                    while (job.wait_for(std::chrono::milliseconds(15)) != std::future_status::ready) look();
                    if (!(ok = job.get())) break;
                    at += n; done += n; part = (double)at / (double)i.size;
                    if (GetTickCount64() * .001 - drawn > .03) look();
                    if (drive) for (const double t = disc.read(n, (double)done / (double)all, app.now); !stop && drive && app.now < t;) look();
                    while (!stop && app.now - from < (double)done / (double)all * pace) look();
                }
                b.close(); ok = ok && b && (stop || fs::file_size(to, ec) == i.size);
            }
            if (stop) return false;
            if (!ok) { done -= at; const Str what = Str(sound ? L(L"This file cannot be written. If the game is running, please close it.\n\n", L"Nie można zapisać pliku. Jeśli gra jest uruchomiona, zamknij ją.\n\n") : L(L"This file cannot be read from the disc.\n\n", L"Nie można odczytać pliku z płyty.\n\n")) + to.wstring(); if (message(&f, L(L"Copying files", L"Kopiowanie plików"), what, { { L(L"Retry", L"Ponów"), YES }, { L(L"Abort", L"Przerwij"), NO } }, NO, 0, Canvas::STOP) == NO) return false; }
        }
    }
    part = 1; done = all; look(); app.hold(.4);
    return true;
}
static void undo(const fs::path& d, const Log& l) {
    int tries = 40; for (const auto& i : l.files) while (!DeleteFileW((d / i).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND && tries-- > 0) Sleep(50);      // a watchdog against viruses may still be looking at a file just written
    for (const auto& i : l.links) if (ourLink(i)) DeleteFileW(i.c_str());
    emptyFolders(d, l.files);
}

// the plate of the wizard: some of them showed it for a moment as they went
static void plate(Form* over) {
    const Str whole = WIZ + L" Wizard"; Form f(whole, 276, 78, over, Form::PLAIN); f.paint = [&] { f.raised(0, 0, f.W, f.H); f.bitmap(L"SHIELD", 14, 12); f.text(74, 18, whole, Canvas::NAVY, f.tall); f.line(74, 44, 186); f.text(74, 52, L"Nightwick Software", Canvas::SHADE); }; f.show(); app.hold(2.4);
}

// what is good to know before the first game: in a list that scrolls, as the READ ME of every program was
static std::vector<Str> notes(Canvas& c, int w) {
    const Str t = L(L"REQUIREMENTS\n- 64-bit Windows 10 or 11\n- about 330 MB of free disk space\n- a keyboard or any gamepad\nAdministrator rights are not needed.\n\n"
        L"STARTING THE GAME\nThe icon on the desktop opens the Rusty '94 Gold launcher. From there you can start the game, change its settings, read the manual, look for a new version or remove the game.\n\n"
        L"SAVED GAMES\nThe game keeps its saves and settings in its own folder. They stay there after an update, and after the game is removed too, unless you choose otherwise.\n\n"
        L"MUSIC\nWithout the CD soundtrack the music is played by UltimaChip R, or in the original PC-98 version. You can add the CD soundtrack later: run Setup again and click Modify.\n\n"
        L"UPDATES\nThe launcher can check for a new version when it opens. Nothing is downloaded without asking.\n\n"
        L"ABOUT\nA free, non-commercial fan project. Rusty (C) 1993 C-Lab. This copy may not be sold.",
        L"WYMAGANIA\n- 64-bitowy system Windows 10 lub 11\n- około 330 MB wolnego miejsca na dysku\n- klawiatura albo dowolny pad\nUprawnienia administratora nie są potrzebne.\n\n"
        L"URUCHAMIANIE GRY\nIkona na pulpicie otwiera launcher Rusty '94 Gold. Można w nim uruchomić grę, zmienić ustawienia, przeczytać instrukcję, sprawdzić, czy jest nowa wersja, i odinstalować grę.\n\n"
        L"ZAPISY GRY\nGra trzyma zapisy i ustawienia we własnym folderze. Zostają tam po aktualizacji, a także po odinstalowaniu, chyba że zaznaczysz inaczej.\n\n"
        L"MUZYKA\nBez muzyki z płyty CD gra UltimaChip R albo oryginalna wersja z PC-98. Płytę CD można dodać później: uruchom instalator jeszcze raz i wybierz Zmień.\n\n"
        L"AKTUALIZACJE\nLauncher może sprawdzać przy uruchomieniu, czy jest nowa wersja. Bez pytania niczego nie pobiera.\n\n"
        L"O PROJEKCIE\nDarmowy, niekomercyjny projekt fanowski. Rusty (C) 1993 C-Lab. Tej kopii nie wolno sprzedawać.");
    std::vector<Str> o; size_t p = 0; while (p <= t.size()) { const size_t e = std::min(t.find(L'\n', p), t.size()); Str l, q; std::wstringstream i(t.substr(p, e - p)); while (i >> q) { const Str n = l.empty() ? q : l + L" " + q; if (c.width(n) > w) { o.push_back(l); l = q; } else l = n; } o.push_back(l); p = e + 1; }
    return o;
}

static int install(const fs::path& given) {
    std::error_code ec; const fs::path here = self().parent_path(); fs::path from = given.empty() ? here / L"DATA1.PAK" : given;
    if (const Str s = env(L"RUSTY98_SOURCE"); !s.empty()) from = s;
    if (given.empty() && !fs::exists(from, ec)) from = here / L"RUSTY";
    if (fs::is_directory(from, ec)) source = from;
    for (int i = 0; i < 4; ++i) DeleteFileW(remover(i).c_str());
    language(); if (!prepare(from)) return 1;
    fs::path dir = pl ? L"C:\\Gry\\Rusty94" : L"C:\\Games\\Rusty94"; if (!kRoot.empty()) dir = fs::path(kRoot) / L"Rusty94";
    const fs::path usual = dir; bool there = false; if (const Str s = regText(L"InstallLocation"); !s.empty() && fs::exists(fs::path(s) / L"INSTALL.LOG", ec)) { dir = s; there = !readLog(dir).files.empty(); }
    archive = from; band.fetch = [](const wchar_t* n) {      // its own hand on the archive: the copying reads from the other at the same time
        std::vector<char> d; if (!source.empty()) { std::ifstream f(source / n, std::ios::binary); d.assign(std::istreambuf_iterator<char>(f), {}); return d; }
        static Pack p; static const bool ok = p.open(archive); if (ok) for (const auto& e : p.files) if (e.name == fs::path(n)) { d.resize((size_t)e.size); if (!p.read(e.at, d.data(), d.size())) d.clear(); break; }
        return d;
    };
    band.music(true); int care = 0; std::vector<bool> had(4); if (there) for (const auto& i : readLog(dir).files) if (i != L"UNINST.EXE" && i != L"INSTALL.LOG") had[(size_t)partOf(i)] = true;
    const Str old = regText(L"DisplayVersion"); const std::string oldV(old.begin(), old.end());
    int type = 0; bool desk = true, menu = true; const Str setup = NAME + L(L" Setup", L" – instalator");
    Night night; night.show(); auto wizard = std::make_unique<Wizard>(&night); Wizard& w = *wizard; const int X = Wizard::X, Y = Wizard::Y; app.media(L"chimes");
    // for whoever likes to wait as one did then: a drive of those days
    auto pastime = [&] {
        Item d{ Item::COMBO, { X + 12, Y + 192, X + 314, Y + 213 }, L"", DRIVE }; for (const int v : kDrives) d.list.push_back(during(v, chosen())); for (int i = 0; i < 5; ++i) if (kDrives[i] == drive) d.at = i;
        w.add(d);
    };
    auto pastimes = [&] { w.frame(X, Y + 176, 326, 66, L(L"CD-ROM Drive", L"Napęd CD-ROM")); w.text(X + 12, Y + 220, L(L"The disc can be read at the speed of those days.", L"Płytę można odczytać tak wolno jak w tamtych czasach.")); };
    auto chose = [&](int i) { if (i == DRIVE) drive = kDrives[(size_t)w.find(DRIVE)->at]; return false; };
    if (there) w.side = L"SIDE3";
    if (there) for (int at = 0; at < 3;) {                   // the game is here already: change it, mend it or take it away
        int id = 0;
        if (at == 0) {
            const bool up = update::newer(RUSTY_VERSION, oldV);
            id = w.page(L(L"Setup Maintenance", L"Zmiana instalacji"), Str(L(L"Rusty '94 Gold is already installed on this computer", L"Gra Rusty '94 Gold jest już zainstalowana")) + (old.empty() ? L"" : Str(L(L" (version ", L" (wersja ")) + old + L")") + L(L". Select what Setup should do.", L". Wybierz, co ma zrobić instalator."),
                [&] { const wchar_t* n[3] = { L(L"&Modify", L"&Zmień"), up ? L(L"&Update", L"&Aktualizuj") : L(L"&Repair", L"&Napraw"), L(L"R&emove", L"&Usuń") }; for (int i = 0; i < 3; ++i) w.add({ Item::RADIO, { X + 46, Y + 46 + i * 62, X + 134, Y + 62 + i * 62 }, n[i], M1 + i, care == i }); w.focus(M1 + care); },
                [&] { static const wchar_t* h[4][2] = { { L"Add new components or remove those already installed.", L"Dodaj nowe składniki albo usuń już zainstalowane." }, { L"Copy all the installed components once more, for example when a file has been damaged.", L"Skopiuj jeszcze raz wszystkie zainstalowane składniki, na przykład gdy uszkodził się plik." }, { L"Remove the game and all its components.", L"Usuń grę ze wszystkimi składnikami." }, { L"Replace the installed game with the version on this disc. Saved games stay.", L"Zastąp grę wersją z tego instalatora. Zapisy zostaną." } }; for (int i = 0; i < 3; ++i) { w.bitmap(L"KINDS", X + 4, Y + 38 + i * 62, 96 + i * 32, 32); w.para(X + 140, Y + 40 + i * 62, 186, h[i == 1 && up ? 3 : i][pl]); } }, nullptr, true);
            for (int i = 0; i < 3; ++i) if (w.find(M1 + i)->on) care = i;
            if (care < 2 && update::newer(oldV, RUSTY_VERSION) && message(&w, setup, L(L"A newer version of the game is already installed. Do you want to replace it with this older one?", L"Na tym komputerze jest już nowsza wersja gry. Zastąpić ją starszą?"), { { L(L"&Yes", L"&Tak"), YES }, { L(L"&No", L"&Nie"), NO } }, NO, 1) == NO) continue;
            if (care == 2) {
                wizard.reset(); const fs::path u = dir / L"UNINST.EXE"; wchar_t sub[8192]; if (app.testing && GetEnvironmentVariableW(L"RUSTY98_SCRIPT2", sub, 8192)) SetEnvironmentVariableW(L"RUSTY98_SCRIPT", sub);
                if ((INT_PTR)ShellExecuteW(nullptr, L"open", u.c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL) <= 32) { sorry(&night, setup, L(L"The program that removes the game could not be started.", L"Nie można uruchomić programu do odinstalowania gry."), Canvas::STOP); return 2; }
                return 0;
            }
            for (int i = 1; i < 4; ++i) parts[i].on = had[(size_t)i] && parts[i].size > 0;
            menu = fs::exists(programs(), ec); desk = fs::exists(desktop() / L"Rusty '94.lnk", ec); if (care == 1) break;
        }
        if (at == 1) {
            auto take = [&] { for (int i = 1; i < 4; ++i) if (Item* c = w.find(C0 + i)) parts[i].on = c->on; };
            id = w.page(L(L"Select Components", L"Wybór składników"), L(L"Select the components you want to have. Clear the box of a component to remove it from the disk.", L"Zaznacz składniki, które mają być zainstalowane. Odznacz składnik, aby usunąć go z dysku."),
                [&] { for (int i = 0; i < 4; ++i) w.add({ Item::ROW, { X + 2, Y + 42 + i * 18, X + 324, Y + 60 + i * 18 }, pl ? parts[i].pl : parts[i].en, C0 + i, parts[i].on && parts[i].size > 0, false, i == 0 || !parts[i].size, mb(parts[i].size) }); w.focus(C1); },
                [&] { w.sunken(X, Y + 40, 326, 100, Canvas::WHITE); w.frame(X, Y + 158, 326, 44, L(L"Description", L"Opis")); const int k = w.focused(), f = k >= C0 && k <= C3 ? k - C0 : 0; w.text(X + 10, Y + 176, pl ? parts[f].helpPl : parts[f].helpEn); w.text(X, Y + 214, L(L"Space required:", L"Potrzebne miejsce:")); w.text(X + 130, Y + 214, mb(chosen())); w.text(X, Y + 230, L(L"Space available:", L"Wolne miejsce:")); w.text(X + 130, Y + 230, mb(room(dir))); },
                [&](int) { take(); w.again(); return false; });
            take();
        }
        if (at == 2) id = w.page(L(L"Start Copying Files", L"Rozpoczęcie kopiowania"), L(L"Setup is ready to change the installed game. Click Next to begin, or Back to change the components.\n\nSaved games and settings stay as they are.", L"Instalator jest gotowy do zmiany zainstalowanej gry. Kliknij Dalej, aby rozpocząć, albo Wstecz, aby zmienić składniki.\n\nZapisy gry i ustawienia pozostaną bez zmian."), pastime, pastimes, chose);
        at += id == BACK ? -1 : id == NEXT ? 1 : 0;
    }
    else for (int at = -1; at < 6;) {
        int id = 0;
        if (at == 0) {
            const auto t = notes(w, 296); const int shown = 15;
            id = w.page(L(L"Read Me", L"Ważne informacje"), L(L"Please read the information below before you continue.", L"Przed instalacją przeczytaj poniższe informacje."), [&] { w.scroll(X + 308, Y + 24, 206, (int)t.size() - shown, shown); },
                [&] { w.sunken(X, Y + 22, 326, 210, Canvas::WHITE); for (int i = 0; i < shown && w.slide.pos + i < (int)t.size(); ++i) { const Str& l = t[(size_t)(w.slide.pos + i)]; Str u = l; CharUpperW(u.data()); w.text(X + 7, Y + 28 + i * 13, l, Canvas::BLACK, l.size() > 4 && u == l ? Canvas::bold : nullptr); } });
        }
        if (at == -1) id = w.page(L(L"Welcome", L"Witamy"), L(L"This program will install Rusty '94 Gold on your computer.\n\nIt is recommended that you close all other programs before you continue.\n\nClick Next to continue, or Cancel to quit Setup.\n\nNOTE: This is a free, non-commercial fan project. The original game, Rusty, is (C) 1993 C-Lab. This copy may not be sold.", L"Ten program zainstaluje grę Rusty '94 Gold na tym komputerze.\n\nPrzed instalacją zaleca się zamknięcie wszystkich uruchomionych programów.\n\nKliknij Dalej, aby kontynuować, albo Anuluj, aby przerwać.\n\nUWAGA: To darmowy, niekomercyjny projekt fanowski. Prawa do gry Rusty z 1993 roku należą do firmy C-Lab. Sprzedaż tej kopii jest zabroniona."), nullptr, nullptr, nullptr, true, false, L(L"Welcome to Setup of\nRusty '94 Gold", L"Witamy w instalatorze\nRusty '94 Gold"));
        if (at == 1) {
            id = w.page(L(L"Choose Destination Location", L"Wybór folderu docelowego"), L(L"Setup will install Rusty '94 Gold in the following folder.\n\nTo install to this folder, click Next.\n\nTo install to a different folder, click Browse and select another folder, or type its name.", L"Gra Rusty '94 Gold zostanie zainstalowana w poniższym folderze.\n\nAby go użyć, kliknij Dalej.\n\nAby zmienić folder, kliknij Przeglądaj albo wpisz inną ścieżkę."),
                [&] { w.add({ Item::EDIT, { X + 10, Y + 176, X + 228, Y + 198 }, dir.wstring(), PATH }); w.button(X + 238, Y + 175, L(L"B&rowse...", L"&Przeglądaj..."), BROWSE, false, false, 78); },
                [&] { w.frame(X, Y + 158, 326, 54, L(L"Destination Folder", L"Folder docelowy")); const fs::path d = w.find(PATH) ? fs::path(w.find(PATH)->text) : dir; w.text(X, Y + 222, L(L"Space required:", L"Potrzebne miejsce:")); w.text(X + 120, Y + 222, mb(chosen())); w.text(X, Y + 238, L(L"Space available:", L"Wolne miejsce:")); w.text(X + 120, Y + 238, mb(room(d))); },
                [&](int i) { if (i == BROWSE) w.say(PATH, browse(w, w.find(PATH)->text)); return false; });
            fs::path d = w.find(PATH)->text; d = d.lexically_normal(); if (!d.has_filename() && d != d.root_path()) d = d.parent_path();
            dir = d; if (id == NEXT) {
                if (const Str s = wrong(d); !s.empty()) { sorry(&w, setup, s); continue; }
                if (dir != usual && !fs::exists(dir, ec) && message(&w, setup, Str(L(L"This folder does not exist:\n\n", L"Ten folder nie istnieje:\n\n")) + dir.wstring() + L(L"\n\nDo you want it to be created?", L"\n\nCzy go utworzyć?"), { { L(L"&Yes", L"&Tak"), YES }, { L(L"&No", L"&Nie"), NO } }, NO, 0, Canvas::ASK) == NO) continue;
            }
        }
        if (at == 2) {
            id = w.page(L(L"Setup Type", L"Rodzaj instalacji"), L(L"Click the type of Setup you prefer, then click Next.", L"Wybierz rodzaj instalacji i kliknij Dalej."),
                [&] { static const wchar_t* n[3][2] = { { L"&Typical", L"&Typowa" }, { L"&Compact", L"&Minimalna" }, { L"C&ustom", L"&Niestandardowa" } }; for (int i = 0; i < 3; ++i) w.add({ Item::RADIO, { X + 42, Y + 46 + i * 62, X + 152, Y + 62 + i * 62 }, n[i][pl], T1 + i, type == i }); w.focus(T1 + type); },
                [&] { static const wchar_t* h[3][2] = { { L"The program will be installed with all components. Recommended for most users.", L"Wszystkie składniki gry. Zalecana dla większości użytkowników." }, { L"The program will be installed without the CD soundtrack and other extras. UltimaChip R provides the music.", L"Sama gra, bez muzyki z płyty CD i dodatków. Muzykę odtwarza UltimaChip R." }, { L"You may choose the components you want to install.", L"Pozwala wybrać składniki do zainstalowania." } }; for (int i = 0; i < 3; ++i) { w.bitmap(L"KINDS", X + 2, Y + 38 + i * 62, i * 32, 32); w.para(X + 156, Y + 40 + i * 62, 170, h[i][pl]); } });
            for (int i = 0; i < 3; ++i) if (w.find(T1 + i)->on) type = i;
            if (id == NEXT && type != 2) { for (int i = 1; i < 4; ++i) parts[i].on = type == 0 && parts[i].size > 0; at = 4; continue; }
        }
        if (at == 3) {
            auto take = [&] { for (int i = 1; i < 4; ++i) if (Item* c = w.find(C0 + i)) parts[i].on = c->on; };
            id = w.page(L(L"Select Components", L"Wybór składników"), L(L"Select the components you want to install, clear the components you do not want to install.", L"Zaznacz składniki, które mają zostać zainstalowane, i usuń zaznaczenie pozostałych."),
                [&] { for (int i = 0; i < 4; ++i) w.add({ Item::ROW, { X + 2, Y + 42 + i * 18, X + 324, Y + 60 + i * 18 }, pl ? parts[i].pl : parts[i].en, C0 + i, parts[i].on && parts[i].size > 0, false, i == 0 || !parts[i].size, mb(parts[i].size) }); w.focus(C1); },
                [&] { w.sunken(X, Y + 40, 326, 100, Canvas::WHITE); w.frame(X, Y + 158, 326, 44, L(L"Description", L"Opis")); const int k = w.focused(), f = k >= C0 && k <= C3 ? k - C0 : 0; w.text(X + 10, Y + 176, pl ? parts[f].helpPl : parts[f].helpEn); w.text(X, Y + 214, L(L"Space required:", L"Potrzebne miejsce:")); w.text(X + 130, Y + 214, mb(chosen())); w.text(X, Y + 230, L(L"Space available:", L"Wolne miejsce:")); w.text(X + 130, Y + 230, mb(room(dir))); },
                [&](int) { take(); w.again(); return false; });
            take();
        }
        if (at == 4) {
            id = w.page(L(L"Select Shortcuts", L"Wybór skrótów"), L(L"Setup can add program icons to the locations listed below. Select the shortcuts you want, then click Next.", L"Instalator może utworzyć skróty w poniższych miejscach. Zaznacz wybrane i kliknij Dalej."),
                [&] { w.add({ Item::CHECK, { X + 6, Y + 56, X + 300, Y + 72 }, L(L"&Program folder in the Start menu", L"&Folder programu w menu Start"), MENU, menu }); w.add({ Item::CHECK, { X + 6, Y + 82, X + 300, Y + 98 }, L(L"&Icon on the desktop", L"&Ikona na pulpicie"), DESK, desk }); }, nullptr);
            menu = w.find(MENU)->on; desk = w.find(DESK)->on;
            if (id == BACK) { at = type == 2 ? 3 : 2; continue; }
        }
        if (at == 5) {
            Str s = Str(L(L"Setup Type:  ", L"Rodzaj instalacji:  ")) + (type == 0 ? L(L"Typical", L"Typowa") : type == 1 ? L(L"Compact", L"Minimalna") : L(L"Custom", L"Niestandardowa")) + L(L"\n\nTarget Folder:\n", L"\n\nFolder docelowy:\n"); Str at2 = dir.wstring(); if (w.width(at2) > 306) { while (w.width(L"..." + at2) > 306) at2.erase(0, 1); at2 = L"..." + at2; }
            s += at2 + L(L"\n\nComponents:\n", L"\n\nSkładniki:\n"); bool more = false; for (const Part& i : parts) if (i.on && i.size) { const Str n = pl ? i.pl : i.en; s += (more ? L", " : L"") + n.substr(0, n.find(L" (")); more = true; }
            id = w.page(L(L"Start Copying Files", L"Rozpoczęcie kopiowania"), L(L"Setup is ready to copy the program files. To change any settings, click Back. To begin copying, click Next.", L"Instalator jest gotowy do kopiowania plików. Aby zmienić ustawienia, kliknij Wstecz. Aby rozpocząć kopiowanie, kliknij Dalej."), pastime, [&] { w.text(X, Y + 38, L(L"Current Settings:", L"Bieżące ustawienia:")); w.sunken(X, Y + 52, 326, 110, Canvas::WHITE); w.para(X + 8, Y + 55, 310, s); pastimes(); }, chose);
            if (id == NEXT && room(dir) < chosen() + (64ULL << 20)) { sorry(&w, setup, L(L"There is not enough space on this disk. Please choose another folder or fewer components.", L"Na tym dysku jest za mało miejsca. Wybierz inny folder albo mniej składników.")); at = 1; continue; }
        }
        at += id == BACK ? -1 : id == NEXT ? 1 : 0;
    }
    // ---- to work. The list of what will be ours is on the disk before the first file, so that even a power cut leaves nothing nameless
    wizard.reset();
    const bool fresh = !fs::exists(dir, ec); const Log old_ = readLog(dir); Log log; bool ok = false; std::vector<fs::path> gone;
    const std::set<fs::path> mine(old_.files.begin(), old_.files.end());
    { Log plan = old_; for (const File& f : files) if (parts[f.part].on && !mine.count(f.rel) && !fs::exists(dir / f.rel, ec)) plan.files.push_back(f.rel); if (!mine.count(L"INSTALL.LOG")) plan.files.push_back(L"INSTALL.LOG"); fs::create_directories(dir, ec); log.files.push_back(L"INSTALL.LOG"); ok = saveLog(dir, plan); }
    if (!ok) sorry(&night, setup, Str(L(L"This folder cannot be created or written to:\n\n", L"Nie można utworzyć folderu albo zapisać w nim plików:\n\n")) + dir.wstring()); else ok = copyAll(&night, dir, log, mine);
    if (ok) {
        const fs::path un = L"UNINST.EXE"; ok = CopyFileW(self().c_str(), (dir / un).c_str(), FALSE) != 0; SetFileAttributesW((dir / un).c_str(), FILE_ATTRIBUTE_NORMAL); log.files.push_back(un);
        if (there) for (const auto& i : old_.files) if (i != un && i != L"INSTALL.LOG" && i != L"rusty_setup.cfg" && !parts[partOf(i)].on && std::find(log.files.begin(), log.files.end(), i) == log.files.end()) { DeleteFileW((dir / i).c_str()); gone.push_back(i); }      // Modify: the parts no longer wanted
        const fs::path g = gameExe(dir), dosExe = dir / L"Rusty94_DOS.exe", panel = hub(dir); Form f(setup, 300, 78, &night, Form::BUSY); const wchar_t* what = L(L"Creating program icons...", L"Tworzenie skrótów..."); f.paint = [&] { f.icon(L"IDI_ICON1", 16, 32); f.text(62, 42, what); }; f.show(); app.hold(.7);
        auto make = [&](const fs::path& at, const fs::path& to, const Str& tip) { if (fs::exists(to, ec) && link(at, to, L"", tip)) log.links.push_back(at); };
        if (menu) {
            make(programs() / L"Rusty '94.lnk", panel, NAME); make(programs() / L(L"Straight to the Game.lnk", L"Od razu do gry.lnk"), g, NAME); make(programs() / L"Rusty '94 (MS-DOS).lnk", dosExe, NAME);
            make(programs() / L(L"Manual.lnk", L"Instrukcja.lnk"), dir / L(L"Manual.pdf", L"Instrukcja.pdf"), NAME); make(programs() / L(L"Uninstall Rusty '94 Gold.lnk", L"Odinstaluj Rusty '94 Gold.lnk"), dir / un, NAME);
        }
        if (desk) make(desktop() / L"Rusty '94.lnk", panel, NAME);
        if (!fs::exists(dir / L"rusty_save.dat", ec)) { std::ofstream f(dir / L"rusty_setup.cfg"); if (!(parts[1].on && parts[1].size)) f << "music 2\n"; f << "language " << (pl ? 1 : 0) << "\n"; log.files.push_back(L"rusty_setup.cfg"); }
        else if (there && had[1] != parts[1].on) { std::ofstream f(dir / L"rusty_setup.cfg", std::ios::app); f << (parts[1].on ? "music 1\n" : "music 2\n"); log.files.push_back(L"rusty_setup.cfg"); }      // the CD has come: it plays; it has gone: UltimaChip R does
        for (const auto& i : old_.files) if (std::find(log.files.begin(), log.files.end(), i) == log.files.end() && std::find(gone.begin(), gone.end(), i) == gone.end()) log.files.push_back(i);      // parts of an earlier installation stay on the list
        for (const auto& i : old_.links) if (std::find(log.links.begin(), log.links.end(), i) == log.links.end()) DeleteFileW(i.c_str());       // shortcuts of another name or no longer wanted
        for (const auto& i : gone) for (fs::path p = i.parent_path(); !p.empty(); p = p.parent_path()) RemoveDirectoryW((dir / p).c_str());
        what = L(L"Updating the system registry...", L"Zapisywanie w rejestrze systemu..."); f.again(); app.hold(.7);
        ok = ok && saveLog(dir, log) && writeRegistry(dir, chosen());
    }
    if (!ok) {
        if (old_.files.empty()) undo(dir, log); else { Log l = old_; for (auto& i : log.files) if (!mine.count(i)) l.files.push_back(i); saveLog(dir, l); }
        if (fresh) RemoveDirectoryW(dir.c_str());
        night.work = false; night.again(); sorry(&night, setup, old_.files.empty() ? L(L"Setup was interrupted before Rusty '94 Gold was installed. The files copied so far have been removed.\n\nTo install the program later, run Setup again.", L"Instalacja gry Rusty '94 Gold została przerwana, a skopiowane pliki usunięte.\n\nAby zainstalować grę później, uruchom instalator ponownie.") : L(L"Setup was interrupted. The game already installed may be incomplete; please run Setup again.", L"Instalacja została przerwana. Zainstalowana wcześniej gra może być niekompletna, uruchom instalator ponownie.")); return 2;
    }
    night.work = false; night.again(); bool run = true, read = false;
    {
        if (band.music()) { band.music(false); app.hold(.8); }
        app.media(L"tada", MB_ICONASTERISK); Wizard e(&night); const bool book = fs::exists(dir / L(L"Manual.pdf", L"Instrukcja.pdf"), ec);
        e.page(L(L"Setup Complete", L"Instalacja zakończona"), L(L"From now on the game starts from its launcher, where you will also find the settings, the manual, the updates and the way to remove the game.\n\nChoose the options you want below, then click Finish.", L"Grę uruchamia się z launchera. Są w nim też ustawienia, instrukcja, aktualizacje i odinstalowanie.\n\nZaznacz, co zrobić po zamknięciu instalatora, i kliknij Zakończ."), [&] { e.add({ Item::CHECK, { X + 6, Y + 150, X + 300, Y + 166 }, L(L"Yes, I want to open the &launcher now", L"&Otwórz launcher Rusty '94 Gold"), RUN, run }); e.add({ Item::CHECK, { X + 6, Y + 174, X + 300, Y + 190 }, L(L"Yes, I want to view the &manual", L"Otwórz &instrukcję"), README, read, false, !book }); }, nullptr, nullptr, true, true, L(L"Rusty '94 Gold\nhas been installed", L"Gra Rusty '94 Gold\njest zainstalowana"));
        run = e.find(RUN)->on; read = e.find(README)->on;
    }
    plate(&night);
    if (!app.testing) { if (read) ShellExecuteW(nullptr, L"open", (dir / L(L"Manual.pdf", L"Instrukcja.pdf")).c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL); if (run) ShellExecuteW(nullptr, L"open", hub(dir).c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL); }
    return 0;
}

// A new version over the old one, called by the launcher through the package it has fetched: waits until the launcher has gone, unpacks
// into a folder of its own and only then changes the files, so that a power cut or Cancel leaves the old game whole; then starts the launcher.
static int renew(const fs::path& from, const fs::path& d, DWORD caller) {
    std::error_code ec; const Str title = NAME + L(L" Update", L" – aktualizacja"); Log old = readLog(d); const fs::path stage = d / L"~update";
    if (caller) if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, caller)) { WaitForSingleObject(h, 30000); CloseHandle(h); }
    pack = std::make_unique<Pack>(); const bool loose = old.files.empty() && fs::exists(gameExe(d), ec);      // a copy out of the .zip: no list, no entry in the system
    if ((old.files.empty() && !loose) || !pack->open(from)) { sorry(nullptr, title, L(L"The update could not be read, or there is no game in this folder. Nothing has been changed.", L"Nie można odczytać aktualizacji albo w tym folderze nie ma gry. Nic nie zostało zmienione.")); return 1; }
    if (loose) for (const auto& e : pack->files) if (fs::exists(d / e.name, ec)) old.files.push_back(e.name);
    for (Part& p : parts) p.on = false;
    parts[0].on = true; for (const auto& i : old.files) if (i != L"UNINST.EXE" && i != L"INSTALL.LOG") parts[partOf(i)].on = true;      // the parts that are there, no others
    for (const auto& e : pack->files) if (e.name != L"SETUP.EXE") { files.push_back({ e.name, e.size, partOf(e.name), e.at }); parts[files.back().part].size += e.size; }
    if (room(d) < chosen() + (64ULL << 20)) { sorry(nullptr, title, L(L"There is not enough space on the disk for the update.", L"Na dysku jest za mało miejsca na aktualizację.")); return 1; }
    fs::remove_all(stage, ec); fs::create_directory(stage, ec); Log fresh; bool ok = false; try { ok = copyAll(nullptr, stage, fresh, {}); } catch (const Quit&) {}
    if (!ok) { fs::remove_all(stage, ec); return 2; }
    Log l; l.links = old.links; const std::set<fs::path> now(fresh.files.begin(), fresh.files.end());
    for (const auto& i : fresh.files) {
        fs::create_directories((d / i).parent_path(), ec);
        while (!MoveFileExW((stage / i).c_str(), (d / i).c_str(), MOVEFILE_REPLACE_EXISTING)) if (message(nullptr, title, Str(L(L"This file cannot be replaced. If the game is running, please close it.\n\n", L"Nie można podmienić pliku. Jeśli gra jest uruchomiona, zamknij ją.\n\n")) + (d / i).wstring(), { { L(L"Retry", L"Ponów"), YES }, { L(L"Skip", L"Pomiń"), NO } }, YES) == NO) { ok = false; break; }
        l.files.push_back(i);
    }
    for (const auto& i : old.files) if (!now.count(i)) { if (i == L"UNINST.EXE" || i == L"INSTALL.LOG" || i == L"rusty_setup.cfg") l.files.push_back(i); else DeleteFileW((d / i).c_str()); }      // what the new version has no more
    fs::remove_all(stage, ec); if (!loose) { CopyFileW(self().c_str(), (d / L"UNINST.EXE").c_str(), FALSE); saveLog(d, l); if (ok) writeRegistry(d, chosen()); }
    for (const auto& i : l.links) if (i.filename() == L"Rusty '94.lnk") link(i, hub(d), L"", NAME);      // an older version pointed past the launcher
    app.media(L"tada", MB_ICONASTERISK); app.hold(1); if (!app.testing) ShellExecuteW(nullptr, L"open", (d / L"Rusty94_Launcher.exe").c_str(), nullptr, d.c_str(), SW_SHOWNORMAL);
    return ok ? 0 : 2;
}

// Runs from a copy in the folder for temporary files, for no program can delete itself where it stands. The copy stays there, one file
// under one name, until SETUP or Windows tidies up: tricks by which programs delete themselves are what watchdogs against viruses bite.
static int remove(const fs::path& d) {
    ownLanguage(); const Log l = readLog(d); std::error_code ec; const Str title = L(L"Uninstall Rusty '94 Gold", L"Odinstalowywanie gry Rusty '94 Gold");
    if (l.files.empty()) { sorry(nullptr, title, L(L"The file INSTALL.LOG is missing or damaged, so Setup cannot tell which files belong to the game. Nothing has been removed.", L"Brakuje pliku INSTALL.LOG albo jest on uszkodzony, więc nie wiadomo, które pliki należą do gry. Niczego nie usunięto.")); return 1; }
    HANDLE busy = CreateMutexW(nullptr, FALSE, atWork(d).c_str()); bool saves = false;
    {
        Form f(L(L"Confirm File Deletion", L"Potwierdzenie usunięcia plików"), 400, 166, nullptr); f.escape = NO;
        f.paint = [&] { f.sign(Canvas::ASK, 16, 38); f.para(62, 36, 322, Str(L(L"Are you sure you want to completely remove Rusty '94 Gold and all of its components from this folder?\n", L"Czy na pewno całkowicie usunąć grę Rusty '94 Gold i wszystkie jej składniki z tego folderu?\n")) + d.wstring()); };
        f.add({ Item::CHECK, { 62, 106, 380, 122 }, L(L"Also remove my &saved games and settings", L"Usuń także &zapisy gry i ustawienia"), SAVES }); f.button(121, 132, L(L"&Yes", L"&Tak"), YES); f.button(204, 132, L(L"&No", L"&Nie"), NO, true); f.show(); app.media(L"ding", MB_ICONQUESTION);
        for (;;) { const int id = f.wait(); if (id == NO) return 3; if (id == YES) break; }
        saves = f.find(SAVES)->on;
    }
    int left = 0;
    {
        size_t done = 0; Str name; const double from = app.now; Form f(L(L"Remove Programs From Your Computer", L"Usuwanie programów z komputera"), 400, 98, nullptr, Form::BUSY);
        f.paint = [&] { f.text(16, 34, L(L"Removing program files...", L"Usuwanie plików programu...")); f.text(16, 50, name); f.bar(16, 70, 368, 16, (double)done / (double)l.files.size()); }; f.show();
        for (const auto& i : l.files) { name = i.wstring(); if (!DeleteFileW((d / i).c_str()) && fs::exists(d / i, ec)) ++left; ++done; while (app.now - from < 1.5 * (double)done / (double)l.files.size()) { f.again(); f.poll(); } }
        if (saves) for (const wchar_t* n : { L"rusty_save.dat", L"rusty_save.dat.old", L"rusty_save.bak", L"rusty_video.cfg", L"rusty_input.cfg", L"rusty_setup.cfg", L"rusty_launcher.cfg", L"rusty_touch.cfg" }) DeleteFileW((d / n).c_str());
        for (const auto& i : l.links) DeleteFileW(i.c_str());
        RemoveDirectoryW(programs().c_str()); emptyFolders(d, l.files); RegDeleteKeyW(HKEY_CURRENT_USER, regKey().c_str());
    }
    if (busy) CloseHandle(busy);
    const Str t = left ? L(L"Some files are in use and could not be removed. You may delete them by hand.", L"Niektóre pliki są w użyciu i nie udało się ich usunąć. Można je skasować ręcznie.") : fs::exists(d, ec) ? L(L"Rusty '94 Gold has been removed. Files not created by Setup, such as saved games, were left in the folder.", L"Gra Rusty '94 Gold została usunięta. W folderze pozostały pliki, których nie utworzył instalator, na przykład zapisy gry.") : L(L"Rusty '94 Gold has been completely removed from your computer.", L"Gra Rusty '94 Gold została całkowicie usunięta z komputera.");
    { Form f(title, 360, 120, nullptr); f.escape = YES; app.media(L"chord", MB_ICONASTERISK); f.paint = [&] { f.icon(L"IDI_ICON1", 18, 36); f.para(64, 36, 280, t); }; f.button(142, 86, L"OK", YES, true); f.show(); f.wait(); }
    plate(nullptr); return 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    int n = 0; LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n); const Str arg = n > 1 ? a[1] : L"", where = n > 2 ? a[2] : L"";
    if (_wcsicmp(self().filename().c_str(), L"UNINST.EXE") == 0 && arg.empty()) {
        if (HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, atWork(self().parent_path()).c_str())) { CloseHandle(m); return 1; }      // being removed this very moment
        fs::path c; for (int i = 0; i < 4 && c.empty(); ++i) if (CopyFileW(self().c_str(), remover(i).c_str(), FALSE)) c = remover(i);      // one that has done its work may still be saying goodbye
        if (c.empty()) return 1;
        Str line = L"\"" + c.wstring() + L"\" /remove \"" + self().parent_path().wstring() + L"\""; STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{};
        const bool ok = CreateProcessW(c.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, c.parent_path().c_str(), &s, &p); if (ok) { AllowSetForegroundWindow(p.dwProcessId); CloseHandle(p.hThread); CloseHandle(p.hProcess); }
        return ok ? 0 : 1;
    }
    app.start(inst, 500, 344, true); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int r = 0; try { r = arg == L"/from" && n > 6 && !wcscmp(a[3], L"/update") ? (pl = a[6][0] == L'1', renew(where, a[4], (DWORD)_wtoi(a[5]))) : arg == L"/remove" && !where.empty() ? remove(where) : install(arg == L"/from" ? fs::path(where) : fs::path()); } catch (const Quit&) { r = 4; }
    catch (const std::exception& e) { r = 5; if (!app.testing) MessageBoxA(nullptr, e.what(), "InstallKnight", MB_ICONERROR); }
    CoUninitialize(); return r;
}

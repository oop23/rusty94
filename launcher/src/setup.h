#pragma once
#include "pc.h"

// SETUP.EXE: the text screen every game of 1994 had. The choices go to the game in rusty_setup.cfg (src/setup_file.h); they are the
// same settings the game has in its own menu.
class Setup {
public:
    explicit Setup(Pc& pc) : p(pc), m(pc.m) {}

    bool run() {                                             // false: nothing was saved
        m.mode = Machine::TEXT; m.cursor = false; m.over = nullptr; m.forget();
        const setupfile::Wishes was = p.choice;
        int at = 0; bool kept = false;
        for (;;) {
            const std::vector<Row> rows = list();
            const int n = (int)rows.size();
            desk(rows, at);
            const Key k = m.ask(true);
            if (k.code == Key::HOVER) { const int i = k.y / 16 - TOP; if (k.x / 9 >= 6 && k.x / 9 < 74 && i >= 0 && i < n) at = i; continue; }
            int go = 0;
            if (k.code == Key::UP) at = (at + n - 1) % n;
            if (k.code == Key::DOWN) at = (at + 1) % n;
            if (k.code == Key::CLICK) { const int i = k.y / 16 - TOP; if (k.x / 9 >= 4 && k.x / 9 < 76 && i >= 0 && i < n) { at = i; go = 1; } }
            if (k.code == Key::ENTER) go = 1;
            if (k.code == Key::F10) { kept = p.saveChoice(); if (!kept) notice(p.L("Can't write to rusty_setup.cfg.", "Nie da się zapisać pliku rusty_setup.cfg.")); break; }
            if (k.code == Key::ESC) { if (p.choice == was || ask(p.L("Exit without saving?", "Wyjść bez zapisywania?"))) { p.choice = was; p.pl = was.at("language") == 1; break; } continue; }
            if ((k.code == Key::LEFT || k.code == Key::RIGHT) && !rows[at].options.empty()) step(rows[at], k.code == Key::RIGHT ? 1 : -1);
            if (go) {
                if (!rows[at].options.empty()) pick(rows[at]);
                else if (rows[at].key == "sound") soundTest();
                else if (rows[at].key == "test") pictureTest();
                else { kept = p.saveChoice(); if (!kept) notice(p.L("Can't write to rusty_setup.cfg.", "Nie da się zapisać pliku rusty_setup.cfg.")); break; }
            }
        }
        m.cls(); m.colours();
        return kept;
    }

private:
    Pc& p;
    Machine& m;
    static constexpr int TOP = 6;
    struct Option { int v; std::string name, help; };
    struct Row { std::string key, name; std::vector<Option> options; std::string help; };

    std::vector<Row> list() const {
        const Pc& q = p;
        return {
            { "music", q.L("Music card", "Karta muzyczna"), {
                { 2, "UltimaChip R", q.L("The tunes of 1993 on a fuller card: YM2608, two S-DSPs and DMG. Port 220h, IRQ 5.", "Melodie z 1993 roku na bogatszej karcie: YM2608, dwa S-DSP i DMG. Port 220h, IRQ 5.") },
                { 1, q.L("CD audio", "Płyta CD"), q.L("The album versions, played by a real band. Needs the disc in drive D:.", "Wersje z albumu, w wykonaniu zespołu. Płyta musi być w napędzie D:.") },
                { 0, "NEC PC-9801-86", q.L("The original sound, exactly as it was in 1993.", "Oryginalne brzmienie, dokładnie takie jak w 1993 roku.") } }, "" },
            { "effects", q.L("Sound effects", "Efekty dźwiękowe"), {
                { 0, q.L("Same as the music", "Jak muzyka"), q.L("One card for music and effects alike.", "Jedna karta do muzyki i do efektów.") },
                { 2, "UltimaChip R", q.L("Sampled effects played by the S-DSP.", "Efekty z próbek, odtwarza je S-DSP.") },
                { 1, "NEC PC-9801-86", q.L("The original bleeps and bursts of noise.", "Oryginalne piski i szumy.") } }, "" },
            { "sound", q.L("Test sound", "Test dźwięku"), {}, q.L("Plays a tune and a few effects on the cards you've picked.", "Zagra melodię i kilka efektów na wybranych kartach.") },
            { "picture", q.L("Video mode", "Tryb graficzny"), {
                { 3, p.pictureName(3), q.L("Ultra-HiRez: every picture redrawn in fine detail, in up to 32,768 colours.", "Ultra-HiRez: każdy obraz narysowany od nowa, do 32 768 kolorów.") },
                { 2, p.pictureName(2), q.L("Chunkier pixels, as on the PC-98. Every line is drawn twice.", "Grubszy piksel, jak na PC-98. Każda linia rysowana dwa razy.") } }, "" },
            { "test", q.L("Test picture", "Test obrazu"), {}, q.L("Shows a test card in the mode you've picked.", "Pokaże obraz kontrolny w wybranym trybie.") },
            { "aspect", q.L("Monitor", "Monitor"), {
                { 0, q.L("4:3, a tube", "4:3, kineskop"), q.L("The shape the game was made for.", "Pod taki ekran rysowano tę grę.") },
                { 3, q.L("Wide", "Szeroki"), q.L("Fills a widescreen monitor and shows more of what's ahead.", "Wypełnia szeroki monitor i pokazuje więcej drogi przed tobą.") } }, "" },
            { "window", q.L("Game window", "Okno gry"), {
                { 0, q.L("Normal", "Zwykłe"), q.L("F11 switches to full screen whenever you like.", "F11 w każdej chwili włącza pełny ekran.") },
                { 1, q.L("As large as possible", "Możliwie największe"), q.L("Takes up the desktop but stays a window.", "Zajmuje cały pulpit, ale dalej jest oknem.") },
                { 2, q.L("Full screen", "Pełny ekran"), q.L("The game and nothing else.", "Sama gra i nic poza nią.") } }, "" },
            { "crt", q.L("Scanlines", "Linie na ekranie"), {
                { 0, q.L("Off", "Wyłączone"), q.L("A clean, sharp picture.", "Czysty, ostry obraz.") },
                { 1, q.L("On", "Włączone"), q.L("Dark lines between the rows, like on an old monitor.", "Ciemne linie między rzędami, jak na starym monitorze.") } }, "" },
            { "language", q.L("Language", "Język"), {
                { 0, "English", "" }, { 1, "Polski", "" }, { 2, "Japanese", q.L("The game only. SETUP stays in English.", "Tylko gra. SETUP zostaje po angielsku.") } }, "" },
            { "save", q.L("Save and exit", "Zapisz i wyjdź"), {}, q.L("They take effect next time you start the game.", "Zadziałają od następnego uruchomienia gry.") },
        };
    }
    const Option& chosen(const Row& r) const { const int v = p.choice.at(r.key); for (const Option& o : r.options) if (o.v == v) return o; return r.options[0]; }
    void change(const std::string& key, int v) { p.choice[key] = v; if (key == "language") p.pl = v == 1; }
    void step(const Row& r, int d) { const int n = (int)r.options.size(); const int i = (int)(&chosen(r) - r.options.data()); change(r.key, r.options[(i + d + n) % n].v); }

    void frameAll() {
        m.fill(0, 0, 80, 25, 0x2592, 0x19);
        m.fill(0, 0, 80, 1, ' ', 0x4F); m.middle(0, 80, 0, "RUSTY '94   SETUP   " RUSTY_VERSION, 0x4F);
        m.fill(0, 24, 80, 1, ' ', 0x30);
    }
    void paragraph(int x, int y, int w, const std::string& s, uint8_t a) {
        std::string line; int len = 0; size_t i = 0;
        while (i <= s.size()) {
            const size_t e = std::min(s.find(' ', i), s.size()); const std::string word = s.substr(i, e - i); const int l = Machine::width(word);
            if (len && len + 1 + l > w) { m.at(x, y++, line, a); line.clear(); len = 0; }
            if (len) { line += ' '; ++len; }
            line += word; len += l; i = e + 1;
        }
        m.at(x, y, line, a);
    }
    void desk(const std::vector<Row>& rows, int at) {
        frameAll();
        const int n = (int)rows.size();
        m.box(4, TOP - 2, 72, n + 4, 0x70);
        m.middle(4, 72, TOP - 2, p.L(" Settings ", " Ustawienia "), 0x70);
        for (int i = 0; i < n; ++i) {
            const bool on = i == at; const uint8_t a = on ? 0x1F : 0x70;
            m.fill(6, TOP + i, 68, 1, ' ', a);
            m.at(8, TOP + i, rows[i].name, a);
            if (!rows[i].options.empty()) { m.at(32, TOP + i, on ? "◄" : " ", a); m.at(34, TOP + i, chosen(rows[i]).name, on ? 0x1E : 0x71); if (on) m.at(72, TOP + i, "►", a); }
        }
        m.box(4, 19, 72, 4, 0x3F, false);
        paragraph(6, 20, 68, rows[at].options.empty() ? rows[at].help : chosen(rows[at]).help, 0x3F);
        m.at(2, 24, p.L("↑↓ choose   ←→ change   ENTER list   F10 save   ESC quit", "↑↓ wybór   ←→ zmiana   ENTER lista   F10 zapis   ESC wyjście"), 0x30);
    }
    void pick(const Row& r) {
        const auto under = m.keep();
        const int n = (int)r.options.size(), w = 44, x = 18, y = 8; int at = (int)(&chosen(r) - r.options.data());
        for (bool open = true; open;) {
            m.bring(under);
            m.box(x, y, w, n + 7, 0x1F); m.middle(x, w, y, " " + r.name + " ", 0x1E);
            for (int i = 0; i < n; ++i) { const uint8_t a = i == at ? 0x70 : 0x1F; m.fill(x + 2, y + 2 + i, w - 4, 1, ' ', a); m.at(x + 4, y + 2 + i, (i == at ? "• " : "  ") + r.options[i].name, a); }
            paragraph(x + 3, y + n + 3, w - 6, r.options[at].help, 0x1B);
            const Key k = m.ask(true);
            if (k.code == Key::HOVER) { const int i = k.y / 16 - y - 2; if (i >= 0 && i < n && k.x / 9 > x && k.x / 9 < x + w) at = i; continue; }
            if (k.code == Key::UP) at = (at + n - 1) % n;
            if (k.code == Key::DOWN) at = (at + 1) % n;
            if (k.code == Key::CLICK) { const int i = k.y / 16 - y - 2; if (i >= 0 && i < n && k.x / 9 > x && k.x / 9 < x + w) { change(r.key, r.options[i].v); } open = false; }
            if (k.code == Key::ENTER) { change(r.key, r.options[at].v); open = false; }
            if (k.code == Key::ESC) open = false;
        }
        m.bring(under);
    }
    bool ask(const std::string& s) {
        const auto under = m.keep(); bool yes = false, open = true;
        while (open) {
            m.bring(under); m.box(20, 9, 40, 7, 0x4F); m.middle(20, 40, 11, s, 0x4F);
            m.at(29, 13, p.L("  Yes  ", "  Tak  "), yes ? 0x70 : 0x4F); m.at(44, 13, p.L("  No  ", "  Nie  "), yes ? 0x4F : 0x70);
            const Key k = m.ask();
            if (k.code == Key::LEFT || k.code == Key::RIGHT || k.code == Key::TAB) yes = !yes;
            if (k.ch() == 'y' || k.ch() == 't') { yes = true; open = false; }
            if (k.ch() == 'n' || k.code == Key::ESC) { yes = false; open = false; }
            if (k.code == Key::CLICK && k.y / 16 == 13) { yes = k.x / 9 < 40; open = false; }
            if (k.code == Key::ENTER) open = false;
        }
        m.bring(under);
        return yes;
    }
    void notice(const std::string& s) { m.box(14, 9, 52, 6, 0x4F); m.middle(14, 52, 11, s, 0x4F); m.middle(14, 52, 13, "ENTER", 0x4E); m.ask(); }

    void soundTest() {
        const auto under = m.keep();
        AudioEngine& a = p.sound();
        const int music = p.choice["music"], fx = p.choice["effects"];
        a.setMusicMode(music); a.setSfxMode(fx);
        a.playTrack(TrackId::STAGE1);
        const double from = m.now; double next = m.now + 2.0; int which = 0;
        static const SfxId kFx[] = { SfxId::WHIP, SfxId::PICKUP, SfxId::BREAK, SfxId::POWERUP };
        std::vector<ChannelState> ch; std::vector<std::string> groups; std::vector<uint32_t> hits(64, 0); std::vector<float> bar(64, 0);
        for (;;) {
            m.box(10, 5, 60, 15, 0x1F); m.middle(10, 60, 5, p.L(" Sound test ", " Test dźwięku "), 0x1E);
            m.at(13, 7, p.S("Music:   ", "Muzyka:  ") + p.soundName(music), 0x1F);
            m.at(13, 8, p.S("Effects: ", "Efekty:  ") + p.soundName(fx == 0 ? (music == 0 ? 0 : 2) : fx == 1 ? 0 : 2), 0x1F);
            a.channelSnapshot(ch, groups);
            if (ch.empty()) {                                // a CD has no channels to show: one level for all of it
                const int w = (int)std::min(50.0f, a.outputPeak() * 50); 
                m.at(13, 11, "CD", 0x1B); m.fill(18, 11, 48, 1, 0x2591, 0x19); m.fill(18, 11, std::min(48, w), 1, 0x2588, 0x1A);
            }
            for (size_t i = 0; i < ch.size() && i < 32; ++i) {
                if (ch[i].hits != hits[i]) { hits[i] = ch[i].hits; bar[i] = ch[i].on ? std::max(.35f, ch[i].vol) : 0; }
                else bar[i] = std::max(0.0f, bar[i] - .018f);
                const int x = 13 + (int)(i % 4) * 14, y = 10 + (int)(i / 4), w = std::min(7, (int)(bar[i] * 7 + .5f));
                m.at(x, y, ch[i].name.substr(0, 5), 0x1B); m.fill(x + 6, y, 7, 1, 0x2591, 0x19); m.fill(x + 6, y, w, 1, 0x2588, 0x1A);
            }
            m.middle(10, 60, 18, p.L("Can you hear the music and the effects?   ENTER", "Słychać muzykę i efekty?   ENTER"), 0x1E);
            if (m.now > next) { a.playSfx(kFx[which++ % 4]); next = m.now + 1.6; }
            m.frame();
            const Key k = m.peek();
            if (k.code == Key::ENTER || k.code == Key::ESC || k.code == Key::CLICK || k.ch() == ' ' || m.now - from > 60) break;
        }
        a.stopMusic(); a.stopAllSfx();
        m.bring(under);
    }

    void pictureTest() {
        const bool fine = p.choice["picture"] == 3;
        SDL_Texture* pic = m.texture(p.assets + "/west/CR02.rgba");
        SDL_Texture* small = SDL_CreateTexture(m.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 320, 200);
        if (small) SDL_SetTextureScaleMode(small, SDL_ScaleModeNearest);
        m.mode = Machine::DARK; m.wait(.35); m.mode = Machine::PICTURE;
        m.paint = [&] {
            SDL_Texture* screen = SDL_GetRenderTarget(m.r);
            const int k = fine ? 1 : 2;
            if (!fine) SDL_SetRenderTarget(m.r, small);
            const int W = 640 / k, H = 400 / k;
            if (pic) SDL_RenderCopy(m.r, pic, nullptr, nullptr); 
            auto fill = [&](int x, int y, int w, int h, int r, int g, int b) { const SDL_Rect q{ x, y, w, h }; SDL_SetRenderDrawColor(m.r, (Uint8)r, (Uint8)g, (Uint8)b, 255); SDL_RenderFillRect(m.r, &q); };
            // tones of the mode: thirty-two of a HiColor card, or the sixteen of an old one
            const int n = fine ? 32 : 16, x0 = 360 / k, w = 256 / n / k; static const int c[4][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 1 } };
            for (int j = 0; j < 4; ++j) for (int i = 0; i < n; ++i) { const int v = i * 255 / (n - 1); fill(x0 + i * w, (120 + j * 32) / k, w, 28 / k, c[j][0] * v, c[j][1] * v, c[j][2] * v); }
            for (int i = 0; i < 64 / k * 2; ++i) fill(x0 + i * 2, 264 / k, 1, 24 / k, 240, 240, 240);          // the finest dots there are
            for (int i = 0; i < 24 / k; i += 2) fill(x0 + 136 / k, 264 / k + i, 120 / k, 1, 240, 240, 240);
            fill(0, 0, W, 1, 248, 208, 112); fill(0, H - 1, W, 1, 248, 208, 112); fill(0, 0, 1, H, 248, 208, 112); fill(W - 1, 0, 1, H, 248, 208, 112);
            if (!fine) { SDL_SetRenderTarget(m.r, screen); SDL_RenderCopy(m.r, small, nullptr, nullptr); }
        };
        m.forget(); m.ask();
        m.paint = nullptr; m.mode = Machine::DARK; m.wait(.2); m.mode = Machine::TEXT;
        if (pic) SDL_DestroyTexture(pic);
        if (small) SDL_DestroyTexture(small);
    }
};

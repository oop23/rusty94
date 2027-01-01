#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Windows of 1998 on a Windows of today. Every window here is a real one and every button, field and list in it is the system's own
// control: moving by the caption, the menu of Alt+Space, Tab, Alt and a letter, the clipboard, readers for the blind, all of it is
// Windows itself. Only the painting is ours, on a small canvas that is enlarged by a whole number: grey plates with two edges of light
// and two of shade, dotted focus, captions that fade from navy to blue. The letters are the system's, no font is shipped.
struct Quit {};
using Str = std::wstring;

struct Item {
    enum Type { BUTTON, CHECK, RADIO, EDIT, COMBO, ROW } type;
    RECT r;
    Str text;                                                // & before the letter of Alt
    int id;
    bool on = false, def = false, off = false;
    Str right = L"";                                         // ROW: what stands at its end
    std::vector<Str> list = {};                              // COMBO
    int at = 0;
    HWND h = nullptr;
    int from = 0;                                            // EDIT: dots of text gone out at the left
};

struct Canvas {
    static constexpr COLORREF FACE = RGB(192, 192, 192), LIGHT = RGB(223, 223, 223), WHITE = RGB(255, 255, 255), SHADE = RGB(128, 128, 128), BLACK = 0, NAVY = RGB(0, 0, 128), BLUE = RGB(16, 132, 208);
    static inline HFONT small = nullptr, bold = nullptr, big = nullptr, tall = nullptr, kana = nullptr;
    static inline bool japan = false;                        // all of it in the letters of a Japanese Windows
    static HFONT pick(HFONT f, const Str& s) { if (f && f != small && f != bold) return f; for (size_t i = 0; !japan && i < s.size(); ++i) if (s[i] >= 0x2E80) return kana; return japan ? kana : f ? f : small; }
    int W = 0, H = 0;
    HDC dc = nullptr;
    uint32_t* px = nullptr;
    HBITMAP dib = nullptr;

    void make(int w, int h) {
        drop(); W = w; H = h;
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        dc = CreateCompatibleDC(nullptr); dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0); old_ = SelectObject(dc, dib); SetBkMode(dc, TRANSPARENT);
        auto font = [](int size, int weight, bool italic, const wchar_t* face) { return CreateFontW(-size, 0, 0, 0, weight, italic, 0, 0, EASTEUROPE_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, face); };
        if (!small) { small = font(11, FW_NORMAL, false, L"MS Sans Serif"); bold = font(11, FW_BOLD, false, L"MS Sans Serif"); tall = font(19, FW_BOLD, false, L"Arial"); big = font(44, FW_BOLD, true, L"Times New Roman"); kana = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, L"MS UI Gothic"); }
    }
    void drop() { if (dc) { SelectObject(dc, old_); DeleteDC(dc); DeleteObject(dib); } dc = nullptr; dib = nullptr; }
    ~Canvas() { drop(); }

    void fill(int x, int y, int w, int h, COLORREF c) { const RECT r{ x, y, x + w, y + h }; SetBkColor(dc, c); ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &r, nullptr, 0, nullptr); }
    void edge(int x, int y, int w, int h, COLORREF a, COLORREF b) { fill(x, y, w, 1, a); fill(x, y, 1, h, a); fill(x, y + h - 1, w, 1, b); fill(x + w - 1, y, 1, h, b); }
    void raised(int x, int y, int w, int h) { fill(x, y, w, h, FACE); edge(x, y, w, h, WHITE, BLACK); edge(x + 1, y + 1, w - 2, h - 2, LIGHT, SHADE); }
    void pressed(int x, int y, int w, int h) { fill(x, y, w, h, FACE); edge(x, y, w, h, BLACK, BLACK); edge(x + 1, y + 1, w - 2, h - 2, SHADE, SHADE); }
    void sunken(int x, int y, int w, int h, COLORREF in) { fill(x, y, w, h, in); edge(x, y, w, h, SHADE, WHITE); edge(x + 1, y + 1, w - 2, h - 2, BLACK, LIGHT); }
    void line(int x, int y, int w) { fill(x, y, w, 1, SHADE); fill(x, y + 1, w, 1, WHITE); }
    void frame(int x, int y, int w, int h, const Str& t) {   // a group: an etched line with a name in it
        edge(x, y, w, h, SHADE, WHITE); edge(x + 1, y + 1, w - 2, h - 2, WHITE, SHADE);
        const int l = width(t); fill(x + 7, y - 5, l + 6, 13, FACE); text(x + 10, y - 6, t);
    }
    void text(int x, int y, const Str& s, COLORREF c = BLACK, HFONT f = nullptr) { SelectObject(dc, pick(f, s)); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); TextOutW(dc, x, y, s.c_str(), (int)s.size()); }
    void label(int x, int y, const Str& s, COLORREF c = BLACK, HFONT f = nullptr) { SelectObject(dc, pick(f, s)); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); RECT r{ x, y, x + 999, y + 40 }; DrawTextW(dc, s.c_str(), -1, &r, DT_SINGLELINE | DT_NOCLIP); }
    static Str plain(Str s) { for (size_t i = 0; (i = s.find(L'&', i)) != Str::npos; ++i) s.erase(i, 1); return s; }
    int width(const Str& s, HFONT f = nullptr) { SelectObject(dc, pick(f, s)); SIZE z{}; GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z); return z.cx; }
    void middle(int cx, int y, const Str& s, COLORREF c = BLACK, HFONT f = nullptr) { text(cx - width(s, f) / 2, y, s, c, f); }
    int para(int x, int y, int w, const Str& s, COLORREF c = BLACK, HFONT f = nullptr) { SelectObject(dc, pick(f, s)); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); RECT r{ x, y, x + w, y + 900 }; return y + DrawTextW(dc, s.c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL); }
    void bitmap(const wchar_t* name, int x, int y, int from = 0, int wide = 0) {
        static std::map<Str, HBITMAP> all; HBITMAP& b = all[name]; if (!b) b = (HBITMAP)LoadImageW(GetModuleHandleW(nullptr), name, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION); if (!b) return;
        BITMAP z{}; GetObjectW(b, sizeof z, &z); HDC d = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(d, b); BitBlt(dc, x, y, wide ? wide : z.bmWidth, z.bmHeight, d, from, 0, SRCCOPY); SelectObject(d, o); DeleteDC(d);
    }
    void icon(const wchar_t* name, int x, int y) { static std::map<Str, HICON> all; HICON& i = all[name]; if (!i) i = (HICON)LoadImageW(GetModuleHandleW(nullptr), name, IMAGE_ICON, 32, 32, 0); if (i) DrawIconEx(dc, x, y, i, 32, 32, 0, nullptr, DI_NORMAL); }
    void gradient(int x, int y, int w, int h, COLORREF a, COLORREF b, bool down) {
        GdiFlush();
        for (int j = std::max(0, y); j < std::min(H, y + h); ++j) for (int i = std::max(0, x); i < std::min(W, x + w); ++i) {
            const int t = down ? (j - y) * 256 / std::max(1, h) : (i - x) * 256 / std::max(1, w);
            auto c = [&](int s) { return (uint32_t)(((a >> s & 255) * (256 - t) + (b >> s & 255) * t) >> 8); };
            px[j * W + i] = c(0) << 16 | c(8) << 8 | c(16);
        }
    }
    void bar(int x, int y, int w, int h, double t) {         // a bar across, in blocks
        sunken(x, y, w, h, FACE); const int l = (int)((w - 4) * std::clamp(t, 0.0, 1.0));
        for (int i = 0; i + 8 <= l; i += 10) fill(x + 3 + i, y + 3, 8, h - 6, NAVY);
    }
    void tick(int x, int y, COLORREF c) { for (int k = 0; k < 7; ++k) fill(x + 3 + k, y + (k < 3 ? 5 + k : 9 - k), 1, 3, c); }
    void dotted(int x, int y, int w, int h) { GdiFlush(); auto d = [&](int i, int j) { if ((i + j) & 1 && i >= 0 && j >= 0 && i < W && j < H) px[j * W + i] ^= 0xFFFFFF; }; for (int i = x; i < x + w; ++i) { d(i, y); d(i, y + h - 1); } for (int j = y + 1; j < y + h - 1; ++j) { d(x, j); d(x + w - 1, j); } }
    void warning(int x, int y) {                             // the yellow triangle, 32 dots wide
        HGDIOBJ p = SelectObject(dc, GetStockObject(BLACK_PEN)); HBRUSH b = CreateSolidBrush(RGB(255, 255, 0)); HGDIOBJ o = SelectObject(dc, b);
        const POINT t[3] = { { x + 15, y }, { x + 30, y + 30 }, { x, y + 30 } }; Polygon(dc, t, 3); SelectObject(dc, o); SelectObject(dc, p); DeleteObject(b); fill(x + 14, y + 9, 3, 11, 0); fill(x + 14, y + 23, 3, 3, 0);
    }
    enum Sign { WARN, ASK, INFO, STOP };                     // the four signs of a message, each with its sound in Form::message
    void sign(Sign s, int x, int y) {
        if (s == WARN) { warning(x, y); return; }
        const COLORREF c = s == STOP ? RGB(255, 0, 0) : WHITE; HPEN pen = CreatePen(PS_SOLID, 1, s == STOP ? RGB(128, 0, 0) : SHADE); HBRUSH b = CreateSolidBrush(c), g = CreateSolidBrush(SHADE);
        HGDIOBJ o1 = SelectObject(dc, GetStockObject(NULL_PEN)), o2 = SelectObject(dc, g); Ellipse(dc, x + 2, y + 2, x + 33, y + 33); SelectObject(dc, pen); SelectObject(dc, b); Ellipse(dc, x, y, x + 30, y + 30);
        if (s != STOP) { const POINT t[3] = { { x + 17, y + 27 }, { x + 23, y + 26 }, { x + 23, y + 33 } }; Polygon(dc, t, 3); fill(x + 17, y + 24, 6, 3, WHITE); }
        SelectObject(dc, o1); SelectObject(dc, o2); DeleteObject(pen); DeleteObject(b); DeleteObject(g);
        if (s == STOP) for (int i = 0; i < 12; ++i) { fill(x + 8 + i, y + 9 + i, 4, 2, WHITE); fill(x + 19 - i, y + 9 + i, 4, 2, WHITE); }
        else { static const char* k[2][17] = { { "..bbbbbb..", ".bbbbbbbb.", "bbb....bbb", "bbb....bbb", ".......bbb", "......bbb.", ".....bbb..", "....bbb...", "....bbb...", "....bbb...", "..........", "....bbb...", "....bbb...", "....bbb..." }, { "...bbbb...", "...bbbb...", "...bbbb...", "..........", ".bbbbbb...", "...bbbb...", "...bbbb...", "...bbbb...", "...bbbb...", "...bbbb...", "...bbbb...", "...bbbb...", ".bbbbbbbb.", ".........." } };
            for (int j = 0; j < 14; ++j) for (int i = 0; i < 10; ++i) if (k[s == INFO][j][i] == 'b') fill(x + 10 + i, y + 8 + j, 1, 1, RGB(0, 0, 255)); }
    }
    // the dots of FF00FF stay out; or, light: the picture is only so much light on what lies there already
    void sprite(const wchar_t* name, int x, int y, int from = 0, int wide = 0, bool light = false) {
        static std::map<Str, HBITMAP> all; HBITMAP& b = all[name]; if (!b) b = (HBITMAP)LoadImageW(GetModuleHandleW(nullptr), name, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION); if (!b) return;
        BITMAP z{}; GetObjectW(b, sizeof z, &z); const int w = wide ? wide : z.bmWidth; static std::vector<uint32_t> d; d.resize((size_t)z.bmWidth * z.bmHeight); BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = z.bmWidth; bi.bmiHeader.biHeight = -z.bmHeight; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        GetDIBits(dc, b, 0, z.bmHeight, d.data(), &bi, DIB_RGB_COLORS); GdiFlush();
        for (int j = std::max(0, -y); j < std::min((int)z.bmHeight, H - y); ++j) for (int i = std::max(0, -x); i < std::min(w, W - x); ++i) { const uint32_t c = d[(size_t)(j * z.bmWidth + from + i)] & 0xFFFFFF; uint32_t& o = px[(y + j) * W + x + i]; if (light) { uint32_t r = 0; for (int s = 0; s < 24; s += 8) r |= std::min(255u, (o >> s & 255) + (c >> s & 255)) << s; o = r; } else if (c != 0xFF00FF) o = c; }
    }
    // Ten drawings a second, no more: that is how Windows 98 moved it. The sheet leaves the place it comes from, tumbles over, stops above the
    // open folder, drops between its back and its front, and the folder shuts on it.
    void flight(double now, int from, int folder, int y) {
        const int k = (int)(now * 10) % 27, fly = 17, open = k < 11 || k > 23 ? 0 : k == 11 || k == 23 ? 1 : 2; sprite(L"FOLDER", folder, y, open ? open * 80 - 40 : 0, 40);
        static const int rise[17] = { 0, -3, -6, -8, -10, -11, -12, -13, -13, -14, -14, -14, -14, -14, -14, -14, -14 }, drop[4] = { -9, -4, 1, 1 };
        if (k < fly) sprite(L"SHEET", from + k * (folder + 5 - from) / 16, y + 3 + rise[k], std::min(k, 15) * 28, 28); else if (k < 24) sprite(L"SHEET", folder + 5, y + 3 + drop[std::min(k - fly, 3)], 15 * 28, 28);
        if (open) sprite(L"FOLDER", folder, y, open * 80, 40);
    }
    void full(int x, int y) { sprite(L"FOLDER", x, y, 120, 40); sprite(L"SHEET", x + 5, y - 3, 15 * 28, 28); sprite(L"FOLDER", x, y, 160, 40); }      // a folder with a sheet in it
    void out(HDC d, int x, int y, int w, int h, int k, int tx, int ty) { GdiFlush(); SetStretchBltMode(d, COLORONCOLOR); StretchBlt(d, tx, ty, w * k, h * k, dc, x, y, w, h, SRCCOPY); }
private:
    HGDIOBJ old_ = nullptr;
};

class Form;
// what all windows share: the clock, the loop of messages, the script of the tests
struct App {
    HINSTANCE inst = nullptr;
    int K = 1;                                               // how much larger than in 1998, a whole number
    double now = 0;
    bool testing = false, silent = false;
    std::vector<Form*> forms;                                // the last one is on top
    static int fit(int w, int h) { RECT m{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &m, 0); return std::max(1, (int)std::min((m.right - m.left) / (w + 4), (m.bottom - m.top) / (h + 4))); }
    void start(HINSTANCE i, int w, int h, bool roomy = false);                   // w, h: its largest window; everything grows by the largest whole number at which that one fits the screen
    void tick();
    void hold(double sec) { const double end = now + sec; while (now < end) tick(); }
    void beep(UINT kind) { if (!testing && !silent) MessageBeep(kind); }       // what this Windows plays at a message
    // the old sounds that lie in every Windows since then; where one is missing, the system's plain one. Nothing of theirs is shipped
    void media(const wchar_t* name, UINT other = MB_OK) {
        if (testing || silent) return;
        wchar_t b[MAX_PATH]; GetWindowsDirectoryW(b, MAX_PATH); if (!PlaySoundW((Str(b) + L"\\Media\\" + name + L".wav").c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT)) MessageBeep(other);
    }
private:
    struct Step { double t; std::string what, arg; };
    std::deque<Step> script_;
    LARGE_INTEGER freq_{}, last_{};
    double blink_ = 0;
    void run(const Step& s);
};
inline App app;

class Form : public Canvas {
public:
    enum { PLAIN = 1, BUSY = 2, WHOLE = 4, CORNER = 8 };     // no caption; an hourglass; the whole screen, the taskbar under it; low at the right
    HWND h = nullptr;
    Str title;
    std::function<void()> paint;                             // what lies under the controls
    std::vector<Item> items;
    int escape = -1;                                         // what the cross and Esc say; -1: they are not there

    Form(const Str& name, int w, int ht, Form* over, int kind = 0) : title(name), owner_(over), kind_(kind) {
        static bool known = false;
        if (!known) { known = true; WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = app.inst; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hIcon = LoadIconW(app.inst, L"IDI_ICON1"); c.lpszClassName = L"Rusty98"; RegisterClassW(&c); }
        MONITORINFO mi{}; mi.cbSize = sizeof mi; POINT p{}; GetCursorPos(&p); GetMonitorInfoW(over ? MonitorFromWindow(over->h, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY), &mi); RECT m = (kind & WHOLE) || (over && over->kind_ & WHOLE) ? mi.rcMonitor : mi.rcWork;
        const int K = app.K; int cw = w * K, ch = ht * K, x, y;
        if (kind & WHOLE) { cw = m.right - m.left; ch = m.bottom - m.top; w = (cw + K - 1) / K; ht = (ch + K - 1) / K; x = m.left; y = m.top; }
        else if (kind & CORNER) { x = m.right - cw - 12 * K; y = m.bottom - ch - 12 * K; }
        else { x = m.left + (m.right - m.left - cw) / 2; y = m.top + (m.bottom - m.top - ch) / 2; }
        make(w, ht);
        h = CreateWindowExW(over ? 0 : WS_EX_APPWINDOW, L"Rusty98", title.c_str(), WS_POPUP | WS_SYSMENU | WS_CLIPCHILDREN | (over ? 0 : WS_MINIMIZEBOX), x, y, cw, ch, over ? over->h : nullptr, nullptr, app.inst, this);
        app.forms.push_back(this);
        if (over) EnableWindow(over->h, FALSE);              // as a dialogue does with the window it belongs to
    }
    ~Form() { clear(); app.forms.erase(std::remove(app.forms.begin(), app.forms.end(), this), app.forms.end()); if (owner_) { EnableWindow(owner_->h, TRUE); if (IsWindowVisible(owner_->h)) SetActiveWindow(owner_->h); } if (h) { SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); } }
    Form(const Form&) = delete; Form& operator=(const Form&) = delete;
    void show() { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); SetActiveWindow(h); refocus(); UpdateWindow(h); }
    void again() { InvalidateRect(h, nullptr, FALSE); }
    void name(const Str& t) { if (t != title) { title = t; SetWindowTextW(h, t.c_str()); again(); } }

    // ---- controls
    Item& add(Item i) {
        static const struct { const wchar_t* cls; DWORD style; } k[] = { { L"BUTTON", BS_PUSHBUTTON }, { L"BUTTON", BS_AUTOCHECKBOX }, { L"BUTTON", BS_AUTORADIOBUTTON }, { L"EDIT", ES_AUTOHSCROLL }, { L"COMBOBOX", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS }, { L"BUTTON", BS_AUTOCHECKBOX } };
        const int K = app.K; DWORD s = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | k[i.type].style;
        if (i.type != Item::RADIO || i.on) s |= WS_TABSTOP;
        if (items.empty() || items.back().type != i.type) s |= WS_GROUP;                                   // arrows stay within things of one kind
        if (i.type == Item::BUTTON && i.def) s |= BS_DEFPUSHBUTTON;
        if (i.off) s |= WS_DISABLED;
        const int w = i.r.right - i.r.left, ht = i.r.bottom - i.r.top;
        i.h = CreateWindowExW(0, k[i.type].cls, i.type == Item::ROW ? (i.text + L"  " + i.right).c_str() : i.text.c_str(), s, i.r.left * K, i.r.top * K, w * K, (i.type == Item::COMBO ? ht + 16 * (int)i.list.size() + 8 : ht) * K, h, (HMENU)(INT_PTR)(i.id + 100), app.inst, nullptr);
        SendMessageW(i.h, WM_SETFONT, (WPARAM)small, 0);
        if (i.type == Item::CHECK || i.type == Item::RADIO || i.type == Item::ROW) SendMessageW(i.h, BM_SETCHECK, i.on, 0);
        if (i.type == Item::EDIT) { SendMessageW(i.h, EM_SETLIMITTEXT, 200, 0); SendMessageW(i.h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0); }
        if (i.type == Item::COMBO) {
            for (const Str& t : i.list) SendMessageW(i.h, CB_ADDSTRING, 0, (LPARAM)t.c_str());
            SendMessageW(i.h, CB_SETCURSEL, i.at, 0); SendMessageW(i.h, CB_SETITEMHEIGHT, 0, 16 * K);
            RECT q; SendMessageW(i.h, CB_SETITEMHEIGHT, (WPARAM)-1, ht * K - 6); GetWindowRect(i.h, &q); SendMessageW(i.h, CB_SETITEMHEIGHT, (WPARAM)-1, ht * K - 6 + ht * K - (q.bottom - q.top));
            COMBOBOXINFO c{}; c.cbSize = sizeof c; if (GetComboBoxInfo(i.h, &c) && c.hwndList) { SetWindowLongPtrW(c.hwndList, GWLP_USERDATA, (LONG_PTR)i.h); drops()[c.hwndList] = (WNDPROC)SetWindowLongPtrW(c.hwndList, GWLP_WNDPROC, (LONG_PTR)drop); SetClassLongPtrW(c.hwndList, GCL_STYLE, GetClassLongPtrW(c.hwndList, GCL_STYLE) & ~CS_DROPSHADOW); }
        }
        items.push_back(i); kids()[i.h] = { this, (WNDPROC)SetWindowLongPtrW(i.h, GWLP_WNDPROC, (LONG_PTR)kid) };
        return items.back();
    }
    void button(int x, int y, const Str& t, int id, bool def = false, bool off = false, int w = 75) { add({ Item::BUTTON, { x, y, x + w, y + 23 }, t, id, false, def, off }); if (def) focus(id); }
    void clear() { focus_ = 0; events_.clear(); if (h) SetFocus(h); if (slide.h) { DestroyWindow(slide.h); slide = {}; } std::vector<Item> was; was.swap(items); for (Item& i : was) DestroyWindow(i.h); again(); }
    Item* find(int id) { for (Item& i : items) if (i.id == id) return &i; return nullptr; }
    void focus(int id) { focus_ = id; refocus(); }
    void enable(int id, bool on) { if (Item* i = find(id)) { i->off = !on; EnableWindow(i->h, on); } }
    void say(int id, const Str& t) { if (Item* i = find(id)) { i->text = t; SetWindowTextW(i->h, t.c_str()); } }

    // ---- a bar for scrolling: arrows, a thumb to drag, the trough by pages, the wheel, the keys. One for a window
    struct Bar { HWND h = nullptr; RECT r{}; int pos = 0, most = 0, page = 1, held = 0, grab = 0; } slide;      // held: 1 up, 2 down, 3 a page up, 4 a page down, 5 the thumb
    void scroll(int x, int y, int ht, int most, int page) {
        static bool known = false; if (!known) { known = true; WNDCLASSW c{}; c.lpfnWndProc = barProc; c.hInstance = app.inst; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.lpszClassName = L"Rusty98Bar"; RegisterClassW(&c); }
        const int K = app.K; slide = {}; slide.r = { x, y, x + 16, y + ht }; slide.most = std::max(0, most); slide.page = std::max(1, page);
        slide.h = CreateWindowExW(0, L"Rusty98Bar", L"", WS_CHILD | WS_VISIBLE | (most > 0 ? WS_TABSTOP : 0), x * K, y * K, 16 * K, ht * K, h, nullptr, app.inst, this);
    }
    void scrollTo(int p) { p = std::clamp(p, 0, slide.most); if (p != slide.pos) { slide.pos = p; again(); InvalidateRect(slide.h, nullptr, FALSE); } }

    // one turn of the loop; the id of what was pressed or changed, or 0
    int poll() { app.tick(); if (events_.empty()) return 0; const int e = events_.front(); events_.pop_front(); return e; }
    int wait() { for (;;) if (const int e = poll()) return e; }
    void forget() { events_.clear(); }
    int focused() { Item* i = of(GetFocus()); return i ? i->id : 0; }
    HWND kidOf(int id) { Item* i = find(id); return i ? i->h : nullptr; }
    POINT cross() const { return { (W - 13) * app.K, 12 * app.K }; }
    void blinkCaret() { for (Item& i : items) if (i.type == Item::EDIT && GetFocus() == i.h) InvalidateRect(i.h, nullptr, FALSE); }

private:
    Form* owner_; int kind_;
    int focus_ = 0;
    bool active_ = false, held_ = false, in_ = false;        // held_: the cross is pressed, in_: and the mouse is still over it
    std::deque<int> events_;
    struct Kid { Form* f; WNDPROC old; };
    static std::map<HWND, Kid>& kids() { static std::map<HWND, Kid> k; return k; }

    // the list that drops from a COMBO is a window of its own, and Windows frames it with one dot of the screen: here a dot as large as all the others
    static std::map<HWND, WNDPROC>& drops() { static std::map<HWND, WNDPROC> d; return d; }
    static LRESULT CALLBACK drop(HWND w, UINT m, WPARAM a, LPARAM l) {
        const auto at = drops().find(w); if (at == drops().end()) return DefWindowProcW(w, m, a, l);
        const WNDPROC old = at->second; const int K = app.K;
        auto frame = [&](HDC d) { RECT r; GetWindowRect(w, &r); OffsetRect(&r, -r.left, -r.top); const HBRUSH b = (HBRUSH)GetStockObject(BLACK_BRUSH); const RECT s[] = { { 0, 0, r.right, K }, { 0, r.bottom - K, r.right, r.bottom }, { 0, 0, K, r.bottom }, { r.right - K, 0, r.right, r.bottom } }; for (const RECT& q : s) FillRect(d, &q, b); };
        switch (m) {
            case WM_NCCALCSIZE: InflateRect(a ? &((NCCALCSIZE_PARAMS*)l)->rgrc[0] : (RECT*)l, -K, -K); return 0;
            case WM_NCPAINT: { const HDC d = GetWindowDC(w); frame(d); ReleaseDC(w, d); return 0; }
            case WM_PRINT: { if (l & PRF_NONCLIENT) frame((HDC)a); if (l & PRF_CLIENT) { const int s = SaveDC((HDC)a); OffsetViewportOrgEx((HDC)a, K, K, nullptr); CallWindowProcW(old, w, WM_PRINTCLIENT, a, PRF_CLIENT | PRF_ERASEBKGND); RestoreDC((HDC)a, s); } return 0; }
            case WM_WINDOWPOSCHANGING: {                         // room for the thicker frame, above the field as well as below it
                WINDOWPOS& p = *(WINDOWPOS*)l; const int n = (int)CallWindowProcW(old, w, LB_GETCOUNT, 0, 0), ht = 16 * K * n + 2 * K; if (p.flags & SWP_NOSIZE || n < 1) break;
                RECT q; GetWindowRect((HWND)GetWindowLongPtrW(w, GWLP_USERDATA), &q); if (!(p.flags & SWP_NOMOVE) && p.y < q.top) p.y = q.top - ht;
                p.cy = ht; return 0;
            }
            case WM_NCDESTROY: drops().erase(at); break;
            default: break;
        }
        return CallWindowProcW(old, w, m, a, l);
    }

    int thumb(int& ht) const { const int room = slide.r.bottom - slide.r.top - 32; ht = std::max(10, room * slide.page / (slide.most + slide.page)); return 16 + (slide.most ? (room - ht) * slide.pos / slide.most : 0); }
    void barStep() { scrollTo(slide.pos + (slide.held == 1 ? -1 : slide.held == 2 ? 1 : slide.held == 3 ? -slide.page : slide.held == 4 ? slide.page : 0)); }
    void barDraw() {
        const int x = slide.r.left, y = slide.r.top, ht = slide.r.bottom - y; int th; const int t = thumb(th); GdiFlush();
        for (int j = y; j < y + ht; ++j) for (int i = x; i < x + 16; ++i) px[j * W + i] = (i + j) & 1 ? 0xFFFFFF : 0xC0C0C0;
        for (int k = 0; k < 2; ++k) { const int b = k ? y + ht - 16 : y, d = slide.held == k + 1; if (d) pressed(x, b, 16, 16); else raised(x, b, 16, 16); for (int i = 0; i < 4; ++i) { const int l = k ? 3 - i : i; if (!slide.most) fill(x + 7 - l + 1, b + 6 + i + 1, 2 * l + 1, 1, WHITE); fill(x + 7 - l + d, b + 6 + i + d, 2 * l + 1, 1, slide.most ? BLACK : SHADE); } }
        if (slide.most) raised(x, y + t, 16, th);
    }
    static LRESULT CALLBACK barProc(HWND w, UINT m, WPARAM a, LPARAM l) {
        if (m == WM_NCCREATE) SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        Form* f = (Form*)GetWindowLongPtrW(w, GWLP_USERDATA); if (!f || (f->slide.h && f->slide.h != w)) return DefWindowProcW(w, m, a, l);
        Bar& b = f->slide; const int y = GET_Y_LPARAM(l) / app.K, ht = b.r.bottom - b.r.top;
        switch (m) {
            case WM_ERASEBKGND: return 1;
            case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(w, &p); f->barDraw(); f->out(d, b.r.left, b.r.top, 16, ht, app.K, 0, 0); EndPaint(w, &p); return 0; }
            case WM_PRINTCLIENT: f->barDraw(); f->out((HDC)a, b.r.left, b.r.top, 16, ht, app.K, 0, 0); return 0;
            case WM_GETDLGCODE: return DLGC_WANTARROWS;
            case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: { if (!b.most) return 0; int th; const int t = f->thumb(th); SetFocus(w); SetCapture(w); b.held = y < 16 ? 1 : y >= ht - 16 ? 2 : y < t ? 3 : y >= t + th ? 4 : 5; b.grab = y - t; f->barStep(); SetTimer(w, 1, 300, nullptr); InvalidateRect(w, nullptr, FALSE); return 0; }
            case WM_TIMER: { SetTimer(w, 1, 50, nullptr); POINT p; GetCursorPos(&p); ScreenToClient(w, &p); int th; const int t = f->thumb(th), my = p.y / app.K; if (b.held < 3 || (b.held == 3 && my < t) || (b.held == 4 && my >= t + th)) f->barStep(); return 0; }
            case WM_MOUSEMOVE: if (b.held == 5) { int th; f->thumb(th); const int room = ht - 32 - th; if (room > 0) f->scrollTo(((y - b.grab - 16) * b.most + room / 2) / room); } return 0;
            case WM_LBUTTONUP: ReleaseCapture(); return 0;
            case WM_CAPTURECHANGED: b.held = 0; KillTimer(w, 1); InvalidateRect(w, nullptr, FALSE); return 0;
            case WM_KEYDOWN: f->scrollTo(a == VK_UP ? b.pos - 1 : a == VK_DOWN ? b.pos + 1 : a == VK_PRIOR ? b.pos - b.page : a == VK_NEXT ? b.pos + b.page : a == VK_HOME ? 0 : a == VK_END ? b.most : b.pos); return 0;
            default: return DefWindowProcW(w, m, a, l);
        }
    }
    void refocus() {
        if (!active_ && GetActiveWindow() != h) return;
        HWND to = kidOf(focus_); if (!to || !IsWindowEnabled(to)) { to = nullptr; for (Item& i : items) if (IsWindowEnabled(i.h) && (GetWindowLongW(i.h, GWL_STYLE) & WS_TABSTOP)) { to = i.h; break; } }
        SetFocus(to ? to : h);
    }
    Item* of(HWND w) { for (Item& i : items) if (i.h == w) return &i; return nullptr; }
    RECT crossBox() const { return { W - 21, 5, W - 5, 19 }; }

    void render() {
        fill(0, 0, W, H, FACE);
        if (!(kind_ & (PLAIN | WHOLE))) {
            raised(0, 0, W, H); if (active_) gradient(3, 3, W - 6, 18, NAVY, BLUE, false); else gradient(3, 3, W - 6, 18, SHADE, RGB(192, 192, 192), false);
            text(7, 5, title, active_ ? WHITE : FACE, bold);
            const bool d = held_ && in_; const RECT c = crossBox(); if (d) pressed(c.left, c.top, 16, 14); else raised(c.left, c.top, 16, 14);
            for (int i = 0; i < 7; ++i) for (int j : { i, 6 - i }) { if (escape < 0) fill(W - 16 + j, 9 + i, 2, 1, WHITE); }
            for (int i = 0; i < 7; ++i) for (int j : { i, 6 - i }) fill(W - 17 + j + d, 8 + i + d, 2, 1, escape < 0 ? SHADE : BLACK);
        }
        if (paint) paint();
    }
    void draw(Item& i) {
        const int x = i.r.left, y = i.r.top, w = i.r.right - x, ht = i.r.bottom - y; const bool f = GetFocus() == i.h && active_, off = !IsWindowEnabled(i.h);
        const LRESULT s = i.type == Item::EDIT || i.type == Item::COMBO ? 0 : SendMessageW(i.h, BM_GETSTATE, 0, 0); const bool d = (s & BST_PUSHED) != 0, on = (s & 3) == BST_CHECKED;
        const COLORREF ink = off ? SHADE : BLACK;
        fill(x, y, w, ht, FACE);
        switch (i.type) {
            case Item::BUTTON: {
                const bool def = (GetWindowLongW(i.h, GWL_STYLE) & BS_TYPEMASK) == BS_DEFPUSHBUTTON;
                if (d) pressed(x, y, w, ht); else if (def) { edge(x, y, w, ht, BLACK, BLACK); raised(x + 1, y + 1, w - 2, ht - 2); } else raised(x, y, w, ht);
                const int tx = x + (w - width(plain(i.text))) / 2 + d, ty = y + (ht - 13) / 2 + d;
                if (off) label(tx + 1, ty + 1, i.text, WHITE);
                label(tx, ty, i.text, ink); if (f) dotted(x + 4, y + 4, w - 8, ht - 8);
                break;
            }
            case Item::CHECK:
                sunken(x, y + 1, 13, 13, d || off ? FACE : WHITE); if (on) tick(x, y + 1, ink);
                label(x + 19, y + 1, i.text, ink); if (f) dotted(x + 17, y, width(plain(i.text)) + 4, 15);
                break;
            case Item::RADIO: {
                static const char* k[12] = { "....ssss....", "..ssbbbbss..", ".sbbwwwwwwh.", ".sbwwwwwwlh.", "sbwwwwwwwwlh", "sbwwwwwwwwlh", "sbwwwwwwwwlh", "sbwwwwwwwwlh", ".sbwwwwwwlh.", ".sllwwwwllh.", "..hhllllhh..", "....hhhh...." };
                for (int b = 0; b < 12; ++b) for (int a = 0; a < 12; ++a) if (k[b][a] != '.') fill(x + a, y + 1 + b, 1, 1, k[b][a] == 's' ? SHADE : k[b][a] == 'b' ? BLACK : k[b][a] == 'l' ? LIGHT : d ? FACE : WHITE);
                if (on) { fill(x + 4, y + 6, 4, 2, BLACK); fill(x + 5, y + 5, 2, 4, BLACK); }
                label(x + 19, y + 1, i.text, ink, bold); if (f) dotted(x + 17, y, width(plain(i.text), bold) + 4, 15);
                break;
            }
            case Item::EDIT: {
                sunken(x, y, w, ht, WHITE); DWORD a = 0, b = 0; SendMessageW(i.h, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
                const int caret = width(i.text.substr(0, b)), room = w - 10; i.from = std::clamp(i.from, std::max(0, caret - room), std::max(0, caret - 8)); if (width(i.text) <= room) i.from = 0;
                const int saved = SaveDC(dc); IntersectClipRect(dc, x + 3, y + 2, x + w - 3, y + ht - 2); const int tx = x + 5 - i.from, ty = y + (ht - 13) / 2;
                text(tx, ty, i.text);
                if (f && a != b) { const int l = width(i.text.substr(0, a)); fill(tx + l, ty - 1, caret - l, 15, NAVY); IntersectClipRect(dc, tx + l, ty - 1, tx + caret, ty + 14); text(tx, ty, i.text, WHITE); }
                RestoreDC(dc, saved); if (f && a == b && std::fmod(app.now, 1.0) < .5) fill(tx + caret, ty - 1, 1, 15, BLACK);
                break;
            }
            case Item::COMBO: {
                const bool open = SendMessageW(i.h, CB_GETDROPPEDSTATE, 0, 0) != 0;
                sunken(x, y, w, ht, off ? FACE : WHITE); if (f && !open) fill(x + 3, y + 3, w - 22, ht - 6, NAVY);
                if (i.at >= 0 && i.at < (int)i.list.size()) text(x + 6, y + (ht - 13) / 2, i.list[i.at], off ? SHADE : f && !open ? WHITE : BLACK);
                if (open) pressed(x + w - 18, y + 2, 16, ht - 4); else raised(x + w - 18, y + 2, 16, ht - 4);
                for (int k = 0; k < 4; ++k) fill(x + w - 14 + k + open, y + ht / 2 - 2 + k + open, 7 - 2 * k, 1, ink);
                break;
            }
            case Item::ROW:
                fill(x, y, w, ht, f ? NAVY : WHITE); sunken(x + 3, y + 2, 13, 13, off ? FACE : WHITE); if (on) tick(x + 3, y + 2, ink);
                text(x + 21, y + 2, i.text, f ? WHITE : ink); text(x + w - 8 - width(i.right), y + 2, i.right, f ? WHITE : ink); if (f) dotted(x, y, w, ht);
        }
    }
    void paintKid(Item& i, HDC d) { draw(i); out(d, i.r.left, i.r.top, i.r.right - i.r.left, i.r.bottom - i.r.top, app.K, 0, 0); }

    static LRESULT CALLBACK kid(HWND w, UINT m, WPARAM a, LPARAM l) {
        const auto k = kids().find(w); if (k == kids().end()) return DefWindowProcW(w, m, a, l);
        const Kid me = k->second; Item* i = me.f->of(w);
        if (m == WM_NCDESTROY) { SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)me.old); kids().erase(k); return CallWindowProcW(me.old, w, m, a, l); }
        if (!i) return CallWindowProcW(me.old, w, m, a, l);
        const bool field = i->type == Item::EDIT;
        if (m == WM_ERASEBKGND) return 1;
        if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(w, &p); me.f->paintKid(*i, d); EndPaint(w, &p); return 0; }
        if (m == WM_PRINTCLIENT || m == WM_PRINT) { me.f->paintKid(*i, (HDC)a); return 0; }
        if (field && (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_MOUSEMOVE || m == WM_LBUTTONDBLCLK)) {     // the field thinks in small letters: tell it the letter that is under the mouse
            const int x = GET_X_LPARAM(l) / app.K - 5 + i->from; int n = 0; const int len = (int)i->text.size(); while (n < len && (me.f->width(i->text.substr(0, n)) + me.f->width(i->text.substr(0, n + 1))) / 2 < x) ++n;
            int to = 0; if (len) { if (n < len) to = (short)LOWORD(SendMessageW(w, EM_POSFROMCHAR, n, 0)); else to = (short)LOWORD(SendMessageW(w, EM_POSFROMCHAR, len - 1, 0)) + me.f->width(i->text.substr(len - 1)) + 2; }
            l = MAKELPARAM((WORD)(short)to, 6);
        }
        const LRESULT r = CallWindowProcW(me.old, w, m, a, l);
        if (!IsWindow(w)) return r;
        if (field && m == WM_SETFOCUS) HideCaret(w);
        if (i->type == Item::ROW && m == WM_SETFOCUS) me.f->again();         // the description under the list follows
        switch (m) {
            case WM_SETFOCUS: me.f->focus_ = i->id; [[fallthrough]];
            case WM_KILLFOCUS: case WM_ENABLE: case WM_SETTEXT: case BM_SETSTATE: case BM_SETCHECK: case BM_SETSTYLE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR: case WM_CAPTURECHANGED:
            case CB_SETCURSEL: case CB_SHOWDROPDOWN: case WM_PASTE: case WM_CUT: case WM_UNDO: case WM_CLEAR: case EM_SETSEL: case WM_COMMAND: case WM_MOUSEWHEEL: RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); break;
            case WM_MOUSEMOVE: if (GetCapture() == w) RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); break;
            default: break;
        }
        return r;
    }
    void command(WPARAM a, LPARAM l) {
        if (!l) { if (LOWORD(a) == IDCANCEL && escape >= 0) events_.push_back(escape); return; }
        Item* i = of((HWND)l); if (!i) return; const int what = HIWORD(a);
        if (i->type == Item::EDIT) { if (what == EN_CHANGE) { wchar_t b[256]; GetWindowTextW(i->h, b, 256); i->text = b; again(); } return; }
        if (i->type == Item::COMBO) { const int n = (int)SendMessageW(i->h, CB_GETCURSEL, 0, 0); if (n != i->at && (what == CBN_CLOSEUP || (what == CBN_SELCHANGE && !SendMessageW(i->h, CB_GETDROPPEDSTATE, 0, 0)))) { i->at = n; events_.push_back(i->id); again(); } if (what == CBN_CLOSEUP || what == CBN_DROPDOWN) InvalidateRect(i->h, nullptr, FALSE); return; }
        if (what != BN_CLICKED && what != BN_DOUBLECLICKED) return;
        for (Item& k : items) if (k.type != Item::BUTTON && k.type != Item::EDIT && k.type != Item::COMBO) k.on = SendMessageW(k.h, BM_GETCHECK, 0, 0) == BST_CHECKED;
        events_.push_back(i->id); again();
    }
    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
        if (m == WM_NCCREATE) { Form* n = (Form*)((CREATESTRUCTW*)l)->lpCreateParams; n->h = w; SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)n); }
        Form* f = (Form*)GetWindowLongPtrW(w, GWLP_USERDATA); if (!f) return DefWindowProcW(w, m, a, l);
        const int K = app.K; const bool plain = f->kind_ & (PLAIN | WHOLE);
        auto over = [&](int x, int y) { const RECT c = f->crossBox(); const POINT p{ x / K, y / K }; return !plain && f->escape >= 0 && PtInRect(&c, p) != 0; };
        switch (m) {
            case WM_ERASEBKGND: return 1;
            case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(w, &p); f->render(); f->out(d, 0, 0, f->W, f->H, K, 0, 0); EndPaint(w, &p); return 0; }
            case WM_PRINTCLIENT: f->render(); f->out((HDC)a, 0, 0, f->W, f->H, K, 0, 0); return 0;
            case WM_NCHITTEST: { POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(w, &p); if (plain) return f->kind_ & WHOLE ? HTCLIENT : HTCAPTION; if (over(p.x, p.y)) return HTCLOSE; return p.y < 21 * K ? HTCAPTION : HTCLIENT; }
            case WM_NCLBUTTONDOWN: if (a == HTCLOSE) { SetActiveWindow(w); SetCapture(w); f->held_ = f->in_ = true; f->again(); return 0; } break;
            case WM_MOUSEMOVE: if (f->held_) { const bool in = over(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (in != f->in_) { f->in_ = in; f->again(); } } return 0;
            case WM_LBUTTONUP: if (f->held_) { const bool in = over(GET_X_LPARAM(l), GET_Y_LPARAM(l)); f->held_ = false; ReleaseCapture(); f->again(); if (in) PostMessageW(w, WM_SYSCOMMAND, SC_CLOSE, 0); } return 0;
            case WM_CAPTURECHANGED: if (f->held_) { f->held_ = false; f->again(); } return 0;
            case WM_CLOSE: if (f->escape >= 0 && IsWindowEnabled(w)) f->events_.push_back(f->escape); else if (app.forms.back() != f) PostMessageW(app.forms.back()->h, WM_CLOSE, 0, 0); return 0;
            case WM_ACTIVATEAPP:                             // over the taskbar while we are at work; Alt+Tab to another program, and it is a window like any other
                if (f->kind_ & WHOLE) SetWindowPos(w, a ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                break;
            case WM_ACTIVATE:
                f->active_ = LOWORD(a) != WA_INACTIVE; f->again(); for (Item& i : f->items) InvalidateRect(i.h, nullptr, FALSE);
                if (f->active_ && !HIWORD(a)) f->refocus();
                return 0;
            case WM_SETFOCUS: if (!f->items.empty()) f->refocus(); return 0;
            case DM_GETDEFID: for (Item& i : f->items) if (i.type == Item::BUTTON && i.def) return MAKELRESULT(i.id + 100, DC_HASDEFID); return 0;
            case WM_COMMAND: f->command(a, l); return 0;
            case WM_SETCURSOR: if (f->kind_ & BUSY && LOWORD(l) == HTCLIENT && (HWND)a == w) { SetCursor(LoadCursorW(nullptr, IDC_WAIT)); return TRUE; } break;
            case WM_MOUSEWHEEL: if (f->slide.h) f->scrollTo(f->slide.pos - GET_WHEEL_DELTA_WPARAM(a) * 3 / WHEEL_DELTA); return 0;
            case WM_MEASUREITEM: ((MEASUREITEMSTRUCT*)l)->itemHeight = 16 * K; return TRUE;
            case WM_DRAWITEM: {
                const DRAWITEMSTRUCT& d = *(DRAWITEMSTRUCT*)l; Item* i = f->of(d.hwndItem); if (!i || d.itemState & ODS_COMBOBOXEDIT || d.itemID >= i->list.size()) return TRUE;
                static Canvas c; const int cw = (d.rcItem.right - d.rcItem.left + K - 1) / K; if (c.W != cw) c.make(cw, 16); const bool on = d.itemState & ODS_SELECTED;
                c.fill(0, 0, cw, 16, on ? NAVY : WHITE); c.text(5, 1, i->list[d.itemID], on ? WHITE : BLACK); c.out(d.hDC, 0, 0, cw, 16, K, d.rcItem.left, d.rcItem.top); return TRUE;
            }
            default: break;
        }
        return DefWindowProcW(w, m, a, l);
    }
};

inline void App::start(HINSTANCE i, int w, int h, bool roomy) {   // roomy: leaves some of the screen around the window, where the screen has it
    inst = i; std::vector<wchar_t> b(16384); testing = GetEnvironmentVariableW(L"RUSTY98_SCRIPT", b.data(), (DWORD)b.size()) > 0; silent = GetEnvironmentVariableW(L"RUSTY98_SILENT", nullptr, 0) > 0;
    SetProcessDPIAware(); QueryPerformanceFrequency(&freq_); QueryPerformanceCounter(&last_);
    if (testing) {                                           // real windows all the same, on a desktop of their own that is never shown
        HDESK d = CreateDesktopW((L"rusty98_" + std::to_wstring(GetCurrentProcessId())).c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr); if (!d || !SetThreadDesktop(d)) ExitProcess(9);
        std::string s; for (const wchar_t* w = b.data(); *w; ++w) s += (char)*w;
        for (size_t p = 0; p < s.size();) { const size_t e = std::min(s.find(';', p), s.size()); const std::string l = s.substr(p, e - p); p = e + 1; const size_t x = l.find(' '), y = x == std::string::npos ? x : l.find(' ', x + 1); if (y != std::string::npos) script_.push_back({ std::atof(l.c_str()), l.substr(x + 1, y - x - 1), l.substr(y + 1) }); }
    }
    K = fit(w, h); if (roomy) K = std::max(K > 1 ? 2 : 1, std::min(K, fit(w, 460))); if (testing || silent) { wchar_t k[8]; if (GetEnvironmentVariableW(L"RUSTY98_K", k, 8)) K = std::max(1, _wtoi(k)); else if (testing) K = 1; }
}
inline void App::tick() {
    while (!script_.empty() && script_.front().t <= now) { const Step s = script_.front(); script_.pop_front(); run(s); }
    MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { HWND a = GetActiveWindow(); if (!a || !IsDialogMessageW(a, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    if (now - blink_ > .25) { blink_ = now; for (Form* f : forms) f->blinkCaret(); }
    if (testing) { now += 1.0 / 30; if (now > 900) throw Quit{}; return; }
    MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    LARGE_INTEGER t; QueryPerformanceCounter(&t); now += std::min(.2, (double)(t.QuadPart - last_.QuadPart) / (double)freq_.QuadPart); last_ = t;
}
// the tests: "press 5", "key ENTER", "text abc", "shot a.bmp"... all by messages, as from a hand
inline void App::run(const Step& s) {
    if (s.what == "quit") throw Quit{};
    if (forms.empty()) return;
    Form& f = *forms.back(); HWND to = GetFocus(); if (!to) to = f.h;
    if (s.what == "press") { if (HWND w = f.kidOf(std::atoi(s.arg.c_str()))) { PostMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 6)); PostMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(6, 6)); } }
    if (s.what == "key") { static const std::pair<const char*, int> k[] = { { "ENTER", VK_RETURN }, { "ESC", VK_ESCAPE }, { "TAB", VK_TAB }, { "UP", VK_UP }, { "DOWN", VK_DOWN }, { "SPACE", VK_SPACE }, { "END", VK_END }, { "LEFT", VK_LEFT } }; for (auto& i : k) if (s.arg == i.first) { PostMessageW(to, WM_KEYDOWN, (WPARAM)i.second, 1); PostMessageW(to, WM_KEYUP, (WPARAM)i.second, (LPARAM)0xC0000001); } }
    if (s.what == "drop") SendMessageW(f.kidOf(std::atoi(s.arg.c_str())), CB_SHOWDROPDOWN, TRUE, 0);
    if (s.what == "alt") PostMessageW(to, WM_SYSCHAR, (WPARAM)s.arg[0], 0x20000001);
    if (s.what == "text") for (const char c : s.arg) PostMessageW(to, WM_CHAR, (WPARAM)(unsigned char)c, 1);
    if (s.what == "clear") { SendMessageW(to, EM_SETSEL, 0, -1); PostMessageW(to, WM_CHAR, 8, 1); }
    if (s.what == "cross") { const POINT p = f.cross(); PostMessageW(f.h, WM_NCLBUTTONDOWN, HTCLOSE, 0); PostMessageW(f.h, WM_LBUTTONUP, 0, MAKELPARAM(p.x, p.y)); }
    if (s.what == "shot") {                                  // every window as it stands, one over the other
        RECT all{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &all, 0); Canvas c; c.make(all.right, all.bottom); c.fill(0, 0, c.W, c.H, RGB(0, 128, 128));
        for (Form* i : forms) if (IsWindowVisible(i->h)) { RECT r; GetWindowRect(i->h, &r); Canvas o; o.make(r.right - r.left, r.bottom - r.top); PrintWindow(i->h, o.dc, 0); BitBlt(c.dc, r.left, r.top, o.W, o.H, o.dc, 0, 0, SRCCOPY); }
        for (const Item& i : f.items) if (i.type == Item::COMBO) { COMBOBOXINFO q{}; q.cbSize = sizeof q; RECT r; if (!GetComboBoxInfo(i.h, &q) || !IsWindowVisible(q.hwndList)) continue; GetWindowRect(q.hwndList, &r); Canvas o; o.make(r.right - r.left, r.bottom - r.top); PrintWindow(q.hwndList, o.dc, 0); BitBlt(c.dc, r.left, r.top, o.W, o.H, o.dc, 0, 0, SRCCOPY); }
        GdiFlush(); BITMAPFILEHEADER h{}; BITMAPINFOHEADER b{}; b.biSize = sizeof b; b.biWidth = c.W; b.biHeight = -c.H; b.biPlanes = 1; b.biBitCount = 32; h.bfType = 0x4D42; h.bfOffBits = sizeof h + sizeof b; h.bfSize = h.bfOffBits + (DWORD)(c.W * c.H * 4);
        if (FILE* o = std::fopen(s.arg.c_str(), "wb")) { std::fwrite(&h, sizeof h, 1, o); std::fwrite(&b, sizeof b, 1, o); std::fwrite(c.px, 4, (size_t)c.W * c.H, o); std::fclose(o); }
    }
}

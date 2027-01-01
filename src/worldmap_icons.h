#pragma once
#include <SDL.h>
#include <cstdint>
#include <vector>
// The drawn signs of the round map: Rusty on her way (two steps; the West one in armour and cape, the Eastern one as in 1993) and a
// plaque for each round. One letter is one pixel. Order in the sheet: West 2 cels, East 2 cels, then the ten plaques.
namespace wmicon {
constexpr int RW = 18, RH = 24, PW = 11, SHEET_W = 128, SHEET_H = 64;
static const char* const kRusty = 
    "......kkkkkk......"
    "....kkhhhhhhkk...."
    "...khhhHHhhhhhk..."
    "...khhHhhhhhhhk..."
    "..khhHhhhhhkhhkk.."
    "..khhhhhhksskhk..."
    "..khhhhhksesesk..."
    "..khhhhhkssssSk..."
    "..khhhhhhksssk...."
    "..khhhkkkGSkk....."
    ".kchhkGWGbGGk....."
    ".kcCckGWWGGGgk...."
    "kCcrrkkGWGGkGk...."
    "kCcrRrkgGGgkgk...."
    "kCcrRrkbbybktk...."
    "kCcrRrkgGgGgkk...."
    "kCcrRrkppPppk....."
    "kCcrrrkpPppppk...."
    "kCccrrkppkkppk...."
    ".kCccrktTkkktTk..."
    "..kkkkktTk..ktTk.."
    "......ktTk..kktTk."
    ".....kttTTk.kttTTk"
    ".....kkkkkk.kkkkkk"
    "......kkkkkk......"
    "....kkhhhhhhkk...."
    "...khhhHHhhhhhk..."
    "...khhHhhhhhhhk..."
    "..khhHhhhhhkhhkk.."
    "..khhhhhhksskhk..."
    "..khhhhhksesesk..."
    "..khhhhhkssssSk..."
    "..khhhhhhksssk...."
    "..khhhkkkGSkk....."
    "..kchkGWGbGGk....."
    "..kCckGWWGGGk....."
    ".kCcrkGGWkGgk....."
    ".kCcrrkgGkGgk....."
    ".kCcrrkbbyktk....."
    ".kCcrRkgGgGkk....."
    ".kCcrRkppPpk......"
    ".kCcrRkpPppk......"
    ".kCccrrkpPpk......"
    "..kCccrktTtk......"
    "..kkkkkktTtk......"
    ".......ktTtk......"
    ".......kttTTk....."
    ".......kkkkkk....."
    "......kkkkkk......"
    "....kkhhhhhhkk...."
    "...khhhHHhhhhhk..."
    "...khhHhhhhhhhk..."
    "..khhHhhhhhkhhkk.."
    "..khhhhhhksskhk..."
    ".khhhhhhksesesk..."
    ".khHhhhhkssssSk..."
    ".khHhhhhhksssk...."
    ".khHhhkkkSSkk....."
    ".khhhkGWsGGGk....."
    ".khHhkGWGGGGsk...."
    "khhHhksGWGGksk...."
    "khHhhkskGGkkGk...."
    "khHhkkGkGGkkGk...."
    ".khhk.kGGGGkk....."
    ".khk..ksGGsk......"
    ".kk...kssksSk....."
    "......kGWkkGWk...."
    "......kGWk.kGWk..."
    "......kGk..kkGWk.."
    "......kGk...kGGk.."
    ".....kGGGk..kGGGk."
    ".....kkkkk..kkkkk."
    "......kkkkkk......"
    "....kkhhhhhhkk...."
    "...khhhHHhhhhhk..."
    "...khhHhhhhhhhk..."
    "..khhHhhhhhkhhkk.."
    "..khhhhhhksskhk..."
    ".khhhhhhksesesk..."
    ".khHhhhhkssssSk..."
    ".khHhhhhhksssk...."
    ".khHhhkkkSSkk....."
    ".khhhkGWsGGGk....."
    ".khHhkGWGGGGk....."
    ".khHhksGWGksk....."
    ".khHhkskGGksk....."
    ".khhkkGkGGkGk....."
    ".khhk.kGGGkk......"
    "..khk.ksGGsk......"
    "..kk..ksSssk......"
    "......kkGWGk......"
    ".......kGWGk......"
    ".......kGGGk......"
    ".......kGGGk......"
    ".......kGGGGk....."
    ".......kkkkkk.....";
static const char* const kPlaque = 
    "....1......"
    "...121....."
    "..12221...."
    ".1222221..."
    "122222221.."
    ".13333331.."
    ".13y33y31.."
    ".13333331.1"
    ".133kk331.1"
    ".133kk33111"
    "11111111111"
    "..........."
    "...11111..."
    "..1222221.."
    "..1233321.."
    "..1222221.."
    "..1233321.."
    "..1222221.."
    "..1222221.."
    "..1222221.."
    ".gg22222gg."
    "ggggggggggg"
    ".....1....."
    "....121...."
    "...12221..."
    "..1222221.."
    ".122yyy221."
    ".12yyryy21."
    ".122yyy221."
    ".122222221."
    ".1223k3221."
    ".122kkk221."
    "11111111111"
    "..1.....1.."
    "..1.....1.."
    ".121...121."
    ".121111121."
    ".1y12221y1."
    ".121yyy121."
    ".12yyryy21."
    ".12yrkry21."
    ".12yyryy21."
    ".121yyy121."
    "11111111111"
    "11111111111"
    "12212221221"
    "12.12.21.21"
    "1..1...1..1"
    "1......1..1"
    "1.........1"
    "1....r....1"
    "1...ryr...1"
    "1..1.r..1.1"
    "12112.12121"
    "11111111111"
    "..1111111.."
    ".122222221."
    ".12kkkkk21."
    "12kkkkkkk21"
    "12kkkkkkk21"
    "12bbkkkbb21"
    "12kkbbbkk21"
    "12bBkkkBb21"
    "12bbBBBbb21"
    "bbBbbbbBbbb"
    "BbbbBBBbbbB"
    ".....y....."
    ".y...y...y."
    "..y.....y.."
    "....rrr...."
    "...ryyyr..."
    ".y.ryyyr.y."
    "..ryyyyyr.."
    "11111111111"
    "r.rrrrrrr.r"
    "..r.rrr.r.."
    "....r.r...."
    ".....1....."
    "....121...."
    "...12221..."
    "..1222221.."
    "..1yyyyy1.."
    ".1yy.y.yy1."
    ".1yy.kkyy1."
    ".1yyyyyyy1."
    "..1yyyyy1.."
    "..1222221.."
    ".111111111."
    "1.1.111.1.1"
    "111.121.111"
    "12111111111"
    "12222222221"
    "1233222y311"
    "12222222221"
    "12222k22221"
    "1322kkk2231"
    "1222kkk2221"
    "1222kkk2221"
    "11111111111"
    ".....r....."
    "..1..rr..1."
    ".121.1..121"
    ".1211211121"
    "11212221211"
    "121222y2121"
    "12y222221y1"
    "12122k22121"
    "1212kkk2121"
    "1212kkk2121"
    "11111111111";
inline uint32_t rgb(int r, int g, int b) { return 0xFF000000u | (uint32_t)b << 16 | (uint32_t)g << 8 | (uint32_t)r; }

inline uint32_t rustyCol(char c, bool east) {
    switch (c) {
    case 'k': return rgb(14, 12, 24);
    case 'h': return east ? rgb(48, 140, 40) : rgb(41, 49, 82);
    case 'H': return east ? rgb(172, 220, 66) : rgb(107, 123, 172);
    case 's': return rgb(250, 224, 208);
    case 'S': return rgb(210, 156, 140);
    case 'e': return rgb(33, 41, 74);
    case 'g': return rgb(74, 82, 99);
    case 'G': return east ? rgb(49, 82, 181) : rgb(140, 148, 165);
    case 'W': return east ? rgb(132, 165, 239) : rgb(206, 206, 214);
    case 'b': return rgb(173, 24, 41);
    case 'y': return rgb(214, 173, 90);
    case 'c': return rgb(24, 24, 41);
    case 'C': return rgb(82, 82, 107);
    case 'r': return rgb(107, 16, 33);
    case 'R': return rgb(173, 24, 49);
    case 'p': return rgb(57, 41, 66);
    case 'P': return rgb(99, 82, 115);
    case 't': return rgb(82, 57, 41);
    case 'T': return rgb(132, 99, 74);
    }
    return 0;
}
inline uint32_t plaqueCol(char c) {
    switch (c) {
    case '1': return rgb(231, 222, 198);
    case '2': return rgb(148, 132, 140);
    case '3': return rgb(90, 74, 99);
    case 'k': return rgb(16, 8, 24);
    case 'y': return rgb(247, 206, 90);
    case 'r': return rgb(222, 57, 49);
    case 'b': return rgb(49, 90, 173);
    case 'B': return rgb(132, 181, 239);
    case 'g': return rgb(66, 107, 57);
    }
    return 0;
}
// where a cel lies in the sheet
inline SDL_Rect rusty(bool east, int step) { return SDL_Rect{ ((east ? 2 : 0) + (step & 1)) * (RW + 2), 0, RW, RH }; }
inline SDL_Rect plaque(int round) { return SDL_Rect{ (round % 8) * (PW + 2), 26 + (round / 8) * (PW + 2), PW, PW }; }

inline SDL_Texture* sheet(SDL_Renderer* r) {
    std::vector<uint32_t> px((size_t)SHEET_W * SHEET_H, 0);
    for (int i = 0; i < 4; ++i) {
        const SDL_Rect q = rusty(i > 1, i);
        for (int y = 0; y < RH; ++y) for (int x = 0; x < RW; ++x) px[(size_t)(q.y + y) * SHEET_W + q.x + x] = rustyCol(kRusty[(i * RH + y) * RW + x], i > 1);
    }
    for (int i = 0; i < 10; ++i) {
        const SDL_Rect q = plaque(i);
        for (int y = 0; y < PW; ++y) for (int x = 0; x < PW; ++x) px[(size_t)(q.y + y) * SHEET_W + q.x + x] = plaqueCol(kPlaque[(i * PW + y) * PW + x]);
    }
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, SHEET_W, SHEET_H);
    if (!t) return nullptr;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(t, nullptr, px.data(), SHEET_W * 4);
    return t;
}
}  // namespace wmicon

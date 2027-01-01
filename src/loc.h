#pragma once
#include <string>

enum class Lang { EN = 0, PL = 1, JA = 2 };      // Japanese goes through the English texts, see japanese.h
inline Lang nextLang(Lang l, int d = 1) { return (Lang)(((int)l + (d < 0 ? 2 : 1)) % 3); }

struct LocText {
    const char* en;
    const char* pl;
    const char* get(Lang l) const { return l == Lang::PL ? pl : en; }
};

namespace Loc {
inline constexpr LocText GAME_SUBTITLE_WEST = {
    "VAMPIRE HUNTER  -  1994 WESTERN EDITION",
    "ŁOWCZYNI WAMPIRÓW  -  EDYCJA ZACHODNIA 1994"
};
inline constexpr LocText GAME_SUBTITLE_ORIG = {
    "PC-9801 ORIGINAL EDITION  (C-LAB 1993)",
    "ORYGINAŁ PC-9801  (C-LAB 1993)"
};

inline constexpr LocText MENU_START = { "START STORY (INTRO + MAP + STAGE 1)", "START FABUŁY (INTRO + MAPA + ETAP 1)" };
inline constexpr LocText MENU_INTRO = { "QUICK STAGE 1 (SKIP INTRO)", "SZYBKI ETAP 1 (POMIŃ INTRO)" };
inline constexpr LocText MENU_MAP   = { "WORLD MAP", "MAPA ŚWIATA" };
inline constexpr LocText MENU_EDITION = { "EDITION", "EDYCJA" };
inline constexpr LocText MENU_AUDIO = { "MUSIC", "MUZYKA" };
inline constexpr LocText MENU_LANG = { "LANGUAGE", "JĘZYK" };
inline constexpr LocText MENU_SOUNDTEST = { "SOUND TEST", "TEST MUZYKI" };
inline constexpr LocText MENU_QUIT = { "QUIT", "WYJŚCIE" };

inline constexpr LocText VAL_WEST = { "90s WEST (CENSORED)", "ZACHÓD '94 (CENZURA)" };
inline constexpr LocText VAL_ORIG = { "PC-98 ORIGINAL", "PC-98 ORYGINAŁ" };
inline constexpr LocText VAL_CD = { "PS1 CD AUDIO (+FM)", "PS1 CD AUDIO (+FM)" };
inline constexpr LocText VAL_FM = { "PC-98 FM SYNTH", "SYNTEZA FM PC-98" };
inline constexpr LocText VAL_LANG = { "ENGLISH", "POLSKI" };
inline constexpr LocText VAL_ASPECT_43  = { "4:3", "4:3" };
inline constexpr LocText VAL_ASPECT_FILL = { "WIDE, FILLS SCREEN", "SZEROKI, CAŁY EKRAN" };

inline constexpr LocText CONTROLS_HINT = {
    "ARROWS:Move  B(A):Jump  A(S):Whip  Y(W):Throw  X(Q):Owl  L(Z):Dash  R(X):Run",
    "STRZAŁKI:Ruch  B(A):Skok  A(S):Bicz  Y(W):Rzut  X(Q):Sowa  L(Z):Unik  R(X):Bieg"
};
inline constexpr LocText HOTKEYS_HINT = {
    "F2:West/PC98  F3:EN/PL  F4:CD/FM  F5:4:3/16:9  F6:CRT  F7:FX  F8:Boss",
    "F2:Zachód/PC98  F3:PL/EN  F4:CD/FM  F5:4:3/16:9  F6:CRT  F7:FX  F8:Boss"
};

inline constexpr LocText HUD_PLAYER = { "PLAYER", "GRACZ" };
inline constexpr LocText HUD_ENEMY  = { "ENEMY",  "BOSS" };
inline constexpr LocText HUD_SCORE  = { "SCORE",  "WYNIK" };
inline constexpr LocText HUD_TIME   = { "TIME",   "CZAS" };
inline constexpr LocText HUD_STAGE  = { "STAGE 01", "ETAP 01" };

inline constexpr LocText STAGE1_NAME_WEST = {
    "ACT I: MOONLIT VILLAGE & CASTLE GATES",
    "AKT I: KSIĘŻYCOWA WIOSKA I BRAMY ZAMKU"
};
inline constexpr LocText STAGE1_NAME_ORIG = {
    "ROUND 1: ATTACKED VILLAGE",
    "RUNDA 1: ZAATAKOWANA WIOSKA"
};

inline constexpr LocText BOSS1_NAME = {
    "THUNDERCLAP",
    "PIORUNÓWKA"
};

inline constexpr LocText PAUSED = { "PAUSED", "PAUZA" };
inline constexpr LocText PAUSE_HINT = {
    "ENTER/ESC: Resume   R: Restart Stage   Q: Title Screen",
    "ENTER/ESC: Wznów   R: Restart Etapu   Q: Ekran Tytułowy"
};

inline constexpr LocText GAME_OVER = { "GAME OVER", "KONIEC GRY" };
inline constexpr LocText GAME_OVER_CONTINUE = { "Continue", "Kontynuuj" };
inline constexpr LocText GAME_OVER_TITLE = { "Title Screen", "Ekran Tytułowy" };

inline constexpr LocText STAGE_CLEAR = { "STAGE 01 CLEAR!", "ETAP 01 UKOŃCZONY!" };
inline constexpr LocText STAGE_CLEAR_SUB = {
    "A CAPTIVE GIRL HAS BEEN SET FREE!",
    "UWIĘZIONA DZIEWCZYNA UWOLNIONA!"
};
inline constexpr LocText PRESS_ENTER = { "PRESS ENTER TO CONTINUE", "NACIŚNIJ ENTER, ABY KONTYNUOWAĆ" };

// Authentic Intro Cutscene lines adapted from Rusty English 1.0.2 (VISUAL.COM) + Polish translation!
inline constexpr int INTRO_LINE_COUNT = 6;
inline constexpr LocText INTRO_SPEAKERS[INTRO_LINE_COUNT] = {
    { "VILLAGER", "WIEŚNIAK" },
    { "MAYOR SANTOS", "BURMISTRZ SANTOS" },
    { "RUSTEA SPRINCUL", "RUSTEA SPRINCUL" },
    { "MAYOR SANTOS", "BURMISTRZ SANTOS" },
    { "RUSTEA SPRINCUL", "RUSTEA SPRINCUL" },
    { "NARRATOR", "NARRATOR" }
};
inline constexpr LocText INTRO_LINES[INTRO_LINE_COUNT] = {
    {
        "We've finally been attacked, too... just like the other villages. So many lives lost... Those poor children!",
        "W końcu zaatakowano i naszą wioskę... tak jak inne. Tyle istnień straconych... Biedne dzieci!"
    },
    {
        "Gather round. The funerals are over. Return to your homes... Wait. Who are you, stranger?",
        "Zbierzcie się. Pogrzeby dobiegły końca. Wracajcie do domów... Chwila. Kim jesteś, nieznajoma?"
    },
    {
        "My name is Rustea Sprincul — people call me Rusty. Looks like the vampires struck here as well.",
        "Nazywam się Rustea Sprincul — mówią na mnie Rusty. Wygląda na to, że wampiry uderzyły i tutaj."
    },
    {
        "Yes! A horde of dark fiends descended in broad daylight and abducted the village maidens toward the castle!",
        "Tak! Horda mrocznych bestii spadła na nas w biały dzień i porwała młode dziewczęta w stronę zamku!"
    },
    {
        "Leave this to me, Mayor. With my Vampire Whip and my owl Sprincul, I'll hunt every last fiend down!",
        "Zostaw to mnie, Burmistrzu. Z moim Biczem Łowczyni i sową Sprincul wytropię każdą z tych bestii!"
    },
    {
        "Under the blood moon, Rusty steps through the iron gates of the haunted village toward Bloody Castle...",
        "Pod krwawym księżycem Rusty przekracza żelazne bramy nawiedzonej wioski, ruszając ku Krwawemu Zamkowi..."
    }
};

inline constexpr LocText FAN_DISC_TITLE = {
    "A FAN PROJECT",
    "PROJEKT FANOWSKI"
};
inline constexpr LocText FAN_DISC_BODY = {   // paragraphs split by \n; drawn centred
    "Rusty was made by C-Lab in 1993 for Japan's PC-9801 computers and was never released outside Japan.\n"
    "This unofficial fan project imagines a Western release a year later, in 1994: darker new art, a translation, controls for a console pad and the censorship typical of the era. Underneath, the original game is kept intact and can be played just as it was. The publisher Nightwick Software and the studio WestGate PC Works are invented for this story; no such companies released the game.\n"
    "Rusty, its characters, art and music belong to their rights holders. This free, non-commercial project is not affiliated with or endorsed by them — it was made out of respect for C-Lab's work.",
    "Rusty powstał w 1993 roku w studiu C-Lab na japońskie komputery PC-9801 i nigdy nie ukazał się poza Japonią.\n"
    "Ten nieoficjalny projekt fanowski wyobraża sobie zachodnie wydanie rok później, w 1994: nową, mroczniejszą oprawę, przekład, sterowanie pod konsolowy pad i cenzurę typową dla tamtych lat. Pod spodem gra oryginalna pozostaje nietknięta i można w nią zagrać tak jak dawniej. Wydawca Nightwick Software i studio WestGate PC Works są zmyślone na potrzeby tej historii, żadne takie firmy gry nie wydały.\n"
    "Rusty, jego postacie, grafika i muzyka należą do właścicieli praw. Ten darmowy, niekomercyjny projekt nie jest z nimi powiązany ani przez nich wspierany — powstał z szacunku dla pracy C-Lab."
};
inline constexpr LocText FAN_DISC_HINT = {
    "A / ENTER: Continue",
    "A / ENTER: Dalej"
};

inline constexpr LocText PROLOGUE_TITLE = {
    "YEAR 1893 - TRANSYLVANIAN BORDERLANDS",
    "ROK 1893 - POGRANICZE TRANSYLWANII"
};
inline constexpr LocText PROLOGUE_LINE = {
    "After centuries of slumber, Bloody Castle rises beneath the crimson moon. Dark hordes sweep across the villages, abducting innocent maidens into the night...",
    "Po wiekach uśpienia Krwawy Zamek budzi się w blasku szkarłatnego księżyca. Mroczne hordy spadają na okoliczne wioski, porywając młode dziewczęta w głąb nocy..."
};

inline constexpr LocText WORLDMAP_TITLE = {
    "WORLD MAP  -  ROUTE TO BLOODY CASTLE",
    "MAPA ŚWIATA  -  DROGA DO KRWAWEGO ZAMKU"
};
inline constexpr LocText WORLDMAP_STAGE1 = {
    "NEXT DESTINATION: STAGE 01 - MOONLIT VILLAGE",
    "NASTĘPNY CEL: ETAP 01 - KSIĘŻYCOWA WIOSKA"
};

inline constexpr LocText AUDIO_FALLBACK_NOTE = {
    "CD TRACK MISSING -> YM2608 OPNA FM FALLBACK",
    "BRAK ŚCIEŻKI CD -> EMULACJA YM2608 OPNA FM"
};
} // namespace Loc

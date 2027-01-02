// What the programs of Totsugeki! Mix play by themselves: the opening and the hall after the last fight, and behind them the pictures of
// the ending. guest.h runs the program, this draws it and turns the pages of its talk. The texts come from prog/TALK.tsv: the place of the
// text in its program and its page, the portrait, then who speaks and what, in English, Polish and the Japanese of 1994. The window is the engine's.
// Inside the class Game.
    Guest scene94_;
    SpriteBank showBanks_[4];
    std::string showSheets_[4], showArt_, showSaid_;
    SDL_Texture* showTiles_ = nullptr;
    float showAcc_ = 0.0f, showDark_ = 1.0f, showTextT_ = 0.0f, showChars_ = 0.0f, titleIdle_ = 0.0f;
    bool showFading_ = false, showLeaving_ = false, showEnds_ = false;
    int showPage_ = 0;
    struct ShowLine { std::string face, name[3], text[3]; };      // English, Polish, Japanese
    std::map<std::string, ShowLine> showTalk_;
    std::vector<std::string> showPlates_;    // pictures one after another, for the end
    size_t showPlate_ = 0;
    float showPlateT_ = 0.0f;
    void updateShow(float dt);
    void renderShow();
    void showKey(bool confirm, bool away);
    void showArtNow();
    const ShowLine* showLine() const;
    void leaveShow();
    void plateNext();
    // the plate of an area (TM 0x1893): ticks since it began, < 0: none
    float areaT_ = -1.0f;
    void addGuestDebug(MenuPage& pg);
    int guestScene_ = 0;
    // the words of the opening: single letters of a sheet, lines of them exchanged for ours
    static bool isLetter(const Guest::Piece& p) { return p.bank == 1 && p.frame >= 6 && p.frame <= 34; }
    void piecePlace(const Guest& who, const Guest::Piece& p, float a, float& x, float& y);
    void drawShowWords(float a, int vx, int vy);
    std::vector<std::pair<std::string, SDL_Texture*>> showWords_;
    SDL_Texture* plateArt_ = nullptr;
    std::string plateOf_;
    SDL_Texture* plate(const std::string& name);
    void renderAreaPlate(int vw);
    void renderWordPlate(const char* name, int vw, int line, int shade);      // AREA CLEAR!!, GAME OVER!!

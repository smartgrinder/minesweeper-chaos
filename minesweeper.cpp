// MinesweeperXP — native Win32 C++ rewrite of the C# MinesweeperXP project.
// Windows XP winmine look and behaviour: pixel-faithful procedurally drawn sprites,
// mines placed after the first click, chords, question marks, XP loss animation
// (every covered box, flag and mine is thrown off the board with physics),
// records in HKCU\Software\MinesweeperXP, custom field, fastest-times dialog.
//
// Build (MinGW):
//   g++.exe -std=c++17 -mwindows -DUNICODE -D_UNICODE -Os -s minesweeper.cpp
//           -o minesweeper.exe -lgdi32 -luser32 -ladvapi32

#include <windows.h>
#include <windowsx.h>
#include <cmath>
#include <deque>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

// ---------------------------------------------------------------- constants

static const int TILE = 16;
static const int DIGIT_W = 13;
static const int DIGIT_H = 23;
static const int FACE_SIZE = 26;

static const COLORREF CLR_SILVER    = RGB(192, 192, 192);
static const COLORREF CLR_WHITE     = RGB(255, 255, 255);
static const COLORREF CLR_SHADOW    = RGB(128, 128, 128);
static const COLORREF CLR_DARKSHADOW= RGB(64, 64, 64);
static const COLORREF CLR_RED       = RGB(255, 0, 0);
static const COLORREF CLR_DARKRED   = RGB(128, 0, 0);
static const COLORREF CLR_YELLOW    = RGB(255, 255, 0);
static const COLORREF CLR_BLACK     = RGB(0, 0, 0);
static const COLORREF CLR_BLUE_HI   = RGB(49, 106, 197);

static const COLORREF NUMBER_COLORS[9] = {
    CLR_SILVER,
    RGB(0, 0, 255),
    RGB(0, 128, 0),
    CLR_RED,
    RGB(0, 0, 128),
    RGB(128, 0, 0),
    RGB(0, 128, 128),
    RGB(0, 0, 0),
    RGB(128, 128, 128),
};

// ---------------------------------------------------------------- helpers

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static std::wstring fmt(const wchar_t* format, ...)
{
    va_list args;
    va_start(args, format);
    wchar_t buf[512];
    _vsnwprintf(buf, 511, format, args);
    va_end(args);
    buf[511] = 0;
    return buf;
}

struct Rng
{
    std::mt19937 engine;
    explicit Rng(unsigned seed = 0) : engine(seed ? seed : std::random_device{}()) {}
    float next() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(engine); }
};

// ---------------------------------------------------------------- pixel buffer

struct PixBuf
{
    int w = 0, h = 0;
    std::vector<COLORREF> px;

    PixBuf(int width, int height, COLORREF bg)
        : w(width), h(height), px((size_t)width * height, bg) {}

    void set(int x, int y, COLORREF c)
    {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        px[(size_t)y * w + x] = c;
    }
    void fill(int x, int y, int rw, int rh, COLORREF c)
    {
        for (int yy = y; yy < y + rh; yy++)
            for (int xx = x; xx < x + rw; xx++)
                set(xx, yy, c);
    }
};

static void stamp(PixBuf& b, const wchar_t* const* art, int rows, int ox, int oy,
                  const wchar_t* chars, const COLORREF* colors, int nPairs)
{
    for (int p = 0; p < nPairs; p++)
    {
        for (int y = 0; y < rows; y++)
        {
            const wchar_t* row = art[y];
            for (int x = 0; row[x] != 0; x++)
                if (row[x] == chars[p])
                    b.set(ox + x, oy + y, colors[p]);
        }
    }
}

// ---------------------------------------------------------------- sprite art tables
// Copied verbatim from the C# Sprites.cs (recreated patterns, no Microsoft bitmaps).

static const wchar_t* MINE_ART[] = {
    L"................",
    L"................",
    L"........K.......",
    L"........K.......",
    L"....K.KKKKK.K...",
    L".....KKKKKKK....",
    L"....KKWWKKKKK...",
    L"....KKWWKKKKK...",
    L"..KKKKKKKKKKKKK.",
    L"....KKKKKKKKK...",
    L"....KKKKKKKKK...",
    L".....KKKKKKK....",
    L"....K.KKKKK.K...",
    L"........K.......",
    L"........K.......",
    L"................",
};

static const wchar_t* FLAG_ART[] = {
    L"................",
    L"................",
    L"................",
    L".......RR.......",
    L".....RRRR.......",
    L"....RRRRR.......",
    L".....RRRR.......",
    L".......RR.......",
    L"........K.......",
    L"........K.......",
    L"......KKKK......",
    L"....KKKKKKKK....",
    L"....KKKKKKKK....",
    L"................",
    L"................",
    L"................",
};

static const wchar_t* QUESTION_ART[] = {
    L"................",
    L"................",
    L"................",
    L"......KKKK......",
    L".....KK..KK.....",
    L".....KK..KK.....",
    L".........KK.....",
    L"........KK......",
    L".......KK.......",
    L".......KK.......",
    L"................",
    L".......KK.......",
    L".......KK.......",
    L"................",
    L"................",
    L"................",
};

static const wchar_t* WRONGX_ART[] = {
    L"................",
    L"................",
    L"................",
    L"..RR.........RR.",
    L"...RR.......RR..",
    L"....RR.....RR...",
    L".....RR...RR....",
    L"......RR.RR.....",
    L".......RRR......",
    L".......RRR......",
    L"......RR.RR.....",
    L".....RR...RR....",
    L"....RR.....RR...",
    L"...RR.......RR..",
    L"..RR.........RR.",
    L"................",
};

static const wchar_t* MINUS_ART[] = {
    L"##d#d#d#d##",
    L"d##d#d#d##d",
    L"#d##d#d##d#",
    L"d#d#####d#d",
    L"#d#######d#",
    L"d#d#####d#d",
    L"#d#######d#",
    L"d#d#####d#d",
    L"#d#######d#",
    L"d#RRRRRRR#d",
    L"#RRRRRRRRR#",
    L"d#RRRRRRR#d",
    L"#d#######d#",
    L"d#d#####d#d",
    L"#d#######d#",
    L"d#d#####d#d",
    L"#d#######d#",
    L"d#d#####d#d",
    L"#d##d#d##d#",
    L"d##d#d#d##d",
    L"##d#d#d#d##",
};

static const wchar_t* DIGIT_ART0[] = {
    L"#RRRRRRRRR#", L"R#RRRRRRR#R", L"RR#RRRRR#RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#######RR", L"R##d#d#d##R",
    L"##d#d#d#d##", L"R##d#d#d##R", L"RR#######RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#RRRRR#RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART1[] = {
    L"##d#d#d#d##", L"d##d#d#d##R", L"#d##d#d##RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#######RR", L"d##d#d#d##R",
    L"##d#d#d#d##", L"d##d#d#d##R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d##d#d##RR", L"d##d#d#d##R",
    L"##d#d#d#d##",
};
static const wchar_t* DIGIT_ART2[] = {
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#RRRRR#RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#######RR", L"d#RRRRRRR#R",
    L"#RRRRRRRRR#", L"R#RRRRRRR#d", L"RR#######d#", L"RRR#####d#d", L"RRR######d#",
    L"RRR#####d#d", L"RRR######d#", L"RRR#####d#d", L"RR#RRRRR#d#", L"R#RRRRRRR#d",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART3[] = {
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#RRRRR#RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#######RR", L"d#RRRRRRR#R",
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#RRRRR#RR", L"d#RRRRRRR#R",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART4[] = {
    L"##d#d#d#d##", L"R##d#d#d##R", L"RR##d#d##RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#######RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d##d#d##RR", L"d##d#d#d##R",
    L"##d#d#d#d##",
};
static const wchar_t* DIGIT_ART5[] = {
    L"#RRRRRRRRR#", L"R#RRRRRRR#d", L"RR#RRRRR#d#", L"RRR#####d#d", L"RRR######d#",
    L"RRR#####d#d", L"RRR######d#", L"RRR#####d#d", L"RR#######d#", L"R#RRRRRRR#d",
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#RRRRR#RR", L"d#RRRRRRR#R",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART6[] = {
    L"#RRRRRRRRR#", L"R#RRRRRRR#d", L"RR#RRRRR#d#", L"RRR#####d#d", L"RRR######d#",
    L"RRR#####d#d", L"RRR######d#", L"RRR#####d#d", L"RR#######d#", L"R#RRRRRRR#d",
    L"#RRRRRRRRR#", L"R#RRRRRRR#R", L"RR#######RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#RRRRR#RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART7[] = {
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#RRRRR#RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#######RR", L"d##d#d#d##R",
    L"##d#d#d#d##", L"d##d#d#d##R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d##d#d##RR", L"d##d#d#d##R",
    L"##d#d#d#d##",
};
static const wchar_t* DIGIT_ART8[] = {
    L"#RRRRRRRRR#", L"R#RRRRRRR#R", L"RR#RRRRR#RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#######RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#", L"R#RRRRRRR#R", L"RR#######RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#RRRRR#RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#",
};
static const wchar_t* DIGIT_ART9[] = {
    L"#RRRRRRRRR#", L"R#RRRRRRR#R", L"RR#RRRRR#RR", L"RRR#####RRR", L"RRR#####RRR",
    L"RRR#####RRR", L"RRR#####RRR", L"RRR#####RRR", L"RR#######RR", L"R#RRRRRRR#R",
    L"#RRRRRRRRR#", L"d#RRRRRRR#R", L"#d#######RR", L"d#d#####RRR", L"#d######RRR",
    L"d#d#####RRR", L"#d######RRR", L"d#d#####RRR", L"#d#RRRRR#RR", L"d#RRRRRRR#R",
    L"#RRRRRRRRR#",
};

static const wchar_t* const DIGIT_ART_TABLE[10] = {
    0,0,0,0,0,0,0,0,0,0 // filled below (arrays converted)
};

static const wchar_t* NUMBER_ART1[] = {
    L"........XX......",
    L".......XXX......",
    L"......XXXX......",
    L".....XXXXX......",
    L".......XXX......",
    L".......XXX......",
    L".......XXX......",
    L".......XXX......",
    L".....XXXXXXX....",
    L".....XXXXXXX....",
};
static const wchar_t* NUMBER_ART2[] = {
    L"....XXXXXXXX....",
    L"...XXXXXXXXXX...",
    L"...XXX....XXX...",
    L"..........XXX...",
    L"........XXXX....",
    L"......XXXXX.....",
    L"....XXXXX.......",
    L"...XXXX.........",
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXXX...",
};
static const wchar_t* NUMBER_ART3[] = {
    L"...XXXXXXXXX....",
    L"...XXXXXXXXXX...",
    L"..........XXX...",
    L"..........XXX...",
    L"......XXXXXX....",
    L"......XXXXXX....",
    L"..........XXX...",
    L"..........XXX...",
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXX....",
};
static const wchar_t* NUMBER_ART4[] = {
    L".....XXX.XXX....",
    L".....XXX.XXX....",
    L"....XXX..XXX....",
    L"....XXX..XXX....",
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXXX...",
    L".........XXX....",
    L".........XXX....",
    L".........XXX....",
    L".........XXX....",
};
static const wchar_t* NUMBER_ART5[] = {
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXXX...",
    L"...XXX..........",
    L"...XXX..........",
    L"...XXXXXXXXX....",
    L"...XXXXXXXXXX...",
    L"..........XXX...",
    L"..........XXX...",
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXX....",
};
static const wchar_t* NUMBER_ART6[] = {
    L"....XXXXXXXX....",
    L"...XXXXXXXXX....",
    L"...XXX..........",
    L"...XXX..........",
    L"...XXXXXXXXX....",
    L"...XXXXXXXXXX...",
    L"...XXX....XXX...",
    L"...XXX....XXX...",
    L"...XXXXXXXXXX...",
    L"....XXXXXXXX....",
};
static const wchar_t* NUMBER_ART7[] = {
    L"...XXXXXXXXXX...",
    L"...XXXXXXXXXX...",
    L"..........XXX...",
    L"..........XXX...",
    L".........XXX....",
    L".........XXX....",
    L"........XXX.....",
    L"........XXX.....",
    L".......XXX......",
    L".......XXX......",
};
static const wchar_t* NUMBER_ART8[] = {
    L"....XXXXXXXX....",
    L"...XXXXXXXXXX...",
    L"...XXX....XXX...",
    L"...XXX....XXX...",
    L"....XXXXXXXX....",
    L"....XXXXXXXX....",
    L"...XXX....XXX...",
    L"...XXX....XXX...",
    L"...XXXXXXXXXX...",
    L"....XXXXXXXX....",
};

static const wchar_t* FACE_SMILE[] = {
    L"......#####......",
    L"....##YYYYY##....",
    L"...#YYYYYYYYY#...",
    L"..#YYYYYYYYYYY#..",
    L".#YYYYYYYYYYYYY#.",
    L".#YYY##YYY##YYY#.",
    L"#YYYY##YYY##YYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYY#YYYYYYY#YYY#",
    L".#YYY#YYYYY#YYY#.",
    L".#YYYY#####YYYY#.",
    L"..#YYYYYYYYYYY#..",
    L"...#YYYYYYYYY#...",
    L"....##YYYYY##....",
    L"......#####......",
};
static const wchar_t* FACE_DEAD[] = {
    L"......#####......",
    L"....##YYYYY##....",
    L"...#YYYYYYYYY#...",
    L"..#YYYYYYYYYYY#..",
    L".#YY#Y#YYY#Y#YY#.",
    L".#YYY#YYYYY#YYY#.",
    L"#YYY#Y#YYY#Y#YYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYY#####YYYYY#",
    L".#YYY#YYYYY#YYY#.",
    L".#YY#YYYYYYY#YY#.",
    L"..#YYYYYYYYYYY#..",
    L"...#YYYYYYYYY#...",
    L"....##YYYYY##....",
    L"......#####......",
};
static const wchar_t* FACE_COOL[] = {
    L"......#####......",
    L"....##YYYYY##....",
    L"...#YYYYYYYYY#...",
    L"..#YYYYYYYYYYY#..",
    L".#YYYYYYYYYYYYY#.",
    L".#YY#########YY#.",
    L"#YY#####Y#####YY#",
    L"#Y#Y####Y####Y#Y#",
    L"##YYo##YYY##oYY##",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L".#YYY#YYYYY#YYY#.",
    L".#YYYY#####YYYY#.",
    L"..#YYYYYYYYYYY#..",
    L"...#YYYYYYYYY#...",
    L"....##YYYYY##....",
    L"......#####......",
};
static const wchar_t* FACE_OOH[] = {
    L"......#####......",
    L"....##YYYYY##....",
    L"...#YYYYYYYYY#...",
    L"..#YYYYYYYYYYY#..",
    L".#YY###YYY###YY#.",
    L".#YY###YYY###YY#.",
    L"#YYY###YYY###YYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYYYYYYYYYYY#",
    L"#YYYYYY###YYYYYY#",
    L"#YYYYYY#Y#YYYYYY#",
    L".#YYYY#YYY#YYYY#.",
    L".#YYYYY#Y#YYYYY#.",
    L"..#YYYY###YYYY#..",
    L"...#YYYYYYYYY#...",
    L"....##YYYYY##....",
    L"......#####......",
};

// ---------------------------------------------------------------- sprites

enum FaceKind { FACE_SMILE_ = 0, FACE_SMILE_P, FACE_OOH_, FACE_OOH_P, FACE_DEAD_, FACE_DEAD_P, FACE_COOL_, FACE_COOL_P };

struct Sprites
{
    static const int COVERED = 0, COVERED_PRESSED = 1, REVEALED = 2, MINE = 3, EXPLODED = 4,
                     MISFLAGGED = 5, FLAG = 6, QUESTION = 7, QUESTION_PRESSED = 8;
    HBITMAP tile[9];
    HBITMAP ledMinus;
    HBITMAP ledDigit[10];
    HBITMAP number[9];
    HBITMAP face[8];
    HBITMAP blinkMine[2];    // mine art on red / yellow, for the detonation fuse blink
    HBITMAP blinkFlag[2];    // flag art on red / yellow
    HBITMAP mine16;   // 16x16 mine, used for the window icon

    static HBITMAP toBitmap(const PixBuf& b)
    {
        BITMAPV5HEADER bi{};
        bi.bV5Size = sizeof(bi);
        bi.bV5Width = b.w;
        bi.bV5Height = -b.h;
        bi.bV5Planes = 1;
        bi.bV5BitCount = 32;
        bi.bV5Compression = BI_BITFIELDS;
        bi.bV5RedMask   = 0x000000FF;  // COLORREF layout is 0x00BBGGRR
        bi.bV5GreenMask = 0x0000FF00;
        bi.bV5BlueMask  = 0x00FF0000;
        void* bits = nullptr;
        HDC screen = GetDC(NULL);
        HBITMAP hbmp = (HBITMAP)CreateDIBSection(screen, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);
        ReleaseDC(NULL, screen);
        if (!hbmp || !bits) return nullptr;
        memcpy(bits, b.px.data(), (size_t)b.w * b.h * sizeof(COLORREF));
        return hbmp;
    }

    static PixBuf paintCovered()
    {
        PixBuf b(TILE, TILE, CLR_SILVER);
        b.fill(0, 0, TILE, 1, CLR_WHITE);
        b.fill(0, 1, TILE - 1, 1, CLR_WHITE);
        b.fill(0, 0, 1, TILE - 1, CLR_WHITE);
        b.fill(0, 1, 1, TILE - 2, CLR_WHITE);
        b.fill(14, 1, 1, TILE - 2, CLR_SHADOW);
        b.fill(1, 14, TILE - 2, 1, CLR_SHADOW);
        b.fill(15, 1, 1, TILE - 1, CLR_DARKSHADOW);
        b.fill(1, 15, TILE - 1, 1, CLR_DARKSHADOW);
        b.fill(14, 0, 1, 1, CLR_SILVER);
        b.fill(0, 14, 1, 1, CLR_SILVER);
        b.fill(2, 2, 12, 12, CLR_SILVER);
        return b;
    }
    static PixBuf paintPressed()
    {
        PixBuf b(TILE, TILE, CLR_SILVER);
        b.fill(0, 0, TILE, 1, CLR_SHADOW);
        b.fill(0, 0, 1, TILE, CLR_SHADOW);
        return b;
    }
    static PixBuf paintFaceArt(const wchar_t* const* art, bool pressed)
    {
        PixBuf b(FACE_SIZE, FACE_SIZE, CLR_BLACK);
        b.fill(1, 1, FACE_SIZE - 2, FACE_SIZE - 2, CLR_SILVER);
        if (pressed)
        {
            b.fill(1, 1, FACE_SIZE - 2, 1, CLR_SHADOW);
            b.fill(1, 1, 1, FACE_SIZE - 2, CLR_SHADOW);
            b.fill(1, FACE_SIZE - 2, FACE_SIZE - 2, 1, CLR_WHITE);
            b.fill(FACE_SIZE - 2, 1, 1, FACE_SIZE - 2, CLR_WHITE);
        }
        else
        {
            b.fill(1, 1, FACE_SIZE - 2, 1, CLR_WHITE);
            b.fill(1, 1, 1, FACE_SIZE - 2, CLR_WHITE);
            b.fill(1, FACE_SIZE - 2, FACE_SIZE - 2, 1, CLR_SHADOW);
            b.fill(FACE_SIZE - 2, 1, 1, FACE_SIZE - 2, CLR_SHADOW);
        }
        int o = pressed ? 5 : 4;
        COLORREF pal[] = { CLR_BLACK, CLR_YELLOW, CLR_SILVER };
        stamp(b, art, 17, o, o, L"#Yo", pal, 3);
        return b;
    }

    void init()
    {
        PixBuf covered = paintCovered();
        PixBuf pressed = paintPressed();
        tile[COVERED]         = toBitmap(covered);
        tile[COVERED_PRESSED] = toBitmap(pressed);
        tile[REVEALED]        = toBitmap(pressed);

        PixBuf mine(pressed);
        { COLORREF pal[] = { CLR_BLACK, CLR_WHITE }; stamp(mine, MINE_ART, 16, 0, 0, L"KW", pal, 2); }
        tile[MINE] = toBitmap(mine);
        mine16 = tile[MINE];

        PixBuf exploded(TILE, TILE, CLR_RED);
        { COLORREF pal[] = { CLR_BLACK, CLR_WHITE }; stamp(exploded, MINE_ART, 16, 0, 0, L"KW", pal, 2); }
        tile[EXPLODED] = toBitmap(exploded);

        PixBuf misflagged(pressed);
        { COLORREF pal[] = { CLR_BLACK, CLR_WHITE }; stamp(misflagged, MINE_ART, 16, 0, 0, L"KW", pal, 2); }
        { COLORREF pal[] = { CLR_RED }; stamp(misflagged, WRONGX_ART, 16, 0, 0, L"R", pal, 1); }
        tile[MISFLAGGED] = toBitmap(misflagged);

        PixBuf flag(covered);
        { COLORREF pal[] = { CLR_BLACK, CLR_RED }; stamp(flag, FLAG_ART, 16, 0, 0, L"KR", pal, 2); }
        tile[FLAG] = toBitmap(flag);

        PixBuf question(covered);
        { COLORREF pal[] = { CLR_BLACK }; stamp(question, QUESTION_ART, 16, 0, 0, L"K", pal, 1); }
        tile[QUESTION] = toBitmap(question);

        PixBuf questionPressed(pressed);
        { COLORREF pal[] = { CLR_BLACK }; stamp(questionPressed, QUESTION_ART, 16, 0, 0, L"K", pal, 1); }
        tile[QUESTION_PRESSED] = toBitmap(questionPressed);

        PixBuf minus(DIGIT_W, DIGIT_H, CLR_BLACK);
        { COLORREF pal[] = { CLR_RED, CLR_DARKRED }; stamp(minus, MINUS_ART, 21, 1, 1, L"Rd", pal, 2); }
        ledMinus = toBitmap(minus);

        const wchar_t* const* digitArts[10] = { DIGIT_ART0, DIGIT_ART1, DIGIT_ART2, DIGIT_ART3, DIGIT_ART4,
                                                DIGIT_ART5, DIGIT_ART6, DIGIT_ART7, DIGIT_ART8, DIGIT_ART9 };
        for (int d = 0; d < 10; d++)
        {
            PixBuf digit(DIGIT_W, DIGIT_H, CLR_BLACK);
            COLORREF pal[] = { CLR_RED, CLR_DARKRED };
            stamp(digit, digitArts[d], 21, 1, 1, L"Rd", pal, 2);
            ledDigit[d] = toBitmap(digit);
        }

        const wchar_t* const* numberArts[9] = { nullptr, NUMBER_ART1, NUMBER_ART2, NUMBER_ART3, NUMBER_ART4,
                                                NUMBER_ART5, NUMBER_ART6, NUMBER_ART7, NUMBER_ART8 };
        for (int n = 1; n <= 8; n++)
        {
            PixBuf num(pressed);
            COLORREF pal[] = { NUMBER_COLORS[n] };
            stamp(num, numberArts[n], 10, 0, 3, L"X", pal, 1);
            number[n] = toBitmap(num);
        }

        const wchar_t* const* faceArts[4] = { FACE_SMILE, FACE_OOH, FACE_DEAD, FACE_COOL };
        for (int k = 0; k < 4; k++)
        {
            face[k * 2]     = toBitmap(paintFaceArt(faceArts[k], false));
            face[k * 2 + 1] = toBitmap(paintFaceArt(faceArts[k], true));
        }

        // blink tiles for mines waiting to detonate (alternating red/yellow fuse)
        COLORREF blinkColors[2] = { CLR_RED, CLR_YELLOW };
        for (int ph = 0; ph < 2; ph++)
        {
            PixBuf m(TILE, TILE, blinkColors[ph]);
            { COLORREF pal[] = { CLR_BLACK, CLR_WHITE }; stamp(m, MINE_ART, 16, 0, 0, L"KW", pal, 2); }
            blinkMine[ph] = toBitmap(m);
            PixBuf f(TILE, TILE, blinkColors[ph]);
            { COLORREF pal[] = { CLR_BLACK, CLR_RED }; stamp(f, FLAG_ART, 16, 0, 0, L"KR", pal, 2); }
            blinkFlag[ph] = toBitmap(f);
        }
    }
};

static Sprites g_sprites;

static void blit(HDC hdc, HBITMAP bmp, int w, int h, int x, int y)
{
    HDC mem = CreateCompatibleDC(hdc);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(hdc, x, y, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteDC(mem);
}

// ---------------------------------------------------------------- board rules

enum CellState { CS_COVERED, CS_FLAGGED, CS_QUESTION, CS_REVEALED };
enum GameStatus { GS_NOT_STARTED, GS_PLAYING, GS_WON, GS_LOST };

struct Cell
{
    bool isMine = false;
    int adjacentMines = 0;
    CellState state = CS_COVERED;
    bool exploded = false;   // crater of a mine that detonated (painted red)
    bool released = false;   // turned into a chaos piece by an explosion
};

struct Piece
{
    int row = 0, col = 0;
    int kind = 0;
    int number = 0;          // adjacent-mine count for PK_NUMBER
    float x = 0, y = 0;
    float vx = 0, vy = 0;
    float angle = 0, angularVelocity = 0;
};

enum PieceKind { PK_BOX = 0, PK_FLAG = 1, PK_MINE = 2, PK_MISFLAGGED = 3, PK_NUMBER = 4 };

struct Board
{
    int width = 0, height = 0, mines = 0;
    GameStatus status = GS_NOT_STARTED;
    bool marks = true;
    std::vector<Cell> cells;
    Rng rng;
    int totalSafeCells = 0;
    int revealedSafe = 0;
    int elapsedSeconds = 0;

    Board(int w, int h, int m, bool marksOpt)
        : width(w), height(h), mines(m), marks(marksOpt), rng(), cells((size_t)w * h)
    {
        totalSafeCells = w * h - m;
    }

    Cell& at(int col, int row) { return cells[(size_t)row * width + col]; }
    const Cell& at(int col, int row) const { return cells[(size_t)row * width + col]; }
    bool inBounds(int col, int row) const { return col >= 0 && col < width && row >= 0 && row < height; }

    int flagsPlaced() const
    {
        int count = 0;
        for (const Cell& c : cells) if (c.state == CS_FLAGGED) count++;
        return count;
    }
    int minesRemaining() const { return mines - flagsPlaced(); }

    void setMarks(bool value)
    {
        if (marks == value) return;
        marks = value;
        if (!marks)
            for (Cell& c : cells)
                if (c.state == CS_QUESTION) c.state = CS_COVERED;
    }

    void neighbours(int col, int row, Cell* out[8], int& count) const
    {
        count = 0;
        for (int dr = -1; dr <= 1; dr++)
            for (int dc = -1; dc <= 1; dc++)
            {
                if (dr == 0 && dc == 0) continue;
                int r = row + dr, c = col + dc;
                if (r >= 0 && r < height && c >= 0 && c < width)
                    out[count++] = const_cast<Cell*>(&at(c, r));
            }
    }

    void reveal(int col, int row)
    {
        if (!inBounds(col, row) || status == GS_WON || status == GS_LOST) return;
        Cell& cell = at(col, row);
        if (cell.state != CS_COVERED) return;

        if (status == GS_NOT_STARTED)
        {
            placeMines(col, row);
            status = GS_PLAYING;
        }

        if (cell.isMine)
        {
            cell.exploded = true;
            status = GS_LOST;
        }
        else
        {
            floodReveal(cell);
            checkWin();
        }
    }

    bool toggleMark(int col, int row)
    {
        if (!inBounds(col, row) || status == GS_WON || status == GS_LOST) return false;
        Cell& cell = at(col, row);
        switch (cell.state)
        {
            case CS_COVERED:  cell.state = CS_FLAGGED; break;
            case CS_FLAGGED:  cell.state = marks ? CS_QUESTION : CS_COVERED; break;
            case CS_QUESTION: cell.state = CS_COVERED; break;
            default: return false;
        }
        return true;
    }

    bool chord(int col, int row)
    {
        if (!inBounds(col, row) || status == GS_WON || status == GS_LOST) return false;
        Cell& cell = at(col, row);
        if (cell.state != CS_REVEALED || cell.adjacentMines == 0) return false;

        Cell* nb[8]; int count = 0;
        neighbours(col, row, nb, count);
        int flagged = 0;
        for (int i = 0; i < count; i++)
            if (nb[i]->state == CS_FLAGGED) flagged++;
        if (flagged != cell.adjacentMines) return false;

        Cell* exploded = nullptr;
        bool revealedAny = false;
        for (int i = 0; i < count; i++)
        {
            Cell& n = *nb[i];
            if (n.state != CS_COVERED) continue;
            if (n.isMine) { if (!exploded) exploded = &n; continue; }
            floodReveal(n);
            revealedAny = true;
        }

        if (exploded)
        {
            exploded->exploded = true;
            status = GS_LOST;
        }
        else
            checkWin();
        return exploded != nullptr || revealedAny;
    }

    void tick()
    {
        if (status == GS_PLAYING && elapsedSeconds < 999) elapsedSeconds++;
    }

    void placeMines(int safeCol, int safeRow)
    {
        int total = width * height;
        Cell* nb[8]; int nbCount = 0;
        neighbours(safeCol, safeRow, nb, nbCount);
        int zoneSize = 1 + nbCount;
        bool avoidZone = mines <= total - zoneSize;
        bool avoidClick = mines <= total - 1;

        std::vector<Cell*> candidates;
        candidates.reserve(total);
        for (int row = 0; row < height; row++)
            for (int col = 0; col < width; col++)
            {
                if (avoidZone && std::abs(row - safeRow) <= 1 && std::abs(col - safeCol) <= 1) continue;
                if (!avoidZone && avoidClick && row == safeRow && col == safeCol) continue;
                candidates.push_back(&at(col, row));
            }

        for (int i = (int)candidates.size() - 1; i > 0; i--)
        {
            int j = (int)(rng.next() * (i + 1)) % (i + 1);
            std::swap(candidates[i], candidates[j]);
        }
        for (int i = 0; i < mines; i++) candidates[(size_t)i]->isMine = true;

        for (int row = 0; row < height; row++)
            for (int col = 0; col < width; col++)
            {
                Cell& c = at(col, row);
                Cell* nbs[8]; int n = 0;
                neighbours(col, row, nbs, n);
                int m = 0;
                for (int k = 0; k < n; k++) if (nbs[k]->isMine) m++;
                c.adjacentMines = m;
            }
    }

    void floodReveal(Cell& start)
    {
        std::vector<Cell*> pending;
        pending.push_back(&start);
        while (!pending.empty())
        {
            Cell* cell = pending.back();
            pending.pop_back();
            if (cell->isMine || cell->state != CS_COVERED) continue;
            cell->state = CS_REVEALED;
            revealedSafe++;
            if (cell->adjacentMines != 0) continue;
            int idx = (int)(cell - cells.data());
            int row = idx / width, col = idx % width;
            Cell* nbs[8]; int n = 0;
            neighbours(col, row, nbs, n);
            for (int k = 0; k < n; k++)
                if (!nbs[k]->isMine && nbs[k]->state == CS_COVERED)
                    pending.push_back(nbs[k]);
        }
    }

    void checkWin()
    {
        if (status != GS_PLAYING || revealedSafe < totalSafeCells) return;
        status = GS_WON;
        for (Cell& c : cells)
            if (c.isMine) c.state = CS_FLAGGED;
    }
};

// ---------------------------------------------------------------- chaos physics
// Explosion chain: the mine the player hit blasts a crater of 4 tiles, throwing
// every cell, number, flag and box inside the radius into the air. Mines caught
// in a blast (flagged or not) detonate in turn after a short, visible delay.
// When several mines are caught at once, one random one detonates next and the
// rest are appended to the back of the queue. Once the chain has burnt out,
// a click blasts a smaller crater of 2 tiles, scattering the fallen pieces.

struct ChaosSimulation
{
    Board* board;
    float ox, oy;                    // board origin in window coordinates
    float minX, maxX, minY, maxY;
    std::vector<Piece> pieces;
    std::vector<bool> asleep;
    std::vector<float> awakeTime;
    std::vector<float> restitution;
    std::vector<float> floorY;       // per-piece rest height, fakes a heap
    std::deque<int> queue;           // board cell indices of mines pending detonation
    float fuse = 0;                  // seconds until the next queued detonation
    float timeSeconds = 0;           // simulation clock (drives blinking)
    int explosionCount = 0;          // bumped by every blast (drives the face animation)
    struct Flash { float cx, cy, R, age; };  // momentary blast-radius flashes
    std::vector<Flash> flashes;
    Rng rng;

    ChaosSimulation(Board& b, float originX, float originY, float w, float h, unsigned seed)
        : board(&b), ox(originX), oy(originY), rng(seed)
    {
        minX = 8; maxX = std::fmax(minX, w - 8);
        minY = 8; maxY = std::fmax(minY, h - 8);
    }

    bool queueEmpty() const { return queue.empty(); }
    bool allAsleep() const
    {
        for (bool s : asleep) if (!s) return false;
        return true;
    }
    bool busy() const { return !queue.empty() || !allAsleep(); }
    bool isQueued(int col, int row) const
    {
        int idx = row * board->width + col;
        for (int q : queue) if (q == idx) return true;
        return false;
    }
    bool blinkRed() const { return std::fmod(timeSeconds, 0.2f) < 0.1f; }

    // The mine the player hit: crater right away, mines caught by the blast queued.
    void startChain(int col, int row)
    {
        explodeAt(col, row, 4);
        fuse = 0.6f + rng.next() * 0.5f;
    }

    // Post-chain click: a smaller blast; mines no longer exist at this point.
    void clickExplode(int col, int row)
    {
        explodeAt(col, row, 2);
    }

    void explodeAt(int col, int row, float radiusTiles)
    {
        float R = radiusTiles * TILE;
        float cx = ox + (col + 0.5f) * TILE;
        float cy = oy + (row + 0.5f) * TILE;
        explosionCount++;
        flashes.push_back(Flash{ cx, cy, R, 0 });

        // release board cells inside the radius
        std::vector<int> caughtMines;
        for (int r2 = 0; r2 < board->height; r2++)
            for (int c2 = 0; c2 < board->width; c2++)
            {
                Cell& c = board->at(c2, r2);
                float px = ox + (c2 + 0.5f) * TILE;
                float py = oy + (r2 + 0.5f) * TILE;
                float dx = px - cx, dy = py - cy;
                if (dx * dx + dy * dy > R * R) continue;
                if (c.exploded || c.released) continue;
                if (c.isMine) { caughtMines.push_back(r2 * board->width + c2); continue; }
                releaseCell(c2, r2, cx, cy, R);
            }

        // scatter pieces that were already flying or resting inside the radius
        for (size_t i = 0; i < pieces.size(); i++)
        {
            Piece& p = pieces[i];
            float dx = p.x + 8 - cx, dy = p.y + 8 - cy;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d > R) continue;
            float nx = d > 1 ? dx / d : 0, ny = d > 1 ? dy / d : -1;
            float s = (140 + rng.next() * 220) * (1 - 0.6f * d / R);
            p.vx += nx * s;
            p.vy += ny * s - (80 + rng.next() * 160);
            p.angularVelocity += (rng.next() * 2 - 1) * 12;
            asleep[i] = false;
            awakeTime[i] = 0;
        }

        // mines caught by the blast: one random detonates next, the rest join the queue
        if (!caughtMines.empty())
        {
            for (int i = (int)caughtMines.size() - 1; i > 0; i--)
            {
                int j = (int)(rng.next() * (i + 1)) % (i + 1);
                std::swap(caughtMines[i], caughtMines[j]);
            }
            queue.push_front(caughtMines[0]);
            for (size_t k = 1; k < caughtMines.size(); k++)
                queue.push_back(caughtMines[k]);
            fuse = 0.45f + rng.next() * 0.45f;
        }
    }

    // turn one board cell into a flying piece, impulse directed away from the blast
    void releaseCell(int c2, int r2, float cx, float cy, float R)
    {
        Cell& c = board->at(c2, r2);
        c.released = true;
        Piece p;
        p.row = r2; p.col = c2;
        p.kind = c.state == CS_REVEALED ? PK_NUMBER
               : c.state == CS_FLAGGED ? PK_FLAG : PK_BOX;
        p.number = c.adjacentMines;
        p.x = ox + c2 * TILE;
        p.y = oy + r2 * TILE;
        float dx = p.x + 8 - cx, dy = p.y + 8 - cy;
        float d = std::sqrt(dx * dx + dy * dy);
        float nx = d > 1 ? dx / d : 0, ny = d > 1 ? dy / d : -1;
        float s = (160 + rng.next() * 260) * (1 - 0.6f * d / R);
        p.vx = nx * s;
        p.vy = ny * s - (120 + rng.next() * 220); // blasts throw things upward
        p.angularVelocity = (rng.next() * 2 - 1) * 12;
        pieces.push_back(p);
        asleep.push_back(false);
        awakeTime.push_back(0);
        restitution.push_back(0.55f + rng.next() * 0.25f);
        floorY.push_back(std::fmax(minY, maxY - rng.next() * 2.5f * TILE));
    }

    // detonate the next queued mine: whatever sits on it flies off, it leaves a
    // crater, and its own blast releases cells and queues more mines
    void detonateNext()
    {
        int idx = queue.front();
        queue.pop_front();
        int c2 = idx % board->width, r2 = idx / board->width;
        Cell& c = board->at(c2, r2);
        float px = ox + (c2 + 0.5f) * TILE;
        float py = oy + (r2 + 0.5f) * TILE;
        if (c.state != CS_REVEALED)
            releaseCell(c2, r2, px, py, 0); // the flag (or box cover) flies off the mine
        c.released = true; // no permanent crater: only the player's mine stays red
        explodeAt(c2, r2, 4);
    }

    void step(float dtSeconds)
    {
        if (!std::isfinite(dtSeconds) || dtSeconds <= 0) return;
        float dt = dtSeconds < 0.05f ? dtSeconds : 0.05f;
        timeSeconds += dt;

        if (!queue.empty())
        {
            fuse -= dt;
            if (fuse <= 0) detonateNext();
        }

        for (size_t i = flashes.size(); i > 0; i--)
        {
            flashes[i - 1].age += dt;
            if (flashes[i - 1].age > 0.4f) flashes.erase(flashes.begin() + (i - 1));
        }

        for (size_t i = 0; i < pieces.size(); i++)
        {
            if (asleep[i]) continue;
            stepPiece((int)i, pieces[i], dt);
        }
    }

    void stepPiece(int i, Piece& p, float dt)
    {
        awakeTime[i] += dt;
        p.vy += 650 * dt;

        float drag = std::fmax(0.0f, 1 - 0.3f * dt);
        p.vx *= drag;
        p.vy *= drag;
        p.angularVelocity *= std::fmax(0.0f, 1 - 0.5f * dt);

        float speedSq = p.vx * p.vx + p.vy * p.vy;
        if (speedSq > 900.0f * 900.0f)
        {
            float scale = 900 / std::sqrt(speedSq);
            p.vx *= scale; p.vy *= scale;
        }
        p.angularVelocity = clampf(p.angularVelocity, -25, 25);

        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.angle += p.angularVelocity * dt;

        float floorKill = 130; // a floor bounce slower than this ends in rest
        float cx = p.x + 8;
        float cy = p.y + 8;

        if (cx <= minX)
        {
            cx = minX;
            if (p.vx < 0)
            {
                float bounced = reflect(p.vx, restitution[i]);
                if (bounced != 0) p.angularVelocity += spinKick();
                p.vx = bounced;
            }
        }
        else if (cx >= maxX)
        {
            cx = maxX;
            if (p.vx > 0)
            {
                float bounced = reflect(p.vx, restitution[i]);
                if (bounced != 0) p.angularVelocity += spinKick();
                p.vx = bounced;
            }
        }

        bool onFloor = false;
        if (cy <= minY)
        {
            cy = minY;
            if (p.vy < 0)
            {
                float bounced = reflect(p.vy, restitution[i]);
                if (bounced != 0) p.angularVelocity += spinKick();
                p.vy = bounced;
            }
        }
        else if (cy >= floorY[i])
        {
            cy = floorY[i];
            onFloor = true;
            if (p.vy > 0)
            {
                float bounced = reflect(p.vy, restitution[i], floorKill);
                if (bounced == 0) { p.angularVelocity = 0; p.vx = 0; }
                else p.angularVelocity += spinKick();
                p.vy = bounced;
            }
        }

        if (onFloor)
        {
            p.vx *= std::fmax(0.0f, 1 - 1.2f * dt);
            p.angularVelocity *= std::fmax(0.0f, 1 - 5.0f * dt);
        }

        p.x = clampf(cx, minX, maxX) - 8;
        p.y = clampf(cy, minY, maxY) - 8;

        float speed = std::sqrt(p.vx * p.vx + p.vy * p.vy);
        bool slow = speed < 30 && std::fabs(p.angularVelocity) < 1;
        bool grounded = cy >= floorY[i] - 0.5f;
        if (grounded && slow)
        {
            settle(p);
            asleep[i] = true;
        }
        else if (awakeTime[i] >= 8.0f)
        {
            p.y = floorY[i] - 8;
            settle(p);
            asleep[i] = true;
        }
    }

    float spinKick() { return (rng.next() * 2 - 1) * 3; }

    static float reflect(float incoming, float restitution, float kill = 0)
    {
        float bounced = -incoming * restitution;
        return (bounced < 0 ? -bounced : bounced) < kill ? 0 : bounced;
    }
    static void settle(Piece& p)
    {
        p.vx = 0; p.vy = 0; p.angularVelocity = 0;
        float quarter = 3.14159265f * 0.5f;
        p.angle = std::round(p.angle / quarter) * quarter;
    }
};

// ---------------------------------------------------------------- XP layout

struct XpLayout
{
    static const int BORDER = 3;
    static const int PANEL_HEIGHT = 43;
    static const int PANEL_GAP = 3;
    static const int BOARD_BORDER = 3;
    static const int SMILEY_TOP = 5;
    static const int COUNTER_TOP = 4;
    static const int MENU_HEIGHT = 24;

    static int top() { return MENU_HEIGHT; }

    static SIZE clientSize(int cols, int rows)
    {
        SIZE s;
        s.cx = cols * TILE + 2 * BORDER + 2 * BOARD_BORDER;
        s.cy = rows * TILE + top() + BORDER + PANEL_HEIGHT + PANEL_GAP + BOARD_BORDER + BORDER;
        return s;
    }
    static RECT panelRect(SIZE client)
    {
        return { BORDER, top() + BORDER, client.cx - BORDER, top() + BORDER + PANEL_HEIGHT };
    }
    static RECT smileyRect(SIZE client)
    {
        int x = client.cx / 2 - FACE_SIZE / 2;
        int y = top() + BORDER + BOARD_BORDER + SMILEY_TOP;
        return { x, y, x + FACE_SIZE, y + FACE_SIZE };
    }
    static RECT counterRect(bool right, SIZE client)
    {
        int width = 3 * DIGIT_W + 4;
        int x = right ? client.cx - BORDER - 10 - width : BORDER + 10;
        int y = top() + BORDER + BOARD_BORDER + COUNTER_TOP;
        return { x, y, x + width, y + DIGIT_H + 4 };
    }
    static RECT boardRect(SIZE client, int cols, int rows)
    {
        int x = 2 * BORDER, y = top() + BORDER + PANEL_HEIGHT + PANEL_GAP + BOARD_BORDER;
        return { x, y, x + cols * TILE, y + rows * TILE };
    }
    static RECT ledRect(RECT counter)
    {
        return { counter.left + 2, counter.top + 2, counter.left + 2 + 3 * DIGIT_W, counter.top + 2 + DIGIT_H };
    }
    static bool contains(const RECT& r, int x, int y)
    {
        return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
    }
};

// ---------------------------------------------------------------- painting

static void fillRect(HDC hdc, int x, int y, int w, int h, COLORREF c)
{
    RECT r = { x, y, x + w, y + h };
    HBRUSH brush = CreateSolidBrush(c);
    FillRect(hdc, &r, brush);
    DeleteObject(brush);
}
static void fillRectR(HDC hdc, const RECT& r, COLORREF c) { fillRect(hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, c); }

static void drawBevel(HDC hdc, RECT r, int width, bool raised)
{
    for (int i = 0; i < width; i++)
    {
        bool lit = (i == 0) == raised;
        COLORREF c = lit ? CLR_WHITE : CLR_SHADOW;
        COLORREF dark = lit ? CLR_SHADOW : CLR_WHITE;
        int left = r.left + i, top = r.top + i;
        int right = r.right - i - 1, bottom = r.bottom - i - 1;
        if (right < left || bottom < top) break;
        fillRect(hdc, left, top, right - left + 1, 1, c);
        fillRect(hdc, left, top, 1, bottom - top + 1, c);
        fillRect(hdc, left, bottom, right - left + 1, 1, dark);
        fillRect(hdc, right, top, 1, bottom - top + 1, dark);
    }
}

static void paintCounter(HDC hdc, RECT counter, int value)
{
    fillRectR(hdc, counter, CLR_BLACK);
    drawBevel(hdc, counter, 2, false);
    value = clampi(value, -99, 999);
    wchar_t text[8];
    if (value < 0) _snwprintf(text, 7, L"-%02d", -value);
    else _snwprintf(text, 7, L"%03d", value);
    RECT led = XpLayout::ledRect(counter);
    fillRectR(hdc, led, CLR_BLACK);
    int x = led.right;
    for (int i = (int)wcslen(text) - 1; i >= 0; i--)
    {
        wchar_t ch = text[i];
        HBITMAP bmp = (ch == L'-') ? g_sprites.ledMinus : g_sprites.ledDigit[ch - L'0'];
        blit(hdc, bmp, DIGIT_W, DIGIT_H, x - DIGIT_W, led.top);
        x -= DIGIT_W;
    }
}

static bool isCellPressed(const Board& board, int col, int row, const POINT* leftCell, const POINT* chordCell)
{
    if (leftCell && leftCell->x == col && leftCell->y == row) return true;
    if (chordCell && board.at(chordCell->x, chordCell->y).state == CS_REVEALED)
    {
        for (int dc = -1; dc <= 1; dc++)
            for (int dr = -1; dr <= 1; dr++)
            {
                if (dc == 0 && dr == 0) continue;
                if (chordCell->x + dc == col && chordCell->y + dr == row) return true;
            }
    }
    return false;
}

static void paintHeader(HDC hdc, SIZE client, int minesLeft, int seconds, FaceKind face, bool smileyPressed)
{
    RECT panel = XpLayout::panelRect(client);
    fillRect(hdc, panel.left + 3, panel.top + 3, panel.right - panel.left - 6, panel.bottom - panel.top - 6, CLR_SILVER);
    drawBevel(hdc, panel, 3, false);

    paintCounter(hdc, XpLayout::counterRect(false, client), minesLeft);
    paintCounter(hdc, XpLayout::counterRect(true, client), seconds);

    RECT smiley = XpLayout::smileyRect(client);
    fillRectR(hdc, smiley, CLR_SILVER);
    drawBevel(hdc, smiley, 1, !smileyPressed);
    blit(hdc, g_sprites.face[smileyPressed ? ((int)face | 1) : (int)face], FACE_SIZE, FACE_SIZE, smiley.left, smiley.top);
}

static void paintBoard(HDC hdc, const Board& board, RECT rect, const POINT* leftCell, const POINT* chordCell,
                       const ChaosSimulation* chaos)
{
    RECT sunken = { rect.left - XpLayout::BOARD_BORDER, rect.top - XpLayout::BOARD_BORDER,
                    rect.right + XpLayout::BOARD_BORDER, rect.bottom + XpLayout::BOARD_BORDER };
    fillRectR(hdc, sunken, CLR_SILVER);
    drawBevel(hdc, sunken, XpLayout::BOARD_BORDER, false);
    fillRectR(hdc, rect, CLR_SILVER);

    for (int row = 0; row < board.height; row++)
    {
        for (int col = 0; col < board.width; col++)
        {
            const Cell& cell = board.at(col, row);
            int atX = rect.left + col * TILE, atY = rect.top + row * TILE;

            if (cell.exploded)
            {
                fillRect(hdc, atX, atY, TILE, TILE, CLR_RED); // crater of a detonated mine
                continue;
            }
            if (cell.released)
            {
                // the cell itself flew off in an explosion; an empty tile stays behind
                blit(hdc, g_sprites.tile[Sprites::REVEALED], TILE, TILE, atX, atY);
                continue;
            }
            if (chaos && chaos->isQueued(col, row))
            {
                // a mine waiting for its detonation slot blinks red/yellow as a fuse
                bool red = chaos->blinkRed();
                HBITMAP b = cell.state == CS_FLAGGED
                    ? (red ? g_sprites.blinkFlag[0] : g_sprites.blinkFlag[1])
                    : (red ? g_sprites.blinkMine[0] : g_sprites.blinkMine[1]);
                blit(hdc, b, TILE, TILE, atX, atY);
                continue;
            }
            if (cell.state == CS_REVEALED)
            {
                blit(hdc, g_sprites.tile[Sprites::REVEALED], TILE, TILE, atX, atY);
                if (cell.adjacentMines > 0)
                    blit(hdc, g_sprites.number[cell.adjacentMines], TILE, TILE, atX, atY);
                continue;
            }

            bool pressed = isCellPressed(board, col, row, leftCell, chordCell);
            HBITMAP image;
            if (cell.state == CS_FLAGGED) image = g_sprites.tile[Sprites::FLAG];
            else if (cell.state == CS_QUESTION) image = g_sprites.tile[pressed ? Sprites::QUESTION_PRESSED : Sprites::QUESTION];
            else image = g_sprites.tile[pressed ? Sprites::COVERED_PRESSED : Sprites::COVERED];

            if (cell.state == CS_COVERED && cell.isMine && board.status == GS_WON)
                image = g_sprites.tile[Sprites::FLAG];

            blit(hdc, image, TILE, TILE, atX, atY);
        }
    }
}

static void paintChaos(HDC hdc, const ChaosSimulation& sim)
{
    // momentary red/yellow flash over the whole blast radius of recent explosions
    for (const ChaosSimulation::Flash& f : sim.flashes)
    {
        COLORREF c = std::fmod(f.age, 0.2f) < 0.1f ? CLR_RED : CLR_YELLOW;
        int W = sim.board->width, H = sim.board->height;
        int c0 = clampi((int)std::floor((f.cx - f.R - sim.ox) / TILE), 0, W - 1);
        int c1 = clampi((int)std::ceil((f.cx + f.R - sim.ox) / TILE), 0, W - 1);
        int r0 = clampi((int)std::floor((f.cy - f.R - sim.oy) / TILE), 0, H - 1);
        int r1 = clampi((int)std::ceil((f.cy + f.R - sim.oy) / TILE), 0, H - 1);
        for (int row = r0; row <= r1; row++)
            for (int col = c0; col <= c1; col++)
            {
                float px = sim.ox + (col + 0.5f) * TILE;
                float py = sim.oy + (row + 0.5f) * TILE;
                float dx = px - f.cx, dy = py - f.cy;
                if (dx * dx + dy * dy <= f.R * f.R)
                    fillRect(hdc, (int)(sim.ox + col * TILE), (int)(sim.oy + row * TILE), TILE, TILE, c);
            }
    }

    for (int kind = 0; kind < 5; kind++) // boxes underneath, mines and flags on top
    {
        for (const Piece& p : sim.pieces)
        {
            if (p.kind != kind) continue;
            HBITMAP image = p.kind == PK_FLAG ? g_sprites.tile[Sprites::FLAG]
                          : p.kind == PK_MINE ? g_sprites.tile[Sprites::MINE]
                          : p.kind == PK_MISFLAGGED ? g_sprites.tile[Sprites::MISFLAGGED]
                          : p.kind == PK_NUMBER ? (p.number > 0 ? g_sprites.number[p.number]
                                                                : g_sprites.tile[Sprites::REVEALED])
                          : g_sprites.tile[Sprites::COVERED];
            int half = TILE / 2;
            float cx = p.x + half, cy = p.y + half;
            float ca = std::cos(p.angle), sa = std::sin(p.angle);
            POINT pts[3];
            pts[0].x = (LONG)(cx + (-half) * ca - (-half) * sa); pts[0].y = (LONG)(cy + (-half) * sa + (-half) * ca);
            pts[1].x = (LONG)(cx + ( half) * ca - (-half) * sa); pts[1].y = (LONG)(cy + ( half) * sa + (-half) * ca);
            pts[2].x = (LONG)(cx + (-half) * ca - ( half) * sa); pts[2].y = (LONG)(cy + (-half) * sa + ( half) * ca);
            HDC mem = CreateCompatibleDC(hdc);
            HGDIOBJ old = SelectObject(mem, image);
            PlgBlt(hdc, pts, mem, 0, 0, TILE, TILE, NULL, 0, 0);
            SelectObject(mem, old);
            DeleteDC(mem);
        }
    }
}

// ---------------------------------------------------------------- registry

static const wchar_t* REG_PATH = L"Software\\MinesweeperXP";

static HKEY regOpen(bool create)
{
    DWORD disp;
    HKEY key;
    if (create)
    {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, NULL, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &key, &disp) != ERROR_SUCCESS)
            return NULL;
    }
    else
    {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
            return NULL;
    }
    return key;
}
static int regGetInt(HKEY key, const wchar_t* name, int def)
{
    DWORD v = 0, type = 0, size = sizeof(DWORD);
    if (!key || RegQueryValueExW(key, name, NULL, &type, (BYTE*)&v, &size) != ERROR_SUCCESS || type != REG_DWORD)
        return def;
    return (int)v;
}
static void regSetInt(HKEY key, const wchar_t* name, int v)
{
    if (key) { DWORD d = (DWORD)v; RegSetValueExW(key, name, 0, REG_DWORD, (BYTE*)&d, sizeof(d)); }
}
static std::wstring regGetStr(HKEY key, const wchar_t* name)
{
    wchar_t buf[64] = L"";
    DWORD type = 0, size = sizeof(buf) - sizeof(wchar_t);
    if (!key || RegQueryValueExW(key, name, NULL, &type, (BYTE*)buf, &size) != ERROR_SUCCESS || type != REG_SZ)
        return L"Anonymous";
    buf[63] = 0;
    return buf;
}
static void regSetStr(HKEY key, const wchar_t* name, const std::wstring& v)
{
    if (key) RegSetValueExW(key, name, 0, REG_SZ, (BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}

// ---------------------------------------------------------------- settings

enum Difficulty { DIFF_BEGINNER = 0, DIFF_INTERMEDIATE = 1, DIFF_EXPERT = 2, DIFF_CUSTOM = 3 };

struct Settings
{
    Difficulty difficulty = DIFF_BEGINNER;
    int customCols = 9, customRows = 9, customMines = 10;
    bool marks = true;
};

static Settings loadSettings()
{
    Settings s;
    HKEY key = regOpen(false);
    if (!key) return s;
    int d = regGetInt(key, L"Difficulty", 0);
    s.difficulty = (d >= 0 && d <= 3) ? (Difficulty)d : DIFF_BEGINNER;
    s.customCols = clampi(regGetInt(key, L"CustomCols", 9), 9, 30);
    s.customRows = clampi(regGetInt(key, L"CustomRows", 9), 9, 24);
    s.customMines = clampi(regGetInt(key, L"CustomMines", 10), 10, s.customCols * s.customRows - 10);
    s.marks = regGetInt(key, L"Marks", 1) != 0;
    RegCloseKey(key);
    return s;
}
static void saveSettings(const Settings& s)
{
    HKEY key = regOpen(true);
    regSetInt(key, L"Difficulty", (int)s.difficulty);
    regSetInt(key, L"Marks", s.marks ? 1 : 0);
    regSetInt(key, L"CustomCols", s.customCols);
    regSetInt(key, L"CustomRows", s.customRows);
    regSetInt(key, L"CustomMines", s.customMines);
    RegCloseKey(key);
}

// ---------------------------------------------------------------- dialogs

static HFONT g_dialogFont = NULL;

static void setDialogFont(HWND hwnd)
{
    if (!g_dialogFont)
        g_dialogFont = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)g_dialogFont, MAKELPARAM(TRUE, 0));
}

struct ModalDialog
{
    bool ok = false;
    bool closed = false;
    // edit-control contents captured at OK time: after DestroyWindow the child
    // controls are gone and GetDlgItemText would return empty strings
    wchar_t editText[3][16] = {};
};

static HWND createDialogWindow(HWND owner, const wchar_t* title, int clientW, int clientH)
{
    RECT r = { 0, 0, clientW, clientH };
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT ownerRect;
    GetWindowRect(owner, &ownerRect);
    int x = ownerRect.left + ((ownerRect.right - ownerRect.left) - w) / 2;
    int y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - h) / 2;
    return CreateWindowExW(0, L"MinesweeperDialog", title, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                           x, y, w, h, owner, NULL, GetModuleHandleW(NULL), NULL);
}

// modal loop until the dialog window is destroyed
static bool runModal(HWND dialog, ModalDialog& state)
{
    // the owner must be remembered now: GetParent fails once the dialog is destroyed
    HWND owner = GetParent(dialog);
    EnableWindow(owner, FALSE);
    ShowWindow(dialog, SW_SHOW);
    SetForegroundWindow(dialog);
    SetFocus(dialog);
    MSG msg;
    while (IsWindow(dialog) && GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        // dialog keyboard navigation
        if (msg.message == WM_KEYDOWN && IsChild(dialog, msg.hwnd))
        {
            if (msg.wParam == VK_ESCAPE)
            {
                DestroyWindow(dialog);
                continue;
            }
            if (msg.wParam == VK_RETURN)
            {
                HWND b = FindWindowExW(dialog, NULL, L"Button", NULL);
                if (b) { SendMessageW(b, BM_CLICK, 0, 0); continue; }
            }
            if (msg.wParam == VK_TAB)
            {
                HWND next = GetNextDlgTabItem(dialog, GetFocus(), FALSE);
                if (next) SetFocus(next);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
    return state.ok;
}

static LRESULT CALLBACK dialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
        case WM_ERASEBKGND:
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            fillRectR((HDC)wp, rc, CLR_SILVER);
            return 1;
        }
        case WM_CTLCOLORSTATIC:
        {
            // static controls must paint their text on the dialog's silver background
            HDC hdc = (HDC)wp;
            SetBkMode(hdc, TRANSPARENT);
            static HBRUSH brush = NULL;
            if (!brush) brush = CreateSolidBrush(CLR_SILVER);
            return (LRESULT)brush;
        }
        case WM_COMMAND:
        {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (code == BN_CLICKED && (id == 200 || id == 201))
            {
                ModalDialog* state = (ModalDialog*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
                if (state)
                {
                    state->ok = (id == 200);
                    if (state->ok)
                        for (int i = 0; i < 3; i++)
                        {
                            HWND e = GetDlgItem(hwnd, 100 + i);
                            if (e) GetWindowTextW(e, state->editText[i], 16);
                        }
                }
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void registerDialogClass()
{
    WNDCLASSW wc = {};
    wc.lpfnWndProc = dialogProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"MinesweeperDialog";
    RegisterClassW(&wc);
}

static HWND makeStatic(HWND dlg, const wchar_t* text, int x, int y, int w, int h = 13)
{
    HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, dlg, NULL, NULL, NULL);
    setDialogFont(c);
    return c;
}
static HWND makeEdit(HWND dlg, const std::wstring& text, int x, int y, int w, int id, bool numeric)
{
    HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(),
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | (numeric ? ES_NUMBER : ES_AUTOHSCROLL),
                             x, y, w, 21, dlg, (HMENU)(INT_PTR)(100 + id), NULL, NULL);
    setDialogFont(c);
    return c;
}
static HWND makeButton(HWND dlg, const wchar_t* text, int x, int y, int id)
{
    HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP, x, y, 72, 23, dlg,
                             (HMENU)(INT_PTR)id, NULL, NULL);
    setDialogFont(c);
    return c;
}

// Custom field dialog. Returns false when cancelled.
static bool askCustom(HWND owner, Settings& s)
{
    HWND dlg = createDialogWindow(owner, L"Custom Field", 172, 146);
    static ModalDialog state;
    state = ModalDialog();
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&state);

    makeStatic(dlg, L"Height", 12, 14, 50);
    makeStatic(dlg, L"Width", 12, 40, 50);
    makeStatic(dlg, L"Mines", 12, 66, 50);
    makeEdit(dlg, fmt(L"%d", s.customRows), 68, 11, 90, 0, true);
    makeEdit(dlg, fmt(L"%d", s.customCols), 68, 37, 90, 1, true);
    makeEdit(dlg, fmt(L"%d", s.customMines), 68, 63, 90, 2, true);
    HWND ok = makeButton(dlg, L"OK", 14, 108, 200);
    makeButton(dlg, L"Cancel", 92, 108, 201);
    SetFocus(ok);

    if (!runModal(dlg, state)) return false;

    auto readEdit = [&](int id, int def)
    {
        int v = _wtoi(state.editText[id]);
        return v == 0 ? def : v;
    };
    int rows = clampi(readEdit(0, s.customRows), 9, 24);
    int cols = clampi(readEdit(1, s.customCols), 9, 30);
    int mines = clampi(readEdit(2, s.customMines), 10, cols * rows - 10);
    s.customRows = rows;
    s.customCols = cols;
    s.customMines = mines;
    return true;
}

// Name prompt for a new record. Returns false when cancelled.
static bool askName(HWND owner, const wchar_t* levelName, std::wstring& name)
{
    HWND dlg = createDialogWindow(owner, L"Congratulations", 232, 126);
    static ModalDialog state;
    state = ModalDialog();
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&state);

    makeStatic(dlg, fmt(L"You have the fastest time for %s level.\nPlease enter your name.", levelName).c_str(),
               12, 14, 208, 28);
    HWND edit = makeEdit(dlg, L"Anonymous", 12, 58, 208, 0, false);
    SendMessageW(edit, EM_SETLIMITTEXT, 32, 0);
    HWND ok = makeButton(dlg, L"OK", 44, 88, 200);
    makeButton(dlg, L"Cancel", 128, 88, 201);
    SetFocus(edit);
    SendMessageW(edit, EM_SETSEL, 0, -1);

    if (!runModal(dlg, state)) return false;

    name = state.editText[0];
    size_t a = name.find_first_not_of(L" \t");
    size_t b = name.find_last_not_of(L" \t");
    name = (a == std::wstring::npos) ? L"" : name.substr(a, b - a + 1);
    return true;
}

struct Record { std::wstring name; int time; };

static void showRecords(HWND owner, const Record records[3])
{
    HWND dlg = createDialogWindow(owner, L"Fastest Minesweeper Times", 232, 196);
    static ModalDialog state;
    state = ModalDialog();
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&state);

    makeStatic(dlg, L"Fastest Annihilation", 12, 10, 208, 15);
    const wchar_t* titles[3] = { L"Beginner:", L"Intermediate:", L"Expert:" };
    for (int i = 0; i < 3; i++)
    {
        int y = 38 + i * 34;
        makeStatic(dlg, titles[i], 12, y, 80);
        makeStatic(dlg, fmt(L"%3d seconds %s", records[i].time, records[i].name.c_str()).c_str(), 12, y + 15, 208);
    }
    HWND ok = makeButton(dlg, L"OK", 80, 158, 200);
    SetFocus(ok);
    runModal(dlg, state);
}

// ---------------------------------------------------------------- menu

enum { IDM_NEW = 1, IDM_BEGINNER, IDM_INTERMEDIATE, IDM_EXPERT, IDM_CUSTOM, IDM_MARKS, IDM_RECORDS, IDM_EXIT, IDM_ABOUT };

struct MenuItem
{
    std::wstring text;
    int command = 0;          // 0 = separator
    bool checked = false;
    int y = 0, h = 0;
};

static const wchar_t* POPUP_CLASS = L"MinesweeperPopup";

static HWND g_popup = NULL;
static int g_popupHover = -1;
static bool g_popupDown = false; // a WM_LBUTTONDOWN landed inside the popup
static std::vector<MenuItem> g_popupItems;
static int g_popupOpenHeader = -1; // 0 = Game, 1 = Help
static Difficulty g_popupDifficulty = DIFF_BEGINNER;
static bool g_popupMarks = true;

static RECT headerRect(int index)
{
    return { 6 + index * 60, 3, 6 + index * 60 + 50, XpLayout::MENU_HEIGHT - 3 };
}
static int headerAt(int x, int y)
{
    for (int i = 0; i < 2; i++)
        if (XpLayout::contains(headerRect(i), x, y)) return i;
    return -1;
}

static void drawCheckMark(HDC hdc, int cx, int cy, COLORREF color)
{
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, cx - 4, cy, NULL);
    LineTo(hdc, cx - 1, cy + 3);
    LineTo(hdc, cx + 4, cy - 4);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static LRESULT CALLBACK popupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            fillRectR(hdc, rc, CLR_SILVER);
            fillRect(hdc, 0, 0, rc.right, 1, CLR_SHADOW);
            fillRect(hdc, 0, 0, 1, rc.bottom, CLR_SHADOW);
            fillRect(hdc, 0, rc.bottom - 1, rc.right, 1, CLR_SHADOW);
            fillRect(hdc, rc.right - 1, 0, 1, rc.bottom, CLR_SHADOW);

            for (int i = 0; i < (int)g_popupItems.size(); i++)
            {
                const MenuItem& it = g_popupItems[i];
                if (it.command == 0)
                {
                    fillRect(hdc, 1, it.y + 4, rc.right - 2, 1, CLR_SHADOW);
                    fillRect(hdc, 1, it.y + 5, rc.right - 2, 1, CLR_WHITE);
                    continue;
                }
                bool hover = (i == g_popupHover);
                if (hover)
                    fillRect(hdc, 1, it.y, rc.right - 2, it.h, CLR_BLUE_HI);
                if (it.checked)
                    drawCheckMark(hdc, 10, it.y + it.h / 2, hover ? CLR_WHITE : CLR_BLACK);
                SetTextColor(hdc, hover ? RGB(255, 255, 255) : RGB(0, 0, 0));
                SetBkMode(hdc, TRANSPARENT);
                SelectObject(hdc, g_dialogFont);
                RECT tr = { 24, it.y, rc.right - 8, it.y + it.h };
                DrawTextW(hdc, it.text.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
        {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            int hit = -1;
            for (int i = 0; i < (int)g_popupItems.size(); i++)
            {
                const MenuItem& it = g_popupItems[i];
                if (it.command != 0 && y >= it.y && y < it.y + it.h) { hit = i; break; }
            }
            if (hit != g_popupHover)
            {
                g_popupHover = hit;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            // hover-switching between the headers while the mouse moves onto the bar
            if ((GetKeyState(VK_LBUTTON) & 0x8000))
            {
                POINT m = { x, y };
                ClientToScreen(hwnd, &m);
                HWND main = GetParent(hwnd);
                ScreenToClient(main, &m);
                int header = headerAt(m.x, m.y);
                if (header >= 0 && header != g_popupOpenHeader)
                {
                    PostMessageW(main, WM_USER + 2, header, 0);
                    DestroyWindow(hwnd);
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN:
        {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (XpLayout::contains(rc, x, y))
            {
                g_popupDown = true;
                return 0;
            }
            // captured click outside the popup: dismiss or switch headers
            POINT m = { x, y };
            ClientToScreen(hwnd, &m);
            HWND main = GetParent(hwnd);
            ScreenToClient(main, &m);
            int header = headerAt(m.x, m.y);
            if (header >= 0 && header != g_popupOpenHeader)
                PostMessageW(main, WM_USER + 2, header, 0);
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_LBUTTONUP:
        {
            if (!g_popupDown)
                return 0; // release of the click that opened the popup: ignore it
            g_popupDown = false;
            int y = GET_Y_LPARAM(lp);
            int hit = -1;
            for (int i = 0; i < (int)g_popupItems.size(); i++)
            {
                const MenuItem& it = g_popupItems[i];
                if (it.command != 0 && y >= it.y && y < it.y + it.h) { hit = i; break; }
            }
            if (hit >= 0)
            {
                int cmd = g_popupItems[hit].command;
                PostMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_KILLFOCUS:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_popup == hwnd) g_popup = NULL;
            g_popupOpenHeader = -1;
            ReleaseCapture();
            InvalidateRect(GetParent(hwnd), NULL, FALSE);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void registerPopupClass()
{
    WNDCLASSW wc = {};
    wc.lpfnWndProc = popupProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = POPUP_CLASS;
    RegisterClassW(&wc);
}

static void openPopupMenu(HWND main, int header)
{
    if (g_popup) { DestroyWindow(g_popup); g_popup = NULL; }
    g_popupOpenHeader = header;
    g_popupHover = -1;
    g_popupDown = false;
    g_popupItems.clear();

    if (header == 0)
    {
        g_popupItems.push_back(MenuItem{ L"New", IDM_NEW, false });
        g_popupItems.push_back(MenuItem{ L"", 0, false });
        g_popupItems.push_back(MenuItem{ L"Beginner", IDM_BEGINNER, g_popupDifficulty == DIFF_BEGINNER });
        g_popupItems.push_back(MenuItem{ L"Intermediate", IDM_INTERMEDIATE, g_popupDifficulty == DIFF_INTERMEDIATE });
        g_popupItems.push_back(MenuItem{ L"Expert", IDM_EXPERT, g_popupDifficulty == DIFF_EXPERT });
        g_popupItems.push_back(MenuItem{ L"Custom...", IDM_CUSTOM, g_popupDifficulty == DIFF_CUSTOM });
        g_popupItems.push_back(MenuItem{ L"", 0, false });
        g_popupItems.push_back(MenuItem{ L"Marks (?)", IDM_MARKS, g_popupMarks });
        g_popupItems.push_back(MenuItem{ L"", 0, false });
        g_popupItems.push_back(MenuItem{ L"Fastest Times...", IDM_RECORDS, false });
        g_popupItems.push_back(MenuItem{ L"", 0, false });
        g_popupItems.push_back(MenuItem{ L"Exit", IDM_EXIT, false });
    }
    else
    {
        g_popupItems.push_back(MenuItem{ L"About Minesweeper...", IDM_ABOUT, false });
    }

    // measure
    HDC screen = GetDC(NULL);
    HGDIOBJ old = SelectObject(screen, g_dialogFont);
    int textW = 0;
    for (const MenuItem& it : g_popupItems)
    {
        if (it.command == 0) continue;
        SIZE sz;
        GetTextExtentPoint32W(screen, it.text.c_str(), (int)it.text.size(), &sz);
        if (sz.cx > textW) textW = sz.cx;
    }
    SelectObject(screen, old);
    ReleaseDC(NULL, screen);
    int width = textW + 48;   // check column + padding
    int y = 4;
    for (MenuItem& it : g_popupItems)
    {
        it.y = y;
        it.h = it.command == 0 ? 9 : 21;
        y += it.h;
    }
    int height = y + 4;

    RECT hr = headerRect(header);
    POINT pt = { hr.left, hr.bottom };
    ClientToScreen(main, &pt);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, POPUP_CLASS, L"",
                                WS_POPUP | WS_VISIBLE, pt.x, pt.y, width, height,
                                main, NULL, GetModuleHandleW(NULL), NULL);
    g_popup = hwnd;
    SetForegroundWindow(hwnd);
    SetCapture(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
}

// ---------------------------------------------------------------- main window

struct App
{
    HWND hwnd = NULL;
    Board board{ 9, 9, 10, true };
    Settings settings;
    FaceKind face = FACE_SMILE_;
    bool smileyDown = false;
    POINT leftCell = { -1, -1 };
    POINT chordCell = { -1, -1 };
    bool pressing = false;
    bool chording = false;
    GameStatus handledStatus = GS_NOT_STARTED;

    std::unique_ptr<ChaosSimulation> chaos;
    bool chaosRunning = false;
    LARGE_INTEGER chaosClock{};
    int lastExplosionCount = 0;
    float oohUntil = -1;             // chaos clock time until the face shows "ooh" again

    HFONT menuFont = NULL;

    bool chaosActive() const { return chaos != nullptr; }

    SIZE clientSize() const
    {
        RECT rc;
        GetClientRect(hwnd, &rc);
        return { rc.right - rc.left, rc.bottom - rc.top };
    }
    RECT boardRect() const
    {
        SIZE client = clientSize();
        return XpLayout::boardRect(client, board.width, board.height);
    }
    POINT cellAt(POINT pt) const
    {
        RECT br = boardRect();
        if (!XpLayout::contains(br, pt.x, pt.y)) return { -1, -1 };
        return { (pt.x - br.left) / TILE, (pt.y - br.top) / TILE };
    }
};

static App g_app;

static void resizeMainWindow(HWND hwnd, int cols, int rows)
{
    SIZE client = XpLayout::clientSize(cols, rows);
    RECT r = { 0, 0, client.cx, client.cy };
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;
    SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void newGame(HWND hwnd);

static void onBoardChanged(HWND hwnd)
{
    App& a = g_app;
    // Option toggles and timer ticks must not re-run the end-of-game handling.
    if (a.board.status == a.handledStatus)
    {
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    a.handledStatus = a.board.status;

    if (a.board.status == GS_LOST)
    {
        KillTimer(hwnd, 1);
        a.face = FACE_DEAD_;
        a.leftCell = a.chordCell = { -1, -1 };
        RECT br = a.boardRect();
        SIZE client = a.clientSize();
        a.chaos = std::make_unique<ChaosSimulation>(a.board, (float)br.left, (float)br.top,
                                                    (float)client.cx, (float)client.cy,
                                                    (unsigned)GetTickCount());
        // the mine the player hit blasts at once; caught mines follow with delays
        for (int r = 0; r < a.board.height; r++)
        {
            bool started = false;
            for (int c = 0; c < a.board.width; c++)
                if (a.board.at(c, r).exploded)
                {
                    a.chaos->startChain(c, r);
                    started = true;
                    break;
                }
            if (started) break;
        }
        QueryPerformanceCounter(&a.chaosClock);
        a.chaosRunning = true;
        SetTimer(hwnd, 2, 15, NULL);
    }
    else if (a.board.status == GS_WON)
    {
        KillTimer(hwnd, 1);
        a.face = FACE_COOL_;
        a.leftCell = a.chordCell = { -1, -1 };
        PostMessageW(hwnd, WM_USER + 3, 0, 0); // register the record once the board is repainted
    }
    else if (a.board.status == GS_PLAYING && !a.chaosRunning)
    {
        SetTimer(hwnd, 1, 1000, NULL);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void newGame(HWND hwnd)
{
    App& a = g_app;
    int cols, rows, mines;
    if (a.settings.difficulty == DIFF_CUSTOM)
    {
        cols = a.settings.customCols; rows = a.settings.customRows; mines = a.settings.customMines;
    }
    else if (a.settings.difficulty == DIFF_INTERMEDIATE) { cols = 16; rows = 16; mines = 40; }
    else if (a.settings.difficulty == DIFF_EXPERT) { cols = 30; rows = 16; mines = 99; }
    else { cols = 9; rows = 9; mines = 10; }

    KillTimer(hwnd, 1);
    KillTimer(hwnd, 2);
    a.chaosRunning = false;
    a.chaos = nullptr;
    a.lastExplosionCount = 0;
    a.oohUntil = -1;
    a.face = FACE_SMILE_;
    a.smileyDown = false;
    a.pressing = a.chording = false;
    a.leftCell = a.chordCell = { -1, -1 };
    a.handledStatus = GS_NOT_STARTED;

    a.board = Board(cols, rows, mines, a.settings.marks);

    resizeMainWindow(hwnd, cols, rows);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void setDifficulty(HWND hwnd, Difficulty d)
{
    g_app.settings.difficulty = d;
    g_popupDifficulty = d; // keep the menu checkmarks in sync
    saveSettings(g_app.settings);
    newGame(hwnd);
}

// records handling (WM_USER + 3)
static void readRecords(Record records[3])
{
    HKEY key = regOpen(false);
    if (!key) key = regOpen(true);
    for (int i = 0; i < 3; i++)
    {
        records[i].name = regGetStr(key, fmt(L"Name%d", i).c_str());
        records[i].time = regGetInt(key, fmt(L"Time%d", i).c_str(), 999);
    }
    RegCloseKey(key);
}

static void registerRecord(HWND hwnd)
{
    App& a = g_app;
    if (a.settings.difficulty == DIFF_CUSTOM) return;

    int slot = (int)a.settings.difficulty;
    HKEY key = regOpen(true);
    int best = regGetInt(key, fmt(L"Time%d", slot).c_str(), 999);
    if (a.board.elapsedSeconds >= best)
    {
        RegCloseKey(key);
        return;
    }
    RegCloseKey(key);

    static const wchar_t* levelNames[3] = { L"beginner", L"intermediate", L"expert" };
    std::wstring name;
    if (!askName(hwnd, levelNames[slot], name) || name.empty())
        name = L"Anonymous";

    key = regOpen(true);
    if (slot > 0)
    {
        for (int i = slot; i > 0; i--)
        {
            regSetStr(key, fmt(L"Name%d", i).c_str(), regGetStr(key, fmt(L"Name%d", i - 1).c_str()));
            regSetInt(key, fmt(L"Time%d", i).c_str(), regGetInt(key, fmt(L"Time%d", i - 1).c_str(), 999));
        }
    }
    regSetStr(key, L"Name0", name);
    regSetInt(key, L"Time0", a.board.elapsedSeconds);
    RegCloseKey(key);

    Record records[3];
    readRecords(records);
    showRecords(hwnd, records);
}

// ---------------------------------------------------------------- main window proc

static void paintWindow(HWND hwnd, HDC hdc)
{
    App& a = g_app;
    SIZE client = a.clientSize();

    fillRect(hdc, 0, 0, client.cx, XpLayout::top(), CLR_SILVER);

    // menu bar
    SelectObject(hdc, a.menuFont);
    SetBkMode(hdc, TRANSPARENT);
    const wchar_t* headers[2] = { L"Game", L"Help" };
    for (int i = 0; i < 2; i++)
    {
        RECT hr = headerRect(i);
        fillRectR(hdc, hr, g_popupOpenHeader == i ? CLR_BLUE_HI : CLR_SILVER);
        SetTextColor(hdc, g_popupOpenHeader == i ? RGB(255, 255, 255) : RGB(0, 0, 0));
        DrawTextW(hdc, headers[i], -1, &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    fillRect(hdc, 0, XpLayout::top() - 2, client.cx, 1, CLR_SHADOW);
    fillRect(hdc, 0, XpLayout::top() - 1, client.cx, 1, CLR_WHITE);

    fillRect(hdc, XpLayout::BORDER, XpLayout::top() + XpLayout::BORDER,
             client.cx - 2 * XpLayout::BORDER, client.cy - XpLayout::top() - 2 * XpLayout::BORDER, CLR_SILVER);

    FaceKind face = a.face;
    // every blast briefly switches the face back to "ooh", like a click during play
    if (face == FACE_DEAD_ && a.chaos && a.chaos->timeSeconds < a.oohUntil)
        face = FACE_OOH_;
    bool hasPress = a.leftCell.x >= 0 || a.chordCell.x >= 0;
    if (face == FACE_SMILE_ && hasPress) face = FACE_OOH_;

    paintHeader(hdc, client, a.board.minesRemaining(), a.board.elapsedSeconds, face, a.smileyDown);
    paintBoard(hdc, a.board, a.boardRect(),
               a.leftCell.x >= 0 ? &a.leftCell : nullptr,
               a.chordCell.x >= 0 ? &a.chordCell : nullptr,
               a.chaos.get());
    if (a.chaos) paintChaos(hdc, *a.chaos);
}

static LRESULT CALLBACK mainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    App& a = g_app;
    switch (msg)
    {
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            // double buffer to avoid flicker
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
            HGDIOBJ old = SelectObject(mem, bmp);
            paintWindow(hwnd, mem);
            BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MOUSEMOVE:
        {
            int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
            POINT pt = { x, y };

            if (msg == WM_LBUTTONDOWN)
            {
                SetCapture(hwnd);
                // menu bar?
                int header = headerAt(x, y);
                if (header >= 0)
                {
                    ReleaseCapture();
                    if (g_popupOpenHeader == header && g_popup) DestroyWindow(g_popup);
                    else openPopupMenu(hwnd, header);
                    return 0;
                }
            }

            RECT smiley = XpLayout::smileyRect(a.clientSize());
            bool overSmiley = XpLayout::contains(smiley, x, y);

            if (msg == WM_LBUTTONDOWN)
            {
                if (overSmiley)
                {
                    a.smileyDown = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                a.leftCell = a.cellAt(pt);
                a.pressing = true;
            }

            bool bothDown = (GetKeyState(VK_LBUTTON) & 0x8000) && (GetKeyState(VK_RBUTTON) & 0x8000);
            POINT cell = (a.leftCell.x >= 0) ? a.leftCell : a.cellAt(pt);

            // smiley release
            if (a.smileyDown && (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP))
            {
                if (msg == WM_LBUTTONUP)
                {
                    a.smileyDown = false;
                    if (overSmiley) newGame(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }

            if (a.chaosActive() && (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN))
            {
                // Once the chain has burnt out, a click blasts a smaller crater
                // scattering the fallen pieces.
                if (msg == WM_LBUTTONDOWN && cell.x >= 0 && a.chaos && a.chaos->queueEmpty())
                {
                    a.chaos->clickExplode(cell.x, cell.y);
                    QueryPerformanceCounter(&a.chaosClock);
                    a.chaosRunning = true;
                    SetTimer(hwnd, 2, 15, NULL);
                }
                a.leftCell = { -1, -1 };
                a.pressing = false;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            switch (msg)
            {
                case WM_RBUTTONDOWN:
                    if (bothDown)
                    {
                        // Chording must start no matter which button was pressed second.
                        a.chordCell = cell;
                        a.chording = true;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    // XP flags on the press, not the release.
                    else if (cell.x >= 0 && !a.chording)
                        if (a.board.toggleMark(cell.x, cell.y))
                            InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case WM_LBUTTONDOWN:
                    if (bothDown)
                    {
                        a.chordCell = cell;
                        a.chording = true;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case WM_MOUSEMOVE:
                    if (a.smileyDown || a.pressing || a.chording)
                    {
                        // The pressed cell follows the cursor while a button is held.
                        a.leftCell = a.pressing ? a.cellAt(pt) : POINT{ -1, -1 };
                        a.chordCell = a.chording ? a.cellAt(pt) : POINT{ -1, -1 };
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    break;
                case WM_LBUTTONUP:
                {
                    // The release is judged where it happens.
                    POINT rel = a.cellAt(pt);
                    bool wasChording = a.chording;
                    POINT chordCell = a.chordCell;

                    if (a.pressing)
                    {
                        if (!wasChording && rel.x >= 0 && !a.chaosActive())
                        {
                            a.board.reveal(rel.x, rel.y);
                            onBoardChanged(hwnd);
                        }
                        a.pressing = false;
                        a.leftCell = { -1, -1 };
                    }
                    // A chord fires when either button of the pair is released.
                    if (wasChording)
                    {
                        a.chording = false;
                        a.chordCell = { -1, -1 };
                        a.pressing = false;
                        a.leftCell = { -1, -1 };
                        if (!a.chaosActive() && chordCell.x >= 0)
                        {
                            a.board.chord(chordCell.x, chordCell.y);
                            onBoardChanged(hwnd);
                        }
                    }
                    if (!a.pressing && !a.chording) ReleaseCapture();
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                }
                case WM_RBUTTONUP:
                    // A chord fires when either button of the pair is released.
                    if (a.chording)
                    {
                        POINT chordCell = a.chordCell;
                        a.chording = false;
                        a.chordCell = { -1, -1 };
                        a.pressing = false;
                        a.leftCell = { -1, -1 };
                        ReleaseCapture();
                        if (!a.chaosActive() && chordCell.x >= 0)
                        {
                            a.board.chord(chordCell.x, chordCell.y);
                            onBoardChanged(hwnd);
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    break;
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
            // A click interrupted by losing capture must not leave a cell drawn as pressed.
            a.pressing = a.chording = false;
            a.leftCell = a.chordCell = { -1, -1 };
            a.smileyDown = false;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_TIMER:
            if (wp == 1)
            {
                a.board.tick();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            else if (wp == 2)
            {
                if (!a.chaos)
                {
                    KillTimer(hwnd, 2);
                    a.chaosRunning = false;
                    return 0;
                }
                LARGE_INTEGER now, freq;
                QueryPerformanceCounter(&now);
                QueryPerformanceFrequency(&freq);
                float dt = (float)((now.QuadPart - a.chaosClock.QuadPart) / (double)freq.QuadPart);
                a.chaosClock = now;
                a.chaos->step(dt);
                // a new blast briefly shows the "ooh" face even after the loss
                if (a.chaos->explosionCount != a.lastExplosionCount)
                {
                    a.lastExplosionCount = a.chaos->explosionCount;
                    a.oohUntil = a.chaos->timeSeconds + 0.7f;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                if (!a.chaos->busy())
                {
                    KillTimer(hwnd, 2);
                    a.chaosRunning = false; // everything settled; pieces stay where they fell
                }
            }
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wp))
            {
                case IDM_NEW: newGame(hwnd); break;
                case IDM_BEGINNER: setDifficulty(hwnd, DIFF_BEGINNER); break;
                case IDM_INTERMEDIATE: setDifficulty(hwnd, DIFF_INTERMEDIATE); break;
                case IDM_EXPERT: setDifficulty(hwnd, DIFF_EXPERT); break;
                case IDM_CUSTOM:
                {
                    Settings s = a.settings;
                    if (askCustom(hwnd, s))
                    {
                        a.settings = s;
                        setDifficulty(hwnd, DIFF_CUSTOM);
                    }
                    break;
                }
                case IDM_MARKS:
                    a.settings.marks = !a.settings.marks;
                    a.board.setMarks(a.settings.marks);
                    g_popupMarks = a.settings.marks; // keep the menu checkmark in sync
                    saveSettings(a.settings);
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case IDM_RECORDS:
                {
                    Record records[3];
                    readRecords(records);
                    showRecords(hwnd, records);
                    break;
                }
                case IDM_EXIT: DestroyWindow(hwnd); break;
                case IDM_ABOUT:
                    MessageBoxW(hwnd,
                        L"Minesweeper\n\nA Windows XP style Minesweeper.\nLeft click: reveal   Right click: flag   Both buttons: chord\n"
                        L"When you lose, the mines, flags and boxes run wild - click the board to stir them again.",
                        L"About Minesweeper", MB_OK | MB_ICONINFORMATION);
                    break;
            }
            return 0;
        case WM_USER + 2: // the popup asked to switch to the other header
            if (g_popupOpenHeader != (int)wp) openPopupMenu(hwnd, (int)wp);
            return 0;
        case WM_USER + 3:
            registerRecord(hwnd);
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_F2) newGame(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 2);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------- entry

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow)
{
    g_sprites.init();
    registerPopupClass();
    registerDialogClass();

    g_app.menuFont = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");
    g_dialogFont = g_app.menuFont;

    g_app.settings = loadSettings();
    g_popupDifficulty = g_app.settings.difficulty;
    g_popupMarks = g_app.settings.marks;

    WNDCLASSW wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = mainProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"MinesweeperXP";
    RegisterClassW(&wc);

    int cols, rows;
    if (g_app.settings.difficulty == DIFF_CUSTOM) { cols = g_app.settings.customCols; rows = g_app.settings.customRows; }
    else if (g_app.settings.difficulty == DIFF_INTERMEDIATE) { cols = 16; rows = 16; }
    else if (g_app.settings.difficulty == DIFF_EXPERT) { cols = 30; rows = 16; }
    else { cols = 9; rows = 9; }

    SIZE client = XpLayout::clientSize(cols, rows);
    RECT r = { 0, 0, client.cx, client.cy };
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    HWND hwnd = CreateWindowExW(0, L"MinesweeperXP", L"Minesweeper",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                                NULL, NULL, hInstance, NULL);
    g_app.hwnd = hwnd;

    // icon: 16x16 mine
    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = CreateBitmap(16, 16, 1, 1, NULL);
    ii.hbmColor = g_sprites.tile[Sprites::MINE];
    HICON icon = CreateIconIndirect(&ii);
    if (icon) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icon);

    newGame(hwnd);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

// ANSI entry point (we do not link with -municode); the command line is unused.
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPSTR, int nShow)
{
    return wWinMain(hInstance, hPrev, GetCommandLineW(), nShow);
}


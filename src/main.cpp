#include <gba.h>
#include "naruto_sprite.h"

// Naruto: Shinobi Legends - exploration and first real-time battle prototype.

struct Obstacle { int x; int y; int w; int h; };

static const Obstacle obstacles[] = {
    { 55, 40, 22, 18 },
    { 151, 96, 38, 10 },
    { 184, 24, 18, 20 }
};
static const int obstacleCount = sizeof(obstacles) / sizeof(obstacles[0]);

// The wooden log barrier can be broken with three exploration attacks.
static bool woodenBarrierDestroyed = false;
static int woodBreakTimer = 0;
static bool firstRockDestroyed = false;
static int rockBreakTimer = 0;

struct SaveData {
    u8 magic[4];
    u8 level;
    u8 xp;
    u8 maxHPLow;
    u8 maxHPHigh;
    u8 checksum;
};

static volatile u8* const saveMemory = reinterpret_cast<volatile u8*>(0x0E000000);

static void saveProgress(int level, int xp, int maxHP, bool kuramaUnlocked)
{
    SaveData data;
    data.magic[0] = 'N'; data.magic[1] = 'S';
    data.magic[2] = 'L'; data.magic[3] = '1';
    data.level = static_cast<u8>(level);
    data.xp = static_cast<u8>(xp);
    data.maxHPLow = static_cast<u8>(maxHP & 0xFF);
    data.maxHPHigh = static_cast<u8>((maxHP >> 8) & 0xFF);
    data.checksum = data.magic[0] ^ data.magic[1] ^ data.magic[2] ^
                    data.magic[3] ^ data.level ^ data.xp ^
                    data.maxHPLow ^ data.maxHPHigh;
    const u8* bytes = reinterpret_cast<const u8*>(&data);
    for (unsigned int i = 0; i < sizeof(SaveData); ++i)
        saveMemory[i] = bytes[i];
    saveMemory[16] = kuramaUnlocked ? 0x4B : 0x00;
    saveMemory[17] = kuramaUnlocked ? 0x43 : 0x00;
}

static void loadProgress(int& level, int& xp, int& maxHP, bool& kuramaUnlocked)
{
    SaveData data;
    u8* bytes = reinterpret_cast<u8*>(&data);
    for (unsigned int i = 0; i < sizeof(SaveData); ++i)
        bytes[i] = saveMemory[i];

    const u8 checksum = data.magic[0] ^ data.magic[1] ^
                        data.magic[2] ^ data.magic[3] ^ data.level ^
                        data.xp ^ data.maxHPLow ^ data.maxHPHigh;
    const int storedMaxHP = data.maxHPLow | (data.maxHPHigh << 8);
    if (data.magic[0] == 'N' && data.magic[1] == 'S' &&
        data.magic[2] == 'L' && data.magic[3] == '1' &&
        data.checksum == checksum && data.level >= 1 &&
        data.level <= 10 && data.xp < 100 &&
        storedMaxHP >= 100 && storedMaxHP <= 190) {
        level = data.level;
        xp = data.xp;
        maxHP = storedMaxHP;
    }
    kuramaUnlocked = (saveMemory[16] == 0x4B && saveMemory[17] == 0x43);
}


// Mode 4 uses two 240x160 indexed-color pages. Keep all authored RGB5 colors
// in the hardware palette, then draw to the hidden page and flip in VBlank.
static u16 screenPalette[256];
static int screenPaletteCount = 0;
EWRAM_DATA static u8 screenColorLookup[1 << 15];

static void addScreenColor(u16 color)
{
    for (int i = 0; i < screenPaletteCount; ++i)
        if (screenPalette[i] == color) return;
    if (screenPaletteCount < 256)
        screenPalette[screenPaletteCount++] = color;
}

// Direct RGB15-to-palette lookup avoids scanning the palette for every pixel.

static u8 screenColorIndex(u16 color)
{
    return screenColorLookup[color & 0x7FFF];
}

static void initializeScreenPalette()
{
    static const u16 authoredColors[] = {
    0x5FB7, 0x7F0C, 0x4A9F, 0x12DF, 0x0CEC, 0x1573, 0x1DF8, 0x316A,
    0x460F, 0x5ED5, 0x1985, 0x21E7, 0x154D, 0x19F9, 0x26BF, 0x1152,
    0x373F, 0x4A73, 0x56F8, 0x31AD, 0x3E11, 0x67BF, 0x111F, 0x2257,
    0x0467, 0x2B1F, 0x4DA8, 0x32C9, 0x30B2, 0x5252, 0x332F, 0x3559,
    0x4AD9, 0x37F9, 0x231F, 0x08FF, 0x133F, 0x091F, 0x2096, 0x2BFF,
    0x0CBC, 0x11FF, 0x4BFF, 0x137F, 0x125F, 0x1443, 0x1462, 0x6718,
    0x191F, 0x33B5, 0x37F8, 0x71A5, 0x7E88, 0x7F6D, 0x7FD6, 0x7FFF,
    0x7FB4, 0x34E5, 0x458A, 0x3A32, 0x1062, 0x22E3, 0x33A8, 0x0C79,
    0x14FF, 0x27AC, 0x129F, 0x7E27, 0x0A5F, 0x05BF, 0x12FF, 0x09BF,
    0x28E5, 0x0CBF, 0x0D5F, 0x16DF, 0x087F, 0x0F1F, 0x3F1A, 0x7E4A,
    0x10BF, 0x0C7F, 0x22C4, 0x3BEC, 0x1096, 0x211F, 0x2103, 0x2A25,
    0x36E8, 0x3378, 0x233F, 0x67BB, 0x43EC, 0x0841, 0x0C78, 0x0F3F,
    };
    for (unsigned int i = 0; i < sizeof(authoredColors) / sizeof(authoredColors[0]); ++i)
        addScreenColor(authoredColors[i]);
    for (unsigned int i = 1; i < sizeof(narutoPalette) / sizeof(narutoPalette[0]); ++i)
        addScreenColor(narutoPalette[i]);
    for (int i = 0; i < screenPaletteCount; ++i) {
        screenColorLookup[screenPalette[i] & 0x7FFF] = static_cast<u8>(i);
        BG_PALETTE[i] = screenPalette[i];
    }
}

static u8* beginBackPage(bool backPage)
{
    return reinterpret_cast<u8*>(VRAM) + (backPage ? 0xA000 : 0);
}

static void presentBackPage(bool backPage)
{
    VBlankIntrWait();
    REG_DISPCNT = MODE_4 | BG2_ENABLE | (backPage ? BACKBUFFER : 0);
}

static void fillRect(u8* screen, int x, int y, int w, int h, u16 color)
{
    const u8 pixel = screenColorIndex(color);
    for (int py = y; py < y + h; ++py) {
        if (py < 0 || py >= SCREEN_HEIGHT) continue;
        for (int px = x; px < x + w; ++px) {
            if (px < 0 || px >= SCREEN_WIDTH) continue;
            screen[py * SCREEN_WIDTH + px] = pixel;
        }
    }
}

// Compact 3x5 pixel lettering for the level label.
static void drawLevelChar(u8* screen, int x, int y, char c, u16 color)
{
    static const u8 glyphs[18][5] = {
        { 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 },
        { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 }, { 7, 4, 7, 1, 7 },
        { 7, 4, 7, 5, 7 }, { 7, 1, 1, 1, 1 }, { 7, 5, 7, 5, 7 },
        { 7, 5, 7, 1, 7 }, { 4, 4, 4, 4, 7 }, { 5, 5, 5, 5, 2 },
        { 5, 5, 7, 5, 5 }, { 4, 4, 4, 4, 7 }, { 0, 1, 2, 4, 0 },
        { 7, 4, 4, 4, 7 }, { 5, 5, 2, 5, 5 }, { 0, 2, 7, 2, 0 }
    };
    int index = 0;
    if (c >= '0' && c <= '9') index = c - '0';
    else if (c == 'L') index = 10;
    else if (c == 'V') index = 11;
    else if (c == 'H') index = 12;
    else if (c == 'P') index = 13;
    else if (c == '/') index = 14;
    else if (c == 'C') index = 15;
    else if (c == 'X') index = 16;
    else if (c == '+') index = 17;
    else return;
    // Render a compact 6x5 glyph: double-width pixels stay legible without
    // making the HUD and reward-screen lettering dominate the layout.
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col < 3; ++col)
            if (glyphs[index][row] & (1 << (2 - col)))
                fillRect(screen, x + col * 2, y + row, 2, 1, color);
}

static void drawHPLabel(u8* screen, int hp, int maxHP)
{
    const u16 color = RGB5(23, 29, 23);
    drawLevelChar(screen, 12, 40, 'H', color);
    drawLevelChar(screen, 20, 40, 'P', color);
    const int current = hp < 0 ? 0 : hp;
    drawLevelChar(screen, 28, 40, static_cast<char>('0' + (current / 100) % 10), color);
    drawLevelChar(screen, 36, 40, static_cast<char>('0' + (current / 10) % 10), color);
    drawLevelChar(screen, 44, 40, static_cast<char>('0' + current % 10), color);
    drawLevelChar(screen, 52, 40, '/', color);
    drawLevelChar(screen, 60, 40, static_cast<char>('0' + (maxHP / 100) % 10), color);
    drawLevelChar(screen, 68, 40, static_cast<char>('0' + (maxHP / 10) % 10), color);
    drawLevelChar(screen, 76, 40, static_cast<char>('0' + maxHP % 10), color);
}

static void drawChakraLabel(u8* screen, int chakra)
{
    const u16 color = RGB5(12, 24, 31);
    const int current = chakra < 0 ? 0 : (chakra > 100 ? 100 : chakra);
    drawLevelChar(screen, 104, 40, 'C', color);
    drawLevelChar(screen, 112, 40, static_cast<char>('0' + (current / 100) % 10), color);
    drawLevelChar(screen, 120, 40, static_cast<char>('0' + (current / 10) % 10), color);
    drawLevelChar(screen, 128, 40, static_cast<char>('0' + current % 10), color);
    drawLevelChar(screen, 136, 40, '/', color);
    drawLevelChar(screen, 144, 40, '1', color);
    drawLevelChar(screen, 152, 40, '0', color);
    drawLevelChar(screen, 160, 40, '0', color);
}

static void drawEnemyHPLabel(u8* screen, int hp, int maxHP)
{
    const u16 color = RGB5(31, 20, 18);
    const int current = hp < 0 ? 0 : hp;
    drawLevelChar(screen, 164, 28, 'H', color);
    drawLevelChar(screen, 172, 28, 'P', color);
    drawLevelChar(screen, 180, 28, static_cast<char>('0' + (current / 100) % 10), color);
    drawLevelChar(screen, 188, 28, static_cast<char>('0' + (current / 10) % 10), color);
    drawLevelChar(screen, 196, 28, static_cast<char>('0' + current % 10), color);
    drawLevelChar(screen, 204, 28, '/', color);
    drawLevelChar(screen, 212, 28, static_cast<char>('0' + (maxHP / 100) % 10), color);
    drawLevelChar(screen, 220, 28, static_cast<char>('0' + (maxHP / 10) % 10), color);
    drawLevelChar(screen, 228, 28, static_cast<char>('0' + maxHP % 10), color);
}

static void drawLevelLabel(u8* screen, int level)
{
    const u16 gold = RGB5(31, 22, 4);
    drawLevelChar(screen, 104, 32, 'L', gold);
    drawLevelChar(screen, 112, 32, 'V', gold);
    if (level >= 10) {
        drawLevelChar(screen, 120, 32, '1', gold);
        drawLevelChar(screen, 128, 32, '0', gold);
    } else {
        drawLevelChar(screen, 120, 32, static_cast<char>('0' + level), gold);
    }
}

static bool overlapsObstacle(int spriteX, int spriteY)
{
    const int x = spriteX + 9;
    const int y = spriteY + 12;
    for (int i = 0; i < obstacleCount; ++i) {
        if ((i == 1 && woodenBarrierDestroyed) || (i == 0 && firstRockDestroyed)) continue;
        const Obstacle& o = obstacles[i];
        if (x < o.x + o.w && x + 14 > o.x &&
            y < o.y + o.h && y + 16 > o.y) return true;
    }
    return false;
}

static bool overlapsEnemy(int spriteX, int spriteY, int enemyX, int enemyY)
{
    const int playerLeft = spriteX + 9;
    const int playerTop = spriteY + 12;
    const int playerRight = playerLeft + 14;
    const int playerBottom = playerTop + 16;
    const int enemyLeft = enemyX + 2;
    const int enemyTop = enemyY + 2;
    const int enemyRight = enemyX + 17;
    const int enemyBottom = enemyY + 25;
    return playerLeft < enemyRight && playerRight > enemyLeft &&
           playerTop < enemyBottom && playerBottom > enemyTop;
}

// Enemy body collision uses its visible torso/legs footprint, not the full sprite.
static bool enemyOverlapsObstacle(int enemyX, int enemyY)
{
    const int left = enemyX + 2;
    const int top = enemyY + 2;
    const int right = left + 15;
    const int bottom = top + 23;
    for (int i = 0; i < obstacleCount; ++i) {
        if ((i == 1 && woodenBarrierDestroyed) || (i == 0 && firstRockDestroyed)) continue;
        const Obstacle& o = obstacles[i];
        if (left < o.x + o.w && right > o.x &&
            top < o.y + o.h && bottom > o.y) return true;
    }
    return false;
}

static void drawObstacle(u8* screen, const Obstacle& o, bool isLog)
{
    if (isLog) {
        fillRect(screen, o.x, o.y + 2, o.w, o.h - 4, RGB5(12, 7, 3));
        fillRect(screen, o.x + 2, o.y, o.w - 4, o.h, RGB5(19, 11, 5));
        fillRect(screen, o.x + 5, o.y + 3, o.w - 10, 2, RGB5(24, 15, 7));
    } else {
        fillRect(screen, o.x + 3, o.y, o.w - 6, o.h, RGB5(10, 11, 12));
        fillRect(screen, o.x, o.y + 4, o.w, o.h - 8, RGB5(15, 16, 17));
        fillRect(screen, o.x + 5, o.y + 3, o.w - 10, 4, RGB5(21, 22, 23));
    }
}

static void drawBattlefield(u8* screen, int woodHits, int woodHitFlash, int breakTimer)
{
    fillRect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB5(5, 12, 6));
    fillRect(screen, 18, 22, 52, 28, RGB5(7, 15, 8));
    fillRect(screen, 166, 34, 54, 36, RGB5(7, 15, 8));
    fillRect(screen, 42, 112, 64, 26, RGB5(7, 15, 8));
    fillRect(screen, 0, 76, SCREEN_WIDTH, 8, RGB5(13, 10, 5));
    for (int i = 0; i < obstacleCount; ++i) {
        if ((i == 1 && woodenBarrierDestroyed) || (i == 0 && firstRockDestroyed)) continue;
        drawObstacle(screen, obstacles[i], i == 1);
    }
    if (woodenBarrierDestroyed && breakTimer > 0) {
        // Short-lived wooden splinters burst outward, then fall and fade.
        const int age = 24 - breakTimer;
        const int spread = age / 2;
        const u16 splinter = RGB5(25, 15, 6);
        fillRect(screen, 151 - spread, 91 + age, 5, 2, splinter);
        fillRect(screen, 163 - spread / 2, 88 + age / 2, 6, 2, RGB5(31, 21, 9));
        fillRect(screen, 177 + spread, 92 + age, 5, 2, splinter);
        fillRect(screen, 168 + spread / 2, 84 + age, 3, 3, RGB5(18, 10, 4));
        if (breakTimer > 16)
            fillRect(screen, 148, 90, 42, 2, RGB5(31, 25, 13));
    }
    if (firstRockDestroyed && rockBreakTimer > 0) {
        const int age = 20 - rockBreakTimer;
        const int spread = age / 2;
        const u16 dust = RGB5(19, 19, 18);
        fillRect(screen, 55 - spread, 50 + age / 2, 5, 3, dust);
        fillRect(screen, 66 + spread, 48 + age / 2, 6, 3, RGB5(24, 23, 21));
        fillRect(screen, 61 - spread / 2, 55 + age, 4, 2, RGB5(13, 13, 12));
        fillRect(screen, 70 + spread / 2, 53 + age, 4, 2, RGB5(17, 16, 15));
        if (rockBreakTimer > 14) fillRect(screen, 53, 48, 27, 2, RGB5(31, 29, 25));
    }
    if (!woodenBarrierDestroyed) {
        // Three small durability pips above the wooden barrier.
        for (int i = 0; i < 3; ++i)
            fillRect(screen, 155 + i * 7, 88, 4, 3,
                     i < woodHits ? RGB5(31, 8, 4) : RGB5(23, 18, 8));
        if (woodHits > 0) {
            fillRect(screen, 157, 98, 8, 1, RGB5(7, 3, 1));
            fillRect(screen, 168, 101, 7, 1, RGB5(7, 3, 1));
        }
        if (woodHitFlash > 0)
            fillRect(screen, 148, 92, 43, 2, RGB5(31, 24, 10));
    }
}

static void drawEnemy(u8* screen, int x, int y, int type, int animFrame = 0, bool attacking = false)
{
    const u16 body = type == 0 ? RGB5(8, 13, 19) :
                     (type == 1 ? RGB5(9, 22, 12) : RGB5(18, 5, 12));
    const u16 head = type == 0 ? RGB5(18, 18, 20) :
                     (type == 1 ? RGB5(15, 25, 12) : RGB5(25, 10, 13));
    const u16 highlight = type == 0 ? RGB5(25, 22, 18) :
                          (type == 1 ? RGB5(25, 31, 13) : RGB5(31, 24, 8));
    if (type >= 2) {
        const bool enraged = type == 3;
        if (enraged) {
            fillRect(screen, x - 2, y - 4, 22, 34, RGB5(31, 7, 2));
            fillRect(screen, x + 3, y - 6, 12, 4, RGB5(31, 25, 4));
        }
        fillRect(screen, x + 1, y + 1, 16, 25, enraged ? RGB5(31, 8, 2) : RGB5(22, 4, 8));
        fillRect(screen, x + 4, y - 2, 10, 5, enraged ? RGB5(31, 31, 10) : RGB5(31, 22, 4));
        fillRect(screen, x + 2, y + 7, 14, 15, enraged ? RGB5(28, 5, 3) : body);
        fillRect(screen, x + 5, y + 3, 8, 8, enraged ? RGB5(31, 15, 4) : head);
        fillRect(screen, x + 6, y + 5, 6, 3, enraged ? RGB5(31, 31, 18) : highlight);
        fillRect(screen, x + (attacking ? -5 : 1), y + 12, attacking ? 9 : 3, 8, enraged ? RGB5(31, 27, 4) : RGB5(31, 18, 4));
        fillRect(screen, x + 14, y + 12, attacking ? 9 : 3, 8, enraged ? RGB5(31, 27, 4) : RGB5(31, 18, 4));
        fillRect(screen, x + 3, y + 22, 5, 4, RGB5(3, 2, 5));
        fillRect(screen, x + 11, y + 22, 5, 4, RGB5(3, 2, 5));
        return;
    }
    fillRect(screen, x + 3, y + 5, 12, 17, RGB5(2, 3, 5));
    fillRect(screen, x + 5, y + 2, 8, 7, head);
    fillRect(screen, x + 6, y + 4, 6, 3, highlight);
    fillRect(screen, x + 4, y + 10, 10, 8, body);
    // Animated arms and feet make the shinobi look alive while patrolling.
    const int step = (animFrame & 1) ? 2 : 0;
    fillRect(screen, attacking ? x - 5 : x + 1, y + 11 + step, attacking ? 9 : 3, 7, body);
    fillRect(screen, x + 14, y + 11 + (2 - step), attacking ? 9 : 3, 7, body);
    fillRect(screen, x + 2 + step, y + 21, 5, 4, RGB5(2, 3, 5));
    fillRect(screen, x + 10 + (2 - step), y + 21, 5, 4, RGB5(2, 3, 5));
    if (type == 0) {
        fillRect(screen, x + 5, y + 8, 8, 2, RGB5(24, 24, 25));
        fillRect(screen, x + 7, y + 5, 2, 1, RGB5(31, 8, 6));
    } else {
        fillRect(screen, x + 5, y + 8, 8, 2, RGB5(21, 29, 12));
        fillRect(screen, x + 8, y + 9, 2, 5, RGB5(24, 31, 13));
    }
}

static bool nearRock(int px, int py)
{
    const int dx = (px + 16) - (obstacles[0].x + obstacles[0].w / 2);
    const int dy = (py + 16) - (obstacles[0].y + obstacles[0].h / 2);
    return dx > -34 && dx < 34 && dy > -30 && dy < 30;
}

static bool nearWoodBarrier(int px, int py)
{
    const int dx = (px + 16) - (obstacles[1].x + obstacles[1].w / 2);
    const int dy = (py + 16) - (obstacles[1].y + obstacles[1].h / 2);
    return dx > -34 && dx < 34 && dy > -30 && dy < 30;
}

static bool enemyNearby(int px, int py, int ex, int ey)
{
    const int dx = (px + 16) - (ex + 9);
    const int dy = (py + 16) - (ey + 12);
    return dx > -22 && dx < 22 && dy > -22 && dy < 22;
}

static bool enemyContactNearby(int px, int py, int ex, int ey)
{
    const int dx = (px + 16) - (ex + 9);
    const int dy = (py + 16) - (ey + 12);
    return dx > -30 && dx < 30 && dy > -30 && dy < 30;
}

static bool enemyEngageNearby(int px, int py, int ex, int ey)
{
    const int dx = (px + 16) - (ex + 9);
    const int dy = (py + 16) - (ey + 12);
    return dx > -22 && dx < 22 && dy > -22 && dy < 22;
}

static void drawNaruto(u8* screen, int x, int y, int frame)
{
    const u8* pixels = frame < 12 ? narutoFrames[frame] : narutoAttackFrames[frame - 12];
    for (int py = 0; py < 32; ++py) {
        for (int px = 0; px < 32; ++px) {
            const u8 colorIndex = pixels[py * 32 + px];
            if (colorIndex == 0) continue;
            const int screenX = x + px;
            const int screenY = y + py;
            if (screenX < 0 || screenX >= SCREEN_WIDTH ||
                screenY < 0 || screenY >= SCREEN_HEIGHT) continue;
            screen[screenY * SCREEN_WIDTH + screenX] = screenColorIndex(narutoPalette[colorIndex]);
        }
    }
}

// Battle-only renderer: scale the dedicated action poses to a 48x48 footprint.
// Exploration keeps its original 32x32 sprite and collision geometry.
static void drawNarutoBattle(u8* screen, int x, int y, int frame)
{
    const u8* pixels = frame < 12 ? narutoFrames[frame] : narutoAttackFrames[frame - 12];
    for (int py = 0; py < 48; ++py) {
        const int sourceY = (py * 32) / 48;
        for (int px = 0; px < 48; ++px) {
            const int sourceX = (px * 32) / 48;
            const u8 colorIndex = pixels[sourceY * 32 + sourceX];
            if (colorIndex == 0) continue;
            const int screenX = x + px;
            const int screenY = y + py;
            if (screenX < 0 || screenX >= SCREEN_WIDTH ||
                screenY < 0 || screenY >= SCREEN_HEIGHT) continue;
            screen[screenY * SCREEN_WIDTH + screenX] = screenColorIndex(narutoPalette[colorIndex]);
        }
    }
}

// Draw a persistent, round Rasengan orb over Naruto's extended hand.
// The layered circles and rotating highlights keep its shape readable on GBA.
static void drawRasenganOrb(u8* screen, int x, int y, int phase)
{
    const int radius = 7;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 > radius * radius) continue;
            u16 color = RGB5(5, 13, 28);
            if (d2 <= 36) color = RGB5(8, 20, 31);
            if (d2 <= 25) color = RGB5(13, 27, 31);
            if (d2 <= 12) color = RGB5(22, 30, 31);
            if (d2 <= 4) color = RGB5(31, 31, 31);
            screen[(y + dy) * SCREEN_WIDTH + (x + dx)] = screenColorIndex(color);
        }
    }
    // Two moving cyan glints suggest chakra rotating around the orb.
    const int p = phase & 3;
    const int gx = (p == 0 ? -3 : (p == 1 ? 1 : (p == 2 ? 3 : -1)));
    const int gy = (p == 0 ? -2 : (p == 1 ? -3 : (p == 2 ? 2 : 3)));
    fillRect(screen, x + gx, y + gy, 2, 2, RGB5(31, 31, 31));
    fillRect(screen, x - gx - 1, y - gy, 2, 1, RGB5(20, 29, 31));
}

// Dedicated 48x48 battle frames generated by tools/convert_sprite.py.
static void drawNarutoBattleAtlas(u8* screen, int x, int y, int frame)
{
    if (frame < 0) frame = 0;
    if (frame > 11) frame = 11;
    const u8* pixels = narutoBattleFrames[frame];
    for (int py = 0; py < 48; ++py) {
        for (int px = 0; px < 48; ++px) {
            const u8 colorIndex = pixels[py * 48 + px];
            if (colorIndex == 0) continue;
            const int screenX = x + px;
            const int screenY = y + py;
            if (screenX < 0 || screenX >= SCREEN_WIDTH ||
                screenY < 0 || screenY >= SCREEN_HEIGHT) continue;
            screen[screenY * SCREEN_WIDTH + screenX] = screenColorIndex(narutoBattlePalette[colorIndex]);
        }
    }
}

static void drawBattleScreen(u8* screen, int narutoX, int playerHP, int playerMaxHP,
                             int chakra, int xp, int level, int enemyHP, int enemyMaxHP,
                             int enemyType, int attackAnimTimer, bool dodging, bool enemyFlash,
                             int rasenganTimer, int battleJumpTimer, int enemyAttackWindupTimer, bool kuramaMode, bool bossWarning, bool bossPhase, bool bossFinisher)
{
    fillRect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB5(5, 7, 13));
    fillRect(screen, 0, 116, SCREEN_WIDTH, 44, RGB5(10, 12, 17));
    fillRect(screen, 0, 112, SCREEN_WIDTH, 4, RGB5(18, 17, 14));

    fillRect(screen, 12, 12, 92, 9, RGB5(2, 3, 4));
    fillRect(screen, 14, 14, 88, 5, RGB5(3, 23, 8));
    if (playerHP > 0)
        fillRect(screen, 14, 14, (88 * playerHP) / playerMaxHP, 5, RGB5(8, 29, 12));
    fillRect(screen, 136, 12, 92, 9, RGB5(2, 3, 4));
    fillRect(screen, 138, 14, 88, 5, RGB5(25, 3, 3));
    if (enemyHP > 0)
        fillRect(screen, 138, 14, (88 * enemyHP) / enemyMaxHP, 5, enemyType == 0 ? RGB5(31, 7, 5) : (enemyType == 1 ? RGB5(12, 29, 9) : RGB5(31, 20, 4)));
    drawEnemyHPLabel(screen, enemyHP, enemyMaxHP);

    fillRect(screen, 12, 24, 92, 7, RGB5(2, 3, 4));
    if (chakra > 0)
        fillRect(screen, 14, 26, (88 * chakra) / 100, 3, RGB5(7, 17, 31));

    fillRect(screen, 12, 34, 92, 5, RGB5(2, 3, 4));
    if (xp > 0)
        fillRect(screen, 14, 35, (88 * xp) / 100, 3, RGB5(31, 22, 4));
    for (int i = 0; i < level && i < 10; ++i)
        fillRect(screen, 110 + i * 7, 14, 4, 5, RGB5(31, 22, 4));
    drawLevelLabel(screen, level);
    drawHPLabel(screen, playerHP, playerMaxHP);
    drawChakraLabel(screen, chakra);

    const int jumpHeight = battleJumpTimer > 0 ? ((battleJumpTimer * (12 - battleJumpTimer) * 2) / 9) : 0;
    // Battle-only 48x48 atlas: walk frames 0-3, punch frames 4-7,
    // and Rasengan frames 8-11. Exploration sprites remain 32x32.
    const int punchFrame = attackAnimTimer >= 8 ? 4 :
                           (attackAnimTimer >= 6 ? 5 :
                           (attackAnimTimer >= 3 ? 6 : 7));
    const int rasenganFrame = rasenganTimer >= 8 ? 8 :
                              (rasenganTimer >= 6 ? 9 :
                              (rasenganTimer >= 3 ? 10 : 11));
    // Advance the walk cycle once per rendered frame, not per scanline.
    // REG_VCOUNT changes while the screen is being drawn and can cause tearing.
    static int walkAnimTick = 0;
    static int walkFrame = 0;
    if (++walkAnimTick >= 8) {
        walkAnimTick = 0;
        walkFrame = (walkFrame + 1) & 3;
    }
    const int battlePose = rasenganTimer > 0 ? rasenganFrame :
                           (attackAnimTimer > 0 ? punchFrame : walkFrame);
    const int battleSpriteX = narutoX - 8;
    const int battleSpriteY = 64 - jumpHeight;
    if (kuramaMode) {
        fillRect(screen, battleSpriteX + 8, 60 - jumpHeight, 32, 3, RGB5(31, 18, 2));
        fillRect(screen, battleSpriteX + 4, 70 - jumpHeight, 3, 36, RGB5(31, 13, 1));
        fillRect(screen, battleSpriteX + 41, 70 - jumpHeight, 3, 36, RGB5(31, 13, 1));
    }
    drawNarutoBattleAtlas(screen, battleSpriteX, battleSpriteY, battlePose);
    if (kuramaMode && attackAnimTimer > 3) {
        fillRect(screen, battleSpriteX + 44, 76 - jumpHeight, 4, 2, RGB5(31, 23, 4));
        fillRect(screen, battleSpriteX + 46, 94 - jumpHeight, 2, 2, RGB5(31, 13, 2));
    }
    if (battleJumpTimer > 0)
        fillRect(screen, battleSpriteX + 7, 111, 34, 2, RGB5(5, 7, 10));
    drawEnemy(screen, 178, 78, enemyType == 2 && bossPhase ? 3 : enemyType, 0, enemyAttackWindupTimer > 0);
    if (enemyAttackWindupTimer > 0) {
        const bool pulse = (enemyAttackWindupTimer / 3) & 1;
        fillRect(screen, 180, 68, 13, 3, pulse ? RGB5(31, 5, 3) : RGB5(31, 22, 4));
        fillRect(screen, 171, 86, 7, 3, RGB5(31, 10, 3));
        fillRect(screen, 166, 90, 6, 2, RGB5(31, 22, 5));
    }
    if (bossPhase) {
        fillRect(screen, 166, 68, 25, 3, RGB5(31, 8, 2));
        fillRect(screen, 170, 64, 17, 2, RGB5(31, 25, 4));
    }
    if (bossFinisher) {
        fillRect(screen, 163, 60, 30, 3, RGB5(31, 3, 2));
        fillRect(screen, 168, 56, 20, 3, RGB5(31, 24, 3));
    }
    if (attackAnimTimer > 0 && attackAnimTimer <= 3)
        fillRect(screen, narutoX + 38, 92, 4, 2, kuramaMode ? RGB5(31, 22, 4) : RGB5(26, 24, 15));
    if (dodging)
        fillRect(screen, narutoX + 3, 108, 24, 2, RGB5(10, 18, 31));
    if (enemyFlash)
        fillRect(screen, narutoX + 30, 83, 12, 18, RGB5(31, 5, 4));
    if (bossWarning) {
        fillRect(screen, 112, 108, 68, 4, RGB5(31, 3, 3));
        fillRect(screen, 120, 104, 52, 2, RGB5(31, 18, 4));
        fillRect(screen, 174, 72, 4, 36, RGB5(31, 5, 3));
    }

    if (enemyHP <= 0) {
        fillRect(screen, 78, 48, 84, 16, RGB5(4, 22, 8));
        fillRect(screen, 82, 52, 76, 8, RGB5(12, 31, 14));
    } else if (playerHP <= 0) {
        fillRect(screen, 78, 48, 84, 16, RGB5(22, 4, 4));
        fillRect(screen, 82, 52, 76, 8, RGB5(31, 8, 8));
    }
}

static void drawVictoryRewardScreen(u8* screen, int level, int xp,
                                    int playerMaxHP, bool leveledUp, int xpReward)
{
    fillRect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB5(3, 8, 8));
    fillRect(screen, 22, 24, 196, 112, RGB5(5, 17, 10));
    fillRect(screen, 26, 28, 188, 104, RGB5(8, 23, 13));
    fillRect(screen, 48, 39, 144, 3, RGB5(24, 27, 12));
    fillRect(screen, 48, 46, 144, 2, RGB5(24, 27, 12));

    const u16 gold = RGB5(31, 25, 8);
    const u16 white = RGB5(27, 29, 25);
    const u16 green = RGB5(12, 31, 16);
    fillRect(screen, 86, 34, 68, 4, gold);

    drawLevelChar(screen, 48, 58, 'X', white);
    drawLevelChar(screen, 56, 58, 'P', white);
    drawLevelChar(screen, 68, 58, '+', green);
    drawLevelChar(screen, 76, 58, static_cast<char>('0' + (xpReward / 100) % 10), green);
    drawLevelChar(screen, 84, 58, static_cast<char>('0' + (xpReward / 10) % 10), green);
    drawLevelChar(screen, 92, 58, static_cast<char>('0' + xpReward % 10), green);

    drawLevelChar(screen, 48, 76, 'X', white);
    drawLevelChar(screen, 56, 76, 'P', white);
    drawLevelChar(screen, 68, 76, static_cast<char>('0' + (xp / 100) % 10), white);
    drawLevelChar(screen, 76, 76, static_cast<char>('0' + (xp / 10) % 10), white);
    drawLevelChar(screen, 84, 76, static_cast<char>('0' + xp % 10), white);
    drawLevelChar(screen, 92, 76, '/', white);
    drawLevelChar(screen, 100, 76, '1', white);
    drawLevelChar(screen, 108, 76, '0', white);
    drawLevelChar(screen, 116, 76, '0', white);

    drawLevelChar(screen, 48, 94, 'L', gold);
    drawLevelChar(screen, 56, 94, 'V', gold);
    drawLevelChar(screen, 68, 94, static_cast<char>('0' + (level / 10) % 10), gold);
    drawLevelChar(screen, 76, 94, static_cast<char>('0' + level % 10), gold);

    drawLevelChar(screen, 132, 94, 'H', white);
    drawLevelChar(screen, 140, 94, 'P', white);
    drawLevelChar(screen, 148, 94, static_cast<char>('0' + (playerMaxHP / 100) % 10), white);
    drawLevelChar(screen, 156, 94, static_cast<char>('0' + (playerMaxHP / 10) % 10), white);
    drawLevelChar(screen, 164, 94, static_cast<char>('0' + playerMaxHP % 10), white);

    if (leveledUp) {
        fillRect(screen, 56, 108, 128, 3, RGB5(31, 22, 4));
        fillRect(screen, 56, 113, 128, 2, RGB5(31, 22, 4));
    } else {
        fillRect(screen, 72, 108, 96, 3, RGB5(9, 22, 12));
    }
}

int main()
{
    irqInit();
    irqEnable(IRQ_VBLANK);
    initializeScreenPalette();
    bool backPage = true;
    REG_DISPCNT = MODE_4 | BG2_ENABLE;
    u8* screen = beginBackPage(backPage);

    int playerX = 104;
    int playerY = 64;
    int walkTimer = 0;
    int walkFrame = 1;
    int facing = 0;
    int enemyX = 190;
    int enemyY = 66;
    int enemyPatrolDirection = 1;
    int enemyMoveTimer = 0;
    int enemyAnimFrame = 0;
    int enemyReengageCooldown = 0;
    int explorationJumpTimer = 0;
    int battleJumpTimer = 0;
    bool inBattle = false;

    int battleNarutoX = 28;
    int playerHP = 100;
    int playerMaxHP = 100;
    int explorationHP = 100;
    int contactDamageTimer = 0;
    int woodenBarrierHits = 0;
    int rockHits = 0;
    int woodAttackCooldown = 0;
    int woodHitFlash = 0;
    int xp = 0;
    int level = 1;
    bool kuramaUnlocked = false;
    loadProgress(level, xp, playerMaxHP, kuramaUnlocked);
    explorationHP = playerMaxHP;
    bool battleRewarded = false;
    bool leveledUpThisBattle = false;
    bool kuramaMode = false;
    int kuramaTimer = 0;
    int chakra = 100;
    int chakraRegenTimer = 0;
    int enemyHP = 100;
    int enemyMaxHP = 100;
    int enemyType = 0;
    int battlesWon = 0;
    int currentXPReward = 50;
    int rasenganTimer = 0;
    int attackCooldown = 0;
    int dodgeCooldown = 0;
    int enemyAttackTimer = 75;
    int enemyAttackWindupTimer = 0;
    int enemyAttackFlashTimer = 0;
    int attackFlashTimer = 0;
    int dodgeFlashTimer = 0;
    int bossSpecialTimer = 180;
    int bossWarningTimer = 0;

    while (true) {
        scanKeys();
        const u16 keys = keysHeld();
        const u16 pressed = keysDown();

        if (inBattle) {
            if (attackCooldown > 0) --attackCooldown;
            if (dodgeCooldown > 0) --dodgeCooldown;
            if (attackFlashTimer > 0) --attackFlashTimer;
            if (dodgeFlashTimer > 0) --dodgeFlashTimer;
            if (enemyAttackFlashTimer > 0) --enemyAttackFlashTimer;
            if (rasenganTimer > 0) --rasenganTimer;
            if (battleJumpTimer > 0) --battleJumpTimer;
            if (kuramaTimer > 0 && --kuramaTimer == 0) kuramaMode = false;
            if (++chakraRegenTimer >= 4) {
                chakraRegenTimer = 0;
                if (chakra < 100) ++chakra;
            }

            if ((pressed & KEY_UP) && battleJumpTimer == 0 && enemyHP > 0 && playerHP > 0)
                battleJumpTimer = 12;
            if ((pressed & KEY_B) && dodgeCooldown == 0 &&
                enemyHP > 0 && playerHP > 0) {
                battleNarutoX -= 32;
                if (battleNarutoX < 8) battleNarutoX = 8;
                dodgeCooldown = 24;
                dodgeFlashTimer = 14;
            }
            if (enemyHP > 0 && playerHP > 0) {
                if ((pressed & KEY_R) && kuramaUnlocked && !kuramaMode && chakra >= 50) {
                    chakra -= 50;
                    kuramaMode = true;
                    kuramaTimer = 300;
                }
                if (keys & KEY_LEFT) {
                    battleNarutoX -= 2;
                    if (battleNarutoX < 8) battleNarutoX = 8;
                }
                if (keys & KEY_RIGHT) {
                    battleNarutoX += 2;
                    if (battleNarutoX > 136) battleNarutoX = 136;
                }
                if ((pressed & KEY_A) && attackCooldown == 0 &&
                    battleNarutoX + 48 >= 178) {
                    enemyHP -= kuramaMode ? 20 : 15;
                    if (enemyHP < 0) enemyHP = 0;
                    attackCooldown = 14;
                    attackFlashTimer = 10;
                }
                if ((pressed & KEY_L) && chakra >= 35 && rasenganTimer == 0) {
                    chakra -= 35;
                    rasenganTimer = 10;
                    enemyHP -= kuramaMode ? 60 : 40;
                    if (enemyHP < 0) enemyHP = 0;
                }

                if (enemyAttackWindupTimer > 0) {
                    --enemyAttackWindupTimer;
                    if (enemyAttackWindupTimer == 0) {
                        if (dodgeFlashTimer == 0 && battleJumpTimer == 0) {
                            playerHP -= (enemyType == 0 ? 10 : (enemyType == 1 ? 14 : 20));
                            if (playerHP < 0) playerHP = 0;
                            enemyAttackFlashTimer = 8;
                        }
                        enemyAttackTimer = (enemyType == 0 ? 75 : (enemyType == 1 ? 60 : (enemyHP * 2 <= enemyMaxHP ? 30 : 45)));
                    }
                } else {
                    if (enemyAttackTimer > 0) --enemyAttackTimer;
                    if (enemyAttackTimer == 0) enemyAttackWindupTimer = 18;
                }

                if (enemyType == 2) {
                    const bool bossPhase = enemyHP * 2 <= enemyMaxHP;
                    const bool bossFinisher = enemyHP * 5 <= enemyMaxHP;
                    if (bossWarningTimer > 0) {
                        --bossWarningTimer;
                        if (bossWarningTimer == 0) {
                            if (dodgeFlashTimer == 0 && battleJumpTimer == 0) {
                                playerHP -= bossFinisher ? 55 : (bossPhase ? 40 : 30);
                                if (playerHP < 0) playerHP = 0;
                                enemyAttackFlashTimer = 12;
                            }
                            bossSpecialTimer = 180;
                        }
                    } else if (bossSpecialTimer > 0) {
                        --bossSpecialTimer;
                        if (bossSpecialTimer == 0)
                            bossWarningTimer = bossFinisher ? 24 : 30;
                    }
                }
            }

            if (enemyHP <= 0 && !battleRewarded) {
                battleRewarded = true;
                if (!kuramaUnlocked) kuramaUnlocked = true;
                ++battlesWon;
                currentXPReward = enemyType == 0 ? 50 : (enemyType == 1 ? 75 : 150);
                xp += currentXPReward;
                if (xp >= 100 && level < 10) {
                    xp -= 100;
                    ++level;
                    leveledUpThisBattle = true;
                    playerMaxHP += 10;
                    playerHP = playerMaxHP;
                }
                saveProgress(level, xp, playerMaxHP, kuramaUnlocked);
            }

            if ((enemyHP <= 0 || playerHP <= 0) && (pressed & KEY_B)) {
                inBattle = false;
                explorationHP = playerHP > 0 ? playerHP : playerMaxHP / 2;
                if (explorationHP < 1) explorationHP = 1;
                // Give the player room to resume exploration instead of instantly
                // triggering the next encounter while the defeated enemy is nearby.
                enemyX = playerX < 120 ? 208 : 150;
                enemyY = playerY < 64 ? 126 : 8;
                enemyMoveTimer = 0;
                enemyReengageCooldown = 90;
            }

            if (enemyHP <= 0) {
                drawVictoryRewardScreen(screen, level, xp, playerMaxHP, leveledUpThisBattle, currentXPReward);
            } else {
                drawBattleScreen(screen, battleNarutoX, playerHP, playerMaxHP, chakra, xp, level,
                                 enemyHP, enemyMaxHP, enemyType, attackFlashTimer, dodgeFlashTimer > 0,
                                 enemyAttackFlashTimer > 0, rasenganTimer, battleJumpTimer, enemyAttackWindupTimer, kuramaMode, bossWarningTimer > 0, enemyType == 2 && enemyHP * 2 <= enemyMaxHP, enemyType == 2 && enemyHP * 5 <= enemyMaxHP);
            }
            presentBackPage(backPage);
            backPage = !backPage;
            screen = beginBackPage(backPage);
            continue;
        }

        if (enemyReengageCooldown > 0) --enemyReengageCooldown;
        if (woodAttackCooldown > 0) --woodAttackCooldown;
        if (woodHitFlash > 0) --woodHitFlash;
        if (woodBreakTimer > 0) --woodBreakTimer;
        if (rockBreakTimer > 0) --rockBreakTimer;

        if (enemyReengageCooldown == 0 && enemyContactNearby(playerX, playerY, enemyX, enemyY) &&
            !enemyEngageNearby(playerX, playerY, enemyX, enemyY)) {
            if (contactDamageTimer > 0) --contactDamageTimer;
            if (contactDamageTimer == 0) {
                explorationHP -= 10;
                if (explorationHP < 1) explorationHP = 1;
                contactDamageTimer = 45;
            }
        } else {
            contactDamageTimer = 0;
        }

        if (enemyReengageCooldown == 0 && enemyEngageNearby(playerX, playerY, enemyX, enemyY)) {
            inBattle = true;
            battleNarutoX = 28;
            battleJumpTimer = 0;
            playerHP = explorationHP;
            battleRewarded = false;
            leveledUpThisBattle = false;
            kuramaMode = false;
            kuramaTimer = 0;
            chakra = 100;
            chakraRegenTimer = 0;
            enemyType = battlesWon % 3;
            enemyMaxHP = enemyType == 0 ? 100 : (enemyType == 1 ? 130 : 250);
            enemyHP = enemyMaxHP;
            rasenganTimer = 0;
            attackCooldown = 0;
            dodgeCooldown = 0;
            enemyAttackTimer = (enemyType == 0 ? 75 : (enemyType == 1 ? 60 : 45));
            enemyAttackWindupTimer = 0;
            enemyAttackFlashTimer = 0;
            attackFlashTimer = 0;
            dodgeFlashTimer = 0;
            bossSpecialTimer = 180;
            bossWarningTimer = 0;
            drawBattleScreen(screen, battleNarutoX, playerHP, playerMaxHP, chakra, xp, level,
                             enemyHP, enemyMaxHP, enemyType, false, false, false, 0, 0, 0, false, false, false, false);
            presentBackPage(backPage);
            backPage = !backPage;
            screen = beginBackPage(backPage);
            continue;
        }

        // Press A near a rock three times to break it apart, with a dust burst.
        if ((pressed & KEY_A) && woodAttackCooldown == 0 &&
            !firstRockDestroyed && nearRock(playerX, playerY)) {
            ++rockHits;
            woodAttackCooldown = 12;
            woodHitFlash = 5;
            if (rockHits >= 3) {
                firstRockDestroyed = true;
                rockBreakTimer = 20;
                rockHits = 0;
            }
        }

        // Press A near the wooden log three times to break it open.
        if ((pressed & KEY_A) && woodAttackCooldown == 0 &&
            !woodenBarrierDestroyed && nearWoodBarrier(playerX, playerY)) {
            ++woodenBarrierHits;
            woodAttackCooldown = 12;
            woodHitFlash = 5;
            if (woodenBarrierHits >= 3) {
                woodenBarrierDestroyed = true;
                woodBreakTimer = 24;
            }
        }

        if (explorationJumpTimer > 0) --explorationJumpTimer;
        if ((pressed & KEY_B) && explorationJumpTimer == 0)
            explorationJumpTimer = 12;

        // Enemy patrol/chase movement now checks collision on each axis.
        // It cannot pass through Naruto or the battlefield obstacles.
        if (++enemyMoveTimer >= 3) {
            enemyMoveTimer = 0;
            ++enemyAnimFrame;
            const int dx = playerX - enemyX;
            const int dy = playerY - enemyY;
            int moveX = 0;
            int moveY = 0;
            if (dx * dx + dy * dy < 80 * 80) {
                if (dx > 3) moveX = 3;
                else if (dx < -3) moveX = -3;
                if (dy > 3) moveY = 3;
                else if (dy < -3) moveY = -3;
            } else {
                moveX = enemyPatrolDirection * 2;
            }

            const int candidateX = enemyX + moveX;
            if (candidateX >= 150 && candidateX <= 214 &&
                !enemyOverlapsObstacle(candidateX, enemyY) &&
                !overlapsEnemy(playerX, playerY, candidateX, enemyY))
                enemyX = candidateX;
            else if (moveX != 0 && dx * dx + dy * dy >= 80 * 80)
                enemyPatrolDirection = -enemyPatrolDirection;

            const int candidateY = enemyY + moveY;
            if (candidateY >= 8 && candidateY <= 126 &&
                !enemyOverlapsObstacle(enemyX, candidateY) &&
                !overlapsEnemy(playerX, playerY, enemyX, candidateY))
                enemyY = candidateY;
        }

        int nextX = playerX;
        if (keys & KEY_LEFT)  { nextX -= 2; facing = 1; }
        if (keys & KEY_RIGHT) { nextX += 2; facing = 2; }
        if (nextX < 0) nextX = 0;
        if (nextX > SCREEN_WIDTH - 32) nextX = SCREEN_WIDTH - 32;
        if ((explorationJumpTimer > 0 || !overlapsObstacle(nextX, playerY)) &&
            !overlapsEnemy(nextX, playerY, enemyX, enemyY)) playerX = nextX;

        int nextY = playerY;
        if (keys & KEY_UP)   { nextY -= 2; facing = 3; }
        if (keys & KEY_DOWN) { nextY += 2; facing = 0; }
        if (nextY < 0) nextY = 0;
        if (nextY > SCREEN_HEIGHT - 32) nextY = SCREEN_HEIGHT - 32;
        if ((explorationJumpTimer > 0 || !overlapsObstacle(playerX, nextY)) &&
            !overlapsEnemy(playerX, nextY, enemyX, enemyY)) playerY = nextY;

        const bool moving = (keys & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) != 0;
        if (moving) {
            if (++walkTimer >= 4) {
                walkTimer = 0;
                walkFrame = (walkFrame + 1) % 3;
            }
        } else {
            walkTimer = 0;
            walkFrame = 1;
        }

        // All directional atlas rows use the same chronological walk-cycle order.
        // The right-facing pixels are mirrored by the converter; reversing the
        // frame order here makes Naruto appear to moonwalk.
        const int frame = facing * 3 + walkFrame;
        drawBattlefield(screen, woodenBarrierHits, woodHitFlash, woodBreakTimer);
        fillRect(screen, 8, 8, 66, 7, RGB5(1, 2, 2));
        fillRect(screen, 10, 10, 62, 3, RGB5(24, 3, 3));
        fillRect(screen, 10, 10, (62 * explorationHP) / playerMaxHP, 3, RGB5(8, 29, 12));
        const int explorationJumpHeight = explorationJumpTimer > 0 ? ((explorationJumpTimer * (12 - explorationJumpTimer) * 2) / 9) : 0;
        drawEnemy(screen, enemyX, enemyY, battlesWon % 3, enemyAnimFrame);
        if (enemyNearby(playerX, playerY, enemyX, enemyY))
            fillRect(screen, enemyX + 7, enemyY - 5, 4, 3, RGB5(31, 25, 3));
        drawNaruto(screen, playerX, playerY - explorationJumpHeight, frame);
        if (!woodenBarrierDestroyed && nearWoodBarrier(playerX, playerY))
            fillRect(screen, 155, 84, 25, 2, RGB5(31, 22, 4));
        if (!firstRockDestroyed && nearRock(playerX, playerY))
            fillRect(screen, 54, 34, 25, 2, RGB5(31, 22, 4));
        if (explorationJumpTimer > 0)
            fillRect(screen, playerX + 5, playerY + 29, 22, 2, RGB5(5, 7, 10));
        presentBackPage(backPage);
        backPage = !backPage;
        screen = beginBackPage(backPage);
    }
    return 0;
}

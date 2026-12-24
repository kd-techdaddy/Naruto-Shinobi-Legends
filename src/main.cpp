#include <gba.h>

// Naruto: Shinobi Legends - movement, collision, walk cycle, and facing direction.

struct Obstacle { int x; int y; int w; int h; };

static const Obstacle obstacles[] = {
    { 55, 40, 22, 18 },
    { 151, 96, 38, 10 },
    { 184, 24, 18, 20 }
};
static const int obstacleCount = sizeof(obstacles) / sizeof(obstacles[0]);

static void fillRect(u16* screen, int x, int y, int w, int h, u16 color)
{
    for (int py = y; py < y + h; ++py) {
        if (py < 0 || py >= SCREEN_HEIGHT) continue;
        for (int px = x; px < x + w; ++px) {
            if (px < 0 || px >= SCREEN_WIDTH) continue;
            screen[py * SCREEN_WIDTH + px] = color;
        }
    }
}

static bool overlapsObstacle(int x, int y)
{
    const int playerW = 14, playerH = 16;
    for (int i = 0; i < obstacleCount; ++i) {
        const Obstacle& o = obstacles[i];
        if (x < o.x + o.w && x + playerW > o.x &&
            y < o.y + o.h && y + playerH > o.y) return true;
    }
    return false;
}

static void drawObstacle(u16* screen, const Obstacle& o, bool isLog)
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

static void drawBattlefield(u16* screen)
{
    fillRect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB5(5, 12, 6));
    fillRect(screen, 18, 22, 52, 28, RGB5(7, 15, 8));
    fillRect(screen, 166, 34, 54, 36, RGB5(7, 15, 8));
    fillRect(screen, 42, 112, 64, 26, RGB5(7, 15, 8));
    fillRect(screen, 0, 76, SCREEN_WIDTH, 8, RGB5(13, 10, 5));
    for (int i = 0; i < obstacleCount; ++i)
        drawObstacle(screen, obstacles[i], i == 1);
}

// facing: 0 down, 1 up, 2 left, 3 right.
static void drawNaruto(u16* screen, int x, int y, int walkFrame, int facing)
{
    const u16 outline = RGB5(2, 3, 4);
    const u16 orange = RGB5(31, 13, 2);
    const u16 dark = RGB5(4, 5, 8);
    const u16 skin = RGB5(27, 18, 11);
    const u16 hair = RGB5(31, 25, 5);
    const u16 headband = RGB5(10, 13, 17);

    fillRect(screen, x + 2, y + 3, 10, 11, outline);
    fillRect(screen, x + 3, y + 5, 8, 8, orange);

    if (facing == 0) { // Facing down: face visible.
        fillRect(screen, x + 4, y + 1, 6, 5, outline);
        fillRect(screen, x + 5, y + 2, 4, 3, skin);
        fillRect(screen, x + 4, y, 2, 3, hair);
        fillRect(screen, x + 7, y - 1, 2, 4, hair);
        fillRect(screen, x + 10, y, 2, 3, hair);
        fillRect(screen, x + 5, y + 4, 4, 1, headband);
    } else if (facing == 1) { // Facing up: back of hair/head.
        fillRect(screen, x + 4, y, 7, 6, outline);
        fillRect(screen, x + 4, y - 1, 2, 3, hair);
        fillRect(screen, x + 7, y - 2, 2, 4, hair);
        fillRect(screen, x + 10, y - 1, 2, 3, hair);
        fillRect(screen, x + 5, y + 3, 5, 2, hair);
    } else { // Side-facing profile.
        fillRect(screen, x + 3, y + 1, 8, 5, outline);
        fillRect(screen, x + 5, y + 2, 5, 3, skin);
        fillRect(screen, x + 4, y, 2, 3, hair);
        fillRect(screen, x + 7, y - 1, 2, 4, hair);
        fillRect(screen, x + 10, y, 2, 3, hair);
        if (facing == 2) {
            fillRect(screen, x + 3, y + 3, 2, 1, headband);
            fillRect(screen, x + 4, y + 4, 1, 1, dark);
        } else {
            fillRect(screen, x + 9, y + 3, 2, 1, headband);
            fillRect(screen, x + 9, y + 4, 1, 1, dark);
        }
    }

    if (walkFrame == 0) {
        fillRect(screen, x + 4, y + 13, 2, 2, dark);
        fillRect(screen, x + 8, y + 13, 2, 2, dark);
    } else {
        fillRect(screen, x + 3, y + 13, 2, 2, dark);
        fillRect(screen, x + 9, y + 12, 2, 2, dark);
    }
}

int main()
{
    irqInit();
    irqEnable(IRQ_VBLANK);
    REG_DISPCNT = MODE_3 | BG2_ENABLE;
    u16* const screen = reinterpret_cast<u16*>(VRAM);

    int playerX = 113, playerY = 72;
    int walkTimer = 0, walkFrame = 0, facing = 0;

    while (true) {
        scanKeys();
        const u16 keys = keysHeld();
        int nextX = playerX, nextY = playerY;

        if (keys & KEY_LEFT)  { --nextX; facing = 2; }
        if (keys & KEY_RIGHT) { ++nextX; facing = 3; }
        if (nextX < 0) nextX = 0;
        if (nextX > SCREEN_WIDTH - 14) nextX = SCREEN_WIDTH - 14;
        if (!overlapsObstacle(nextX, playerY)) playerX = nextX;

        nextY = playerY;
        if (keys & KEY_UP)   { --nextY; facing = 1; }
        if (keys & KEY_DOWN) { ++nextY; facing = 0; }
        if (nextY < 1) nextY = 1;
        if (nextY > SCREEN_HEIGHT - 16) nextY = SCREEN_HEIGHT - 16;
        if (!overlapsObstacle(playerX, nextY)) playerY = nextY;

        const bool moving = (keys & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) != 0;
        if (moving) {
            if (++walkTimer >= 8) { walkTimer = 0; walkFrame ^= 1; }
        } else {
            walkTimer = 0;
            walkFrame = 0;
        }

        VBlankIntrWait();
        drawBattlefield(screen);
        drawNaruto(screen, playerX, playerY, walkFrame, facing);
    }
    return 0;
}

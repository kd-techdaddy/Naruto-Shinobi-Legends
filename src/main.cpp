#include <gba.h>

// Naruto: Shinobi Legends - first playable movement test.
// D-pad moves Naruto around a simple battlefield.

static void fillRect(u16* screen, int x, int y, int w, int h, u16 color)
{
    for (int py = y; py < y + h; ++py)
    {
        if (py < 0 || py >= SCREEN_HEIGHT) continue;
        for (int px = x; px < x + w; ++px)
        {
            if (px < 0 || px >= SCREEN_WIDTH) continue;
            screen[py * SCREEN_WIDTH + px] = color;
        }
    }
}

static void drawBattlefield(u16* screen)
{
    fillRect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB5(5, 12, 6));

    // Simple terrain patches to make movement easy to see.
    fillRect(screen, 18, 22, 52, 28, RGB5(7, 15, 8));
    fillRect(screen, 166, 34, 54, 36, RGB5(7, 15, 8));
    fillRect(screen, 42, 112, 64, 26, RGB5(7, 15, 8));

    // A small dirt path through the field.
    fillRect(screen, 0, 76, SCREEN_WIDTH, 8, RGB5(13, 10, 5));
}

static void drawNaruto(u16* screen, int x, int y)
{
    const u16 outline = RGB5(2, 3, 4);
    const u16 orange = RGB5(31, 13, 2);
    const u16 dark = RGB5(4, 5, 8);
    const u16 skin = RGB5(27, 18, 11);
    const u16 hair = RGB5(31, 25, 5);
    const u16 headband = RGB5(10, 13, 17);

    // Compact top-down placeholder character, 14 x 16 pixels.
    fillRect(screen, x + 2, y + 3, 10, 11, outline);
    fillRect(screen, x + 3, y + 5, 8, 8, orange);
    fillRect(screen, x + 4, y + 1, 6, 5, outline);
    fillRect(screen, x + 5, y + 2, 4, 3, skin);
    fillRect(screen, x + 4, y, 2, 3, hair);
    fillRect(screen, x + 7, y - 1, 2, 4, hair);
    fillRect(screen, x + 10, y, 2, 3, hair);
    fillRect(screen, x + 5, y + 4, 4, 1, headband);
    fillRect(screen, x + 4, y + 13, 2, 2, dark);
    fillRect(screen, x + 8, y + 13, 2, 2, dark);
}

int main()
{
    irqInit();
    irqEnable(IRQ_VBLANK);

    REG_DISPCNT = MODE_3 | BG2_ENABLE;
    u16* const screen = reinterpret_cast<u16*>(VRAM);

    int playerX = 113;
    int playerY = 72;

    while (true)
    {
        scanKeys();
        const u16 keys = keysHeld();

        if (keys & KEY_LEFT)  --playerX;
        if (keys & KEY_RIGHT) ++playerX;
        if (keys & KEY_UP)    --playerY;
        if (keys & KEY_DOWN)  ++playerY;

        // Keep the whole character inside the 240 x 160 screen.
        if (playerX < 0) playerX = 0;
        if (playerX > SCREEN_WIDTH - 14) playerX = SCREEN_WIDTH - 14;
        if (playerY < 1) playerY = 1;
        if (playerY > SCREEN_HEIGHT - 16) playerY = SCREEN_HEIGHT - 16;

        VBlankIntrWait();
        drawBattlefield(screen);
        drawNaruto(screen, playerX, playerY);
    }

    return 0;
}

#include <gba.h>

// Initial boot test for Naruto: Shinobi Legends.
// This placeholder confirms that the GBA program starts and displays a screen.
int main()
{
    irqInit();
    irqEnable(IRQ_VBLANK);

    REG_DISPCNT = MODE_3 | BG2_ENABLE;
    u16* const screen = reinterpret_cast<u16*>(VRAM);

    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; ++i)
    {
        screen[i] = RGB5(3, 5, 12);
    }

    while (true)
    {
        VBlankIntrWait();
    }

    return 0;
}

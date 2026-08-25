#include "snake.h"
#include "vga.h"
#include "keyboard.h"
#include "pit.h"
#include "ports.h"

#define SW 40
#define SH 18
#define OX 20
#define OY 3
#define MAXL 200

void snake_run(void) {
    int sx[MAXL], sy[MAXL];
    int len = 4;
    int dirx = 1, diry = 0;
    int foodx = 10, foody = 8;
    int score = 0;
    bool alive = true;

    for (int i = 0; i < len; i++) {
        sx[i] = 8 - i;
        sy[i] = 8;
    }

    vga_enable_status(true);
    keyboard_flush();

    while (alive) {
        vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
        vga_clear();
        vga_status("PROTON SNAKE  wasd/arrows  q=quit", "eat the *");

        uint8_t wall = vga_color(COLOR_WHITE, COLOR_BLUE);
        for (int x = 0; x < SW + 2; x++) {
            vga_put_at(OX - 1 + x, OY - 1, 219, wall);
            vga_put_at(OX - 1 + x, OY + SH, 219, wall);
        }
        for (int y = 0; y < SH; y++) {
            vga_put_at(OX - 1, OY + y, 219, wall);
            vga_put_at(OX + SW, OY + y, 219, wall);
        }

        vga_put_at(OX + foodx, OY + foody, '*',
                   vga_color(COLOR_YELLOW, COLOR_BLACK));

        for (int i = 0; i < len; i++) {
            uint8_t col = (i == 0)
                ? vga_color(COLOR_BLACK, COLOR_LIGHT_GREEN)
                : vga_color(COLOR_GREEN, COLOR_BLACK);
            vga_put_at(OX + sx[i], OY + sy[i], i == 0 ? '@' : 'o', col);
        }

        kprintf(""); /* keep compiler happy if unused later */
        vga_move(2, 1);
        vga_set_color(vga_color(COLOR_WHITE, COLOR_BLACK));
        kprintf("score=%d  length=%d", score, len);

        uint32_t start = pit_uptime_ms();
        while (pit_uptime_ms() - start < 140) {
            int k = keyboard_poll();
            if (k < 0) {
                cpu_halt();
                continue;
            }
            if (k == 'q' || k == 'Q' || k == 27) {
                alive = false;
                break;
            }
            if ((k == 'w' || k == KEY_UP) && diry != 1) {
                dirx = 0; diry = -1;
            } else if ((k == 's' || k == KEY_DOWN) && diry != -1) {
                dirx = 0; diry = 1;
            } else if ((k == 'a' || k == KEY_LEFT) && dirx != 1) {
                dirx = -1; diry = 0;
            } else if ((k == 'd' || k == KEY_RIGHT) && dirx != -1) {
                dirx = 1; diry = 0;
            }
        }
        if (!alive) {
            break;
        }

        int nx = sx[0] + dirx;
        int ny = sy[0] + diry;
        if (nx < 0 || ny < 0 || nx >= SW || ny >= SH) {
            break;
        }
        for (int i = 0; i < len; i++) {
            if (sx[i] == nx && sy[i] == ny) {
                alive = false;
            }
        }
        if (!alive) {
            break;
        }

        for (int i = len; i > 0; i--) {
            sx[i] = sx[i - 1];
            sy[i] = sy[i - 1];
        }
        sx[0] = nx;
        sy[0] = ny;

        if (nx == foodx && ny == foody) {
            if (len < MAXL - 1) {
                len++;
            }
            score += 10;
            foodx = (int)((pit_ticks() * 17u + (uint32_t)nx) % SW);
            foody = (int)((pit_ticks() * 13u + (uint32_t)ny) % SH);
        }
    }

    vga_set_color(vga_color(COLOR_LIGHT_RED, COLOR_BLACK));
    vga_move(OX, OY + SH / 2);
    kprintf(" GAME OVER  score=%d   press any key ", score);
    keyboard_flush();
    keyboard_getchar();
    vga_set_color(vga_color(COLOR_LIGHT_CYAN, COLOR_BLACK));
    vga_clear();
}

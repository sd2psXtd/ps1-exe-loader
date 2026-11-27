#include "gpu.h"
#include "platform.h"
static unsigned back_y;
int video_pal;
/* Compact, original 5x7 bitmap glyphs: rows, most significant bit at left. */
static const uint8_t glyphs[][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {0,0,0,31,0,0,0},{0,0,0,0,0,0,31},{0,4,4,0,4,4,0},
 {0,0,0,0,0,4,4},{0,4,4,0,4,4,8},{1,2,2,4,8,8,16},
 {16,8,8,4,2,2,1},{8,4,2,1,2,4,8},{2,4,8,16,8,4,2},
 {14,17,1,2,4,0,4},{4,4,4,4,4,0,4},{0,4,4,31,4,4,0},
 {0,0,31,0,31,0,0},{6,8,8,8,8,8,6},{12,2,2,2,2,2,12},
 {0,10,31,10,31,10,0},{0,21,14,31,14,21,0}
};
static const char punctuation[] = "-_:.;/\\><?!+=()#*";
static void gp(uint32_t word) {
    unsigned timeout = 10000000;
    while (!(GP1 & ((1u<<26) | (1u<<28)))) {
        /* Bit 26 denotes command readiness on hardware. MiSTer's bit 26 stays
           low for the complete primitive, while bit 28 exposes that its input
           FIFO can accept another word. Accept either safe readiness signal. */
        if (!--timeout) {
            GP1 = 0x01000000; /* Abort the current command and clear FIFO. */
            return;
        }
    }
    GP0 = word;
}
static void gpu_settle(void) {
    for (volatile unsigned i = 0; i < 4096; ++i) {}
}
static void video_mode(void) {
    GP1 = 0x08000001 | (video_pal ? 8 : 0); /* 320x240, 15-bit, noninterlaced */
    GP1 = 0x06000000 | (0xc60 << 12) | 0x260;
    GP1 = 0x07000000 | ((video_pal ? 0x123 : 0x100) << 10) | (video_pal ? 0x33 : 0x10);
}
void gpu_init(void) {
    /* Do not read GPUSTAT during a cold loader handoff.  The BIOS region byte
       is safe to inspect before configuring the GPU: European BIOSes use PAL. */
    video_pal = REG8(0xbfc7ff52) == 'E';
    GP1 = 0x00000000; /* Reset GPU. */
    gpu_settle();
    GP1 = 0x01000000; /* Reset command FIFO. */
    GP1 = 0x02000000; /* Acknowledge a stale GPU IRQ. */
    GP1 = 0x03000001; /* Keep display disabled while configuring it. */
    GP1 = 0x04000000; /* No DMA. */
    video_mode();
    back_y = 256;
    /* Use the same write-only path as mister-entry-test.exe before the first
       GPUSTAT poll. If later initialization stalls, this remains visible. */
    GP0 = 0x02ff00ff; /* Bright magenta startup checkpoint. */
    GP0 = 0x01000000; /* x=0, y=256 */
    GP0 = 0x00f00140; /* 320x240 */
    GP1 = 0x05000000 | (back_y << 10);
    GP1 = 0x03000000;
    gp(0xe1000400); /* Allow draw into displayed area; no dithering. */
    gp(0xe2000000); gp(0xe3000000);
    gp(0xe4000000 | 1023 | (511 << 10));
    gp(0xe5000000); gp(0xe6000000);
}
void video_set_mode(int pal) {
    video_pal = pal != 0;
    GP1 = 0x03000001;
    video_mode();
    GP1 = 0x05000000 | (back_y << 10);
    GP1 = 0x03000000;
}
void video_toggle(void) { video_set_mode(!video_pal); }
void gpu_upload_row(unsigned x, unsigned y, const uint8_t *data, unsigned bytes) {
    gp(0x01000000);                         /* clear the texture cache */
    gp(0xa0000000);
    gp(x | (y << 16));
    gp((bytes / 2) | (1u << 16));
    for (unsigned i = 0; i < bytes; i += 4)
        gp((uint32_t)data[i] | ((uint32_t)data[i + 1] << 8) |
           ((uint32_t)data[i + 2] << 16) | ((uint32_t)data[i + 3] << 24));
}
void rect(int x, int y, int w, int h, uint32_t color) {
    gp(0x60000000 | color);
    gp((unsigned)x | ((unsigned)(y + back_y) << 16));
    gp((unsigned)w | ((unsigned)h << 16));
}
void screen_begin(void) { rect(0, 0, 320, 240, 0x201810); }
void screen_end(void) {
    /* The GP0 FIFO preserves drawing order.  Do not gate the first visible
       frame on GPU IRQ delivery: some loaders leave that path masked or in
       an inherited state, which would keep the display disabled forever. */
    GP1 = 0x05000000 | (back_y << 10);
    GP1 = 0x03000000;
    back_y ^= 256;
}
static void character(int x, int y, char c, uint32_t color) {
    int idx = -1;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= '0' && c <= '9') idx = c - '0';
    else if (c >= 'A' && c <= 'Z') idx = c - 'A' + 10;
    else for (unsigned i = 0; punctuation[i]; ++i)
        if (punctuation[i] == c) { idx = 36 + i; break; }
    if (idx < 0) return;
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col)
            if (glyphs[idx][row] & (16 >> col)) rect(x+col, y+row, 1, 1, color);
}
void text(int x, int y, const char *s, uint32_t color) {
    int origin = x;
    while (*s) {
        if (*s == '\n') { x = origin; y += 10; }
        else { if (x <= 308) character(x, y, *s, color); x += 6; }
        ++s;
    }
}
void hex(int x, int y, unsigned n, unsigned digits, uint32_t color) {
    const char *chars = "0123456789ABCDEF";
    for (unsigned i = 0; i < digits; ++i)
        character(x + i*6, y, chars[(n >> ((digits-i-1)*4)) & 15], color);
}
void number(int x, int y, unsigned n, uint32_t color) {
    char digits[11];
    unsigned count = 0;
    do { digits[count++] = (char)('0' + n % 10); n /= 10; } while (n && count < sizeof(digits));
    while (count) {
        char s[2] = { digits[--count], 0 };
        text(x, y, s, color);
        x += 6;
    }
}
void icon(int x, int y, const uint8_t *h, const uint8_t *p) {
    for (unsigned i = 0; i < 256; ++i) {
        unsigned index = (p[i/2] >> ((i&1)*4)) & 15;
        unsigned c = h[96+index*2] | (h[97+index*2] << 8);
        if (c) rect(x+(i&15)*2, y+(i>>4)*2, 2, 2,
            ((c & 31)<<3) | (((c>>5)&31)<<11) | (((c>>10)&31)<<19));
    }
}
void icon_small(int x, int y, const uint8_t *palette, const uint8_t *pixels) {
    for (unsigned i = 0; i < 256; ++i) {
        unsigned index = (pixels[i/2] >> ((i&1)*4)) & 15;
        unsigned c = palette[index*2] | (palette[index*2+1] << 8);
        if (c) rect(x+(i&15), y+(i>>4), 1, 1,
            ((c & 31)<<3) | (((c>>5)&31)<<11) | (((c>>10)&31)<<19));
    }
}
void button(int x, int y, unsigned kind, uint32_t color) {
    if (kind == BUTTON_CROSS) {
        rect(x, y, 1, 1, color); rect(x+7, y, 1, 1, color);
        rect(x+1, y+1, 1, 1, color); rect(x+6, y+1, 1, 1, color);
        rect(x+2, y+2, 1, 1, color); rect(x+5, y+2, 1, 1, color);
        rect(x+3, y+3, 2, 2, color);
        rect(x+2, y+5, 1, 1, color); rect(x+5, y+5, 1, 1, color);
        rect(x+1, y+6, 1, 1, color); rect(x+6, y+6, 1, 1, color);
        rect(x, y+7, 1, 1, color); rect(x+7, y+7, 1, 1, color);
    } else if (kind == BUTTON_CIRCLE) {
        rect(x+2, y, 4, 1, color); rect(x+1, y+1, 1, 1, color);
        rect(x+6, y+1, 1, 1, color); rect(x, y+2, 1, 4, color);
        rect(x+7, y+2, 1, 4, color); rect(x+1, y+6, 1, 1, color);
        rect(x+6, y+6, 1, 1, color); rect(x+2, y+7, 4, 1, color);
    } else if (kind == BUTTON_SQUARE) {
        rect(x, y, 8, 1, color); rect(x, y+7, 8, 1, color);
        rect(x, y, 1, 8, color); rect(x+7, y, 1, 8, color);
    } else {
        rect(x+3, y, 2, 1, color); rect(x+2, y+1, 4, 1, color);
        rect(x+2, y+2, 1, 1, color); rect(x+5, y+2, 1, 1, color);
        rect(x+1, y+3, 1, 1, color); rect(x+6, y+3, 1, 1, color);
        rect(x+1, y+4, 1, 1, color); rect(x+6, y+4, 1, 1, color);
        rect(x, y+5, 1, 1, color); rect(x+7, y+5, 1, 1, color);
        rect(x, y+6, 1, 1, color); rect(x+7, y+6, 1, 1, color);
        rect(x, y+7, 8, 1, color);
    }
}

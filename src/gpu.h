#ifndef GPU_H
#define GPU_H
#include <stdint.h>
void gpu_init(void);
void screen_begin(void);
void screen_end(void);
void text(int x, int y, const char *s, uint32_t color);
void hex(int x, int y, unsigned n, unsigned digits, uint32_t color);
void number(int x, int y, unsigned n, uint32_t color);
void rect(int x, int y, int w, int h, uint32_t color);
void icon(int x, int y, const uint8_t *header, const uint8_t *pixels);
void icon_small(int x, int y, const uint8_t *palette, const uint8_t *pixels);
enum { BUTTON_CROSS, BUTTON_CIRCLE, BUTTON_SQUARE, BUTTON_TRIANGLE };
void button(int x, int y, unsigned kind, uint32_t color);
/* CPU -> VRAM copy of `bytes` (a multiple of 4) to (x, y), one row of
 * bytes / 2 halfwords; `data` needs no alignment. */
void gpu_upload_row(unsigned x, unsigned y, const uint8_t *data, unsigned bytes);
void video_set_mode(int pal);
void video_toggle(void);
extern int video_pal;
#define WHITE 0xeeeeee
#define CYAN 0xffdf55
#define GREY 0xaaaaaa
#define YELLOW 0x55eeff
#endif

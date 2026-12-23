/* stage viewer: view <game dir> <map no> <bg image> <camx> <camy> <out.ppm> - draws one wrapping tile layer */
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 7) { fprintf(stderr, "usage\n"); return 2; }
    char p[512]; snprintf(p, sizeof p, "%s/bmp.qda", argv[1]);
    if (qda_open(p)) { fprintf(stderr, "no qda\n"); return 1; }
    snprintf(p, sizeof p, "%s/map/%03d.map", argv[1], atoi(argv[2]));
    FILE *f = fopen(p, "rb"); if (!f) { fprintf(stderr, "no map\n"); return 1; }
    uint32_t hd[6]; if (fread(hd, 4, 6, f) != 6) return 1;
    int w = hd[0], h = hd[1], tw = hd[2], th = hd[3], cols = hd[4];
    uint16_t *t = malloc((size_t)w * h * 2); if (fread(t, 2, (size_t)w * h, f) != (size_t)w * h) return 1; fclose(f);
    Image *bg = qda_image(argv[3]); if (!bg) { fprintf(stderr, "no image\n"); return 1; }
    int cx = atoi(argv[4]), cy = atoi(argv[5]);
    gfx_clear(0);
    int pw = w * tw, ph = h * th;
    for (int sy = 0; sy < 240; sy += 1) {
        /* tile-wise to keep it simple */
    }
    for (int ty = -1; ty <= 240 / th + 1; ty++) for (int tx = -1; tx <= 320 / tw + 1; tx++) {
        int mx = (((cx / tw) + tx) % w + w) % w, my = (((cy / th) + ty) % h + h) % h;
        (void)pw; (void)ph;
        int ox = tx * tw - (((cx % tw) + tw) % tw), oy = ty * th - (((cy % th) + th) % th);
        int fl = 0; (void)fl;
        uint16_t id = t[my * w + mx];
        if (id == 0xffff) continue;
        gfx_blit(bg, (id % cols) * tw, (id / cols) * th, tw, th, ox, oy, 1);
    }
    return gfx_save_ppm(argv[6]) ? 1 : 0;
}

#include "vm.h"
#include <stdio.h>
#include <stdlib.h>

uint8_t *vm_mem;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

int vm_load_exe(const char *path)
{
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *e = malloc((size_t)n);
    if (!e || fread(e, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(e); return -1; }
    fclose(f);
    if (n < 0x200 || e[0] != 'M' || e[1] != 'Z') { free(e); return -2; }
    uint32_t pe = rd32(e + 0x3c);
    if (pe + 24 > (uint32_t)n || memcmp(e + pe, "PE\0\0", 4)) { free(e); return -2; }
    int ns = rd16(e + pe + 6); uint32_t so = pe + 24 + rd16(e + pe + 20), base = rd32(e + pe + 52);
    vm_mem = calloc(1, VM_END - VM_BASE);
    int got = 0;
    for (int i = 0; i < ns; i++) {
        const uint8_t *s = e + so + i * 40;
        if (memcmp(s, "DATA", 4)) continue;                 /* initialised data segment */
        uint32_t vsz = rd32(s + 8), va = base + rd32(s + 12), rsz = rd32(s + 16), ro = rd32(s + 20);
        if (va != VM_BASE || ro + rsz > (uint32_t)n) { free(e); return -3; }
        memcpy(vm_mem, e + ro, rsz < vsz ? rsz : vsz);
        got = 1;
    }
    free(e);
    return got ? 0 : -3;
}

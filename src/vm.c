#include "vm.h"
#include <stdio.h>
#include <stdlib.h>

uint8_t *vm_mem;
static uint32_t heap_next = VM_HEAP + 0x40000;   // heap 0x540000..0x5d0000   /* below that: fixed arrays (see game.h) */
static uint32_t tmp_next, tmp_lo, tmp_hi;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

int vm_load_exe(const char *path)
{
    FILE *f = ci_fopen(path, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *e = malloc((size_t)n);
    if (!e || fread(e, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(e); return -1; }
    fclose(f);
    if (n < 0x200 || e[0] != 'M' || e[1] != 'Z') { free(e); return -2; }
    if (n != 502784 && n != 502788) { free(e); return -4; }         /* the 1.01 release, Japanese or with the English patch */
    uint32_t pe = rd32(e + 0x3c);
    if (pe + 24 > (uint32_t)n || memcmp(e + pe, "PE\0\0", 4)) { free(e); return -2; }
    int ns = rd16(e + pe + 6); uint32_t so = pe + 24 + rd16(e + pe + 20), base = rd32(e + pe + 52);
    vm_mem = calloc(1, VM_END - VM_BASE);
    int got = 0;
    for (int i = 0; i < ns; i++) {
        const uint8_t *s = e + so + i * 40;
        int code = !memcmp(s, "CODE", 4), data = !memcmp(s, "DATA", 4);
        if (!code && !data) continue;                          /* code section: constants and text only, it is never run */
        uint32_t vsz = rd32(s + 8), va = base + rd32(s + 12), rsz = rd32(s + 16), ro = rd32(s + 20);
        if (va < VM_BASE || va + vsz > VM_END || ro + rsz > (uint32_t)n) { free(e); return -3; }
        memcpy(vm_mem + (va - VM_BASE), e + ro, rsz < vsz ? rsz : vsz);
        got |= code ? 1 : 2;
    }
    free(e);
    tmp_lo = tmp_next = 0x5d0000; tmp_hi = 0x5e0000;
    return got == 3 ? 0 : -3;
}

uint32_t vm_sp = 0x5e0000;      /* frames for address-taken locals of translated functions: 0x5e0000..0x5fd000 */
uint32_t vm_heap_used(void) { return heap_next - (VM_HEAP + 0x40000); }
uint32_t vm_alloc(uint32_t size)
{
    uint32_t a = heap_next; heap_next += (size + 15) & ~15u;
    if (heap_next > 0x5d0000) { fprintf(stderr, "vm heap exhausted\n"); exit(1); }
    return a;
}
static uint32_t put_str(uint32_t a, const char *s)
{
    uint32_t n = (uint32_t)strlen(s);
    Vi(a) = -1; Vi(a + 4) = (int32_t)n; memcpy(VMP(a + 8), s, n + 1);
    return a + 8;
}
uint32_t vm_str_new(const char *s) { return put_str(vm_alloc((uint32_t)strlen(s) + 9), s); }
uint32_t vm_tmp_str(const char *s)
{
    uint32_t need = ((uint32_t)strlen(s) + 9 + 15) & ~15u;
    if (tmp_next + need > tmp_hi) tmp_next = tmp_lo;
    uint32_t a = tmp_next; tmp_next += need; return put_str(a, s);
}
const char *lang_vm_string(uint32_t addr, const char *raw);
const char *vm_str(uint32_t a)
{
    if (!a) return NULL;
    const char *r = (const char *)VMP(a), *t = lang_vm_string(a, r);
    return t ? t : r;
}

/* the original reaches Delphi list objects through their virtual table; the only lists left in the translated code are
 * read-only string lists, which are not needed any more: kept as a stub */
int32_t vm_lcall(uint32_t self, int off, int32_t a, int32_t b) { (void)self; (void)off; (void)a; (void)b; return 0; }

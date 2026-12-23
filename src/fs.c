/* Akuji port: file access. Case-insensitive opening (the game folder may come from Windows with any capitalisation) and reading the
 * game straight out of the download zip. Nothing is unpacked to the card. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_BMP
#define STBI_SUPPORT_ZLIB
#include "third_party/stb_image.h"
#include "fs.h"

/* ---------- case-insensitive opening ---------- */
/* Resolve each path component against the directory listing, ignoring case. Components that do not exist are kept as given. */
static void resolve(const char *path, char *out, size_t cap)
{
    size_t o = 0; const char *p = path;
    if (*p == '/') { out[o++] = '/'; p++; }
    out[o] = 0;
    while (*p) {
        const char *e = strchr(p, '/'); size_t l = e ? (size_t)(e - p) : strlen(p);
        char comp[256]; if (l >= sizeof comp) l = sizeof comp - 1; memcpy(comp, p, l); comp[l] = 0;
        char cand[1024]; snprintf(cand, sizeof cand, "%s%s", out, comp);
        struct stat st;
        if (comp[0] && stat(cand, &st) && strcmp(comp, ".") && strcmp(comp, "..")) {
            DIR *d = opendir(o ? out : ".");
            if (d) { struct dirent *de;
                while ((de = readdir(d))) if (!strcasecmp(de->d_name, comp)) { snprintf(comp, sizeof comp, "%s", de->d_name); break; }
                closedir(d); }
        }
        size_t cl = strlen(comp);
        if (o + cl + 2 >= cap) break;
        memcpy(out + o, comp, cl); o += cl;
        if (e) { out[o++] = '/'; p = e + 1; } else p += l;
        out[o] = 0;
    }
}

/* ---------- zip ---------- */
typedef struct { char name[300]; long local, csize, usize; int method; } ZEnt;
static uint8_t *zbuf; static long zlen; static ZEnt *zents; static int nz;
static char zprefix[300];            /* folder inside the zip that holds akuji.exe, with trailing slash */
static char zroot[512];              /* the game root the rest of the program uses while the game is in a zip */

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int le16(const uint8_t *p) { return p[0] | p[1] << 8; }

static int zip_parse(const uint8_t *z, long n, ZEnt **ents, int *cnt)
{
    long e;
    for (e = n - 22; e >= 0 && e > n - 70000; e--) if (le32(z + e) == 0x06054b50u) break;
    if (e < 0 || le32(z + e) != 0x06054b50u) return -1;
    int nc = le16(z + e + 10); long p = (long)le32(z + e + 16);
    ZEnt *r = calloc((size_t)nc + 1, sizeof *r); int k = 0;
    for (int i = 0; i < nc && p + 46 <= n; i++) {
        int nl = le16(z + p + 28), xl = le16(z + p + 30), cl = le16(z + p + 32);
        if (p + 46 + nl > n) break;
        ZEnt *q = &r[k];
        q->method = le16(z + p + 10); q->csize = (long)le32(z + p + 20); q->usize = (long)le32(z + p + 24); q->local = (long)le32(z + p + 42);
        int l = nl < 299 ? nl : 299; memcpy(q->name, z + p + 46, (size_t)l); q->name[l] = 0;
        for (char *c = q->name; *c; c++) if (*c == '\\') *c = '/';
        if (l && q->name[l - 1] != '/') k++;                         /* skip folder entries */
        p += 46 + nl + xl + cl;
    }
    *ents = r; *cnt = k; return k ? 0 : -1;
}

/* the entry's bytes (new buffer); NULL when stored/deflated data is damaged or the method is unknown */
static uint8_t *zip_read(const uint8_t *z, long n, const ZEnt *q, long *outn)
{
    long lh = q->local; if (lh < 0 || lh + 30 > n || le32(z + lh) != 0x04034b50u) return NULL;
    long d = lh + 30 + le16(z + lh + 26) + le16(z + lh + 28);
    if (q->csize < 0 || d + q->csize > n) return NULL;
    if (q->method == 0) { uint8_t *o = malloc((size_t)q->csize + 1); if (!o) return NULL; memcpy(o, z + d, (size_t)q->csize); *outn = q->csize; return o; }
    if (q->method == 8) { int m = 0; uint8_t *o = (uint8_t *)stbi_zlib_decode_noheader_malloc((const char *)z + d, (int)q->csize, &m); if (o) *outn = m; return o; }
    return NULL;
}

static const char *base(const char *s) { const char *b = strrchr(s, '/'); return b ? b + 1 : s; }

static int zip_use(uint8_t *buf, long len, int depth)
{
    ZEnt *e; int c;
    if (zip_parse(buf, len, &e, &c)) { free(buf); return -1; }
    for (int i = 0; i < c; i++) if (!strcasecmp(base(e[i].name), "akuji.exe")) {
        int l = (int)(base(e[i].name) - e[i].name); memcpy(zprefix, e[i].name, (size_t)l); zprefix[l] = 0;
        free(zbuf); free(zents); zbuf = buf; zlen = len; zents = e; nz = c; return 0;
    }
    if (depth < 2)                                                  /* the original download is a zip of two zips */
        for (int i = 0; i < c; i++) {
            size_t l = strlen(e[i].name);
            if (l > 4 && !strcasecmp(e[i].name + l - 4, ".zip") && strncasecmp(base(e[i].name), "akuji-trans", 11)) {
                long n = 0; uint8_t *in = zip_read(buf, len, &e[i], &n);
                if (in && !zip_use(in, n, depth + 1)) { free(buf); free(e); return 0; }
            }
        }
    free(e); free(buf); return -1;
}

static int has_exe(const char *dir)
{
    char p[1100]; snprintf(p, sizeof p, "%s/akuji.exe", dir);
    FILE *f = ci_fopen(p, "rb"); if (!f) return 0; fclose(f); return 1;
}

static int is_dir(const char *p) { struct stat st; return !stat(p, &st) && S_ISDIR(st.st_mode); }

int fs_open_game(const char *dir, char *root, size_t cap)
{
    if (has_exe(dir)) { snprintf(root, cap, "%s", dir); return 0; }
    /* a folder inside it that holds the game (the download unpacked as it is) */
    DIR *d = opendir(dir);
    if (!d) return -1;
    struct dirent *de; char names[64][256]; int nn = 0;
    while ((de = readdir(d)) && nn < 64) if (de->d_name[0] != '.') snprintf(names[nn++], 256, "%s", de->d_name);
    closedir(d);
    for (int i = 0; i < nn; i++) {
        char p[1100]; snprintf(p, sizeof p, "%s/%s", dir, names[i]);
        if (is_dir(p) && has_exe(p)) { snprintf(root, cap, "%s", p); return 0; }
    }
    for (int i = 0; i < nn; i++) {                                  /* one level deeper: akuji/akuji_ver101 */
        char p[1100]; snprintf(p, sizeof p, "%s/%s", dir, names[i]);
        if (!is_dir(p)) continue;
        DIR *d2 = opendir(p); if (!d2) continue;
        while ((de = readdir(d2))) if (de->d_name[0] != '.') {
            char q[1400]; snprintf(q, sizeof q, "%s/%s", p, de->d_name);
            if (is_dir(q) && has_exe(q)) { closedir(d2); snprintf(root, cap, "%s", q); return 0; }
        }
        closedir(d2);
    }
    /* a zip */
    for (int i = 0; i < nn; i++) {
        size_t l = strlen(names[i]); if (l < 5 || strcasecmp(names[i] + l - 4, ".zip")) continue;
        char p[1100]; snprintf(p, sizeof p, "%s/%s", dir, names[i]);
        FILE *f = fopen(p, "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *b = n > 0 ? malloc((size_t)n) : NULL;
        if (b && fread(b, 1, (size_t)n, f) == (size_t)n) { fclose(f); if (!zip_use(b, n, 0)) { snprintf(zroot, sizeof zroot, "%s", dir); snprintf(root, cap, "%s", dir); fprintf(stderr, "akuji: reading the game from %s\n", names[i]); return 0; } }
        else { fclose(f); free(b); }
    }
    return -1;
}

/* read-only stream over a buffer that is freed on fclose */
typedef struct { uint8_t *b; size_t n, pos; } Mem;
static ssize_t mem_read(void *c, char *buf, size_t sz) { Mem *m = c; size_t r = m->n - m->pos; if (r > sz) r = sz; memcpy(buf, m->b + m->pos, r); m->pos += r; return (ssize_t)r; }
static int mem_seek(void *c, off64_t *off, int wh)
{
    Mem *m = c; off64_t np = wh == SEEK_SET ? *off : wh == SEEK_CUR ? (off64_t)m->pos + *off : (off64_t)m->n + *off;
    if (np < 0) return -1; if ((size_t)np > m->n) np = (off64_t)m->n; m->pos = (size_t)np; *off = np; return 0;
}
static int mem_close(void *c) { Mem *m = c; free(m->b); free(m); return 0; }

static FILE *zip_fopen(const char *rel)
{
    char want[600]; snprintf(want, sizeof want, "%s%s", zprefix, rel);
    for (int i = 0; i < nz; i++) if (!strcasecmp(zents[i].name, want)) {
        long n = 0; uint8_t *b = zip_read(zbuf, zlen, &zents[i], &n); if (!b) return NULL;
        Mem *m = calloc(1, sizeof *m); m->b = b; m->n = (size_t)n;
        cookie_io_functions_t io = { mem_read, NULL, mem_seek, mem_close };
        FILE *f = fopencookie(m, "r", io); if (!f) { free(b); free(m); } return f;
    }
    return NULL;
}

FILE *ci_fopen(const char *path, const char *mode)
{
    if (zbuf && mode[0] == 'r') {
        size_t l = strlen(zroot);
        if (!strncmp(path, zroot, l) && path[l] == '/') return zip_fopen(path + l + 1);
    }
    FILE *f = fopen(path, mode);
    if (f) return f;
    char r[1024]; resolve(path, r, sizeof r);
    return fopen(r, mode);
}

/* ---------- saves ---------- */
static char save_dir[512];
void fs_set_save_dir(const char *dir) { snprintf(save_dir, sizeof save_dir, "%s", dir); mkdir(dir, 0755); }
const char *fs_file_path(const char *name, const char *gamedir)
{
    static char p[1100];
    if (save_dir[0]) snprintf(p, sizeof p, "%s/%s", save_dir, name); else snprintf(p, sizeof p, "%s/data/%s", gamedir, name);
    return p;
}
const char *fs_save_path(const char *gamedir) { return fs_file_path("save.dat", gamedir); }

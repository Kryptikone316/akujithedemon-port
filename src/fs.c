/* Akuji port: case-insensitive file opening (the game folder may come from Windows with any capitalisation) */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include "fs.h"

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
        struct stat st; int found = 0;
        if (comp[0] && !stat(cand, &st)) found = 1;
        else if (comp[0] && strcmp(comp, ".") && strcmp(comp, "..")) {
            DIR *d = opendir(o ? out : ".");
            if (d) { struct dirent *de;
                while ((de = readdir(d))) if (!strcasecmp(de->d_name, comp)) { snprintf(comp, sizeof comp, "%s", de->d_name); found = 1; break; }
                closedir(d); }
        }
        (void)found;
        size_t cl = strlen(comp);
        if (o + cl + 2 >= cap) break;
        memcpy(out + o, comp, cl); o += cl;
        if (e) { out[o++] = '/'; p = e + 1; } else p += l;
        out[o] = 0;
    }
}

FILE *ci_fopen(const char *path, const char *mode)
{
    FILE *f = fopen(path, mode);
    if (f) return f;
    char r[1024]; resolve(path, r, sizeof r);
    return fopen(r, mode);
}

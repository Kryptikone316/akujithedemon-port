#ifndef FS_H
#define FS_H
#include <stdio.h>
FILE *ci_fopen(const char *path, const char *mode);   /* fopen that matches every path component without regard to case */
#endif

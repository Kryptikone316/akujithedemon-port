/* dump_types <akuji.exe> : print the object type table the engine reads from the exe */
#include "vm.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    if (argc < 2 || vm_load_exe(argv[1])) { fprintf(stderr, "cannot load exe\n"); return 1; }
    uint32_t t = vm_slot(0x46d364);
    printf("type table at %#x\n", t);
    for (int i = 0; i < 0x51; i++) {
        printf("%2d:", i);
        for (int k = 0; k < 18; k++) printf(" %d", vm_i32(t + i * 0x48 + k * 4));
        printf("\n");
    }
    return 0;
}

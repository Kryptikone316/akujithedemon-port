/* Akuji port: virtual address space that mirrors the original program's data segment.
 * The original keeps its tables and game state in one data segment (VA 0x468000..0x485000, partly initialised
 * constants). The engine reads the initialised part from the player's own akuji.exe at start-up, so the game's
 * tables are never shipped with the port. Game code that was translated from the original addresses state
 * through these macros using the original virtual addresses. */
#ifndef VM_H
#define VM_H
#include <stdint.h>
#include <string.h>

#define VM_BASE   0x468000u
#define VM_END    0x700000u            /* data segment, bss, and engine-allocated "heap" arrays above 0x500000 */
extern uint8_t *vm_mem;

int  vm_load_exe(const char *path);    /* 0 = ok */
static inline uint8_t *vm_ptr(uint32_t va) { return vm_mem + (va - VM_BASE); }
static inline int32_t  vm_i32(uint32_t va) { int32_t v; memcpy(&v, vm_ptr(va), 4); return v; }
static inline void     vm_set32(uint32_t va, int32_t v) { memcpy(vm_ptr(va), &v, 4); }
static inline uint8_t  vm_u8(uint32_t va) { return *vm_ptr(va); }
/* A global "PTR_DAT_xxxxxxxx" in the decompile = slot holding the address of the real variable. */
static inline uint32_t vm_slot(uint32_t slot) { return (uint32_t)vm_i32(slot); }
#endif

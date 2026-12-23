/* Akuji port: virtual address space that mirrors the original program's memory image.
 * The original keeps its tables and game state in one segment (VA 0x401000..0x485000: code, constants, data, bss, plus heap arrays
 * the engine allocates above 0x500000). The engine reads the initialised parts (constants, tables, text) from the player's own
 * akuji.exe at start-up, so none of the game's tables or text are shipped with the port. Game code translated from the original
 * addresses state through the V* accessors using the original virtual addresses. */
#ifndef VM_H
#define VM_H
#include <stdint.h>
#include <string.h>
#include "fs.h"

#define VM_BASE   0x401000u
#define VM_END    0x700000u
#define VM_HEAP   0x500000u            /* engine-allocated arrays live above this */
extern uint8_t *vm_mem;

int  vm_load_exe(const char *path);    /* 0 = ok */
uint32_t vm_alloc(uint32_t size);      /* zeroed, 16-byte aligned */
uint32_t vm_str_new(const char *s);    /* Delphi-style string: refcount -1, length, chars, NUL; returns address of the chars */
const char *vm_str(uint32_t a);        /* chars of a Delphi-style string (NULL for 0) */
uint32_t vm_tmp_str(const char *s);    /* same, from a ring of short-lived strings */

#define VMP(a)    (vm_mem + (uint32_t)(a) - VM_BASE)
#define Vi(a)     (*(int32_t *)VMP(a))
#define Vu(a)     (*(uint32_t *)VMP(a))
#define Vb(a)     (*(uint8_t *)VMP(a))
#define Vc(a)     (*(int8_t *)VMP(a))
#define Vs(a)     (*(int16_t *)VMP(a))
#define Vus(a)    (*(uint16_t *)VMP(a))
#define Vf(a)     (*(float *)VMP(a))
/* A global "PTR_DAT_xxxxxxxx" in the decompile = slot holding the address of the real variable. */
#define SL(slot)  ((uint32_t)Vi(slot))

static inline uint8_t *vm_ptr(uint32_t va) { return VMP(va); }
static inline int32_t  vm_i32(uint32_t va) { return Vi(va); }
static inline void     vm_set32(uint32_t va, int32_t v) { Vi(va) = v; }
static inline uint8_t  vm_u8(uint32_t va) { return Vb(va); }
static inline uint32_t vm_slot(uint32_t slot) { return (uint32_t)Vi(slot); }
#endif

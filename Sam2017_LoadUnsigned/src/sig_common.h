/* sig_common.h - types for Sam2017_LoadUnsigned.asi (2.2)
 *
 * Every patch site is located at run time by scanning the module's .text for a
 * byte signature (so the plugin is not tied to a particular build/checksum).
 * See patches.inc for the sites and Sam2017_LoadUnsigned.c for the scanner.
 */
#ifndef SIG_COMMON_H
#define SIG_COMMON_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef signed int         i32;
typedef signed long long   i64;
typedef __WCHAR_TYPE__     wchar_t;

/* How each located instruction is modified. */
enum {
    PK_MAIN_JMP32 = 0, /* test r15d,r15d ; jne rel32  ->  jmp rel32 (same target) + NOPs */
    PK_FLIP_JMP   = 1  /* je/jbe rel8 (74/76 xx) -> jmp rel8 (EB xx), same target        */
};

/* Which program a patch belongs to (matched by exe file name, not by build). */
#define SCOPE_EDITOR 1u   /* Sam2017_SeriousEditor*.exe */
#define SCOPE_GAME   2u   /* Sam2017_Unrestricted.exe   */

#define WC 0x100          /* wildcard marker for sig[] entries (>=0x100 = any byte) */

/* A single code change, located by a .text signature. sig[] holds one entry per
   byte: 0x00..0xFF is an exact byte, anything >= WC is a wildcard (a byte that
   moves between builds - a RIP displacement, a call/jump target). A patch is
   applied only if its signature matches EXACTLY ONE place; zero or several
   matches count as "not found" and abort the whole plugin. */
typedef struct Patch {
    const wchar_t *name;
    const u16     *sig;
    u32            sigLen;
    u32            patchOff;   /* offset of the modified instruction within a match */
    u32            patchLen;   /* bytes the patch writes / flushes                  */
    u8             kind;       /* PK_*                                              */
    u8             scope;      /* SCOPE_EDITOR | SCOPE_GAME                          */
} Patch;

#endif

/* pkg_types.h - the package of a feature, as its tools generate it (pkg_<Feature>.h) for asi_plugin.c.
   The generated header defines PKG_MAX_PATTERNS, PKG_MAX_BYTES and PKG_MAX_VALUES, includes this, then holds the
   packages (one for the editor, one for the game, or one of them). */
#pragma once
#define SIG_MAX_PATTERNS PKG_MAX_PATTERNS
#define SIG_MAX_BYTES PKG_MAX_BYTES
#include "sam2017_sig.h"
#include "sam2017_meta.h"

#define FLAG_PRE_CRT 1               /* must be applied before the program's static initializers run */
#define FIX_SELF64 0                 /* fixup: a 64-bit pointer into the image (+= where the image is - nominal) */
#define EXT_REL32 1                  /* reference: rel32 field = place + add - (address of the field) */
#define EXT_ABS64 2                  /* reference: 64-bit field = place + add */
#define PATCH_REL32 1                /* call/jmp (opcode) at site + its rel32: expected to go to a place, then to the image + target */
#define PATCH_ABS64 2                /* 64-bit value (a vtable entry): expected to be a place, then the image + target */
#define PATCH_BYTES 3                /* len bytes: expected old, then new */
/* the places not found by patterns (sam2017_meta.h SigDerived): PKG_META_* = SIG_D_* */
#define PKG_META_SINIT SIG_D_META_SINIT
#define PKG_META_STREAM SIG_D_META_STREAM
#define PKG_META_GLOBAL SIG_D_META_GLOBAL
#define PKG_META_FUNC SIG_D_META_FUNC
#define PKG_REL_AT SIG_D_REL_AT
#define PKG_QWORD_AT SIG_D_QWORD_AT
#define MAX_PATCHES 64

typedef struct { unsigned int off; unsigned char kind; unsigned short sym; long long add; } PkgExt;
typedef struct { unsigned int off; unsigned short sym; unsigned short n; } PkgFill;          /* n qwords of the program at sym into the image at off, where it holds 0 */
typedef SigCheck PkgCheck;               /* sym: the place */
typedef struct {
    unsigned char kind, opcode, len;
    unsigned short site; int siteOff;    /* the site: a place + siteOff */
    unsigned short expect;               /* PATCH_REL32 / PATCH_ABS64: the place it holds now */
    unsigned int target;                 /* offset in the image */
    unsigned char old[8], new_[8];       /* PATCH_BYTES */
    const char *what;
} PkgPatch;
typedef struct { unsigned short sym; unsigned int to; } PkgRedirect;   /* references to a place go to the image + to */
typedef struct { unsigned int off; unsigned char len, old[8], new_[8]; } PkgReplace;
typedef struct {
    unsigned short sym;                  /* the function of the program */
    unsigned int off, size;              /* where in the image, its size */
    const unsigned int *entries;         /* its function entries: begin, end (offsets in the function) */
    unsigned int nentries;
    const PkgRedirect *redirect; unsigned int nredirect;
    const PkgReplace *replace; unsigned int nreplace;
    const char *what;
} PkgClone;
typedef SigDerived PkgMeta;
typedef struct {
    int which;                           /* SIG_PROGRAM_EDITOR / SIG_PROGRAM_GAME */
    unsigned int flags;
    const SigPattern *patterns; unsigned int npatterns;
    const SigSymbol *symbols; unsigned int nsymbols;      /* the places found by patterns: values 0 .. nsymbols - 1 */
    const PkgMeta *meta; unsigned int nmeta;              /* the places found by type descriptions: values nsymbols .. */
    const unsigned char *blob; unsigned int total, code_size, pdata_off, n_pdata;
    unsigned long long nominal;
    const unsigned int *fix; unsigned int nfix;           /* (offset << 2) | FIX_SELF64 */
    const PkgExt *ext; unsigned int next;
    const PkgFill *fill; unsigned int nfill;
    const PkgClone *clone; unsigned int nclone;
    const PkgCheck *check; unsigned int ncheck;
    const PkgPatch *patch; unsigned int npatch;
} Package;

/* sam2017_sig.h - finds the places a plugin uses in the running program by the program's own code, not by its build.

   Each place is a symbol made by sigmaker.py: one or more byte patterns (hex, "??" = any byte), each made so that in
   every known build of the program it is found exactly once and leads to the place. In the running program every
   pattern of the plugin is looked for at once (one pass over the program's code, and one over its data if a pattern
   is a string); a symbol is found when its patterns are found exactly once in all. What a symbol gives:
     SIG_AT  : the address of the match + off
     SIG_REL : the target of the rel32 / RIP-relative displacement at match + off (the instruction ends at match + end)
     SIG_U8 / SIG_U16 / SIG_U32 : the value at match + off (a field of an instruction: a struct offset, a slot)
   A program updated with the same code around these places gives the same symbols; one whose code there changed has
   a symbol that is not found (or found more than once), and the plugin then changes nothing.

   Also here: hashes of the program's code and data that do not depend on where the build put things (sig_hash: the
   checks that the code a plugin relies on is the same code), which program this is (by the name of its file), and
   the message box.
   Freestanding (no C runtime); each plugin has its own copy, so the plugins stay independent of each other. The plugin
   defines SIG_MAX_PATTERNS and SIG_MAX_BYTES (enough for its table) before including it, and provides the Windows
   declarations of GetModuleHandleW, GetModuleFileNameW and GetProcAddress. */
#pragma once
#include "sam2017_x64.h"

/* ref: 0, or 1 + the index of a symbol found before it: then the pattern may match several times (a function made
   from a template, the same code as others), and the match whose rel32 / RIP-relative field at match + roff (its
   instruction ends at match + rend) leads to that symbol's value is the one that counts (told apart by what it
   refers to, e.g. a string) */
typedef struct SigPattern {
    const char *hex; unsigned short anchor; short off; unsigned char end;
    short roff; unsigned char rend; unsigned short ref;
} SigPattern;
typedef struct SigSymbol {
    const char *name;
    unsigned char kind, where;
    unsigned short first, n;            /* its patterns: first .. first + n - 1 */
    unsigned char optional;             /* only reported, not required */
} SigSymbol;
enum { SIG_AT, SIG_REL, SIG_U8, SIG_U16, SIG_U32 };
enum { SIG_CODE, SIG_DATA };

#ifndef SIG_MAX_PATTERNS
#define SIG_MAX_PATTERNS 512
#endif
#ifndef SIG_MAX_BYTES
#define SIG_MAX_BYTES 32768
#endif
#define SIG_NONE 0xFFFF
#define SIG_FN static __attribute__((unused))

/* ------------------------------------------------------------------ the program */
typedef struct SigRange { const unsigned char *a, *b; } SigRange;
static const unsigned char *g_sigBase;          /* the program's image */
static unsigned int g_sigSize;
static SigRange g_sigCode[8], g_sigData[8];
static int g_sigNumCode, g_sigNumData;
static unsigned long long g_sigImageBase;       /* its ImageBase (in memory: where it is) */
static const unsigned int *g_sigPdata;          /* its function table (.pdata): begin, end, unwind (RVAs) */
static unsigned int g_sigNumPdata;

/* the program's sections: executable ones (code) and initialized data (not .reloc/.pdata) */
SIG_FN int sig_image_init(const void *base)
{
    const unsigned char *b = (const unsigned char *)base, *nt, *sh;
    unsigned int i, nsec;
    g_sigBase = b;
    if (b[0] != 'M' || b[1] != 'Z') return 0;
    nt = b + *(const unsigned int *)(b + 0x3c);
    if (*(const unsigned int *)nt != 0x4550 || *(const unsigned short *)(nt + 24) != 0x20b) return 0;
    nsec = *(const unsigned short *)(nt + 6);
    g_sigSize = *(const unsigned int *)(nt + 24 + 56);
    g_sigImageBase = *(const unsigned long long *)(nt + 24 + 24);
    {
        unsigned int pd = *(const unsigned int *)(nt + 24 + 112 + 3 * 8), pds = *(const unsigned int *)(nt + 24 + 112 + 3 * 8 + 4);
        g_sigPdata = pd && pd + pds <= g_sigSize ? (const unsigned int *)(b + pd) : 0;
        g_sigNumPdata = g_sigPdata ? pds / 12 : 0;
    }
    sh = nt + 24 + *(const unsigned short *)(nt + 20);
    g_sigNumCode = g_sigNumData = 0;
    for (i = 0; i < nsec; i++, sh += 40) {
        unsigned int vs = *(const unsigned int *)(sh + 8), va = *(const unsigned int *)(sh + 12);
        unsigned int ch = *(const unsigned int *)(sh + 36);
        if (!vs || va + vs > g_sigSize) continue;
        if (ch & 0x20000000) {
            if (g_sigNumCode < 8) { g_sigCode[g_sigNumCode].a = b + va; g_sigCode[g_sigNumCode++].b = b + va + vs; }
        } else if ((ch & 0x40) && !(sh[0] == '.' && ((sh[1] == 'r' && sh[2] == 'e' && sh[3] == 'l') ||
                                                    (sh[1] == 'p' && sh[2] == 'd' && sh[3] == 'a')))) {
            if (g_sigNumData < 8) { g_sigData[g_sigNumData].a = b + va; g_sigData[g_sigNumData++].b = b + va + vs; }
        }
    }
    return g_sigNumCode > 0;
}
SIG_FN int sig_in_code(const void *p)
{
    for (int i = 0; i < g_sigNumCode; i++) if ((const unsigned char *)p >= g_sigCode[i].a && (const unsigned char *)p < g_sigCode[i].b) return 1;
    return 0;
}
SIG_FN int sig_in_image(const void *p)
{
    return (const unsigned char *)p >= g_sigBase && (const unsigned char *)p < g_sigBase + g_sigSize;
}

/* ------------------------------------------------------------------ the scan */
static unsigned char g_sigPat[SIG_MAX_BYTES], g_sigMask[SIG_MAX_BYTES];
static unsigned int g_sigStart[SIG_MAX_PATTERNS];
static unsigned short g_sigLen[SIG_MAX_PATTERNS], g_sigAnchor[SIG_MAX_PATTERNS], g_sigNext[SIG_MAX_PATTERNS];
static unsigned int g_sigKey[SIG_MAX_PATTERNS];
static unsigned char g_sigWhere[SIG_MAX_PATTERNS];
static unsigned int g_sigCount[SIG_MAX_PATTERNS];
static const unsigned char *g_sigFound[SIG_MAX_PATTERNS];
static unsigned short g_sigHead[65536];
static int g_sigNumPatterns;
/* the matches kept of the patterns with a ref (SIG_MAX_MULTI each, at most SIG_MAX_REFPATS such patterns) */
#ifndef SIG_MAX_MULTI
#define SIG_MAX_MULTI 64
#endif
#ifndef SIG_MAX_REFPATS
#define SIG_MAX_REFPATS 8
#endif
static const unsigned char *g_sigMulti[SIG_MAX_REFPATS][SIG_MAX_MULTI];
static unsigned short g_sigMultiOf[SIG_MAX_PATTERNS];   /* SIG_NONE, or its row of g_sigMulti */
static const unsigned long long *g_sigVal;               /* the values of the symbols found so far (sig_find_places) */

SIG_FN int sig_hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* the patterns as bytes and masks; 0 when the table does not fit or a pattern is malformed */
SIG_FN int sig_compile(const SigPattern *pats, int npat, const SigSymbol *syms, int nsym)
{
    unsigned int used = 0, nmulti = 0;
    int i, s;
    if (npat > SIG_MAX_PATTERNS) return 0;
    for (i = 0; i < 65536; i++) g_sigHead[i] = SIG_NONE;
    for (i = 0; i < npat; i++) {
        g_sigMultiOf[i] = SIG_NONE;
        if (pats[i].ref) {
            if (nmulti >= SIG_MAX_REFPATS) return 0;
            g_sigMultiOf[i] = (unsigned short)nmulti++;
        }
    }
    for (i = 0; i < npat; i++) g_sigWhere[i] = SIG_CODE;
    for (s = 0; s < nsym; s++)
        for (i = syms[s].first; i < syms[s].first + syms[s].n && i < npat; i++) g_sigWhere[i] = syms[s].where;
    for (i = 0; i < npat; i++) {
        const char *h = pats[i].hex;
        unsigned int n = 0;
        g_sigStart[i] = used;
        while (*h) {
            if (*h == ' ') { h++; continue; }
            if (used + n >= SIG_MAX_BYTES) return 0;
            if (h[0] == '?' && h[1] == '?') { g_sigPat[used + n] = 0; g_sigMask[used + n] = 0; }
            else {
                int hi = sig_hexval(h[0]), lo = sig_hexval(h[1]);
                if (hi < 0 || lo < 0) return 0;
                g_sigPat[used + n] = (unsigned char)(hi << 4 | lo);
                g_sigMask[used + n] = 0xFF;
            }
            n++;
            h += 2;
        }
        if (pats[i].anchor + 4 > n) return 0;
        for (unsigned int k = 0; k < 4; k++) if (!g_sigMask[used + pats[i].anchor + k]) return 0;
        g_sigLen[i] = (unsigned short)n;
        g_sigAnchor[i] = pats[i].anchor;
        {
            const unsigned char *a = g_sigPat + used + pats[i].anchor;
            unsigned int key = a[0] | a[1] << 8 | (unsigned int)a[2] << 16 | (unsigned int)a[3] << 24;
            g_sigKey[i] = key;
            g_sigNext[i] = g_sigHead[key & 0xFFFF];
            g_sigHead[key & 0xFFFF] = (unsigned short)i;
        }
        g_sigCount[i] = 0;
        g_sigFound[i] = 0;
        used += n;
    }
    g_sigNumPatterns = npat;
    return 1;
}

SIG_FN void sig_scan_range(const unsigned char *a, const unsigned char *b, unsigned char where)
{
    const unsigned char *p;
    if (b - a < 4) return;
    for (p = a; p + 4 <= b; p++) {
        unsigned short h = g_sigHead[*(const unsigned short *)p];
        if (h == SIG_NONE) continue;
        {
            unsigned int v = *(const unsigned int *)p;
            for (; h != SIG_NONE; h = g_sigNext[h]) {
                const unsigned char *s, *pat, *mask;
                unsigned int k, n;
                if (g_sigKey[h] != v || g_sigWhere[h] != where) continue;
                s = p - g_sigAnchor[h];
                n = g_sigLen[h];
                if (s < a || s + n > b) continue;
                pat = g_sigPat + g_sigStart[h];
                mask = g_sigMask + g_sigStart[h];
                for (k = 0; k < n; k++) if ((s[k] & mask[k]) != pat[k]) break;
                if (k == n) {
                    if (!g_sigCount[h]) g_sigFound[h] = s;
                    if (g_sigMultiOf[h] != SIG_NONE && g_sigCount[h] < SIG_MAX_MULTI) g_sigMulti[g_sigMultiOf[h]][g_sigCount[h]] = s;
                    if (g_sigCount[h] < 0xFFFFFFFF) g_sigCount[h]++;
                }
            }
        }
    }
}

/* looks for every pattern in the program (sig_image_init first) */
SIG_FN int sig_scan(const SigPattern *pats, int npat, const SigSymbol *syms, int nsym)
{
    int i, anyData = 0;
    if (!sig_compile(pats, npat, syms, nsym)) return 0;
    for (i = 0; i < npat; i++) anyData |= g_sigWhere[i] == SIG_DATA;
    for (i = 0; i < g_sigNumCode; i++) sig_scan_range(g_sigCode[i].a, g_sigCode[i].b, SIG_CODE);
    if (anyData) for (i = 0; i < g_sigNumData; i++) sig_scan_range(g_sigData[i].a, g_sigData[i].b, SIG_DATA);
    return 1;
}

/* a symbol's value after sig_scan: 1 and *value when found exactly once in all its patterns; else 0 and *matches */
SIG_FN int sig_value(const SigPattern *pats, const SigSymbol *sym, unsigned long long *value, unsigned int *matches)
{
    unsigned int total = 0, i, which = 0;
    const unsigned char *found = 0;
    for (i = sym->first; i < (unsigned int)sym->first + sym->n; i++) {
        if (pats[i].ref) {
            /* the matches that refer to the symbol it names (found before: g_sigVal) */
            unsigned int k;
            if (g_sigCount[i] > SIG_MAX_MULTI || !g_sigVal) { total += 2; continue; }
            for (k = 0; k < g_sigCount[i]; k++) {
                const unsigned char *m = g_sigMulti[g_sigMultiOf[i]][k];
                unsigned long long want = g_sigVal[pats[i].ref - 1];
                if (want && (unsigned long long)(m + pats[i].rend + *(const int *)(m + pats[i].roff)) == want) {
                    total++;
                    which = i;
                    found = m;
                }
            }
            continue;
        }
        total += g_sigCount[i];
        if (g_sigCount[i]) { which = i; found = g_sigFound[i]; }
    }
    if (matches) *matches = total;
    if (total != 1) return 0;
    {
        const unsigned char *s = found;
        const SigPattern *p = &pats[which];
        switch (sym->kind) {
        case SIG_AT: *value = (unsigned long long)(s + p->off); break;
        case SIG_REL: *value = (unsigned long long)(s + p->end + *(const int *)(s + p->off)); break;
        case SIG_U8: *value = s[p->off]; break;
        case SIG_U16: *value = *(const unsigned short *)(s + p->off); break;
        case SIG_U32: *value = *(const unsigned int *)(s + p->off); break;
        default: return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ functions and hashes */
/* the function (its .pdata entry) that holds p: 1 and [*begin, *end) */
SIG_FN int sig_function(const void *p, const unsigned char **begin, const unsigned char **end)
{
    unsigned int rva, lo = 0, hi = g_sigNumPdata;
    if (!sig_in_image(p) || !g_sigPdata) return 0;
    rva = (unsigned int)((const unsigned char *)p - g_sigBase);
    while (lo < hi) {                                   /* the last entry that begins at or before rva */
        unsigned int mid = (lo + hi) / 2;
        if (g_sigPdata[3 * mid] <= rva) lo = mid + 1; else hi = mid;
    }
    if (!lo || rva >= g_sigPdata[3 * (lo - 1) + 1]) return 0;
    *begin = g_sigBase + g_sigPdata[3 * (lo - 1)];
    *end = g_sigBase + g_sigPdata[3 * (lo - 1) + 1];
    return 1;
}

/* a part of a checked region left out of its hash (offsets from the region): bytes that a plugin of the set changes
   (its own changes, or those of another plugin installed with it) or a mod may have changed by hand */
#ifndef SIG_MAX_HOLES
#define SIG_MAX_HOLES 4
#endif
typedef struct { unsigned int off, len; } SigHole;
/* the end of the hole that holds q (holes relative to base), or 0 */
SIG_FN const unsigned char *sig_hole_end(const unsigned char *q, const unsigned char *base, const SigHole *holes,
                                         unsigned int nholes)
{
    unsigned int i;
    for (i = 0; i < nholes; i++)
        if (q >= base + holes[i].off && q < base + holes[i].off + holes[i].len) return base + holes[i].off + holes[i].len;
    return 0;
}

#define SIG_FNV_INIT 0xcbf29ce484222325ULL
#define SIG_FNV(h, c) (((h) ^ (unsigned char)(c)) * 0x100000001b3ULL)

/* FNV-1a 64 of the code [p, p + len) with the fields that differ between builds of the same code taken as zero: the
   32-bit displacements of calls, jumps and RIP-relative operands, image-relative 32-bit displacements and absolute
   64-bit image addresses - the same fields the patterns mask. The instructions are decoded from the start of the
   function that holds p (or from p, in a function without an entry). A function's jump tables (after its code, which
   refers to them as [reg*4 + table]) are not decoded: their entries that point into the function are taken as zero.
   The holes (offsets from p) are taken as zero and not decoded: the decoding goes on after each. 0 if the code cannot
   be decoded. */
SIG_FN int sig_code_hash_h(const unsigned char *p, unsigned int len, const SigHole *holes, unsigned int nholes,
                           unsigned long long *hash)
{
    const unsigned char *a, *fb, *fe, *e = p + len, *tab, *he;
    unsigned long long h = SIG_FNV_INIT;
    if (!sig_function(p, &fb, &fe)) fb = p;
    /* where its code ends: the first of the tables its code refers to after itself */
    tab = e;
    for (a = fb; a < tab;) {
        insn_t d;
        int L;
        if ((he = sig_hole_end(a, p, holes, nholes)) != 0) { a = he; continue; }
        L = x64_decode(a, 15, &d);
        if (!L) return 0;
        if (d.disp_off >= 0 && d.disp_size == 4 && !d.rip_rel) {
            unsigned int v = *(const unsigned int *)(a + d.disp_off);
            if (v < g_sigSize && g_sigBase + v >= a + L && g_sigBase + v < tab) tab = g_sigBase + v;
        }
        a += L;
    }
    for (a = fb; a < e && a < tab;) {
        insn_t d;
        int L, k;
        if ((he = sig_hole_end(a, p, holes, nholes)) != 0) {
            for (; a < he; a++) if (a >= p && a < e) h = SIG_FNV(h, 0);
            continue;
        }
        L = x64_decode(a, 15, &d);
        if (!L) return 0;
        for (k = 0; k < L; k++) {
            const unsigned char *q = a + k;
            int zero = 0;
            if (q < p || q >= e) continue;
            if (d.rel_off >= 0 && d.rel_size == 4 && k >= d.rel_off && k < d.rel_off + 4) zero = 1;
            if (d.disp_off >= 0 && d.disp_size == 4 && k >= d.disp_off && k < d.disp_off + 4) {
                unsigned int v = *(const unsigned int *)(a + d.disp_off);
                if (d.rip_rel || (v >= 0x10000 && v < g_sigSize)) zero = 1;
            }
            if (d.imm_off >= 0 && d.imm_size == 8 && k >= d.imm_off && k < d.imm_off + 8) {
                unsigned long long v = *(const unsigned long long *)(a + d.imm_off);
                if (v >= g_sigImageBase && v < g_sigImageBase + g_sigSize) zero = 1;
            }
            if (sig_hole_end(q, p, holes, nholes)) zero = 1;
            h = SIG_FNV(h, zero ? 0 : *q);
        }
        a += L;
    }
    /* its tables: 4 bytes at a time, an entry that points into the function taken as zero */
    for (; a < e; a += 4) {
        unsigned int v = a + 4 <= g_sigBase + g_sigSize ? *(const unsigned int *)a : 0;
        int k, zero = g_sigBase + v >= fb && g_sigBase + v < tab;
        for (k = 0; k < 4; k++)
            if (a + k >= p && a + k < e) h = SIG_FNV(h, zero || sig_hole_end(a + k, p, holes, nholes) ? 0 : a[k]);
    }
    *hash = h;
    return 1;
}
SIG_FN int sig_code_hash(const unsigned char *p, unsigned int len, unsigned long long *hash)
{
    return sig_code_hash_h(p, len, 0, 0, hash);
}

/* FNV-1a 64 of the data [p, p + len) with its addresses taken as zero (the aligned 64-bit values that point into
   the program), and its holes */
SIG_FN int sig_data_hash_h(const unsigned char *p, unsigned int len, const SigHole *holes, unsigned int nholes,
                           unsigned long long *hash)
{
    unsigned long long h = SIG_FNV_INIT;
    unsigned int k = 0;
    while (k < len) {
        const unsigned char *q = p + k;
        if (sig_hole_end(q, p, holes, nholes)) { h = SIG_FNV(h, 0); k++; continue; }
        if (!((q - g_sigBase) & 7) && k + 8 <= len) {
            unsigned long long v = *(const unsigned long long *)q;
            if (v >= g_sigImageBase && v < g_sigImageBase + g_sigSize) {
                int j;
                for (j = 0; j < 8; j++) h = SIG_FNV(h, 0);
                k += 8;
                continue;
            }
        }
        h = SIG_FNV(h, *q);
        k++;
    }
    *hash = h;
    return 1;
}
SIG_FN int sig_data_hash(const unsigned char *p, unsigned int len, unsigned long long *hash)
{
    return sig_data_hash_h(p, len, 0, 0, hash);
}

/* the hash of [p, p + len), code or data by where it is */
SIG_FN int sig_hash_h(const unsigned char *p, unsigned int len, const SigHole *holes, unsigned int nholes,
                      unsigned long long *hash)
{
    if (!sig_in_image(p) || !sig_in_image(p + len - 1)) return 0;
    return sig_in_code(p) ? sig_code_hash_h(p, len, holes, nholes, hash) : sig_data_hash_h(p, len, holes, nholes, hash);
}
SIG_FN int sig_hash(const unsigned char *p, unsigned int len, unsigned long long *hash)
{
    return sig_hash_h(p, len, 0, 0, hash);
}

/* a check of the code or data at a place: one of its alternatives (offset from the place, length, hash) must hold -
   the same code as in one of the known builds (made by sigmaker.py function_check / region_check) */
typedef struct { int off; unsigned int len; unsigned long long hash; unsigned int nholes; SigHole hole[SIG_MAX_HOLES]; } SigCheckAlt;
typedef struct { int sym; unsigned int nalt; SigCheckAlt alt[4]; const char *what; } SigCheck;
SIG_FN int sig_check(const SigCheck *c, const unsigned char *place, unsigned long long *hash)
{
    unsigned int k;
    *hash = 0;
    for (k = 0; k < c->nalt; k++) {
        const SigCheckAlt *x = &c->alt[k];
        unsigned long long h = 0;
        if (sig_hash_h(place + x->off, x->len, x->hole, x->nholes, &h) && h == x->hash) { *hash = h; return 1; }
        if (!k) *hash = h;
    }
    return 0;
}

/* ------------------------------------------------------------------ which program */
enum { SIG_PROGRAM_OTHER, SIG_PROGRAM_EDITOR, SIG_PROGRAM_GAME };
SIG_FN int sig_name_is(const unsigned short *w, const char *a)
{
    for (; *w && *a; w++, a++) {
        unsigned short c = *w, d = (unsigned char)*a;
        if (c >= 'A' && c <= 'Z') c += 32;
        if (d >= 'A' && d <= 'Z') d += 32;
        if (c != d) return 0;
    }
    return *w == 0 && *a == 0;
}
/* the program, by the name of its file: Sam2017_SeriousEditor.exe or Sam2017_Unrestricted.exe (case ignored); any
   other program is not one the plugins are for */
SIG_FN int sig_program(void)
{
    static unsigned short path[1024];
    const unsigned short *name = path, *p;
    unsigned int n = GetModuleFileNameW(0, (void *)path, 1024);
    if (!n || n >= 1024) return SIG_PROGRAM_OTHER;
    for (p = path; *p; p++) if (*p == '\\' || *p == '/') name = p + 1;
    if (sig_name_is(name, "Sam2017_SeriousEditor.exe")) return SIG_PROGRAM_EDITOR;
    if (sig_name_is(name, "Sam2017_Unrestricted.exe")) return SIG_PROGRAM_GAME;
    return SIG_PROGRAM_OTHER;
}

/* ------------------------------------------------------------------ the message box (user32 is loaded by the program) */
typedef int (__attribute__((ms_abi)) *SigMessageBoxW)(void *, const unsigned short *, const unsigned short *, unsigned int);
SIG_FN void sig_message_box(const unsigned short *title, const unsigned short *text)
{
    void *u = (void *)GetModuleHandleW((const void *)L"user32.dll");
    SigMessageBoxW mb = u ? (SigMessageBoxW)(void *)GetProcAddress(u, "MessageBoxW") : 0;
    if (mb) mb(0, text, title, 0x30 /* MB_ICONWARNING */ | 0x10000 /* MB_SETFOREGROUND */ | 0x40000 /* MB_TOPMOST */);
}

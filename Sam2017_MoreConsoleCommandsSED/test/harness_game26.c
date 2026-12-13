/*
 * Test harness for Sam2017_MoreConsoleCommandsSED.asi (Linux x86-64).
 *
 * Written for Sam2017_SeriousEditor.exe of 7 June 2019 (the addresses below); build.sh makes the
 * harnesses for the editor of 19 November 2026 and for the game (Sam2017_Unrestricted.exe) of both
 * builds from this file, with the addresses of addr_2026.txt / addr_game2019.txt / addr_game2026.txt
 * (apply_map.py) and, for the game, HARNESS_GAME defined: the game has no editor command handler, no
 * codename mode, no res_bSaveInTextFormat. What the plugin must find and use in each build (its call
 * sites, the console variables, the strings it points at...) comes from exe_expect.h (made by
 * ../tools/gen_expect.py from the analysis of each build), for the build whose identity matches the
 * mapped exe: the plugin itself does not know builds, it finds those in the running program.
 *
 * Maps the real exe image at its fixed base 0x140000000, loads the plugin DLL with a fake kernel32,
 * calls its DllMain, then executes the program's own code paths that reach what the plugin changed:
 *   - the Core module initialization (0x140D28510) -> RegisterDeclarations, then the symbols it made,
 *     cvar assignment, the console's script write handler, and the program's own cvar saving to /
 *     loading from its .ini (file stream faked); daDumpAtlases() through its symbol;
 *   - the editor startup's call that fetches CommandHandler.Global (0x140160FE8), with the editor's
 *     real command handler and RegisterCommand/RegisterShortcut (mode realcmd) or with recording fakes
 *     (mode full), and the command "Code name" on made-up and on the program's own registered types,
 *     with the redirected calls that start walks of whole object trees (stand-ins for the walks, the
 *     real name getter and child enumeration);
 *   - the world saving's choice (0x140BDD058) with res_bSaveInTextFormat 0, 1, 2.
 * Program imports are trap stubs (reported by name) unless emulated below.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <asm/prctl.h>
#include <setjmp.h>

#define MSABI __attribute__((ms_abi))
typedef uint16_t WCHAR;
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef long long s64;
#include <wchar.h>
#include "exe_expect.h"                 /* what each build has, from the analysis of each (../tools/gen_expect.py): what the
                                           plugin, which finds it in the running program, must have found and done */
static const ExeBuild *B;              /* the mapped exe's build */
#define AT(rva) ((u64)(EXE_BASE + (u64)(rva)))

#define EXE_BASE 0x140000000ULL

static u8 *g_exe = (u8 *)EXE_BASE;
#ifdef HARNESS_GAME
#define EXE_FILE    "Sam2017_Unrestricted.exe"
#define EDITOR_ONLY 0                    /* k_cvars: no code in the game reads the variable */
#define NSITES_EXP  3                    /* call redirects: the Core, decapitator and testing declarations */
#define INI_NAME    "the game's .ini"
#define INI_PATH    "C:\\Games\\Serious Sam Fusion 2017\\Content\\SeriousSam2017\\Sam2017.ini"
#else
#define EXE_FILE    "Sam2017_SeriousEditor.exe"
#define EDITOR_ONLY 1
#define NSITES_EXP  17                   /* Core, decapitator and testing declarations, editor commands, 7 developer-flag
                                            calls and the Rendering menu's, the 5 calls that start a walk of a whole
                                            object tree */
#define INI_NAME    "SeriousEditor.ini"
#define INI_PATH    "C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\SeriousEditor.ini"
#endif
static u32 g_exeSize;
static u8 *g_plugin;
static u32 g_pluginSize;
static const char *g_mode = "full";
static int g_failures;

#define CHECK(cond, ...) do { if (cond) { printf("  ok   "); } else { printf("  FAIL "); g_failures++; } \
                              printf(__VA_ARGS__); printf("\n"); } while (0)

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static void *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END); *size = ftell(f); fseek(f, 0, SEEK_SET);
    void *p = malloc(*size);
    if (fread(p, 1, *size, f) != *size) { perror("fread"); exit(2); }
    fclose(f);
    return p;
}

static void wstr_to_utf8(const WCHAR *w, char *out, size_t cap)
{
    size_t n = 0;
    if (!w) { snprintf(out, cap, "(null)"); return; }
    while (*w && n + 4 < cap) {
        u32 c = *w++;
        if (c < 0x80) out[n++] = (char)c;
        else if (c < 0x800) { out[n++] = 0xC0 | (c >> 6); out[n++] = 0x80 | (c & 63); }
        else { out[n++] = 0xE0 | (c >> 12); out[n++] = 0x80 | ((c >> 6) & 63); out[n++] = 0x80 | (c & 63); }
    }
    out[n] = 0;
}

static size_t wlen(const WCHAR *w) { size_t n = 0; while (w[n]) n++; return n; }

static void utf8_to_w(const char *s, WCHAR *out, size_t cap)
{
    size_t n = 0;
    while (*s && n + 1 < cap) out[n++] = (u8)*s++;
    out[n] = 0;
}

/* ------------------------------------------------------------------ */
/* PE mapping                                                          */
/* ------------------------------------------------------------------ */

static u32 pe_nt(const u8 *b) { return *(const u32 *)(b + 0x3C); }

static void map_image(const u8 *file, u8 *base, u32 *sizeOut)
{
    u32 nt = pe_nt(file);
    u16 nsec = *(const u16 *)(file + nt + 6);
    u16 optsz = *(const u16 *)(file + nt + 20);
    u32 sizeOfImage = *(const u32 *)(file + nt + 24 + 56);
    u32 sizeOfHeaders = *(const u32 *)(file + nt + 24 + 60);
    memcpy(base, file, sizeOfHeaders);
    const u8 *sh = file + nt + 24 + optsz;
    for (int i = 0; i < nsec; i++) {
        u32 vsz = *(const u32 *)(sh + 40 * i + 8), rva = *(const u32 *)(sh + 40 * i + 12);
        u32 rsz = *(const u32 *)(sh + 40 * i + 16), raw = *(const u32 *)(sh + 40 * i + 20);
        u32 n = rsz < vsz ? rsz : vsz;
        if (vsz == 0) n = rsz;
        memcpy(base + rva, file + raw, n);
    }
    *sizeOut = sizeOfImage;
}

static u32 dir_rva(const u8 *base, int idx, u32 *size)
{
    u32 nt = pe_nt(base);
    const u8 *opt = base + nt + 24;
    if (size) *size = *(const u32 *)(opt + 112 + 8 * idx + 4);
    return *(const u32 *)(opt + 112 + 8 * idx);
}

typedef void *(*ImportResolver)(const char *dll, const char *fn, int index);

static void resolve_imports(u8 *base, ImportResolver resolve)
{
    u32 rva = dir_rva(base, 1, 0);
    int index = 0;
    for (u8 *d = base + rva; ; d += 20) {
        u32 ilt = *(u32 *)d, name = *(u32 *)(d + 12), iat = *(u32 *)(d + 16);
        if (!ilt && !name && !iat) break;
        const char *dll = (const char *)base + name;
        u64 *thunk = (u64 *)(base + (ilt ? ilt : iat));
        u64 *slot = (u64 *)(base + iat);
        for (int k = 0; thunk[k]; k++, index++) {
            static char ord[32];
            const char *fn;
            if (thunk[k] >> 63) { snprintf(ord, sizeof ord, "#%u", (unsigned)(thunk[k] & 0xFFFF)); fn = ord; }
            else fn = (const char *)base + (u32)thunk[k] + 2;
            slot[k] = (u64)resolve(dll, fn, index);
        }
    }
}

static void apply_relocs2(u8 *base, s64 delta)
{
    u32 size, rva = dir_rva(base, 5, &size);
    u8 *p = base + rva, *end = p + size;
    while (p < end) {
        u32 page = *(u32 *)p, bsz = *(u32 *)(p + 4);
        if (!bsz) break;
        for (u32 i = 8; i < bsz; i += 2) {
            u16 e = *(u16 *)(p + i);
            if ((e >> 12) == 10) *(u64 *)(base + page + (e & 0xFFF)) += (u64)delta;
            else if ((e >> 12) != 0) { printf("unsupported reloc type %d\n", e >> 12); exit(2); }
        }
        p += bsz;
    }
}

/* ------------------------------------------------------------------ */
/* Editor imports: traps + the few emulated functions                  */
/* ------------------------------------------------------------------ */

static const char *g_impName[1024];
static u8 *g_thunks;

MSABI static void trap_report(int idx, u64 ret)
{
    printf("TRAP: the editor called import %s from %#lx (not emulated by the harness)\n", g_impName[idx], ret);
    fflush(stdout);
    _exit(3);
}

static u32 g_lastError;
static void *g_tlsValues[64];
static int g_tlsNext = 1;
MSABI static u32 e_GetCurrentThreadId(void) { return 1; }
MSABI static u32 e_GetCurrentProcessId(void) { return 2; }
MSABI static void e_NopCS(void *cs) { (void)cs; }
MSABI static int e_TryEnterCS(void *cs) { (void)cs; return 1; }
MSABI static int e_InitCSSpin(void *cs, u32 spin) { (void)cs; (void)spin; return 1; }
MSABI static u32 e_TlsAlloc(void) { return g_tlsNext++; }
MSABI static void *e_TlsGetValue(u32 i) { return i < 64 ? g_tlsValues[i] : 0; }
MSABI static int e_TlsSetValue(u32 i, void *v) { if (i < 64) g_tlsValues[i] = v; return 1; }
MSABI static void *e_GetProcessHeap(void) { return (void *)1; }
MSABI static void *e_HeapAlloc(void *h, u32 f, size_t n) { (void)h; return (f & 8) ? calloc(1, n ? n : 1) : malloc(n ? n : 1); }
MSABI static int e_HeapFree(void *h, u32 f, void *p) { (void)h; (void)f; free(p); return 1; }
MSABI static void *e_HeapReAlloc(void *h, u32 f, void *p, size_t n) { (void)h; (void)f; return realloc(p, n); }
MSABI static u32 e_GetLastError(void) { return g_lastError; }
MSABI static void e_SetLastError(u32 e) { g_lastError = e; }
MSABI static void e_Sleep(u32 ms) { (void)ms; }
MSABI static int e_SwitchToThread(void) { return 0; }
MSABI static int e_QPC(s64 *v) { static s64 t = 1000; *v = (t += 1000); return 1; }
MSABI static int e_QPF(s64 *v) { *v = 10000000; return 1; }
MSABI static u32 e_GetTickCount(void) { return 12345; }
MSABI static void e_GetSystemTimeAsFileTime(u64 *ft) { *ft = 132000000000000000ULL; }
MSABI static int e_SystemTimeToFileTime(const void *st, u64 *ft) { (void)st; *ft = 129000000000000000ULL; return 1; }
MSABI static int e_IsDebuggerPresent(void) { return 0; }
MSABI static void e_OutputDebugStringA(const char *s) { printf("[editor debug] %s", s); }
MSABI static void e_OutputDebugStringW(const WCHAR *s) { char b[2048]; wstr_to_utf8(s, b, sizeof b); printf("[editor debug] %s", b); }

static void *editor_import(const char *dll, const char *fn, int index)
{
    static const struct { const char *name; void *fn; } emu[] = {
        { "GetCurrentThreadId", (void *)e_GetCurrentThreadId },
        { "GetCurrentProcessId", (void *)e_GetCurrentProcessId },
        { "EnterCriticalSection", (void *)e_NopCS }, { "LeaveCriticalSection", (void *)e_NopCS },
        { "InitializeCriticalSection", (void *)e_NopCS }, { "DeleteCriticalSection", (void *)e_NopCS },
        { "TryEnterCriticalSection", (void *)e_TryEnterCS },
        { "InitializeCriticalSectionAndSpinCount", (void *)e_InitCSSpin },
        { "TlsAlloc", (void *)e_TlsAlloc }, { "TlsGetValue", (void *)e_TlsGetValue }, { "TlsSetValue", (void *)e_TlsSetValue },
        { "GetProcessHeap", (void *)e_GetProcessHeap }, { "HeapAlloc", (void *)e_HeapAlloc },
        { "HeapFree", (void *)e_HeapFree }, { "HeapReAlloc", (void *)e_HeapReAlloc },
        { "GetLastError", (void *)e_GetLastError }, { "SetLastError", (void *)e_SetLastError },
        { "Sleep", (void *)e_Sleep }, { "SwitchToThread", (void *)e_SwitchToThread },
        { "QueryPerformanceCounter", (void *)e_QPC }, { "QueryPerformanceFrequency", (void *)e_QPF },
        { "GetTickCount", (void *)e_GetTickCount }, { "GetSystemTimeAsFileTime", (void *)e_GetSystemTimeAsFileTime },
        { "SystemTimeToFileTime", (void *)e_SystemTimeToFileTime }, { "IsDebuggerPresent", (void *)e_IsDebuggerPresent },
        { "OutputDebugStringA", (void *)e_OutputDebugStringA }, { "OutputDebugStringW", (void *)e_OutputDebugStringW },
    };
    (void)dll;
    for (size_t i = 0; i < sizeof emu / sizeof emu[0]; i++)
        if (!strcmp(fn, emu[i].name)) return emu[i].fn;
    g_impName[index] = strdup(fn);
    u8 *t = g_thunks + 32 * index;
    t[0] = 0xB9; *(u32 *)(t + 1) = (u32)index;               /* mov ecx, index */
    t[5] = 0x48; t[6] = 0x8B; t[7] = 0x14; t[8] = 0x24;        /* mov rdx, [rsp] */
    t[9] = 0x48; t[10] = 0xB8; *(u64 *)(t + 11) = (u64)trap_report; /* movabs rax, trap_report */
    t[19] = 0xFF; t[20] = 0xE0;                                /* jmp rax */
    return t;
}

/* ------------------------------------------------------------------ */
/* Engine memory manager stand-ins (malloc with a size header)         */
/* ------------------------------------------------------------------ */

#define HDR_MAGIC 0xA110CA7EULL
static long g_liveAllocs;
static void *fa_alloc(size_t n) { u64 *p = malloc(n + 16); p[0] = n; p[1] = HDR_MAGIC; g_liveAllocs++; return p + 2; }
static void fa_free(void *q)
{
    if (!q) return;
    u64 *p = (u64 *)q - 2;
    if (p[1] != HDR_MAGIC) return;   /* not from these stand-ins (CRT path): leak it */
    p[1] = 0; g_liveAllocs--; free(p);
}
static size_t fa_size(void *q) { return q ? ((u64 *)q)[-2] : 0; }
MSABI static void *m_alloc_tag(int n, void *tag) { (void)tag; return fa_alloc((size_t)(unsigned)n); }
MSABI static void *m_alloc3(int n, int x, void *tag) { (void)x; (void)tag; return fa_alloc((size_t)(unsigned)n); }
MSABI static void *m_alloc_flags(size_t n, int flags) { (void)flags; return fa_alloc(n); }
MSABI static void m_free(void *p) { fa_free(p); }
MSABI static void m_free_tag(void *p, void *tag) { (void)tag; fa_free(p); }
MSABI static size_t m_size(void *p) { return fa_size(p); }
MSABI static void *m_calloc(size_t count, size_t size) { void *p = fa_alloc(count * size); memset(p, 0, count * size); return p; }
MSABI static void *m_realloc(void *p, size_t n)
{
    void *r = fa_alloc(n);
    if (p) { size_t o = fa_size(p); memcpy(r, p, o < n ? o : n); fa_free(p); }
    return r;
}
MSABI static void m_unexpected(void)
{
    printf("TRAP: engine memory manager internals reached from %p (an allocation entry point is not emulated)\n",
           __builtin_return_address(0));
    fflush(stdout); _exit(3);
}

static void write_jmp(u64 at, void *fn)
{
    u8 *p = (u8 *)at;
    p[0] = 0x48; p[1] = 0xB8; *(u64 *)(p + 2) = (u64)fn; p[10] = 0xFF; p[11] = 0xE0;
}

/* Everything the editor prints (console and log) ends up here. */
static char g_edLog[1 << 18];
static size_t g_edLogLen;
static int g_quietLog;
MSABI static void editor_log_sink(int level, const char *text)
{
    size_t n = strlen(text);
    if (!g_quietLog) printf("  editor log (%d): %s%s", level, text, (n && text[n - 1] == '\n') ? "" : "\n");
    if (g_edLogLen + n + 16 < sizeof g_edLog) g_edLogLen += sprintf(g_edLog + g_edLogLen, "[%d]%s", level, text);
}
static int edlog_has(const char *s) { return strstr(g_edLog, s) != 0; }
static void edlog_clear(void) { g_edLogLen = 0; g_edLog[0] = 0; }

/* CString duplication (0x140D1DA50) with NULL treated as "": the C runtime's static
   constructors (which give global CStrings their value) do not run in this harness. */
MSABI static char *h_strdup(const char *s)
{
    if (!s) s = "";
    size_t n = strlen(s);
    if (!n) { (*(int *)0x141E06E00ULL)++; return (char *)0x141CEF4C8ULL; }
    char *p = fa_alloc(n + 1);
    memcpy(p, s, n + 1);
    return p;
}

static void install_memory_standins(void)
{
    write_jmp(0x140D1DA50, (void *)h_strdup);
    write_jmp(0x140D168B0, (void *)editor_log_sink);
    write_jmp(0x140D17440, (void *)m_alloc_tag);
    write_jmp(0x140D17380, (void *)m_alloc3);
    write_jmp(0x140D17B60, (void *)m_alloc_flags);   /* 0x140D17B50 jumps here */
    write_jmp(0x140D17720, (void *)m_free);
    write_jmp(0x140D17820, (void *)m_free_tag);
    write_jmp(0x140D17C60, (void *)m_size);
    write_jmp(0x140D18080, (void *)m_realloc);
    write_jmp(0x140D17E90, (void *)m_free_tag);
#ifndef HARNESS_GAME
    write_jmp(0x140B20E00, (void *)m_calloc);        /* (the game has no such function) */
#endif
    write_jmp(0x140D16F50, (void *)m_unexpected);    /* allocator state: must not be reached */
}

/* ------------------------------------------------------------------ */
/* Fake kernel32 for the plugin                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    void *BaseAddress; void *AllocationBase; u32 AllocationProtect; u16 PartitionId; u16 pad0;
    size_t RegionSize; u32 State; u32 Protect; u32 Type; u32 pad1;
} MBI;

static WCHAR g_exePathW[512], g_selfPathW[512];
static struct { WCHAR name[64]; WCHAR val[64]; int set; } g_env[16];
static char g_logText[65536];
static size_t g_logLen;
static int g_boxes;
static char g_lastBox[8192];
static struct { u64 addr; size_t size; u32 prot; } g_prot[256];
static int g_nprot;
static void *g_allocAt[64];
static size_t g_allocSize[64];
static int g_nalloc;
static int g_pinned;

static int env_find(const WCHAR *n)
{
    for (int i = 0; i < 16; i++) if (g_env[i].set) {
        const WCHAR *a = g_env[i].name, *b = n;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b) return i;
    }
    return -1;
}
static void env_set(const char *name, const char *val)
{
    WCHAR n[64]; utf8_to_w(name, n, 64);
    int i = env_find(n);
    if (!val) { if (i >= 0) g_env[i].set = 0; return; }
    if (i < 0) for (i = 0; i < 16 && g_env[i].set; i++) ;
    memcpy(g_env[i].name, n, sizeof n); utf8_to_w(val, g_env[i].val, 64); g_env[i].set = 1;
}

MSABI static int k_DisableThreadLibraryCalls(void *h) { (void)h; return 1; }
MSABI static void *k_GetModuleHandleW(const WCHAR *n) { return n ? 0 : (void *)g_exe; }
MSABI static int k_GetModuleHandleExW(u32 f, const WCHAR *n, void **out)
{
    if ((f & 4) && (u8 *)n >= g_plugin && (u8 *)n < g_plugin + g_pluginSize && (f & 1)) g_pinned = 1;
    *out = g_plugin; return 1;
}
MSABI static u32 k_GetModuleFileNameW(void *h, WCHAR *buf, u32 n)
{
    const WCHAR *src = h ? g_selfPathW : g_exePathW;
    u32 len = (u32)wlen(src);
    if (len + 1 > n) return 0;
    memcpy(buf, src, (len + 1) * 2); return len;
}
MSABI static u32 k_GetEnvironmentVariableW(const WCHAR *name, WCHAR *buf, u32 n)
{
    int i = env_find(name);
    if (i < 0) return 0;
    u32 len = (u32)wlen(g_env[i].val);
    if (len + 1 > n) return len + 1;
    memcpy(buf, g_env[i].val, (len + 1) * 2); return len;
}
MSABI static int k_SetEnvironmentVariableW(const WCHAR *name, const WCHAR *val)
{
    char n[128], v[128]; wstr_to_utf8(name, n, sizeof n);
    if (val) wstr_to_utf8(val, v, sizeof v);
    env_set(n, val ? v : 0); return 1;
}
MSABI static void *k_VirtualAlloc(void *addr, size_t size, u32 type, u32 prot)
{
    (void)type; (void)prot;
    void *p = mmap(addr, size, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | (addr ? MAP_FIXED_NOREPLACE : 0), -1, 0);
    if (p == MAP_FAILED || (addr && p != addr)) { if (p != MAP_FAILED) munmap(p, size); g_lastError = 487; return 0; }
    if (g_nalloc < 64) { g_allocAt[g_nalloc] = p; g_allocSize[g_nalloc] = size; g_nalloc++; }
    return p;
}
static int g_frees;
MSABI static int k_VirtualFree(void *addr, size_t size, u32 type)
{
    (void)size; (void)type;
    for (int i = 0; i < g_nalloc; i++)
        if (g_allocAt[i] == addr) { munmap(addr, g_allocSize[i]); g_allocAt[i] = 0; g_frees++; return 1; }
    printf("  !! VirtualFree of %p, not allocated by VirtualAlloc\n", addr);
    g_failures++;
    return 0;
}
MSABI static int k_VirtualProtect(void *addr, size_t size, u32 prot, u32 *old)
{
    u64 a = (u64)addr;
    u32 guess = 0x04;
    if (a >= EXE_BASE + 0x1000 && a < EXE_BASE + 0x120C000) guess = 0x20;          /* .text  */
    else if (a >= EXE_BASE + 0x120C000 && a < EXE_BASE + 0x1C40000) guess = 0x02;  /* .rdata */
    for (int i = g_nprot - 1; i >= 0; i--)
        if (g_prot[i].addr <= a && a < g_prot[i].addr + g_prot[i].size) { guess = g_prot[i].prot; break; }
    if (g_nprot < 256) { g_prot[g_nprot].addr = a; g_prot[g_nprot].size = size; g_prot[g_nprot].prot = prot; g_nprot++; }
    *old = guess; return 1;
}
static int maps_lookup(u64 addr, u64 *start, u64 *end, u64 *nextStart, u64 *prevEnd)
{
    FILE *f = fopen("/proc/self/maps", "r");
    char line[512]; u64 s, e, prevE = 0; int found = 0;
    *nextStart = ~0ULL; *prevEnd = 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx-%lx", &s, &e) != 2) continue;
        if (addr >= s && addr < e) { *start = s; *end = e; found = 1; }
        if (s > addr && s < *nextStart) *nextStart = s;
        if (e <= addr && e > prevE) prevE = e;
    }
    fclose(f);
    *prevEnd = prevE;
    return found;
}
MSABI static size_t k_VirtualQuery(const void *addr, MBI *mbi, size_t len)
{
    u64 a = (u64)addr & ~0xFFFULL, s, e, ns, pe;
    memset(mbi, 0, sizeof *mbi);
    mbi->BaseAddress = (void *)a;
    if (a >= EXE_BASE && a < EXE_BASE + g_exeSize) {
        /* the editor image: one page at a time, with the protection Windows gives each section */
        u32 prot = 0x04;                                                         /* .data etc. */
        if (a < EXE_BASE + 0x1000) prot = 0x02;                                  /* headers */
        else if (a < EXE_BASE + 0x120C000) prot = 0x20;                          /* .text  */
        else if (a < EXE_BASE + 0x1C40000) prot = 0x02;                          /* .rdata */
        else if (a >= EXE_BASE + 0x2595000) prot = 0x02;                         /* .pdata, .rsrc... */
        for (int i = g_nprot - 1; i >= 0; i--)
            if ((g_prot[i].addr & ~0xFFFULL) <= a && a < g_prot[i].addr + g_prot[i].size) { prot = g_prot[i].prot; break; }
        mbi->AllocationBase = (void *)EXE_BASE; mbi->RegionSize = 0x1000; mbi->State = 0x1000; mbi->Protect = prot;
    } else if (maps_lookup(a, &s, &e, &ns, &pe)) {
        /* other memory: one page at a time, read/write/execute unless a test gave it another protection */
        u32 prot = 0x40;
        for (int i = g_nprot - 1; i >= 0; i--)
            if ((g_prot[i].addr & ~0xFFFULL) <= a && a < g_prot[i].addr + g_prot[i].size) { prot = g_prot[i].prot; break; }
        mbi->AllocationBase = (void *)s; mbi->RegionSize = 0x1000; mbi->State = 0x1000; mbi->Protect = prot;
    } else {
        mbi->AllocationBase = 0; mbi->State = 0x10000; mbi->Protect = 0x01;
        mbi->RegionSize = (ns == ~0ULL ? 0x7FFFFFFF0000ULL : ns) - a;
    }
    (void)len;
    return sizeof *mbi;
}
static int g_flushes;
MSABI static int k_FlushInstructionCache(void *p, const void *a, size_t n) { (void)p; (void)a; (void)n; g_flushes++; return 1; }
MSABI static void *k_GetCurrentProcess(void) { return (void *)(intptr_t)-1; }
MSABI static u32 k_GetLastError(void) { return g_lastError; }
MSABI static void *k_CreateFileW(const WCHAR *name, u32 acc, u32 share, void *sa, u32 disp, u32 attr, void *t)
{
    static char logName[512];
    (void)acc; (void)share; (void)sa; (void)disp; (void)attr; (void)t;
    wstr_to_utf8(name, logName, sizeof logName);
    if (!strstr(logName, EXE_FILE)) printf("  !! log file name: %s\n", logName);
    return (void *)0x1234;
}
MSABI static int k_WriteFile(void *h, const void *buf, u32 n, u32 *written, void *ov)
{
    (void)h; (void)ov;
    if (g_logLen + n < sizeof g_logText) { memcpy(g_logText + g_logLen, buf, n); g_logLen += n; g_logText[g_logLen] = 0; }
    printf("  log> %.*s", (int)n, (const char *)buf);
    *written = n; return 1;
}
MSABI static int k_CloseHandle(void *h) { (void)h; return 1; }
MSABI static void k_OutputDebugStringW(const WCHAR *s) { (void)s; }
MSABI static void *k_LoadLibraryW(const WCHAR *n) { (void)n; return (void *)0x7777; }
MSABI static int k_MessageBoxW(void *h, const WCHAR *text, const WCHAR *cap, u32 type)
{
    char t[8192], c[256]; (void)h;
    wstr_to_utf8(text, t, sizeof t); wstr_to_utf8(cap, c, sizeof c);
    g_boxes++; snprintf(g_lastBox, sizeof g_lastBox, "%s", t);
    printf("  MESSAGE BOX [%s] (type 0x%x):\n    %s\n", c, type, t);
    return 1;
}
MSABI static void *k_GetProcAddress(void *h, const char *name)
{
    if (h == (void *)0x7777 && !strcmp(name, "MessageBoxW")) return (void *)k_MessageBoxW;
    return 0;
}

/* CreateThread: the thread is not started; its start address is kept, and the test runs its loop: Sleep returns
   g_sleepRuns times, then leaves the loop through g_sleepEscape */
static u64 g_threadFn, g_threadParam;
static int g_threads, g_sleepRuns;
static jmp_buf g_sleepEscape;
MSABI static void *k_CreateThread(void *sa, size_t stack, void *fn, void *param, u32 flags, u32 *id)
{
    (void)sa; (void)stack; (void)flags;
    g_threads++; g_threadFn = (u64)fn; g_threadParam = (u64)param;
    if (id) *id = 0x99;
    return (void *)0x5678;
}
MSABI static void k_Sleep(u32 ms)
{
    (void)ms;
    if (g_sleepRuns-- <= 0) longjmp(g_sleepEscape, 1);
}

static void *plugin_import(const char *dll, const char *fn, int index)
{
    static const struct { const char *name; void *fn; } k[] = {
        { "DisableThreadLibraryCalls", (void *)k_DisableThreadLibraryCalls },
        { "GetModuleHandleW", (void *)k_GetModuleHandleW }, { "GetModuleHandleExW", (void *)k_GetModuleHandleExW },
        { "GetModuleFileNameW", (void *)k_GetModuleFileNameW },
        { "GetEnvironmentVariableW", (void *)k_GetEnvironmentVariableW },
        { "SetEnvironmentVariableW", (void *)k_SetEnvironmentVariableW },
        { "VirtualAlloc", (void *)k_VirtualAlloc }, { "VirtualFree", (void *)k_VirtualFree },
        { "VirtualProtect", (void *)k_VirtualProtect }, { "VirtualQuery", (void *)k_VirtualQuery },
        { "FlushInstructionCache", (void *)k_FlushInstructionCache }, { "GetCurrentProcess", (void *)k_GetCurrentProcess },
        { "GetLastError", (void *)k_GetLastError }, { "CreateFileW", (void *)k_CreateFileW },
        { "WriteFile", (void *)k_WriteFile }, { "CloseHandle", (void *)k_CloseHandle },
        { "OutputDebugStringW", (void *)k_OutputDebugStringW }, { "LoadLibraryW", (void *)k_LoadLibraryW },
        { "GetProcAddress", (void *)k_GetProcAddress },
        { "CreateThread", (void *)k_CreateThread }, { "Sleep", (void *)k_Sleep },
    };
    (void)index;
    if (strcasecmp(dll, "kernel32.dll")) { printf("plugin imports from unexpected dll %s\n", dll); exit(2); }
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (!strcmp(fn, k[i].name)) return k[i].fn;
    printf("plugin imports unexpected function %s\n", fn); exit(2);
}

/* ------------------------------------------------------------------ */
/* Fake TEB (gs:) so the editor's TLS accesses work                     */
/* ------------------------------------------------------------------ */

static void setup_teb(void)
{
    static u8 teb[0x2000] __attribute__((aligned(16)));
    static u8 peb[0x1000];
    static void *tlsArray[64];
    int local;
    for (int i = 0; i < 64; i++) tlsArray[i] = calloc(1, 0x4000);
    memcpy(tlsArray[0], (void *)0x1426E4000ULL, 0x6C);    /* editor TLS template (index 0) */
    *(u64 *)(teb + 0x08) = (u64)&local + 0x100000;          /* StackBase  */
    *(u64 *)(teb + 0x10) = 0;                               /* StackLimit */
    *(u64 *)(teb + 0x30) = (u64)teb;
    *(u64 *)(teb + 0x40) = 2;
    *(u64 *)(teb + 0x48) = 1;
    *(u64 *)(teb + 0x58) = (u64)tlsArray;
    *(u64 *)(teb + 0x60) = (u64)peb;
    if (syscall(SYS_arch_prctl, ARCH_SET_GS, teb)) { perror("arch_prctl"); exit(2); }
}

/* ------------------------------------------------------------------ */
/* Crash reporting                                                     */
/* ------------------------------------------------------------------ */

static void on_crash(int sig, siginfo_t *si, void *ctx)
{
    ucontext_t *uc = ctx;
    u64 rip = uc->uc_mcontext.gregs[REG_RIP], rsp = uc->uc_mcontext.gregs[REG_RSP];
    printf("CRASH: signal %d at rip=%#lx (fault addr %p), rsp=%#lx\n", sig, rip, si->si_addr, rsp);
    printf("  possible return addresses on the stack:");
    for (int i = 0; i < 96; i++) {
        u64 v = ((u64 *)rsp)[i];
        if ((v >= EXE_BASE && v < EXE_BASE + g_exeSize) || (v >= (u64)g_plugin && v < (u64)g_plugin + g_pluginSize))
            printf(" %#lx", v);
    }
    printf("\n");
    fflush(stdout);
    _exit(4);
}

/* ------------------------------------------------------------------ */
/* Loading                                                             */
/* ------------------------------------------------------------------ */

typedef MSABI int (*DllMainFn)(void *, u32, void *);
static DllMainFn g_dllMain;

static u8 *load_plugin(const char *path, u32 *size)
{
    size_t fsz;
    u8 *file = read_file(path, &fsz);
    u32 nt = pe_nt(file);
    u32 sizeOfImage = *(u32 *)(file + nt + 24 + 56);
    u64 imageBase = *(u64 *)(file + nt + 24 + 24);
    u8 *base = mmap(0, sizeOfImage, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    map_image(file, base, size);
    apply_relocs2(base, (s64)((u64)base - imageBase));
    resolve_imports(base, plugin_import);
    g_dllMain = (DllMainFn)(base + *(u32 *)(file + nt + 24 + 16));
    free(file);
    return base;
}

static void load_editor(const char *path)
{
    size_t fsz;
    u8 *file = read_file(path, &fsz);
    u32 nt = pe_nt(file);
    u32 sizeOfImage = *(u32 *)(file + nt + 24 + 56);
    void *p = mmap((void *)EXE_BASE, sizeOfImage, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != (void *)EXE_BASE) { perror("map editor at 0x140000000"); exit(2); }
    map_image(file, g_exe, &g_exeSize);
    g_thunks = mmap(0, 32 * 1024, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    resolve_imports(g_exe, editor_import);
    free(file);
}

/* ------------------------------------------------------------------ */
/* What the plugin adds (from its exe_expect.h, for the mapped build)  */
/* ------------------------------------------------------------------ */

static const CVarDef k_defs[NUM_CVARS_EXE] = { CVAR_DEFS };
#define NCV NUM_CVARS_EXE
#define CV_ADDR(c)    AT(B->rvaCvar[c])
#define CV_PRESENT(c) (B->rvaCvar[c] != 0)
#define EXE_STR(i)    ((const char *)AT(B->rvaStr[i]))
static int n_present(void) { int n = 0; for (int c = 0; c < NCV; c++) n += CV_PRESENT(c); return n; }
static int cv_index(const char *name) { for (int c = 0; c < NCV; c++) if (!strcmp(k_defs[c].name, name)) return c; return -1; }
static const char *const k_strings[NUM_STRINGS] = { "", "BOOL", "INDEX", "FLOAT", "DecapitatorGripMode", "min", "max", "0", "2",
                                                    "void", "Code name", "0.5", "5.0" };
/* ren_bFreezeVisibility: "if (v == 1) { v = 2; console 'Visibility is now frozen!' }", called by the renderer */
#define FREEZE_VISIBILITY_FN 0x140BF7BA0ULL

static const ExeBuild *find_build(void)
{
    u32 nt = pe_nt(g_exe);
    u32 ts = *(u32 *)(g_exe + nt + 8), soi = *(u32 *)(g_exe + nt + 24 + 56), cks = *(u32 *)(g_exe + nt + 24 + 64);
    for (int b = 0; b < NUM_BUILDS; b++)
        if (g_builds[b].timeDateStamp == ts && g_builds[b].sizeOfImage == soi && g_builds[b].checkSum == cks) return &g_builds[b];
    printf("the mapped exe (TimeDateStamp %#x) is not one of the plugin's builds\n", ts);
    exit(2);
}

/* ------------------------------------------------------------------ */
/* Checks                                                              */
/* ------------------------------------------------------------------ */

static u8 *rel32_target(u64 site) { u8 *s = (u8 *)site; return s + 5 + *(int32_t *)(s + 1); }
static u64 site_orig_target(int i) { const CallSite *s = &B->sites[i]; return AT(s->rva) + 5 + *(const int32_t *)(s->orig + 1); }
static int in_plugin(u64 a) { return a >= (u64)g_plugin && a < (u64)g_plugin + g_pluginSize; }
static int in_exe(u64 a) { return a >= EXE_BASE && a < EXE_BASE + g_exeSize; }
/* the program's display-name getter: mov rcx,[rcx+18h] ; jmp IdToString */
static void getter_orig(u8 *o)
{
    u64 g = AT(B->rvaMemberNameGetter);
    int32_t rel = (int32_t)(AT(B->rvaIdToString) - (g + NAME_GETTER_LEN));
    o[0] = 0x48; o[1] = 0x8B; o[2] = 0x49; o[3] = 0x18; o[4] = 0xE9;
    memcpy(o + 5, &rel, 4);
}
static int getter_untouched(void)
{
    u8 o[NAME_GETTER_LEN];
    if (!B->rvaMemberNameGetter) return 1;
    getter_orig(o);
    return !memcmp((void *)AT(B->rvaMemberNameGetter), o, NAME_GETTER_LEN);
}
static int sites_untouched(void)
{
    for (int i = 0; i < NUM_SITES; i++)
        if (B->sites[i].rva && memcmp((void *)AT(B->sites[i].rva), B->sites[i].orig, 5)) return 0;
    if (B->rvaTEXT_SAVE && memcmp((void *)AT(B->rvaTEXT_SAVE), k_textSaveOrig, TEXT_SAVE_LEN)) return 0;
    return getter_untouched();
}
static int n_sites(void) { int n = 0; for (int i = 0; i < NUM_SITES; i++) n += B->sites[i].rva != 0; return n; }

static int log_has(const char *s) { return strstr(g_logText, s) != 0; }

typedef struct { char *str; } CString;
typedef MSABI void (*fn_void)(void);
typedef MSABI u64 (*fn_u64)(void);
typedef MSABI int (*fn_int)(void);
typedef MSABI int (*fn_cmd)(void *);
typedef MSABI CString *(*fn_cstr_ctor)(CString *out, const char *s);
typedef MSABI const char *(*fn_id_to_str)(u64 id);
typedef MSABI u64 *(*fn_name_id)(u64 *out, const char *name);
typedef MSABI u64 (*fn_resolve_type)(u64 *typeRef);

static CString cstr(const char *s) { CString c = { 0 }; ((fn_cstr_ctor)0x140D1BE70ULL)(&c, s); return c; }
static const char *id_str(u64 id) { return ((fn_id_to_str)0x140D201E0ULL)(id); }

static void print_block(const char *title, const char *text)
{
    printf("  %s:\n", title);
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        int n = nl ? (int)(nl - p) : (int)strlen(p);
        printf("    | %.*s\n", n, p);
        if (!nl) break;
        p = nl + 1;
    }
}

/* the code the world saving's 9 bytes jump to (offsets 7, 32 and 46 hold addresses) */
static const u8 k_textStub[54] = {
    0x85, 0xFF, 0x74, 0x24, 0x50, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x83, 0x38, 0x00, 0x58, 0x75, 0x13,
    0x48, 0x8D, 0x54, 0x24, 0x30, 0xFF, 0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0x25, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0 };

static void test_install_ok(void)
{
    g_dllMain(g_plugin, 1, (void *)1);
    char applied[200];
    snprintf(applied, sizeof applied, "] applied to " EXE_FILE " (%d call redirect(s)%s%s, stubs at ", NSITES_EXP,
             B->rvaMemberNameGetter ? ", the display-name getter" : "", B->rvaTEXT_SAVE ? " and the world saving" : "");
    CHECK(log_has(applied) && n_sites() == NSITES_EXP, "plugin reports it was applied (%d redirects%s%s)", NSITES_EXP,
          B->rvaMemberNameGetter ? ", the display-name getter" : "", B->rvaTEXT_SAVE ? " and the world saving" : "");
    CHECK(g_boxes == 0, "no message box");
    u64 blk = (u64)rel32_target(AT(B->sites[SITE_CORE_DECLARATIONS].rva)) & ~0xFFFFULL;
    CHECK(blk < EXE_BASE && EXE_BASE - blk < 0x80000000ULL, "stub block %#lx is just below the image", blk);
    CHECK(*(u32 *)blk == 0x43373153 && *(u32 *)(blk + 4) == 5 && !strcmp((char *)blk + 8, "MoreConsoleCommandsSED"),
          "stub block carries the plugin signature (layout 5)");
    u64 devHook = 0;
    for (int i = 0; i < NUM_SITES; i++) {
        if (!B->sites[i].rva) continue;
        u64 site = AT(B->sites[i].rva);
        u8 *t = rel32_target(site);
        u64 dest = *(u64 *)(t + 6);
        CHECK(*(u8 *)site == 0xE8 && (u64)t == blk + 0x40 + 0x10 * i && t[0] == 0xFF && t[1] == 0x25 && *(u32 *)(t + 2) == 0 &&
              in_plugin(dest), "call at %#lx (was to %#lx) -> stub %p -> plugin %#lx", site, site_orig_target(i), t, dest);
        if ((i >= SITE_DEVFLAG_1 && i < SITE_DEVFLAG_1 + NUM_DEVFLAG_SITES) || i == SITE_REN_MENU) {
            if (!devHook) devHook = dest;
            else CHECK(dest == devHook, "  the same plugin function for the developer-flag calls%s",
                       i == SITE_REN_MENU ? " (the Rendering menu's too)" : "");
        }
    }
    if (B->rvaMemberNameGetter) {
        u8 *g = (u8 *)AT(B->rvaMemberNameGetter);
        u8 *t = rel32_target((u64)g);
        CHECK(g[0] == 0xE9 && (u64)t == blk + 0x1C0 && g[5] == 0xCC && g[6] == 0xCC && g[7] == 0xCC && g[8] == 0xCC &&
              t[0] == 0xFF && t[1] == 0x25 && *(u32 *)(t + 2) == 0 && in_plugin(*(u64 *)(t + 6)),
              "display-name getter at %#lx: jmp stub %p -> plugin %#lx, the 4 bytes after it int3", (u64)g, t, *(u64 *)(t + 6));
    }
    if (B->rvaTEXT_SAVE) {
        u8 *s = (u8 *)AT(B->rvaTEXT_SAVE);
        u8 *t = rel32_target((u64)s);
        u8 expect[54];
        memcpy(expect, k_textStub, sizeof expect);
        *(u64 *)(expect + 7) = CV_ADDR(cv_index("res_bSaveInTextFormat"));
        *(u64 *)(expect + 32) = (u64)s + 9;
        *(u64 *)(expect + 46) = AT(B->rvaTextSaveSkip);
        CHECK(s[0] == 0xE9 && (u64)t == blk + 0x180 && s[5] == 0xCC && s[6] == 0xCC && s[7] == 0xCC && s[8] == 0xCC,
              "world saving at %#lx: jmp stub %p, the 4 bytes after it int3", (u64)s, t);
        CHECK(!memcmp(t, expect, sizeof expect), "  the stub: test edi,edi / je / [res_bSaveInTextFormat] != 0 -> je target "
              "%#lx, else lea rdx,[rsp+30h] and back to %#lx", AT(B->rvaTextSaveSkip), (u64)s + 9);
        u64 v = CV_ADDR(cv_index("res_bSaveInTextFormat"));
        int rw = 0;
        for (int i = 0; i < g_nprot; i++) if (g_prot[i].addr == v && g_prot[i].prot == 0x04) rw = 1;
        CHECK(rw, "page of res_bSaveInTextFormat (%#lx, .rdata) made PAGE_READWRITE", v);
        CHECK(log_has("res_bSaveInTextFormat (page made writable)"), "log names the variable whose page was made writable");
        CHECK(log_has(", daDumpAtlases(), sdbDebugBreak() for scripts, the console functions tstReportSuccess() "
                      "and tstReportFailure() and the command \"Code name\" (Ctrl+Shift+Alt+C)"),
              "log mentions the functions and the command");
    } else {
        CHECK(!log_has("res_bSaveInTextFormat") && !log_has("prj_bAllowLevelChangeInEditor") && !log_has("Code name") &&
              log_has(", daDumpAtlases(), sdbDebugBreak() for scripts, the console functions tstReportSuccess() "
                      "and tstReportFailure()"),
              "no editor-only variable and no command in the game; the functions too");
    }
    int touched = 0;
    for (int i = 0; i < g_nprot; i++)
        for (int c = 0; c < NCV; c++)
            if (strcmp(k_defs[c].name, "res_bSaveInTextFormat") && CV_PRESENT(c) && g_prot[i].addr == CV_ADDR(c)) touched = 1;
    CHECK(!touched, "the variables in .data (already writable) left alone");
    {
        static char adds[8192];
        snprintf(adds, sizeof adds, "): adds");
        for (int c = 0, n = 0; c < NCV; c++) {
            if (!CV_PRESENT(c)) continue;
            snprintf(adds + strlen(adds), sizeof adds - strlen(adds), "%s%s%s", n++ ? ", " : " ", k_defs[c].name,
                     strcmp(k_defs[c].name, "res_bSaveInTextFormat") ? "" : " (page made writable)");
        }
        CHECK(log_has(adds), "log lists the %d variables it adds", n_present());
    }
    CHECK(g_pinned, "plugin pinned itself in memory");
    WCHAR v[8];
    CHECK(k_GetEnvironmentVariableW((WCHAR[]){'S','A','M','2','0','1','7','_','M','o','r','e','C','o','n','s','o','l','e',
                                               'C','o','m','m','a','n','d','s','S','E','D',0}, v, 8) == 1,
          "SAM2017_MoreConsoleCommandsSED=1 marks it applied");
}

/* --- registration with a recording RegisterDeclarations -------------------------- */

static int g_regCalls;
static u64 g_regTables[8];
MSABI static void fake_RegisterDeclarations(const u64 *table) { if (g_regCalls < 8) g_regTables[g_regCalls] = (u64)table; g_regCalls++; }
static u64 g_fnDumpAtlases;            /* the plugin's daDumpAtlases(), from its table */

static int is_exe_str(u64 p, const char *s) { return in_exe(p) && !strcmp((const char *)p, s); }
/* the program's string, or - where the plugin found none it could use in that program (0.5: no reference to it that
   can be found in every build) - the plugin's own copy of it */
static int is_str(u64 p, const char *s) { return (in_exe(p) || in_plugin(p)) && !strcmp((const char *)p, s); }

static int *g_sigVar;
static int g_sigAbsent;            /* sigchanged: the plugin must leave asi_ns_bSignatures out */
static void test_registration_with_fake(void)
{
    u64 rd = AT(B->rvaRegisterDeclarations);
    u8 saved[12];
    memcpy(saved, (void *)rd, 12);
    write_jmp(rd, (void *)fake_RegisterDeclarations);
    g_regCalls = 0;
    ((fn_void)0x140D58530ULL)();                      /* the Core module declaration initializer */
    CHECK(g_regCalls == 3, "RegisterDeclarations called %d times (the program's table, then the plugin's two)", g_regCalls);
    CHECK(g_regTables[0] == 0x141998060ULL, "first call still registers the program's own table (%#lx)", g_regTables[0]);
    if (g_regCalls >= 3) {
        const u64 *t = (const u64 *)g_regTables[1];
        int k = 0, rec = 0, own = 1;
        for (int c = 0; c < NCV; c++) {
            const CVarDef *cv = &k_defs[c];
            int nat = (cv->minValue != STR_NONE) + (cv->maxValue != STR_NONE);
            if (!CV_PRESENT(c) || cv->type == STR_DGM) continue;
            int ok = t[k] == 2 && !strcmp((char *)t[k + 1], cv->name) && t[k + 2] == (u64)EXE_STR(STR_EMPTY) &&
                     t[k + 3] == CV_ADDR(c) && t[k + 4] == 1 && t[k + 5] == (u64)EXE_STR(cv->type) &&
                     is_exe_str(t[k + 5], k_strings[cv->type]) && t[k + 6] == cv->flags && t[k + 7] == (u64)nat;
            if (ok && nat) ok = t[k + 8] == (u64)EXE_STR(STR_MIN) && is_exe_str(t[k + 8], "min") &&
                                is_str(t[k + 9], k_strings[cv->minValue]) &&
                                t[k + 10] == (u64)EXE_STR(STR_MAX) && is_str(t[k + 11], k_strings[cv->maxValue]);
            if (in_exe((u64)t[k + 1])) own = 0;
            CHECK(ok, "record %d: %s -> %#lx, type \"%s\" at %#lx (the program's), flags %#x%s%s", ++rec, cv->name, CV_ADDR(c),
                  (char *)t[k + 5], t[k + 5], cv->flags, nat ? ", min/max " : "", nat ? (char *)t[k + 9] : "");
            if (nat) printf("         min=%s (%#lx) max=%s (%#lx)\n", (char *)t[k + 9], t[k + 9], (char *)t[k + 11], t[k + 11]);
            k += 8 + 2 * nat;
        }
        if (B->sig && !g_sigAbsent) {
            int ok = t[k] == 2 && !strcmp((char *)t[k + 1], "asi_ns_bSignatures") && t[k + 2] == (u64)EXE_STR(STR_EMPTY) &&
                     in_plugin(t[k + 3]) && t[k + 4] == 1 && t[k + 5] == (u64)EXE_STR(STR_BOOL) &&
                     is_exe_str(t[k + 5], "BOOL") && t[k + 6] == 0x10002 && t[k + 7] == 0;
            CHECK(ok, "record %d: asi_ns_bSignatures -> the plugin's variable %#lx (value %d), type \"BOOL\" (the program's), "
                  "flags 0x10002 (not saved), no attributes", rec + 1, t[k + 3], ok ? *(int *)t[k + 3] : -1);
            CHECK(ok && *(int *)t[k + 3] == 1, "asi_ns_bSignatures starts at 1");
            if (ok) g_sigVar = (int *)t[k + 3];
            k += 8;
        }
        CHECK(t[k] == ~0ULL && rec == n_present() - 1, "table terminated with -1 after %d records (all but the one of the "
              "game's type DecapitatorGripMode%s)", rec, B->sig && !g_sigAbsent ? ", and asi_ns_bSignatures" : "");
        CHECK(own, "only the names are the plugin's: user names, types, attributes are strings of the program");

        const u64 *f = (const u64 *)g_regTables[2];
        printf("  function table:");
        for (int i = 0; i < 45; i++) printf(" %#lx", f[i]);
        printf("\n");
        CHECK(f[0] == 1 && f[1] == 9 && f[2] == 0 && !strcmp((char *)f[3], "daDumpAtlases") && !f[4] && !f[5] && !f[6] && !f[7] &&
              f[8] == 1 && f[9] == (u64)EXE_STR(STR_EMPTY) && f[10] == 1 && f[11] == (u64)EXE_STR(STR_VOID) &&
              is_exe_str(f[11], "void") && f[12] == 0 && in_plugin(f[13]),
              "function type record 0: 1, 9, 0, \"daDumpAtlases\", 0 x4, 1, \"\" (global), 1, \"void\" (the program's), "
              "0 parameters, type slot in the plugin");
        CHECK(f[14] == 1 && f[15] == 9 && f[16] == 1 && !strcmp((char *)f[17], "sdbDebugBreak") && !f[18] && !f[19] &&
              f[20] == 0x4000 && !f[21] && f[22] == 1 && f[23] == (u64)EXE_STR(STR_EMPTY) && f[24] == 1 &&
              f[25] == (u64)EXE_STR(STR_INDEX) && is_exe_str(f[25], "INDEX") && f[26] == 0 && in_plugin(f[27]) && f[27] != f[13],
              "function type record 1: 1, 9, 1, \"sdbDebugBreak\", 0, 0, 0x4000 (a script function, like the program's), 0, "
              "1, \"\", 1, \"INDEX\" (the program's), 0 parameters, another type slot in the plugin");
        CHECK(f[28] == 2 && !strcmp((char *)f[29], "daDumpAtlases") && f[30] == (u64)EXE_STR(STR_EMPTY) && in_plugin(f[31]) &&
              f[32] == 2 && f[33] == 0 && f[34] == 0x10002 && f[35] == 0,
              "function record: 2, \"daDumpAtlases\", \"\", plugin %#lx, type 2:0, flags 0x10002 (console)", f[31]);
        CHECK(f[36] == 2 && !strcmp((char *)f[37], "sdbDebugBreak") && f[38] == (u64)EXE_STR(STR_EMPTY) &&
              f[39] == AT(B->rvaSdbDebugBreak) && f[40] == 2 && f[41] == 1 && f[42] == 0 && f[43] == 0 && f[44] == ~0ULL,
              "function record: 2, \"sdbDebugBreak\", \"\", the program's %#lx, type 2:1, flags 0 (as the program's script "
              "functions); end", f[39]);
        g_fnDumpAtlases = f[31];
    }
    g_regCalls = 0;
    ((fn_void)0x140D58530ULL)();
    CHECK(g_regCalls == 1, "a second run of the initializer does not register the plugin's tables twice");

    printf("  the game declarations that declare the type DecapitatorGripMode (0x1404087d8) -> RegisterDeclarations\n");
    g_regCalls = 0;
    ((fn_void)0x1404087D8ULL)();
    CHECK(g_regCalls == 2 && g_regTables[0] == 0x1414922D0ULL, "the program's table (%#lx, its first record: the type), then "
          "the plugin's", g_regTables[0]);
    if (g_regCalls >= 2) {
        const u64 *t = (const u64 *)g_regTables[1];
        int c = cv_index("prj_dgmDecapitatorGripMode");
        CHECK(t[0] == 2 && !strcmp((char *)t[1], "prj_dgmDecapitatorGripMode") && t[2] == (u64)EXE_STR(STR_EMPTY) &&
              t[3] == CV_ADDR(c) && t[4] == 1 && t[5] == (u64)EXE_STR(STR_DGM) && is_exe_str(t[5], "DecapitatorGripMode") &&
              t[6] == 0x10006 && t[7] == 0 && t[8] == ~0ULL,
              "prj_dgmDecapitatorGripMode -> %#lx, type \"DecapitatorGripMode\" (the program's, as in its table: %s), saved, end",
              CV_ADDR(c), *(u64 *)(0x1414922D0ULL + 24) == t[5] ? "the same string" : "ANOTHER STRING");
    }
    g_regCalls = 0;
    ((fn_void)0x1404087D8ULL)();
    CHECK(g_regCalls == 1, "a second run registers only the program's table");

    printf("  the testing functions' declarations (their initializer) -> RegisterDeclarations, then the symbols looked up\n");
    g_regCalls = 0;
    u64 tinit = AT(B->sites[SITE_TEST_DECLARATIONS].rva) - 0xB;
    ((fn_void)tinit)();
    CHECK(g_regCalls == 1 && g_regTables[0] == AT(B->rvaTstTable), "the program's table registered (%#lx), nothing else",
          g_regTables[0]);
    CHECK(log_has("console functions: tstReportSuccess() (not found, left as it is), tstReportFailure() (not found, left as "
                  "it is) (the program's own, declared with the flags 0: 0 given the console flags 0x10002)"),
          "with the registration faked no symbol exists: none found, nothing changed, logged");
    g_regCalls = 0;
    ((fn_void)tinit)();
    CHECK(g_regCalls == 1, "a second run only registers the program's table again");
    memcpy((void *)rd, saved, 12);
}

/* --- daDumpAtlases() ---------------------------------------------------------------- */

typedef struct { volatile int owner, count; void *cs; } EngineLock;
typedef struct { u8 **data; int count, allocated, step; } PtrArray;
static struct { void *atlas; int flags, lockCount, owner; } g_dumps[16];
static int g_ndumps;
MSABI static void rec_DumpAtlas(void *atlas, int flags)
{
    EngineLock *l = (EngineLock *)(AT(B->rvaAtlasMutex) - 8);
    if (g_ndumps < 16) { g_dumps[g_ndumps].atlas = atlas; g_dumps[g_ndumps].flags = flags;
                         g_dumps[g_ndumps].lockCount = l->count; g_dumps[g_ndumps].owner = l->owner; }
    g_ndumps++;
}

/* asi_ns_bSignatures: the watcher thread's loop, run here: 0 makes the three places 90s, any other value the
   original code; nothing else of the program changes */
typedef MSABI u32 (*fn_thread)(void *);
static int sig_bytes_are(int nops)
{
    for (int i = 0; i < NUM_SIG_SITES; i++) {
        const SigSite *ss = &B->sig[i];
        for (int j = 0; j < ss->len; j++)
            if (g_exe[ss->rva + j] != (nops ? 0x90 : ss->orig[j])) return 0;
    }
    return 1;
}
static void sig_run_watch(int loops)
{
    g_sleepRuns = loops;
    if (!setjmp(g_sleepEscape)) ((fn_thread)g_threadFn)((void *)g_threadParam);
}
static void test_signatures(void)
{
    static u8 before[NUM_SIG_SITES][48];
    char exp[512], places[256];
    if (!B->sig) {
        CHECK(g_threads == 0 && !g_sigVar, "the game: no asi_ns_bSignatures, no thread");
        return;
    }
    CHECK(g_threads == 1 && in_plugin(g_threadFn), "one thread started with the declarations (%d), at the plugin's %#lx",
          g_threads, g_threadFn);
    if (g_threads != 1 || !g_sigVar) return;
    snprintf(places, sizeof places, "%#lx, %#lx and %#lx", AT(B->sig[0].rva), AT(B->sig[1].rva), AT(B->sig[2].rva));
    for (int i = 0; i < NUM_SIG_SITES; i++) memcpy(before[i], g_exe + B->sig[i].rva - 16, 48);
    CHECK(sig_bytes_are(0), "the three places are the program's code (%s)", places);
    size_t l0 = g_logLen;
    sig_run_watch(3);
    CHECK(sig_bytes_are(0) && g_logLen == l0, "1: the code stays as it is, nothing logged");
    *g_sigVar = 0;
    sig_run_watch(1);
    CHECK(sig_bytes_are(1), "0: 90 90 90 90 90, 90 90, 90 90 90 90 90");
    snprintf(exp, sizeof exp, "asi_ns_bSignatures = 0: the files saved from now on get no signature (%s are 90 90 90 90 90, "
             "90 90 and 90 90 90 90 90)", places);
    CHECK(log_has(exp), "logged: %s", exp);
    int around = 1;
    for (int i = 0; i < NUM_SIG_SITES; i++)
        for (int j = 0; j < 48; j++)
            if ((j < 16 || j >= 16 + B->sig[i].len) && g_exe[B->sig[i].rva - 16 + j] != before[i][j]) around = 0;
    CHECK(around, "the 16 bytes before and after each place are unchanged");
    l0 = g_logLen;
    sig_run_watch(2);
    CHECK(sig_bytes_are(1) && g_logLen == l0, "still 0: no further change");
    *g_sigVar = 2;
    sig_run_watch(1);
    CHECK(sig_bytes_are(0), "2 (any value but 0): the program's code again");
    snprintf(exp, sizeof exp, "asi_ns_bSignatures = 1: the files saved from now on are signed again (%s are the program's own "
             "code again)", places);
    CHECK(log_has(exp), "logged: %s", exp);
    *g_sigVar = 0; *g_sigVar = 1;
    l0 = g_logLen;
    sig_run_watch(1);
    CHECK(sig_bytes_are(0) && g_logLen == l0, "0 then 1 between two looks: no change");
    int same = 1;
    for (int i = 0; i < NUM_SIG_SITES; i++) if (memcmp(before[i], g_exe + B->sig[i].rva - 16, 48)) same = 0;
    CHECK(same, "the program's code as it was");
}

static void test_dump_atlases(u64 fn)
{
    u64 da = AT(B->rvaDumpAtlas);
    PtrArray *arr = (PtrArray *)AT(B->rvaAtlasArray), savedArr = *arr;
    EngineLock *l = (EngineLock *)(AT(B->rvaAtlasMutex) - 8), savedLock = *l;
    u8 saved[12], a1[64], a2[64], a3[64];
    u8 *list[4] = { a1, 0, a2, a3 };
    static u8 fakeCS[64];
    int tid = ((fn_int)AT(B->rvaThreadId))();
    memcpy(saved, (void *)da, 12);
    write_jmp(da, (void *)rec_DumpAtlas);

    arr->data = list; arr->count = 4;
    l->owner = -1; l->count = 0; l->cs = fakeCS;
    g_ndumps = 0;
    ((fn_void)fn)();
    CHECK(g_ndumps == 3 && g_dumps[0].atlas == a1 && g_dumps[1].atlas == a2 && g_dumps[2].atlas == a3 &&
          g_dumps[0].flags == 3 && g_dumps[1].flags == 3 && g_dumps[2].flags == 3,
          "daDumpAtlases(): DumpAtlas(atlas, 3) for each of the 3 atlases (the empty slot skipped)");
    CHECK(g_dumps[0].lockCount == 1 && g_dumps[0].owner == tid && g_dumps[2].lockCount == 1,
          "  under the program's atlas lock (count 1, owner %d = this thread)", g_dumps[0].owner);
    CHECK(l->count == 0 && l->owner == -1, "  lock released: count 0, owner -1");
    CHECK(log_has("daDumpAtlases(): 3 dynamic texture atlas(es) dumped to Temp/"), "  logged");

    l->count = 1; l->owner = tid;                     /* the thread holds it already (recursive) */
    g_ndumps = 0;
    ((fn_void)fn)();
    CHECK(g_ndumps == 3 && g_dumps[0].lockCount == 2 && l->count == 1 && l->owner == tid,
          "  called while the lock is held: taken recursively and given back (count 1 again)");

    l->count = 0; l->owner = -1; l->cs = 0;           /* lock without a critical section yet */
    g_ndumps = 0;
    ((fn_void)fn)();
    CHECK(g_ndumps == 3 && l->count == 0 && l->owner == -1, "  a lock without a critical section yet is not used");

    arr->count = 0; l->cs = fakeCS;
    g_ndumps = 0;
    ((fn_void)fn)();
    CHECK(g_ndumps == 0 && l->count == 0 && log_has("daDumpAtlases(): 0 dynamic texture atlas(es)"), "  no atlases: nothing dumped");

    *arr = savedArr; *l = savedLock;
    memcpy((void *)da, saved, 12);
}

#ifndef HARNESS_GAME
/* --- the world saving ------------------------------------------------------------------ */

static u8 *g_runSite;
static void build_run_site(void)
{
    /* u64 run_site(u64 site, u32 edi) (SysV): rax = canary, edi = edi, call site; the landing pads return */
    static const u8 code[] = {
        0x57, 0x53,                                     /* push rdi ; push rbx               */
        0x48, 0x89, 0xFB,                               /* mov rbx,rdi                       */
        0x89, 0xF7,                                     /* mov edi,esi                       */
        0x48, 0xB8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,   /* mov rax,canary     */
        0x48, 0x83, 0xEC, 0x40,                         /* sub rsp,40h                       */
        0xFF, 0xD3,                                     /* call rbx                          */
        0x48, 0x83, 0xC4, 0x40,                         /* add rsp,40h                       */
        0x5B, 0x5F, 0xC3 };                             /* pop rbx ; pop rdi ; ret           */
    g_runSite = mmap(0, 0x1000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(g_runSite, code, sizeof code);
}

static void test_text_save(void)
{
    u64 site = AT(B->rvaTEXT_SAVE), cont = site + 9, skip = AT(B->rvaTextSaveSkip);
    volatile int *var = (volatile int *)CV_ADDR(cv_index("res_bSaveInTextFormat"));
    /* landing pads: rax still the canary, then 0x30 = rdx - rsp (the lea was done) / 2 (the je target) */
    static const u8 padCont[] = { 0x48, 0xB9, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x48, 0x39, 0xC8, 0x75, 0x07,
                                  0x48, 0x89, 0xD0, 0x48, 0x29, 0xE0, 0xC3, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3 };
    static const u8 padSkip[] = { 0x48, 0xB9, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x48, 0x39, 0xC8, 0x75, 0x06,
                                  0xB8, 0x02, 0x00, 0x00, 0x00, 0xC3, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3 };
    u8 savedCont[sizeof padCont], savedSkip[sizeof padSkip];
    int before = *var;
    build_run_site();
    CHECK(skip - cont >= sizeof padCont, "the two landing pads fit (%lu bytes apart)", skip - cont);
    memcpy(savedCont, (void *)cont, sizeof padCont); memcpy(savedSkip, (void *)skip, sizeof padSkip);
    memcpy((void *)cont, padCont, sizeof padCont); memcpy((void *)skip, padSkip, sizeof padSkip);
    typedef u64 (*fn_run)(u64, u32);
    static const struct { int var; u32 edi; u64 expect; const char *what; } cases[] = {
        { 0, 1, 0x30, "a .wld file, res_bSaveInTextFormat 0: the world saver (as the program does)" },
        { 0, 0, 2,    "another file, res_bSaveInTextFormat 0: the general saver" },
        { 1, 1, 2,    "a .wld file, res_bSaveInTextFormat 1: the general saver (je taken, like EB 28)" },
        { 2, 1, 2,    "a .wld file, res_bSaveInTextFormat 2: the general saver" },
        { 1, 0, 2,    "another file, res_bSaveInTextFormat 1: the general saver" },
        { 0, 1, 0x30, "a .wld file, res_bSaveInTextFormat back to 0: the world saver again" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        *var = cases[i].var;
        u64 r = ((fn_run)g_runSite)(site, cases[i].edi);
        CHECK(r == cases[i].expect, "%s (%s)", cases[i].what,
              r == 0x30 ? "rdx = rsp+30h, rax kept" : r == 2 ? "rax kept" : "WRONG PATH OR RAX CHANGED");
    }
    memcpy((void *)cont, savedCont, sizeof padCont); memcpy((void *)skip, savedSkip, sizeof padSkip);
    *var = before;
}

/* --- codename mode ------------------------------------------------------------------- */

#define TYPE_SIZE 0x100
#define MSZ 0x68
static u8 *mk_type(int kind, int nmembers)
{
    u8 *t = calloc(1, TYPE_SIZE);
    *(int *)(t + 8) = kind;
    *(int *)(t + 0x80) = nmembers;
    /* each member array on pages of its own: protections are per page */
    if (nmembers) {
        size_t n = ((size_t)nmembers * MSZ + 0xFFF) & ~(size_t)0xFFF;
        u8 *m = aligned_alloc(0x1000, n);
        memset(m, 0, n);
        *(u8 **)(t + 0x88) = m;
    }
    return t;
}
static u8 *member(u8 *t, int i) { return *(u8 **)(t + 0x88) + MSZ * i; }
#define DISP(m) (*(u64 *)((m) + 0x18))
#define CODE(m) (*(u64 *)((m) + 0x20))
static void set_names(u8 *m, const char *disp, const char *code) { DISP(m) = (u64)disp; CODE(m) = (u64)code; }

static int dev_flag_hook(int i) { return ((fn_int)rel32_target(AT(B->sites[SITE_DEVFLAG_1 + i].rva)))(); }
static int dev_hooks_all(int expect)   /* the 7 developer-flag calls and the Rendering menu's */
{
    for (int i = 0; i < NUM_DEVFLAG_SITES; i++) if (dev_flag_hook(i) != expect) return 0;
    return ((fn_int)rel32_target(AT(B->sites[SITE_REN_MENU].rva)))() == expect;
}

/* --- walks of whole object trees: the 5 calls that start one, the 2 name calls ---------- */

typedef MSABI const char *(*fn_name)(const u8 *member);
typedef MSABI u64 (*fn_pass2)(u64, u64);
typedef MSABI u64 (*fn_pass4)(u64, u64, u64, u64);
typedef MSABI u64 (*fn_pass6)(u64, u64, u64, u64, u64, u64);
/* what the program's code gets from its display-name getter (it jumps to the plugin's getter): the child enumeration
   and the property search call it (0x141680F78, 0x141724B81), as do the property sheets */
static const char *getter(const u8 *m)      { return ((fn_name)AT(B->rvaMemberNameGetter))(m); }
static const char *child_name(const u8 *m)  { return getter(m); }
static const char *search_name(const u8 *m) { return getter(m); }

static const struct { int site, nargs; const char *what; } k_walks[] = {
    { SITE_SEARCH_SECTION, 2, "the search box of the preferences dialog: the search of a section" },
    { SITE_SEARCH_RESULTS, 4, "the search box: the tree under a result" },
    { SITE_FILTER_MATCH,   2, "the property tree filter" },
    { SITE_LOCAL_CHILDREN, 6, "the file browser: the resources a file holds" },
    { SITE_FIND_NODE,      2, "the row of a value (PleaseShowNode)" },
};
#define NWALKS ((int)(sizeof k_walks / sizeof k_walks[0]))

/* the program's code calling the walk at its redirected call (through the plugin) */
static u64 walk_call(int w, const u64 *a)
{
    u8 *t = rel32_target(AT(B->sites[k_walks[w].site].rva));
    if (k_walks[w].nargs == 2) return ((fn_pass2)t)(a[0], a[1]);
    if (k_walks[w].nargs == 4) return ((fn_pass4)t)(a[0], a[1], a[2], a[3]);
    return ((fn_pass6)t)(a[0], a[1], a[2], a[3], a[4], a[5]);
}

/* stand-ins for the walks: they record what the name calls answer while they run */
static struct {
    const u8 *hidden, *shown;              /* a member the program hides, one it shows */
    const char *names[4];                  /* child_name/search_name of hidden, then of shown */
    const char *nested[2];                 /* child_name of hidden inside a nested walk, then after it */
    u64 args[6];
    int calls, nest;                       /* nest: start the walk nest-1 from inside */
    jmp_buf *escape;                       /* leave without returning (an exception thrown through the plugin) */
    u8 *enumType;                          /* run the program's child enumeration on a node of this class... */
    u32 enumBits;                          /* ...and the members it made children (a bit each) */
} g_srch;
static u32 real_children(u8 *t);
static void record_names(void)
{
    g_srch.names[0] = child_name(g_srch.hidden); g_srch.names[1] = search_name(g_srch.hidden);
    g_srch.names[2] = child_name(g_srch.shown);  g_srch.names[3] = search_name(g_srch.shown);
}
static u64 standin(int nargs, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f)
{
    u64 args[6] = { a, b, c, d, e, f };
    g_srch.calls++;
    memcpy(g_srch.args, args, sizeof args);
    if (g_srch.enumType) g_srch.enumBits = real_children(g_srch.enumType);
    if (g_srch.nest) {
        int w = g_srch.nest - 1;
        u64 inner[6] = { 11, 12, 13, 14, 15, 16 };
        g_srch.nest = 0;
        walk_call(w, inner);                    /* a walk started from inside another (nested) */
        g_srch.nested[0] = g_srch.names[0];
        g_srch.nested[1] = child_name(g_srch.hidden);
    }
    record_names();
    if (g_srch.escape) longjmp(*g_srch.escape, 1);
    return 0x5EC0 + nargs;
}
static MSABI u64 standin2(u64 a, u64 b) { return standin(2, a, b, 0, 0, 0, 0); }
static MSABI u64 standin4(u64 a, u64 b, u64 c, u64 d) { return standin(4, a, b, c, d, 0, 0); }
static MSABI u64 standin6(u64 a, u64 b, u64 c, u64 d, u64 e, u64 f) { return standin(6, a, b, c, d, e, f); }

/* the walks' functions replaced by the stand-ins (and back) */
static u8 g_walkSaved[NWALKS][12];
static void standins_on(void)
{
    for (int w = 0; w < NWALKS; w++) {
        u64 fn = site_orig_target(k_walks[w].site);
        memcpy(g_walkSaved[w], (void *)fn, 12);
        write_jmp(fn, k_walks[w].nargs == 2 ? (void *)standin2 : k_walks[w].nargs == 4 ? (void *)standin4 : (void *)standin6);
    }
}
static void standins_off(void)
{
    for (int w = 0; w < NWALKS; w++) memcpy((void *)site_orig_target(k_walks[w].site), g_walkSaved[w], 12);
}

static int names_are(const char *h1, const char *h2, const char *s1, const char *s2)
{
    return g_srch.names[0] == h1 && g_srch.names[1] == h2 && g_srch.names[2] == s1 && g_srch.names[3] == s2;
}

/* With code names on (hidden: a member without a display name, now shown by its code name; shown: a member with
   one) or off (both names as the program gives them). */
static void test_walk_calls(const u8 *hidden, const u8 *shown, int on)
{
    const char *E = EXE_STR(STR_EMPTY);
    const char *hName = child_name(hidden), *sName = child_name(shown);
    const char *hIn = on ? E : hName;      /* the hidden member during a walk */
    jmp_buf jb;
    static volatile int escaped;

    standins_on();
    memset(&g_srch, 0, sizeof g_srch);
    g_srch.hidden = hidden; g_srch.shown = shown;
    CHECK(search_name(hidden) == hName && search_name(shown) == sName, "%s, outside a walk: the members are \"%s\" and "
          "\"%s\" for the child lists and for the property search", on ? "code names on" : "code names off", hName, sName);
    for (int w = 0; w < NWALKS; w++) {
        u64 a[6] = { 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6 }, r;
        int n = k_walks[w].nargs, args = 1;
        memset(g_srch.args, 0, sizeof g_srch.args);
        g_srch.calls = 0;
        r = walk_call(w, a);
        for (int i = 0; i < 6; i++) if (g_srch.args[i] != (i < n ? a[i] : 0)) args = 0;
        CHECK(r == 0x5EC0u + n && g_srch.calls == 1 && args, "  %s: reached with its %d arguments, its result comes back",
              k_walks[w].what, n);
        CHECK(names_are(hIn, hIn, sName, sName) && child_name(hidden) == hName, "    while it runs \"%s\"%s, the other member "
              "\"%s\"; after it \"%s\"", g_srch.names[0], on ? " (the program's empty string: not a child, not matched)" : "",
              g_srch.names[2], child_name(hidden));
    }
    if (on) {
        u64 a[6] = { 1, 2, 3, 4, 5, 6 };
        g_srch.nest = 1;                                           /* the search box's search inside the filter */
        walk_call(2, a);
        CHECK(g_srch.nested[0] == E && g_srch.nested[1] == E && names_are(E, E, sName, sName) && child_name(hidden) == hName,
              "  a walk inside a walk: hidden in both, still hidden after the inner one, shown again after the outer one");
        /* an exception thrown through the plugin's call: its count is left behind */
        g_srch.escape = &jb;
        escaped = 0;
        if (!setjmp(jb)) walk_call(0, a);
        else escaped = 1;
        g_srch.escape = 0;
        CHECK(escaped && child_name(hidden) == E, "  left by an exception (longjmp): the count is left behind, the member stays "
              "hidden (\"%s\")", child_name(hidden));
        walk_call(0, a);
        CHECK(names_are(E, E, sName, sName) && child_name(hidden) == hName, "  the next walk, not nested in the one left behind, "
              "drops that count: hidden while it runs, \"%s\" after it", child_name(hidden));
        /* the member given a display name by someone else meanwhile: no longer hidden, its code name during a walk too */
        {
            u8 *h = (u8 *)hidden;
            u64 disp = DISP(h);
            DISP(h) = (u64)"Renamed";
            walk_call(4, a);
            CHECK(g_srch.names[0] == (const char *)CODE(h) && g_srch.names[1] == (const char *)CODE(h), "  a member given a "
                  "display name meanwhile (\"Renamed\"): no longer hidden, \"%s\" during a walk too", g_srch.names[0]);
            DISP(h) = disp;
        }
    }
    standins_off();
    memset(&g_srch, 0, sizeof g_srch);
}

/* The program's own child enumeration (the redirected name call is in it) on a node of the class t, with the child
   lists it makes for the property sheets and the walks (not all members): which members became children. */
typedef MSABI void (*fn_child_enum)(void *parentNode, void *typeAndObject, void *children, int all);
typedef struct { u64 *data; int count, allocated, step, ownsNodes; } NodeList;
static char g_childNames[512];
static u32 real_children(u8 *t)
{
    static u8 parent[0x18];                       /* a root node: no path */
    struct { u8 *type; u64 object; } meta = { t, 0 };
    NodeList list = { 0, 0, 0, 16, 1 };
    /* gen_expect.py checks the child enumeration from its start up to its call of the display-name getter */
    u64 childEnum = AT(B->rvaChildEnum);
    u32 bits = 0;
    ((fn_child_enum)childEnum)(parent, &meta, &list, 0);
    g_childNames[0] = 0;
    for (int i = 0; i < list.count; i++) {
        u8 *node = (u8 *)list.data[i];
        int n = *(int *)(node + 8);
        u8 *el = *(u8 **)(node + 0x10) + 0x28 * (n - 1);   /* the node's path: {kind, member index, type, name, code, offset} */
        bits |= 1u << *(int *)(el + 4);
        snprintf(g_childNames + strlen(g_childNames), sizeof g_childNames - strlen(g_childNames), "%s%s", i ? ", " : "",
                 id_str(*(u64 *)(el + 0x10)));
    }
    return bits;
}

/* t1 of test_codenames_fake: 0 Health, 1 Same, 2-4 no display name, 5 Speed (no code name), 6 Max speed */
static void test_real_child_enum(u8 *t1, int on)
{
    u32 outside = real_children(t1);
    CHECK(outside == (on ? 0x7Fu : 0x63u), "%s: the program's child enumeration makes members %#x children (%s)",
          on ? "code names on" : "code names off", outside, g_childNames);
    standins_on();
    for (int w = 0; w < NWALKS; w++) {
        u64 a[6] = { 0 };
        memset(&g_srch, 0, sizeof g_srch);
        g_srch.hidden = member(t1, 2); g_srch.shown = member(t1, 0);
        g_srch.enumType = t1;
        walk_call(w, a);
        CHECK(g_srch.enumBits == 0x63u, "  during %s: members %#x (%s), what it makes with code names off", k_walks[w].what,
              g_srch.enumBits, g_childNames);
    }
    standins_off();
    memset(&g_srch, 0, sizeof g_srch);
}

/* the members' names as the metadata holds them: never changed by the plugin */
static int same_names(u8 *t, const u64 (*snap)[2])
{
    for (int i = 0; i < *(int *)(t + 0x80); i++)
        if (DISP(member(t, i)) != snap[i][0] || CODE(member(t, i)) != snap[i][1]) return 0;
    return 1;
}

static void test_codenames_fake(u64 exec)
{
    volatile int *dev = (volatile int *)AT(B->rvaDevFlag);
    const char *E = EXE_STR(STR_EMPTY);
    static char other_empty[1] = "";
    static const char health[] = "Health";
    /* t1: a class with each kind of member */
    u8 *t1 = mk_type(5, 7);
    set_names(member(t1, 0), health, "m_fHealth");             /* code name shown */
    set_names(member(t1, 1), "Same", 0);  CODE(member(t1, 1)) = DISP(member(t1, 1));   /* same id */
    set_names(member(t1, 2), E, "m_iHidden");                  /* no display name (the program's "") */
    set_names(member(t1, 3), 0, "m_iHidden2");                 /* no display name (NULL) */
    set_names(member(t1, 4), other_empty, "m_iHidden3");       /* no display name ("" elsewhere) */
    set_names(member(t1, 5), "Speed", E);                      /* no code name */
    set_names(member(t1, 6), "Max speed", "m_fMaxSpeed");      /* code name shown */
    u64 snap[7][2];
    for (int i = 0; i < 7; i++) { snap[i][0] = DISP(member(t1, i)); snap[i][1] = CODE(member(t1, i)); }
    /* for the program's child enumeration: t1's members are of a (made-up) type, t1 has no base class (the program's
       empty string as the base's name) */
    u8 *tInt = mk_type(1, 0);
    *(u64 *)(tInt + 0x10) = (u64)"INDEX";
    for (int i = 0; i < 7; i++) *(u64 *)member(t1, i) = (u64)tInt;
    *(u64 *)(t1 + 0x10) = (u64)"MadeUpClass";
    *(u64 *)(t1 + 0x68) = (u64)E;
    printf("[5b] the program's child enumeration (property sheets, search) on the made-up class, code names off\n");
    CHECK(real_children(t1) == 0x63u, "members %#x are children (%s): the 3 without a display name are not",
          real_children(t1), g_childNames);
    *dev = 0;
    CHECK(getter(member(t1, 0)) == health && !strcmp(getter(member(t1, 6)), "Max speed") && getter(member(t1, 2)) == E &&
          getter(member(t1, 3)) == E && getter(member(t1, 4)) == other_empty && !strcmp(getter(member(t1, 5)), "Speed"),
          "code names off: the display-name getter gives what the program's gives (NULL: its empty string)");
    CHECK(dev_hooks_all(0), "code names off: the 7 developer-flag calls and the Rendering menu's get the program's flag (0)");
    *dev = 5;
    CHECK(dev_hooks_all(5), "  and the program's flag when it is set (5)");
    *dev = 0;

    int r = ((fn_cmd)exec)(0);
    CHECK(r == 1, "the command returns 1 (handled)");
    CHECK(getter(member(t1, 0)) == (const char *)CODE(member(t1, 0)) && getter(member(t1, 6)) == (const char *)CODE(member(t1, 6)),
          "ON: the getter gives \"%s\" for \"Health\", \"%s\" for \"Max speed\"", getter(member(t1, 0)), getter(member(t1, 6)));
    CHECK(getter(member(t1, 2)) == (const char *)CODE(member(t1, 2)) && getter(member(t1, 3)) == (const char *)CODE(member(t1, 3)) &&
          getter(member(t1, 4)) == (const char *)CODE(member(t1, 4)), "  the members without a display name (the program's \"\", "
          "NULL, another \"\") theirs too: \"%s\", \"%s\", \"%s\"", getter(member(t1, 2)), getter(member(t1, 3)), getter(member(t1, 4)));
    CHECK(!strcmp(getter(member(t1, 5)), "Speed") && !strcmp(getter(member(t1, 1)), "Same"),
          "  a member without a code name, and one whose names are the same id: their display names");
    CHECK(same_names(t1, snap), "  the metadata is not changed: each member still has its display name, which the engine "
          "compares when it looks a member up by it (a shader modifier's parameter)");
    {
        int found = 0;
        for (int i = 0; i < 7; i++) if (DISP(member(t1, i)) == (u64)health) found = 1;   /* like the loop at 0x1405368E5 */
        CHECK(found, "  a lookup by display name, as the engine's shader modifiers do, still finds \"Health\"");
    }
    CHECK(log_has("Code name ON: metadata members shown by their code names (through the program's display-name getter; "
                  "the metadata is not changed), the members the editor hides too, enum and flags values and the Rendering "
                  "menu's console variables too"), "  logged");
    CHECK(dev_hooks_all(1), "  enum and flags values, the Rendering menu: the developer-flag calls get 1");
    *dev = 3;
    CHECK(dev_hooks_all(3), "  (the program's own flag, when set, still wins: 3)");
    *dev = 0;
    printf("[6] walks of whole object trees, code names on: their child lists and the property search\n");
    test_walk_calls(member(t1, 2), member(t1, 0), 1);
    test_walk_calls(member(t1, 3), member(t1, 6), 1);
    test_real_child_enum(t1, 1);
    {
        u64 d = DISP(member(t1, 6));
        DISP(member(t1, 6)) = (u64)"Top speed";                    /* renamed by someone else meanwhile */
        CHECK(getter(member(t1, 6)) == (const char *)CODE(member(t1, 6)), "  a member renamed meanwhile: its code name");
        DISP(member(t1, 6)) = d;
    }

    r = ((fn_cmd)exec)(0);
    CHECK(r == 1 && getter(member(t1, 0)) == health && !strcmp(getter(member(t1, 6)), "Max speed"),
          "OFF: display names (\"%s\", \"%s\")", getter(member(t1, 0)), getter(member(t1, 6)));
    CHECK(getter(member(t1, 2)) == E && getter(member(t1, 3)) == E && getter(member(t1, 4)) == other_empty,
          "  the members without a display name: none again (hidden)");
    CHECK(same_names(t1, snap), "  the metadata as it was all along");
    CHECK(log_has("Code name OFF: display names again"), "  logged");
    CHECK(dev_hooks_all(0), "  the developer-flag calls get the program's flag again (0)");
    printf("[7] the walks, code names off: the names as the program gives them\n");
    test_walk_calls(member(t1, 2), member(t1, 0), 0);
    test_real_child_enum(t1, 0);
    CHECK(child_name(member(t1, 3)) == E && child_name(member(t1, 4)) == other_empty, "  (the program's name getter: NULL "
          "gives its empty string, another \"\" itself)");
    ((fn_cmd)exec)(0);
    CHECK(getter(member(t1, 0)) == (const char *)CODE(member(t1, 0)) && dev_hooks_all(1), "ON again: code names");
    ((fn_cmd)exec)(0);
    CHECK(getter(member(t1, 0)) == health && dev_hooks_all(0) && same_names(t1, snap), "OFF again: display names");
}

/* with the program's own registered types (after its Core module and basic types are registered) */
#define TYPE_LIST_PTR 0x14323F9B0ULL        /* the program's list of registered types */
static void test_codenames_real(u64 exec)
{
    PtrArray *list = *(PtrArray **)TYPE_LIST_PTR;
    const char *E = EXE_STR(STR_EMPTY);
    int ntypes = list ? list->count : 0, nclass = 0, nmem = 0, cand = 0, hidden = 0;
    if (!list) { CHECK(0, "the program registered types"); return; }
    u64 *snap = calloc(1 << 21, sizeof(u64));
    int k = 0;
    for (int i = 0; i < ntypes; i++) {
        u8 *t = list->data[i];
        if (!t || *(int *)(t + 8) != 5) continue;
        nclass++;
        for (int j = 0; j < *(int *)(t + 0x80); j++) {
            u8 *m = *(u8 **)(t + 0x88) + MSZ * j;
            u64 d = DISP(m), c = CODE(m);
            nmem++;
            if (k < (1 << 21) - 1) { snap[k++] = d; snap[k++] = c; }
            int dn = d && d != (u64)E && *(char *)d, cn = c && c != (u64)E && *(char *)c;
            if (cn && d != c) { cand++; if (!dn) hidden++; }
        }
    }
    printf("  %d registered types, %d classes, %d members: %d with a code name other than the display name, %d of them "
           "without a display name\n", ntypes, nclass, nmem, cand, hidden);
    ((fn_cmd)exec)(0);
    int coded = 0, wrong = 0, kept = 0, same = 1, shown = 0;
    k = 0;
    for (int i = 0; i < ntypes; i++) {
        u8 *t = list->data[i];
        if (!t || *(int *)(t + 8) != 5) continue;
        for (int j = 0; j < *(int *)(t + 0x80); j++) {
            u8 *m = *(u8 **)(t + 0x88) + MSZ * j;
            u64 d0 = snap[k++], c = snap[k++];
            int cn = c && c != (u64)E && *(char *)c;
            const char *g = getter(m);
            if (DISP(m) != d0 || CODE(m) != c) same = 0;
            if (cn && d0 != c) { if (g == (const char *)c) coded++; else wrong++; }
            else if (g == id_str(d0)) kept++; else wrong++;
            if (cn && d0 != c && d0 && *(char *)d0 && shown < 6) {
                printf("    e.g. %s.%s -> %s\n", id_str(*(u64 *)(t + 0x10)), (char *)d0, g); shown++;
            }
        }
    }
    CHECK(coded == cand && wrong == 0 && kept == nmem - cand, "ON: the getter gives %d of the program's members their code "
          "name (%d of them hidden otherwise), the %d others their display name", coded, hidden, kept);
    CHECK(same, "  and the metadata itself is untouched: every member keeps its display name");
    ((fn_cmd)exec)(0);
    int back = 1;
    k = 0;
    for (int i = 0; i < ntypes; i++) {
        u8 *t = list->data[i];
        if (!t || *(int *)(t + 8) != 5) continue;
        for (int j = 0; j < *(int *)(t + 0x80); j++) {
            u8 *m = *(u8 **)(t + 0x88) + MSZ * j;
            u64 d0 = snap[k++]; k++;
            if (getter(m) != id_str(d0) || DISP(m) != d0) back = 0;
        }
    }
    CHECK(back, "OFF: every member's display name, as the program's getter gives it");
    free(snap);
}

/* --- the command, with recording RegisterCommand / RegisterShortcut ----------------- */

static struct { int n; u64 handler; u64 id, tip; u64 exec, update, extra; } g_cmd;
static struct { int n; u64 handler; u64 id, sid; u32 key, event; u64 extra; } g_sc;
MSABI static void fake_RegisterCommand(u64 h, const char *id, const char *tip, u64 exec, u64 update, u64 extra)
{
    g_cmd.n++; g_cmd.handler = h; g_cmd.id = (u64)id; g_cmd.tip = (u64)tip;
    g_cmd.exec = exec; g_cmd.update = update; g_cmd.extra = extra;
}
MSABI static void fake_RegisterShortcut(u64 h, const char *id, const char *sid, u32 key, u32 event, u64 extra)
{
    g_sc.n++; g_sc.handler = h; g_sc.id = (u64)id; g_sc.sid = (u64)sid;
    g_sc.key = key; g_sc.event = event; g_sc.extra = extra;
}

static u64 register_command_fake(void)
{
    u64 rc = AT(B->rvaRegisterCommand), rs = AT(B->rvaRegisterShortcut);
    u8 s1[12], s2[12];
    memcpy(s1, (void *)rc, 12); memcpy(s2, (void *)rs, 12);
    write_jmp(rc, (void *)fake_RegisterCommand);
    write_jmp(rs, (void *)fake_RegisterShortcut);
    *(u64 *)0x14330C278ULL = 0x5150;                         /* CommandHandler.Global */
    u64 site = AT(B->sites[SITE_EDITOR_COMMANDS].rva);
    u64 h = ((fn_u64)rel32_target(site))();                  /* what the editor startup calls */
    CHECK(h == 0x5150, "the editor still gets CommandHandler.Global (%#lx)", h);
    CHECK(g_cmd.n == 1 && g_cmd.handler == 0x5150 && g_cmd.id == (u64)EXE_STR(STR_CODENAME) && g_cmd.tip == g_cmd.id &&
          is_exe_str(g_cmd.id, "Code name") && in_plugin(g_cmd.exec) && g_cmd.update == 0 && g_cmd.extra == 0,
          "RegisterCommand(Global, \"%s\" (the program's string at %#lx) as id and tooltip, plugin %#lx, 0, 0)",
          (char *)g_cmd.id, g_cmd.id, g_cmd.exec);
    CHECK(g_sc.n == 1 && g_sc.handler == 0x5150 && g_sc.id == g_cmd.id && g_sc.sid == (u64)EXE_STR(STR_EMPTY) &&
          g_sc.key == 0xE0000042 && g_sc.event == 2 && g_sc.extra == 0,
          "RegisterShortcut(Global, \"Code name\", \"\" (the program's), %#x = Ctrl+Shift+Alt+C, event %u = key press, 0)",
          g_sc.key, g_sc.event);
    CHECK(log_has("command \"Code name\" registered in CommandHandler.Global with the shortcut Ctrl+Shift+Alt+C"), "registration logged");
    h = ((fn_u64)rel32_target(site))();
    CHECK(h == 0x5150 && g_cmd.n == 1 && g_sc.n == 1, "a second call registers nothing more");
    *(u64 *)0x14330C278ULL = 0;
    memcpy((void *)rc, s1, 12); memcpy((void *)rs, s2, 12);
    return g_cmd.exec;
}

/* --- the command with the editor's real handler and registration --------------------- */

static void test_command_real(void)
{
    printf("[2] the editor creates CommandHandler.Global (service start 0x1416b4170)\n");
    ((fn_void)0x1416B4170ULL)();
    u64 handler = *(u64 *)0x14330C278ULL;
    CHECK(handler != 0, "CommandHandler.Global created at %#lx", handler);
    printf("[3] the editor startup fetches it -> plugin registers its command with the real functions\n");
    u64 h = ((fn_u64)rel32_target(AT(B->sites[SITE_EDITOR_COMMANDS].rva)))();
    CHECK(h == handler, "the editor gets the same handler back");
    u64 id = 0; ((fn_name_id)0x140D20200ULL)(&id, "Code name");
    struct { u8 *data; int count, alloc, step; } *cmds = (void *)(handler + 8);
    u64 exec = 0;
    for (int i = 0; i < cmds->count; i++) {
        u64 *e = (u64 *)(cmds->data + 0x28 * i);
        printf("    command %d: \"%s\" tooltip \"%s\" execute %#lx update %#lx\n", i, id_str(e[0]), id_str(e[1]), e[3], e[4]);
        if (e[0] == id) exec = e[3];
    }
    CHECK(cmds->count == 1 && exec && in_plugin(exec), "the handler holds the command \"Code name\" -> plugin");
    struct { u8 *data; int count, alloc; } *shortcuts = (void *)0x142A112D8ULL;
    int found = 0;
    for (int i = 0; i < shortcuts->count; i++) {
        u32 key = *(u32 *)(shortcuts->data + 16 * i); u64 sid = *(u64 *)(shortcuts->data + 16 * i + 8);
        printf("    shortcut %d: key %#x id \"%s\"\n", i, key, id_str(sid));
        if (key == 0xE0000042 && strstr(id_str(sid), "Code name")) found = 1;
    }
    CHECK(found, "the editor's shortcut table maps Ctrl+Shift+Alt+C (0xE0000042) to it");
    CHECK(log_has("command \"Code name\" registered in CommandHandler.Global"), "registration logged");

    printf("[4] key presses dispatched by the editor's own shortcut handling (0x14164fae0: handler, context, key, event)\n");
    typedef MSABI int (*fn_shortcut)(u64 handler, u64 ctx, u32 key, u32 event);
    static const struct { u32 key, event; int fires; const char *what; } keys[] = {
        { 0xE0000042, 2, 1, "Ctrl+Shift+Alt+C pressed" },
        { 0xE0000042, 2, 1, "Ctrl+Shift+Alt+C pressed again" },
        { 0xA0000042, 2, 0, "Ctrl+Shift+C pressed" },
        { 0xC0000042, 2, 0, "Ctrl+Alt+C pressed" },
        { 0x00000042, 2, 0, "C pressed" },
        { 0xE0000042, 3, 0, "Ctrl+Shift+Alt+C, another activation event (3)" },
    };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        int before = dev_flag_hook(0);
        int handled = ((fn_shortcut)0x14164FAE0ULL)(handler, 0, keys[i].key, keys[i].event);
        int toggled = dev_flag_hook(0) != before;
        CHECK(!!handled == keys[i].fires && toggled == keys[i].fires, "%s (%#x, event %u): %s", keys[i].what, keys[i].key,
              keys[i].event, toggled ? (before ? "code names off" : "code names on") : "nothing happens");
    }
    CHECK(dev_flag_hook(0) == 0, "back to display names after two toggles");

    printf("[5] running it by name (0x14164fa10: handler, context, command id, ...)\n");
    typedef MSABI int (*fn_execute)(u64 handler, u64 ctx, u64 cmdId, int *index, u64 args);
    int handled = ((fn_execute)0x14164FA10ULL)(handler, 0, id, 0, 0);
    CHECK(handled == 1 && dev_hooks_all(1), "executed through the handler: code names on");
    ((fn_execute)0x14164FA10ULL)(handler, 0, id, 0, 0);
    CHECK(dev_hooks_all(0), "and off");
}

#endif /* HARNESS_GAME */

/* --- real Core module: symbols, values, console writes, the .ini -------------------- */

typedef MSABI int (*fn_get_values)(const char *name, CString *cur, CString *def);
typedef MSABI void (*fn_assign)(u64 *nameId, const CString *value, int version);
typedef MSABI void (*fn_init_module)(const char *name);

static int get_values(const char *name, char *cur, char *def)
{
    CString c = { 0 }, d = { 0 };
    int ok = ((fn_get_values)0x140D6CB00ULL)(name, &c, &d);
    snprintf(cur, 64, "%s", ok && c.str ? c.str : "?"); snprintf(def, 64, "%s", ok && d.str ? d.str : "?");
    return ok;
}

static void show_values(const char *name, const char *expCur, const char *expDef)
{
    char cur[64], def[64];
    int ok = get_values(name, cur, def);
    CHECK(ok && !strcmp(cur, expCur) && !strcmp(def, expDef), "%s is a declared cvar: current %s, default %s", name, cur, def);
}

static void assign(const char *name, const char *value)
{
    u64 id = 0;
    CString v = { (char *)value };
    ((fn_name_id)0x140D20200ULL)(&id, name);
    ((fn_assign)0x140D25FA0ULL)(&id, &v, -1);
}

static u64 *find_symbol(const char *name)
{
    struct { u64 **data; int count, alloc; } *list = *(void **)0x141E891D8ULL;
    for (int i = 0; list && i < list->count; i++)
        if (!strcmp(id_str(list->data[i][0]), name)) return list->data[i];
    return 0;
}

/* Lua stand-ins for the console's "name = value": only the two stack accessors are faked,
   the program's own lua_type / lua_tointeger / lua_toboolean then read this value. */
static struct { double n; int tt; int pad; } g_tv;
static const char *g_luaKey;
MSABI static void *fake_index2addr(void *L, int idx) { (void)L; (void)idx; return &g_tv; }
MSABI static const char *fake_tolstring(void *L, int idx, size_t *len)
{
    (void)L; (void)idx;
    if (len) *len = strlen(g_luaKey);
    return g_luaKey;
}
typedef MSABI int (*fn_newindex)(void *L);
static void console_set(const char *name, double value)
{
    g_luaKey = name; g_tv.n = value; g_tv.tt = 3;           /* LUA_TNUMBER */
    ((fn_newindex)0x140C5D520ULL)((void *)0x1000);
}

/* The program's file stream, faked for its .ini */
static char g_iniPath[512], g_iniMode[16], g_iniOut[1 << 16];
static size_t g_iniOutLen;
static const char *const *g_iniIn;
static int g_iniInPos;
MSABI static void *fs_ctor(u64 *s) { s[0] = 0x51; s[1] = 0; return s; }
MSABI static void fs_open(u64 *s, u64 *err, const char *path, const char *mode, const char *x)
{
    (void)s; (void)x; *err = 0; g_iniInPos = 0;
    snprintf(g_iniPath, sizeof g_iniPath, "%s", path); snprintf(g_iniMode, sizeof g_iniMode, "%s", mode);
}
MSABI static void fs_printf(u64 *s, u64 *err, const char *fmt, u32 tag, const char *arg)
{
    (void)s; (void)fmt; (void)tag; *err = 0;
    size_t n = strlen(arg);
    if (g_iniOutLen + n + 1 < sizeof g_iniOut) { memcpy(g_iniOut + g_iniOutLen, arg, n + 1); g_iniOutLen += n; }
}
MSABI static void fs_close(u64 *s) { (void)s; }
MSABI static void fs_prepare(u64 *s, u64 *err) { (void)s; *err = 0; }
MSABI static int fs_eof(u64 *s) { (void)s; return !g_iniIn || !g_iniIn[g_iniInPos]; }
MSABI static void fs_getline(u64 *s, CString *out, u64 *err)
{
    (void)s; *err = 0;
    ((fn_cstr_ctor)0x140D1BE70ULL)(out, g_iniIn[g_iniInPos++]);
}
MSABI static int fake_FileExists(const char *path) { (void)path; return 1; }

typedef MSABI void (*fn_save)(CString *path, int savedOnly);
typedef MSABI int (*fn_load)(CString *path);

static void ini_line_check(const char *line, int expect)
{
    char l[256]; snprintf(l, sizeof l, "%s\n", line);
    int has = strstr(g_iniOut, l) != 0;
    CHECK(has == expect, INI_NAME " %s \"%s\"", expect ? "has" : "has no line for", line);
}

static void test_ini(void)
{
    printf("[6] closing the program: its own cvar saving (0x140d26e40, saved cvars only) with a faked file stream\n");
    write_jmp(0x140D2E020ULL, (void *)fs_ctor);
    write_jmp(0x140D2F480ULL, (void *)fs_open);
    write_jmp(0x140D2EB90ULL, (void *)fs_printf);
    write_jmp(0x140D2E080ULL, (void *)fs_close);
    write_jmp(0x140D2F860ULL, (void *)fs_prepare);
    write_jmp(0x140D2F170ULL, (void *)fs_eof);
    write_jmp(0x140D2EE50ULL, (void *)fs_getline);
    write_jmp(0x140D4AF10ULL, (void *)fake_FileExists);
    const char *ini = INI_PATH;
#ifndef HARNESS_GAME
    assign("res_bSaveInTextFormat", "2");
    assign("prj_bAllowLevelChangeInEditor", "1");
#endif
    assign("md_bReportReadStats", "0");
    assign("ren_bFreezeVisibility", "1");
    assign("hud_bShowGeometryInfo", "1");
    assign("prj_bTopShooter", "1");
    {
        CString path = cstr(ini);
        g_iniOutLen = 0; g_iniOut[0] = 0;
        ((fn_save)0x140D26E40ULL)(&path, 1);
    }
    CHECK(!strcmp(g_iniPath, ini), "written to %s (mode \"%s\")", g_iniPath, g_iniMode);
    print_block(INI_NAME " as the program writes it", g_iniOut);
#ifndef HARNESS_GAME
    ini_line_check("res_bSaveInTextFormat = 2;", 1);
    ini_line_check("prj_bAllowLevelChangeInEditor = 1;", 1);
#endif
    ini_line_check("md_bReportReadStats = 0;", 1);
    ini_line_check("hud_bShowGeometryInfo = 1;", 0);
    ini_line_check("prj_bTopShooter = 1;", 1);
    ini_line_check("ren_bFreezeVisibility = 1;", 0);
    {
        int others = 0;
        for (int c = 0; c < NCV; c++)
            if (CV_PRESENT(c) && !(k_defs[c].flags & 4) && strstr(g_iniOut, k_defs[c].name)) { printf("    unexpected: %s\n", k_defs[c].name); others++; }
        CHECK(!others, "none of the cvars that are not saved is written");
    }

    printf("[7] starting the program again: its own cvar loading (0x140d27350) from that file\n");
#ifndef HARNESS_GAME
    assign("res_bSaveInTextFormat", "0");
    assign("prj_bAllowLevelChangeInEditor", "0");
#endif
    assign("md_bReportReadStats", "0");
    assign("hud_bShowGeometryInfo", "0");
    assign("prj_bTopShooter", "0");
    assign("ren_bFreezeVisibility", "0");
    static const char *const lines[] = {
#ifndef HARNESS_GAME
        "res_bSaveInTextFormat = 2;", "prj_bAllowLevelChangeInEditor = 1;",
#endif
        "md_bReportReadStats = 1;", "xyz_bNotDeclaredAnywhere = 1;", 0,
    };
    g_iniIn = lines;
    if (!*(u64 *)0x141E06F28ULL) *(u64 *)0x141E06F28ULL = (u64)h_strdup("");   /* global CString (CRT-constructed) */
    {
        CString path = cstr(ini);
        ((fn_load)0x140D27350ULL)(&path);
    }
#ifndef HARNESS_GAME
    CHECK(*(volatile int *)CV_ADDR(cv_index("res_bSaveInTextFormat")) == 2, "res_bSaveInTextFormat restored to 2");
    CHECK(*(volatile int *)CV_ADDR(cv_index("prj_bAllowLevelChangeInEditor")) == 1, "prj_bAllowLevelChangeInEditor restored to 1");
    show_values("res_bSaveInTextFormat", "2", "0");
#endif
    CHECK(*(volatile int *)CV_ADDR(cv_index("md_bReportReadStats")) == 1, "md_bReportReadStats restored to 1");
    show_values("md_bReportReadStats", "1", "0");
    printf("[8] closing again: values written back, the undeclared line kept as the program does\n");
    {
        CString path = cstr(ini);
        g_iniOutLen = 0; g_iniOut[0] = 0; g_iniIn = 0;
        ((fn_save)0x140D26E40ULL)(&path, 1);
    }
    print_block(INI_NAME, g_iniOut);
#ifndef HARNESS_GAME
    ini_line_check("res_bSaveInTextFormat = 2;", 1);
    ini_line_check("prj_bAllowLevelChangeInEditor = 1;", 1);
#endif
    ini_line_check("md_bReportReadStats = 1;", 1);
    ini_line_check("xyz_bNotDeclaredAnywhere = 1;", 1);
}

static const char *resolved_type_name(u64 *sym)
{
    u64 t = ((fn_resolve_type)0x140D62970ULL)(sym + 4);
    return t ? id_str(*(u64 *)(t + 0x10)) : 0;
}

static void test_real_core(void)
{
    printf("[2] registering the program's basic data types (0x140d75270), then running its real Core module initialization (0x140d28510)\n");
    g_quietLog = 1;
    ((fn_void)0x140D75270ULL)();
    ((fn_init_module)0x140D28510ULL)((const char *)0x1417A5838ULL);
    g_quietLog = 0;
    printf("  Core module initialized\n");
    {
        static char exp[8192];
        snprintf(exp, sizeof exp, "declared:");
        for (int c = 0, n = 0; c < NCV; c++) {
            const CVarDef *cv = &k_defs[c];
            if (!CV_PRESENT(c) || cv->type == STR_DGM) continue;
            snprintf(exp + strlen(exp), sizeof exp - strlen(exp), "%s%s%s %s", n++ ? ", " : " ", (cv->flags & 4) ? "saved " : "",
                     k_strings[cv->type], cv->name);
            if (cv->minValue != STR_NONE)
                snprintf(exp + strlen(exp), sizeof exp - strlen(exp), " (%s..%s)", k_strings[cv->minValue], k_strings[cv->maxValue]);
            snprintf(exp + strlen(exp), sizeof exp - strlen(exp), " at %#lx", CV_ADDR(c));
        }
        if (B->sig) {
            u64 *sv = find_symbol("asi_ns_bSignatures");
            snprintf(exp + strlen(exp), sizeof exp - strlen(exp), ", BOOL asi_ns_bSignatures (this plugin's, 1) at %#lx", sv ? sv[2] : 0);
        }
        snprintf(exp + strlen(exp), sizeof exp - strlen(exp), "; the console function daDumpAtlases() at ");
        CHECK(log_has(exp), "the plugin's hook ran inside the Core module initialization (%d variables, 2 functions)",
              n_present() - 1 + (B->sig != 0));
        if (!log_has(exp)) printf("    expected: %s\n", exp);
    }
    printf("[2a] the game declarations that declare the type DecapitatorGripMode (0x1404087d8), then what the end of the game\n"
           "     module's initialization does with its cvars: their default values are stored (0x140d73360)\n");
    g_quietLog = 1;
    ((fn_void)0x1404087D8ULL)();
    {
        u64 *sym = find_symbol("prj_dgmDecapitatorGripMode");
        typedef MSABI void (*fn_store_defaults)(u64 module);
        /* declared while the game module initializes, it would carry that module: a module of its own here */
        if (sym) { sym[6] = 0x5A5A; ((fn_store_defaults)0x140D73360ULL)(0x5A5A); }
        CHECK(sym && sym[8], "prj_dgmDecapitatorGripMode has its default value stored like the program's own cvars");
    }
    g_quietLog = 0;
    {
        char exp[256];
        snprintf(exp, sizeof exp, "declared: saved DecapitatorGripMode prj_dgmDecapitatorGripMode at %#lx (after the game declared its type)",
                 CV_ADDR(cv_index("prj_dgmDecapitatorGripMode")));
        CHECK(log_has(exp), "prj_dgmDecapitatorGripMode declared right after its type");
    }
    CHECK(!edlog_has("rror") && !edlog_has("arning"), "the program reported no error or warning while declaring them");
    if (edlog_has("rror") || edlog_has("arning")) print_block("program log", g_edLog);
    for (int c = 0; c < NCV; c++) {
        const CVarDef *cv = &k_defs[c];
        u64 *sym = find_symbol(cv->name);
        if (!CV_PRESENT(c)) {
            CHECK(!strcmp(cv->name, "prf_bShowProfiler") ? 1 : !sym, "%s is not declared by the plugin in this program", cv->name);
            continue;
        }
        u32 flags = sym ? *(u32 *)((u8 *)sym + 0x38) : 0;
        int nat = sym ? *(int *)((u8 *)sym + 0x48) : -1;
        const char *tn = sym ? resolved_type_name(sym) : 0;
        const char *want = k_strings[cv->type];
        CHECK(sym && sym[2] == CV_ADDR(c) && tn && !strcmp(tn, want) && flags == cv->flags && nat == (cv->minValue != STR_NONE ? 2 : 0),
              "symbol %s: var %#lx, type %s (the program finds it), flags %#x, %d attribute(s)", cv->name, sym ? sym[2] : 0,
              tn ? tn : "NOT FOUND", flags, nat);
    }
    {
        u64 *sym = find_symbol("asi_ns_bSignatures");
        if (B->sig) {
            u32 flags = sym ? *(u32 *)((u8 *)sym + 0x38) : 0;
            int nat = sym ? *(int *)((u8 *)sym + 0x48) : -1;
            const char *tn = sym ? resolved_type_name(sym) : 0;
            CHECK(sym && in_plugin(sym[2]) && *(int *)sym[2] == 1 && tn && !strcmp(tn, "BOOL") && flags == 0x10002 && nat == 0,
                  "symbol asi_ns_bSignatures: the plugin's variable %#lx = %d, type %s (the program finds it), flags %#x, %d "
                  "attribute(s)", sym ? sym[2] : 0, sym ? *(int *)sym[2] : -1, tn ? tn : "NOT FOUND", flags, nat);
        } else {
            CHECK(!sym, "asi_ns_bSignatures is not declared in the game");
        }
    }
    {
        int c = cv_index("res_bSaveInTextFormat");
        if (CV_PRESENT(c)) {
            u64 *sym = find_symbol("res_bSaveInTextFormat");
            CString *attrs = sym ? *(CString **)((u8 *)sym + 0x50) : 0;
            CHECK(attrs && !strcmp(attrs[0].str, "min") && !strcmp(attrs[1].str, "0") && !strcmp(attrs[2].str, "max") &&
                  !strcmp(attrs[3].str, "2"), "res_bSaveInTextFormat carries min=0, max=2");
        }
        u64 *sym = find_symbol("fnt_fConsoleFontScale");
        CString *attrs = sym ? *(CString **)((u8 *)sym + 0x50) : 0;
        CHECK(attrs && !strcmp(attrs[0].str, "min") && !strcmp(attrs[1].str, "0.5") && !strcmp(attrs[2].str, "max") &&
              !strcmp(attrs[3].str, "5.0"), "fnt_fConsoleFontScale carries min=0.5, max=5.0 (the program clamps it to that itself)");
    }
    {
        u64 *f = find_symbol("sdbDebugBreak");
        u64 ft = f ? f[4] : 0;
        CHECK(f && f[2] == AT(B->rvaSdbDebugBreak) && ft && *(int *)(ft + 8) == 9 && (*(u32 *)(ft + 0x20) & 0xC000) == 0x4000 &&
              *(u32 *)((u8 *)f + 0x38) == 0,
              "symbol sdbDebugBreak: the program's function %#lx, of a function type (kind %d) with the flags %#x (a script "
              "function: world scripts may call it), symbol flags %#x", f ? f[2] : 0, ft ? *(int *)(ft + 8) : -1,
              ft ? *(u32 *)(ft + 0x20) : 0, f ? *(u32 *)((u8 *)f + 0x38) : 0);
        if (f) {
            edlog_clear();
            int r = ((fn_int)f[2])();
            CHECK(r == 0 && edlog_has("sdbDebugBreak failed: not called from script debugging thread!"),
                  "called outside the script debugger: it returns %d and the program logs that it failed", r);
        }
    }
    {
        char exp[512];
        int n = 0;
        /* tstReportSuccess and tstReportFailure become console functions; tstStartTesting and tstStopTesting are left as
           the program declared them (flags 0) */
        static const char *const made[2] = { "tstReportSuccess", "tstReportFailure" };
        snprintf(exp, sizeof exp, "console functions: ");
        for (int j = 0; j < 2; j++)
            for (int k = 0; k < NUM_TST_FUNCTIONS; k++) {
                const u64 *rec = (const u64 *)AT(B->rvaTstTable) + B->tstName[k];
                if (strcmp((const char *)rec[0], made[j])) continue;
                n += snprintf(exp + n, sizeof exp - n, "%s%s() at %#lx", j ? ", " : "", (const char *)rec[0], rec[2]);
            }
        for (int k = 0; k < NUM_TST_FUNCTIONS; k++) {
            const u64 *rec = (const u64 *)AT(B->rvaTstTable) + B->tstName[k];
            const char *name = (const char *)rec[0];
            int console = !strcmp(name, made[0]) || !strcmp(name, made[1]);
            u64 *sym = find_symbol(name);
            u32 fl = sym ? *(u32 *)((u8 *)sym + 0x38) : ~0u;
            if (console)
                CHECK(sym && sym[2] == rec[2] && fl == 0x10002, "%s(): the program's symbol (function %#lx), flags %#x: a "
                      "console function now", name, sym ? sym[2] : 0, fl);
            else
                CHECK(sym && sym[2] == rec[2] && fl == 0, "%s(): the program's symbol (function %#lx), flags %#x: left as the "
                      "program declared it", name, sym ? sym[2] : 0, fl);
        }
        snprintf(exp + n, sizeof exp - n, " (the program's own, declared with the flags 0: 2 given the console flags 0x10002)");
        CHECK(log_has(exp), "logged: %s", exp);
        /* (their own code needs the program's timer, which the harness does not start: not called here) */
    }
    {
        u64 *f = find_symbol("daDumpAtlases");
        u64 ft = f ? f[4] : 0;
        CHECK(f && in_plugin(f[2]) && ft && *(int *)(ft + 8) == 9 && *(u32 *)((u8 *)f + 0x38) == 0x10002,
              "symbol daDumpAtlases: function %#lx in the plugin, of a function type (kind %d), flags %#x", f ? f[2] : 0,
              ft ? *(int *)(ft + 8) : -1, f ? *(u32 *)((u8 *)f + 0x38) : 0);
        if (f) {
            printf("[2b] daDumpAtlases() through its symbol\n");
            test_dump_atlases(f[2]);
        }
    }
    show_values("md_bLoadIncompatibleTypes", "0", "0");
    for (int c = 0; c < NCV; c++) {
        char cur[64], def[64];
        if (!CV_PRESENT(c)) continue;
        int ok = get_values(k_defs[c].name, cur, def);
        CHECK(ok && !strcmp(cur, def), "%s: current %s, default %s", k_defs[c].name, cur, def);
    }

    printf("[3] assigning values through the program's cvar assignment (0x140d25fa0)\n");
    for (int c = 0; c < NCV; c++) {
        char cur[64], def[64];
        if (!CV_PRESENT(c)) continue;
        get_values(k_defs[c].name, cur, def);
        u32 next = *(volatile u32 *)(CV_ADDR(c) + 4), before = *(volatile u32 *)CV_ADDR(c);
        if (k_defs[c].type == STR_DGM) {
            assign(k_defs[c].name, "2");
            int v2 = *(volatile int *)CV_ADDR(c);
            char shown[64], d2[64];
            get_values(k_defs[c].name, shown, d2);
            assign(k_defs[c].name, cur);
            CHECK(v2 == 2 && *(volatile u32 *)CV_ADDR(c) == before && *(volatile u32 *)(CV_ADDR(c) + 4) == next,
                  "%s = 2 wrote %d to %#lx (shown as %s), back to %s", k_defs[c].name, v2, CV_ADDR(c), shown, cur);
        } else if (k_defs[c].type == STR_FLOAT) {
            assign(k_defs[c].name, "1.5");
            float v = *(volatile float *)CV_ADDR(c);
            assign(k_defs[c].name, cur);
            CHECK(v == 1.5f && *(volatile u32 *)CV_ADDR(c) == before && *(volatile u32 *)(CV_ADDR(c) + 4) == next,
                  "%s = 1.5 wrote %g to %#lx, back to %s", k_defs[c].name, v, CV_ADDR(c), cur);
        } else {
            assign(k_defs[c].name, "1");
            int v1 = *(volatile int *)CV_ADDR(c);
            assign(k_defs[c].name, "0");
            int v0 = *(volatile int *)CV_ADDR(c);
            assign(k_defs[c].name, cur);
            CHECK(v1 == 1 && v0 == 0 && *(volatile u32 *)CV_ADDR(c) == before && *(volatile u32 *)(CV_ADDR(c) + 4) == next,
                  "%s = 1 wrote 1 to %#lx, = 0 wrote 0, back to %s", k_defs[c].name, CV_ADDR(c), cur);
        }
    }

    printf("[3b] typing \"name = value\" in the console: the program's script write handler (0x140c5d520)\n");
    write_jmp(0x140C50F30ULL, (void *)fake_index2addr);   /* Lua stack slot -1: the value  */
    write_jmp(0x140C523F0ULL, (void *)fake_tolstring);    /* Lua stack slot -2: the name   */
    static const struct { const char *name; double value; int expect; } cases[] = {
#ifndef HARNESS_GAME
        { "res_bSaveInTextFormat", 1, 1 }, { "res_bSaveInTextFormat", 2, 2 },
        { "res_bSaveInTextFormat", 5, 2 }, { "res_bSaveInTextFormat", -3, 0 },
#endif
        { "hud_bShowGeometryInfo", 1, 1 }, { "hud_bShowGeometryInfo", 2, 1 }, { "hud_bShowGeometryInfo", 0, 0 },
        { "md_iReportUnusedObjects", 2, 2 }, { "md_iReportUnusedObjects", 0, 0 },
        { "ts_iAimingMode", 2, 2 }, { "ts_iAimingMode", 1, 1 },
        { "prj_bTopShooter", 1, 1 }, { "prj_bTopShooter", 0, 0 },
        { "ren_bFreezeVisibility", 1, 1 }, { "ren_bFreezeVisibility", 2, 1 }, { "ren_bFreezeVisibility", 0, 0 },
#ifndef HARNESS_GAME
        { "res_bSaveInTextFormat", 2, 2 },
#endif
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        console_set(cases[i].name, cases[i].value);
        int got = *(volatile int *)CV_ADDR(cv_index(cases[i].name));
        CHECK(got == cases[i].expect, "%s = %g  ->  %d", cases[i].name, cases[i].value, got);
    }
    {
        int c = cv_index("prj_dgmDecapitatorGripMode");
        console_set("prj_dgmDecapitatorGripMode", 2);
        int v = *(volatile int *)CV_ADDR(c);
        char cur[64], def[64];
        get_values("prj_dgmDecapitatorGripMode", cur, def);
        CHECK(v == 2, "prj_dgmDecapitatorGripMode = 2  ->  %d (the console shows: current %s, default %s)", v, cur, def);
        console_set("prj_dgmDecapitatorGripMode", 1);
    }
    {
        console_set("men_fAttractDelay", 12.25);
        float f = *(volatile float *)CV_ADDR(cv_index("men_fAttractDelay"));
        CHECK(f == 12.25f, "men_fAttractDelay = 12.25  ->  %g", f);
        console_set("men_fAttractDelay", 50);
    }

    printf("[3c] ren_bFreezeVisibility and the renderer's own step that reads it (0x140bf7ba0)\n");
    {
        volatile int *v = (volatile int *)CV_ADDR(cv_index("ren_bFreezeVisibility"));
        console_set("ren_bFreezeVisibility", 1);
        edlog_clear();
        ((fn_void)FREEZE_VISIBILITY_FN)();
        CHECK(*v == 2 && edlog_has("Visibility is now frozen!\n"),
              "ren_bFreezeVisibility = 1, then the renderer's step: %d (frozen), console: \"Visibility is now frozen!\"", *v);
        edlog_clear();
        ((fn_void)FREEZE_VISIBILITY_FN)();
        CHECK(*v == 2 && !edlog_has("Visibility is now frozen!"), "stays frozen (2), no second message");
        char cur[64], def[64];
        get_values("ren_bFreezeVisibility", cur, def);
        CHECK(!strcmp(cur, "2") && !strcmp(def, "0"), "the console shows it as: current %s, default %s", cur, def);
        console_set("ren_bFreezeVisibility", 0);
        ((fn_void)FREEZE_VISIBILITY_FN)();
        CHECK(*v == 0, "ren_bFreezeVisibility = 0 unfreezes; the renderer's step leaves it at 0");
    }
#ifndef HARNESS_GAME
    show_values("res_bSaveInTextFormat", "2", "0");
    printf("[4] the world saving with res_bSaveInTextFormat set through the console\n");
    console_set("res_bSaveInTextFormat", 0);
    test_text_save();
    console_set("res_bSaveInTextFormat", 2);
    printf("[5] the command \"Code name\" on the program's registered types\n");
    {
        u64 exec = register_command_fake();
        if (exec) test_codenames_real(exec);
    }
#endif
}

/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    const char *exePath = argc > 1 ? argv[1] : EXE_FILE;
    const char *pluginPath = argc > 2 ? argv[2] : "Sam2017_MoreConsoleCommandsSED.asi";
    if (argc > 3) g_mode = argv[3];
    setvbuf(stdout, 0, _IONBF, 0);

    struct sigaction sa = { 0 };
    sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);

    load_editor(exePath);
    B = find_build();
    setup_teb();
    install_memory_standins();
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\" EXE_FILE, g_exePathW, 512);
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\plugins\\Sam2017_MoreConsoleCommandsSED.asi", g_selfPathW, 512);
    g_plugin = load_plugin(pluginPath, &g_pluginSize);
    printf(EXE_FILE " of %ls mapped at %p, plugin at %p\n", B->date, (void *)g_exe, (void *)g_plugin);

    if (!strcmp(g_mode, "full")) {
        env_set("SAM2017_ASI_WINDOW", "1");
        printf("[1] install (loaded by msimg32.dll before the program starts)\n");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        printf("[2] Core module initializer -> RegisterDeclarations\n");
        test_registration_with_fake();
        printf("[2b] asi_ns_bSignatures and its thread\n");
        test_signatures();
        printf("[3] daDumpAtlases() with made-up atlases\n");
        if (g_fnDumpAtlases) test_dump_atlases(g_fnDumpAtlases);
#ifndef HARNESS_GAME
        printf("[4] the world saving: the 9 bytes' stub with res_bSaveInTextFormat 0, 1, 2\n");
        test_text_save();
        printf("[5] editor startup -> command and shortcut (recording fakes), then the command on made-up types\n");
        {
            u64 exec = register_command_fake();
            if (exec) test_codenames_fake(exec);
        }
#endif
    } else if (!strcmp(g_mode, "realcore")) {
        env_set("SAM2017_ASI_WINDOW", "1");
        printf("[1] install (loaded by msimg32.dll before the program starts)\n");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        test_real_core();
        test_ini();
#ifndef HARNESS_GAME
    } else if (!strcmp(g_mode, "realcmd")) {
        env_set("SAM2017_ASI_WINDOW", "1");
        printf("[1] install (loaded by msimg32.dll before the program starts)\n");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        test_command_real();
    } else if (!strcmp(g_mode, "badgetter")) {
        printf("[*] the metadata name getter at 0x140da4700 was changed by something else (the old byte switch)\n");
        *(u8 *)0x140B732E3ULL = 0x20;
        env_set("SAM2017_ASI_WINDOW", "1");
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED: The program code it changes was already changed by something else (at 0x140da4700)"),
              "reported with its address");
        CHECK(g_boxes == 1, "user told with a message box");
        *(u8 *)0x140B732E3ULL = 0x18;
        CHECK(sites_untouched() && g_nprot == 0, "program code untouched, no page protection changed");
    } else if (!strcmp(g_mode, "textsave")) {
        printf("[*] another mod already changed the world saving (EB 28 at %#lx)\n", AT(B->rvaTEXT_SAVE) + 2);
        *(u8 *)(AT(B->rvaTEXT_SAVE) + 2) = 0xEB;
        env_set("SAM2017_ASI_WINDOW", "1");
        g_dllMain(g_plugin, 1, (void *)1);
        char msg[160];
        snprintf(msg, sizeof msg, "NOT APPLIED: The program code it changes was already changed by something else (at %#lx)",
                 AT(B->rvaTEXT_SAVE));
        CHECK(log_has(msg), "conflict reported with its address");
        CHECK(g_boxes == 1, "user told with a message box");
        *(u8 *)(AT(B->rvaTEXT_SAVE) + 2) = 0x74;
        CHECK(sites_untouched() && g_nprot == 0, "nothing patched, no page protection changed");
#endif
    } else if (!strcmp(g_mode, "cookie")) {
        printf("[*] install by another early loader (no SAM2017_ASI_WINDOW, /GS cookie still default)\n");
        test_install_ok();
    } else if (!strcmp(g_mode, "late")) {
        printf("[*] loaded after the program started\n");
        *(u64 *)AT(B->rvaSECURITY_COOKIE) = 0x1234567890ULL;      /* CRT already initialized the cookie */
        g_dllMain(g_plugin, 1, 0);
        CHECK(log_has("NOT APPLIED: It was loaded after the program had started"), "logged as not applied (late)");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "Sam2017_MoreConsoleCommandsSED.asi was not applied to " EXE_FILE "."),
              "user told once with a message box");
        CHECK(sites_untouched(), "program code untouched");
        CHECK(g_nprot == 0, "no page protection changed");
    } else if (!strcmp(g_mode, "twice")) {
        printf("[*] two copies of the plugin (e.g. in scripts\\ and plugins\\)\n");
        env_set("SAM2017_ASI_WINDOW", "1");
        test_install_ok();
        u8 *t0 = rel32_target(AT(B->sites[SITE_CORE_DECLARATIONS].rva));
        u32 sz2; u8 *second = load_plugin(pluginPath, &sz2);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "second copy skips");
        CHECK(rel32_target(AT(B->sites[SITE_CORE_DECLARATIONS].rva)) == t0, "first copy's redirect kept");
        env_set("SAM2017_MoreConsoleCommandsSED", 0);       /* even without the marker variable */
        g_logLen = 0; g_logText[0] = 0;
        u8 *third = load_plugin(pluginPath, &sz2);
        g_dllMain(third, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "third copy recognizes the stub signature");
        CHECK(g_boxes == 0, "no message box");
    } else if (!strcmp(g_mode, "sigchanged")) {
        /* the exe already has the signature writing turned off by hand (the 90s at the second place): the plugin applies
           everything else, without asi_ns_bSignatures */
        if (!B->sig) { printf("  (the game has no signature places)\n"); printf("%s: %d failure(s)\n", g_mode, g_failures); return 0; }
        u64 at = AT(B->sig[1].rva);
        printf("[*] the second signature place is already 90 90 (%#lx)\n", at);
        *(u16 *)at = 0x9090;
        g_sigAbsent = 1;
        env_set("SAM2017_ASI_WINDOW", "1");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        char msg[200];
        snprintf(msg, sizeof msg, "asi_ns_bSignatures not added: the program code at %#lx is not the original", at);
        CHECK(log_has(msg), "logged: %s", msg);
        test_registration_with_fake();
        CHECK(!g_sigVar && g_threads == 0, "no asi_ns_bSignatures, no thread");
        CHECK(*(u16 *)at == 0x9090, "the 90 90 left as they were");
    } else if (!strcmp(g_mode, "conflict")) {
        int s = NUM_SITES - 1;                             /* the editor: PleaseShowNode's call; the game: the testing declarations */
        while (!B->sites[s].rva) s--;
        u64 site = AT(B->sites[s].rva);
        printf("[*] another mod already changed one of the calls (%#lx)\n", site);
        env_set("SAM2017_ASI_WINDOW", "1");
        *(int32_t *)(site + 1) += 0x10;
        g_dllMain(g_plugin, 1, (void *)1);
        char msg[160];
        snprintf(msg, sizeof msg, "NOT APPLIED: The program code it changes was already changed by something else (at %#lx)", site);
#ifdef HARNESS_GAME
        /* the game's calls it redirects are the declarations' registrations, which it finds as such (lea rcx,[table] ;
           call RegisterDeclarations): one that calls something else is not found */
        CHECK(log_has(msg) || log_has("NOT APPLIED: This version of the program is not compatible with it: a place it uses "
                                      "was not found ("), "conflict reported (%s)", strstr(g_logText, "NOT APPLIED"));
#else
        CHECK(log_has(msg), "conflict reported with its address");
#endif
        CHECK(g_boxes == 1, "user told with a message box");
        *(int32_t *)(site + 1) -= 0x10;
        CHECK(sites_untouched(), "nothing else patched");
        CHECK(g_nprot == 0, "no page protection changed");
    } else if (!strcmp(g_mode, "relied")) {
        printf("[*] code the plugin relies on was changed (the atlas lock in the atlas clear-all)\n");
        env_set("SAM2017_ASI_WINDOW", "1");
        u64 region = 0;
        for (u32 i = 0; i < B->numVerify; i++)
            if (B->verify[i].len == 0x70) region = AT(B->verify[i].rva);
        *(u8 *)(region + 0x10) ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(region && log_has("NOT APPLIED: This version of the program is not compatible with it: the program code it "
                                "relies on is different ("), "reported as not compatible (%s)", strstr(g_logText, "NOT APPLIED"));
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible"), "user told with a message box");
        CHECK(sites_untouched(), "program code untouched");
        CHECK(g_nprot == 0, "no page protection changed");
        *(u8 *)(region + 0x10) ^= 1;
    } else if (!strcmp(g_mode, "noplace")) {
        /* the code around a call it redirects is different: the place is not found (a program changed there) */
        int s = SITE_CORE_DECLARATIONS + 1;
        while (!B->sites[s].rva) s++;
        u64 site = AT(B->sites[s].rva);
        u8 saved[64];
        printf("[*] the code around one of the calls it redirects is different (%#lx)\n", site);
        memcpy(saved, (void *)(site - 24), 64);
        for (int k = 0; k < 64; k++) if (k < 24 || k >= 29) ((u8 *)(site - 24))[k] = 0xCC;
        env_set("SAM2017_ASI_WINDOW", "1");
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED: This version of the program is not compatible with it: a place it uses was not found ("),
              "reported as not compatible (%s)", strstr(g_logText, "NOT APPLIED"));
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible"), "user told with a message box");
        memcpy((void *)(site - 24), saved, 64);
        CHECK(sites_untouched(), "program code untouched");
        CHECK(g_nprot == 0, "no page protection changed");
    } else if (!strcmp(g_mode, "otherexe")) {
        printf("[*] loaded by another program (OtherProgram.exe) from the same plugins folder\n");
        utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\OtherProgram.exe", g_exePathW, 512);
        env_set("SAM2017_ASI_WINDOW", "1");
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("nothing to do: OtherProgram.exe is neither Sam2017_SeriousEditor.exe nor Sam2017_Unrestricted.exe"),
              "logs 'nothing to do' for another program");
        CHECK(g_boxes == 0, "no message box");
        CHECK(sites_untouched(), "program code untouched");
    } else if (!strcmp(g_mode, "wrongbuild")) {
        /* a build it was not made from (another TimeDateStamp, SizeOfImage and CheckSum), with the same code: it does not
           know builds, it finds what it uses */
        printf("[*] another build of " EXE_FILE " with the same code\n");
        u32 nt = pe_nt(g_exe);
        *(u32 *)(g_exe + nt + 8) = 0x5D000000;
        *(u32 *)(g_exe + nt + 24 + 64) ^= 0x10101;
        env_set("SAM2017_ASI_WINDOW", "1");
        test_install_ok();
    } else {
        printf("unknown mode %s\n", g_mode);
        return 2;
    }
    printf("%s: %d failure(s)\n", g_mode, g_failures);
    return g_failures ? 1 : 0;
}

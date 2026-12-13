/*
 * Test harness for Sam2017_SS4Vehicles.asi (Linux x86-64): maps the original exe at 0x140000000, loads the plugin
 * with a fake kernel32 and runs the program's own code:
 *   - the plugin's DllMain -> its install (the call it redirects, the checks of the code it relies on);
 *   - the program's basic data types, its Core module initialization and its game module's declarations, in which
 *     the redirected call registers the plugin's table: the types the program made of it are checked (names, kinds,
 *     members, sizes, functions, inheritance against Fusion's own vehicle classes);
 *   - objects of every class made and deleted through the metadata functions the program got (defaults, arrays,
 *     Ptr<> references released at deletion, no leak);
 *   - a vehicle set up like CVehicleEntity sets up its components (parts from their properties, propulsion, steering,
 *     behaviors from their params), stepped like the entity steps them, on a made-up mechanism with a raycast vehicle
 *     joint: the wheels' engine forces, brakes, steering (Ackermann), the transmission, turbo, speed limits, the
 *     player's keys and the AI's desired movement, submerging, the wheel and skeleton adjusters, a wrapped behavior;
 *     then torn down like the entity does it (nothing left);
 *   - the other modes: loaded late, twice, a changed call, changed code it relies on, another program, another build.
 * Written for the editor of 7 June 2019; build.sh makes the other three builds' harnesses with apply_map.py.
 */
/* harness_base.inc: the harness infrastructure (from Sam2017_MoreConsoleCommandsSED's test harness) */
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
#else
#define EXE_FILE    "Sam2017_SeriousEditor.exe"
#endif
static u32 g_exeSize;
static u64 g_textEnd, g_rdataEnd, g_pdataStart;     /* section bounds of the mapped exe */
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
static int g_backtraces;
MSABI static u16 e_RtlCaptureStackBackTrace(u32 skip, u32 n, void **frames, u32 *hash)
{
    (void)skip; (void)n; (void)frames; if (hash) *hash = 0; g_backtraces++; return 0;
}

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
        { "RtlCaptureStackBackTrace", (void *)e_RtlCaptureStackBackTrace },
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
static long g_liveAllocs, g_untracks, g_badFrees;
/* [size, magic, element count (-1: one object), type] before each block */
static u8 *g_plugin;
static u32 g_pluginSize;
static long g_pluginAllocs;
static void *fa_alloc3(size_t n, s64 count, void *type, void *caller)
{
    u64 *p = malloc(n + 32);
    p[0] = n; p[1] = HDR_MAGIC; p[2] = (u64)count; p[3] = (u64)type;
    /* what the plugin allocates is filled like a debug heap's: nothing of it is zero by chance */
    if ((u8 *)caller >= g_plugin && (u8 *)caller < g_plugin + g_pluginSize) { memset(p + 4, 0xCD, n); g_pluginAllocs++; }
    g_liveAllocs++;
    return p + 4;
}
static void *fa_alloc(size_t n) { return fa_alloc3(n, -1, 0, 0); }
static void fa_free(void *q)
{
    if (!q) return;
    u64 *p = (u64 *)q - 4;
    if (p[1] != HDR_MAGIC) { g_badFrees++; return; }   /* not from these stand-ins (CRT path): leak it */
    p[1] = 0; g_liveAllocs--; free(p);
}
static size_t fa_size(void *q) { return q ? ((u64 *)q)[-4] : 0; }
static int fa_ours(const void *q) { return q && ((const u64 *)q)[-3] == HDR_MAGIC; }
MSABI static void *m_alloc_tag(int n, void *tag) { return fa_alloc3((size_t)(unsigned)n, -1, tag, __builtin_return_address(0)); }
MSABI static void *m_alloc3(int n, int count, void *tag) { return fa_alloc3((size_t)(unsigned)n, count, tag, __builtin_return_address(0)); }
MSABI static int m_count(void *p) { return p && fa_ours(p) ? (int)((u64 *)p)[-2] : 0; }
MSABI static void m_untrack(void *p, void *type) { (void)p; (void)type; g_untracks++; }
MSABI static void *m_alloc_flags(size_t n, int flags) { (void)flags; return fa_alloc(n); }
MSABI static void m_free(void *p) { fa_free(p); }
MSABI static void m_free_tag(void *p, void *tag) { (void)tag; fa_free(p); }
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

/* CString duplication (0x140B27620) with NULL treated as "": the C runtime's static
   constructors (which give global CStrings their value) do not run in this harness. */
MSABI static char *h_strdup(const char *s)
{
    if (!s) s = "";
    size_t n = strlen(s);
    if (!n) { (*(int *)0x14323E780ULL)++; return (char *)0x1429D9938ULL; }
    char *p = fa_alloc(n + 1);
    memcpy(p, s, n + 1);
    return p;
}

static void install_memory_standins(void)
{
    write_jmp(0x140B27620, (void *)h_strdup);
    write_jmp(0x140B20290, (void *)editor_log_sink);
    write_jmp(0x140B20C00, (void *)m_alloc_tag);
    write_jmp(0x140B20B40, (void *)m_alloc3);
    write_jmp(0x140B213B0, (void *)m_alloc_flags);   /* 0x140B213A0 jumps here */
    write_jmp(0x140B20F70, (void *)m_free);
    write_jmp(0x140B21070, (void *)m_free_tag);
    write_jmp(0x140B214B0, (void *)m_count);      /* the element count of an array */
    write_jmp(0x140B218D0, (void *)m_realloc);
    write_jmp(0x140B216E0, (void *)m_untrack);    /* the per-type allocation statistics */
#ifndef HARNESS_GAME
    write_jmp(0x140B20E00, (void *)m_calloc);        /* (the game has no such function) */
#endif
    write_jmp(0x140B20710, (void *)m_unexpected);    /* allocator state: must not be reached */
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
    if (a >= EXE_BASE + 0x1000 && a < g_textEnd) guess = 0x20;          /* .text  */
    else if (a >= g_textEnd && a < g_rdataEnd) guess = 0x02;  /* .rdata */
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
        else if (a < g_textEnd) prot = 0x20;                          /* .text  */
        else if (a < g_rdataEnd) prot = 0x02;                          /* .rdata */
        else if (a >= g_pdataStart) prot = 0x02;                         /* .pdata, .rsrc... */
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
    /* next to the program: <exe name without extension>.asi.log */
    if (!strstr(logName, "\\Bin\\x64\\") || !strstr(logName, ".asi.log")) { printf("  !! log file name: %s\n", logName); g_failures++; }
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
    {
        u32 tls = dir_rva(g_exe, 9, 0);                       /* the exe's TLS template (index 0) */
        u64 s = *(u64 *)(g_exe + tls), e = *(u64 *)(g_exe + tls + 8);
        memcpy(tlsArray[0], (void *)s, e - s);
    }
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
    {
        u16 nsec = *(const u16 *)(file + nt + 6), optsz = *(const u16 *)(file + nt + 20);
        const u8 *sh = file + nt + 24 + optsz;
        for (int i = 0; i < nsec; i++) {
            u64 s = EXE_BASE + *(const u32 *)(sh + 40 * i + 12), e = s + *(const u32 *)(sh + 40 * i + 8);
            if (!memcmp(sh + 40 * i, ".text", 6)) g_textEnd = e;
            if (!memcmp(sh + 40 * i, ".rdata", 7)) g_rdataEnd = e;
            if (!memcmp(sh + 40 * i, ".pdata", 7)) g_pdataStart = s;
        }
    }
    g_thunks = mmap(0, 32 * 1024, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    resolve_imports(g_exe, editor_import);
    free(file);
}


#include <math.h>

static const ExeBuild *find_build(void)
{
    u32 nt = pe_nt(g_exe);
    u32 ts = *(u32 *)(g_exe + nt + 8), soi = *(u32 *)(g_exe + nt + 24 + 56), cks = *(u32 *)(g_exe + nt + 24 + 64);
    for (int b = 0; b < NUM_BUILDS; b++)
        if (g_builds[b].timeDateStamp == ts && g_builds[b].sizeOfImage == soi && g_builds[b].checkSum == cks) return &g_builds[b];
    printf("the mapped exe (TimeDateStamp %#x) is not one of the plugin's builds\n", ts);
    exit(2);
}

static int log_has(const char *s) { return strstr(g_logText, s) != 0; }
static int in_plugin(u64 a) { return a >= (u64)g_plugin && a < (u64)g_plugin + g_pluginSize; }
static u8 *rel32_target(u64 site) { u8 *s = (u8 *)site; return s + 5 + *(int32_t *)(s + 1); }
static int site_untouched(void) { return !memcmp((void *)AT(B->rvaSite), B->siteOrig, 5); }

typedef MSABI void (*fn_void)(void);
typedef MSABI void (*fn_init_module)(const char *name);
typedef MSABI const char *(*fn_id_to_str)(u64 id);
typedef MSABI u64 *(*fn_name_id)(u64 *out, const char *name);
typedef MSABI u64 (*fn_resolve_type)(u64 *typeRef);
typedef MSABI int (*fn_derived)(void *type, void *base);
typedef MSABI void (*fn_ptr_ref)(void *res, void **slot);
typedef MSABI void *(*fn_obj)(void *obj);
typedef MSABI void (*fn_obj_void)(void *obj);
typedef MSABI void (*fn_obj_ptr)(void *obj, void *p);
typedef MSABI void (*fn_dtor)(void *obj, int flags);
typedef MSABI void *(*fn_md_new)(u64 *out, void *type, int count);
typedef MSABI void (*fn_md_delete)(u64 *v, int count);
typedef MSABI void *(*fn_md_dyntype)(u64 *out, u64 *in);
typedef MSABI void (*fn_md_ref)(u64 *v);

static const char *id_str(u64 id) { return ((fn_id_to_str)0x140B2A700ULL)(id); }
static u64 ident(const char *s) { u64 id = 0; ((fn_name_id)0x140B2A720ULL)(&id, s); return id; }
static void *find_type(const char *name) { u64 ref[2] = { 0, ident(name) }; return (void *)((fn_resolve_type)0x140B2E330ULL)(ref); }
static int derived(void *t, void *base) { return ((fn_derived)AT(B->rvaIsDerivedFrom))(t, base); }
static void ptr_set(void **slot, void *res) { if (res) ((fn_ptr_ref)AT(B->rvaPtrAddRef))(res, slot); *slot = res; }
static void *vcall(void *obj, int slot) { return ((fn_obj)(*(u64 **)obj)[slot])(obj); }
static void vcall2(void *obj, int slot, void *a) { ((fn_obj_ptr)(*(u64 **)obj)[slot])(obj, a); }
static u32 refcount(void *res) { return *(u32 *)((u8 *)res + 0xC); }

#define TYPE_KIND(t)     (*(int *)((u8 *)(t) + 0x08))
#define TYPE_NAME(t)     (*(u64 *)((u8 *)(t) + 0x10))
#define TYPE_NMEMBERS(t) (*(int *)((u8 *)(t) + 0x80))
#define TYPE_MEMBERS(t)  (*(u8 **)((u8 *)(t) + 0x88))
#define TYPE_FUNCS(t)    (*(u64 **)((u8 *)(t) + 0x30))      /* the metadata functions, by flag bit */
#define MEMBER_SIZE      0x68
#define MEMBER_DISPLAY(m) (*(u64 *)((m) + 0x18))
#define MEMBER_CODE(m)    (*(u64 *)((m) + 0x20))

/* ------------------------------------------------------------------ */
/* The plugin's table, read back from its image                        */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *type; int byIndex; u64 id; const char *display, *code, *idText; u64 offset, flags; int nAttrs;
    const char *attrs[4];
} DMember;
typedef struct {
    int kind; const char *name, *base, *display; u64 size, flags, maxId; int nMembers; DMember m[24];
    int nFuncs; u64 funcs[8][2]; void **slot;
    u64 enumValues[8]; const char *enumNames[8]; int nEnum;
} DRec;
static DRec g_rec[64];
static int g_nrec;
static u64 *g_table;

static u64 *find_plugin_table(void)
{
    const char *want = "Ptr<CVehicleBehaviorParams>";
    u64 str = 0;
    for (u32 i = 0; i + 28 < g_pluginSize; i++) if (!memcmp(g_plugin + i, want, 28)) { str = (u64)(g_plugin + i); break; }
    if (!str) return 0;
    for (u32 i = 0; i + 8 <= g_pluginSize; i += 8)
        if (*(u64 *)(g_plugin + i) == str) {
            u64 *t = (u64 *)(g_plugin + i) - 3;
            if (t[0] == 1 && t[1] == 11 && t[2] == 0) return t;
        }
    return 0;
}

static int parse_table(u64 *q)
{
    g_nrec = 0;
    while (*q != (u64)-1 && g_nrec < 64) {
        DRec *r = &g_rec[g_nrec++];
        memset(r, 0, sizeof *r);
        if (q[0] != 1) { printf("  record %d: not a type record (%#lx)\n", g_nrec - 1, q[0]); return 0; }
        r->kind = (int)q[1];
        r->name = (const char *)q[3];
        r->size = q[5];
        if (r->kind == 2 || r->kind == 7 || r->kind == 11) { r->base = (const char *)q[9]; q += 10; continue; }
        if (r->kind == 1) {
            r->nEnum = (int)q[9];
            q += 10;
            for (int i = 0; i < r->nEnum; i++, q += 3) { r->enumValues[i] = q[0]; r->enumNames[i] = (const char *)q[1]; }
            r->slot = (void **)*q++;
            continue;
        }
        if (r->kind != 5) { printf("  record %d: kind %d\n", g_nrec - 1, r->kind); return 0; }
        r->maxId = q[4]; r->flags = q[6];
        if (q[8] != 1) return 0;
        r->base = (const char *)q[9]; r->display = (const char *)q[10];
        r->nMembers = (int)q[12];
        q += 13;
        for (int i = 0; i < r->nMembers; i++) {
            DMember *m = &r->m[i];
            m->byIndex = q[0] == 2;
            m->type = m->byIndex ? g_rec[q[1]].name : (const char *)q[1];
            m->id = q[2]; m->display = (const char *)q[3]; m->code = (const char *)q[4]; m->idText = (const char *)q[5];
            m->offset = q[7]; m->flags = q[8]; m->nAttrs = (int)q[11];
            q += 12;
            for (int k = 0; k < m->nAttrs && k < 2; k++, q += 2) { m->attrs[2 * k] = (const char *)q[0]; m->attrs[2 * k + 1] = (const char *)q[1]; }
        }
        if (q[0] != 0 || q[1] != 0) { printf("  class %s: methods %lu, attributes %lu\n", r->name, q[0], q[1]); return 0; }
        r->nFuncs = (int)q[2];
        q += 3;
        for (int i = 0; i < r->nFuncs; i++, q += 2) { r->funcs[i][0] = q[0]; r->funcs[i][1] = q[1]; }
        r->slot = (void **)*q++;
    }
    return *q == (u64)-1;
}
static DRec *rec(const char *name) { for (int i = 0; i < g_nrec; i++) if (!strcmp(g_rec[i].name, name)) return &g_rec[i]; return 0; }
static u64 rec_func(DRec *r, u64 flag) { for (int i = 0; i < r->nFuncs; i++) if (r->funcs[i][0] == flag) return r->funcs[i][1]; return 0; }
static void *rec_type(const char *name) { DRec *r = rec(name); return r && r->slot ? *r->slot : 0; }

/* objects through the metadata functions the plugin gave the program */
static void *md_new(const char *cls, int count)
{
    DRec *r = rec(cls);
    u64 out[2] = { 0, 0 };
    if (!r || !rec_func(r, 1)) { printf("  no new function for %s\n", cls); g_failures++; return 0; }
    ((fn_md_new)rec_func(r, 1))(out, *r->slot, count);
    return (void *)out[1];
}
static void md_delete(const char *cls, void *obj, int count)
{
    DRec *r = rec(cls);
    u64 v[2] = { (u64)(r ? *r->slot : 0), (u64)obj };
    ((fn_md_delete)rec_func(r, 2))(v, count);
}
static void *obj_type(void *obj) { return vcall(obj, 0); }
/* the program deletes its vehicle's components so (CVehicleEntity, slot 37) */
static void delete_like_vehicle(void *obj)
{
    void *t = obj_type(obj);
    ((fn_obj_ptr)AT(B->rvaUntrack))(obj, t);
    ((fn_dtor)(*(u64 **)obj)[1])(obj, 0);
    ((fn_obj_void)AT(B->rvaFree))(obj);
}

/* ------------------------------------------------------------------ */
/* Install                                                             */
/* ------------------------------------------------------------------ */

static void test_install_ok(void)
{
    char applied[200];
    g_dllMain(g_plugin, 1, (void *)1);
    snprintf(applied, sizeof applied, "] applied to " EXE_FILE " (1 call redirect at %#lx, stub at ", AT(B->rvaSite));
    CHECK(log_has(applied), "the plugin reports it was applied (%s...)", applied + 2);
    u8 *site = (u8 *)AT(B->rvaSite);
    u8 *stub = site[0] == 0xE8 ? rel32_target(AT(B->rvaSite)) : 0;
    u8 *block = (u8 *)((u64)stub & ~0xFFFFULL);
    CHECK(stub && !in_plugin((u64)stub) && *(u32 *)block == 0x56345353u && !strcmp((char *)block + 8, "Sam2017_SS4Vehicles") &&
          stub == block + 0x40, "the call at %#lx goes to the plugin's stub %p (signed \"SS4V\")", AT(B->rvaSite), (void *)stub);
    CHECK(stub && stub[0] == 0xFF && stub[1] == 0x25 && in_plugin(*(u64 *)(stub + 6)), "the stub jumps into the plugin (%#lx)",
          stub ? *(u64 *)(stub + 6) : 0);
    CHECK(g_pinned, "the plugin pinned itself");
}

/* ------------------------------------------------------------------ */
/* Registration                                                        */
/* ------------------------------------------------------------------ */

/* the function of the exe that contains an address (.pdata), followed to its primary entry */
static u64 function_start(u64 addr)
{
    u32 size, rva = dir_rva(g_exe, 3, &size), a = (u32)(addr - EXE_BASE);
    u32 *f = (u32 *)(g_exe + rva);
    for (u32 i = 0; i < size / 12; i++)
        if (f[3 * i] <= a && a < f[3 * i + 1]) {
            u32 begin = f[3 * i], unwind = f[3 * i + 2];
            for (int depth = 0; depth < 8; depth++) {
                u8 *ui = g_exe + unwind;
                if (!((ui[0] >> 3) & 4)) break;                      /* UNW_FLAG_CHAININFO: the primary entry follows */
                u32 *chained = (u32 *)(ui + 4 + 2 * ((ui[2] + 1) & ~1));
                begin = chained[0]; unwind = chained[2];
            }
            return EXE_BASE + begin;
        }
    return 0;
}

/* the game module's declarations: its function calls the module's start (with its name), then the initializers of
   its tables (one of them through the redirected call), then jumps to the module's end, which also resolves every
   type all modules declared - the Engine's too, not declared here: so the calls are made one by one, all but the end
   (a call before the jump) */
static int game_declarations(const char *name, int *calls)
{
    u64 f = function_start(AT(B->rvaSite));
    u8 *p = (u8 *)f;
    int n = 0;
    if (p[0] != 0x48 || p[1] != 0x83 || p[2] != 0xEC) { printf("  the game module's function %#lx starts with %02x %02x %02x\n", f, p[0], p[1], p[2]); return 0; }
    u8 *first = p + 4, *last;
    for (p = first; p[0] == 0xE8; p += 5) n++;
    if (!(p[0] == 0x48 && p[1] == 0x83 && p[2] == 0xC4 && p[4] == 0xE9) || n < 3) return 0;
    last = p - 5;                                     /* the module's end: not made */
    for (p = first; p < last; p += 5) {
        u8 *t = p + 5 + *(int32_t *)(p + 1);
        if (p == first) ((fn_init_module)t)(name);   /* the module's start */
        else ((fn_void)t)();
    }
    *calls = n - 2;
    return 1;
}

/* the initializer of the program's table of declarations that holds a type's slot (lea rcx, [table]; then a call or
   a jump to RegisterDeclarations), 0: none */
static u64 table_init_of_slot(u64 slot)
{
    u64 reg = AT(B->rvaRegisterDeclarations);
    for (u8 *p = g_exe + 0x1000; p + 12 < (u8 *)g_textEnd; p++) {
        if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D) continue;
        u8 *q = p + 7;
        if ((q[0] != 0xE8 && q[0] != 0xE9) || (u64)(q + 5 + *(int32_t *)(q + 1)) != reg) continue;
        u64 *t = (u64 *)(p + 7 + *(int32_t *)(p + 3));
        if ((u64)t < EXE_BASE || (u64)t >= EXE_BASE + g_exeSize) continue;
        for (int i = 0; i < 200000 && t[i] != (u64)-1; i++) if (t[i] == slot) return function_start((u64)p);
    }
    return 0;
}

static const char *const k_programBases[][2] = {
    { "CWheeledVehicleBehaviorParams", "CVehicleBehaviorParams" }, { "CWheeledVehicleSkeletonAdjusterScheme", "CResource" },
    { "CVehicleTransmissionParams", "CResource" }, { "CGroundPropulsionParams", "CVehiclePropulsionParams" },
    { "CGroundSteeringParams", "CVehicleSteeringParams" }, { "CICEngineParams", "CVehicleEngineParams" },
    { "CVehiclePropulsorParams", "CVehiclePartParams" }, { "CVehicleSuspensionParams", "CVehiclePartParams" },
    { "CVehiclePropulsorProperties", "CVehiclePartProperties" }, { "CVehicleSuspensionProperties", "CVehiclePartProperties" },
    { "CICEngineProperties", "CVehicleEngineProperties" }, { "CWheeledVehicleBehavior", "CVehicleBehavior" },
    { "CGroundPropulsion", "CVehiclePropulsion" }, { "CGroundSteering", "CVehicleSteering" }, { "CICEngine", "CVehicleEngine" },
    { "CVehiclePropulsor", "CVehiclePart" }, { "CVehicleSuspension", "CVehiclePart" },
    { "CTwoWheeledVehicleBehaviorParams", "CVehicleBehaviorParams" }, { "CTwoWheelVehicleSteeringParams", "CVehicleSteeringParams" },
    { "CTwoWheeledVehicleBehavior", "CVehicleBehavior" }, { "CTwoWheelVehicleSteering", "CVehicleSteering" },
};

static void test_registration(void)
{
    u64 reg = function_start(AT(B->rvaSite));
    printf("[2] the program's basic data types (0x140b416c0) and Core module (0x140b589d0), then its game module's "
           "declarations (%#lx, which holds the redirected call)\n", reg);
    install_memory_standins();                  /* (they replace code the plugin's install checks) */
    g_quietLog = 1;
    ((fn_void)0x140B416C0ULL)();
    ((fn_init_module)0x140B589D0ULL)((const char *)0x141C96DB8ULL);
    int calls = 0, decl = game_declarations("Game", &calls);
    /* and the Engine's tables with the classes the plugin uses: the joints and the motion handlers */
    {
        const u32 slots[5] = { B->rvaTS_RaycastVehicleJoint, B->rvaTS_WheelJoint, B->rvaTS_WheelAdjuster, B->rvaTS_SkelAdjuster,
                               B->rvaTS_BalanceJoint };
        u64 done[5] = { 0 };
        for (int i = 0; i < 5; i++) {
            u64 init = table_init_of_slot(AT(slots[i]));
            int seen = 0;
            for (int k = 0; k < i; k++) seen |= done[k] == init;
            done[i] = init;
            if (init && !seen) ((fn_void)init)();
        }
    }
    g_quietLog = 0;
    CHECK(decl && calls > 100, "the game module's %d declaration calls made", calls);
    CHECK(*(void **)AT(B->rvaTS_RaycastVehicleJoint) && *(void **)AT(B->rvaTS_WheelJoint) && *(void **)AT(B->rvaTS_WheelAdjuster) &&
          *(void **)AT(B->rvaTS_SkelAdjuster) && *(void **)AT(B->rvaTS_BalanceJoint),
          "and the Engine's tables of CRaycastVehicleJoint, CWheelJoint, CBalanceJoint and the two adjusters");
    CHECK(log_has("] declared 36 classes (25 concrete), the enumeration WheeledVehiclePhysicsModel and 6 compound types; table of "),
          "the plugin's hook registered its table while the game module declared its classes");
    g_table = find_plugin_table();
    CHECK(g_table && parse_table(g_table) && g_nrec == 43, "the table read back: %d records", g_nrec);
    if (!g_table) return;
    {
        int bad = 0;
        for (int i = 0; i < g_nrec; i++)
            if (strstr(g_edLog, g_rec[i].name)) { bad = 1; printf("    the program's log mentions %s\n", g_rec[i].name); }
        CHECK(!bad, "the program reported nothing about the plugin's types");
    }
    /* each class: what the program made of it */
    int nClasses = 0, okType = 0, okMembers = 0, okFuncs = 0, okFind = 0;
    for (int i = 0; i < g_nrec; i++) {
        DRec *r = &g_rec[i];
        if (r->kind != 5) continue;
        nClasses++;
        void *t = r->slot ? *r->slot : 0;
        if (t && TYPE_KIND(t) == 5 && !strcmp(id_str(TYPE_NAME(t)), r->name)) okType++;
        else printf("    %s: type %p\n", r->name, t);
        if (find_type(r->name) == t && t) okFind++;
        int mok = t && TYPE_NMEMBERS(t) == r->nMembers;
        for (int k = 0; mok && k < r->nMembers; k++) {
            u8 *m = TYPE_MEMBERS(t) + MEMBER_SIZE * k;
            if (strcmp(id_str(MEMBER_CODE(m)), r->m[k].code) || strcmp(id_str(MEMBER_DISPLAY(m)), r->m[k].display)) {
                printf("    %s member %d: %s / %s\n", r->name, k, id_str(MEMBER_CODE(m)), id_str(MEMBER_DISPLAY(m))); mok = 0;
            }
        }
        okMembers += mok;
        /* the program keeps the functions it was given: the type points to a table of them, one per flag bit */
        int fok = t && r->nFuncs && TYPE_FUNCS(t);
        for (int k = 0; fok && k < r->nFuncs; k++)
            if (TYPE_FUNCS(t)[__builtin_ctzll(r->funcs[k][0])] != r->funcs[k][1]) fok = 0;
        if (!fok) printf("    %s: its functions not in its type's table\n", r->name);
        okFuncs += fok;
    }
    CHECK(nClasses == 36 && okType == 36, "%d of %d classes registered with their names", okType, nClasses);
    CHECK(okFind == 36, "%d of 36 found by name by the program's type lookup", okFind);
    CHECK(okMembers == 36, "%d of 36 classes have their members (code names and display names) as declared", okMembers);
    CHECK(okFuncs == 36, "%d of 36 classes have their metadata functions in their type's table (by flag bit)", okFuncs);
    {
        DRec *e = rec("WheeledVehiclePhysicsModel");
        void *t = e && e->slot ? *e->slot : 0;
        CHECK(t && TYPE_KIND(t) == 1 && find_type("WheeledVehiclePhysicsModel") == t && e->nEnum == 3 &&
              !strcmp(e->enumNames[2], "WVPM_AUTO") && e->enumValues[2] == 2, "the enumeration WheeledVehiclePhysicsModel (3 values)");
    }
    /* the member offset and size fields: where the program keeps them for its own CVehiclePartProperties */
    {
        void *pp = find_type("CVehiclePartProperties");
        int offField = -1;
        if (pp && TYPE_NMEMBERS(pp) == 2)
            for (int f = 0; f < MEMBER_SIZE; f += 4)
                if (*(u32 *)(TYPE_MEMBERS(pp) + f) == 8 && *(u32 *)(TYPE_MEMBERS(pp) + MEMBER_SIZE + f) == 0x10) { offField = f; break; }
        int ok = offField >= 0, n = 0;
        for (int i = 0; ok && i < g_nrec; i++) {
            DRec *r = &g_rec[i];
            if (r->kind != 5) continue;
            void *t = *r->slot;
            for (int k = 0; k < r->nMembers; k++, n++)
                if (*(u32 *)(TYPE_MEMBERS(t) + MEMBER_SIZE * k + offField) != r->m[k].offset) {
                    printf("    %s::%s offset %#x, declared %#lx\n", r->name, r->m[k].code, *(u32 *)(TYPE_MEMBERS(t) + MEMBER_SIZE * k + offField), r->m[k].offset);
                    ok = 0;
                }
        }
        CHECK(ok, "all %d members at the offsets declared (the program's member offset field %#x, found on CVehiclePartProperties)", n, offField);
    }
    /* inheritance, against Fusion's own classes */
    {
        int ok = 1;
        for (size_t i = 0; i < sizeof k_programBases / sizeof k_programBases[0]; i++) {
            void *t = rec_type(k_programBases[i][0]), *b = find_type(k_programBases[i][1]);
            if (!t || !b || !derived(t, b)) { printf("    %s : %s ?\n", k_programBases[i][0], k_programBases[i][1]); ok = 0; }
        }
        CHECK(ok, "every class derives from the Fusion class it is declared on (%zu checked)", sizeof k_programBases / sizeof k_programBases[0]);
        ok = derived(rec_type("CVehicleWheelProperties"), find_type("CVehiclePartProperties")) &&
             derived(rec_type("CTelescopicSuspensionParams"), find_type("CVehiclePartParams")) &&
             derived(rec_type("CVehicleWheel"), find_type("CVehiclePart")) &&
             derived(rec_type("CManualTransmissionParams"), rec_type("CVehicleTransmissionParams")) &&
             derived(rec_type("CVehicleWheel"), rec_type("CGroundPropulsor")) &&
             !derived(rec_type("CVehicleWheelProperties"), find_type("CVehicleBehaviorParams")) &&
             !derived(rec_type("CGroundSteeringParams"), find_type("CVehiclePropulsionParams"));
        CHECK(ok, "deeper chains (CVehicleWheelProperties : ... : CVehiclePartProperties, CVehicleWheel : ... : CVehiclePart) and no wrong ones");
        CHECK(derived(rec_type("CWheeledVehicleBehaviorParams"), find_type("CResource")) &&
              derived(rec_type("CICEngineParams"), find_type("CResource")), "the params are resources (CResource)");
    }
    /* what the vehicle's params accept: Ptr<CVehicleBehaviorParams> etc. are the program's types (one per name) */
    {
        void *pb = find_type("Ptr<CVehicleBehaviorParams>");
        CHECK(pb && TYPE_KIND(pb) == 11, "Ptr<CVehicleBehaviorParams> is one type of the program (kind 11)");
    }
    /* the editor's New for the part params of vehicle parts: the flags of the program's member */
    {
        void *pp = find_type("CVehiclePartProperties"), *vp = find_type("CVehicleParams");
        u32 fl = 0, prop = 0;
        for (int k = 0; pp && k < TYPE_NMEMBERS(pp); k++)
            if (!strcmp(id_str(MEMBER_CODE(TYPE_MEMBERS(pp) + MEMBER_SIZE * k)), "vpp_pvppPartParams"))
                fl = *(u32 *)(TYPE_MEMBERS(pp) + MEMBER_SIZE * k + 0x3c);
        for (int k = 0; vp && k < TYPE_NMEMBERS(vp); k++)
            if (!strcmp(id_str(MEMBER_CODE(TYPE_MEMBERS(vp) + MEMBER_SIZE * k)), "vp_pvppPropulsionParams"))
                prop = *(u32 *)(TYPE_MEMBERS(vp) + MEMBER_SIZE * k + 0x3c);
#ifndef HARNESS_GAME
        CHECK(fl == 0xb && prop == 0xb && log_has("] the part params of vehicle parts can be made with New in the editor"),
              "CVehiclePartProperties::vpp_pvppPartParams now has the flags of vp_pvppPropulsionParams (%#x, %#x): New", fl, prop);
#else
        CHECK(fl == 0x8 && prop == 0xb && !log_has("can be made with New"),
              "the game: CVehiclePartProperties::vpp_pvppPartParams keeps its flags (%#x; the editor's New only)", fl);
#endif
    }
}

/* ------------------------------------------------------------------ */
/* Objects of every class                                              */
/* ------------------------------------------------------------------ */

static void test_objects(void)
{
    printf("[3] objects of every class through the metadata functions the program got\n");
    long live0 = g_liveAllocs;
    int ok = 1, n = 0;
    for (int i = 0; i < g_nrec; i++) {
        DRec *r = &g_rec[i];
        if (r->kind != 5 || (r->flags & 0x40)) continue;
        void *o = md_new(r->name, -1);
        void *t = *r->slot;
        int isPod = !strcmp(r->name, "CTransmissionGear");
        u64 in[2] = { (u64)t, (u64)o }, out[2] = { 0, 0 };
        ((fn_md_dyntype)rec_func(r, 8))(out, in);
        if (!o || (!isPod && obj_type(o) != t) || (void *)out[0] != t) { printf("    %s: object %p type %p\n", r->name, o, o ? (void *)out[0] : 0); ok = 0; }
        if (o) md_delete(r->name, o, -1);
        n++;
    }
    CHECK(ok && n == 25, "%d concrete classes: new, their dynamic type, delete", n);
    CHECK(g_liveAllocs == live0, "nothing left (%ld allocations more)", g_liveAllocs - live0);
    /* defaults (SS4's) */
    {
        u8 *w = md_new("CVehicleWheelParams", -1), *s = md_new("CTelescopicSuspensionParams", -1), *e = md_new("CICEngineParams", -1);
        u8 *t = md_new("CSimpleTransmissionParams", -1), *b = md_new("CWheeledVehicleBehaviorParams", -1), *p = md_new("CGroundPropulsionParams", -1);
        CHECK(*(float *)(w + 0x58) == 0.5f && *(float *)(w + 0x5c) == 0.4f && *(float *)(w + 0x60) == 1500.0f,
              "CVehicleWheelParams: radius 0.5, width 0.4, max braking torque 1500");
        CHECK(*(float *)(s + 0x58) == 150000.0f && *(float *)(s + 0x5c) == 1000.0f && *(float *)(s + 0x6c) == 1.0f,
              "CTelescopicSuspensionParams (its base's defaults): stiffness 150000, compression damping 1000, max travel 1");
        CHECK(*(float *)(e + 0x64) == 1000.0f && *(float *)(e + 0x68) == 6000.0f && !*(u64 *)(e + 0x58),
              "CICEngineParams: 1000..6000 rpm, no torque graph");
        CHECK(*(float *)(t + 0x58) == 0.7f, "CSimpleTransmissionParams (its base's default): efficiency 0.7");
        CHECK(*(int *)(b + 0x68) == 2 && *(float *)(b + 0x70) == 2.0f && *(float *)(b + 0x74) == 1.0f,
              "CWheeledVehicleBehaviorParams: physics model Auto, 2 s submerged, gravity multiplier 1");
        CHECK(*(u64 *)(p + 0x58) == ident("") && *(int *)(p + 0x68) == 0 && *(int *)(p + 0x70) == 16 && *(float *)(p + 0x88) == 3000.0f,
              "CGroundPropulsionParams: no engine part named, an empty propulsor list, handbrake 3000");
        CHECK(refcount(w) == 0 && !(*(u32 *)(w + 8) & 1), "a new resource: no references, loaded");
        md_delete("CVehicleWheelParams", w, -1); md_delete("CTelescopicSuspensionParams", s, -1); md_delete("CICEngineParams", e, -1);
        md_delete("CSimpleTransmissionParams", t, -1); md_delete("CWheeledVehicleBehaviorParams", b, -1);
        md_delete("CGroundPropulsionParams", p, -1);
    }
    {
        u8 *b = md_new("CTwoWheeledVehicleBehaviorParams", -1), *s = md_new("CTwoWheelVehicleSteeringParams", -1);
        u8 *o = md_new("CTwoWheeledVehicleBehavior", -1);
        CHECK(*(float *)(b + 0x58) == 30.0f && *(float *)(b + 0x5c) == 4000.0f && *(float *)(b + 0x60) == 3.0f &&
              *(float *)(b + 0x64) == 10.0f && *(float *)(b + 0x68) == 30.0f,
              "CTwoWheeledVehicleBehaviorParams: max lean 30, torque 4000, damping 3, idling lean 10, fly balancing 30 deg/s");
        CHECK(*(u64 *)(s + 0x58) == ident("") && *(u64 *)(s + 0x60) == ident("") && *(float *)(s + 0x68) == 30.0f &&
              !*(u64 *)(s + 0x70) && *(float *)(s + 0x78) == 30.0f && *(float *)(s + 0x7c) == 30.0f && *(float *)(s + 0x80) == 90.0f &&
              *(float *)(s + 0x84) == 3.0f && *(float *)(s + 0x88) == 3.0f && *(float *)(s + 0x8c) == 0 && *(float *)(s + 0x90) == 0,
              "CTwoWheelVehicleSteeringParams: no wheels named, 30 deg, accelerations 30, 90 deg/s, damping 3/3, no leaning speed or angle");
        CHECK(*(int *)(o + 0x20) == 1, "CTwoWheeledVehicleBehavior: vb_bBalanceBanking");
        md_delete("CTwoWheeledVehicleBehaviorParams", b, -1); md_delete("CTwoWheelVehicleSteeringParams", s, -1);
        md_delete("CTwoWheeledVehicleBehavior", o, -1);
    }
    /* an array of gears (the editor's CStaticStackArray<CTransmissionGear>) */
    {
        float *g = md_new("CTransmissionGear", 3);
        CHECK(g && m_count(g) == 3 && g[0] == 1.0f && g[1] == 2500.0f && g[2] == 1500.0f && g[3] == 1.0f && g[8] == 1500.0f,
              "an array of 3 gears: their count kept, each with ratio 1, shifts at 2500/1500 rpm");
        md_delete("CTransmissionGear", g, 3);
    }
    /* a Ptr<> reference: the part properties hold their params, release them when deleted */
    {
        u8 *props = md_new("CVehicleWheelProperties", -1), *params = md_new("CVehicleWheelParams", -1);
        ptr_set((void **)(props + 0x10), params);
        CHECK(refcount(params) == 1 && *(u64 *)(props + 0x8) == ident("") && *(u64 *)(props + 0x18) == ident(""),
              "CVehicleWheelProperties: part name and bones empty, its params referenced once");
        void *mine = 0;
        ptr_set(&mine, params);                             /* the test's own reference */
        md_delete("CVehicleWheelProperties", props, -1);
        CHECK(refcount(params) == 1, "deleting the properties released their reference");
        long before = g_liveAllocs;
        ((fn_ptr_ref)AT(B->rvaPtrRelease))(params, &mine);
        CHECK(g_liveAllocs == before - 1, "the last reference released: the program deleted the resource (CResource at zero references)");
    }
    CHECK(g_liveAllocs == live0, "nothing left (%ld allocations more)", g_liveAllocs - live0);
}

/* ------------------------------------------------------------------ */
/* A vehicle                                                           */
/* ------------------------------------------------------------------ */

typedef struct { float x, y, z; } V3;
typedef struct { void *data; int count, alloc, step, pad; } Arr;

static u8 *g_veh, *g_body, *g_mech, *g_joint, *g_op, *g_vparams, *g_renderable;
static u64 g_vehVt[512], g_jointVt[8], g_opVt[8], g_bodyVt[64];
static int g_otherBodyCalls, g_angSets;
static struct { float x, y, z; } g_angVel;                              /* the body's angular velocity */
static int g_turnOffs, g_otherVehCalls, g_attach, g_detach;
static void *g_attached[16];
static float g_dt = 1.0f / 60.0f;
#define VEH(off, T) (*(T *)(g_veh + (off)))
#define WI(i) ((u8 *)((Arr *)(g_joint + B->OFF_WheelInfos))->data + (u64)(i) * B->SIZE_WheelInfo)
#define WIF(i, off) (*(float *)(WI(i) + (off)))

MSABI static void *h_vehType(void *o) { (void)o; return *(void **)AT(B->rvaTS_VehicleEntity); }
MSABI static void *h_jointType(void *o) { (void)o; return *(void **)AT(B->rvaTS_RaycastVehicleJoint); }
MSABI static void *h_opType(void *o) { (void)o; return *(void **)AT(B->rvaTS_PlayerActorPuppetEntity); }
MSABI static void h_turnOff(void *o) { (void)o; g_turnOffs++; VEH(B->OFF_TurnedOn, int) = 0; }
MSABI static u64 h_vehOther(void) { g_otherVehCalls++; return 0; }
MSABI static u64 h_bodyOther(void) { g_otherBodyCalls++; return 0; }
MSABI static void h_getAngVel(void *b, void *w) { (void)b; memcpy(w, &g_angVel, 12); }
MSABI static void h_setAngVel(void *b, void *w) { (void)b; memcpy(&g_angVel, w, 12); g_angSets++; }
static int g_activates;
MSABI static void h_bodyActivate(void *b) { g_activates++; *(u32 *)((u8 *)b + B->OFF_AspectFlags) |= 2; }
MSABI static void *h_handleToPtr(u32 h) { return h == 0x77 ? g_op : 0; }
MSABI static float h_stepDelta(void *e) { return e == g_veh ? g_dt : -1.0f; }
MSABI static void h_attach(void *re, void *mh, int prio)
{
    (void)prio;
    if (re != g_renderable) { printf("  !! attach to %p\n", re); g_failures++; }
    for (int i = 0; i < g_attach; i++) if (g_attached[i] == mh) return;
    if (g_attach < 16) g_attached[g_attach++] = mh;
}
MSABI static void h_detach(void *re, void *mh) { (void)re; (void)mh; g_detach++; }

/* a behavior for the wheeled behavior to wrap (like Fusion's tank turret), and its params */
static int g_innerCalls[24];
static u8 *g_innerParams, *g_innerObj;
static u64 g_innerVt[24], g_innerParamsVt[24];
#define INNER_SLOT(n) MSABI static u64 h_inner##n(void *o, u64 a, u64 b) { (void)o; (void)a; (void)b; g_innerCalls[n]++; return 0; }
INNER_SLOT(2) INNER_SLOT(3) INNER_SLOT(4) INNER_SLOT(5) INNER_SLOT(6) INNER_SLOT(9) INNER_SLOT(10) INNER_SLOT(21)
MSABI static int h_inner8(void *o, void *a, int chain) { (void)o; (void)a; g_innerCalls[8]++; return chain + 1; }
MSABI static float h_inner15(void *o) { (void)o; g_innerCalls[15]++; return 0.5f; }
MSABI static void *h_innerType(void *o) { (void)o; return *(void **)AT(B->rvaTS_VehicleEntity); }   /* any type */
static int g_innerParamsZero;
MSABI static void h_innerDtor(void *o, int f)
{
    (void)f; g_innerCalls[1]++;
    void **slot = (void **)((u8 *)o + 0x10);
    if (*slot) ((fn_ptr_ref)AT(B->rvaPtrRelease))(*slot, slot);
}
MSABI static void h_innerParamsZero(void *o) { (void)o; g_innerParamsZero++; }
MSABI static void *h_innerCreate(void *p)
{
    (void)p;
    g_innerObj = fa_alloc(0x40);
    memset(g_innerObj, 0, 0x40);
    *(u64 **)g_innerObj = g_innerVt;
    return g_innerObj;
}

static u8 *blk(size_t n) { u8 *p = calloc(1, n); return p; }
static Arr *arr(u8 *at) { return (Arr *)at; }
static void arr_set(u8 *at, void *data, int n) { Arr *a = arr(at); a->data = data; a->count = a->alloc = n; a->step = 16; }

static const char *const k_wheels[4] = { "FL", "FR", "RL", "RR" };
static const V3 k_conn[4] = { { -0.8f, 0, -1.3f }, { 0.8f, 0, -1.3f }, { -0.8f, 0, 1.2f }, { 0.8f, 0, 1.2f } };
static V3 g_fwdAbs[4];

static void make_world(void)
{
    g_veh = blk(0x3000); g_body = blk(0x400); g_mech = blk(0x200); g_joint = blk(0x400); g_op = blk(0x3000);
    g_vparams = blk(0x1000); g_renderable = blk(0x200);
    for (int i = 0; i < 512; i++) g_vehVt[i] = (u64)h_vehOther;
    g_vehVt[0] = (u64)h_vehType;
    g_vehVt[B->SLOT_TurnOff] = (u64)h_turnOff;
    *(u64 **)g_veh = g_vehVt;
    g_jointVt[0] = (u64)h_jointType; *(u64 **)g_joint = g_jointVt;
    for (int i = 0; i < 64; i++) g_bodyVt[i] = (u64)h_bodyOther;
    g_bodyVt[B->SLOT_BodyGetAngVel] = (u64)h_getAngVel; g_bodyVt[B->SLOT_BodySetAngVel] = (u64)h_setAngVel;
    g_bodyVt[B->SLOT_BodyActivate] = (u64)h_bodyActivate;
    *(u64 **)g_body = g_bodyVt;
    g_opVt[0] = (u64)h_opType; *(u64 **)g_op = g_opVt;
    VEH(B->OFF_Body, u8 *) = g_body;
    VEH(B->OFF_Mechanism, u8 *) = g_mech;
    VEH(B->OFF_Renderable, u8 *) = g_renderable;
    *(u64 *)(g_renderable + B->OFF_RenderableModelInstance) = 0x1111;     /* a model (the attach is a stand-in) */
    VEH(B->OFF_PuppetParams, u8 *) = g_vparams;
    *(float *)(g_vparams + B->OFF_MaxVelocity) = 25.0f;
    VEH(B->OFF_TurnedOn, int) = 1;
    /* the body: identity placement (forward -Z), 1500 kg */
    *(float *)(g_body + B->OFF_AbsPlacement + 12) = 1.0f;
    *(float *)(g_body + B->OFF_BodyMass) = 1500.0f;
    *(float *)(g_body + B->OFF_BodyGravity) = 1.0f;
    *(float *)(g_mech + B->OFF_MechMass) = 1500.0f;
    /* the mechanism: one part with a raycast vehicle joint of 4 wheels */
    {
        u8 *mp = blk(B->SIZE_MechanismPart);
        *(u64 *)(mp + B->OFF_PartName) = ident("Chassis");
        *(u8 **)(mp + B->OFF_PartJoint) = g_joint;
        arr_set(g_mech + B->OFF_MechParts, mp, 1);
    }
    *(u8 **)(g_joint + B->OFF_JointSrc) = g_body;
    {
        u8 *wi = blk(4 * B->SIZE_WheelInfo);
        arr_set(g_joint + B->OFF_WheelInfos, wi, 4);
        for (int i = 0; i < 4; i++) {
            *(u64 *)(WI(i) + B->OFF_WiName) = ident(k_wheels[i]);
            *(V3 *)(WI(i) + B->OFF_WiConnection) = k_conn[i];
            *(V3 *)(WI(i) + B->OFF_WiDirection) = (V3){ 0, -1, 0 };
            WIF(i, B->OFF_WiRestLength) = 0.5f; WIF(i, B->OFF_WiMaxTravel) = 0.25f; WIF(i, B->OFF_WiRadius) = 0.5f;
            WIF(i, B->OFF_WiStiffness) = 5.88f; WIF(i, B->OFF_WiMaxSuspForce) = 6000.0f;
            *(int *)(WI(i) + B->OFF_WiRaycast + B->OFF_WriInContact) = 1;
            WIF(i, B->OFF_WiRaycast + B->OFF_WriSuspLength) = 0.45f;
        }
        arr_set(g_joint + B->OFF_RvForwardAbs, g_fwdAbs, 4);
        for (int i = 0; i < 4; i++) g_fwdAbs[i] = (V3){ 0, 0, 1 };          /* the joint's forward: +Z, against the vehicle's */
    }
    /* the player */
    VEH(B->OFF_Operator, u32) = 0x77;
}

static void set_keys(float x, float y, float z, int fire)
{
    *(V3 *)(g_op + B->OFF_Controls + B->OFF_RelMove) = (V3){ x, y, z };
    *(u8 *)(g_op + B->OFF_Controls + B->OFF_FireButtons) = (u8)fire;
}
static void set_velocity(float forward) { *(V3 *)(g_body + B->OFF_BodyVelocity) = (V3){ 0, 0, -forward }; }

/* the components, made like CVehicleEntity makes them */
static u8 *g_parts[8], *g_prop, *g_steer, *g_beh, *g_props[8];
static int g_nparts;
static u8 *g_pWheel[2], *g_pSusp, *g_pEngine, *g_pProp, *g_pTrans, *g_pSteer, *g_pBeh, *g_pScheme;
static void *g_hold[16];
static int g_nhold;
static u8 *held(u8 *res) { ptr_set(&g_hold[g_nhold++], res); return res; }
static void *g_partsData[8], *g_behData[2];

static void make_vehicle(int withInner)
{
    /* params */
    g_pWheel[0] = held(md_new("CVehicleWheelParams", -1));                       /* front */
    *(float *)(g_pWheel[0] + 0x58) = 0.35f; *(float *)(g_pWheel[0] + 0x5c) = 0.25f;
    g_pWheel[1] = held(md_new("CVehicleWheelParams", -1));                       /* rear */
    *(float *)(g_pWheel[1] + 0x58) = 0.35f; *(float *)(g_pWheel[1] + 0x5c) = 0.3f;
    g_pSusp = held(md_new("CTelescopicSuspensionParams", -1));
    g_pEngine = held(md_new("CICEngineParams", -1));
    g_pTrans = held(md_new("CManualTransmissionParams", -1));
    {
        float *gears = md_new("CTransmissionGear", 4);
        static const float r[4] = { 3.0f, 2.0f, 1.4f, 1.0f };
        for (int i = 0; i < 4; i++) { gears[3 * i] = r[i]; gears[3 * i + 1] = 5000.0f; gears[3 * i + 2] = 2000.0f; }
        arr_set(g_pTrans + 0x60, gears, 4);
        *(float *)(g_pTrans + 0x58) = 0.8f;                                 /* efficiency */
        *(float *)(g_pTrans + 0x78) = 3.5f;                                 /* final drive */
    }
    g_pProp = held(md_new("CGroundPropulsionParams", -1));
    *(u64 *)(g_pProp + 0x58) = ident("Engine");
    ptr_set((void **)(g_pProp + 0x78), g_pTrans);
    g_pSteer = held(md_new("CGroundSteeringParams", -1));
    g_pScheme = held(md_new("CWheeledVehicleSkeletonAdjusterScheme", -1));
    *(u64 *)(g_pScheme + 0x58) = ident("SteeringWheel");
    g_pBeh = held(md_new("CWheeledVehicleBehaviorParams", -1));
    ptr_set((void **)(g_pBeh + 0x60), g_pScheme);
    *(int *)(g_pBeh + 0x68) = 1;                                            /* Raycast */
    if (withInner) {
        g_innerParams = blk(0x58);
        for (int i = 0; i < 24; i++) g_innerParamsVt[i] = (u64)h_vehOther;
        g_innerParamsVt[19] = (u64)h_innerCreate;
        g_innerParamsVt[3] = (u64)h_innerParamsZero;
        *(u64 **)g_innerParams = g_innerParamsVt;
        for (int i = 0; i < 24; i++) g_innerVt[i] = (u64)h_vehOther;
        g_innerVt[0] = (u64)h_innerType; g_innerVt[1] = (u64)h_innerDtor;
        g_innerVt[2] = (u64)h_inner2; g_innerVt[3] = (u64)h_inner3; g_innerVt[4] = (u64)h_inner4; g_innerVt[5] = (u64)h_inner5;
        g_innerVt[6] = (u64)h_inner6; g_innerVt[8] = (u64)h_inner8; g_innerVt[9] = (u64)h_inner9; g_innerVt[10] = (u64)h_inner10;
        g_innerVt[15] = (u64)h_inner15; g_innerVt[21] = (u64)h_inner21;
        ptr_set((void **)(g_pBeh + 0x58), g_innerParams);
    }
    /* the parts' properties: 4 wheels (front ones steered, rear ones driving), a suspension on FL, an engine */
    g_nparts = 0;
    for (int i = 0; i < 4; i++) {
        u8 *p = md_new("CVehicleWheelProperties", -1);
        char steerBone[16];
        *(u64 *)(p + 0x8) = ident(k_wheels[i]);
        ptr_set((void **)(p + 0x10), g_pWheel[i / 2]);
        *(u64 *)(p + 0x18) = ident(k_wheels[i]);                             /* the bone named like the joint's wheel */
        snprintf(steerBone, sizeof steerBone, "%s_Steer", k_wheels[i]);
        if (i < 2) *(u64 *)(p + 0x20) = ident(steerBone);
        *(int *)(p + 0x28) = i >= 2;
        g_props[g_nparts++] = p;
    }
    {
        u8 *p = md_new("CTelescopicSuspensionProperties", -1);
        *(u64 *)(p + 0x8) = ident("FL_Susp");
        ptr_set((void **)(p + 0x10), g_pSusp);
        *(u64 *)(p + 0x18) = ident("FL");
        *(u64 *)(p + 0x20) = ident("FL_SuspBone");
        g_props[g_nparts++] = p;
        p = md_new("CICEngineProperties", -1);
        *(u64 *)(p + 0x8) = ident("Engine");
        ptr_set((void **)(p + 0x10), g_pEngine);
        g_props[g_nparts++] = p;
    }
    /* CVehicleEntity: parts, propulsion, steering, behaviors */
    for (int i = 0; i < g_nparts; i++) {
        u8 *part = vcall(g_props[i], 2);
        *(u8 **)(part + 8) = g_veh;
        vcall2(part, 2, g_props[i]);
        g_parts[i] = part; g_partsData[i] = part;
    }
    arr_set(g_veh + B->OFF_Parts, g_partsData, g_nparts);
    g_prop = vcall(g_pProp, 19); *(u8 **)(g_prop + 8) = g_veh; ptr_set((void **)(g_prop + 0x10), g_pProp);
    VEH(B->OFF_Propulsion, u8 *) = g_prop;
    vcall(g_prop, 2);
    g_steer = vcall(g_pSteer, 19); *(u8 **)(g_steer + 8) = g_veh; ptr_set((void **)(g_steer + 0x10), g_pSteer);
    VEH(B->OFF_Steering, u8 *) = g_steer;
    vcall(g_steer, 2);
    g_beh = vcall(g_pBeh, 19); *(u8 **)(g_beh + 8) = g_veh; ptr_set((void **)(g_beh + 0x10), g_pBeh);
    g_behData[0] = g_beh;
    arr_set(g_veh + B->OFF_Behaviors, g_behData, 1);
    vcall(g_beh, 2);
    /* the model is ready (slot 150): behaviors 4, parts 4 */
    vcall(g_beh, 4);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 4);
}

/* a step of CVehicleEntity (slot 61): behaviors 5, propulsion 4, steering 4, parts 5 */
static void step(int n)
{
    for (int k = 0; k < n; k++) {
        Arr *bh = arr(g_veh + B->OFF_Behaviors);
        for (int i = 0; i < bh->count; i++) vcall(((void **)bh->data)[i], 5);
        vcall(g_prop, 4);
        vcall(g_steer, 4);
        for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 5);
    }
}

static void teardown(void)
{
    /* CVehicleEntity slot 37: behaviors 3, propulsion 3, steering 3, parts 3, then each deleted */
    vcall(g_beh, 3); vcall(g_prop, 3); vcall(g_steer, 3);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 3);
    delete_like_vehicle(g_beh); delete_like_vehicle(g_prop); delete_like_vehicle(g_steer);
    for (int i = 0; i < g_nparts; i++) delete_like_vehicle(g_parts[i]);
    arr(g_veh + B->OFF_Parts)->count = 0; arr(g_veh + B->OFF_Behaviors)->count = 0;
    VEH(B->OFF_Propulsion, u8 *) = 0; VEH(B->OFF_Steering, u8 *) = 0;
    /* the vehicle's params: the properties hold their params, the params what they reference */
    for (int i = 0; i < g_nparts; i++) md_delete(i < 4 ? "CVehicleWheelProperties" : i == 4 ? "CTelescopicSuspensionProperties" : "CICEngineProperties", g_props[i], -1);
    /* then the params, the referencing ones first: each is back to the one reference this test holds */
    static const char *const cls[] = { "CWheeledVehicleBehaviorParams", "CGroundPropulsionParams", "CGroundSteeringParams",
        "CWheeledVehicleSkeletonAdjusterScheme", "CManualTransmissionParams", "CVehicleWheelParams", "CVehicleWheelParams",
        "CTelescopicSuspensionParams", "CICEngineParams" };
    u8 *const res[] = { g_pBeh, g_pProp, g_pSteer, g_pScheme, g_pTrans, g_pWheel[0], g_pWheel[1], g_pSusp, g_pEngine };
    int ok = 1;
    for (int i = 0; i < 9; i++) {
        if (refcount(res[i]) != 1) { printf("    %s: %u references\n", cls[i], refcount(res[i])); ok = 0; }
        *(u32 *)(res[i] + 0xC) = 0;
        md_delete(cls[i], res[i], -1);
    }
    CHECK(ok, "every params resource back to the one reference the vehicle's params hold");
}

static float force(int w) { return WIF(w, B->OFF_WiEngineForce); }
static float brakef(int w) { return WIF(w, B->OFF_WiBrakingForce); }
static float steering(int w) { return WIF(w, B->OFF_WiSteering); }
static int near(float a, float b, float tol) { return a > b - tol && a < b + tol; }

static void test_vehicle(void)
{
    printf("[4] a vehicle: 4 wheels on a raycast vehicle joint (rear driving, front steered), a suspension, an engine,\n"
           "    a manual transmission (3, 2, 1.4, 1 x 3.5), set up and stepped like CVehicleEntity does it\n");
    write_jmp(AT(B->rvaHandleToPtr), (void *)h_handleToPtr);
    write_jmp(AT(B->rvaGetStepDelta), (void *)h_stepDelta);
    write_jmp(AT(B->rvaAttachMotionHandler), (void *)h_attach);
    write_jmp(AT(B->rvaDetachMotionHandler), (void *)h_detach);
    /* the names first: the program keeps every name it was given (they are not leaks) */
    static const char *const names[] = { "Chassis", "FL", "FR", "RL", "RR", "FL_Steer", "FR_Steer", "Engine", "FL_Susp",
                                         "FL_SuspBone", "SteeringWheel", "" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) ident(names[i]);
    long live0 = g_liveAllocs;
    make_world();
    make_vehicle(1);
    CHECK(g_innerCalls[2] == 1 && g_innerCalls[4] == 1, "the wrapped behavior was set up (init) and told the model is ready");
    CHECK(g_attach == 5, "5 motion handlers on the model: 4 wheel adjusters, the skeleton adjuster (%d)", g_attach);
    for (int i = 0; i < 4; i++) {
        u8 *mh = 0;
        for (int k = 0; k < g_attach; k++)
            if (*(u64 *)((u8 *)g_attached[k] + B->OFF_WaBone) == ident(k_wheels[i])) mh = g_attached[k];
        CHECK(mh && *(u64 *)(mh + B->OFF_WaSteeringBone) == (i < 2 ? ident(i ? "FR_Steer" : "FL_Steer") : ident("")),
              "%s: a CWheelAdjuster on bone %s%s", k_wheels[i], k_wheels[i], i < 2 ? " and its steering bone" : "");
    }

    printf("  -- the player holds W (forward); the joint's forward points backward (+Z)\n");
    set_keys(0, 0, -1, 0); set_velocity(0);
    step(1);
    CHECK(WIF(0, B->OFF_WiRadius) == 0.35f && WIF(2, B->OFF_WiWidth) == 0.3f && *(int *)(WI(2) + B->OFF_WiIsDriving) == 1 &&
          *(int *)(WI(0) + B->OFF_WiIsDriving) == 0 && *(int *)(WI(0) + B->OFF_WiIsSteering) == 1 && *(int *)(WI(2) + B->OFF_WiIsSteering) == 0,
          "the wheels' params into the joint: radius 0.35, widths, driving (rear), steering (front)");
    CHECK(near(WIF(0, B->OFF_WiStiffness), 100.0f, 0.01f) && near(WIF(0, B->OFF_WiDampComp), 0.6667f, 0.001f) &&
          WIF(1, B->OFF_WiStiffness) == 5.88f, "FL's telescopic suspension: 150000 N/m on 1500 kg -> 100 per kg (FR keeps 5.88)");
    CHECK(WIF(3, B->OFF_WiMaxSuspForce) >= 14715.0f, "max suspension force raised for 1500 kg (%.0f)", WIF(3, B->OFF_WiMaxSuspForce));
    step(40);
    printf("     forces: FL %.1f FR %.1f RL %.1f RR %.1f\n", force(0), force(1), force(2), force(3));
    /* 400 Nm x 3 x 3.5 x 0.8 / 2 wheels / 0.35 m = 4800 N each, turned around for the joint */
    CHECK(near(force(2), -4800.0f, 1.0f) && near(force(3), -4800.0f, 1.0f) && force(0) == 0 && force(1) == 0 && brakef(2) == 0,
          "full throttle in 1st gear: -4800 N on each rear wheel (the joint's forward is backward), none on the front");
    for (int i = 0; i < 4; i++) g_fwdAbs[i] = (V3){ 0, 0, -1 };
    step(1);
    CHECK(near(force(2), 4800.0f, 1.0f) && near(force(3), 4800.0f, 1.0f), "the joint's forward forward: +4800 N");
    CHECK(VEH(B->OFF_DesiredTempoAbs, float) == 0, "(the vehicle's desired movement is not touched)");

    printf("  -- at 20 m/s: the transmission shifts up\n");
    set_velocity(20.0f);
    step(90);
    /* 20 m/s / 0.35 m x 7 (2nd x 3.5) = 3820 rpm: 400 x 7 x 0.8 / 2 / 0.35 = 3200 N */
    CHECK(near(force(2), 3200.0f, 1.0f), "2nd gear: 3200 N on each rear wheel (%.1f)", force(2));
    printf("  -- above the max velocity (25 m/s): no drive\n");
    set_velocity(26.0f);
    step(2);
    CHECK(force(2) == 0 && force(3) == 0, "no engine force at 26 m/s");

    printf("  -- S while moving forward at 10 m/s: brakes\n");
    set_velocity(10.0f); set_keys(0, 0, 1, 0);
    step(2);
    CHECK(near(brakef(0), 1500.0f / 0.35f, 0.5f) && near(brakef(2), 1500.0f / 0.35f, 0.5f) && force(2) == 0,
          "all four wheels brake with 1500 Nm (%.1f N), no engine force", brakef(0));
    printf("  -- Space (jump) while rolling: the handbrake on the rear wheels\n");
    set_keys(0, 1, 0, 0);
    step(20);
    CHECK(near(brakef(2), 3000.0f / 0.35f, 0.5f) && near(brakef(3), 3000.0f / 0.35f, 0.5f) && brakef(0) == 0,
          "rear wheels: the handbrake's 3000 Nm (%.1f N), front wheels free", brakef(2));
    printf("  -- no key at 10 m/s: the engine brakes the driving wheels\n");
    set_keys(0, 0, 0, 0);
    step(20);
    CHECK(brakef(2) > 0 && brakef(0) == 0 && force(2) == 0, "engine braking on the rear wheels (%.1f N)", brakef(2));

    printf("  -- A+W at a standstill: steering left (30 deg max, 180 deg/s), Ackermann\n");
    set_velocity(0); set_keys(-1, 0, -1, 0);
    step(40);
    float fl = steering(0) * 57.29578f, fr = steering(1) * 57.29578f;
    printf("     steering: FL %.2f deg, FR %.2f deg, RL %.2f, RR %.2f\n", fl, fr, steering(2), steering(3));
    CHECK(near(fl, 35.31f, 0.1f) && near(fr, 25.98f, 0.1f) && steering(2) == 0 && steering(3) == 0,
          "inner (left) front wheel 35.3 deg, outer 26.0 deg, toward one centre on the rear axle; rear wheels straight");
    {
        u8 *fla = 0, *sk = 0;
        for (int k = 0; k < g_attach; k++) {
            if (*(u64 *)((u8 *)g_attached[k] + B->OFF_WaBone) == ident("FL")) fla = g_attached[k];
            if (*(u64 *)((u8 *)g_attached[k] + B->OFF_SaSteeringBone) == ident("SteeringWheel")) sk = g_attached[k];
        }
        CHECK(fla && near(((V3 *)(fla + B->OFF_WaAngle))->x, steering(0), 1e-5f) &&
              near(((V3 *)(fla + B->OFF_WaPosition))->y, 0.05f, 1e-4f) && *(u64 *)(fla + B->OFF_WaSuspensionBone) == ident("FL_SuspBone"),
              "FL's adjuster: the steering bone turned with the wheel, the suspension bone 0.05 up (rest 0.5, length 0.45)");
        CHECK(sk && near(*(float *)(sk + B->OFF_SaSteeringAngle), 45.0f * 3.14159265f / 180.0f, 1e-3f),
              "the steering wheel turned by 45 deg (full lock, the scheme's default max)");
        set_keys(0, 0, -1, 0); set_velocity(7.0f);
        float a0 = ((V3 *)(fla + B->OFF_WaAngle))->y;
        step(1);
        float a1 = ((V3 *)(fla + B->OFF_WaAngle))->y;
        float d = a1 - a0;
        while (d > 3.14159265f) d -= 6.2831853f;
        while (d < -3.14159265f) d += 6.2831853f;
        CHECK(near(d, -(7.0f / 0.35f) / 60.0f, 1e-3f), "FL rolls forward with the vehicle: pitch %.4f rad per step", d);
        CHECK(sk && near(*(float *)(sk + B->OFF_SaNeedleAngle), 7.0f / 25.0f * 3.14159265f, 1e-3f), "the speedometer needle at 7/25 of 180 deg");
    }

    printf("  -- the turbo (alternative fire)\n");
    *(int *)(g_pProp + 0x94) = 1; *(float *)(g_pProp + 0x9c) = 2000.0f; *(float *)(g_pProp + 0xa0) = 1.0f;
    set_velocity(3.0f); set_keys(0, 0, -1, 0);
    step(60);
    float f0 = force(2);
    set_keys(0, 0, -1, 2);
    step(1);
    CHECK(near(force(2) - f0, 2000.0f / 2 / 0.35f, 1.0f), "the turbo adds 2000 Nm: +%.1f N on each rear wheel", force(2) - f0);
    step(70);
    CHECK(near(force(2), f0, 1.0f), "after its duration (1 s) the turbo is used up");

    printf("  -- the AI: no player, the desired movement 10 m/s ahead\n");
    VEH(B->OFF_Operator, u32) = 0;
    set_velocity(0);
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, -10.0f };
    step(30);
    CHECK(force(2) > 4000.0f && near(steering(0), 0, 1e-4f), "drives ahead (%.1f N), straight", force(2));
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ -10.0f, 0, -10.0f };
    step(30);
    CHECK(steering(0) > 0.4f, "the desired movement to the left: steers left (%.2f rad)", steering(0));
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 10.0f };
    step(40);
    CHECK(force(2) < -1000.0f, "the desired movement behind it at a standstill: reverses (%.1f N)", force(2));
    printf("  -- nobody drives: it stops\n");
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 0 };
    set_velocity(8.0f);
    step(10);
    CHECK(brakef(0) > 0 && force(2) == 0, "brakes (%.1f N)", brakef(0));
    printf("  -- Fusion's vehicle control (move type MT_DRIVE_STEER_LOOK): the desired tempo's x steers right, z drives back\n");
    VEH(B->OFF_MoveType, int) = 3;
    set_velocity(0);
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 1.0f, 0, -1.0f };
    step(40);
    CHECK(force(2) > 1000.0f && steering(0) < -0.2f, "drives ahead (%.1f N) and steers right (%.2f rad)", force(2), steering(0));
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 0 };
    VEH(B->OFF_MoveType, int) = 0;
    set_velocity(8.0f);
    step(10);

    printf("  -- the wrapped behavior gets the vehicle's other calls\n");
    {
        typedef MSABI int (*fn_chain)(void *o, void *a, int chain);
        typedef MSABI float (*fn_mul)(void *o);
        int c5 = g_innerCalls[5];
        step(1);
        int chained = ((fn_chain)(*(u64 **)g_beh)[8])(g_beh, 0, 41);
        float mul = ((fn_mul)(*(u64 **)g_beh)[15])(g_beh);
        vcall(g_beh, 6);
        CHECK(g_innerCalls[5] == c5 + 1 && chained == 42 && mul == 0.5f && g_innerCalls[6] == 1,
              "step, the chained call (41 -> 42), the speed multiplier (0.5) and others reach it");
    }

    printf("  -- fully submerged (a player on it)\n");
    VEH(B->OFF_Operator, u32) = 0x77; set_keys(0, 0, 0, 0);
    step(1);
    *(float *)(g_veh + B->OFF_FluidRatio) = 1.0f;
    step(110);
    CHECK(g_turnOffs == 0, "not before vbp_fSubmergedTimeToDisable (2 s)");
    step(15);
    CHECK(g_turnOffs == 1 && log_has("fully submerged: turned off"), "turned off after 2 s (the vehicle's TurnOff, once)");
    vcall(g_prop, 5);                                       /* what TurnOff does to the propulsion */
    set_keys(0, 0, -1, 0); set_velocity(0);
    step(30);
    CHECK(force(2) == 0 && brakef(2) > 0, "turned off: no drive, it holds");
    *(float *)(g_veh + B->OFF_FluidRatio) = 0.0f;
    VEH(B->OFF_Operator, u32) = 0; step(2);
    VEH(B->OFF_Operator, u32) = 0x77; step(30);
    CHECK(force(2) > 1000.0f, "the player got off and on again: it runs (SS4 turns its vehicle on for a rider) (%.1f N)", force(2));
    CHECK(log_has("it has no operator now") && log_has("a player is its operator now"), "the log names the rider getting off and on");
    CHECK(g_otherVehCalls == 0, "no other virtual call of the vehicle");

    printf("  -- torn down like the vehicle does it\n");
    teardown();
    CHECK(g_innerCalls[3] == 1 && g_innerCalls[1] == 1, "the wrapped behavior deinitialized and deleted");
    CHECK(g_detach == 5, "the 5 motion handlers taken off the model (%d)", g_detach);
    CHECK(refcount(g_innerParams) == 0 && g_innerParamsZero == 1, "the wrapped behavior's params released by both");
    CHECK(g_liveAllocs == live0, "nothing left (%ld allocations more)", g_liveAllocs - live0);
    CHECK(g_badFrees == 0, "nothing freed that was not allocated");
}

/* ------------------------------------------------------------------ */
/* A two-wheeler                                                       */
/* ------------------------------------------------------------------ */

typedef MSABI void (*fn_quat_euler)(float *hpb, const float *qv);
static u8 *g_balJoint, *g_mech2, *g_tw, *g_pTW, *g_pBike, *g_pFront, *g_pRear;
static u64 g_balVt[8];
static u64 g_behBike[2];
MSABI static void *h_balType(void *o) { (void)o; return *(void **)AT(B->rvaTS_BalanceJoint); }

/* the plugin's Euler banking and pitch, the same formula: R = Ry(H) Rx(P) Rz(B) */
static void bank_pitch(const float *q, float *bank, float *pitch)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    *bank = atan2f(2 * (x * y + w * z), 1 - 2 * (x * x + z * z));
    *pitch = asinf(-(2 * (y * z - w * x)));
}
static void quat_hpb(float h, float p, float b, float *q)
{
    /* qH * qP * qB */
    float ch = cosf(h / 2), sh = sinf(h / 2), cp = cosf(p / 2), sp = sinf(p / 2), cb = cosf(b / 2), sb = sinf(b / 2);
    float hx = 0, hy = sh, hz = 0, hw = ch, px = sp, py = 0, pz = 0, pw = cp;
    float ax = hw * px + hx * pw + hy * pz - hz * py, ay = hw * py - hx * pz + hy * pw + hz * px;
    float az = hw * pz + hx * py - hy * px + hz * pw, aw = hw * pw - hx * px - hy * py - hz * pz;
    q[0] = aw * 0 + ax * cb + ay * sb - az * 0;
    q[1] = aw * 0 - ax * sb + ay * cb + az * 0;
    q[2] = aw * sb + ax * 0 - ay * 0 + az * cb;
    q[3] = aw * cb - ax * 0 - ay * 0 - az * sb;
}
#define JF(off) (*(float *)(g_joint + (off)))
#define TWF(off) (*(float *)(g_steer + (off)))
#define TWB(off) (*(int *)(g_tw + (off)))

static void test_two_wheeler(void)
{
    printf("[5] a two-wheeler: 2 wheels on a raycast vehicle joint (which balances it), CTwoWheelVehicleSteering, and both\n"
           "    CWheeledVehicleBehavior (the driver) and CTwoWheeledVehicleBehavior in its behaviors\n");
    static const char *const names[] = { "Front", "Rear", "Fork", "Engine", "Balance", "Chassis", "Nothing", "" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) ident(names[i]);
    long live0 = g_liveAllocs;
    /* the program's Euler angles (its quaternion to HPB function, which the raycast joint's leaning uses) */
    {
        static const float a[4][3] = { { 0.5f, 0.3f, -0.25f }, { -1.2f, -0.4f, 0.6f }, { 2.5f, 0.1f, 1.1f }, { 0, 0, 0.3f } };
        int ok = 1;
        for (int i = 0; i < 4; i++) {
            float qv[8] = { 0 }, hpb[3] = { 0 }, bk, pt;
            quat_hpb(a[i][0], a[i][1], a[i][2], qv);
            ((fn_quat_euler)AT(B->rvaQuatToEuler))(hpb, qv);
            bank_pitch(qv, &bk, &pt);
            if (!near(hpb[2], a[i][2], 1e-4f) || !near(hpb[1], a[i][1], 1e-4f) || !near(bk, hpb[2], 1e-4f) || !near(pt, hpb[1], 1e-4f)) {
                printf("    H %.3f P %.3f B %.3f: the program's P %.4f B %.4f, the plugin's P %.4f B %.4f\n", a[i][0], a[i][1], a[i][2],
                       hpb[1], hpb[2], pt, bk);
                ok = 0;
            }
        }
        CHECK(ok, "the plugin's banking and pitch of a placement are the program's Euler angles (4 orientations)");
    }
    /* the world: the joint with 2 wheels 1.4 m apart (0.6 m under the chassis' centre), a balance joint (disabled) */
    {
        u8 *wi = blk(2 * B->SIZE_WheelInfo);
        arr_set(g_joint + B->OFF_WheelInfos, wi, 2);
        for (int i = 0; i < 2; i++) {
            *(u64 *)(WI(i) + B->OFF_WiName) = ident(i ? "Rear" : "Front");
            *(V3 *)(WI(i) + B->OFF_WiConnection) = (V3){ 0, 0, i ? 0.7f : -0.7f };
            *(V3 *)(WI(i) + B->OFF_WiDirection) = (V3){ 0, -1, 0 };
            WIF(i, B->OFF_WiRestLength) = 0.3f; WIF(i, B->OFF_WiMaxTravel) = 0.2f; WIF(i, B->OFF_WiRadius) = 0.3f;
            WIF(i, B->OFF_WiStiffness) = 20.0f; WIF(i, B->OFF_WiMaxSuspForce) = 6000.0f;
            *(int *)(WI(i) + B->OFF_WiRaycast + B->OFF_WriInContact) = 1;
            WIF(i, B->OFF_WiRaycast + B->OFF_WriSuspLength) = 0.3f;
            g_fwdAbs[i] = (V3){ 0, 0, -1 };
        }
        arr_set(g_joint + B->OFF_RvForwardAbs, g_fwdAbs, 2);
        JF(B->OFF_RvLeaningVelocity) = 3.14159265f;                       /* the joint's defaults */
        JF(B->OFF_RvDesiredLeaning) = 0;
        g_balJoint = blk(0x140);
        g_balVt[0] = (u64)h_balType; *(u64 **)g_balJoint = g_balVt;
        u8 *mp = blk(2 * B->SIZE_MechanismPart);
        *(u64 *)(mp + B->OFF_PartName) = ident("Chassis"); *(u8 **)(mp + B->OFF_PartJoint) = g_joint;
        *(u64 *)(mp + B->SIZE_MechanismPart + B->OFF_PartName) = ident("Balance");
        *(u8 **)(mp + B->SIZE_MechanismPart + B->OFF_PartJoint) = g_balJoint;
        arr_set(g_mech + B->OFF_MechParts, mp, 2);
        g_mech2 = blk(0x200);                                              /* a mechanism without these joints */
        u8 *mp2 = blk(B->SIZE_MechanismPart);
        *(u64 *)(mp2 + B->OFF_PartName) = ident("Nothing");
        arr_set(g_mech2 + B->OFF_MechParts, mp2, 1);
        *(float *)(g_body + B->OFF_BodyMass) = 250.0f; *(float *)(g_mech + B->OFF_MechMass) = 250.0f;
        memset(g_body + B->OFF_AbsPlacement, 0, 28); *(float *)(g_body + B->OFF_AbsPlacement + 12) = 1.0f;
        *(float *)(g_vparams + B->OFF_SteerOutDamping) = 10.0f; *(float *)(g_vparams + B->OFF_SteerInDamping) = 10.0f;
        VEH(B->OFF_Operator, u32) = 0x77; VEH(B->OFF_TurnedOn, int) = 1; VEH(B->OFF_LastDamage, u64) = 5;
        *(float *)(g_veh + B->OFF_FluidRatio) = 0;
        *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 0 };
        set_keys(0, 0, 0, 0); set_velocity(0);
        memset(&g_angVel, 0, sizeof g_angVel); g_angSets = 0;
        g_attach = 0; g_detach = 0;
    }
    /* the params and the vehicle, made like CVehicleEntity makes them */
    g_nhold = 0;
    g_pFront = held(md_new("CVehicleWheelParams", -1)); *(float *)(g_pFront + 0x58) = 0.3f; *(float *)(g_pFront + 0x5c) = 0.2f;
    g_pRear = held(md_new("CVehicleWheelParams", -1));  *(float *)(g_pRear + 0x58) = 0.3f;  *(float *)(g_pRear + 0x5c) = 0.2f;
    g_pEngine = held(md_new("CICEngineParams", -1));
    g_pProp = held(md_new("CGroundPropulsionParams", -1)); *(u64 *)(g_pProp + 0x58) = ident("Engine");
    g_pSteer = held(md_new("CTwoWheelVehicleSteeringParams", -1));
    *(u64 *)(g_pSteer + 0x58) = ident("Front"); *(u64 *)(g_pSteer + 0x60) = ident("Rear");
    *(float *)(g_pSteer + 0x8c) = 90.0f; *(float *)(g_pSteer + 0x90) = 45.0f;     /* max leaning speed and angle */
    g_pBike = held(md_new("CWheeledVehicleBehaviorParams", -1)); *(int *)(g_pBike + 0x68) = 1;
    g_pTW = held(md_new("CTwoWheeledVehicleBehaviorParams", -1));
    g_nparts = 0;
    for (int i = 0; i < 2; i++) {
        u8 *p = md_new("CVehicleWheelProperties", -1);
        *(u64 *)(p + 0x8) = ident(i ? "Rear" : "Front");
        ptr_set((void **)(p + 0x10), i ? g_pRear : g_pFront);
        *(u64 *)(p + 0x18) = ident(i ? "Rear" : "Front");
        if (!i) *(u64 *)(p + 0x20) = ident("Fork");
        *(int *)(p + 0x28) = i;                                          /* the rear wheel drives */
        g_props[g_nparts++] = p;
    }
    {
        u8 *p = md_new("CICEngineProperties", -1);
        *(u64 *)(p + 0x8) = ident("Engine");
        ptr_set((void **)(p + 0x10), g_pEngine);
        g_props[g_nparts++] = p;
    }
    for (int i = 0; i < g_nparts; i++) {
        u8 *part = vcall(g_props[i], 2);
        *(u8 **)(part + 8) = g_veh;
        vcall2(part, 2, g_props[i]);
        g_parts[i] = part; g_partsData[i] = part;
    }
    arr_set(g_veh + B->OFF_Parts, g_partsData, g_nparts);
    g_prop = vcall(g_pProp, 19); *(u8 **)(g_prop + 8) = g_veh; ptr_set((void **)(g_prop + 0x10), g_pProp);
    VEH(B->OFF_Propulsion, u8 *) = g_prop;
    vcall(g_prop, 2);
    g_steer = vcall(g_pSteer, 19); *(u8 **)(g_steer + 8) = g_veh; ptr_set((void **)(g_steer + 0x10), g_pSteer);
    VEH(B->OFF_Steering, u8 *) = g_steer;
    vcall(g_steer, 2);
    g_beh = vcall(g_pBike, 19); *(u8 **)(g_beh + 8) = g_veh; ptr_set((void **)(g_beh + 0x10), g_pBike);
    g_tw = vcall(g_pTW, 19); *(u8 **)(g_tw + 8) = g_veh; ptr_set((void **)(g_tw + 0x10), g_pTW);
    g_behBike[0] = (u64)g_beh; g_behBike[1] = (u64)g_tw;
    arr_set(g_veh + B->OFF_Behaviors, g_behBike, 2);
    vcall(g_beh, 2); vcall(g_tw, 2);
    vcall(g_beh, 4); vcall(g_tw, 4);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 4);
    CHECK(*(u8 **)(g_steer + 0x18) == g_parts[0] && *(u8 **)(g_steer + 0x20) == g_parts[1] &&
          *(u8 **)(g_tw + 0x28) == g_parts[0] && *(u8 **)(g_tw + 0x30) == g_parts[1] && !log_has("can't find"),
          "the steering found its front and back wheel parts by name, the two-wheeled behavior its two wheels");
    CHECK(*(u8 **)(g_tw + 0x18) == g_balJoint && (*(u32 *)(g_balJoint + B->OFF_JointFlags) & 1),
          "the two-wheeled behavior took the mechanism's CBalanceJoint (vb_pjoBalanceJoint) and enabled it (vb_bBalanceBanking)");

    printf("  -- at a standstill: the idling lean (10 deg, damped by 3/s), at 90 deg/s at most\n");
    step(120);
    CHECK(*(int *)(WI(0) + B->OFF_WiIsSteering) == 1 && *(int *)(WI(1) + B->OFF_WiIsSteering) == 0 &&
          *(int *)(WI(1) + B->OFF_WiIsDriving) == 1, "the front wheel steers, the rear one drives");
    CHECK(near(JF(B->OFF_RvDesiredLeaning), 0.174533f * (1 - expf(-6.0f)), 1e-4f) && near(JF(B->OFF_RvLeaningVelocity), 1.570796f, 1e-5f),
          "the joint's desired lean %.4f rad (10 deg x (1 - e^-6)), its leaning speed 90 deg/s", JF(B->OFF_RvDesiredLeaning));

    printf("  -- A+W at 15 m/s: the steering speeds up by its acceleration per SS4 step, the lean of the turn\n");
    set_velocity(15.0f); set_keys(-1, 0, -1, 0);
    {
        float a0 = TWF(0x28), d[3];
        for (int i = 0; i < 3; i++) { step(1); d[i] = TWF(0x28) - a0; a0 = TWF(0x28); }
        CHECK(near(d[0], 0.5235988f / 60, 1e-5f) && near(d[1], 2 * 0.5235988f / 60, 1e-5f) && near(d[2], 1.570796f / 60, 1e-5f),
              "the steering angle: +%.5f, +%.5f, +%.5f rad (30 deg/s more per step, up to 90 deg/s)", d[0], d[1], d[2]);
    }
    step(120);
    CHECK(near(TWF(0x28), 0.5235988f, 1e-4f) && near(steering(0), 0.5235988f, 1e-4f) && steering(1) == 0,
          "the front wheel at 30 deg (the max, the ratio graph 1), the rear one straight");
    /* tan = v^2 / (g R), R = L cos(0) / (cos 10 deg x 30 deg); asin(0.1 sin(that) / (0.6 - 0.1)) */
    CHECK(near(TWF(0x34), 0.199946f, 2e-4f) && near(JF(B->OFF_RvDesiredLeaning), 0.199946f, 5e-4f),
          "the lean of the turn: %.4f rad (SS4's formula: 1.4 m wheelbase, 0.2 m tires, 0.6 m high), the joint's %.4f",
          TWF(0x34), JF(B->OFF_RvDesiredLeaning));

    printf("  -- without the raycast joint (Solver): the steering turns the body itself\n");
    VEH(B->OFF_Mechanism, u8 *) = g_mech2;
    g_angVel.x = 0.1f; g_angVel.y = 0.2f; g_angVel.z = 0.3f;
    int sets = g_angSets;
    step(1);
    CHECK(g_angSets == sets + 1 && near(g_angVel.z, 1.570796f, 1e-4f) && g_angVel.x == 0.1f && g_angVel.y == 0.2f,
          "its turning about its back axis set to 90 deg/s (toward the lean, at most the max leaning speed), the rest kept");
    /* back to a mechanism with the joints (a new mechanism has new joints: these stand in for them, as new) */
    *(u32 *)(g_balJoint + B->OFF_JointFlags) = 0;
    JF(B->OFF_RvLeaningVelocity) = 3.14159265f; JF(B->OFF_RvDesiredLeaning) = 0;
    VEH(B->OFF_Mechanism, u8 *) = g_mech;
    step(2);
    CHECK(*(u32 *)(g_balJoint + B->OFF_JointFlags) & 1, "a new mechanism: its balance joint taken and enabled again");

    printf("  -- in the air: fly balancing (30 deg/s) toward flying nose first\n");
    for (int i = 0; i < 2; i++) *(int *)(WI(i) + B->OFF_WiRaycast + B->OFF_WriInContact) = 0;
    *(V3 *)(g_body + B->OFF_BodyVelocity) = (V3){ 0, 5.0f, -10.0f };
    memset(&g_angVel, 0, sizeof g_angVel);
    step(6);
    CHECK(g_angVel.x == 0 && g_angVel.z == 0, "not before 0.1 s");
    step(1);
    CHECK(near(g_angVel.x, 0.5235988f, 1e-4f) && near(g_angVel.y, 0, 1e-4f) && near(g_angVel.z, 0, 1e-4f),
          "rising: it turns nose up about its right axis at 30 deg/s (%.4f, %.4f, %.4f)", g_angVel.x, g_angVel.y, g_angVel.z);
    CHECK(near(TWF(0x34), 0, 1e-6f), "the steering's lean in the air: none");
    for (int i = 0; i < 2; i++) *(int *)(WI(i) + B->OFF_WiRaycast + B->OFF_WriInContact) = 1;

    printf("  -- the player gets off at 10 m/s drifting right: it steers left until slower than 1 m/s\n");
    *(V3 *)(g_body + B->OFF_BodyVelocity) = (V3){ 2.0f, 0, -10.0f };
    set_keys(0, 0, 0, 0);
    VEH(B->OFF_Operator, u32) = 0;
    step(60);
    CHECK(TWB(0x24) == 1 && *(float *)(g_tw + 0x58) == 1.0f && steering(0) > 0.4f && TWB(0x20) == 1,
          "vb_bShouldFallDown, steering left (%.2f rad), still balanced", steering(0));
    set_velocity(0.5f);
    step(60);
    CHECK(TWB(0x24) == 0 && near(steering(0), 0, 1e-3f), "slower than 1 m/s: no more (steering %.3f)", steering(0));

    printf("  -- the player gets on and off at a standstill: parked\n");
    VEH(B->OFF_Operator, u32) = 0x77; set_velocity(0);
    step(2);
    VEH(B->OFF_Operator, u32) = 0;
    step(2);
    CHECK(TWB(0x54) == 1 && TWB(0x20) == 1 && TWB(0x24) == 0, "parked, balanced");

    printf("  -- damaged with nobody on it: it loses its balance and falls over\n");
    memset(&g_angVel, 0, sizeof g_angVel);
    VEH(B->OFF_LastDamage, u64) = 1234;
    step(1);
    {
        float side = *(float *)(g_tw + 0x5c);
        CHECK(TWB(0x20) == 0 && TWB(0x54) == 0 && (side == 1.0f || side == -1.0f) && !(*(u32 *)(g_balJoint + B->OFF_JointFlags) & 1),
              "vb_bBalanceBanking off, no longer parked, the balance joint disabled; falling to the %s", side > 0 ? "left" : "right");
        CHECK(near(JF(B->OFF_RvDesiredLeaning), side * 1.570796f, 1e-5f) &&
              near(JF(B->OFF_RvLeaningVelocity), 9.81f / 0.6f * sinf(0.01745329f) / 60, 1e-5f),
              "the joint turns it toward lying on its side, at g/h sin(1 deg) dt = %.5f rad/s", JF(B->OFF_RvLeaningVelocity));
        float q[4] = { 0, 0, sinf(side * 0.2617994f), cosf(0.2617994f) };   /* leaning 30 deg to that side */
        memcpy(g_body + B->OFF_AbsPlacement, q, 16);
        g_angVel.z = side * 0.5f;
        step(1);
        CHECK(near(JF(B->OFF_RvLeaningVelocity), 0.5f + 9.81f / 0.6f * 0.5f / 60, 1e-4f) && near(JF(B->OFF_RvDesiredLeaning), side * 1.570796f, 1e-5f),
              "falling at 0.5 rad/s, 30 deg over: faster, %.4f rad/s (the steering leaves the joint alone)", JF(B->OFF_RvLeaningVelocity));
    }
    printf("  -- the player gets on: balanced again\n");
    VEH(B->OFF_Operator, u32) = 0x77;
    step(1);
    CHECK(TWB(0x20) == 1 && (*(u32 *)(g_balJoint + B->OFF_JointFlags) & 1) && near(JF(B->OFF_RvLeaningVelocity), 1.570796f, 1e-5f) &&
          fabsf(JF(B->OFF_RvDesiredLeaning)) < 1.0f, "the joint back to the steering's lean (%.3f rad) at 90 deg/s, the balance joint on",
          JF(B->OFF_RvDesiredLeaning));
    {
        typedef MSABI int (*fn_chain)(void *o, void *a, int chain);
        typedef MSABI float (*fn_mul)(void *o);
        int chained = ((fn_chain)(*(u64 **)g_tw)[8])(g_tw, 0, 41);
        float mul = ((fn_mul)(*(u64 **)g_tw)[15])(g_tw);
        CHECK(chained == 41 && mul == 1.0f, "the vehicle's chained call passes through it (41), its speed multiplier is 1");
    }
    CHECK(g_otherVehCalls == 0 && g_otherBodyCalls == 0, "no other virtual call of the vehicle or its body");

    printf("  -- torn down like the vehicle does it\n");
    for (int i = 0; i < 2; i++) vcall((void *)g_behBike[i], 3);
    vcall(g_prop, 3); vcall(g_steer, 3);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 3);
    CHECK(JF(B->OFF_RvDesiredLeaning) == 0 && JF(B->OFF_RvLeaningVelocity) == 3.14159265f && !(*(u32 *)(g_balJoint + B->OFF_JointFlags) & 1),
          "the joint's lean values and the balance joint as they were");
    for (int i = 0; i < 2; i++) delete_like_vehicle((void *)g_behBike[i]);
    delete_like_vehicle(g_prop); delete_like_vehicle(g_steer);
    for (int i = 0; i < g_nparts; i++) delete_like_vehicle(g_parts[i]);
    arr(g_veh + B->OFF_Parts)->count = 0; arr(g_veh + B->OFF_Behaviors)->count = 0;
    VEH(B->OFF_Propulsion, u8 *) = 0; VEH(B->OFF_Steering, u8 *) = 0;
    for (int i = 0; i < g_nparts; i++) md_delete(i < 2 ? "CVehicleWheelProperties" : "CICEngineProperties", g_props[i], -1);
    {
        static const char *const cls[] = { "CTwoWheeledVehicleBehaviorParams", "CWheeledVehicleBehaviorParams",
            "CTwoWheelVehicleSteeringParams", "CGroundPropulsionParams", "CICEngineParams", "CVehicleWheelParams", "CVehicleWheelParams" };
        u8 *const res[] = { g_pTW, g_pBike, g_pSteer, g_pProp, g_pEngine, g_pFront, g_pRear };
        int ok = 1;
        for (int i = 0; i < 7; i++) {
            if (refcount(res[i]) != 1) { printf("    %s: %u references\n", cls[i], refcount(res[i])); ok = 0; }
            *(u32 *)(res[i] + 0xC) = 0;
            md_delete(cls[i], res[i], -1);
        }
        CHECK(ok, "every params resource back to the one reference the vehicle's params hold");
    }
    CHECK(g_liveAllocs == live0, "nothing left (%ld allocations more)", g_liveAllocs - live0);
    CHECK(g_badFrees == 0, "nothing freed that was not allocated");
}

/* ------------------------------------------------------------------ */
/* SS4's chopper: its wheels placed from the model's bones             */
/* ------------------------------------------------------------------ */

/* the rest placements (3 rows of 4) of Bike_Chopper's bones, as its skeleton (SS4's, and the Fusion copy) has them */
static const struct { const char *name; float m[12]; } k_chopper[] = {
    { "Body", { 1, 0, 0, 0, 0, 1, 0, 0.475555122f, 0, 0, 1, -0.000544301409f } },
    { "Steering", { 1, 0, 0, 0, 0, 0.860741496f, -0.509042323f, 1.0766902f, 0, 0.509042323f, 0.860741496f, -0.838994801f } },
    { "BackSuspension", { 1, 0, 0, 0, 0, 0.877145767f, 0.480224192f, 0.451475412f, 0, -0.480224192f, 0.877145767f, 0.457369328f } },
    { "Speedometer", { 0.551937103f, -1.34110451e-07f, 0.833885789f, -3.05399881e-05f, -0.448046625f, -0.843391657f, 0.296555638f,
                       1.01502812f, 0.703292012f, -0.537299752f, -0.465499401f, -0.587936401f } },
    { "FrontSuspension", { 1, 0, 0, 0, 0, 0.898793817f, -0.438371688f, 0.677624643f, 0, 0.438371688f, 0.898793817f, -1.0851593f } },
    { "FrontWheel", { 1, 0, 0, 0, 0, 1, 1.49011626e-07f, 0.331418544f, 0, -1.49011626e-07f, 1, -1.27863348f } },
    { "BackWheel", { 1, 0, 0, 0, 0, 1, 0, 0.3310785f, 0, 0, 1, 0.511783302f } },
};
/* a bone's position relative to Body (its axes are the model's), stretched */
static void chopper_pos(const char *name, double k, double *p)
{
    const float *b = 0, *m = k_chopper[0].m;
    for (size_t i = 0; i < sizeof k_chopper / sizeof k_chopper[0]; i++) if (!strcmp(k_chopper[i].name, name)) b = k_chopper[i].m;
    p[0] = k * ((double)b[3] - m[3]); p[1] = k * ((double)b[7] - m[7]); p[2] = k * ((double)b[11] - m[11]);
}
static int near3(const V3 *v, const double *e, double tol)
{
    return fabs(v->x - e[0]) < tol && fabs(v->y - e[1]) < tol && fabs(v->z - e[2]) < tol;
}
static u8 *g_bikeParams[16];
static int g_nBikeParams;
static const char *g_bikeParamCls[16];
static u8 *bike_params(const char *cls) { u8 *p = held(md_new(cls, -1)); g_bikeParamCls[g_nBikeParams] = cls; g_bikeParams[g_nBikeParams++] = p; return p; }

static void test_bike(void)
{
    printf("[6] SS4's Bike_Chopper as built in Fusion: its raycast joint's 2 wheels as the editor makes them (no connection point),\n"
           "    placed from the model's bones as SS4 places them (its skeleton, stretched 1.2), the wheel parts without wheel\n"
           "    bones, SS4's telescopic suspensions (hard point offsets -0.3, -0.2); its AI drives it before it is turned on\n");
    static const char *const names[] = { "Body", "Steering", "BackSuspension", "Speedometer", "FrontSuspension", "FrontWheel",
                                         "BackWheel", "Engine", "" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) ident(names[i]);
    long live0 = g_liveAllocs;
    const double k = 1.2;
    const int nb = (int)(sizeof k_chopper / sizeof k_chopper[0]);
    /* the model: its instance (stretched 1.2), configuration, skeleton with one LOD of the chopper's bones */
    u8 *mi = blk(0x60), *mc = blk(0x150), *skl = blk(0x80), *lod = blk(0x40), *bones = blk((size_t)nb * B->SIZE_SkeletonBone);
    *(V3 *)(mi + B->OFF_MiStretch) = (V3){ 1.2f, 1.2f, 1.2f };
    *(u8 **)(mi + B->OFF_MiConfiguration) = mc;
    *(u8 **)(mc + B->OFF_McSkeleton) = skl;
    *(int *)(skl + B->OFF_SklLods) = 1; *(u8 **)(skl + B->OFF_SklLods + 8) = lod;
    arr_set(lod + B->OFF_LodBones, bones, nb);
    for (int i = 0; i < nb; i++) {
        u8 *b = bones + (size_t)i * B->SIZE_SkeletonBone;
        *(u64 *)(b + B->OFF_BoneName) = ident(k_chopper[i].name);
        memcpy(b + B->OFF_BoneAbs, k_chopper[i].m, 48);
    }
    /* the mechanism: the part Body with the chassis body and the raycast joint (its body where the part is) */
    u8 *mp = blk(B->SIZE_MechanismPart);
    *(u64 *)(mp + B->OFF_PartName) = ident("Body"); *(u8 **)(mp + B->OFF_PartJoint) = g_joint; *(u8 **)(mp + B->OFF_PartBody) = g_body;
    *(float *)(mp + B->OFF_PartAspectOffset + 12) = 1.0f;
    arr_set(g_mech + B->OFF_MechParts, mp, 1);
    *(u8 **)(g_mech + B->OFF_MechModelInstance) = mi;
    /* the joint: 2 wheels as Fusion's editor makes them (connection point 0, down, axle -X, its default lengths) */
    {
        u8 *wi = blk(2 * B->SIZE_WheelInfo);
        arr_set(g_joint + B->OFF_WheelInfos, wi, 2);
        for (int i = 0; i < 2; i++) {
            *(u64 *)(WI(i) + B->OFF_WiName) = ident(i ? "BackWheel" : "FrontWheel");
            *(V3 *)(WI(i) + B->OFF_WiDirection) = (V3){ 0, -1, 0 };
            *(V3 *)(WI(i) + B->OFF_WiAxle) = (V3){ -1, 0, 0 };
            WIF(i, B->OFF_WiRestLength) = 0.5f; WIF(i, B->OFF_WiMaxTravel) = 0.25f; WIF(i, B->OFF_WiRadius) = 0.5f;
            WIF(i, B->OFF_WiWidth) = 0.4f; WIF(i, B->OFF_WiStiffness) = 5.88f; WIF(i, B->OFF_WiMaxSuspForce) = 6000.0f;
            *(int *)(WI(i) + B->OFF_WiRaycast + B->OFF_WriInContact) = 1;
            g_fwdAbs[i] = (V3){ 0, 0, -1 };
        }
        arr_set(g_joint + B->OFF_RvForwardAbs, g_fwdAbs, 2);
        JF(B->OFF_RvLeaningVelocity) = 3.14159265f; JF(B->OFF_RvDesiredLeaning) = 0;
    }
    *(float *)(g_body + B->OFF_BodyMass) = 450.0f; *(float *)(g_mech + B->OFF_MechMass) = 450.0f;
    memset(g_body + B->OFF_AbsPlacement, 0, 28); *(float *)(g_body + B->OFF_AbsPlacement + 12) = 1.0f;
    /* its puppet params: a seat, no operator seat */
    arr((u8 *)g_vparams + B->OFF_Seats)->count = 1;
    *(u64 *)(g_vparams + B->OFF_OperatorSeat) = 0;
    VEH(B->OFF_Operator, u32) = 0; VEH(B->OFF_TurnedOn, int) = 0; VEH(B->OFF_LastDamage, u64) = 5;
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 0 };
    set_keys(0, 0, 0, 0); set_velocity(0);
    memset(&g_angVel, 0, sizeof g_angVel);
    g_attach = 0; g_detach = 0; g_logLen = 0; g_logText[0] = 0;

    /* the params, with the values of Bike_Chopper.ep */
    g_nhold = 0; g_nBikeParams = 0;
    u8 *pfw = bike_params("CVehicleWheelParams"), *pbw = bike_params("CVehicleWheelParams");
    *(float *)(pfw + 0x58) = 0.33f; *(float *)(pfw + 0x5c) = 0.13f; *(float *)(pfw + 0x60) = 1200.0f;
    *(float *)(pbw + 0x58) = 0.33f; *(float *)(pbw + 0x5c) = 0.19f; *(float *)(pbw + 0x60) = 1300.0f;
    u8 *pfs = bike_params("CTelescopicSuspensionParams"), *pbs = bike_params("CTelescopicSuspensionParams");
    {
        const float f[6] = { 20000, 5000, 3500, 0.42f, 0, 0.42f }, r[6] = { 40000, 2000, 4000, 0.35f, 0, 0.35f };
        memcpy(pfs + 0x58, f, sizeof f); memcpy(pbs + 0x58, r, sizeof r);
    }
    u8 *pe = bike_params("CICEngineParams");
    u8 *pp = bike_params("CGroundPropulsionParams");
    u8 *ps = bike_params("CTwoWheelVehicleSteeringParams");
    *(u64 *)(ps + 0x58) = ident("FrontWheel"); *(u64 *)(ps + 0x60) = ident("BackWheel");
    *(float *)(ps + 0x8c) = 45.0f; *(float *)(ps + 0x90) = 35.0f;
    u8 *pb = bike_params("CWheeledVehicleBehaviorParams"); *(int *)(pb + 0x68) = 1;
    u8 *pt = bike_params("CTwoWheeledVehicleBehaviorParams");
    /* the parts: the wheels without wheel bones (the front one with its steering bone), the suspensions, the engine */
    static const char *const propCls[5] = { "CVehicleWheelProperties", "CVehicleWheelProperties", "CTelescopicSuspensionProperties",
                                            "CTelescopicSuspensionProperties", "CICEngineProperties" };
    g_nparts = 0;
    for (int i = 0; i < 5; i++) g_props[g_nparts++] = md_new(propCls[i], -1);
    *(u64 *)(g_props[0] + 0x8) = ident("FrontWheel"); ptr_set((void **)(g_props[0] + 0x10), pfw);
    *(u64 *)(g_props[0] + 0x20) = ident("Steering");
    *(u64 *)(g_props[1] + 0x8) = ident("BackWheel"); ptr_set((void **)(g_props[1] + 0x10), pbw);
    *(int *)(g_props[1] + 0x28) = 1;
    *(u64 *)(g_props[2] + 0x8) = ident("FrontSuspension"); ptr_set((void **)(g_props[2] + 0x10), pfs);
    *(u64 *)(g_props[2] + 0x18) = ident("FrontWheel"); *(u64 *)(g_props[2] + 0x20) = ident("FrontSuspension");
    *(float *)(g_props[2] + 0x28) = -0.3f;
    *(u64 *)(g_props[3] + 0x8) = ident("BackSuspension"); ptr_set((void **)(g_props[3] + 0x10), pbs);
    *(u64 *)(g_props[3] + 0x18) = ident("BackWheel"); *(u64 *)(g_props[3] + 0x20) = ident("BackSuspension");
    *(float *)(g_props[3] + 0x28) = -0.2f;
    *(u64 *)(g_props[4] + 0x8) = ident("Engine"); ptr_set((void **)(g_props[4] + 0x10), pe);
    /* the vehicle makes its components */
    for (int i = 0; i < g_nparts; i++) {
        u8 *part = vcall(g_props[i], 2);
        *(u8 **)(part + 8) = g_veh;
        vcall2(part, 2, g_props[i]);
        g_parts[i] = part; g_partsData[i] = part;
    }
    arr_set(g_veh + B->OFF_Parts, g_partsData, g_nparts);
    g_prop = vcall(pp, 19); *(u8 **)(g_prop + 8) = g_veh; ptr_set((void **)(g_prop + 0x10), pp);
    VEH(B->OFF_Propulsion, u8 *) = g_prop; vcall(g_prop, 2);
    g_steer = vcall(ps, 19); *(u8 **)(g_steer + 8) = g_veh; ptr_set((void **)(g_steer + 0x10), ps);
    VEH(B->OFF_Steering, u8 *) = g_steer; vcall(g_steer, 2);
    g_beh = vcall(pb, 19); *(u8 **)(g_beh + 8) = g_veh; ptr_set((void **)(g_beh + 0x10), pb);
    g_tw = vcall(pt, 19); *(u8 **)(g_tw + 8) = g_veh; ptr_set((void **)(g_tw + 0x10), pt);
    g_behBike[0] = (u64)g_beh; g_behBike[1] = (u64)g_tw;
    arr_set(g_veh + B->OFF_Behaviors, g_behBike, 2);
    g_activates = 0;
    vcall(g_beh, 2); vcall(g_tw, 2);
    {
        V3 *c0 = (V3 *)(WI(0) + B->OFF_WiConnection);
        CHECK((c0->y != 0 || c0->z != 0) && near(WIF(0, B->OFF_WiStiffness), 20000.0f / 450, 1e-3f) && g_activates >= 1,
              "bound to the physics when the behavior is made (the mechanism is there): the wheels placed, their suspensions"
              " set, the body woken (%d)", g_activates);
        CHECK(log_has("wheeled vehicle behavior made (physics model Raycast)") && log_has("physics bound (1st time)") &&
              log_has("wheel part \"FrontWheel\" = joint wheel 0 \"FrontWheel\": hard point") && log_has("ray category \"\""),
              "the log: the behavior made, the binding, each wheel's place and suspension, the joint's ray category");
    }
    vcall(g_beh, 4); vcall(g_tw, 4);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 4);
    for (int i = 0; i < 2; i++) WIF(i, B->OFF_WiRaycast + B->OFF_WriSuspLength) = i ? 0.24f : 0.36f;   /* where the model has them */
    step(1);
    CHECK(log_has("its model is ready (activated)") && log_has("first step with a body") && log_has(": after 0.0 s: position"),
          "the log: the model ready, the first step, a status line");

    printf("  -- the wheels' geometry, from the bones\n");
    double Wf[3], Sf[3], Wb[3], Sb[3], Df[3], Db[3], cpf[3], cpb[3], n;
    chopper_pos("FrontWheel", k, Wf); chopper_pos("FrontSuspension", k, Sf);
    chopper_pos("BackWheel", k, Wb); chopper_pos("BackSuspension", k, Sb);
    for (int i = 0; i < 3; i++) { Df[i] = Wf[i] - Sf[i]; Db[i] = Wb[i] - Sb[i]; }
    n = sqrt(Df[0] * Df[0] + Df[1] * Df[1] + Df[2] * Df[2]); for (int i = 0; i < 3; i++) Df[i] /= n;
    n = sqrt(Db[0] * Db[0] + Db[1] * Db[1] + Db[2] * Db[2]); for (int i = 0; i < 3; i++) Db[i] /= n;
    for (int i = 0; i < 3; i++) { cpf[i] = Wf[i] - 0.3 * k * Df[i]; cpb[i] = Wb[i] - 0.2 * k * Db[i]; }
    printf("     front: centre (%.4f, %.4f, %.4f), along (%.4f, %.4f, %.4f), hard point (%.4f, %.4f, %.4f)\n",
           Wf[0], Wf[1], Wf[2], Df[0], Df[1], Df[2], cpf[0], cpf[1], cpf[2]);
    printf("     back:  centre (%.4f, %.4f, %.4f), along (%.4f, %.4f, %.4f), hard point (%.4f, %.4f, %.4f)\n",
           Wb[0], Wb[1], Wb[2], Db[0], Db[1], Db[2], cpb[0], cpb[1], cpb[2]);
    CHECK(near3((V3 *)(WI(0) + B->OFF_WiConnection), cpf, 1e-4) && near3((V3 *)(WI(0) + B->OFF_WiDirection), Df, 1e-4),
          "FrontWheel: its hard point 0.36 m above the wheel bone (SS4's -0.3 x 1.2) on the line from the bone FrontSuspension");
    CHECK(near3((V3 *)(WI(1) + B->OFF_WiConnection), cpb, 1e-4) && near3((V3 *)(WI(1) + B->OFF_WiDirection), Db, 1e-4),
          "BackWheel: its hard point 0.24 m above the wheel bone on the line from the bone BackSuspension");
    {
        const double ax[3] = { -1, 0, 0 };
        CHECK(near3((V3 *)(WI(0) + B->OFF_WiAxle), ax, 1e-6) && near3((V3 *)(WI(1) + B->OFF_WiAxle), ax, 1e-6),
              "the axles kept (at a right angle to the suspensions already)");
    }
    CHECK(near(WIF(0, B->OFF_WiRadius), 0.396f, 1e-5f) && near(WIF(1, B->OFF_WiWidth), 0.228f, 1e-5f) &&
          near(WIF(0, B->OFF_WiRestLength), 0.504f, 1e-5f) && near(WIF(0, B->OFF_WiMaxTravel), 0.504f, 1e-5f) &&
          near(WIF(1, B->OFF_WiRestLength), 0.42f, 1e-5f),
          "SS4's lengths stretched with the model: radius 0.396, width 0.228, rest lengths 0.504 and 0.42");
    CHECK(near(WIF(0, B->OFF_WiStiffness), 20000.0f / 450, 1e-3f) && near(WIF(1, B->OFF_WiDampRelax), 4000.0f / 450, 1e-3f),
          "the suspensions' stiffness and damping per kilogram (450 kg)");
    {
        double wb = -Wf[2] + Wb[2];
        CHECK(near(*(float *)(g_prop + 0x38), (float)wb, 1e-4f), "the wheelbase from the wheel centres: %.4f m", *(float *)(g_prop + 0x38));
    }
    CHECK(*(u64 *)(g_parts[0] + 0x30) == ident("FrontWheel") && *(u64 *)(g_parts[1] + 0x30) == ident("BackWheel") &&
          log_has("wheel part without a wheel bone: it uses the model's bone \"FrontWheel\"") &&
          log_has("wheel part without a wheel bone: it uses the model's bone \"BackWheel\""),
          "the wheel parts without a wheel bone took the model's bones named like them (logged)");
    {
        u8 *fa = *(u8 **)(g_parts[0] + 0x50), *ba = *(u8 **)(g_parts[1] + 0x50);
        CHECK(fa && ba && g_attach == 2 && *(u64 *)(fa + B->OFF_WaBone) == ident("FrontWheel") &&
              *(u64 *)(fa + B->OFF_WaSteeringBone) == ident("Steering") && *(u64 *)(fa + B->OFF_WaSuspensionBone) == ident("FrontSuspension") &&
              *(u64 *)(ba + B->OFF_WaBone) == ident("BackWheel") && *(u64 *)(ba + B->OFF_WaSuspensionBone) == ident("BackSuspension"),
              "2 wheel adjusters on the model: the wheel bones, the fork (Steering) and the suspension bones");
        CHECK(near(((V3 *)(fa + B->OFF_WaPosition))->y, 0, 1e-5f) && near(((V3 *)(ba + B->OFF_WaPosition))->y, 0, 1e-5f),
              "the suspensions as long as where the model has the wheels (0.36, 0.24): the suspension bones where the model has them");
        WIF(0, B->OFF_WiRaycast + B->OFF_WriSuspLength) = 0.30f;
        *(int *)(WI(1) + B->OFF_WiRaycast + B->OFF_WriInContact) = 0;
        step(1);
        CHECK(near(((V3 *)(fa + B->OFF_WaPosition))->y, 0.05f, 1e-5f) && near(((V3 *)(ba + B->OFF_WaPosition))->y, (0.24f - 0.42f) / 1.2f, 1e-5f),
              "compressed 6 cm: the fork's suspension bone 5 cm up in the model (6 / 1.2); the back wheel in the air: down at its rest length (%.3f)",
              ((V3 *)(ba + B->OFF_WaPosition))->y);
        *(int *)(WI(1) + B->OFF_WiRaycast + B->OFF_WriInContact) = 1;
    }
    CHECK(log_has("it has seats but no operator seat"), "logged: it has a seat but no operator seat, so a rider would not drive it");

    printf("  -- the program sets the joint up anew (its template's values): bound again\n");
    {
        V3 cp0 = *(V3 *)(WI(0) + B->OFF_WiConnection);
        *(V3 *)(WI(0) + B->OFF_WiConnection) = (V3){ 0, 0, 0 };
        WIF(0, B->OFF_WiStiffness) = 5.88f; WIF(0, B->OFF_WiRadius) = 0.5f;
        g_activates = 0;
        step(1);
        V3 *c = (V3 *)(WI(0) + B->OFF_WiConnection);
        CHECK(near(c->y, cp0.y, 1e-5f) && near(c->z, cp0.z, 1e-5f) && near(WIF(0, B->OFF_WiStiffness), 20000.0f / 450, 1e-3f) &&
              near(WIF(0, B->OFF_WiRadius), 0.396f, 1e-5f) && g_activates >= 1 && log_has("physics bound (2nd time)"),
              "the wheel's place, stiffness and radius are back, the body woken, logged (2nd binding)");
        int a = g_activates;
        step(70);
        CHECK(g_activates >= a + 55 && g_activates <= a + 62, "kept awake about a second after a binding (%d steps)", g_activates - a);
    }
    printf("  -- asleep: nobody drives, it stays asleep; driven, it is woken\n");
    {
        *(u32 *)(g_body + B->OFF_AspectFlags) &= ~2u;
        int a = g_activates;
        step(30);
        CHECK(g_activates == a, "nobody drives it: asleep (%d wake-ups)", g_activates - a);
    }
    printf("  -- its AI drives it: not turned on, nobody on it\n");
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, -8.0f };
    {
        int a = g_activates;
        step(30);
        CHECK(g_activates >= a + 30, "driven: its body woken in every step (%d)", g_activates - a);
    }
    CHECK(force(1) > 1000.0f && force(0) == 0 && brakef(1) == 0, "the back wheel drives it ahead (%.1f N)", force(1));
    CHECK(log_has("first drive from its own AI's desired movement"), "the log: the first drive, from its AI");
    vcall(g_prop, 5);                                       /* the vehicle's TurnOff */
    step(5);
    CHECK(force(1) == 0 && brakef(1) > 0, "turned off (the vehicle's TurnOff): no drive, it brakes");
    vcall(g_prop, 6);                                       /* TurnOn */
    step(30);
    CHECK(force(1) > 1000.0f, "turned on again: it drives (%.1f N)", force(1));
    *(V3 *)(g_veh + B->OFF_DesiredTempoAbs) = (V3){ 0, 0, 0 };

    printf("  -- torn down like the vehicle does it\n");
    for (int i = 0; i < 2; i++) vcall((void *)g_behBike[i], 3);
    vcall(g_prop, 3); vcall(g_steer, 3);
    for (int i = 0; i < g_nparts; i++) vcall(g_parts[i], 3);
    for (int i = 0; i < 2; i++) delete_like_vehicle((void *)g_behBike[i]);
    delete_like_vehicle(g_prop); delete_like_vehicle(g_steer);
    for (int i = 0; i < g_nparts; i++) delete_like_vehicle(g_parts[i]);
    arr(g_veh + B->OFF_Parts)->count = 0; arr(g_veh + B->OFF_Behaviors)->count = 0;
    VEH(B->OFF_Propulsion, u8 *) = 0; VEH(B->OFF_Steering, u8 *) = 0;
    CHECK(g_detach == 2, "the 2 wheel adjusters taken off the model (%d)", g_detach);
    for (int i = 0; i < g_nparts; i++) md_delete(propCls[i], g_props[i], -1);
    {
        int ok = 1;
        for (int i = 0; i < g_nBikeParams; i++) {
            if (refcount(g_bikeParams[i]) != 1) { printf("    %s: %u references\n", g_bikeParamCls[i], refcount(g_bikeParams[i])); ok = 0; }
            *(u32 *)(g_bikeParams[i] + 0xC) = 0;
            md_delete(g_bikeParamCls[i], g_bikeParams[i], -1);
        }
        CHECK(ok, "every params resource back to the one reference the vehicle's params hold");
    }
    *(u8 **)(g_mech + B->OFF_MechModelInstance) = 0;
    CHECK(g_liveAllocs == live0, "nothing left (%ld allocations more)", g_liveAllocs - live0);
    CHECK(g_badFrees == 0, "nothing freed that was not allocated");
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    const char *exePath = argc > 1 ? argv[1] : EXE_FILE;
    const char *pluginPath = argc > 2 ? argv[2] : "Sam2017_SS4Vehicles.asi";
    if (argc > 3) g_mode = argv[3];
    setvbuf(stdout, 0, _IONBF, 0);

    struct sigaction sa = { 0 };
    sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);

    load_editor(exePath);
    B = find_build();
    setup_teb();
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\" EXE_FILE, g_exePathW, 512);
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\plugins\\Sam2017_SS4Vehicles.asi", g_selfPathW, 512);
    g_plugin = load_plugin(pluginPath, &g_pluginSize);
    printf(EXE_FILE " of %ls mapped at %p, plugin at %p\n", (wchar_t *)B->date, (void *)g_exe, (void *)g_plugin);
    CHECK(AT(B->rvaAlloc) == 0x140B20C00ULL && AT(B->rvaFree) == 0x140B20F70ULL && AT(B->rvaAllocArray) == 0x140B20B40ULL &&
          AT(B->rvaArrayCount) == 0x140B214B0ULL && AT(B->rvaUntrack) == 0x140B216E0ULL,
          "the plugin's memory functions are the ones the harness stands in for");

    if (!strcmp(g_mode, "full")) {
        env_set("SAM2017_ASI_WINDOW", "1");
        printf("[1] install (loaded by msimg32.dll before the program starts)\n");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        test_registration();
        if (g_table) { test_objects(); test_vehicle(); test_two_wheeler(); test_bike(); }
    } else if (!strcmp(g_mode, "noplugin")) {
        printf("[*] the program's own declarations, without the plugin\n");
        install_memory_standins();
        g_quietLog = 1;
        ((fn_void)0x140B416C0ULL)();
        ((fn_init_module)0x140B589D0ULL)((const char *)0x141C96DB8ULL);
        printf("  Core done\n");
        int calls = 0;
        CHECK(game_declarations("Game", &calls), "%d calls", calls);
        printf("  game module done\n");
    } else if (!strcmp(g_mode, "cookie")) {
        printf("[*] install by another early loader (no SAM2017_ASI_WINDOW, /GS cookie still default)\n");
        test_install_ok();
    } else if (!strcmp(g_mode, "late")) {
        printf("[*] loaded after the program started\n");
        *(u64 *)AT(B->rvaSECURITY_COOKIE) = 0x1234567890ULL;
        g_dllMain(g_plugin, 1, 0);
        CHECK(log_has("NOT APPLIED: It was loaded after the program had started"), "logged as not applied (late)");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "Sam2017_SS4Vehicles.asi was not applied to " EXE_FILE "."), "user told once with a message box");
        CHECK(site_untouched() && g_nprot == 0, "program code untouched, no page protection changed");
    } else if (!strcmp(g_mode, "twice")) {
        printf("[*] two copies of the plugin (e.g. in scripts\\ and plugins\\)\n");
        env_set("SAM2017_ASI_WINDOW", "1");
        test_install_ok();
        u8 *t0 = rel32_target(AT(B->rvaSite));
        u32 sz2; u8 *second = load_plugin(pluginPath, &sz2);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "second copy skips");
        CHECK(rel32_target(AT(B->rvaSite)) == t0, "first copy's redirect kept");
        env_set("SAM2017_SS4Vehicles", 0);
        g_logLen = 0; g_logText[0] = 0;
        u8 *third = load_plugin(pluginPath, &sz2);
        g_dllMain(third, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "third copy recognizes the stub signature");
        CHECK(g_boxes == 0, "no message box");
    } else if (!strcmp(g_mode, "conflict")) {
        u64 site = AT(B->rvaSite);
        printf("[*] another mod already changed the call (%#lx)\n", site);
        env_set("SAM2017_ASI_WINDOW", "1");
        *(int32_t *)(site + 1) += 0x10;
        g_dllMain(g_plugin, 1, (void *)1);
        /* it finds the call as the only call of the vehicle engine declarations' initializer: one that calls something
           else is not found */
        CHECK(log_has("NOT APPLIED: This version of the program is not compatible with it: a place it uses was not found (Site)"),
              "reported (%s)", strstr(g_logText, "NOT APPLIED"));
        CHECK(g_boxes == 1, "user told with a message box");
        *(int32_t *)(site + 1) -= 0x10;
        CHECK(site_untouched() && g_nprot == 0, "nothing patched, no page protection changed");
    } else if (!strcmp(g_mode, "relied")) {
        /* a byte of a function the plugin relies on: the vehicle entity's steering update (its virtual function 388,
           which it reads from the entity's vtable) */
        u64 region = *(u64 *)(AT(B->rvaVT_VehicleEntity) + 8 * 388);
        printf("[*] code the plugin relies on was changed (the vehicle entity's virtual function 388, %#lx)\n", region);
        env_set("SAM2017_ASI_WINDOW", "1");
        *(u8 *)(region + 4) ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED: This version of the program is not compatible with it: the program code it relies "
                      "on is different (the vehicle entity's virtual function 388)"), "reported (%s)", strstr(g_logText, "NOT APPLIED"));
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible"), "user told with a message box");
        CHECK(site_untouched() && g_nprot == 0, "program code untouched, no page protection changed");
        *(u8 *)(region + 4) ^= 1;
    } else if (!strcmp(g_mode, "member")) {
        /* the program's type descriptions name a member the plugin reads differently: not applied */
        printf("[*] a member the plugin reads has another name (CWheelInfo::wi_fWheelsRadius)\n");
        env_set("SAM2017_ASI_WINDOW", "1");
        char *name = (char *)memmem(g_exe, g_exeSize, "wi_fWheelsRadius", 17);
        CHECK(name != 0, "its name found in the program (%p)", name);
        if (name) name[3] = 'X';
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED: This version of the program is not compatible with it: a member it uses is not declared "
                      "(CWheelInfo::wi_fWheelsRadius)"), "reported (%s)", strstr(g_logText, "NOT APPLIED"));
        CHECK(g_boxes == 1, "user told with a message box");
        if (name) name[3] = 'f';
        CHECK(site_untouched() && g_nprot == 0, "program code untouched, no page protection changed");
    } else if (!strcmp(g_mode, "otherexe")) {
        printf("[*] loaded by another program (OtherProgram.exe) from the same plugins folder\n");
        utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\OtherProgram.exe", g_exePathW, 512);
        env_set("SAM2017_ASI_WINDOW", "1");
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("nothing to do: OtherProgram.exe is neither Sam2017_SeriousEditor.exe nor Sam2017_Unrestricted.exe"),
              "logs 'nothing to do' for another program");
        CHECK(g_boxes == 0 && site_untouched(), "no message box, program code untouched");
    } else if (!strcmp(g_mode, "wrongbuild")) {
        /* a build it was not made from (another date and checksum) with the same code: it finds what it uses */
        printf("[*] another build of " EXE_FILE " with the same code\n");
        *(u32 *)(g_exe + pe_nt(g_exe) + 8) = 0x5D000000;
        *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64) ^= 0x10101;
        env_set("SAM2017_ASI_WINDOW", "1");
        test_install_ok();
        env_set("SAM2017_ASI_WINDOW", 0);
        test_registration();
    } else {
        printf("unknown mode %s\n", g_mode);
        return 2;
    }
    printf("%s: %d failure(s)\n", g_mode, g_failures);
    return g_failures ? 1 : 0;
}

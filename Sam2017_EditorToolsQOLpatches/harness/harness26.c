/*
 * Test harness for Sam2017_EditorToolsQOLpatches.asi (Linux x86-64).
 *
 * Maps the real Sam2017_SeriousEditor.exe image at its fixed base 0x140000000, loads the plugin
 * DLL with a fake kernel32, calls its DllMain, then runs the editor's own code:
 *   - its static initializers, object IDs and the document's undo journal;
 *   - a skeleton (CEditSkeleton with a LOD) and its bones made with the skeleton editor's own
 *     undoable functions (create bone, set name, parent and placement) in one undo step;
 *   - the skeleton editor's own bone selection object (vtable 0x142680678) and its select and
 *     deselect functions, at +0x3A0 of a stand-in skeleton editor;
 *   - the tools Tool.SetBoneParent and Tool.SetBoneParentInPlace, made by their own factories and
 *     run through vtable slot 30, as the editor's tool activation runs them: with one bone selected
 *     the editor's Reparent (0x141A2ED70), with several the plugin's;
 *   - the editor's undo and redo.
 * The skeleton editor's window and its text dialog (0x1416B3E30) are faked: the dialog records
 * what it was asked and answers with the test's text.
 *
 * GUI border colours (borders_part.c): the editor's preferences (0x141675DD0), its GUI colours
 * service (0x1416BE6B0: the section "Skins/Custom/Colors", and with the plugin its own), its GUI
 * classes and its borders service (0x1416D00F0, 0x141756280, 0x1416950C0), then the editor's own
 * border registrations (the skin's borders, the tab bar, the tabs, the document panels), the
 * colours' mdPostChange and "set defaults", and the writing of the preference modules
 * (0x1416763C0). Faked: posting GUI messages, writing a .prefs file (recorded) and two type
 * descriptions of the GUI classes (the meta types are not registered in this harness).
 */
#define _GNU_SOURCE
#include <math.h>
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

/* while the editor's static initializers run, a crash or an unemulated import skips the one that
   caused it instead of ending the harness */
static sigjmp_buf g_initJmp;
static volatile int g_inInit;
static int g_initSkipped;

#define MSABI __attribute__((ms_abi))
typedef uint16_t WCHAR;
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef long long s64;

#define EXE_BASE 0x140000000ULL

static u8 *g_exe = (u8 *)EXE_BASE;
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
    if (g_inInit) { g_inInit = 0; siglongjmp(g_initJmp, 2); }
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

MSABI static u64 e_Ret0(void) { return 0; }
MSABI static u64 e_Ident(u64 x) { return x; }
MSABI static u64 e_Ret1(void) { return 1; }

static void *editor_import(const char *dll, const char *fn, int index)
{
    static const char *const ret0[] = { "SetUnhandledExceptionFilter", 0 };
    static const char *const ret1[] = { 0 };
    static const char *const ident1[] = { "EncodePointer", "DecodePointer", 0 };
    for (int i = 0; ident1[i]; i++) if (!strcmp(fn, ident1[i])) return (void *)e_Ident;
    for (int i = 0; ret0[i]; i++) if (!strcmp(fn, ret0[i])) return (void *)e_Ret0;
    for (int i = 0; ret1[i]; i++) if (!strcmp(fn, ret1[i])) return (void *)e_Ret1;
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

/* the memory manager's state block (0x14323E718): the object ID table (0x140B2BF30) takes its lock;
   EnterCriticalSection is a no-op here, so a dummy lock is enough */
MSABI static void *m_state(void)
{
    static u8 dummyLock[0x40];
    *(u64 *)0x14323E720ULL = (u64)dummyLock;
    return (void *)0x14323E718ULL;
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

/* "Code guard was activated" (0x140B33590): reported with its caller, then the editor goes on */
static int g_codeGuards;
MSABI static void code_guard(const char *a, const char *b, const char *c, int d)
{
    (void)a; (void)b; (void)c; (void)d;
    g_codeGuards++;
    printf("  CODE GUARD from %p", __builtin_return_address(0));
    if (getenv("HARNESS_GUARD_STACK")) {
        u64 *sp = (u64 *)__builtin_frame_address(0);
        int n = 0;
        printf(" (stack:");
        for (int i = 0; i < 200 && n < 10; i++)
            if (sp[i] >= EXE_BASE + 0x1000 && sp[i] < EXE_BASE + 0x1B94000) { printf(" %#lx", (unsigned long)sp[i]); n++; }
        printf(")");
    }
    printf("\n");
}

static void install_memory_standins(void)
{
    write_jmp(0x140B33590, (void *)code_guard);
    write_jmp(0x140B27620, (void *)h_strdup);
    write_jmp(0x140B20290, (void *)editor_log_sink);
    write_jmp(0x140B20C00, (void *)m_alloc_tag);
    write_jmp(0x140B20B40, (void *)m_alloc3);
    write_jmp(0x140B213B0, (void *)m_alloc_flags);   /* 0x140B213A0 jumps here */
    write_jmp(0x140B20F70, (void *)m_free);
    write_jmp(0x140B21070, (void *)m_free_tag);
    write_jmp(0x140B214B0, (void *)m_size);
    write_jmp(0x140B218D0, (void *)m_realloc);
    write_jmp(0x140B216E0, (void *)m_free_tag);
    write_jmp(0x140B20E00, (void *)m_calloc);
    write_jmp(0x140B20710, (void *)m_state);         /* allocator state block (its lock) */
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
static void *g_allocAt[16];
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
    if (g_nalloc < 16) g_allocAt[g_nalloc++] = p;
    return p;
}
MSABI static int k_VirtualFree(void *addr, size_t size, u32 type) { (void)size; (void)type; munmap(addr, 0x10000); return 1; }
MSABI static int k_VirtualProtect(void *addr, size_t size, u32 prot, u32 *old)
{
    u64 a = (u64)addr;
    u32 guess = 0x04;
    if (a >= EXE_BASE + 0x1000 && a < EXE_BASE + 0x1B94000) guess = 0x20;          /* .text  */
    else if (a >= EXE_BASE + 0x1B94000 && a < EXE_BASE + 0x28D3000) guess = 0x02;  /* .rdata */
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
        else if (a < EXE_BASE + 0x1B94000) prot = 0x20;                          /* .text  */
        else if (a < EXE_BASE + 0x28D3000) prot = 0x02;                          /* .rdata */
        else if (a >= EXE_BASE + 0x3385000) prot = 0x02;                         /* .pdata, .rsrc... */
        for (int i = g_nprot - 1; i >= 0; i--)
            if ((g_prot[i].addr & ~0xFFFULL) <= a && a < g_prot[i].addr + g_prot[i].size) { prot = g_prot[i].prot; break; }
        mbi->AllocationBase = (void *)EXE_BASE; mbi->RegionSize = 0x1000; mbi->State = 0x1000; mbi->Protect = prot;
    } else if (maps_lookup(a, &s, &e, &ns, &pe)) {
        mbi->AllocationBase = (void *)s; mbi->RegionSize = e - a; mbi->State = 0x1000; mbi->Protect = 0x40;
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
    if (!strstr(logName, "Sam2017_SeriousEditor.asi.log")) printf("  !! log file name: %s\n", logName);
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
MSABI static u32 k_GetCurrentThreadId(void) { return 1; }
MSABI static void k_Sleep(u32 ms) { (void)ms; }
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
        { "GetCurrentThreadId", (void *)k_GetCurrentThreadId }, { "Sleep", (void *)k_Sleep },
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
    memcpy(tlsArray[0], (void *)0x143588000ULL, 0x6C);    /* editor TLS template (index 0) */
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
    if (g_inInit) { g_inInit = 0; siglongjmp(g_initJmp, 1); }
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
/* Sam2017_EditorToolsQOLpatches tests                                 */
/* ------------------------------------------------------------------ */

typedef MSABI void (*fn_void)(void);
typedef MSABI void *(*fn_ptr)(void);
typedef MSABI void *(*fn_ptr_ptr)(void *);
typedef MSABI void (*fn_void_ptr)(void *);
typedef MSABI void (*fn_void_ptr_ptr_int)(void *, void *, int);
typedef MSABI void *(*fn_alloc)(size_t, void *);
typedef MSABI u64 *(*fn_ident)(u64 *out, const char *s);
typedef MSABI const char *(*fn_id_text)(u64 id);
typedef MSABI void *(*fn_scope_begin)(void *scope, void *tool);
typedef MSABI void (*fn_scope_commit)(void *scope, const char *name, int flag);
typedef MSABI void (*fn_scope_end)(void *scope);
typedef MSABI int (*fn_tool_exec)(void *tool);
typedef MSABI int (*fn_int_ptr)(void *);
typedef MSABI int (*fn_int_int)(int);
typedef MSABI void (*fn_void_int)(int);
typedef MSABI void (*fn_void_int_u64)(int, u64);
typedef MSABI void (*fn_void_int_ptr)(int, const void *);
typedef MSABI void (*fn_void_int_float)(int, float);
typedef MSABI void *(*fn_ptr_ptr_ptr)(void *, void *);
typedef MSABI float *(*fn_placement)(float *out, int bone, int flags);
typedef MSABI u64 *(*fn_bone_ident)(u64 *out, int bone);
typedef MSABI void *(*fn_ptr_int)(int);

#define SLOT_REPARENT     0x1426883F0ULL     /* vtable 0x142688300 (Tool.SetBoneParent), slot 30 */
#define SLOT_IN_PLACE     0x142688510ULL     /* vtable 0x142688420 (Tool.SetBoneParentInPlace), slot 30 */
#define ORIG_REPARENT     0x141A2ED60ULL
#define ORIG_IN_PLACE     0x141A2ED50ULL
#define FACTORY_REPARENT  0x141A30030ULL
#define FACTORY_IN_PLACE  0x141A2FFF0ULL
#define TREE_GLOBAL       0x143374080ULL     /* the skeleton tree view (0x141A2D1D0 returns it) */

static int in_plugin(u64 a) { return a >= (u64)g_plugin && a < (u64)g_plugin + g_pluginSize; }
static int log_has(const char *s) { return strstr(g_logText, s) != 0; }
static u64 ident(const char *s) { u64 id = 0; ((fn_ident)0x140B2A840ULL)(&id, s); return id; }
static const char *id_text(u64 id) { const char *s = ((fn_id_text)0x140B2A700ULL)(id); return s ? s : ""; }
static void *eng_alloc(size_t n) { void *p = ((fn_alloc)0x140B20C00ULL)(n, 0); memset(p, 0, n); return p; }

/* the program image as loaded, before the plugin ran */
static u8 *g_pristine;
static void map_pristine(void) { g_pristine = malloc(g_exeSize); memcpy(g_pristine, g_exe, g_exeSize); }
static long image_diff(u64 *first)
{
    long n = 0;
    for (u64 i = 0; i < g_exeSize; i++) {
        if (g_exe[i] == g_pristine[i]) continue;
        if (!n && first) *first = EXE_BASE + i;
        n++;
    }
    return n;
}
/* 1 when every byte that differs from the loaded image is inside one of the two slots */
static int only_slots_changed(void)
{
    for (u64 i = 0; i < g_exeSize; i++) {
        if (g_exe[i] == g_pristine[i]) continue;
        u64 a = EXE_BASE + i;
        if (!((a >= SLOT_REPARENT && a < SLOT_REPARENT + 8) || (a >= SLOT_IN_PLACE && a < SLOT_IN_PLACE + 8))) {
            printf("      unexpected change at %#lx\n", (unsigned long)a);
            return 0;
        }
    }
    return 1;
}

/* ---- the editor's runtime --------------------------------------------------------------------- */
static int g_initIndex;
MSABI static u64 ret0_fn(void) { return 0; }
static void run_static_initializers(u64 from, u64 to)
{
    for (u64 a = from; a < to; a += 8) {
        u64 fn = *(u64 *)a;
        g_initIndex = (int)((a - from) / 8);
        if (!fn) continue;
        int r = sigsetjmp(g_initJmp, 1);
        if (r == 0) { g_inInit = 1; ((fn_void)fn)(); g_inInit = 0; }
        else g_initSkipped++;
    }
}
static void start_editor_runtime(void)
{
    install_memory_standins();
    /* the C runtime's table of optional Windows functions (stored XOR the /GS cookie): all "absent" */
    for (u64 a = 0x143381270ULL; a < 0x143381398ULL; a += 8) if (!*(u64 *)a) *(u64 *)a = *(u64 *)0x142A93348ULL;
    write_jmp(0x141AFB4A8ULL, (void *)ret0_fn);           /* atexit: destructors are not needed here */
    run_static_initializers(0x141B94CC0ULL, 0x141BB7A08ULL);
    ((fn_void)0x140B2BC60ULL)();                           /* the engine's object ID tables */
    /* the editor's Reparent keeps IDENT("HintList.Bones") in a function-local static (0x1433747E0) made
       on first use under the C runtime's thread-safe statics, whose wait functions are not set up here:
       give it its value, with its guard at the thread's epoch (INT_MIN, from the TLS template) */
    *(u64 *)0x1433747E0ULL = ident("HintList.Bones");
    *(u32 *)0x1433747E8ULL = *(u32 *)0x143588068ULL;
}

/* ---- the document's undo, tools ----------------------------------------------------------------- */
static u8 *g_holder;
static void *make_tool_with_journal(u64 factory)
{
    void *tool = ((fn_ptr)factory)();
    u8 *j = eng_alloc(0x20);
    ((fn_ptr_ptr)0x141622960ULL)(j);
    *(void **)((u8 *)tool + 0x30) = j;
    ((fn_void_ptr_ptr_int)0x141622A40ULL)(j, tool, 0);
    return tool;
}
/* a tool run as the editor's tool activation runs it: made by its factory, with its journal, slot 30 */
static int run_tool(u64 factory)
{
    void *tool = make_tool_with_journal(factory);
    return ((fn_tool_exec)(*(u64 **)tool)[30])(tool);
}
static void undo(void) { ((void (MSABI *)(int))0x141684E40ULL)(0); }
static void redo(void) { ((void (MSABI *)(int))0x141684CC0ULL)(0); }

/* ---- the skeleton, made with the skeleton editor's own functions ------------------------------- */
typedef struct { float qx, qy, qz, qw, vx, vy, vz; } QV;
static u8 *g_eskel, *g_lod;
static int g_hLod;
static const struct { const char *name, *parent; double x, y, z, h, p, b; } k_bones[] = {
    { "Root",   "",       0, 0, 0 },
    { "Pelvis", "Root",   0, 1.0, 0,       10, 0, 0 },
    { "Spine",  "Pelvis", 0, 0.2, 0.02,    0, 5, 0 },
    { "Chest",  "Spine",  0, 0.25, 0,      0, 0, -3 },
    { "Neck",   "Chest",  0, 0.2, 0.01 },
    { "Head",   "Neck",   0, 0.12, 0,      15, 0, 0 },
    { "ArmL",   "Chest",  0.2, 0.15, 0,    0, 0, 80 },
    { "HandL",  "ArmL",   0, 0.5, 0,       0, 20, 0 },
    { "ArmR",   "Chest",  -0.2, 0.15, 0,   0, 0, -80 },
    { "HandR",  "ArmR",   0, 0.5, 0 },
    { "LegL",   "Pelvis", 0.1, -0.1, 0,    5, -10, 0 },
    { "LegR",   "Pelvis", -0.1, -0.1, 0,   -5, -10, 0 },
    { "Prop",   "",       0.5, 1.2, 0.3,   30, 20, 10 },
};
#define NB ((int)(sizeof k_bones / sizeof k_bones[0]))

/* quaternion of heading, pitch, banking (degrees), as the editor's HPB: Qy(h) Qx(p) Qz(b) */
static void q_hpb(double h, double p, double b, float *q)
{
    const double D = 3.14159265358979323846 / 360;
    double ch = cos(h * D), sh = sin(h * D), cp = cos(p * D), sp = sin(p * D), cb = cos(b * D), sb = sin(b * D);
    /* Qy(h) * Qx(p) */
    double x = ch * sp, y = sh * cp, z = -sh * sp, w = ch * cp;
    /* * Qz(b) */
    q[0] = (float)(x * cb + y * sb); q[1] = (float)(y * cb - x * sb); q[2] = (float)(z * cb + w * sb); q[3] = (float)(w * cb - z * sb);
}

static int bone_handle(const char *name)
{
    int n = *(int *)(g_lod + 0x30);
    u8 **bones = *(u8 ***)(g_lod + 0x28);
    for (int i = 0; i < n; i++)
        if (*(u64 *)bones[i] == ident(name)) return ((fn_int_ptr)0x141A1CED0ULL)(bones[i]);
    return -1;
}
static u8 *bone_obj(int h) { return ((fn_ptr_int)0x141A1CF00ULL)(h); }
static const char *bone_name(int h) { u64 id = 0; return id_text(*((fn_bone_ident)0x141A130A0ULL)(&id, h)); }
static const char *parent_name(const char *b) { u64 id = 0; return id_text(*((fn_bone_ident)0x141A13160ULL)(&id, bone_handle(b))); }
/* the parent bone the editor finds for a bone (its own lookup by name), "" for none */
static const char *parent_bone(const char *b)
{
    int p = ((fn_int_int)0x141A36390ULL)(bone_handle(b));
    return p == -1 ? "" : bone_name(p);
}
static QV placement(const char *b) { QV r; ((fn_placement)0x141A36290ULL)((float *)&r, bone_handle(b), 0); return r; }
static QV rel_placement(const char *b) { QV r; memcpy(&r, bone_obj(bone_handle(b)) + 0x40, sizeof r); return r; }
static double qv_diff(QV a, QV b)
{
    double s = a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw, sg = s < 0 ? -1 : 1, m = 0;
    double d[7] = { a.qx - sg * b.qx, a.qy - sg * b.qy, a.qz - sg * b.qz, a.qw - sg * b.qw, a.vx - b.vx, a.vy - b.vy, a.vz - b.vz };
    for (int i = 0; i < 7; i++) if (fabs(d[i]) > m) m = fabs(d[i]);
    return m;
}

static void build_skeleton(void)
{
    g_eskel = eng_alloc(0x48);
    ((fn_ptr_ptr)0x141A1C260ULL)(g_eskel);                          /* CEditSkeleton */
    g_lod = ((fn_ptr_ptr_ptr)0x141A1C9A0ULL)(g_eskel, 0);            /* CEditSkeleton: new LOD */
    g_hLod = ((fn_int_ptr)0x141A1D000ULL)(g_lod);
    void *tool = make_tool_with_journal(FACTORY_REPARENT);
    void *scope[4] = { 0 };
    ((fn_scope_begin)0x141600170ULL)(scope, tool);
    for (int i = 0; i < NB; i++) {
        int h = ((fn_int_int)0x141A128A0ULL)(g_hLod);               /* create bone (undoable) */
        ((fn_void_int_u64)0x141A134D0ULL)(h, ident(k_bones[i].name));
        if (k_bones[i].parent[0]) ((fn_void_int_u64)0x141A134F0ULL)(h, ident(k_bones[i].parent));
        QV r;
        q_hpb(k_bones[i].h, k_bones[i].p, k_bones[i].b, &r.qx);
        r.vx = (float)k_bones[i].x; r.vy = (float)k_bones[i].y; r.vz = (float)k_bones[i].z;
        ((fn_void_int_ptr)0x141A13510ULL)(h, &r);
    }
    ((fn_scope_commit)0x1416002E0ULL)(scope, "harness skeleton", 1);
    ((fn_scope_end)0x141600210ULL)(scope);
}

/* the whole skeleton: each bone's parent name, parent bone and both placements */
typedef struct { char pname[64], pbone[64]; QV rel, abs; } BoneState;
static void snapshot(BoneState *s)
{
    for (int i = 0; i < NB; i++) {
        snprintf(s[i].pname, 64, "%s", parent_name(k_bones[i].name));
        snprintf(s[i].pbone, 64, "%s", parent_bone(k_bones[i].name));
        s[i].rel = rel_placement(k_bones[i].name);
        s[i].abs = placement(k_bones[i].name);
    }
}
static int bone_index(const char *n) { for (int i = 0; i < NB; i++) if (!strcmp(k_bones[i].name, n)) return i; return -1; }
/* same skeleton: parent names, parent bones and relative placements exactly */
static int same_exactly(const BoneState *a, const BoneState *b)
{
    for (int i = 0; i < NB; i++)
        if (strcmp(a[i].pname, b[i].pname) || strcmp(a[i].pbone, b[i].pbone) || memcmp(&a[i].rel, &b[i].rel, sizeof a[i].rel)) {
            printf("      %s differs\n", k_bones[i].name);
            return 0;
        }
    return 1;
}
/* largest change of a bone's placement in the model */
static double moved(const BoneState *a, const BoneState *b)
{
    double m = 0;
    for (int i = 0; i < NB; i++) { double d = qv_diff(a[i].abs, b[i].abs); if (d > m) m = d; }
    return m;
}
/* every parent chain ends at a root */
static int no_loops(void)
{
    for (int i = 0; i < NB; i++) {
        int h = bone_handle(k_bones[i].name), k = 0;
        while (h != -1 && k++ <= NB) h = ((fn_int_int)0x141A36390ULL)(h);
        if (h != -1) return 0;
    }
    return 1;
}

/* ---- the skeleton editor around the tools ------------------------------------------------------ */
/* a stand-in skeleton editor with the editor's own bone selection at +0x3A0 (vtable 0x142680678,
   built as the skeleton editor's constructor 0x141A13740 builds it); its item source (+0x1C0 =
   editor +0x560) gives the LOD's bones: index -> bone (slot 4), bone -> index (slot 6), count (8) */
static u8 *g_skelEd;
static void *g_dlgVt[16], *g_dlg[2];
static int lod_count(void) { return *(int *)(g_lod + 0x30); }
static u8 *lod_bone(int i) { return (*(u8 ***)(g_lod + 0x28))[i]; }
MSABI static void *src_item(void *self, int i) { (void)self; return i >= 0 && i < lod_count() ? lod_bone(i) : 0; }
MSABI static int src_index(void *self, void *b) { (void)self; for (int i = 0; i < lod_count(); i++) if (lod_bone(i) == b) return i; return -1; }
MSABI static int src_count(void *self) { (void)self; return lod_count(); }
MSABI static void src_unexpected(void)
{
    printf("TRAP: a selection item source slot that is not emulated, called from %p\n", __builtin_return_address(0));
    fflush(stdout); _exit(3);
}
MSABI static void *fake_SkeletonEditor(void) { return g_skelEd; }
static u8 *selection(void) { return g_skelEd + 0x3A0; }
static void setup_skeleton_editor(void)
{
    g_skelEd = eng_alloc(0x800);
    u8 *sel = selection();
    ((fn_ptr_ptr)0x1417201A0ULL)(sel);                /* the selection's base constructor */
    *(u64 *)sel = 0x142680678ULL;                      /* the skeleton editor's bone selection */
    *(int *)(sel + 0x1A0) = 0x10;
    *(int *)(sel + 0x1B8) = 0x10;
    for (int i = 0; i < 16; i++) g_dlgVt[i] = (void *)src_unexpected;
    g_dlgVt[4] = (void *)src_item; g_dlgVt[6] = (void *)src_index; g_dlgVt[8] = (void *)src_count;
    g_dlg[0] = g_dlgVt;
    *(void **)(sel + 0x1C0) = g_dlg;
    write_jmp(0x141A1B180ULL, (void *)fake_SkeletonEditor);      /* the active skeleton editor */
    *(u8 **)TREE_GLOBAL = eng_alloc(0x100);                       /* the skeleton tree view */
}
/* the editor's own selecting (0x141A1B320) and deselecting (selection slot 14) */
static void select_bones(const char *const *names, int n)
{
    u8 *sel = selection();
    while (*(int *)(sel + 0x198) > 0)
        ((void (MSABI *)(void *, int))(*(u64 **)sel)[14])(sel, src_index(0, (*(void ***)(sel + 0x190))[0]));
    for (int i = 0; i < n; i++) ((fn_void_int)0x141A1B320ULL)(bone_handle(names[i]));
}
/* the selection as the tools get it (0x141A1AAE0), as text */
static void selected_text(char *out, size_t cap)
{
    int list = -1;
    ((int *(MSABI *)(int *))0x141A1AAE0ULL)(&list);
    int n = ((int (MSABI *)(const int *))0x1415FF960ULL)(&list);
    size_t len = 0; out[0] = 0;
    for (int i = 0; i < n; i++)
        len += snprintf(out + len, cap - len, "%s%s", i ? " " : "", bone_name(((int (MSABI *)(const int *, int))0x1415FF990ULL)(&list, i)));
    ((fn_void_int)0x1415FFAA0ULL)(list);
}

/* the dialog (0x1416B3E30): records what it was asked, answers g_answer (or Cancel) */
static struct { int calls; char title[256], text[1024], def[256], hints[64]; } g_ask;
static const char *g_answer = "";
static int g_answerOk = 1;
MSABI static int fake_AskText(const u64 *title, const u64 *text, u64 *value, int a, int b, u64 hints, int c)
{
    (void)a; (void)b; (void)c;
    g_ask.calls++;
    snprintf(g_ask.title, sizeof g_ask.title, "%s", (const char *)*title);
    snprintf(g_ask.text, sizeof g_ask.text, "%s", (const char *)*text);
    snprintf(g_ask.def, sizeof g_ask.def, "%s", (const char *)*value);
    snprintf(g_ask.hints, sizeof g_ask.hints, "%s", id_text(hints));
    printf("    dialog \"%s\": \"%s\" [%s] (hints %s) -> %s\n", g_ask.title, g_ask.text, g_ask.def, g_ask.hints,
           g_answerOk ? g_answer : "Cancel");
    if (!g_answerOk) return 0;
    ((fn_void_ptr)0x140B26690ULL)(value);                         /* the editor's CString: free, then set */
    ((u64 *(MSABI *)(u64 *, const char *))0x140B25940ULL)(value, g_answer);
    return 1;
}
static int ask(const char *answer, u64 factory, const char *const *sel, int n)
{
    select_bones(sel, n);
    memset(&g_ask, 0, sizeof g_ask);
    g_answer = answer; g_answerOk = 1;
    edlog_clear();
    return run_tool(factory);
}

/* ---- tests ------------------------------------------------------------------------------------- */
static int only_changes(int slots, int borders);
static int hooks_in_place(void);
static void test_install(void)
{
    printf("[1] install\n");
    g_dllMain(g_plugin, 1, (void *)1);
    CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots 0x1426883f0 and 0x142688510): Skeleton editor "
                  "\"Reparent\" (Shift+S) and \"Reparent in place\" (Shift+Alt+S) give the new parent to every selected bone"),
          "logged: the reparent fix");
    CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (the call at 0x1416be6f1 and the functions at 0x141695a90, 0x141695130, "
                  "0x141695290 and 0x1416bd9c0, stubs at 0x") &&
          log_has("): GUI border colours in Preferences, section \"Skins/Custom/Borders\", kept in Sam2017_EditorToolsQOLpatches.prefs\r\n"),
          "logged: the border colours");
    CHECK(g_boxes == 0, "no message box");
    CHECK(in_plugin(*(u64 *)SLOT_REPARENT) && in_plugin(*(u64 *)SLOT_IN_PLACE) && *(u64 *)SLOT_REPARENT != *(u64 *)SLOT_IN_PLACE,
          "slot 30 of both tools' vtables points to the plugin");
    CHECK(hooks_in_place(), "the colours' section registration (a call) and the four functions (their first instruction) go to the "
                            "plugin, through its stubs");
    CHECK(only_changes(1, 1), "nothing else in the program changed (%ld bytes, all in the two slots and the five places)", image_diff(0));
    int wr = -1, ro = 0;
    for (int i = 0; i < g_nprot; i++) {
        if (g_prot[i].addr == SLOT_REPARENT && g_prot[i].prot == 0x04) wr = i;
        if (wr >= 0 && i > wr && g_prot[i].addr == SLOT_REPARENT && g_prot[i].prot == 0x02) ro = 1;
    }
    CHECK(wr >= 0 && ro, "the slots' page made writable for the change and read-only again");
    CHECK(g_pinned, "the plugin pinned itself (the slots and the hooks point to it)");
}

static BoneState g_orig[NB];
static void test_skeleton(void)
{
    printf("[2] a skeleton made with the skeleton editor's own undoable functions (one undo step)\n");
    build_skeleton();
    setup_skeleton_editor();
    snapshot(g_orig);
    int ok = lod_count() == NB;
    for (int i = 0; i < NB; i++) if (strcmp(g_orig[i].pbone, k_bones[i].parent)) ok = 0;
    CHECK(ok, "%d bones in one LOD, each under the parent it was given (found by the editor's own lookup)", lod_count());
    const char *order[] = { "ArmR", "Head", "ArmL" };
    select_bones(order, 3);
    char t[256]; selected_text(t, sizeof t);
    CHECK(!strcmp(t, "ArmR Head ArmL"), "the editor's selection lists the bones in the order they were selected: \"%s\"", t);
}

static QV g_refArmL;                 /* the editor's own result for ArmL under Spine */
static void test_one_bone(void)
{
    printf("[3] one bone selected: the editor's own Reparent\n");
    const char *sel[] = { "ArmL" };
    BoneState before[NB], after[NB];
    snapshot(before);
    ask("Spine", FACTORY_REPARENT, sel, 1);
    snapshot(after);
    CHECK(g_ask.calls == 1 && !strcmp(g_ask.title, "Reparent bone") && !strcmp(g_ask.text, "Choose new parent for 'ArmL' bone") &&
          !strcmp(g_ask.def, "Chest") && !strcmp(g_ask.hints, "HintList.Bones"),
          "its dialog: \"Reparent bone\", \"Choose new parent for 'ArmL' bone\", starting with its parent Chest");
    int a = bone_index("ArmL");
    CHECK(!strcmp(after[a].pbone, "Spine") && moved(before, after) < 2e-6, "ArmL is under Spine, kept in place (%.1e)",
          moved(before, after));
    g_refArmL = after[a].rel;
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo: as before");
}

static void test_several(void)
{
    printf("[4] three bones selected (ArmL, ArmR, Head): all get the new parent\n");
    const char *sel[] = { "ArmL", "ArmR", "Head" };
    BoneState before[NB], after[NB], redone[NB];
    snapshot(before);
    *(int *)(*(u8 **)TREE_GLOBAL + 0x78) = 7;
    ask("Spine", FACTORY_REPARENT, sel, 3);
    snapshot(after);
    CHECK(g_ask.calls == 1 && !strcmp(g_ask.title, "Reparent bones") &&
          !strcmp(g_ask.text, "Choose new parent for the 3 selected bones: 'ArmL', 'ArmR' and 'Head'") &&
          !strcmp(g_ask.def, "Chest") && !strcmp(g_ask.hints, "HintList.Bones"),
          "one dialog: \"Reparent bones\", \"%s\", starting with the first bone's parent", g_ask.text);
    int okp = 1;
    for (int i = 0; i < 3; i++) {
        int k = bone_index(sel[i]);
        if (strcmp(after[k].pbone, "Spine") || strcmp(after[k].pname, "Spine")) okp = 0;
    }
    CHECK(okp, "ArmL, ArmR and Head are under Spine (parent name and parent bone)");
    double mv = moved(before, after);
    CHECK(mv < 2e-6, "kept in place: no bone moved in the model, HandL and HandR included (%.1e)", mv);
    int others = 1;
    for (int i = 0; i < NB; i++) {
        if (!strcmp(k_bones[i].name, "ArmL") || !strcmp(k_bones[i].name, "ArmR") || !strcmp(k_bones[i].name, "Head")) continue;
        if (strcmp(after[i].pname, before[i].pname) || memcmp(&after[i].rel, &before[i].rel, sizeof(QV))) others = 0;
    }
    CHECK(others, "the other bones are exactly as they were");
    double dr = qv_diff(after[bone_index("ArmL")].rel, g_refArmL);
    CHECK(dr < 1e-6, "ArmL got the placement the editor's own Reparent gives it under Spine (%.1e)", dr);
    CHECK(edlog_has("Reparent bones: 'ArmL', 'ArmR' and 'Head' are now under 'Spine' (kept in place).\n"),
          "console: \"Reparent bones: 'ArmL', 'ArmR' and 'Head' are now under 'Spine' (kept in place).\"");
    CHECK(*(int *)(*(u8 **)TREE_GLOBAL + 0x78) == 0, "the skeleton tree was told to rebuild");
    undo();
    snapshot(redone);
    CHECK(same_exactly(redone, before), "one undo step: all three back under their parents, placements exactly as before");
    redo();
    snapshot(redone);
    CHECK(same_exactly(redone, after), "redo: all three under Spine again");
    undo();
}

static void test_new_parent_selected(void)
{
    printf("[5] the new parent is one of the selected bones\n");
    const char *sel[] = { "Neck", "ArmL", "ArmR" };
    BoneState before[NB], after[NB];
    snapshot(before);
    ask("Neck", FACTORY_REPARENT, sel, 3);
    snapshot(after);
    CHECK(!strcmp(after[bone_index("ArmL")].pbone, "Neck") && !strcmp(after[bone_index("ArmR")].pbone, "Neck") &&
          !strcmp(after[bone_index("Neck")].pbone, "Chest") && moved(before, after) < 2e-6,
          "ArmL and ArmR under Neck, Neck keeps its parent Chest, nothing moved");
    CHECK(edlog_has("Reparent bones: 'ArmL' and 'ArmR' are now under 'Neck' (kept in place). Not changed: 'Neck' (it is the new parent).\n"),
          "console says Neck was left as it is");
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo");
}

static void test_loop(void)
{
    printf("[6] a selected bone above the new parent (it would make a loop)\n");
    const char *sel[] = { "Spine", "Prop" };
    BoneState before[NB], after[NB];
    snapshot(before);
    ask("Head", FACTORY_REPARENT, sel, 2);
    snapshot(after);
    CHECK(!strcmp(after[bone_index("Prop")].pbone, "Head") && !strcmp(after[bone_index("Spine")].pbone, "Pelvis") &&
          moved(before, after) < 2e-6 && no_loops(), "Prop under Head; Spine (Head hangs below it) keeps its parent; no loop");
    CHECK(edlog_has("Reparent bones: 'Prop' is now under 'Head' (kept in place). Not changed: 'Spine' (the new parent hangs below "
                    "it, so that would make a loop).\n"), "console says why Spine was left");
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo");

    const char *sel2[] = { "Spine", "Chest" };
    ask("Head", FACTORY_REPARENT, sel2, 2);
    snapshot(after);
    CHECK(same_exactly(after, before) && edlog_has("[16]Reparent bones - nothing done: 'Spine' and 'Chest' (the new parent hangs "
                                                    "below them, so that would make a loop).\n"),
          "both above the new parent: nothing done, a warning in the console");
}

static void test_no_parent(void)
{
    printf("[7] an empty name, a name no bone has\n");
    const char *sel[] = { "HandL", "HandR" };
    BoneState before[NB], after[NB];
    snapshot(before);
    ask("", FACTORY_REPARENT, sel, 2);
    snapshot(after);
    CHECK(!after[bone_index("HandL")].pbone[0] && !after[bone_index("HandR")].pbone[0] && !after[bone_index("HandL")].pname[0] &&
          moved(before, after) < 2e-6, "empty: HandL and HandR are roots, kept in place");
    CHECK(edlog_has("Reparent bones: 'HandL' and 'HandR' have no parent now (kept in place).\n"), "console says so");
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo");
    const char *sel2[] = { "LegL", "LegR" };
    ask("Tail", FACTORY_REPARENT, sel2, 2);
    snapshot(after);
    CHECK(!strcmp(after[bone_index("LegL")].pname, "Tail") && !after[bone_index("LegL")].pbone[0] &&
          !strcmp(after[bone_index("LegR")].pname, "Tail") && moved(before, after) < 2e-6,
          "\"Tail\": parent name Tail, no parent bone, kept in place (as the editor does for one bone)");
    CHECK(edlog_has("Reparent bones: 'LegL' and 'LegR' are now under 'Tail' (kept in place); no bone of their skeleton LOD is "
                    "named 'Tail', so they have that parent name but no parent bone.\n"), "console says no bone is named Tail");
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo");
}

static void test_cancel_and_none(void)
{
    printf("[8] Cancel, nothing selected\n");
    const char *sel[] = { "ArmL", "ArmR" };
    BoneState before[NB], after[NB];
    snapshot(before);
    select_bones(sel, 2);
    memset(&g_ask, 0, sizeof g_ask);
    g_answerOk = 0;
    edlog_clear();
    run_tool(FACTORY_REPARENT);
    g_answerOk = 1;
    snapshot(after);
    CHECK(g_ask.calls == 1 && same_exactly(after, before) && !edlog_has("Reparent"), "Cancel: nothing changes, nothing said");
    select_bones(sel, 0);
    memset(&g_ask, 0, sizeof g_ask);
    edlog_clear();
    run_tool(FACTORY_REPARENT);
    CHECK(g_ask.calls == 0 && edlog_has("No selected bones to change parent."), "nothing selected: the editor's own message");
}

static void test_in_place(void)
{
    printf("[9] \"Reparent in place\" (Tool.SetBoneParentInPlace, Shift+Alt+S) with three bones\n");
    const char *sel[] = { "LegL", "LegR", "Prop" };
    BoneState before[NB], after[NB];
    snapshot(before);
    ask("Chest", FACTORY_IN_PLACE, sel, 3);
    snapshot(after);
    CHECK(g_ask.calls == 1 && !strcmp(after[bone_index("LegL")].pbone, "Chest") && !strcmp(after[bone_index("LegR")].pbone, "Chest") &&
          !strcmp(after[bone_index("Prop")].pbone, "Chest") && moved(before, after) < 2e-6,
          "LegL, LegR and Prop under Chest, kept in place");
    undo();
    snapshot(after);
    CHECK(same_exactly(after, before), "undo");
    const char *one[] = { "Prop" };
    ask("Head", FACTORY_IN_PLACE, one, 1);
    CHECK(!strcmp(g_ask.title, "Reparent bone") && !strcmp(parent_bone("Prop"), "Head"), "one bone: the editor's own (\"Reparent bone\")");
    undo();
}

/* without the plugin: only the first selected bone changes */
static void run_baseline(void)
{
    printf("[*] without the plugin, three bones selected (ArmL, ArmR, Head)\n");
    start_editor_runtime();
    g_holder = ((fn_ptr)0x141805BD0ULL)();
    ((fn_void_ptr)0x141805D50ULL)(g_holder);
    write_jmp(0x1416B3E30ULL, (void *)fake_AskText);
    build_skeleton();
    setup_skeleton_editor();
    const char *sel[] = { "ArmL", "ArmR", "Head" };
    ask("Spine", FACTORY_REPARENT, sel, 3);
    CHECK(!strcmp(g_ask.text, "Choose new parent for 'ArmL' bone") && !strcmp(parent_bone("ArmL"), "Spine") &&
          !strcmp(parent_bone("ArmR"), "Chest") && !strcmp(parent_bone("Head"), "Neck"),
          "the editor asks for ArmL only, and only ArmL gets the new parent");
}

static void run_borders(void);
static void run_full(void)
{
    test_install();
    start_editor_runtime();
    g_holder = ((fn_ptr)0x141805BD0ULL)();
    ((fn_void_ptr)0x141805D50ULL)(g_holder);                 /* the document's journal, as when it is active */
    write_jmp(0x1416B3E30ULL, (void *)fake_AskText);
    test_skeleton();
    test_one_bone();
    test_several();
    test_new_parent_selected();
    test_loop();
    test_no_parent();
    test_cancel_and_none();
    test_in_place();
    run_borders();
}
/* ------------------------------------------------------------------ */
/* GUI border colours tests                                            */
/* ------------------------------------------------------------------ */

#define PREFS_INIT        0x141675DD0ULL   /* makes the list of preference modules */
#define PREF_MODULES      0x143308800ULL   /* that list */
#define FIND_PREF_SECTION 0x141675830ULL   /* section *(module or 0, IDENT name) */
#define SAVE_ALL_PREFS    0x1416763C0ULL   /* writes every module to "<folder><module>.prefs" */
#define META_SAVE         0x140B30A40ULL   /* writes a meta object to a file (faked: records the file and the object) */
#define BASE_FOLDER_SET   0x143306820ULL   /* the user data folder is known... */
#define BASE_FOLDER       0x1433069B0ULL   /* ...CString "UserData/<profile>/" */
#define GUI_COLORS_START  0x1416BE6B0ULL   /* the GUI colours service starts: registers "Skins/Custom/Colors" */
#define GUI_COLORS        0x14330C930ULL   /* the GUI colours (CGuiColorPreferences) */
#define REGISTER_COLOR    0x1416BE940ULL   /* RegisterColor(IDENT colour, IDENT group, value, version) */
#define GET_COLOR         0x1416BE880ULL   /* GetColor(IDENT colour) */
#define COLOR_POST_CHANGE 0x1416BD9C0ULL   /* CGuiColorPreferences::mdPostChange */
#define COLOR_SET_DEFAULT 0x1416BDF20ULL   /* CGuiColorPreferences: set defaults (vtable slot 2) */
#define COLOR_PREFS_VTBL  0x142567378ULL
#define POST_MESSAGE      0x141663880ULL   /* posts a GUI message (faked: records it) */
#define GUI_INTERFACES    0x1416D00F0ULL   /* the GUI's interfaces start (the class registry) */
#define GUI_REGISTER      0x141756280ULL   /* the class "Interface.GuiRegister" (the borders' registry) is registered */
#define GUI_BORDERS_START 0x1416950C0ULL   /* the borders service starts */
#define GUI_REGISTER_TYPE 0x143317480ULL   /* the classes CGuiRegister... (the meta types are not registered in this */
#define GUI_REGISTER_REF  0x143317490ULL   /* harness: stand-ins that the type checks of the code run here accept) */
#define BORDER_REGISTRY   0x14330A8D0ULL   /* its handle */
#define GET_BORDER_SIDES  0x141695A50ULL   /* lists *(IDENT border) */
#define REGISTER_BORDER   0x141695A90ULL
#define ADD_BORDER_COLOR  0x141695130ULL
#define ADD_BORDER_COLOR4 0x141695290ULL
#define SKIN_BORDERS      0x14183A070ULL   /* Border.None, Border.Thin... (AddBorderColor4 and AddBorderColor) */
#define TABBAR_BORDERS    0x1417E47F0ULL   /* the colour TabItem.BackColor, Border.TabBar */
#define TABITEM_BORDERS   0x1417E53E0ULL   /* the colours TabItem.*, Border.TabItem_Active, Border.TabItem_Inactive */
#define PANEL_BORDER_TAIL 0x14161016CULL   /* the end of the document panels' start (0x1415D0070): Borders.DocumentPanel */
#define COLORS_SECTION_CALL 0x1416BE6F1ULL /* the call that registers "Skins/Custom/Colors" */

typedef struct { u32 *data; int count, cap, grow, pad; } BSide;
typedef struct { BSide side[4]; } BSides;
typedef struct { int active, pad0; u64 name; u32 color, def; int version, pad1; } GColor;
typedef struct { u64 name; GColor *colors; int count, cap, grow, pad; } GGroup;
typedef struct { void **vtbl; GGroup *groups; int count, cap, grow, pad; } GPrefs;

static const u64 k_borderHooks[5] = { COLORS_SECTION_CALL, REGISTER_BORDER, ADD_BORDER_COLOR, ADD_BORDER_COLOR4, COLOR_POST_CHANGE };

/* 1 when every byte that differs from the loaded image is in the two slots or (with borders) the five hooked places */
static int only_changes(int slots, int borders)
{
    for (u64 i = 0; i < g_exeSize; i++) {
        if (g_exe[i] == g_pristine[i]) continue;
        u64 a = EXE_BASE + i;
        int ok = 0;
        if (slots && ((a >= SLOT_REPARENT && a < SLOT_REPARENT + 8) || (a >= SLOT_IN_PLACE && a < SLOT_IN_PLACE + 8))) ok = 1;
        for (int k = 0; borders && k < 5; k++) if (a >= k_borderHooks[k] && a < k_borderHooks[k] + 5) ok = 1;
        if (!ok) { printf("      unexpected change at %#lx\n", (unsigned long)a); return 0; }
    }
    return 1;
}
/* the five places point to the plugin's stubs (a call and four jumps), and the stubs to the plugin */
static int hooks_in_place(void)
{
    for (int k = 0; k < 5; k++) {
        u8 *p = (u8 *)k_borderHooks[k];
        if (p[0] != (k ? 0xE9 : 0xE8)) return 0;
        u8 *stub = p + 5 + *(int32_t *)(p + 1);
        if (stub[0] != 0xFF || stub[1] != 0x25 || !in_plugin(*(u64 *)(stub + 6))) return 0;
    }
    return 1;
}

/* ---- the editor's preferences and GUI, as when it starts ---------------------------------------- */
static struct { char file[256]; u8 *module; } g_saved[16];
static int g_nsaved;
MSABI static void fake_MetaSave(u64 *err, const char *file, u64 *meta)
{
    if (g_nsaved < 16) { snprintf(g_saved[g_nsaved].file, 256, "%s", file); g_saved[g_nsaved].module = (u8 *)meta[1]; g_nsaved++; }
    printf("    saved %s\n", file);
    *err = 0;
}
static char g_posted[8][64];
static int g_nposted;
MSABI static int fake_PostMessage(int a, u64 msg, int b)
{
    (void)a; (void)b;
    if (g_nposted < 8) snprintf(g_posted[g_nposted++], 64, "%s", id_text(msg));
    return 1;
}
static int posted(const char *m) { for (int i = 0; i < g_nposted; i++) if (!strcmp(g_posted[i], m)) return 1; return 0; }

static int module_count(void) { u8 *l = *(u8 **)PREF_MODULES; return l ? *(int *)(l + 8) : 0; }
static u8 *module_at(int i) { return (*(u8 ***)*(u8 **)PREF_MODULES)[i]; }
static const char *module_name(u8 *m) { return id_text(*(u64 *)(m + 8)); }
static int module_sections(u8 *m) { return *(int *)(m + 0x18); }
static u8 *module_section(u8 *m, int i) { return (*(u8 ***)(m + 0x10))[i]; }
static u8 *module_named(const char *n) { for (int i = 0; i < module_count(); i++) if (!strcmp(module_name(module_at(i)), n)) return module_at(i); return 0; }
static u8 *pref_section(const char *name) { return ((u8 *(MSABI *)(void *, u64))FIND_PREF_SECTION)(0, ident(name)); }
static GPrefs *section_object(const char *name) { u8 *s = pref_section(name); return s ? *(GPrefs **)(s + 8) : 0; }
static BSides *border(const char *name) { return ((BSides *(MSABI *)(u64))GET_BORDER_SIDES)(ident(name)); }
static GGroup *find_group(GPrefs *p, const char *name)
{
    for (int g = 0; g < p->count; g++) if (!strcmp(id_text(p->groups[g].name), name)) return &p->groups[g];
    return 0;
}
static GColor *find_color(GPrefs *p, const char *name)
{
    for (int g = 0; g < p->count; g++)
        for (int c = 0; c < p->groups[g].count; c++)
            if (!strcmp(id_text(p->groups[g].colors[c].name), name)) return &p->groups[g].colors[c];
    return 0;
}
static int total_colors(GPrefs *p) { int n = 0; for (int g = 0; g < p->count; g++) n += p->groups[g].count; return n; }
static u32 line(const char *b, int side, int i) { BSides *s = border(b); return s && i < s->side[side].count ? s->side[side].data[i] : 0xDEADBEEF; }
static int lines_are(const char *b, int side, int n, const u32 *v)
{
    BSides *s = border(b);
    if (!s || s->side[side].count != n) return 0;
    for (int i = 0; i < n; i++) if (s->side[side].data[i] != v[i]) return 0;
    return 1;
}

/* the end of the document panels' start (registers Borders.DocumentPanel), run with that function's own frame:
   push rbx, rbp, rsi, rdi; sub rsp,48h; then its code from the border on (it returns to the caller) */
static void run_panel_border(void)
{
    static u8 *thunk;
    if (!thunk) {
        thunk = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        static const u8 code[] = { 0x53, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 };
        memcpy(thunk, code, sizeof code);
        *(u64 *)(thunk + 10) = PANEL_BORDER_TAIL;
    }
    ((fn_void)thunk)();
}

static void register_editor_borders(void)
{
    ((fn_void)SKIN_BORDERS)();
    ((fn_void)TABBAR_BORDERS)();
    ((fn_void)TABITEM_BORDERS)();
    run_panel_border();
}

/* the preferences, the GUI colours service (with the plugin: its section too) and the borders service */
static void start_prefs(void)
{
    static char base[] = "UserData/Harness/";
    write_jmp(META_SAVE, (void *)fake_MetaSave);
    write_jmp(POST_MESSAGE, (void *)fake_PostMessage);
    *(u32 *)BASE_FOLDER_SET = 1;
    *(char **)BASE_FOLDER = base;
    ((fn_void)PREFS_INIT)();
}
static void start_borders_service(void)
{
    static u8 types[2][0x80];
    *(int *)(types[0] + 8) = 5;                          /* kind: class */
    *(int *)(types[1] + 8) = 5;
    *(u64 *)GUI_REGISTER_TYPE = (u64)types[0];
    *(u64 *)GUI_REGISTER_REF = (u64)types[1];
    ((fn_void)GUI_INTERFACES)();
    ((fn_void)GUI_REGISTER)();
    ((fn_void)GUI_BORDERS_START)();
}
static void start_gui(void)
{
    start_prefs();
    ((fn_void)GUI_COLORS_START)();
    start_borders_service();
}

static const u32 k_panelLT[4] = { 0xFFD4D0C8, 0xFFFFFFFF, 0xFFD4D0C8, 0xFFD4D0C8 };   /* left and top, outermost first */
static const u32 k_panelRB[4] = { 0xFF404040, 0xFF808080, 0xFFD4D0C8, 0xFFD4D0C8 };   /* right and bottom */
static const char *const k_panelNames[16] = {
    "Borders.DocumentPanel.Left.1", "Borders.DocumentPanel.Left.2", "Borders.DocumentPanel.Left.3", "Borders.DocumentPanel.Left.4",
    "Borders.DocumentPanel.Top.1", "Borders.DocumentPanel.Top.2", "Borders.DocumentPanel.Top.3", "Borders.DocumentPanel.Top.4",
    "Borders.DocumentPanel.Right.1", "Borders.DocumentPanel.Right.2", "Borders.DocumentPanel.Right.3", "Borders.DocumentPanel.Right.4",
    "Borders.DocumentPanel.Bottom.1", "Borders.DocumentPanel.Bottom.2", "Borders.DocumentPanel.Bottom.3", "Borders.DocumentPanel.Bottom.4" };
static int panel_lines_default(void)
{
    return lines_are("Borders.DocumentPanel", 0, 4, k_panelLT) && lines_are("Borders.DocumentPanel", 1, 4, k_panelLT) &&
           lines_are("Borders.DocumentPanel", 2, 4, k_panelRB) && lines_are("Borders.DocumentPanel", 3, 4, k_panelRB);
}

static GPrefs *g_bp;    /* the plugin's section object */
static void test_borders_section(void)
{
    printf("[10] the GUI starts: the preferences, the GUI colours service (its section, then the plugin's), the borders service\n");
    g_logLen = 0; g_logText[0] = 0;
    start_gui();
    GPrefs *colors = section_object("Skins/Custom/Colors");
    g_bp = section_object("Skins/Custom/Borders");
    CHECK(colors && *(GPrefs **)GUI_COLORS == colors && colors->vtbl == (void **)COLOR_PREFS_VTBL,
          "the editor's section \"Skins/Custom/Colors\" is there: its object is the GUI colours, with the editor's vtable");
    CHECK(g_bp && g_bp != colors && g_bp->count == 0, "the plugin's section \"Skins/Custom/Borders\" is there, with an object of its own, empty");
    CHECK(g_bp && in_plugin((u64)g_bp->vtbl) && g_bp->vtbl[0] == ((void **)COLOR_PREFS_VTBL)[0] &&
          g_bp->vtbl[1] == ((void **)COLOR_PREFS_VTBL)[1] && in_plugin((u64)g_bp->vtbl[2]),
          "its object is a CGuiColorPreferences made by the editor's create function, with a copy of the vtable whose "
          "\"set defaults\" is the plugin's");
    u8 *eg = module_named("EngineGUI"), *qm = module_named("Sam2017_EditorToolsQOLpatches");
    int egOk = eg && module_sections(eg) >= 1, qOk = qm && module_sections(qm) == 1 &&
               *(u64 *)module_section(qm, 0) == ident("Skins/Custom/Borders");
    for (int i = 0; eg && i < module_sections(eg); i++) if (*(u64 *)module_section(eg, i) == ident("Skins/Custom/Borders")) egOk = 0;
    CHECK(egOk && qOk, "two modules: \"EngineGUI\" (the editor's section, not the plugin's) and \"Sam2017_EditorToolsQOLpatches\" "
                       "(only \"Skins/Custom/Borders\")");
    CHECK(log_has("] Preferences section \"Skins/Custom/Borders\" added, kept in Sam2017_EditorToolsQOLpatches.prefs: no saved colours yet\r\n"),
          "logged: section added, no saved colours yet");
    CHECK(*(u32 *)BORDER_REGISTRY != 0, "the borders service is up");
}

static void test_borders_registered(void)
{
    printf("[11] the editor makes its borders (skin, tab bar, tab items, document panels): every line gets an entry, the lines keep the editor's colours\n");
    register_editor_borders();
    CHECK(panel_lines_default(), "Borders.DocumentPanel: left and top D4D0C8 FFFFFF D4D0C8 D4D0C8, right and bottom 404040 808080 D4D0C8 "
                                 "D4D0C8 (outermost first), as the editor gives them");
    GGroup *g = find_group(g_bp, "Borders.DocumentPanel");
    int ok = g && g->count == 16;
    for (int i = 0; ok && i < 16; i++) {
        const u32 v = (i < 8 ? k_panelLT : k_panelRB)[i % 4];
        GColor *c = &g->colors[i];
        if (strcmp(id_text(c->name), k_panelNames[i]) || c->color != v || c->def != v || c->version != 1 || c->active != 1) ok = 0;
    }
    CHECK(ok, "group \"Borders.DocumentPanel\": 16 colours Borders.DocumentPanel.Left.1 .. Bottom.4, each with the editor's colour as "
              "value and default, active");
    GGroup *t = find_group(g_bp, "Border.Thin");
    CHECK(t && t->count == 4 && !strcmp(id_text(t->colors[0].name), "Border.Thin.Left.1") &&
          !strcmp(id_text(t->colors[3].name), "Border.Thin.Bottom.1") && t->colors[2].def == 0xFF000000,
          "Border.Thin (one AddBorderColor4): Left.1, Top.1, Right.1, Bottom.1, black");
    GGroup *m3 = find_group(g_bp, "Border.M3D_In");
    CHECK(m3 && m3->count == 8 && !strcmp(id_text(m3->colors[4].name), "Border.M3D_In.Left.2") && m3->colors[4].def == 0xFF404040 &&
          line("Border.M3D_In", 0, 1) == 0xFF404040, "Border.M3D_In (two AddBorderColor4): 8 colours, Left.2 = 404040 as the line");
    CHECK(find_group(g_bp, "Border.TabBar") && find_color(g_bp, "Border.TabBar.Top.2") && find_group(g_bp, "Border.TabItem_Active") &&
          find_color(g_bp, "Border.TabItem_Inactive.Top.1") && !find_group(g_bp, "Border.None"),
          "Border.TabBar, Border.TabItem_Active and _Inactive have theirs; Border.None (no lines) has none");
    int lines = 0, nb = 0;
    const char *names[] = { "Border.None", "Border.Thin", "Border.Thin_Bright", "Border.Thin_Invisible", "Border.Thin_3D",
                            "Border.Splitter_LightV", "Border.S3D_Out", "Border.S3D_In", "Border.M3D_Out", "Border.M3D_In", "Border.Test",
                            "Border.Test_Thin", "Border.TabBar", "Border.TabItem_Active", "Border.TabItem_Inactive", "Borders.DocumentPanel" };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        BSides *s = border(names[i]);
        if (!s) continue;
        nb++;
        for (int k = 0; k < 4; k++) lines += s->side[k].count;
    }
    CHECK(total_colors(g_bp) == lines, "one entry per line: %d lines in %d borders, %d entries in %d groups", lines, nb, total_colors(g_bp),
          g_bp->count);
    GPrefs *colors = section_object("Skins/Custom/Colors");
    int mine = 0;
    for (int i = 0; i < colors->count; i++) if (strstr(id_text(colors->groups[i].name), "Border")) mine++;
    CHECK(!mine && find_color(colors, "TabItem.BackColor") && find_color(colors, "TabItem.TextActiveColor"),
          "the editor's colours have none of them (and the tab colours the editor registered on the way are there)");
}

static void test_borders_change(void)
{
    printf("[12] a colour changed in Preferences (CGuiColorPreferences::mdPostChange): the border's line gets it at once\n");
    GColor *c = find_color(g_bp, "Borders.DocumentPanel.Right.1"), *c2 = find_color(g_bp, "Borders.DocumentPanel.Left.2");
    c->color = 0xFF317787;
    c2->color = 0x00FFFFFF;
    g_nposted = 0;
    u64 member[2] = { 0, 0 }, object[2] = { 0, (u64)g_bp };
    int r = ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(r == 1 && posted("Message.ColorShemeChanged"), "the editor's mdPostChange ran (it posted \"Message.ColorShemeChanged\")");
    CHECK(line("Borders.DocumentPanel", 2, 0) == 0xFF317787 && line("Borders.DocumentPanel", 0, 1) == 0x00FFFFFF,
          "Borders.DocumentPanel: the outermost right line is 317787, the second left line has alpha 0 (the editor does not draw it)");
    CHECK(line("Borders.DocumentPanel", 2, 1) == 0xFF808080 && line("Borders.DocumentPanel", 0, 0) == 0xFFD4D0C8 &&
          line("Border.Thin", 0, 0) == 0xFF000000, "the other lines and borders are as they were");
    GPrefs *colors = section_object("Skins/Custom/Colors");
    GColor *tab = find_color(colors, "TabItem.BackColor");
    u32 old = tab->color;
    tab->color = 0xFF222222;
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(colors, member, object);
    CHECK(((u32 (MSABI *)(u64))GET_COLOR)(ident("TabItem.BackColor")) == 0xFF222222 && line("Borders.DocumentPanel", 2, 0) == 0xFF317787,
          "a change of the editor's colours (Skins/Custom/Colors) works as before, and the borders keep their colours");
    tab->color = old;
}

static void test_borders_default(void)
{
    printf("[13] Default (the section's \"set defaults\", through its vtable as the Default button runs it): the lines get the editor's colours again\n");
    ((void (MSABI *)(void *))g_bp->vtbl[2])(g_bp);
    CHECK(panel_lines_default(), "Borders.DocumentPanel as the editor gives it");
    CHECK(find_color(g_bp, "Borders.DocumentPanel.Right.1")->color == 0xFF404040 && find_color(g_bp, "Borders.DocumentPanel.Left.2")->color ==
          0xFFFFFFFF, "and so are its entries");
}

static void test_borders_saved(void)
{
    printf("[14] saved colours: a border made again (as at the next start, its colours read from the file) gets them at once\n");
    int before = total_colors(g_bp);
    find_color(g_bp, "Border.TabBar.Top.1")->color = 0xFF102030;
    BSides *old = border("Border.TabBar");
    ((fn_void)TABBAR_BORDERS)();
    CHECK(border("Border.TabBar") != old && line("Border.TabBar", 1, 0) == 0xFF102030 && line("Border.TabBar", 1, 1) == 0xFFD4D0C8,
          "the new Border.TabBar: Top.1 = 102030 (saved), Top.2 = D4D0C8 (the editor's)");
    CHECK(total_colors(g_bp) == before && find_color(g_bp, "Border.TabBar.Top.1")->def == 0xFFD4D0C8,
          "no new entries; the entry keeps its value and the editor's colour as default");
    u64 member[2] = { 0, 0 }, object[2] = { 0, 0 };
    find_color(g_bp, "Border.TabBar.Top.2")->color = 0xFF405060;
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(line("Border.TabBar", 1, 1) == 0xFF405060 && old->side[1].data[1] == 0xFFD4D0C8,
          "a change goes to the new lists (the replaced ones are left alone)");
}

static void test_borders_files(void)
{
    printf("[15] saving the preferences (as the editor does when it closes or the Preferences are accepted): one file per module\n");
    g_nsaved = 0;
    int r = ((int (MSABI *)(const char *))SAVE_ALL_PREFS)("Prefs");
    int eg = -1, q = -1;
    for (int i = 0; i < g_nsaved; i++) {
        if (!strcmp(g_saved[i].file, "UserData/Harness/Prefs/EngineGUI.prefs")) eg = i;
        if (!strcmp(g_saved[i].file, "UserData/Harness/Prefs/Sam2017_EditorToolsQOLpatches.prefs")) q = i;
    }
    CHECK(r && g_nsaved == module_count() && eg >= 0 && q >= 0, "%d files, among them UserData/Harness/Prefs/EngineGUI.prefs and "
                                                                "UserData/Harness/Prefs/Sam2017_EditorToolsQOLpatches.prefs", g_nsaved);
    int egOk = eg >= 0, qOk = q >= 0 && module_sections(g_saved[q].module) == 1 &&
                         *(u64 *)module_section(g_saved[q].module, 0) == ident("Skins/Custom/Borders") &&
                         *(GPrefs **)(module_section(g_saved[q].module, 0) + 8) == g_bp;
    for (int i = 0; egOk && i < module_sections(g_saved[eg].module); i++) {
        u8 *s = module_section(g_saved[eg].module, i);
        if (*(u64 *)s == ident("Skins/Custom/Borders") || *(GPrefs **)(s + 8) == g_bp) egOk = 0;
    }
    CHECK(qOk && egOk, "Sam2017_EditorToolsQOLpatches.prefs has the section \"Skins/Custom/Borders\" (its object); "
                       "EngineGUI.prefs has nothing of the plugin");
}

static void run_borders(void)
{
    test_borders_section();
    test_borders_registered();
    test_borders_change();
    test_borders_default();
    test_borders_saved();
    test_borders_files();
}

/* without the plugin: the editor's borders, no "Skins/Custom/Borders" */
static void run_borders_baseline(void)
{
    printf("[*] without the plugin: the GUI starts, the editor makes its borders\n");
    start_gui();
    register_editor_borders();
    CHECK(section_object("Skins/Custom/Colors") && !pref_section("Skins/Custom/Borders") && !module_named("Sam2017_EditorToolsQOLpatches"),
          "the editor's section only");
    CHECK(panel_lines_default(), "Borders.DocumentPanel as the editor gives it");
}

/* borders made before the plugin's section exists: the section takes them in when it is set */
static void run_borders_order(void)
{
    printf("[*] borders made before the GUI colours service starts (the plugin's section takes them in when it is set)\n");
    g_dllMain(g_plugin, 1, (void *)1);
    start_editor_runtime();
    start_prefs();
    start_borders_service();
    ((fn_void)SKIN_BORDERS)();
    CHECK(line("Border.S3D_Out", 0, 0) == 0xFFEAEAE4 && line("Border.S3D_Out", 2, 0) == 0xFF404040, "Border.S3D_Out as the editor gives it");
    g_logLen = 0; g_logText[0] = 0;
    ((fn_void)GUI_COLORS_START)();
    g_bp = section_object("Skins/Custom/Borders");
    GGroup *g = find_group(g_bp, "Border.S3D_Out");
    const char *skin[] = { "Border.None", "Border.Thin", "Border.Thin_Bright", "Border.Thin_Invisible", "Border.Thin_3D",
                           "Border.Splitter_LightV", "Border.S3D_Out", "Border.S3D_In", "Border.M3D_Out", "Border.M3D_In",
                           "Border.Test", "Border.Test_Thin" };
    int lines = 0;
    for (size_t i = 0; i < sizeof skin / sizeof *skin; i++) for (int k = 0; k < 4; k++) lines += border(skin[i])->side[k].count;
    CHECK(g && g->count == 4 && g->colors[0].def == 0xFFEAEAE4 && g->colors[2].color == 0xFF404040 && total_colors(g_bp) == lines,
          "its section has their entries (%d for %d lines, Border.S3D_Out's among them) with the editor's colours", total_colors(g_bp), lines);
    CHECK(log_has("] Preferences section \"Skins/Custom/Borders\" added, kept in Sam2017_EditorToolsQOLpatches.prefs: no saved colours yet"),
          "logged");
    find_color(g_bp, "Border.S3D_Out.Right.1")->color = 0xFF000080;
    u64 member[2] = { 0, 0 }, object[2] = { 0, 0 };
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(line("Border.S3D_Out", 2, 0) == 0xFF000080 && line("Border.S3D_Out", 0, 0) == 0xFFEAEAE4, "a change goes to the border");
    register_editor_borders();
    CHECK(panel_lines_default() && find_group(g_bp, "Borders.DocumentPanel")->count == 16, "the borders made later get theirs as well");
}
/* ------------------------------------------------------------------ */

static void restore_bytes(u64 at, const u8 *orig, int n) { memcpy((void *)at, orig, n); }

int main(int argc, char **argv)
{
    const char *exePath = argc > 1 ? argv[1] : "Sam2017_SeriousEditor.exe";
    const char *pluginPath = argc > 2 ? argv[2] : "Sam2017_EditorToolsQOLpatches.asi";
    const char *mode = argc > 3 ? argv[3] : "full";
    setvbuf(stdout, 0, _IONBF, 0);

    struct sigaction sa = { 0 };
    sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);

    load_editor(exePath);
    map_pristine();
    setup_teb();
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\Sam2017_SeriousEditor.exe", g_exePathW, 512);
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\plugins\\Sam2017_EditorToolsQOLpatches.asi", g_selfPathW, 512);
    if (strcmp(mode, "baseline")) g_plugin = load_plugin(pluginPath, &g_pluginSize);
    printf("editor mapped at %p, plugin at %p\n", (void *)g_exe, (void *)g_plugin);

    if (!strcmp(mode, "full")) {
        run_full();
    } else if (!strcmp(mode, "baseline")) {
        run_baseline();
        run_borders_baseline();
    } else if (!strcmp(mode, "order")) {
        run_borders_order();
    } else if (!strcmp(mode, "late")) {
        printf("[*] loaded after the program started: the reparent fix still works (the slots are read when a tool starts), "
               "the border colours come too late\n");
        *(u64 *)GUI_COLORS = 0x1234567890ULL;               /* the GUI colours service has started */
        g_dllMain(g_plugin, 1, 0);
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots 0x1426883f0 and 0x142688510)"), "the reparent fix applied");
        CHECK(log_has("] NOT APPLIED (GUI border colours): It was loaded after the editor had set up its GUI colours and borders, "
                      "too late for them."), "the border colours: not applied, and why");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "\n\nGUI border colours: It was loaded after") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "one message box says so");
        *(u64 *)GUI_COLORS = 0;
        CHECK(only_changes(1, 0) && in_plugin(*(u64 *)SLOT_REPARENT), "only the two slots changed");
    } else if (!strcmp(mode, "twice")) {
        printf("[*] two copies of the plugin\n");
        g_dllMain(g_plugin, 1, (void *)1);
        u64 s1 = *(u64 *)SLOT_REPARENT, s2 = *(u64 *)SLOT_IN_PLACE;
        u8 h[5][5];
        for (int k = 0; k < 5; k++) memcpy(h[k], (void *)k_borderHooks[k], 5);
        u32 sz2; u8 *second = load_plugin(pluginPath, &sz2);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "second copy skips (environment variable)");
        int same = 1;
        for (int k = 0; k < 5; k++) if (memcmp(h[k], (void *)k_borderHooks[k], 5)) same = 0;
        CHECK(*(u64 *)SLOT_REPARENT == s1 && *(u64 *)SLOT_IN_PLACE == s2 && same && g_boxes == 0,
              "the first copy's slots and hooks kept, no message box");
        printf("[*] ... and without the environment variable (another process environment): it sees its stubs\n");
        env_set("SAM2017_EditorToolsQOLpatches", 0);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): Another copy of this plugin already changed the program for them."),
              "the border colours: another copy's stubs recognised");
        same = 1;
        for (int k = 0; k < 5; k++) if (memcmp(h[k], (void *)k_borderHooks[k], 5)) same = 0;
        CHECK(same, "the hooks are left as the first copy made them");
    } else if (!strcmp(mode, "conflict")) {
        printf("[*] another mod already replaced the Reparent tool's slot\n");
        *(u64 *)SLOT_REPARENT = 0x140001000ULL;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (Skeleton editor, Reparent with several bones selected): The program data it changes was already "
                      "changed by something else (at 0x1426883f0)"), "conflict reported with its address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (the call at"), "the border colours applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        *(u64 *)SLOT_REPARENT = ORIG_REPARENT;
        CHECK(only_changes(0, 1) && hooks_in_place(), "only the border colours' five places changed");
    } else if (!strcmp(mode, "conflictb")) {
        printf("[*] another mod already changed one of the places the border colours change (AddBorderColor)\n");
        u8 orig[5];
        memcpy(orig, (void *)ADD_BORDER_COLOR, 5);
        *(u8 *)ADD_BORDER_COLOR = 0xE9;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): The program code it changes was already changed by something else (at "
                      "0x141695130)"), "conflict reported with its address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1, "user told with a message box");
        restore_bytes(ADD_BORDER_COLOR, orig, 5);
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else if (!strcmp(mode, "relied")) {
        printf("[*] code the reparent fix relies on was changed (the editor's Reparent)\n");
        *(u8 *)0x141A2EE70ULL ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (Skeleton editor, Reparent with several bones selected): This version of the editor is not "
                      "compatible with it: the program code it relies on is different (the editor's Reparent") &&
              log_has(": the function at 0x141a2ed70, hash "), "reported, with the function's address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (the call at"), "the border colours applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        *(u8 *)0x141A2EE70ULL ^= 1;
        CHECK(only_changes(0, 1) && hooks_in_place(), "only the border colours' five places changed");
    } else if (!strcmp(mode, "reliedb")) {
        printf("[*] code the border colours rely on was changed (the border drawing)\n");
        *(u8 *)0x141695460ULL ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): This version of the editor is not compatible with it: the program code "
                      "it relies on is different (border drawing (reads the colour lists))") &&
              log_has(": the function at 0x141695440, hash "), "reported, with the function's address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible"), "user told with a message box");
        *(u8 *)0x141695460ULL ^= 1;
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else if (!strcmp(mode, "game")) {
        printf("[*] loaded by the game, Sam2017_Unrestricted.exe\n");
        utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\Sam2017_Unrestricted.exe", g_exePathW, 512);
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("nothing to do: Sam2017_Unrestricted.exe is the game, these changes are for the editor"),
              "logs 'nothing to do' for the game");
        CHECK(g_boxes == 0 && g_nprot == 0, "no message box, nothing changed");
    } else if (!strcmp(mode, "wrongbuild")) {
        /* a build it was not made from (another date and checksum) with the same code: it finds what it uses */
        printf("[*] another build of Sam2017_SeriousEditor.exe with the same code\n");
        u32 ts0 = *(u32 *)(g_exe + pe_nt(g_exe) + 8), ck0 = *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64);
        *(u32 *)(g_exe + pe_nt(g_exe) + 8) = 0x5D000000;
        *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64) ^= 0x10101;
        g_dllMain(g_plugin, 1, (void *)1);
        *(u32 *)(g_exe + pe_nt(g_exe) + 8) = ts0;                 /* (for the comparison with the original below) */
        *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64) = ck0;
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots 0x1426883f0 and 0x142688510)") &&
              log_has("] applied to Sam2017_SeriousEditor.exe (the call at 0x1416be6f1 and the functions at "),
              "both changes applied, at the same places");
        CHECK(g_boxes == 0, "no message box");
        CHECK(only_changes(1, 1) && hooks_in_place() && in_plugin(*(u64 *)SLOT_REPARENT), "the slots and the five places changed");
    } else if (!strcmp(mode, "noplace")) {
        /* the editor's code changed where the border colours look for a place (their string "Skins/Custom/Colors"):
           they are not applied, the reparent fix is */
        printf("[*] the string of the GUI colours' section is different\n");
        u8 *str = (u8 *)memmem(g_exe + 0x2000000, 0x1000000, "Skins/Custom/Colors", 20);
        CHECK(str != 0, "the string found in the editor (%p)", str);
        if (str) str[6] = 'k';
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): This version of the editor is not compatible with it: a place it uses "
                      "was not found (str_SkinsCustomColors)"), "the border colours: not applied, the place named");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        if (str) str[6] = 'C';
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else {
        printf("unknown mode %s\n", mode);
        return 2;
    }
    if (g_logLen) printf("  plugin log:\n%s", g_logText);
    printf("%s: %d failure(s)\n", mode, g_failures);
    return g_failures ? 1 : 0;
}

/*
 * Sam2017_SS4Vehicles: Windows declarations, text, log file, message box, memory and code patching helpers.
 * Same conventions as the other Sam2017 plugins (log "<exe name>.asi.log" next to the program, one message box
 * when the plugin cannot apply itself). Built freestanding: no C runtime.
 */

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef signed int         s32;
typedef long long          s64;
typedef __WCHAR_TYPE__     wchar_t;
typedef u64                size_t;
typedef int                BOOL;
typedef unsigned long      DWORD;
typedef void              *HANDLE;
typedef void              *HMODULE;

#define WINAPI
#define DLLIMPORT __declspec(dllimport)

typedef struct {
    void  *BaseAddress;
    void  *AllocationBase;
    DWORD  AllocationProtect;
    u16    PartitionId;
    u16    pad0;
    size_t RegionSize;
    DWORD  State;
    DWORD  Protect;
    DWORD  Type;
    DWORD  pad1;
} MEMORY_BASIC_INFORMATION;

DLLIMPORT BOOL    WINAPI DisableThreadLibraryCalls(HMODULE);
DLLIMPORT HMODULE WINAPI GetModuleHandleW(const wchar_t *);
DLLIMPORT BOOL    WINAPI GetModuleHandleExW(DWORD, const wchar_t *, HMODULE *);
DLLIMPORT DWORD   WINAPI GetModuleFileNameW(HMODULE, wchar_t *, DWORD);
DLLIMPORT DWORD   WINAPI GetEnvironmentVariableW(const wchar_t *, wchar_t *, DWORD);
DLLIMPORT BOOL    WINAPI SetEnvironmentVariableW(const wchar_t *, const wchar_t *);
DLLIMPORT void   *WINAPI VirtualAlloc(void *, size_t, DWORD, DWORD);
DLLIMPORT BOOL    WINAPI VirtualFree(void *, size_t, DWORD);
DLLIMPORT BOOL    WINAPI VirtualProtect(void *, size_t, DWORD, DWORD *);
DLLIMPORT size_t  WINAPI VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, size_t);
DLLIMPORT BOOL    WINAPI FlushInstructionCache(HANDLE, const void *, size_t);
DLLIMPORT HANDLE  WINAPI GetCurrentProcess(void);
DLLIMPORT DWORD   WINAPI GetLastError(void);
DLLIMPORT HANDLE  WINAPI CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DLLIMPORT BOOL    WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DLLIMPORT BOOL    WINAPI CloseHandle(HANDLE);
DLLIMPORT void    WINAPI OutputDebugStringW(const wchar_t *);
DLLIMPORT HMODULE WINAPI LoadLibraryW(const wchar_t *);
DLLIMPORT void   *WINAPI GetProcAddress(HMODULE, const char *);

#define DLL_PROCESS_ATTACH        1
#define MEM_COMMIT                0x1000
#define MEM_RESERVE               0x2000
#define MEM_RELEASE               0x8000
#define MEM_FREE                  0x10000
#define PAGE_READONLY             0x02
#define PAGE_READWRITE            0x04
#define PAGE_WRITECOPY            0x08
#define PAGE_EXECUTE_READ         0x20
#define PAGE_EXECUTE_READWRITE    0x40
#define PAGE_EXECUTE_WRITECOPY    0x80
#define PAGE_GUARD                0x100
#define FILE_APPEND_DATA          0x0004
#define FILE_SHARE_READ_WRITE     0x0003
#define OPEN_ALWAYS               4
#define FILE_ATTRIBUTE_NORMAL     0x80
#define INVALID_HANDLE            ((HANDLE)(s64)-1)
#define MB_ICONWARNING            0x00000030
#define MB_SETFOREGROUND          0x00010000
#define MB_TOPMOST                0x00040000
#define GET_MODULE_HANDLE_EX_FLAG_PIN          0x1
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 0x4

/* what the compiler expects of a C runtime: _fltused (floating point is used) and the functions it may emit calls to */
int _fltused = 0x9875;

void *memset(void *dst, int c, size_t n)
{
    u8 *d = (u8 *)dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

static int StrEqA(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static wchar_t LowerW(wchar_t c) { return (c >= L'A' && c <= L'Z') ? (wchar_t)(c + 32) : c; }

static int StrEqNoCaseW(const wchar_t *a, const wchar_t *b)
{
    while (*a && LowerW(*a) == LowerW(*b)) { a++; b++; }
    return LowerW(*a) == LowerW(*b);
}

static const wchar_t *FileNamePart(const wchar_t *path)
{
    const wchar_t *name = path;
    for (; *path; path++) if (*path == L'\\' || *path == L'/') name = path + 1;
    return name;
}

static u64 Fnv1a64(const u8 *p, size_t n)
{
    u64 h = 0xcbf29ce484222325ULL;
    while (n--) { h ^= *p++; h *= 0x100000001b3ULL; }
    return h;
}

/* a line of text (UTF-16) */
#define TEXT_MAX 2048
typedef struct { wchar_t buf[TEXT_MAX]; unsigned len; } Text;
static void TReset(Text *t) { t->len = 0; t->buf[0] = 0; }
static void TW(Text *t, const wchar_t *s) { while (*s && t->len + 1 < TEXT_MAX) t->buf[t->len++] = *s++; t->buf[t->len] = 0; }
static void TA(Text *t, const char *s)       /* (names: ASCII) */
{
    while (s && *s && t->len + 1 < TEXT_MAX) t->buf[t->len++] = (wchar_t)(unsigned char)*s++;
    t->buf[t->len] = 0;
}
static void THex(Text *t, u64 v)
{
    wchar_t tmp[20];
    int n = 0;
    do { tmp[n++] = L"0123456789abcdef"[v & 15]; v >>= 4; } while (v);
    TW(t, L"0x");
    while (n) { wchar_t c[2] = { tmp[--n], 0 }; TW(t, c); }
}
static void TDec(Text *t, u64 v)
{
    wchar_t tmp[24];
    int n = 0;
    do { tmp[n++] = (wchar_t)(L'0' + v % 10); v /= 10; } while (v);
    while (n) { wchar_t c[2] = { tmp[--n], 0 }; TW(t, c); }
}

static HMODULE  g_self;
static u8      *g_exe;                    /* image base of the program */
static wchar_t  g_exePath[1100];
static wchar_t  g_selfPath[1100];
static wchar_t  g_logPath[1100];
static const wchar_t *g_exeFile;          /* file name parts */
static const wchar_t *g_selfFile;
static Text     g_line;                   /* one log line / message */
static Text     g_box;                    /* message box text */
static char     g_utf8[TEXT_MAX * 3 + 8];

static void BuildLogPath(void)
{
    /* <exe dir>\<exe name without extension>.asi.log, shared with the loader */
    unsigned i = 0, dot = 0, nameStart = 0;
    for (; g_exePath[i] && i < 1000; i++) {
        g_logPath[i] = g_exePath[i];
        if (g_exePath[i] == L'\\' || g_exePath[i] == L'/') { nameStart = i + 1; dot = 0; }
        else if (g_exePath[i] == L'.') dot = i;
    }
    if (dot <= nameStart) dot = i;
    g_logPath[dot] = 0;
    {
        const wchar_t *ext = L".asi.log";
        unsigned j = 0;
        while (ext[j]) { g_logPath[dot + j] = ext[j]; j++; }
        g_logPath[dot + j] = 0;
    }
}

static unsigned ToUtf8(const wchar_t *s, char *out, unsigned cap)
{
    unsigned n = 0;
    while (*s && n + 4 < cap) {
        u32 c = (u16)*s++;
        if (c >= 0xD800 && c <= 0xDBFF && *s >= 0xDC00 && *s <= 0xDFFF)
            c = 0x10000 + ((c - 0xD800) << 10) + ((u16)*s++ - 0xDC00);
        if (c < 0x80) out[n++] = (char)c;
        else if (c < 0x800) { out[n++] = (char)(0xC0 | (c >> 6)); out[n++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) {
            out[n++] = (char)(0xE0 | (c >> 12)); out[n++] = (char)(0x80 | ((c >> 6) & 63));
            out[n++] = (char)(0x80 | (c & 63));
        } else {
            out[n++] = (char)(0xF0 | (c >> 18)); out[n++] = (char)(0x80 | ((c >> 12) & 63));
            out[n++] = (char)(0x80 | ((c >> 6) & 63)); out[n++] = (char)(0x80 | (c & 63));
        }
    }
    out[n] = 0;
    return n;
}

/* Writes "[<plugin file>] <text>\r\n" to the log and to the debugger. */
static void LogText(const wchar_t *text)
{
    static Text line;
    HANDLE h;
    DWORD written;
    unsigned n;

    TReset(&line);
    TW(&line, L"[");
    TW(&line, g_selfFile);
    TW(&line, L"] ");
    TW(&line, text);
    TW(&line, L"\r\n");
    OutputDebugStringW(line.buf);

    if (!g_logPath[0]) return;
    n = ToUtf8(line.buf, g_utf8, sizeof(g_utf8));
    h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ_WRITE, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE) return;
    WriteFile(h, g_utf8, n, &written, 0);
    CloseHandle(h);
}

static void ShowBox(const wchar_t *text)
{
    typedef int (WINAPI *PFN_MessageBoxW)(HANDLE, const wchar_t *, const wchar_t *, u32);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    PFN_MessageBoxW mb;
    if (!user32) user32 = LoadLibraryW(L"user32.dll");
    if (!user32) return;
    mb = (PFN_MessageBoxW)GetProcAddress(user32, "MessageBoxW");
    if (mb) mb(0, text, L"Sam2017 mods", MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST);
}

/* Logs "NOT APPLIED: <reason>" and tells the user. */
static void NotApplied(const wchar_t *reason)
{
    TReset(&g_line);
    TW(&g_line, L"NOT APPLIED: ");
    TW(&g_line, reason);
    LogText(g_line.buf);

    TReset(&g_box);
    TW(&g_box, g_selfFile);
    TW(&g_box, L" was not applied to ");
    TW(&g_box, g_exeFile);
    TW(&g_box, L".\n\n");
    TW(&g_box, reason);
    TW(&g_box, L"\n\nThe program continues without this mod. Details are in the file ");
    TW(&g_box, FileNamePart(g_logPath));
    TW(&g_box, L" next to the program.");
    ShowBox(g_box.buf);
}

#define PROT_READABLE (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | \
                       PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)

/* every byte of [p, p + n) committed and readable */
static int IsReadable(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mbi;
    const u8 *a = (const u8 *)p, *end = a + n;
    while (a < end) {
        if (!VirtualQuery(a, &mbi, sizeof(mbi))) return 0;
        if (mbi.State != MEM_COMMIT) return 0;
        if (!(mbi.Protect & PROT_READABLE) || (mbi.Protect & PAGE_GUARD)) return 0;
        a = (const u8 *)mbi.BaseAddress + mbi.RegionSize;
    }
    return 1;
}

/* Target of the "call rel32" / "jmp rel32" at site. */
static u8 *Rel32Target(const u8 *site)
{
    s64 rel = (s64)(int)((u32)site[1] | ((u32)site[2] << 8) | ((u32)site[3] << 16) | ((u32)site[4] << 24));
    return (u8 *)site + 5 + rel;
}

/* Reserves a 64 KB block within +-2 GB of the patched call, below the exe image first (the other Sam2017 mods
   use fixed blocks right after the image). */
static u8 *AllocNear(u64 next)
{
    const u64 gran = 0x10000, room = 0x7FFF0000ULL;
    u64 lo = next > room ? next - room : 0, hi = next + room, a;
    MEMORY_BASIC_INFORMATION mbi;

    lo = (lo + gran - 1) & ~(gran - 1);
    /* 1) downwards from just below the image */
    a = (((u64)g_exe) & ~(gran - 1)) - gran;
    while (a >= lo && a + gran <= hi) {
        if (!VirtualQuery((void *)a, &mbi, sizeof(mbi))) break;
        if (mbi.State == MEM_FREE) {
            if ((u64)mbi.BaseAddress + mbi.RegionSize >= a + gran) {
                void *p = VirtualAlloc((void *)a, gran, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
                if (p) return (u8 *)p;
            }
            if (a < lo + gran) break;
            a -= gran;
        } else {
            u64 below = (u64)mbi.AllocationBase & ~(gran - 1);
            if (below < lo + gran) break;
            a = below - gran;
        }
    }
    return 0;
}

static int WriteCode(u8 *at, const u8 *bytes, size_t n, DWORD *err)
{
    DWORD old, tmp;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) { *err = GetLastError(); return 0; }
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}

static void WriteJumpStub(u8 *at, void *target)
{
    /* jmp qword ptr [rip+0] ; dq target */
    at[0] = 0xFF; at[1] = 0x25; at[2] = 0; at[3] = 0; at[4] = 0; at[5] = 0;
    *(u64 *)(at + 6) = (u64)target;
}

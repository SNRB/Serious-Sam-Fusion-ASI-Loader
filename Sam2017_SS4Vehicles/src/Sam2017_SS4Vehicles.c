/*
 * Sam2017_SS4Vehicles.asi - Serious Sam 4's wheeled vehicles and two-wheelers in Serious Sam Fusion 2017 (editor and
 * game).
 *
 * Fusion has SS4's vehicle entity already (CVehicleEntity, with its CVehicleParams, a character puppet that
 * spawners, scripts and the AI handle like any other), and its framework of components: the vehicle creates the
 * parts its params list (CVehiclePartProperties), a propulsion (CVehiclePropulsionParams), a steering
 * (CVehicleSteeringParams) and behaviors (CVehicleBehaviorParams), and calls them while it lives. But Fusion has
 * none of SS4's components (its only one is the tank's turret behavior). This plugin adds them, as new classes
 * under SS4's names, written anew for Fusion's base classes and physics:
 *
 *   CWheeledVehicleBehaviorParams   the driver (a player's keys or the puppet's desired movement: AI, scripts),
 *                                   the physics binding, submerging, the wrapped behavior (e.g. a tank turret)
 *   CWheeledVehicleSkeletonAdjusterScheme   steering wheel and speedometer needle
 *   CGroundPropulsionParams         engine, transmission, throttle, brakes, handbrake, engine braking, turbo
 *   CSimpleTransmissionParams, CManualTransmissionParams (+ CTransmissionGear)
 *   CGroundSteeringParams           steering angle per speed, steering speed, Ackermann geometry
 *   CICEngineParams / CICEngineProperties   torque graph, idle and max speed, inertia, braking torque
 *   CVehicleWheelParams / CVehicleWheelProperties   radius, width, brakes / bones, driving
 *   CTelescopicSuspensionParams / CTelescopicSuspensionProperties   stiffness, damping, lengths, hard point
 *   CTwoWheeledVehicleBehaviorParams   a two-wheeler's balance (falling over without it), fly balancing, a bike its
 *                                   rider left at speed steering to one side
 *   CTwoWheelVehicleSteeringParams  the front wheel's steering (SS4's acceleration-limited one) and the lean
 *   and their runtime classes (CWheeledVehicleBehavior, CTwoWheeledVehicleBehavior, CGroundPropulsion,
 *   CGroundSteering, CTwoWheelVehicleSteering, CICEngine, CVehicleWheel, CTelescopicSuspension, CSimpleTransmission,
 *   CManualTransmission).
 *
 * The wheels drive Fusion's own physics: the CRaycastVehicleJoint of the vehicle's mechanism (SS4's "Raycast"
 * model), or CWheelJoints of wheel bodies ("Solver"); they look right with Fusion's CWheelAdjuster and
 * CWheeledVehicleSkeletonAdjuster motion handlers. A raycast joint of 2 wheels balances its vehicle by itself
 * (jo_fDesiredLeaningAngle, jo_fLeaningVelocity): the two-wheelers steer that.
 *
 * What it changes in the program: one call. The game module's registration calls the initializer of the vehicle
 * engine table; that call goes to this plugin, which calls the initializer and then registers its own table of
 * declarations. And in the editor, the flags of one member the program declared (CVehiclePartProperties::
 * vpp_pvppPartParams, 0x8 -> 0xb, those of the vehicle's propulsion and steering params) so that the editor can make
 * new part params in place. Nothing else of the program's vehicle entity or other classes is changed.
 *
 * Builds: it was made from Sam2017_SeriousEditor.exe and Sam2017_Unrestricted.exe of 7 June 2019, of 19 November 2026
 * and of 27 November 2026, and does not know builds: it finds what it uses in the program it is loaded into (Resolve,
 * with places.h made by tools/gen_sigs.py from those six; tools/gen_expect.py holds their analysis): each place by a
 * pattern of the code around it, through the program's type descriptions, or read from a place found before; the
 * offsets of the members it reads and writes and the sizes of classes from the type descriptions, by name. Every
 * function it calls or relies on must be the same code as in one of those builds (the hash of the whole function,
 * with the addresses that differ between builds left out), and the program's classes its own derive from must be as
 * its classes expect them (sizes, members, types); otherwise nothing is changed and a message box says that this
 * version of the program is not compatible with it. Built freestanding with clang and lld (build.sh).
 */

#include "ss4v_platform.h"
#include "ss4v_engine.h"
#include "ss4v_classes.h"
#include "ss4v_decl.h"

#define MOD_NAME_A        "Sam2017_SS4Vehicles"
#define APPLIED_ENV_VAR   L"SAM2017_SS4Vehicles"
#define STUB_MAGIC        0x56345353u            /* "SS4V" */
#define STUB_VERSION      1
#define STUB_HOOK         0x40                   /* the jump to Hook_Declarations in the stub block */


static u8 *g_stub;                               /* 64 KB block near the program code */
static void (*g_origInit)(void);                 /* the initializer the redirected call called */
static volatile int g_registered;

/* ------------------------------------------------------------------------- */
/* the hook                                                                  */
/* ------------------------------------------------------------------------- */

static void LogRegistered(void)
{
    u32 nAbstract = 0;
    for (int c = 0; c < NUM_CLASSES; c++) nAbstract += g_cls[c].abstract != 0;
    TReset(&g_line);
    TW(&g_line, L"declared ");
    TDec(&g_line, NUM_CLASSES);
    TW(&g_line, L" classes (");
    TDec(&g_line, NUM_CLASSES - nAbstract);
    TW(&g_line, L" concrete), the enumeration " T_ENUM_PHYSICS_MODEL_W L" and ");
    TDec(&g_line, NUM_COMPOUND);
    TW(&g_line, L" compound types; table of ");
    TDec(&g_line, g_declLen);
    TW(&g_line, L" qwords at ");
    THex(&g_line, (u64)g_declTable);
    LogText(g_line.buf);
}

/* The program declares the part params of a vehicle part (CVehiclePartProperties::vpp_pvppPartParams) for files
   only: flags 0x8, so the editor offers Browse but not New. Its vehicle's propulsion and steering params have 0xb
   (also New, and Save to a file): the part params get those too, once the program has declared the class (its
   table is registered before the engine table). The program keeps a class's members in an array (count at +0x80 of
   its type, the array at +0x88) of 0x68 bytes each: code name at +0x20, flags at +0x3c (gen_expect.py checks this in
   each build's member parser). */
#define TYPE_MEMBER_COUNT 0x80
#define TYPE_MEMBERS      0x88
#define MEMBER_BYTES      0x68
#define MEMBER_CODE       0x20
#define MEMBER_FLAGS      0x3c
static void AllowNewPartParams(void)
{
    u8 *t = (u8 *)TypeOf(B->rvaTS_VehiclePartProperties), *m;
    s32 n;
    if (!g_isEditor) return;                                           /* the editor's: the game has no use for it */
    if (!t || !IsReadable(t, 0x90)) return;
    n = *(s32 *)(t + TYPE_MEMBER_COUNT);
    m = *(u8 **)(t + TYPE_MEMBERS);
    for (s32 i = 0; i < n && m && i < 8; i++, m += MEMBER_BYTES) {
        const char *code = *(const char **)(m + MEMBER_CODE);
        u32 *flags = (u32 *)(m + MEMBER_FLAGS);
        if (!code || !StrEqA(code, "vpp_pvppPartParams")) continue;
        if ((*flags & 0xb) == 0x8) {
            *flags |= 0x3;
            LogText(L"the part params of vehicle parts can be made with New in the editor (CVehiclePartProperties::"
                    L"vpp_pvppPartParams: the flags of the vehicle's propulsion and steering params, 0xb)");
        }
        return;
    }
}

/* Replaces the game module's call of the vehicle engine table's initializer. */
static void Hook_Declarations(void)
{
    g_origInit();                               /* what the program did */
    if (!g_registered) {
        g_registered = 1;
        CALL(PFN_RegisterDeclarations, RegisterDeclarations)(g_declTable);
        LogRegistered();
        AllowNewPartParams();
    }
}

/* ------------------------------------------------------------------------- */
/* installing                                                                */
/* ------------------------------------------------------------------------- */

static int ProgramHasStarted(void)
{
    wchar_t v[8];
    if (GetEnvironmentVariableW(L"SAM2017_ASI_WINDOW", v, 8)) return 0;     /* msimg32.dll loader */
    /* any other loader: before the C runtime starts the /GS cookie still has its default */
    return *(volatile u64 *)(g_exe + g_build->rvaSECURITY_COOKIE) != 0x2B992DDFA232ULL;   /* (the /GS default) */
}

static int IsOurStub(const u8 *p)
{
    const u8 *block = (const u8 *)((u64)p & ~0xFFFFULL);
    return IsReadable(block, 0x40) && *(const u32 *)block == STUB_MAGIC && StrEqA((const char *)block + 8, MOD_NAME_A);
}

static void Incompatible(const wchar_t *what, const char *name, const char *name2)
{
    static Text reason;
    TReset(&reason);
    TW(&reason, L"This version of the program is not compatible with it: ");
    TW(&reason, what);
    if (name) {
        TW(&reason, L" (");
        TA(&reason, name);
        if (name2) { TW(&reason, L"::"); TA(&reason, name2); }
        TW(&reason, L")");
    }
    TW(&reason, L". The program may have been updated; the plugin needs an update for it.");
    NotApplied(reason.buf);
}

/* the class named so in the program's type descriptions, and its member named so (in it or a base class) */
static const MetaQ *FindMember(const char *cls, const char *member, const MetaQ **owner)
{
    const MetaQ *c = meta_class(cls);
    int depth = 0;
    while (c && depth++ < 16) {
        const MetaQ *m = meta_member(c, member);
        if (m) { if (owner) *owner = c; return m; }
        {
            const char *base = meta_base_name(c);
            c = base ? meta_class(base) : 0;
        }
    }
    return 0;
}

/* Finds what it uses in the running program (the set of places of the editor or the game, places.h; the members
   and classes in its type descriptions) and fills g_rt. 0 after the message. */
static int Resolve(int program)
{
    const ProgramPlaces *pp = program == SIG_PROGRAM_EDITOR ? &g_edPlaces : &g_gmPlaces;
    static unsigned long long val[MAX_PLACES];
    unsigned int *field[NUM_FIELDS] = FIELD_PTRS(&g_rt);
    unsigned int *offs[NUM_META_OFFSETS] = META_OFFSET_PTRS(&g_rt);
    unsigned int *sizes[NUM_META_SIZES] = META_SIZE_PTRS(&g_rt);
    const char *bad = 0;
    unsigned int many = 0, i;
    const u8 *nt = g_exe + *(const u32 *)(g_exe + 0x3C);

    g_isEditor = program == SIG_PROGRAM_EDITOR;
    if (!sig_image_init(g_exe)) { NotApplied(L"Its code could not be read."); return 0; }
    if (!sig_find_places(pp->set, val, &bad, &many)) {
        Incompatible(many ? L"a place it uses was found more than once" : L"a place it uses was not found", bad, 0);
        return 0;
    }
    for (i = 0; i < NUM_FIELDS; i++) *field[i] = (unsigned int)(val[pp->field[i]] - (u64)g_exe);
    /* the call it redirects: a call of the initializer of the vehicle engine declarations */
    {
        const u8 *site = (const u8 *)val[pp->site], *fb, *fe;
        s64 rel;
        if (!sig_function((const u8 *)val[pp->sinit], &fb, &fe)) { Incompatible(L"a place it uses was not found", "SinitEng", 0); return 0; }
        g_rt.rvaSite = (u32)(site - g_exe);
        rel = (s64)fb - (s64)(site + 5);
        g_rt.siteOrig[0] = 0xE8;
        for (i = 0; i < 4; i++) g_rt.siteOrig[1 + i] = (u8)(rel >> (8 * i));
    }
    g_rt.OFF_TurnedOn = (unsigned int)val[pp->turnedOn];
    SET_CONSTANTS(&g_rt);
    /* the security cookie, from the load configuration */
    {
        u32 lc = *(const u32 *)(nt + 24 + 112 + 10 * 8), lcs = *(const u32 *)(nt + 24 + 112 + 10 * 8 + 4);
        u64 cookie = lc && lcs >= 0x60 ? *(const u64 *)(g_exe + lc + 0x58) : 0;
        u32 soi = *(const u32 *)(nt + 24 + 56);
        g_rt.rvaSECURITY_COOKIE = cookie > (u64)g_exe && cookie < (u64)g_exe + soi ? (u32)(cookie - (u64)g_exe) : 0;
        if (!g_rt.rvaSECURITY_COOKIE) { Incompatible(L"its security cookie was not found", 0, 0); return 0; }
    }
    /* the members and classes, from the type descriptions (read when its places were found) */
    if (!g_metaNumStreams && !meta_init(g_exe + g_rt.rvaRegisterDeclarations)) {
        Incompatible(L"its type descriptions were not found", 0, 0);
        return 0;
    }
    for (i = 0; i < NUM_META_OFFSETS; i++) {
        const MetaOffset *o = &k_metaOffsets[i];
        const MetaQ *m = FindMember(o->cls, o->member, 0);
        if (!m) { Incompatible(L"a member it uses is not declared", o->cls, o->member); return 0; }
        *offs[i] = meta_member_offset(m);
        if (o->cls2) {
            const MetaQ *m2 = FindMember(o->cls2, o->member2, 0);
            if (!m2) { Incompatible(L"a member it uses is not declared", o->cls2, o->member2); return 0; }
            *offs[i] += meta_member_offset(m2);
        }
    }
    for (i = 0; i < NUM_META_SIZES; i++) {
        const MetaQ *c = meta_class(k_metaSizes[i]);
        if (!c) { Incompatible(L"a class it uses is not declared", k_metaSizes[i], 0); return 0; }
        *sizes[i] = meta_class_size(c);
    }
    /* what its own classes assume of the program's */
    for (i = 0; i < NUM_BASE_SIZES; i++) {
        const MetaQ *c = meta_class(k_baseSizes[i].cls);
        if (!c || meta_class_size(c) != k_baseSizes[i].size) {
            Incompatible(L"a class its classes derive from, or use, is different", k_baseSizes[i].cls, 0);
            return 0;
        }
    }
    for (i = 0; i < NUM_BASE_MEMBERS; i++) {
        const MetaQ *m = FindMember(k_baseMembers[i].cls, k_baseMembers[i].member, 0);
        if (!m || meta_member_offset(m) != k_baseMembers[i].off) {
            Incompatible(L"a member its classes use is different", k_baseMembers[i].cls, k_baseMembers[i].member);
            return 0;
        }
    }
    for (i = 0; i < NUM_MEMBER_TYPES; i++) {
        const MetaQ *owner = 0, *m = FindMember(k_memberTypes[i].cls, k_memberTypes[i].member, &owner);
        const char *ty = m ? meta_member_type(owner, m) : 0;
        if (!ty || !meta_str_eq(ty, k_memberTypes[i].type)) {
            Incompatible(L"the type of a member it reads is different", k_memberTypes[i].cls, k_memberTypes[i].member);
            return 0;
        }
    }
    /* the code it calls or relies on */
    {
        const SigCheck *bc = 0;
        unsigned long long h = 0;
        if (!sig_run_checks(pp->set, val, &bc, &h)) {
            Incompatible(L"the program code it relies on is different", bc->what, 0);
            TReset(&g_line);
            TW(&g_line, L"  (the function at ");
            THex(&g_line, val[bc->sym] + (s64)bc->alt[0].off);
            TW(&g_line, L", hash ");
            THex(&g_line, h);
            TW(&g_line, L")");
            LogText(g_line.buf);
            return 0;
        }
    }
    return 1;
}

/* a copy of this plugin already applied in this process: its stub block (STUB_MAGIC and its name, at the start of a
   64 KB allocation within 2 GB of the program, where AllocNear puts it) */
static int OurBlockNearProgram(void)
{
    u64 a = (u64)g_exe > 0x80010000ULL ? (u64)g_exe - 0x80000000ULL : 0x10000, end = (u64)g_exe + 0x80000000ULL;
    const u8 *nt = g_exe + *(const u32 *)(g_exe + 0x3C);
    u64 imageEnd = (u64)g_exe + *(const u32 *)(nt + 24 + 56);
    MEMORY_BASIC_INFORMATION mbi;
    while (a < end) {
        if (a >= (u64)g_exe && a < imageEnd) { a = imageEnd; continue; }
        if (!VirtualQuery((void *)a, &mbi, sizeof(mbi)) || !mbi.RegionSize) break;
        if (mbi.State == MEM_COMMIT && mbi.BaseAddress == mbi.AllocationBase && !((u64)mbi.BaseAddress & 0xFFFF) &&
            IsOurStub((const u8 *)mbi.BaseAddress))
            return 1;
        a = (u64)mbi.BaseAddress + mbi.RegionSize;
    }
    return 0;
}

static void Install(void)
{
    static wchar_t envBuf[8];
    static Text reason;
    u8 *site = g_exe + g_build->rvaSite, code[5];
    DWORD err = 0, old;
    s64 rel;
    int same = 1;

    /* one copy per process */
    if (GetEnvironmentVariableW(APPLIED_ENV_VAR, envBuf, 8)) {
        LogText(L"already applied by another copy of this plugin, skipped");
        return;
    }
    if (ProgramHasStarted()) {
        NotApplied(L"It was loaded after the program had started, too late to declare its classes. "
                   L"Install the msimg32.dll loader that comes with it (copy msimg32.dll - or winmm.dll - "
                   L"next to the exe, with this plugin in the plugins folder), or use an ASI loader that "
                   L"loads plugins before the program starts.");
        return;
    }

    /* the call it redirects must be untouched */
    if (!IsReadable(site, 5)) {
        NotApplied(L"Internal error: the call it redirects is not readable.");
        return;
    }
    for (int j = 0; j < 5; j++) if (site[j] != g_build->siteOrig[j]) same = 0;
    if (!same) {
        if (site[0] == 0xE8 && IsOurStub(Rel32Target(site))) {
            LogText(L"already applied by another copy of this plugin, skipped");
            return;
        }
        TReset(&reason);
        TW(&reason, L"The program code it changes was already changed by something else (at ");
        THex(&reason, (u64)site);
        TW(&reason, L"). Another mod, or the same mod in another form, may be installed.");
        NotApplied(reason.buf);
        return;
    }

    /* the classes: their vtables and the declarations */
    InitClassBases();
    BuildVtables();
    if (!BuildDeclarationTable()) {
        NotApplied(L"Internal error: the table of declarations does not fit.");
        return;
    }
    g_origInit = (void (*)(void))Rel32Target(site);

    /* the jump within reach of the call */
    g_stub = AllocNear((u64)site);
    if (!g_stub) {
        NotApplied(L"Could not reserve memory near the program code.");
        return;
    }
    *(u32 *)g_stub = STUB_MAGIC;
    *(u32 *)(g_stub + 4) = STUB_VERSION;
    memcpy(g_stub + 8, MOD_NAME_A, sizeof(MOD_NAME_A));
    WriteJumpStub(g_stub + STUB_HOOK, (void *)Hook_Declarations);
    if (!VirtualProtect(g_stub, 0x1000, PAGE_EXECUTE_READ, &old)) {
        err = GetLastError();
        VirtualFree(g_stub, 0, MEM_RELEASE);
        g_stub = 0;
        TReset(&reason);
        TW(&reason, L"VirtualProtect failed (error ");
        TDec(&reason, err);
        TW(&reason, L").");
        NotApplied(reason.buf);
        return;
    }
    FlushInstructionCache(GetCurrentProcess(), g_stub, 0x1000);

    /* redirect the call */
    rel = (s64)((g_stub + STUB_HOOK) - (site + 5));
    if (rel != (s64)(int)rel) {
        VirtualFree(g_stub, 0, MEM_RELEASE);
        g_stub = 0;
        NotApplied(L"Internal error: the jump is out of range.");
        return;
    }
    code[0] = 0xE8;
    *(u32 *)(code + 1) = (u32)(int)rel;
    if (!WriteCode(site, code, 5, &err)) {
        VirtualFree(g_stub, 0, MEM_RELEASE);
        g_stub = 0;
        TReset(&reason);
        TW(&reason, L"VirtualProtect on the program failed (error ");
        TDec(&reason, err);
        TW(&reason, L").");
        NotApplied(reason.buf);
        return;
    }

    /* the hook and the classes' functions live in this DLL: never let it be unloaded */
    {
        HMODULE pinned;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           (const wchar_t *)(void *)Install, &pinned);
    }
    SetEnvironmentVariableW(APPLIED_ENV_VAR, L"1");

    TReset(&g_line);
    TW(&g_line, L"applied to ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" (1 call redirect at ");
    THex(&g_line, (u64)site);
    TW(&g_line, L", stub at ");
    THex(&g_line, (u64)g_stub);
    TW(&g_line, L"): declares SS4's wheeled and two-wheeled vehicle classes when the program declares its vehicle classes");
    LogText(g_line.buf);
}

/* ------------------------------------------------------------------------- */
/* entry point                                                               */
/* ------------------------------------------------------------------------- */

BOOL WINAPI DllMain(HMODULE hinst, DWORD reason, void *reserved)
{
    (void)reserved;

    if (reason != DLL_PROCESS_ATTACH) return 1;
    g_self = hinst;
    DisableThreadLibraryCalls(hinst);

    g_exe = (u8 *)GetModuleHandleW(0);
    if (!GetModuleFileNameW(0, g_exePath, 1024)) g_exePath[0] = 0;
    if (!GetModuleFileNameW(hinst, g_selfPath, 1024)) {
        const wchar_t *def = L"Sam2017_SS4Vehicles.asi";
        unsigned k = 0;
        while (def[k]) { g_selfPath[k] = def[k]; k++; }
        g_selfPath[k] = 0;
    }
    g_exeFile = FileNamePart(g_exePath);
    g_selfFile = FileNamePart(g_selfPath);
    BuildLogPath();

    {
        int program = sig_program();
        if (program == SIG_PROGRAM_EDITOR || program == SIG_PROGRAM_GAME) {
            static wchar_t envBuf[8];
            /* one copy per process (before it looks for its places: a copy that applied changed the call) */
            if (GetEnvironmentVariableW(APPLIED_ENV_VAR, envBuf, 8) || OurBlockNearProgram()) {
                LogText(L"already applied by another copy of this plugin, skipped");
                return 1;
            }
            if (Resolve(program)) Install();
            return 1;
        }
    }

    /* another program loading the same plugins folder */
    TReset(&g_line);
    TW(&g_line, L"nothing to do: ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" is neither Sam2017_SeriousEditor.exe nor Sam2017_Unrestricted.exe");
    LogText(g_line.buf);
    return 1;
}

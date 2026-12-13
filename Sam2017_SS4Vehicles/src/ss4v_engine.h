/*
 * Sam2017_SS4Vehicles: the program's functions, data and object layouts the plugin uses (all found in the running
 * program when it starts: Resolve, with places.h made by tools/gen_sigs.py), and small math.
 */

#include "places.h"

/* What it uses in the running program: the places (rva), the offsets of the members it reads and writes and the
   sizes of classes (OFF_, SIZE_: from the program's type descriptions), the vtable slots it calls (SLOT_: constants
   of the program's code, checked with it). */
typedef struct ExeBuild {
    unsigned int rvaSite; unsigned char siteOrig[5];
    unsigned int rvaSECURITY_COOKIE;
    unsigned int rvaRegisterDeclarations, rvaAlloc, rvaAllocArray, rvaFree, rvaArrayCount;
    unsigned int rvaUntrack, rvaResourceCtor, rvaResourceDtor, rvaPtrAddRef, rvaPtrRelease;
    unsigned int rvaIsDerivedFrom, rvaHandleToPtr, rvaGetStepDelta, rvaAttachMotionHandler, rvaDetachMotionHandler;
    unsigned int rvaWheelAdjusterNew, rvaWheelAdjusterDelete, rvaSkelAdjusterNew, rvaSkelAdjusterDelete, rvaPartPropsGetName;
    unsigned int rvaBehaviorParamsGetName, rvaResourceVtbl, rvaIdentEmpty, rvaVT_VehicleEntity;
    unsigned int rvaTS_RaycastVehicleJoint, rvaTS_WheelJoint, rvaTS_WheelAdjuster, rvaTS_SkelAdjuster, rvaTS_PlayerActorPuppetEntity;
    unsigned int rvaTS_VehicleEntity, rvaTS_BalanceJoint, rvaTS_VehiclePartProperties;
    unsigned int OFF_DesiredTempoAbs, OFF_DesiredLookDirEul, OFF_Mechanism, OFF_Body, OFF_Renderable;
    unsigned int OFF_Operator, OFF_FluidRatio, OFF_PuppetParams, OFF_Parts, OFF_Propulsion;
    unsigned int OFF_Steering, OFF_Behaviors, OFF_MaxVelocity, OFF_Controls, OFF_RelMove;
    unsigned int OFF_FireButtons, OFF_AbsPlacement, OFF_BodyMass, OFF_BodyVelocity, OFF_BodyGravity;
    unsigned int OFF_MechParts, OFF_MechMass, OFF_PartName, OFF_PartJoint, OFF_PartBody;
    unsigned int OFF_JointFlags, OFF_JointSrc, OFF_JointDst, OFF_WheelInfos, OFF_WiName;
    unsigned int OFF_WiRaycast, OFF_WriSuspLength, OFF_WriInContact, OFF_WiConnection, OFF_WiDirection;
    unsigned int OFF_WiRestLength, OFF_WiMaxTravel, OFF_WiRadius, OFF_WiWidth, OFF_WiStiffness;
    unsigned int OFF_WiDampComp, OFF_WiDampRelax, OFF_WiSteering, OFF_WiRotation, OFF_WiEngineForce;
    unsigned int OFF_WiBrakingForce, OFF_WiIsDriving, OFF_WiIsSteering, OFF_WiMaxSuspForce, OFF_RvForwardAbs;
    unsigned int OFF_WjAxes, OFF_RvLeaningVelocity, OFF_RvDesiredLeaning, OFF_LastDamage, OFF_SteerOutDamping;
    unsigned int OFF_SteerInDamping, OFF_SteerLimit, OFF_DriveLimit, OFF_LimLo, OFF_LimHi;
    unsigned int OFF_LimFmax, OFF_LimVelocity, OFF_WaBone, OFF_WaAngle, OFF_WaPosition;
    unsigned int OFF_WaSuspensionBone, OFF_WaSteeringBone, OFF_SaSteeringBone, OFF_SaSteeringAngle, OFF_SaNeedleBone;
    unsigned int OFF_SaNeedleAngle, OFF_WiAxle, OFF_PartAspectOffset, OFF_MechModelInstance, OFF_MiStretch;
    unsigned int OFF_MiConfiguration, OFF_McSkeleton, OFF_SklLods, OFF_LodBones, OFF_BoneName;
    unsigned int OFF_BoneAbs, OFF_Seats, OFF_MoveType, OFF_AspectFlags, OFF_RvRayCategory;
    unsigned int OFF_WiSuspForce, OFF_TurnedOn, OFF_RenderableModelInstance, SIZE_MechanismPart, SIZE_WheelInfo;
    unsigned int SLOT_TurnOff, SLOT_GraphValue, SLOT_BodyGetAngVel, SLOT_BodySetAngVel, SIZE_SkeletonBone;
    unsigned int OFF_OperatorSeat, SLOT_BodyActivate;
} ExeBuild;
static ExeBuild g_rt;
static const ExeBuild *g_build = &g_rt;
static int g_isEditor;                         /* the program is the editor (not the game) */
#define B (g_build)
#define EXE(rva) ((void *)(g_exe + (rva)))

/* {type, object}: how the metadata functions get and return objects */
typedef struct ValueRef { void *type; void *obj; } ValueRef;
/* CStaticStackArray<T> and CDynamicContainer<T> (pointers): data, count, allocated, allocation step */
typedef struct StackArr { void *data; s32 count, alloc, step, pad; } StackArr;
typedef const char *IDENT;                 /* an interned name: compare pointers */
typedef struct V3 { float x, y, z; } V3;
typedef struct Q4 { float x, y, z, w; } Q4;

typedef u64   (*PFN_RegisterDeclarations)(const u64 *table);
typedef void *(*PFN_Alloc)(s32 size, void *type);
typedef void *(*PFN_AllocArray)(s32 bytes, s32 count, void *type);
typedef void  (*PFN_Free)(void *p);
typedef s32   (*PFN_ArrayCount)(void *p);
typedef void  (*PFN_Untrack)(void *obj, void *type);
typedef void  (*PFN_Obj)(void *obj);
typedef void  (*PFN_PtrRef)(void *res, void **slot);
typedef s32   (*PFN_IsDerivedFrom)(void *type, void *base);
typedef void *(*PFN_HandleToPtr)(u32 handle);
typedef float (*PFN_GetStepDelta)(void *entity);
typedef void  (*PFN_AttachMH)(void *renderable, void *handler, s32 prio);
typedef void  (*PFN_DetachMH)(void *renderable, void *handler);
typedef ValueRef *(*PFN_MdNew)(ValueRef *out, void *type, s32 count);
typedef void  (*PFN_MdDelete)(ValueRef *v, s32 count);
typedef void *(*PFN_GetType)(void *obj);
typedef void  (*PFN_VDtor)(void *obj, s32 flags);
typedef float (*PFN_GraphValue)(void *graph, float x);
typedef void  (*PFN_Void)(void *obj);

#define CALL(T, field) ((T)EXE(B->rva##field))

static void *Alloc(u32 size, void *type)          { return CALL(PFN_Alloc, Alloc)((s32)size, type); }
static void *AllocArray(u32 bytes, s32 n, void *t) { return CALL(PFN_AllocArray, AllocArray)((s32)bytes, n, t); }
static void  Free(void *p)                        { CALL(PFN_Free, Free)(p); }
static s32   ArrayCount(void *p)                  { return CALL(PFN_ArrayCount, ArrayCount)(p); }
static void  Untrack(void *obj, void *type)       { CALL(PFN_Untrack, Untrack)(obj, type); }
static void  ResourceCtor(void *res)              { CALL(PFN_Obj, ResourceCtor)(res); }
static void  ResourceDtor(void *res)              { CALL(PFN_Obj, ResourceDtor)(res); }
static int   IsDerivedFrom(void *t, void *base)   { return t && base && CALL(PFN_IsDerivedFrom, IsDerivedFrom)(t, base); }
static void *HandleToPtr(u32 h)                   { return CALL(PFN_HandleToPtr, HandleToPtr)(h); }
static float GetStepDelta(void *entity)           { return CALL(PFN_GetStepDelta, GetStepDelta)(entity); }
static IDENT IdentEmpty(void)                     { return *(IDENT *)EXE(B->rvaIdentEmpty); }
static void *TypeOf(u32 rvaSlot)                  { return *(void **)EXE(rvaSlot); }

/* a Ptr<> member: references are counted per slot */
static void PtrSet(void **slot, void *res)
{
    void *old = *slot;
    if (res) CALL(PFN_PtrRef, PtrAddRef)(res, slot);
    *slot = res;
    if (old) CALL(PFN_PtrRef, PtrRelease)(old, slot);
}
static void PtrClear(void **slot)
{
    void *old = *slot;
    *slot = 0;
    if (old) CALL(PFN_PtrRef, PtrRelease)(old, slot);
}

/* objects of the program's classes (CObject: vtable slot 0 is the type, slot 1 the destructor) */
static void *ObjType(void *obj) { return (*(PFN_GetType **)obj)[0](obj); }
static void DeleteObject(void *obj)
{
    void *t;
    if (!obj) return;
    t = ObjType(obj);
    Untrack(obj, t);
    (*(PFN_VDtor **)obj)[1](obj, 0);
    Free(obj);
}
static void ArrFree(StackArr *a)
{
    if (a->data) Free(a->data);
    a->data = 0;
    a->count = a->alloc = 0;
}
static void ArrInit(StackArr *a) { a->data = 0; a->count = a->alloc = 0; a->step = 16; a->pad = 0; }

/* a resource that is referenced but not loaded yet (bit 0 of its flags): vtable slot 4 loads it */
static void *ResourceReady(void *res)
{
    if (res && (*(u32 *)((u8 *)res + 8) & 1)) (*(PFN_Void **)res)[4](res);
    return res;
}

static float GraphValue(void *graph, float x, float dflt)
{
    if (!graph) return dflt;
    return (*(PFN_GraphValue **)graph)[B->SLOT_GraphValue](graph, x);
}

/* member access */
#define AT(p, off)  ((u8 *)(p) + (off))
#define F32(p, off) (*(float *)AT(p, off))
#define S32(p, off) (*(s32 *)AT(p, off))
#define U32(p, off) (*(u32 *)AT(p, off))
#define PTR(p, off) (*(void **)AT(p, off))

/* ---------------------------------------------------------------------------------------------------------------- */
/* math                                                                                                             */
/* ---------------------------------------------------------------------------------------------------------------- */

#define PI_F 3.14159265358979f
#define DEG2RAD(d) ((d) * (PI_F / 180.0f))

static float Abs(float x) { return x < 0 ? -x : x; }
static float Min(float a, float b) { return a < b ? a : b; }
static float Max(float a, float b) { return a > b ? a : b; }
static float Clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static float Sqrt(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
static float Sign(float x) { return x < 0 ? -1.0f : 1.0f; }
static int   IsFinite(float x) { return x == x && x < 3e38f && x > -3e38f; }

/* sin and cos (range reduced to [-pi/2, pi/2], polynomial; |error| < 2e-7) */
static float SinRed(float x)
{
    float x2 = x * x;
    return x * (1.0f + x2 * (-1.6666667e-1f + x2 * (8.3333310e-3f + x2 * (-1.9840874e-4f + x2 * 2.7525562e-6f))));
}
static float Sin(float x)
{
    float k;
    if (!IsFinite(x)) return 0;
    k = (float)(s64)(x * (1.0f / PI_F) + (x >= 0 ? 0.5f : -0.5f));
    x -= k * PI_F;                                   /* now in [-pi/2, pi/2] */
    return ((s64)k & 1) ? -SinRed(x) : SinRed(x);
}
static float Cos(float x) { return Sin(x + 0.5f * PI_F); }
static float Tan(float x) { float c = Cos(x); return Abs(c) < 1e-6f ? 1e6f * Sign(c) * Sign(Sin(x)) : Sin(x) / c; }

static float Atan(float x)
{
    /* atan on [-1, 1] by a polynomial, outside through atan(x) = pi/2 - atan(1/x); |error| < 1e-5 */
    int inv = 0;
    float r, x2;
    if (x > 1.0f || x < -1.0f) { x = 1.0f / x; inv = 1; }
    x2 = x * x;
    r = x * (0.99997726f + x2 * (-0.33262347f + x2 * (0.19354346f + x2 * (-0.11643287f + x2 * (0.05265332f - x2 * 0.01172120f)))));
    if (inv) r = (x > 0 ? 0.5f * PI_F : -0.5f * PI_F) - r;
    return r;
}
static float Atan2(float y, float x)
{
    if (x > 0) return Atan(y / x);
    if (x < 0) return Atan(y / x) + (y >= 0 ? PI_F : -PI_F);
    return y > 0 ? 0.5f * PI_F : y < 0 ? -0.5f * PI_F : 0;
}
static float Asin(float x) { x = Clamp(x, -1, 1); return Atan2(x, Sqrt(1 - x * x)); }
/* e^x: halved down to |x| <= 0.5, a series, squared back up (|relative error| < 1e-6 for |x| < 80) */
static float Exp(float x)
{
    float r, t;
    int n = 0;
    if (!IsFinite(x)) return x > 0 ? 3e38f : 0;
    x = Clamp(x, -80.0f, 80.0f);
    while (x > 0.5f || x < -0.5f) { x *= 0.5f; n++; }
    t = x;
    r = 1 + t;
    t *= x * (1.0f / 2); r += t;
    t *= x * (1.0f / 3); r += t;
    t *= x * (1.0f / 4); r += t;
    t *= x * (1.0f / 5); r += t;
    t *= x * (1.0f / 6); r += t;
    t *= x * (1.0f / 7); r += t;
    while (n--) r *= r;
    return r;
}
static float WrapAngle(float a)   /* to [-pi, pi] */
{
    while (a > PI_F) a -= 2 * PI_F;
    while (a < -PI_F) a += 2 * PI_F;
    return a;
}

static float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float Len(V3 a) { return Sqrt(Dot(a, a)); }

/* the columns of the rotation of q (x, y, z, w): right (+X), up (+Y), back (+Z); forward is -back */
static void QuatAxes(Q4 q, V3 *right, V3 *up, V3 *back)
{
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    right->x = 1 - 2 * (yy + zz); right->y = 2 * (xy + wz);     right->z = 2 * (xz - wy);
    up->x    = 2 * (xy - wz);     up->y    = 1 - 2 * (xx + zz); up->z    = 2 * (yz + wx);
    back->x  = 2 * (xz + wy);     back->y  = 2 * (yz - wx);     back->z  = 1 - 2 * (xx + yy);
}

static V3 Cross(V3 a, V3 b) { V3 c = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; return c; }
static V3 Scale(V3 a, float s) { V3 c = { a.x * s, a.y * s, a.z * s }; return c; }
static V3 Normalize(V3 a, float *len)
{
    float l = Len(a);
    if (len) *len = l;
    return l > 1e-12f ? Scale(a, 1.0f / l) : a;
}
/* the banking (about +Z, + leans left) and pitch (about +X, + nose up) of the program's Euler angles of an
   orientation: heading about +Y, then pitch, then banking */
static void BankPitch(Q4 q, float *bank, float *pitch)
{
    V3 r, u, k;
    QuatAxes(q, &r, &u, &k);
    *bank = Atan2(r.y, u.y);
    *pitch = Asin(-k.y);
}
static Q4 QuatMul(Q4 a, Q4 b)
{
    Q4 c = { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
    return c;
}
static Q4 QuatConj(Q4 q) { Q4 c = { -q.x, -q.y, -q.z, q.w }; return c; }
/* the orientation whose axes are right (+X), up (+Y), back (+Z) (orthonormal) */
static Q4 QuatFromAxes(V3 r, V3 u, V3 k)
{
    Q4 q;
    float tr = r.x + u.y + k.z, s;
    if (tr > 0) {
        s = 0.5f / Sqrt(tr + 1);
        q.w = 0.25f / s; q.x = (u.z - k.y) * s; q.y = (k.x - r.z) * s; q.z = (r.y - u.x) * s;
    } else if (r.x > u.y && r.x > k.z) {
        s = 2 * Sqrt(1 + r.x - u.y - k.z);
        q.w = (u.z - k.y) / s; q.x = 0.25f * s; q.y = (u.x + r.y) / s; q.z = (k.x + r.z) / s;
    } else if (u.y > k.z) {
        s = 2 * Sqrt(1 + u.y - r.x - k.z);
        q.w = (k.x - r.z) / s; q.x = (u.x + r.y) / s; q.y = 0.25f * s; q.z = (k.y + u.z) / s;
    } else {
        s = 2 * Sqrt(1 + k.z - r.x - u.y);
        q.w = (r.y - u.x) / s; q.x = (k.x + r.z) / s; q.y = (k.y + u.z) / s; q.z = 0.25f * s;
    }
    return q;
}

/* the angular velocity of a body [rad/s, world] (its virtual functions, as the raycast vehicle joint uses them) */
typedef void (*PFN_BodyVec)(void *body, V3 *v);
static V3 BodyAngVel(void *body)
{
    V3 w = { 0, 0, 0 };
    (*(PFN_BodyVec **)body)[B->SLOT_BodyGetAngVel](body, &w);
    if (!IsFinite(w.x) || !IsFinite(w.y) || !IsFinite(w.z)) w.x = w.y = w.z = 0;
    return w;
}
static void SetBodyAngVel(void *body, V3 w) { (*(PFN_BodyVec **)body)[B->SLOT_BodySetAngVel](body, &w); }
/* the body's own Activate (what its SetVelocity calls): a body that went to sleep takes part in the physics again (it
   does nothing to an active one) */
static void BodyActivate(void *body) { if (body) (*(PFN_Void **)body)[B->SLOT_BodyActivate](body); }

/* numbers in the log: a float with d decimals, a vector */
static void TFloat(Text *t, float v, int d)
{
    u64 scale = 1, n;
    int i;
    if (v != v) { TW(t, L"nan"); return; }
    if (v > 1e15f || v < -1e15f) { TW(t, v > 0 ? L"inf" : L"-inf"); return; }
    for (i = 0; i < d; i++) scale *= 10;
    n = (u64)((v < 0 ? -v : v) * (float)scale + 0.5f);
    if (v < 0 && n) TW(t, L"-");
    TDec(t, n / scale);
    if (d) {
        wchar_t frac[12];
        u64 r = n % scale;
        for (i = d - 1; i >= 0; i--) { frac[i] = (wchar_t)(L'0' + r % 10); r /= 10; }
        frac[d] = 0;
        TW(t, L".");
        TW(t, frac);
    }
}
static void TV3(Text *t, V3 v, int d)
{
    TW(t, L"("); TFloat(t, v.x, d); TW(t, L", "); TFloat(t, v.y, d); TW(t, L", "); TFloat(t, v.z, d); TW(t, L")");
}

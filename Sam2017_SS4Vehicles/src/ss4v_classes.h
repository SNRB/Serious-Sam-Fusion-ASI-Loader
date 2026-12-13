/*
 * Sam2017_SS4Vehicles: the classes (Serious Sam 4's names), their declarations for the program's metadata, their
 * metadata functions and virtual functions, and the vehicle logic.
 *
 * Layout of the program's base classes the plugin derives from (checked for each build by gen_expect.py):
 *   CResource 0x58 (all *Params), CVehiclePropulsionParams 0x60 (vpp_idEnginePart at 0x58),
 *   CVehiclePartProperties 0x18 (vt, vpp_idPartName 0x8, vpp_pvppPartParams 0x10),
 *   CVehicleBehavior 0x18 (vt, vb_penOwner 0x8, vb_pvbpBehaviorParams 0x10),
 *   CVehiclePart 0x20 (vt, vp_penOwner 0x8, ve_pvppPartParams 0x10, vp_idPartName 0x18),
 *   CVehicleEngine 0x28 (+ vp_pvpPropulsion 0x20), CVehiclePropulsion 0x30 (vt, owner, params, vp_pveEngine 0x18),
 *   CVehicleSteering 0x18 (vt, owner, params).
 */

/* ================================================================================================================ */
/* layouts                                                                                                          */
/* ================================================================================================================ */

typedef struct Resource { void *vt; u8 rs[0x50]; } Resource;                                   /* CResource */

/* --- resources --- */
typedef struct WheeledBehaviorParams {      /* CWheeledVehicleBehaviorParams : CVehicleBehaviorParams */
    Resource r;
    void *pvbpVehicleBehaviorParams;        /* 0x58 Ptr<CVehicleBehaviorParams> */
    void *pwvsasSkeletonAdjusterScheme;     /* 0x60 Ptr<CWheeledVehicleSkeletonAdjusterScheme> */
    s32   wvpmVehiclePhysicsModel;          /* 0x68 */
    s32   bForceMinThrottleWhenSteering;    /* 0x6c */
    float fSubmergedTimeToDisable;          /* 0x70 */
    float fGravityMultiplier;               /* 0x74 vp_fGravityMultiplier (SS4: CVehicleParams) */
    float fTimeToStopOnOperatorExit;        /* 0x78 vp_fTimeToStopOnOperatorExit (SS4: CVehicleParams) */
    u32   pad;
} WheeledBehaviorParams;                    /* 0x80 */

typedef struct SkelSchemeParams {           /* CWheeledVehicleSkeletonAdjusterScheme : CResource */
    Resource r;
    IDENT idSteeringWheelBone;              /* 0x58 */
    float fMaxSteeringWheelAngle;           /* 0x60 */
    u32   pad0;
    IDENT idSpeedometerNeedleBone;          /* 0x68 */
    float fMaxSpeedometerNeedleAngle;       /* 0x70 */
    u32   pad1;
} SkelSchemeParams;                         /* 0x78 */

typedef struct TransmissionParams {         /* CVehicleTransmissionParams : CResource (and CSimpleTransmissionParams) */
    Resource r;
    float fTransmissionEfficiency;          /* 0x58 */
    u32   pad;
} TransmissionParams;                       /* 0x60 */

typedef struct TransmissionGear { float fGearRatio, fUpShiftRPM, fDownShiftRPM; } TransmissionGear;   /* 0xc */

typedef struct ManualTransmissionParams {   /* CManualTransmissionParams : CVehicleTransmissionParams */
    TransmissionParams t;
    StackArr atgGears;                      /* 0x60 CStaticStackArray<CTransmissionGear> */
    float fFinalDriveRatio;                 /* 0x78 */
    float fClutchPressDuration;             /* 0x7c */
    float fClutchReleaseDuration;           /* 0x80 */
    float fGearShiftDuration;               /* 0x84 */
} ManualTransmissionParams;                 /* 0x88 */

typedef struct GroundPropulsionParams {     /* CGroundPropulsionParams : CVehiclePropulsionParams */
    Resource r;
    IDENT idEnginePart;                     /* 0x58 vpp_idEnginePart (the program's CVehiclePropulsionParams) */
    StackArr aidPropulsorsParts;            /* 0x60 CStaticStackArray<IDENT> */
    void *pvtpTransmissionParams;           /* 0x78 Ptr<CVehicleTransmissionParams> */
    float fThrottlePressDuration;           /* 0x80 */
    float fThrottleReleaseDuration;         /* 0x84 */
    float fHandbrakingTorque;               /* 0x88 */
    float fEngineBrakingTorque;             /* 0x8c */
    float fMaxReverseVelocity;              /* 0x90 */
    s32   bEnableTurbo;                     /* 0x94 */
    s32   bInfiniteTurbo;                   /* 0x98 */
    float fTurboTorque;                     /* 0x9c */
    float fTurboDuration;                   /* 0xa0 */
    float fTurboRechargeDuration;           /* 0xa4 */
    float fTurboMaxAllowedVelocityMultiplier; /* 0xa8 */
    u32   pad;
} GroundPropulsionParams;                   /* 0xb0 */

typedef struct GroundSteeringParams {       /* CGroundSteeringParams : CVehicleSteeringParams */
    Resource r;
    StackArr aidSteeringParts;              /* 0x58 CStaticStackArray<IDENT> */
    float fMaxSteeringAngle;                /* 0x70 [deg] */
    u32   pad0;
    void *pgrMaxSteeringAngleRatio;         /* 0x78 CGraph* (owned) */
    float fWheelSteeringTorque;             /* 0x80 */
    float fWheelSteeringSpeed;              /* 0x84 [deg/s] */
} GroundSteeringParams;                     /* 0x88 */

typedef struct ICEngineParams {             /* CICEngineParams : CVehicleEngineParams */
    Resource r;
    void *pgrTorque;                        /* 0x58 CGraph* (owned): torque [Nm] per engine speed [rpm] */
    float fMomentOfInertia;                 /* 0x60 */
    float fMinSpeed;                        /* 0x64 [rpm] */
    float fMaxSpeed;                        /* 0x68 [rpm] */
    float fBrakingTorque;                   /* 0x6c */
} ICEngineParams;                           /* 0x70 */

typedef struct WheelParams {                /* CVehicleWheelParams : CGroundPropulsorParams */
    Resource r;
    float fRadius;                          /* 0x58 */
    float fWidth;                           /* 0x5c */
    float fMaxBrakingTorque;                /* 0x60 */
    u32   pad;
} WheelParams;                              /* 0x68 */

typedef struct SuspensionParams {           /* CVehicleSuspensionParams : CVehiclePartParams (and CTelescopic...) */
    Resource r;
    float fSuspensionStiffness;             /* 0x58 [N/m] */
    float fCompressionDamping;              /* 0x5c [N*s/m] */
    float fReboundDamping;                  /* 0x60 [N*s/m] */
    float fRestLength;                      /* 0x64 */
    float fMinLength;                       /* 0x68 */
    float fMaxTravel;                       /* 0x6c */
} SuspensionParams;                         /* 0x70 */

/* --- part properties (CVehiclePartProperties: vt, vpp_idPartName, vpp_pvppPartParams) --- */
typedef struct PartProps { void *vt; IDENT idPartName; void *pvppPartParams; } PartProps;      /* 0x18 */
typedef struct WheelProps { PartProps p; IDENT idBone; IDENT idSteeringBone; s32 bDriving; u32 pad; } WheelProps;  /* 0x30 */
typedef struct SuspensionProps { PartProps p; IDENT idSuspendedPart; IDENT idSuspensionBone; float fHardpointOffset; u32 pad; } SuspensionProps; /* 0x30 */

/* --- runtime --- */
typedef struct Part { void *vt; void *penOwner; void *pvppPartParams; IDENT idPartName; } Part;    /* CVehiclePart 0x20 */

#define MAX_WHEELS 16
typedef struct Wheel {                      /* CVehicleWheel : CGroundPropulsor : CVehiclePropulsor : CVehiclePart */
    Part  p;
    void *pvpPropulsion;                    /* 0x20 CVehiclePropulsor::vp_pvpPropulsion */
    void *pgsSteering;                      /* 0x28 CGroundPropulsor::vp_pgsSteering */
    IDENT idBone;                           /* 0x30 */
    IDENT idSteeringBone;                   /* 0x38 */
    s32   bDriving;                         /* 0x40 */
    s32   bFront;                           /* 0x44 */
    s32   bSteering;                        /* 0x48 */
    s32   iWheelIndex;                      /* 0x4c raycast joint wheel, -1 */
    void *pwaAdjuster;                      /* 0x50 CWheelAdjuster* */
    void *pjoWheelJoint;                    /* 0x58 CWheelJoint* (solver) */
    IDENT idSuspensionBone;                 /* 0x60 */
    float fSteeringAngle;                   /* 0x68 [rad] */
    float fDriveTorque;                     /* 0x6c [Nm] */
    float fBrakeTorque;                     /* 0x70 [Nm] */
    float fRadius;                          /* 0x74 */
    V3    vRelPosition;                     /* 0x78 */
    s32   bAttached;                        /* 0x84 */
    float fSpin;                            /* 0x88 the wheel bone's roll [rad] */
    float fSpinVelocity;                    /* 0x8c [rad/s] */
    float fForwardSign;                     /* 0x90 +1/-1: the raycast joint's forward against the vehicle's */
    float fModelSuspLength;                 /* 0x94 the raycast suspension's length where the model has the wheel */
    float fStretch;                         /* 0x98 the model's stretch (lengths in the model: physics / it) */
    s32   bBoneReported;                    /* 0x9c */
} Wheel;                                    /* 0xa0 */

typedef struct Suspension {                 /* CTelescopicSuspension : CVehicleSuspension : CVehiclePart */
    Part  p;
    void *pvpSuspendedPart;                 /* 0x20 */
    IDENT idSuspendedPart;                  /* 0x28 */
    IDENT idSuspensionBone;                 /* 0x30 */
    float fHardpointOffset;                 /* 0x38 */
    u32   pad;
} Suspension;                               /* 0x40 */

typedef struct Engine {                     /* CICEngine : CVehicleEngine : CVehiclePart */
    Part  p;
    void *pvpPropulsion;                    /* 0x20 CVehicleEngine::vp_pvpPropulsion */
    float fRPM;                             /* 0x28 */
    s32   bRunning;                         /* 0x2c */
    float fTorque;                          /* 0x30 */
    u32   pad;
} Engine;                                   /* 0x38 */

typedef struct Transmission {               /* CVehicleTransmission (CSimpleTransmission, CManualTransmission) */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvpPropulsion;                    /* 0x10 */
    void *pvtpParams;                       /* 0x18 Ptr<CVehicleTransmissionParams> */
    float fRatio;                           /* 0x20 simple: the fixed ratio */
    s32   iGear;                            /* 0x24 manual */
    float fShiftTimer;                      /* 0x28 */
    s32   iTargetGear;                      /* 0x2c */
} Transmission;                             /* 0x30 */

typedef struct Propulsion {                 /* CGroundPropulsion : CVehiclePropulsion */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvppParams;                       /* 0x10 Ptr<CVehiclePropulsionParams> */
    void *pveEngine;                        /* 0x18 CVehicleEngine* */
    u64   reserved[2];                      /* 0x20 (the program's CVehiclePropulsion) */
    void *pvtTransmission;                  /* 0x30 */
    float fWheelbaseDistance;               /* 0x38 */
    float fTrackDistance;                   /* 0x3c */
    float fFrontAxleDistance;               /* 0x40 */
    float fRearAxleDistance;                /* 0x44 */
    float fTurboCapacity;                   /* 0x48 */
    float fThrottle;                        /* 0x4c */
    float fBrake;                           /* 0x50 */
    float fForwardVelocity;                 /* 0x54 */
    s32   iDirection;                       /* 0x58 */
    s32   nWheels;                          /* 0x5c */
    Wheel *apWheels[MAX_WHEELS];            /* 0x60 */
    s32   bTurboActive;                     /* 0xe0 */
    s32   bRunning;                         /* 0xe4 */
    s32   bTurboDepleted;                   /* 0xe8 used up: no turbo until it has recharged fully */
    s32   bTurnedOff;                       /* 0xec turned off by the vehicle's TurnOff (until its TurnOn) */
    s32   bHadOperator;                     /* 0xf0 the vehicle had an operator at the last step */
    s32   bRunningNow;                      /* 0xf4 it ran at the last step (for the log) */
} Propulsion;                               /* 0xf8 */

typedef struct Steering {                   /* CGroundSteering : CVehicleSteering */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvspParams;                       /* 0x10 */
    float fSteeringAngle;                   /* 0x18 [rad] */
    s32   nWheels;                          /* 0x1c */
    Wheel *apWheels[MAX_WHEELS];            /* 0x20 */
} Steering;                                 /* 0xa0 */

typedef struct Behavior {                   /* CWheeledVehicleBehavior : CVehicleBehavior */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvbpBehaviorParams;               /* 0x10 Ptr<CVehicleBehaviorParams> */
    void *pvbVehicleBehavior;               /* 0x18 the inner behavior */
    void *pwvsaSkeletonAdjuster;            /* 0x20 CWheeledVehicleSkeletonAdjuster* */
    void *pjoVehicleJoint;                  /* 0x28 CRaycastVehicleJoint* in use */
    void *pmchBound;                        /* 0x30 the mechanism the joints were found in */
    s32   wvpmActivePhysicsModel;           /* 0x38 -1 none, 0 solver, 1 raycast */
    float fDesiredDrivingRatio;             /* 0x3c */
    float fDesiredSteeringRatio;            /* 0x40 */
    s32   bHandbrake;                       /* 0x44 */
    s32   bTurbo;                           /* 0x48 */
    float fSubmergedTime;                   /* 0x4c */
    float fNoDriverTime;                    /* 0x50 */
    s32   bHadDriver;                       /* 0x54 */
    s32   bAttached;                        /* 0x58 */
    s32   bReported;                        /* 0x5c */
    float fForwardVelocity;                 /* 0x60 */
    s32   bInit;                            /* 0x64 */
    s32   bAIDriving;                       /* 0x68 its own AI (no operator) drives it this step */
    s32   bSeatsReported;                   /* 0x6c */
    /* the binding as made, to see that it still holds; keeping the body awake */
    void *pWheelData;                       /* 0x70 the raycast joint's wheel array (another one: bind again) */
    s32   nWheelInfos;                      /* 0x78 its count */
    s32   iStiffWheel;                      /* 0x7c a bound joint wheel, -1: none */
    float fStiff0;                          /* 0x80 the stiffness it got (another one: bind again) */
    float fWakeTime;                        /* 0x84 [s] the body is kept awake that much longer (after a binding) */
    s32   nBinds;                           /* 0x88 */
    /* what the log says about the vehicle (DiagStatus) */
    float fDiagTime;                        /* 0x8c [s] since its first step */
    float fDiagNext;                        /* 0x90 the next status line at that time */
    s32   nDiagLines;                       /* 0x94 status lines written */
    s32   bDiagStepped;                     /* 0x98 */
    s32   bDiagActivated;                   /* 0x9c */
    s32   bDiagInput;                       /* 0xa0 the first driving input logged */
    s32   iDiagOperator;                    /* 0xa4 the operator last logged: 0 none, 1 a player, 2 another puppet */
} Behavior;                                 /* 0xa8 */

/* --- two-wheelers --- */
typedef struct TwoWheeledBehaviorParams {   /* CTwoWheeledVehicleBehaviorParams : CVehicleBehaviorParams */
    Resource r;
    float fMaxLeaningAngle;                 /* 0x58 [deg] (SS4 reads it nowhere) */
    float fLeaningTorque;                   /* 0x5c [N-m] (SS4 reads it nowhere) */
    float fLeaningDampingFactor;            /* 0x60 (SS4 reads it nowhere) */
    float fIdlingLeaningAngle;              /* 0x64 [deg] */
    float fFlyBalancingSpeed;               /* 0x68 [deg/s] */
    u32   pad;
} TwoWheeledBehaviorParams;                 /* 0x70 */

typedef struct TwoWheelSteeringParams {     /* CTwoWheelVehicleSteeringParams : CVehicleSteeringParams */
    Resource r;
    IDENT idFrontWheel;                     /* 0x58 */
    IDENT idRearWheel;                      /* 0x60 */
    float fMaxSteeringAngle;                /* 0x68 [deg] */
    u32   pad0;
    void *pgrMaxAllowedSteeringAngleRatio;  /* 0x70 CGraph* (owned): ratio per velocity [m/s] */
    float fSteeringOutAcceleration;         /* 0x78 [deg/s^2] */
    float fSteeringInAcceleration;          /* 0x7c [deg/s^2] (SS4 reads it nowhere) */
    float fMaxSteeringSpeed;                /* 0x80 [deg/s] */
    float fLeaningOutDampingFactor;         /* 0x84 */
    float fLeaningInDampingFactor;          /* 0x88 */
    float fMaxLeaningSpeed;                 /* 0x8c [deg/s] */
    float fMaxLeaningAngle;                 /* 0x90 [deg] */
    u32   pad1;
} TwoWheelSteeringParams;                   /* 0x98 */

typedef struct TwoWheeledBehavior {        /* CTwoWheeledVehicleBehavior : CVehicleBehavior */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvbpBehaviorParams;               /* 0x10 */
    void *pjoBalanceJoint;                  /* 0x18 vb_pjoBalanceJoint: the mechanism's CBalanceJoint, if it has one */
    s32   bBalanceBanking;                  /* 0x20 vb_bBalanceBanking */
    s32   bShouldFallDown;                  /* 0x24 vb_bShouldFallDown */
    Wheel *pvwFirstWheel;                   /* 0x28 vb_pvwFirstWheel */
    Wheel *pvwSecondWheel;                  /* 0x30 vb_pvwSecondWheel */
    void *pmchBound;                        /* 0x38 the mechanism the joints were found in */
    void *pjoRaycast;                       /* 0x40 its raycast vehicle joint of 2 wheels, 0: none */
    float fSavedLeaningVelocity;            /* 0x48 the joint's own lean values, put back after a fall */
    float fSavedDesiredLeaning;             /* 0x4c */
    s32   bJointTouched;                    /* 0x50 the lean values are this behavior's (a fall) */
    s32   bParked;                          /* 0x54 turned off at a standstill */
    float fSteerSide;                       /* 0x58 vb_bShouldFallDown: the steering (+1 left, -1 right) */
    float fFallSide;                        /* 0x5c falling over to (+1 left, -1 right), 0: not yet */
    float fAirTime;                         /* 0x60 [s] no wheel touching */
    s32   bInit;                            /* 0x64 */
    u64   tmLastDamage;                     /* 0x68 the vehicle's en_tmLastDamage at the last step */
    s32   bDamageTimeKnown;                 /* 0x70 */
    s32   bReported;                        /* 0x74 */
    u32   uRandom;                          /* 0x78 */
    s32   bOperator;                        /* 0x7c a player operated it at the last step */
    s32   bBalanceWasEnabled;               /* 0x80 the balance joint's own state */
    u32   pad;
} TwoWheeledBehavior;                       /* 0x88 */

typedef struct TwoWheelSteering {          /* CTwoWheelVehicleSteering : CVehicleSteering */
    void *vt;
    void *penOwner;                         /* 0x08 */
    void *pvspParams;                       /* 0x10 */
    Wheel *pvwFrontWheel;                   /* 0x18 vs_pvwFrontWheel */
    Wheel *pvwRearWheel;                    /* 0x20 vs_pvwRearWheel */
    float fSteeringAngle;                   /* 0x28 [rad] */
    float fSteeringVelocity;                /* 0x2c [rad/s] */
    float fLeaningAngle;                    /* 0x30 [rad] the lean it brings the vehicle to (damped) */
    float fLeanTarget;                      /* 0x34 [rad] before damping */
    float fSteeringRatio;                   /* 0x38 the driver's steering, damped by the vehicle's damping factors */
    s32   bReported;                        /* 0x3c */
    void *pjoTouched;                       /* 0x40 the raycast joint whose lean values it set, 0: none */
    float fSavedLeaningVelocity;            /* 0x48 */
    float fSavedDesiredLeaning;             /* 0x4c */
    void *pmchTouched;                      /* 0x50 */
} TwoWheelSteering;                         /* 0x58 */

#define CHECK_SIZE(T, n) _Static_assert(sizeof(T) == (n), #T " size")
CHECK_SIZE(TwoWheeledBehaviorParams, 0x70); CHECK_SIZE(TwoWheelSteeringParams, 0x98);
CHECK_SIZE(TwoWheeledBehavior, 0x88); CHECK_SIZE(TwoWheelSteering, 0x58);
CHECK_SIZE(WheeledBehaviorParams, 0x80); CHECK_SIZE(SkelSchemeParams, 0x78); CHECK_SIZE(TransmissionParams, 0x60);
CHECK_SIZE(ManualTransmissionParams, 0x88); CHECK_SIZE(GroundPropulsionParams, 0xb0); CHECK_SIZE(GroundSteeringParams, 0x88);
CHECK_SIZE(ICEngineParams, 0x70); CHECK_SIZE(WheelParams, 0x68); CHECK_SIZE(SuspensionParams, 0x70);
CHECK_SIZE(PartProps, 0x18); CHECK_SIZE(WheelProps, 0x30); CHECK_SIZE(SuspensionProps, 0x30); CHECK_SIZE(Wheel, 0xa0);
CHECK_SIZE(Suspension, 0x40); CHECK_SIZE(Engine, 0x38); CHECK_SIZE(Transmission, 0x30); CHECK_SIZE(Propulsion, 0xf8);
CHECK_SIZE(Steering, 0xa0); CHECK_SIZE(Behavior, 0xa8); CHECK_SIZE(TransmissionGear, 0xc);
#define OFFSETOF(T, m) ((u32)__builtin_offsetof(T, m))

/* ================================================================================================================ */
/* the classes                                                                                                      */
/* ================================================================================================================ */

enum {
    C_WheeledBehaviorParams, C_SkelScheme, C_TransmissionParams, C_SimpleTransmissionParams, C_ManualTransmissionParams,
    C_TransmissionGear, C_GroundPropulsionParams, C_GroundSteeringParams, C_ICEngineParams, C_PropulsorParams,
    C_GroundPropulsorParams, C_WheelParams, C_SuspensionParams, C_TelescopicSuspensionParams,
    C_PropulsorProps, C_GroundPropulsorProps, C_WheelProps, C_SuspensionProps, C_TelescopicSuspensionProps, C_ICEngineProps,
    C_WheeledBehavior, C_GroundPropulsion, C_GroundSteering, C_ICEngine, C_Propulsor, C_GroundPropulsor, C_Wheel,
    C_Suspension, C_TelescopicSuspension, C_Transmission, C_SimpleTransmission, C_ManualTransmission,
    C_TwoWheeledBehaviorParams, C_TwoWheelSteeringParams, C_TwoWheeledBehavior, C_TwoWheelSteering,
    NUM_CLASSES
};

typedef struct ClassDef {
    const char *name, *base, *display;
    u32 size;
    int abstract;
    int kind;                       /* K_RESOURCE, K_POLY (vtable: type at slot 0, destructor at slot 1), K_POD */
    void (*init)(void *obj);        /* member defaults (after the base is constructed) */
    void (*done)(void *obj);        /* member destruction (before the base) */
} ClassDef;
enum { K_RESOURCE, K_POLY, K_POD };

static void *g_typeSlot[NUM_CLASSES];       /* the program keeps each registered type here */
static const ClassDef g_cls[NUM_CLASSES];

/* vtables */
#define VT_PARAMS 20                /* CResource 0..18 + factory 19 */
#define VT_SLOTS  32
static void *g_vtParams[NUM_CLASSES][VT_PARAMS + 4];
static void *g_vtPoly[NUM_CLASSES][VT_SLOTS];

/* a safe answer for a virtual function nobody should call: 0 (and 0.0f) */
extern void Stub0(void);
__asm__(".text\n.globl Stub0\nStub0:\n\txorps %xmm0, %xmm0\n\txorl %eax, %eax\n\tret\n");

/* ---------------------------------------------------------------------------------------------------------------- */
/* metadata functions (construct, destruct, new, dynamic type, delete), shared by all classes                       */
/* ---------------------------------------------------------------------------------------------------------------- */

/* the base class among this plugin's classes, -1: a class of the program (or none) */
static signed char g_baseOf[NUM_CLASSES];
static void InitClassBases(void)
{
    for (int c = 0; c < NUM_CLASSES; c++) {
        g_baseOf[c] = -1;
        for (int b = 0; b < NUM_CLASSES; b++)
            if (g_cls[c].base && StrEqA(g_cls[b].name, g_cls[c].base)) g_baseOf[c] = (signed char)b;
    }
}

static __attribute__((noinline)) void Obj_Construct(int c, void *obj)
{
    const ClassDef *d = &g_cls[c];
    int chain[8], n = 0;
    if (d->kind == K_RESOURCE) {
        ResourceCtor(obj);
        memset((u8 *)obj + sizeof(Resource), 0, d->size - sizeof(Resource));
        *(void **)obj = g_vtParams[c];
    } else {
        memset(obj, 0, d->size);
        if (d->kind == K_POLY) *(void **)obj = g_vtPoly[c];
    }
    /* member defaults like constructors: the base first */
    for (int k = c; k >= 0 && n < 8; k = g_baseOf[k]) chain[n++] = k;
    while (n--) if (g_cls[chain[n]].init) g_cls[chain[n]].init(obj);
}

/* destroys what the class and its bases of this plugin own, then the program's base (for resources) */
static void Obj_DestroyMembers(int c, void *obj);

static __attribute__((noinline)) void Obj_Destruct(int c, void *obj)
{
    if (g_cls[c].kind == K_POD) Obj_DestroyMembers(c, obj);
    else (*(PFN_VDtor **)obj)[1](obj, 0);         /* the dynamic type's destructor */
}

static __attribute__((noinline)) ValueRef *Obj_New(int c, ValueRef *out, void *type, s32 count)
{
    const ClassDef *d = &g_cls[c];
    void *mem = 0;
    if (count < 0) {
        mem = Alloc(d->size, g_typeSlot[c]);
        if (mem) Obj_Construct(c, mem);
    } else {
        mem = AllocArray(d->size * (u32)count, count, g_typeSlot[c]);
        if (mem) for (s32 i = 0; i < count; i++) Obj_Construct(c, (u8 *)mem + (u64)d->size * (u64)i);
    }
    out->type = type;
    out->obj = mem;
    return out;
}

static __attribute__((noinline)) ValueRef *Obj_DynType(int c, ValueRef *out, ValueRef *in)
{
    void *obj = in->obj;
    out->type = (g_cls[c].kind == K_POD || !obj) ? g_typeSlot[c] : ObjType(obj);
    out->obj = obj;
    return out;
}

static __attribute__((noinline)) void Obj_Delete(int c, ValueRef *v, s32 count)
{
    const ClassDef *d = &g_cls[c];
    void *obj = v->obj;
    if (!obj) return;
    if (count < 0) {
        void *t = d->kind == K_POD ? g_typeSlot[c] : ObjType(obj);
        Untrack(obj, t);
        Obj_Destruct(c, obj);
        Free(obj);
    } else {
        s32 n = ArrayCount(obj);
        for (s32 i = 0; i < n; i++) Obj_Destruct(c, (u8 *)obj + (u64)d->size * (u64)i);
        Free(obj);
    }
}

/* the virtual destructor of every polymorphic class of this plugin: vtable slot 1 */
static void *VDtor(void *obj, s32 flags);

#define CLASS_FUNCS(N) \
    static void Md_Construct_##N(ValueRef *v) { if (v->obj) Obj_Construct(N, v->obj); } \
    static void Md_Destruct_##N(ValueRef *v) { if (v->obj) Obj_Destruct(N, v->obj); } \
    static ValueRef *Md_New_##N(ValueRef *out, void *type, s32 count) { return Obj_New(N, out, type, count); } \
    static ValueRef *Md_DynType_##N(ValueRef *out, ValueRef *in) { return Obj_DynType(N, out, in); } \
    static void Md_Delete_##N(ValueRef *v, s32 count) { Obj_Delete(N, v, count); } \
    static void *Vt_GetType_##N(void *obj) { (void)obj; return g_typeSlot[N]; }
CLASS_FUNCS(0)  CLASS_FUNCS(1)  CLASS_FUNCS(2)  CLASS_FUNCS(3)  CLASS_FUNCS(4)  CLASS_FUNCS(5)  CLASS_FUNCS(6)
CLASS_FUNCS(7)  CLASS_FUNCS(8)  CLASS_FUNCS(9)  CLASS_FUNCS(10) CLASS_FUNCS(11) CLASS_FUNCS(12) CLASS_FUNCS(13)
CLASS_FUNCS(14) CLASS_FUNCS(15) CLASS_FUNCS(16) CLASS_FUNCS(17) CLASS_FUNCS(18) CLASS_FUNCS(19) CLASS_FUNCS(20)
CLASS_FUNCS(21) CLASS_FUNCS(22) CLASS_FUNCS(23) CLASS_FUNCS(24) CLASS_FUNCS(25) CLASS_FUNCS(26) CLASS_FUNCS(27)
CLASS_FUNCS(28) CLASS_FUNCS(29) CLASS_FUNCS(30) CLASS_FUNCS(31) CLASS_FUNCS(32) CLASS_FUNCS(33) CLASS_FUNCS(34)
CLASS_FUNCS(35)
_Static_assert(NUM_CLASSES == 36, "CLASS_FUNCS list");

#define FN5(N) { (void *)Md_Construct_##N, (void *)Md_Destruct_##N, (void *)Md_New_##N, (void *)Md_DynType_##N, \
                 (void *)Md_Delete_##N, (void *)Vt_GetType_##N }
static void *const g_md[NUM_CLASSES][6] = {
    FN5(0),  FN5(1),  FN5(2),  FN5(3),  FN5(4),  FN5(5),  FN5(6),  FN5(7),  FN5(8),  FN5(9),  FN5(10),
    FN5(11), FN5(12), FN5(13), FN5(14), FN5(15), FN5(16), FN5(17), FN5(18), FN5(19), FN5(20), FN5(21),
    FN5(22), FN5(23), FN5(24), FN5(25), FN5(26), FN5(27), FN5(28), FN5(29), FN5(30), FN5(31), FN5(32),
    FN5(33), FN5(34), FN5(35)
};
enum { MD_CONSTRUCT, MD_DESTRUCT, MD_NEW, MD_DYNTYPE, MD_DELETE, MD_GETTYPE };

/* which of this plugin's classes an object is (by its vtable), -1: none */
static int ClassOf(const void *obj)
{
    void *vt;
    if (!obj) return -1;
    vt = *(void *const *)obj;
    for (int c = 0; c < NUM_CLASSES; c++)
        if (vt == (void *)g_vtParams[c] || vt == (void *)g_vtPoly[c]) return c;
    return -1;
}
static int IsA(const void *obj, int c) { return obj && ClassOf(obj) == c; }

static void Obj_DestroyMembers(int c, void *obj)
{
    /* like destructors: the class first, then its bases among this plugin's classes */
    for (int k = c, n = 0; k >= 0 && n < 8; k = g_baseOf[k], n++)
        if (g_cls[k].done) g_cls[k].done(obj);
}

static void *VDtor(void *obj, s32 flags)
{
    int c = ClassOf(obj);
    if (c < 0) return obj;
    Obj_DestroyMembers(c, obj);
    if (g_cls[c].kind == K_RESOURCE) ResourceDtor(obj);
    if (flags & 1) { Untrack(obj, g_typeSlot[c]); Free(obj); }
    return obj;
}

/* ================================================================================================================ */
/* member defaults and destruction                                                                                  */
/* ================================================================================================================ */

static void Init_WheeledBehaviorParams(void *o)
{
    WheeledBehaviorParams *p = (WheeledBehaviorParams *)o;
    p->wvpmVehiclePhysicsModel = 2;                    /* WVPM_AUTO (SS4's default) */
    p->fSubmergedTimeToDisable = 2.0f;
    p->fGravityMultiplier = 1.0f;
    p->fTimeToStopOnOperatorExit = 2.0f;
}
static void Done_WheeledBehaviorParams(void *o)
{
    WheeledBehaviorParams *p = (WheeledBehaviorParams *)o;
    PtrClear(&p->pvbpVehicleBehaviorParams);
    PtrClear(&p->pwvsasSkeletonAdjusterScheme);
}
static void Init_SkelScheme(void *o)
{
    SkelSchemeParams *p = (SkelSchemeParams *)o;
    p->idSteeringWheelBone = p->idSpeedometerNeedleBone = IdentEmpty();
    p->fMaxSteeringWheelAngle = 45.0f;
    p->fMaxSpeedometerNeedleAngle = 180.0f;
}
static void Init_TransmissionParams(void *o) { ((TransmissionParams *)o)->fTransmissionEfficiency = 0.7f; }
static void Init_ManualTransmissionParams(void *o)
{
    ManualTransmissionParams *p = (ManualTransmissionParams *)o;
    ArrInit(&p->atgGears);
    p->fFinalDriveRatio = 1.0f;
    p->fClutchPressDuration = p->fClutchReleaseDuration = p->fGearShiftDuration = 0.2f;
}
static void Done_ManualTransmissionParams(void *o) { ArrFree(&((ManualTransmissionParams *)o)->atgGears); }
static void Init_TransmissionGear(void *o)
{
    TransmissionGear *g = (TransmissionGear *)o;
    g->fGearRatio = 1.0f;
    g->fUpShiftRPM = 2500.0f;
    g->fDownShiftRPM = 1500.0f;
}
static void Init_GroundPropulsionParams(void *o)
{
    GroundPropulsionParams *p = (GroundPropulsionParams *)o;
    p->idEnginePart = IdentEmpty();                    /* the program's CVehiclePropulsionParams member */
    ArrInit(&p->aidPropulsorsParts);
    p->fThrottlePressDuration = 0.3f;
    p->fThrottleReleaseDuration = 0.2f;
    p->fHandbrakingTorque = 3000.0f;
    p->fEngineBrakingTorque = 600.0f;
    p->fMaxReverseVelocity = 10.0f;
    p->fTurboRechargeDuration = 10.0f;
    p->fTurboMaxAllowedVelocityMultiplier = 1.0f;
}
static void Done_GroundPropulsionParams(void *o)
{
    GroundPropulsionParams *p = (GroundPropulsionParams *)o;
    ArrFree(&p->aidPropulsorsParts);
    PtrClear(&p->pvtpTransmissionParams);
}
static void Init_GroundSteeringParams(void *o)
{
    GroundSteeringParams *p = (GroundSteeringParams *)o;
    ArrInit(&p->aidSteeringParts);
    p->fMaxSteeringAngle = 30.0f;
    p->fWheelSteeringTorque = 4000.0f;
    p->fWheelSteeringSpeed = 180.0f;
}
static void Done_GroundSteeringParams(void *o)
{
    GroundSteeringParams *p = (GroundSteeringParams *)o;
    ArrFree(&p->aidSteeringParts);
    DeleteObject(p->pgrMaxSteeringAngleRatio);
    p->pgrMaxSteeringAngleRatio = 0;
}
static void Init_ICEngineParams(void *o)
{
    ICEngineParams *p = (ICEngineParams *)o;
    p->fMomentOfInertia = 200.0f;
    p->fMinSpeed = 1000.0f;
    p->fMaxSpeed = 6000.0f;
    p->fBrakingTorque = 50.0f;
}
static void Done_ICEngineParams(void *o)
{
    ICEngineParams *p = (ICEngineParams *)o;
    DeleteObject(p->pgrTorque);
    p->pgrTorque = 0;
}
static void Init_WheelParams(void *o)
{
    WheelParams *p = (WheelParams *)o;
    p->fRadius = 0.5f;
    p->fWidth = 0.4f;
    p->fMaxBrakingTorque = 1500.0f;
}
static void Init_SuspensionParams(void *o)
{
    SuspensionParams *p = (SuspensionParams *)o;
    p->fSuspensionStiffness = 150000.0f;
    p->fCompressionDamping = 1000.0f;
    p->fReboundDamping = 1000.0f;
    p->fMaxTravel = 1.0f;
}
static void Init_PartProps(void *o) { ((PartProps *)o)->idPartName = IdentEmpty(); }
static void Done_PartProps(void *o) { PtrClear(&((PartProps *)o)->pvppPartParams); }
static void Init_WheelProps(void *o)
{
    WheelProps *p = (WheelProps *)o;
    p->idBone = p->idSteeringBone = IdentEmpty();
    p->bDriving = 0;
}
static void Init_SuspensionProps(void *o)
{
    SuspensionProps *p = (SuspensionProps *)o;
    Init_PartProps(o);                                 /* its base is the program's CVehiclePartProperties */
    p->idSuspendedPart = p->idSuspensionBone = IdentEmpty();
}
static void Init_Part(void *o) { ((Part *)o)->idPartName = IdentEmpty(); }
static void Done_Part(void *o) { PtrClear(&((Part *)o)->pvppPartParams); }
static void Init_Wheel(void *o)
{
    Wheel *w = (Wheel *)o;
    w->idBone = w->idSteeringBone = w->idSuspensionBone = IdentEmpty();
    w->iWheelIndex = -1;
    w->fRadius = 0.5f;
    w->fForwardSign = 1.0f;
    w->fStretch = 1.0f;
}
static void Done_Wheel(void *o);
static void Init_Suspension(void *o)
{
    Suspension *s = (Suspension *)o;
    Init_Part(o);
    s->idSuspendedPart = s->idSuspensionBone = IdentEmpty();
}
static void Init_Engine(void *o) { Init_Part(o); }
static void Done_Transmission(void *o) { PtrClear(&((Transmission *)o)->pvtpParams); }
static void Done_Propulsion(void *o);
static void Done_Steering(void *o) { PtrClear(&((Steering *)o)->pvspParams); }
static void Done_Behavior(void *o);
static void Init_TwoWheeledBehaviorParams(void *o)
{
    TwoWheeledBehaviorParams *p = (TwoWheeledBehaviorParams *)o;
    p->fMaxLeaningAngle = 30.0f;
    p->fLeaningTorque = 4000.0f;
    p->fLeaningDampingFactor = 3.0f;
    p->fIdlingLeaningAngle = 10.0f;
    p->fFlyBalancingSpeed = 30.0f;
}
static void Init_TwoWheelSteeringParams(void *o)
{
    TwoWheelSteeringParams *p = (TwoWheelSteeringParams *)o;
    p->idFrontWheel = p->idRearWheel = IdentEmpty();
    p->fMaxSteeringAngle = 30.0f;
    p->fSteeringOutAcceleration = p->fSteeringInAcceleration = 30.0f;
    p->fMaxSteeringSpeed = 90.0f;
    p->fLeaningOutDampingFactor = p->fLeaningInDampingFactor = 3.0f;
    /* SS4's max leaning speed and angle are 0 (set them for a lean) */
}
static void Done_TwoWheelSteeringParams(void *o)
{
    TwoWheelSteeringParams *p = (TwoWheelSteeringParams *)o;
    DeleteObject(p->pgrMaxAllowedSteeringAngleRatio);
    p->pgrMaxAllowedSteeringAngleRatio = 0;
}
static void Init_TwoWheeledBehavior(void *o) { ((TwoWheeledBehavior *)o)->bBalanceBanking = 1; }
static void Done_TwoWheeledBehavior(void *o);
static void Done_TwoWheelSteering(void *o);

/* ================================================================================================================ */
/* the vehicle                                                                                                      */
/* ================================================================================================================ */

enum { WVPM_SOLVER, WVPM_RAYCAST, WVPM_AUTO };
enum { MT_NONE, MT_GOAL_POINT, MT_DESIRED_TEMPO_LOOK, MT_DRIVE_STEER_LOOK };      /* EMoveType (checked by gen_expect.py) */
enum { PM_NONE = -1, PM_SOLVER = WVPM_SOLVER, PM_RAYCAST = WVPM_RAYCAST };

static StackArr *VehParts(void *veh) { return (StackArr *)AT(veh, B->OFF_Parts); }
static void *VehPartAt(void *veh, s32 i) { return ((void **)VehParts(veh)->data)[i]; }

/* the plugin's components of a vehicle entity */
static Behavior *VehBehavior(void *veh)
{
    StackArr *a = (StackArr *)AT(veh, B->OFF_Behaviors);
    for (s32 i = 0; i < a->count; i++) {
        void *b = ((void **)a->data)[i];
        if (IsA(b, C_WheeledBehavior)) return (Behavior *)b;
    }
    return 0;
}
static Propulsion *VehPropulsion(void *veh)
{
    void *p = PTR(veh, B->OFF_Propulsion);
    return IsA(p, C_GroundPropulsion) ? (Propulsion *)p : 0;
}
static Steering *VehSteering(void *veh)
{
    void *s = PTR(veh, B->OFF_Steering);
    return IsA(s, C_GroundSteering) ? (Steering *)s : 0;
}
static int IdentSet(IDENT id) { return id && id != IdentEmpty() && id[0]; }
static void *VehPart(void *veh, IDENT name, int cls)
{
    StackArr *a = VehParts(veh);
    if (!IdentSet(name)) return 0;
    for (s32 i = 0; i < a->count; i++) {
        Part *p = (Part *)VehPartAt(veh, i);
        if ((cls < 0 || IsA(p, cls)) && p->idPartName == name) return p;
    }
    return 0;
}
static int ArrHasIdent(const StackArr *a, IDENT id)
{
    for (s32 i = 0; i < a->count; i++) if (((IDENT *)a->data)[i] == id) return 1;
    return 0;
}

static TwoWheeledBehavior *VehTwoWheeled(void *veh)
{
    StackArr *a = (StackArr *)AT(veh, B->OFF_Behaviors);
    for (s32 i = 0; i < a->count; i++) {
        void *b = ((void **)a->data)[i];
        if (IsA(b, C_TwoWheeledBehavior)) return (TwoWheeledBehavior *)b;
    }
    return 0;
}
static TwoWheelSteering *VehTwoWheelSteering(void *veh)
{
    void *s = PTR(veh, B->OFF_Steering);
    return IsA(s, C_TwoWheelSteering) ? (TwoWheelSteering *)s : 0;
}

/* the params of a component, if they are this plugin's class (else 0) */
static void *ParamsOf(void *ptr, int cls) { return (ptr && IsA(ptr, cls)) ? ptr : 0; }
#define BEH_PARAMS(b)   ((WheeledBehaviorParams *)ParamsOf((b)->pvbpBehaviorParams, C_WheeledBehaviorParams))
#define PROP_PARAMS(p)  ((GroundPropulsionParams *)ParamsOf((p)->pvppParams, C_GroundPropulsionParams))
#define STEER_PARAMS(s) ((GroundSteeringParams *)ParamsOf((s)->pvspParams, C_GroundSteeringParams))
#define TW_PARAMS(t)    ((TwoWheeledBehaviorParams *)ParamsOf((t)->pvbpBehaviorParams, C_TwoWheeledBehaviorParams))
#define TWS_PARAMS(s)   ((TwoWheelSteeringParams *)ParamsOf((s)->pvspParams, C_TwoWheelSteeringParams))

/* the vehicle's vp_fMaxVelocity (Fusion's CVehicleParams) */
static float VehicleMaxVelocity(void *veh)
{
    void *pp = PTR(veh, B->OFF_PuppetParams);
    float v = pp ? F32(pp, B->OFF_MaxVelocity) : 0;
    return (IsFinite(v) && v > 0.1f) ? v : 30.0f;
}

/* the simulation step of the vehicle, at most 0.2 s */
static float StepDelta(void *veh)
{
    float dt = GetStepDelta(veh);
    if (!IsFinite(dt) || dt <= 0) return 0;
    return dt > 0.2f ? 0.2f : dt;
}

/* the vehicle body: its axes and velocity */
typedef struct BodyState { void *body; V3 right, up, back, vel; float fwd, mass; } BodyState;
static int GetBody(void *veh, BodyState *s)
{
    Q4 q;
    void *mch;
    s->body = PTR(veh, B->OFF_Body);
    if (!s->body) return 0;
    q = *(Q4 *)AT(s->body, B->OFF_AbsPlacement);
    QuatAxes(q, &s->right, &s->up, &s->back);
    s->vel = *(V3 *)AT(s->body, B->OFF_BodyVelocity);
    s->fwd = -Dot(s->vel, s->back);
    if (!IsFinite(s->fwd)) s->fwd = 0;
    s->mass = F32(s->body, B->OFF_BodyMass);
    mch = PTR(veh, B->OFF_Mechanism);
    if (mch && F32(mch, B->OFF_MechMass) > s->mass) s->mass = F32(mch, B->OFF_MechMass);
    if (!IsFinite(s->mass) || !(s->mass > 1.0f)) s->mass = 1000.0f;
    return 1;
}

/* the mechanism's parts and joints */
static s32 MechParts(void *mch) { return mch ? ((StackArr *)AT(mch, B->OFF_MechParts))->count : 0; }
static u8 *MechPart(void *mch, s32 i) { return (u8 *)((StackArr *)AT(mch, B->OFF_MechParts))->data + (u64)i * B->SIZE_MechanismPart; }
static void *FindJointOfType(void *mch, void *type)
{
    for (s32 i = 0; i < MechParts(mch); i++) {
        void *j = PTR(MechPart(mch, i), B->OFF_PartJoint);
        if (j && IsDerivedFrom(ObjType(j), type)) return j;
    }
    return 0;
}
/* the wheel joint of the mechanism part named like the wheel's bone or the wheel part */
static void *FindWheelJoint(void *mch, IDENT a, IDENT b)
{
    void *type = TypeOf(B->rvaTS_WheelJoint);
    for (s32 i = 0; i < MechParts(mch); i++) {
        u8 *mp = MechPart(mch, i);
        IDENT n = (IDENT)PTR(mp, B->OFF_PartName);
        void *j = PTR(mp, B->OFF_PartJoint);
        if (j && IdentSet(n) && (n == a || n == b) && IsDerivedFrom(ObjType(j), type)) return j;
    }
    return 0;
}
static StackArr *WheelInfos(void *joint) { return (StackArr *)AT(joint, B->OFF_WheelInfos); }
static u8 *WheelInfo(void *joint, s32 i) { return (u8 *)WheelInfos(joint)->data + (u64)i * B->SIZE_WheelInfo; }
/* the raycast joint's wheel of a wheel, 0: none */
static u8 *WheelInfoOf(Behavior *b, Wheel *w)
{
    if (!b || b->wvpmActivePhysicsModel != PM_RAYCAST || !b->pjoVehicleJoint) return 0;
    if (w->iWheelIndex < 0 || w->iWheelIndex >= WheelInfos(b->pjoVehicleJoint)->count) return 0;
    return WheelInfo(b->pjoVehicleJoint, w->iWheelIndex);
}

static void LogVehicle(void *veh, const wchar_t *what)
{
    TReset(&g_line);
    TW(&g_line, L"vehicle at ");
    THex(&g_line, (u64)veh);
    TW(&g_line, L": ");
    TW(&g_line, what);
    LogText(g_line.buf);
}
static void LogVehicleName(void *veh, const wchar_t *a, const char *name, const wchar_t *b)
{
    TReset(&g_line);
    TW(&g_line, L"vehicle at ");
    THex(&g_line, (u64)veh);
    TW(&g_line, L": ");
    TW(&g_line, a);
    TA(&g_line, name);
    TW(&g_line, b);
    LogText(g_line.buf);
}

/* ---- what the log says about a vehicle while it runs: how it is bound to the physics, its first step, its
   riders, the driver's first input, and a status line every 2 s (its first 10 s, and while it is driven), so that
   the log shows why a vehicle does not drive. Limited per vehicle and in all ---- */
#define DIAG_MAX_LINES    400                   /* lines about vehicles in a session */
#define DIAG_STATUS_LINES 30                    /* status lines per vehicle */
#define DIAG_PERIOD       2.0f                  /* [s] between them */
#define DIAG_SETTLE       10.0f                 /* [s] status lines after its first step, driven or not */
#define DIAG_BINDS        4                     /* bindings logged per vehicle */
static int g_diagLines;

static int DiagBegin(void *veh)
{
    if (g_diagLines >= DIAG_MAX_LINES) return 0;
    TReset(&g_line);
    if (++g_diagLines == DIAG_MAX_LINES) TW(&g_line, L"(the last line about vehicles in this session) ");
    TW(&g_line, L"vehicle at ");
    THex(&g_line, (u64)veh);
    TW(&g_line, L": ");
    return 1;
}
static void DiagEnd(void) { LogText(g_line.buf); }
static void DiagLine(void *veh, const wchar_t *what)
{
    if (!DiagBegin(veh)) return;
    TW(&g_line, what);
    DiagEnd();
}
/* an identifier in quotes */
static void TIdent(Text *t, IDENT id)
{
    TW(t, L"\"");
    if (id) TA(t, id);
    TW(t, L"\"");
}
/* the operator: 0 none, 1 a player, 2 another puppet (AI) */
static int OperatorKind(void *veh)
{
    void *op = HandleToPtr(U32(veh, B->OFF_Operator));
    if (!op) return 0;
    return IsDerivedFrom(ObjType(op), TypeOf(B->rvaTS_PlayerActorPuppetEntity)) ? 1 : 2;
}
static void TBodyState(Text *t, void *body)
{
    u32 f = U32(body, B->OFF_AspectFlags);
    TW(t, (f & 2) ? L"awake" : L"asleep");
    TW(t, L", mass ");
    TFloat(t, F32(body, B->OFF_BodyMass), 1);
    TW(t, L" kg, gravity x");
    TFloat(t, F32(body, B->OFF_BodyGravity), 2);
    TW(t, L", flags ");
    THex(t, f);
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* motion handlers on the vehicle's model (the program's CWheelAdjuster and CWheeledVehicleSkeletonAdjuster)       */
/* ---------------------------------------------------------------------------------------------------------------- */

static int HasModelInstance(void *veh)
{
    void *re = PTR(veh, B->OFF_Renderable);
    return re && PTR(re, B->OFF_RenderableModelInstance);
}
/* adds the handler to the model (the program ignores one that is attached already) */
static int AttachHandler(void *veh, void *handler)
{
    if (!handler || !HasModelInstance(veh)) return 0;
    CALL(PFN_AttachMH, AttachMotionHandler)(PTR(veh, B->OFF_Renderable), handler, 0);
    return 1;
}
static void DetachHandler(void *veh, void *handler)
{
    if (handler && HasModelInstance(veh)) CALL(PFN_DetachMH, DetachMotionHandler)(PTR(veh, B->OFF_Renderable), handler);
}
/* a motion handler made with the program's metadata function: delete it with the program's (it leaves every model
   it is attached to by itself) */
static void *NewMotionHandler(int wheel)
{
    ValueRef v = { 0, 0 };
    if (wheel) CALL(PFN_MdNew, WheelAdjusterNew)(&v, TypeOf(B->rvaTS_WheelAdjuster), -1);
    else CALL(PFN_MdNew, SkelAdjusterNew)(&v, TypeOf(B->rvaTS_SkelAdjuster), -1);
    return v.obj;
}
static void DeleteMotionHandler(void *handler, int wheel)
{
    ValueRef v;
    if (!handler) return;
    v.type = TypeOf(wheel ? B->rvaTS_WheelAdjuster : B->rvaTS_SkelAdjuster);
    v.obj = handler;
    if (wheel) CALL(PFN_MdDelete, WheelAdjusterDelete)(&v, -1);
    else CALL(PFN_MdDelete, SkelAdjusterDelete)(&v, -1);
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* binding to the physics: the raycast vehicle joint (Raycast) or the wheel joints of wheel bodies (Solver)         */
/* ---------------------------------------------------------------------------------------------------------------- */

/* the mass the raycast joint's suspension carries: its chassis body's */
static float ChassisMass(void *joint, float dflt)
{
    void *body = PTR(joint, B->OFF_JointSrc);
    float m;
    if (!body) body = PTR(joint, B->OFF_JointDst);
    m = body ? F32(body, B->OFF_BodyMass) : 0;
    return (IsFinite(m) && m > 1.0f) ? m : dflt;
}

/* ---- where the model has its wheels: SS4 places its wheels and suspensions where the model's bones are ---- */

static V3 V3Add(V3 a, V3 b) { V3 c = { a.x + b.x, a.y + b.y, a.z + b.z }; return c; }
static V3 V3Sub(V3 a, V3 b) { V3 c = { a.x - b.x, a.y - b.y, a.z - b.z }; return c; }
static V3 QuatRotate(Q4 q, V3 v)                 /* q v q^-1 (q a unit quaternion) */
{
    V3 u = { q.x, q.y, q.z }, t = Scale(Cross(u, v), 2.0f);
    return V3Add(V3Add(v, Scale(t, q.w)), Cross(u, t));
}

/* the chassis body's frame in the model: the bone of the chassis' mechanism part (its rest placement in the
   model's skeleton), that part's aspect offset (where its body is in the part) and the model's stretch */
typedef struct ChassisFrame {
    StackArr *bones;                    /* the skeleton's bones (its first LOD) */
    const float *m;                     /* the chassis bone's rest placement in the model: 3 rows of 4 */
    V3 stretch;
    float k;                            /* the stretch of lengths: the mean of the three */
    Q4 qa;                              /* the aspect offset */
    V3 va;
} ChassisFrame;

/* a bone's rest placement in the model (3 rows: rotation and translation), 0: no such bone */
static const float *BoneRest(StackArr *bones, IDENT name)
{
    if (!bones || !bones->data || !IdentSet(name)) return 0;
    for (s32 i = 0; i < bones->count; i++) {
        u8 *b = (u8 *)bones->data + (u64)i * B->SIZE_SkeletonBone;
        if ((IDENT)PTR(b, B->OFF_BoneName) == name) return (const float *)AT(b, B->OFF_BoneAbs);
    }
    return 0;
}

/* the frame of the joint's chassis body, from the model instance of the vehicle's mechanism (0: it has none, or
   its chassis part is named like no bone) */
static int ChassisFrameOf(void *mch, void *chassis, ChassisFrame *f)
{
    void *mi, *mc, *skl;
    u8 *lods;
    IDENT part = 0;
    f->bones = 0; f->m = 0;
    if (!mch || !chassis) return 0;
    for (s32 i = 0; i < MechParts(mch); i++) {
        u8 *mp = MechPart(mch, i);
        if (PTR(mp, B->OFF_PartBody) == chassis) {
            part = (IDENT)PTR(mp, B->OFF_PartName);
            f->qa = *(Q4 *)AT(mp, B->OFF_PartAspectOffset);
            f->va = *(V3 *)AT(mp, B->OFF_PartAspectOffset + 16);
            break;
        }
    }
    mi = PTR(mch, B->OFF_MechModelInstance);
    if (!IdentSet(part) || !mi) return 0;
    mc = ResourceReady(PTR(mi, B->OFF_MiConfiguration));
    skl = mc ? ResourceReady(PTR(mc, B->OFF_McSkeleton)) : 0;
    if (!skl || S32(skl, B->OFF_SklLods) <= 0) return 0;
    lods = (u8 *)PTR(skl, B->OFF_SklLods + 8);           /* a CStaticArray: its count, then its elements */
    if (!lods) return 0;
    f->bones = (StackArr *)AT(lods, B->OFF_LodBones);
    f->m = BoneRest(f->bones, part);
    if (!f->m) return 0;
    f->stretch = *(V3 *)AT(mi, B->OFF_MiStretch);
    if (!(f->stretch.x > 0.01f && f->stretch.y > 0.01f && f->stretch.z > 0.01f) || !IsFinite(f->stretch.x) ||
        !IsFinite(f->stretch.y) || !IsFinite(f->stretch.z))
        f->stretch.x = f->stretch.y = f->stretch.z = 1.0f;
    f->k = (f->stretch.x + f->stretch.y + f->stretch.z) * (1.0f / 3.0f);
    {
        float n = f->qa.x * f->qa.x + f->qa.y * f->qa.y + f->qa.z * f->qa.z + f->qa.w * f->qa.w;
        if (!(n > 0.5f && n < 1.5f) || !IsFinite(n)) { f->qa.x = f->qa.y = f->qa.z = 0; f->qa.w = 1; }
        if (!IsFinite(f->va.x) || !IsFinite(f->va.y) || !IsFinite(f->va.z)) f->va.x = f->va.y = f->va.z = 0;
    }
    return 1;
}

/* where a bone is (at rest) in the chassis body's space */
static int BoneInChassis(const ChassisFrame *f, IDENT name, V3 *out)
{
    const float *b = f ? BoneRest(f->bones, name) : 0, *m = f ? f->m : 0;
    V3 d, p;
    if (!b || !m) return 0;
    d.x = (b[3] - m[3]) * f->stretch.x; d.y = (b[7] - m[7]) * f->stretch.y; d.z = (b[11] - m[11]) * f->stretch.z;
    p.x = m[0] * d.x + m[4] * d.y + m[8] * d.z;          /* into the chassis bone's axes (the columns) */
    p.y = m[1] * d.x + m[5] * d.y + m[9] * d.z;
    p.z = m[2] * d.x + m[6] * d.y + m[10] * d.z;
    *out = QuatRotate(QuatConj(f->qa), V3Sub(p, f->va));  /* the body is at the aspect offset in the part */
    return IsFinite(out->x) && IsFinite(out->y) && IsFinite(out->z);
}

/* the wheel's CTelescopicSuspension (SS4: the suspension whose vpp_idSuspendedPart is the wheel's part name) */
static Suspension *WheelSuspension(void *veh, Wheel *w)
{
    StackArr *parts = VehParts(veh);
    for (s32 i = 0; i < parts->count; i++) {
        Suspension *s = (Suspension *)VehPartAt(veh, i);
        if (IsA(s, C_TelescopicSuspension) && IdentSet(s->idSuspendedPart) && s->idSuspendedPart == w->p.idPartName) return s;
    }
    return 0;
}

/* a wheel without a wheel bone (vpp_idBone) takes the model's bone named like its joint wheel or its part, so that
   it rolls and its geometry comes from the model (SS4 needs the bone; a wheel part is named like its bone) */
static void WheelBoneByName(Wheel *w, const ChassisFrame *f, IDENT jointName)
{
    IDENT n = 0;
    if (IdentSet(w->idBone) || !f) return;
    if (BoneRest(f->bones, jointName)) n = jointName;
    else if (BoneRest(f->bones, w->p.idPartName)) n = w->p.idPartName;
    if (!n) return;
    w->idBone = n;
    if (!w->pwaAdjuster) {
        void *h = NewMotionHandler(1);
        if (!h) return;
        PTR(h, B->OFF_WaSteeringBone) = (void *)w->idSteeringBone;
        w->pwaAdjuster = h;
    }
    PTR(w->pwaAdjuster, B->OFF_WaBone) = (void *)n;
    if (!w->bBoneReported) {
        w->bBoneReported = 1;
        LogVehicleName(w->p.penOwner, L"wheel part without a wheel bone: it uses the model's bone \"", n, L"\"");
    }
}

/* the wheel's geometry and suspension in the raycast joint (SS4's): its hard point (the joint's chassis connection
   point), the suspension's direction, rest length and travel, stiffness and damping.
   - The joint's wheel has no connection point (0, 0, 0, as a new one): the plugin places it as SS4 does, from the
     model's bones. The wheel's centre is its wheel bone; the suspension runs from the suspension bone to it; SS4's
     hard point offset is where the hard point is on that line, counted from the suspension bone toward the wheel
     (SS4's are negative: above it). The model has the wheel where the suspension is that long: -offset (no
     telescopic suspension, or an offset of 0 or more: at its rest length).
   - Else the joint's connection point and direction are the hard point and the suspension's direction, as set;
     the model has the wheel where its wheel bone is (no wheel bone: as above).
   SS4's lengths are the model's: they are stretched with it. */
static void WheelGeometry(Behavior *b, Wheel *w, u8 *wi, const ChassisFrame *f, float mass)
{
    void *veh = b->penOwner;
    Suspension *s = WheelSuspension(veh, w);
    SuspensionParams *p = s ? (SuspensionParams *)ParamsOf(ResourceReady(s->p.pvppPartParams), C_TelescopicSuspensionParams) : 0;
    V3 *cp = (V3 *)AT(wi, B->OFF_WiConnection), *dir = (V3 *)AT(wi, B->OFF_WiDirection), *axle = (V3 *)AT(wi, B->OFF_WiAxle);
    V3 W, S, D;
    float k = f ? f->k : 1.0f, rest, travel, h = s ? s->fHardpointOffset * k : 0, lm, n;
    int haveW = f && BoneInChassis(f, w->idBone, &W);

    w->fStretch = k;
    /* the suspension's lengths */
    rest = (p && p->fRestLength > 0) ? p->fRestLength * k : F32(wi, B->OFF_WiRestLength);
    travel = p ? p->fMaxTravel * k : F32(wi, B->OFF_WiMaxTravel);
    if (p && p->fMinLength > 0 && rest - p->fMinLength * k < travel) travel = rest - p->fMinLength * k;
    F32(wi, B->OFF_WiRestLength) = rest;
    if (travel > 0) F32(wi, B->OFF_WiMaxTravel) = travel;
    /* SS4's stiffness and damping are per wheel in N/m and N*s/m, the joint's per kilogram of the vehicle */
    if (p && p->fSuspensionStiffness > 0) F32(wi, B->OFF_WiStiffness) = p->fSuspensionStiffness / mass;
    if (p && p->fCompressionDamping > 0) F32(wi, B->OFF_WiDampComp) = p->fCompressionDamping / mass;
    if (p && p->fReboundDamping > 0) F32(wi, B->OFF_WiDampRelax) = p->fReboundDamping / mass;
    /* the geometry */
    D = Normalize(*dir, &n);
    if (!(n > 1e-3f) || !IsFinite(n)) { D.x = 0; D.y = -1; D.z = 0; }
    if (haveW && Abs(cp->x) < 1e-4f && Abs(cp->y) < 1e-4f && Abs(cp->z) < 1e-4f) {
        if (s && BoneInChassis(f, s->idSuspensionBone, &S)) {
            V3 d = Normalize(V3Sub(W, S), &n);
            if (n > 1e-3f) D = d;
        }
        lm = (s && h < 0) ? -h : rest;
        *cp = V3Sub(W, Scale(D, lm));
        *dir = D;
        /* the axle at a right angle to it (its part along it dropped) */
        {
            V3 a = Normalize(V3Sub(*axle, Scale(D, Dot(*axle, D))), &n);
            if (n > 1e-3f) *axle = a;
        }
    } else {
        lm = haveW ? Max(Dot(V3Sub(W, *cp), D), 0) : (s && h < 0) ? -h : rest;
    }
    w->fModelSuspLength = lm;
    w->vRelPosition = V3Add(*cp, Scale(D, lm));            /* the wheel's centre where the model has it */
}

/* the wheel's suspension part: its bone moves with the suspension (the wheel's CWheelAdjuster) */
static void LinkSuspension(void *veh, Wheel *w)
{
    Suspension *s = WheelSuspension(veh, w);
    if (!s) return;
    s->pvpSuspendedPart = w;
    w->idSuspensionBone = s->idSuspensionBone;
    if (w->pwaAdjuster) PTR(w->pwaAdjuster, B->OFF_WaSuspensionBone) = (void *)w->idSuspensionBone;
}

/* the vehicle's puppet params: its seats, and the seat that operates it (op_idOperatorSeat) */
static void CheckOperatorSeat(Behavior *b)
{
    void *pp = PTR(b->penOwner, B->OFF_PuppetParams);
    if (b->bSeatsReported || !pp) return;
    b->bSeatsReported = 1;
    if (((StackArr *)AT(pp, B->OFF_Seats))->count > 0 && !IdentSet((IDENT)PTR(pp, B->OFF_OperatorSeat)))
        LogVehicle(b->penOwner, L"it has seats but no operator seat (puppet params, Operating parameters, Operator seat): "
                                L"a rider does not drive it, and it is not turned on when one gets on");
}

/* the log: how the vehicle is bound to the physics (a line, and one per wheel part) */
static void DiagBinding(Behavior *b, BodyState *bs, const ChassisFrame *cf)
{
    void *veh = b->penOwner, *j = b->pjoVehicleJoint;
    StackArr *parts = VehParts(veh);
    if (!DiagBegin(veh)) return;
    TW(&g_line, L"physics bound (");
    TDec(&g_line, (u64)b->nBinds);
    TW(&g_line, b->nBinds == 1 ? L"st" : b->nBinds == 2 ? L"nd" : b->nBinds == 3 ? L"rd" : L"th");
    TW(&g_line, L" time): mechanism ");
    THex(&g_line, (u64)b->pmchBound);
    TW(&g_line, b->wvpmActivePhysicsModel == PM_RAYCAST ? L", model Raycast" :
                b->wvpmActivePhysicsModel == PM_SOLVER ? L", model Solver" : L", no model (it cannot drive)");
    if (j) {
        TW(&g_line, L", raycast joint ");
        THex(&g_line, (u64)j);
        TW(&g_line, L" (flags ");
        THex(&g_line, U32(j, B->OFF_JointFlags));
        TW(&g_line, L", ray category ");
        TIdent(&g_line, (IDENT)PTR(j, B->OFF_RvRayCategory));
        TW(&g_line, L", ");
        TDec(&g_line, (u64)WheelInfos(j)->count);
        TW(&g_line, L" wheels)");
    }
    TW(&g_line, L"; body ");
    THex(&g_line, (u64)bs->body);
    TW(&g_line, L" ");
    TBodyState(&g_line, bs->body);
    TW(&g_line, L"; ");
    if (cf) {
        TW(&g_line, L"the model's bones place the wheels (stretch ");
        TFloat(&g_line, cf->k, 3);
        TW(&g_line, L")");
    } else {
        TW(&g_line, L"no bones to place the wheels by");
    }
    DiagEnd();
    for (s32 i = 0; i < parts->count; i++) {
        Wheel *w = (Wheel *)VehPartAt(veh, i);
        u8 *wi;
        if (!IsA(w, C_Wheel) || !DiagBegin(veh)) continue;
        wi = WheelInfoOf(b, w);
        TW(&g_line, L"  wheel part ");
        TIdent(&g_line, w->p.idPartName);
        if (wi) {
            TW(&g_line, L" = joint wheel ");
            TDec(&g_line, (u64)w->iWheelIndex);
            TW(&g_line, L" ");
            TIdent(&g_line, (IDENT)PTR(wi, B->OFF_WiName));
            TW(&g_line, L": hard point ");
            TV3(&g_line, *(V3 *)AT(wi, B->OFF_WiConnection), 3);
            TW(&g_line, L", direction ");
            TV3(&g_line, *(V3 *)AT(wi, B->OFF_WiDirection), 3);
            TW(&g_line, L", rest ");
            TFloat(&g_line, F32(wi, B->OFF_WiRestLength), 3);
            TW(&g_line, L", travel ");
            TFloat(&g_line, F32(wi, B->OFF_WiMaxTravel), 3);
            TW(&g_line, L", radius ");
            TFloat(&g_line, F32(wi, B->OFF_WiRadius), 3);
            TW(&g_line, L", stiffness ");
            TFloat(&g_line, F32(wi, B->OFF_WiStiffness), 2);
            TW(&g_line, L" and damping ");
            TFloat(&g_line, F32(wi, B->OFF_WiDampComp), 2);
            TW(&g_line, L" / ");
            TFloat(&g_line, F32(wi, B->OFF_WiDampRelax), 2);
            TW(&g_line, L" per kg, max force ");
            TFloat(&g_line, F32(wi, B->OFF_WiMaxSuspForce), 0);
            TW(&g_line, L" N, driving ");
            TDec(&g_line, (u64)(S32(wi, B->OFF_WiIsDriving) != 0));
            TW(&g_line, L", steering ");
            TDec(&g_line, (u64)(S32(wi, B->OFF_WiIsSteering) != 0));
            TW(&g_line, L", wheel bone ");
            TIdent(&g_line, w->idBone);
        } else if (w->pjoWheelJoint) {
            TW(&g_line, L" = wheel joint ");
            THex(&g_line, (u64)w->pjoWheelJoint);
        } else {
            TW(&g_line, L": in no joint (it does not drive)");
        }
        DiagEnd();
    }
}

static void BindPhysics(Behavior *b, BodyState *bs)
{
    void *veh = b->penOwner, *mch = PTR(veh, B->OFF_Mechanism), *raycast = 0;
    WheeledBehaviorParams *wp = BEH_PARAMS(b);
    Propulsion *prop = VehPropulsion(veh);
    StackArr *parts = VehParts(veh);
    s32 model = wp ? wp->wvpmVehiclePhysicsModel : WVPM_AUTO, nWheels = 0, nJoints = 0, nUsed = 0;
    unsigned char used[64];
    float mass = bs->mass;
    ChassisFrame cf;
    int haveFrame = 0;

    CheckOperatorSeat(b);
    b->pmchBound = mch;
    b->pjoVehicleJoint = 0;
    b->wvpmActivePhysicsModel = PM_NONE;
    b->pWheelData = 0;
    b->nWheelInfos = 0;
    b->iStiffWheel = -1;
    if (!mch) return;
    b->nBinds++;
    if (model != WVPM_SOLVER) raycast = FindJointOfType(mch, TypeOf(B->rvaTS_RaycastVehicleJoint));
    if (raycast) {
        void *chassis = PTR(raycast, B->OFF_JointSrc);
        haveFrame = ChassisFrameOf(mch, chassis ? chassis : PTR(raycast, B->OFF_JointDst), &cf);
    }
    memset(used, 0, sizeof(used));
    for (s32 i = 0; i < parts->count; i++) {
        Wheel *w = (Wheel *)VehPartAt(veh, i);
        if (!IsA(w, C_Wheel)) continue;
        nWheels++;
        w->iWheelIndex = -1;
        w->pjoWheelJoint = 0;
        if (raycast) {
            StackArr *wi = WheelInfos(raycast);
            /* the joint's wheel named like the wheel's bone or part, else the first one no wheel has */
            for (s32 k = 0; k < wi->count && k < 64; k++) {
                IDENT n = (IDENT)PTR(WheelInfo(raycast, k), B->OFF_WiName);
                if (!used[k] && IdentSet(n) && (n == w->idBone || n == w->p.idPartName)) { w->iWheelIndex = k; break; }
            }
            if (w->iWheelIndex < 0)
                for (s32 k = 0; k < wi->count && k < 64; k++) if (!used[k]) { w->iWheelIndex = k; break; }
            if (w->iWheelIndex >= 0) { used[w->iWheelIndex] = 1; nUsed++; }
        } else if (model != WVPM_RAYCAST) {
            w->pjoWheelJoint = FindWheelJoint(mch, w->idBone, w->p.idPartName);
            if (w->pjoWheelJoint) nJoints++;
        }
    }
    if (raycast && nUsed) {
        b->pjoVehicleJoint = raycast;
        b->wvpmActivePhysicsModel = PM_RAYCAST;
        mass = ChassisMass(raycast, bs->mass);
    } else if (nJoints) {
        b->wvpmActivePhysicsModel = PM_SOLVER;
    }
    /* the wheels' and suspensions' params into the joint, the wheel geometry from the model or the joint */
    for (s32 i = 0; i < parts->count; i++) {
        Wheel *w = (Wheel *)VehPartAt(veh, i);
        WheelParams *p;
        u8 *wi;
        if (!IsA(w, C_Wheel)) continue;
        p = (WheelParams *)ParamsOf(ResourceReady(w->p.pvppPartParams), C_WheelParams);
        wi = WheelInfoOf(b, w);
        if (wi) {
            float k = haveFrame ? cf.k : 1.0f;
            WheelBoneByName(w, haveFrame ? &cf : 0, (IDENT)PTR(wi, B->OFF_WiName));
            if (p && p->fRadius > 0.01f) F32(wi, B->OFF_WiRadius) = p->fRadius * k;
            if (p && p->fWidth > 0.0f) F32(wi, B->OFF_WiWidth) = p->fWidth * k;
            w->fRadius = F32(wi, B->OFF_WiRadius);
            S32(wi, B->OFF_WiIsDriving) = w->bDriving;
            S32(wi, B->OFF_WiIsSteering) = w->bSteering;
            /* the joint's default limit (6000 N) would let a heavier vehicle sit on its bump stops */
            {
                float need = mass * 9.81f * 4.0f / (float)(nWheels ? nWheels : 1);
                if (F32(wi, B->OFF_WiMaxSuspForce) < need) F32(wi, B->OFF_WiMaxSuspForce) = need;
            }
            WheelGeometry(b, w, wi, haveFrame ? &cf : 0, mass);
        } else if (p && p->fRadius > 0.01f) {
            w->fRadius = p->fRadius;
        }
        if (!(w->fRadius > 0.01f) || !IsFinite(w->fRadius)) w->fRadius = 0.5f;
        LinkSuspension(veh, w);
    }
    /* the axles for the steering (forward is -Z) */
    if (prop) {
        float zf = 0, zr = 0, xmin = 0, xmax = 0;
        int nf = 0, nr = 0, any = 0;
        for (s32 i = 0; i < prop->nWheels; i++) {
            Wheel *w = prop->apWheels[i];
            float z = -w->vRelPosition.z;
            if (!any || w->vRelPosition.x < xmin) xmin = w->vRelPosition.x;
            if (!any || w->vRelPosition.x > xmax) xmax = w->vRelPosition.x;
            any = 1;
            if (w->bSteering) { zf += z; nf++; } else { zr += z; nr++; }
        }
        if (nf) zf /= (float)nf;
        if (nr) zr /= (float)nr;
        prop->fFrontAxleDistance = zf;
        prop->fRearAxleDistance = zr;
        prop->fWheelbaseDistance = (nf && nr) ? zf - zr : 0;
        prop->fTrackDistance = xmax - xmin;
        for (s32 i = 0; i < prop->nWheels; i++) {
            Wheel *w = prop->apWheels[i];
            w->bFront = nr ? (-w->vRelPosition.z > zr + 0.01f) : 1;
        }
    }
    if (b->wvpmActivePhysicsModel == PM_NONE && !b->bReported) {
        b->bReported = 1;
        LogVehicle(veh, model == WVPM_RAYCAST ? L"its mechanism has no CRaycastVehicleJoint (physics model Raycast): it cannot drive" :
                        model == WVPM_SOLVER ? L"its mechanism has no CWheelJoint named like its wheels (physics model Solver): it cannot drive" :
                        L"its mechanism has neither a CRaycastVehicleJoint nor CWheelJoints named like its wheels: it cannot drive");
    }
    /* a raycast wheel left at the joint's centre: the model gave nothing to place it by */
    if (b->wvpmActivePhysicsModel == PM_RAYCAST && !b->bReported) {
        for (s32 i = 0; i < parts->count; i++) {
            Wheel *w = (Wheel *)VehPartAt(veh, i);
            V3 *cp;
            u8 *wi = IsA(w, C_Wheel) ? WheelInfoOf(b, w) : 0;
            if (!wi) continue;
            cp = (V3 *)AT(wi, B->OFF_WiConnection);
            if (Abs(cp->x) < 1e-4f && Abs(cp->y) < 1e-4f && Abs(cp->z) < 1e-4f && !b->bReported) {
                b->bReported = 1;
                LogVehicleName(veh, L"the raycast joint's wheel of wheel part \"", w->p.idPartName,
                               L"\" has no chassis connection point, and the model has no bone to place it by (the wheel"
                               L" bone, the chassis part's bone): it stays at the chassis' centre");
            }
        }
    }
    /* what it set, to see in later steps that the joint still has it (Fusion could set the mechanism up anew) */
    if (b->wvpmActivePhysicsModel == PM_RAYCAST) {
        StackArr *wa = WheelInfos(raycast);
        b->pWheelData = wa->data;
        b->nWheelInfos = wa->count;
        for (s32 i = 0; i < parts->count && b->iStiffWheel < 0; i++) {
            Wheel *w = (Wheel *)VehPartAt(veh, i);
            if (IsA(w, C_Wheel) && WheelInfoOf(b, w)) {
                b->iStiffWheel = w->iWheelIndex;
                b->fStiff0 = F32(WheelInfo(raycast, w->iWheelIndex), B->OFF_WiStiffness);
            }
        }
    }
    /* the body may have gone to sleep before: awake for a second, so that it settles on the new suspensions */
    if (b->wvpmActivePhysicsModel != PM_NONE) {
        b->fWakeTime = 1.0f;
        BodyActivate(bs->body);
    }
    if (b->nBinds <= DIAG_BINDS) DiagBinding(b, bs, haveFrame ? &cf : 0);
}

/* the joint is still as it was bound: the mechanism's raycast joint, its wheel array, the stiffness of a wheel */
static int BindingHolds(Behavior *b)
{
    void *j;
    StackArr *wa;
    if (PTR(b->penOwner, B->OFF_Mechanism) != b->pmchBound) return 0;
    if (b->wvpmActivePhysicsModel != PM_RAYCAST) return 1;
    j = FindJointOfType(b->pmchBound, TypeOf(B->rvaTS_RaycastVehicleJoint));
    if (j != b->pjoVehicleJoint) return 0;
    wa = WheelInfos(j);
    if (wa->data != b->pWheelData || wa->count != b->nWheelInfos) return 0;
    if (b->iStiffWheel >= 0 && b->iStiffWheel < wa->count &&
        F32(WheelInfo(j, b->iStiffWheel), B->OFF_WiStiffness) != b->fStiff0) return 0;
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the driver: the player operating the vehicle, or the puppet's desired movement (AI, scripts)                     */
/* ---------------------------------------------------------------------------------------------------------------- */

/* the steering's max angle [rad] (the ground steering's, or the two-wheel steering's; else 30 deg) */
static float MaxSteeringAngle(void *veh)
{
    Steering *st = VehSteering(veh);
    TwoWheelSteering *tw = VehTwoWheelSteering(veh);
    GroundSteeringParams *sp = st ? STEER_PARAMS(st) : 0;
    TwoWheelSteeringParams *tp = tw ? TWS_PARAMS(tw) : 0;
    float a = sp ? sp->fMaxSteeringAngle : tp ? tp->fMaxSteeringAngle : 30.0f;
    return DEG2RAD(a > 1.0f ? a : 30.0f);
}
/* the steering angle now [rad], 0: no steering of this plugin */
static int SteeringAngleNow(void *veh, float *a)
{
    Steering *st = VehSteering(veh);
    TwoWheelSteering *tw = VehTwoWheelSteering(veh);
    if (st) { *a = st->fSteeringAngle; return 1; }
    if (tw) { *a = tw->fSteeringAngle; return 1; }
    return 0;
}

static void ComputeControls(Behavior *b, BodyState *bs, float dt)
{
    void *veh = b->penOwner, *op;
    WheeledBehaviorParams *wp = BEH_PARAMS(b);
    float drive = 0, steer = 0, maxSteer = MaxSteeringAngle(veh);
    int handbrake = 0, turbo = 0, driver = 0;

    b->fForwardVelocity = bs->fwd;
    b->bAIDriving = 0;
    op = HandleToPtr(U32(veh, B->OFF_Operator));
    if (op && IsDerivedFrom(ObjType(op), TypeOf(B->rvaTS_PlayerActorPuppetEntity))) {
        /* the operator's movement keys: x right, y up (jump: handbrake), z back (forward is -Z) */
        V3 rel = *(V3 *)AT(op, B->OFF_Controls + B->OFF_RelMove);
        u8 fire = *(u8 *)AT(op, B->OFF_Controls + B->OFF_FireButtons);
        if (IsFinite(rel.x) && IsFinite(rel.y) && IsFinite(rel.z)) {
            drive = Clamp(-rel.z, -1, 1);
            steer = Clamp(-rel.x, -1, 1);
            handbrake = rel.y > 0.5f;
        }
        turbo = (fire & 2) != 0;                         /* the alternative fire button */
        driver = 1;
    } else if (S32(veh, B->OFF_MoveType) == MT_DRIVE_STEER_LOOK) {
        /* Fusion's vehicle control (the move type MT_DRIVE_STEER_LOOK): the desired tempo's x steers to the right, its z
           drives backward, as Fusion's hovercraft reads them */
        V3 d = *(V3 *)AT(veh, B->OFF_DesiredTempoAbs);
        if (IsFinite(d.x) && IsFinite(d.z) && (Abs(d.x) > 0.05f || Abs(d.z) > 0.05f)) {
            drive = Clamp(-d.z, -1, 1);
            steer = Clamp(-d.x, -1, 1);
            driver = 1;
            b->bAIDriving = op == 0;
        }
    } else {
        /* the puppet's desired movement (its AI or a script): drive toward it */
        V3 d = *(V3 *)AT(veh, B->OFF_DesiredTempoAbs);
        float speed = Len(d);
        if (IsFinite(speed) && speed > 0.1f) {
            /* the direction of the desired movement relative to the vehicle: err > 0 to the left */
            float lx = Dot(d, bs->right), lz = -Dot(d, bs->back);
            float err = Atan2(-lx, lz);
            if (Abs(err) > DEG2RAD(110.0f) && speed < 0.5f * VehicleMaxVelocity(veh) + 5.0f) {
                /* behind it: reverse, steering for the rear */
                float errBack = WrapAngle(err - PI_F);
                steer = Clamp(-errBack / maxSteer, -1, 1);
                drive = Clamp((-speed - bs->fwd) * 0.5f, -1, 1);
            } else {
                float target = speed * Max(0.25f, Cos(Min(Abs(err), DEG2RAD(80.0f))));   /* slower in sharp turns */
                steer = Clamp(err / maxSteer, -1, 1);
                drive = Clamp((target - bs->fwd) * 0.5f, -1, 1);
            }
            driver = 1;
            b->bAIDriving = op == 0;
        }
    }
    if (driver && !b->bDiagInput && (Abs(drive) > 0.1f || Abs(steer) > 0.1f)) {
        b->bDiagInput = 1;
        if (DiagBegin(veh)) {
            TW(&g_line, b->bAIDriving ? L"first drive from its own AI's desired movement" :
                        op && driver && IsDerivedFrom(ObjType(op), TypeOf(B->rvaTS_PlayerActorPuppetEntity)) ?
                        L"first drive from the player's keys" : L"first drive from its rider's desired movement");
            TW(&g_line, L": drive ");
            TFloat(&g_line, drive, 2);
            TW(&g_line, L", steer ");
            TFloat(&g_line, steer, 2);
            DiagEnd();
        }
    }
    if (driver) {
        b->bHadDriver = 1;
        b->fNoDriverTime = 0;
    } else {
        /* nobody drives: brake to a stop (in vp_fTimeToStopOnOperatorExit after a driver left), then hold */
        float t = wp ? wp->fTimeToStopOnOperatorExit : 2.0f;
        b->fNoDriverTime += dt;
        if (Abs(bs->fwd) > 0.3f) {
            float k = (b->bHadDriver && t > 0.05f) ? Clamp(b->fNoDriverTime / t, 0.2f, 1.0f) : 1.0f;
            drive = -Sign(bs->fwd) * k;
        } else {
            handbrake = 1;
        }
        /* SS4's two-wheeler left by its rider at speed steers to one side until it has slowed down */
        {
            TwoWheeledBehavior *tw = VehTwoWheeled(veh);
            if (tw && tw->bShouldFallDown) steer = tw->fSteerSide;
        }
    }
    /* SS4's vbp_bForceMinThrottleWhenSteering: a little throttle while steering at a standstill */
    if (wp && wp->bForceMinThrottleWhenSteering && driver && Abs(steer) > 0.1f && Abs(drive) < 0.2f)
        drive = bs->fwd < -0.5f ? -0.2f : 0.2f;
    b->fDesiredDrivingRatio = drive;
    b->fDesiredSteeringRatio = steer;
    b->bHandbrake = handbrake;
    b->bTurbo = turbo;
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the wheeled vehicle behavior                                                                                     */
/* ---------------------------------------------------------------------------------------------------------------- */

typedef void *(*PFN_Factory)(void *params);
static void *CreateFromParams(void *params)
{
    if (!ResourceReady(params)) return 0;
    return (*(PFN_Factory **)params)[19](params);
}

static void Beh_Init(Behavior *b)
{
    WheeledBehaviorParams *wp = BEH_PARAMS(b);
    SkelSchemeParams *sc;
    BodyState bs;
    b->wvpmActivePhysicsModel = PM_NONE;
    b->iStiffWheel = -1;
    ResourceReady(b->pvbpBehaviorParams);
    wp = BEH_PARAMS(b);
    if (!wp) {
        LogVehicle(b->penOwner, L"its wheeled vehicle behavior has no CWheeledVehicleBehaviorParams: it does nothing");
        return;
    }
    /* the behavior it wraps (SS4: vbp_pvbpVehicleBehaviorParams), e.g. Fusion's tank turret: set up like the vehicle
       sets up its behaviors (owner, params, init) */
    if (wp->pvbpVehicleBehaviorParams && !IsA(wp->pvbpVehicleBehaviorParams, C_WheeledBehaviorParams)) {
        void *inner = CreateFromParams(wp->pvbpVehicleBehaviorParams);
        if (inner) {
            PTR(inner, 0x8) = b->penOwner;
            PtrSet((void **)AT(inner, 0x10), wp->pvbpVehicleBehaviorParams);
            b->pvbVehicleBehavior = inner;
            (*(PFN_Void **)inner)[2](inner);
        }
    }
    /* the steering wheel and the speedometer needle */
    sc = (SkelSchemeParams *)ParamsOf(ResourceReady(wp->pwvsasSkeletonAdjusterScheme), C_SkelScheme);
    if (sc && (IdentSet(sc->idSteeringWheelBone) || IdentSet(sc->idSpeedometerNeedleBone))) {
        void *h = NewMotionHandler(0);
        if (h) {
            PTR(h, B->OFF_SaSteeringBone) = (void *)sc->idSteeringWheelBone;
            PTR(h, B->OFF_SaNeedleBone) = (void *)sc->idSpeedometerNeedleBone;
            b->pwvsaSkeletonAdjuster = h;
        }
    }
    b->bInit = 1;
    if (DiagBegin(b->penOwner)) {
        TW(&g_line, L"wheeled vehicle behavior made (physics model ");
        TW(&g_line, wp->wvpmVehiclePhysicsModel == WVPM_SOLVER ? L"Solver" : wp->wvpmVehiclePhysicsModel == WVPM_RAYCAST ?
                    L"Raycast" : L"Auto");
        TW(&g_line, L"); its mechanism ");
        THex(&g_line, (u64)PTR(b->penOwner, B->OFF_Mechanism));
        TW(&g_line, L", body ");
        THex(&g_line, (u64)PTR(b->penOwner, B->OFF_Body));
        DiagEnd();
    }
    /* the physics is there already: bound now, before the vehicle's first step */
    if (PTR(b->penOwner, B->OFF_Mechanism) && GetBody(b->penOwner, &bs)) BindPhysics(b, &bs);
}

/* the vehicle is being torn down (it calls this before it deletes the behavior) */
static void Beh_Deinit(Behavior *b)
{
    if (b->pwvsaSkeletonAdjuster) {
        if (b->bAttached) DetachHandler(b->penOwner, b->pwvsaSkeletonAdjuster);
        DeleteMotionHandler(b->pwvsaSkeletonAdjuster, 0);
        b->pwvsaSkeletonAdjuster = 0;
        b->bAttached = 0;
    }
    if (b->pvbVehicleBehavior) {
        void *inner = b->pvbVehicleBehavior;
        b->pvbVehicleBehavior = 0;
        (*(PFN_Void **)inner)[3](inner);
        DeleteObject(inner);
    }
    b->pjoVehicleJoint = 0;
    b->pmchBound = 0;
    b->wvpmActivePhysicsModel = PM_NONE;
    b->bInit = 0;
}

/* destruction without a deinit first: no access to the vehicle */
static void Done_Behavior(void *o)
{
    Behavior *b = (Behavior *)o;
    if (b->pwvsaSkeletonAdjuster) { DeleteMotionHandler(b->pwvsaSkeletonAdjuster, 0); b->pwvsaSkeletonAdjuster = 0; }
    if (b->pvbVehicleBehavior) { DeleteObject(b->pvbVehicleBehavior); b->pvbVehicleBehavior = 0; }
    PtrClear(&b->pvbpBehaviorParams);
}

/* the log: a status line (where the body is, how fast, awake or asleep, the driver, the controls, each wheel's
   contact and suspension) */
static void DiagStatus(Behavior *b, BodyState *bs)
{
    void *veh = b->penOwner;
    Propulsion *pr = VehPropulsion(veh);
    StackArr *parts = VehParts(veh);
    int op = OperatorKind(veh);
    if (!DiagBegin(veh)) return;
    TW(&g_line, L"after ");
    TFloat(&g_line, b->fDiagTime, 1);
    TW(&g_line, L" s: position ");
    TV3(&g_line, *(V3 *)AT(bs->body, B->OFF_AbsPlacement + 16), 2);
    TW(&g_line, L", ");
    TFloat(&g_line, bs->fwd, 2);
    TW(&g_line, L" m/s ahead, ");
    TFloat(&g_line, bs->vel.y, 2);
    TW(&g_line, L" up; body ");
    TBodyState(&g_line, bs->body);
    TW(&g_line, L"; turned on ");
    TDec(&g_line, (u64)(S32(veh, B->OFF_TurnedOn) != 0));
    TW(&g_line, op == 1 ? L", rider: a player" : op == 2 ? L", rider: a puppet (AI)" : L", no rider");
    TW(&g_line, L", move type ");
    TDec(&g_line, (u64)(u32)S32(veh, B->OFF_MoveType));
    TW(&g_line, L", desired tempo ");
    TV3(&g_line, *(V3 *)AT(veh, B->OFF_DesiredTempoAbs), 2);
    TW(&g_line, L"; drive ");
    TFloat(&g_line, b->fDesiredDrivingRatio, 2);
    TW(&g_line, L", steer ");
    TFloat(&g_line, b->fDesiredSteeringRatio, 2);
    if (b->bHandbrake) TW(&g_line, L", handbrake");
    if (pr) {
        TW(&g_line, L"; engine ");
        TW(&g_line, pr->bRunningNow ? L"running" : L"off");
        TW(&g_line, L", throttle ");
        TFloat(&g_line, pr->fThrottle, 2);
        TW(&g_line, L", brake ");
        TFloat(&g_line, pr->fBrake, 2);
        if (pr->pveEngine) {
            TW(&g_line, L", ");
            TFloat(&g_line, ((Engine *)pr->pveEngine)->fRPM, 0);
            TW(&g_line, L" rpm");
        }
    }
    for (s32 i = 0; i < parts->count; i++) {
        Wheel *w = (Wheel *)VehPartAt(veh, i);
        u8 *wi;
        if (!IsA(w, C_Wheel)) continue;
        TW(&g_line, L"; ");
        TIdent(&g_line, w->p.idPartName);
        wi = WheelInfoOf(b, w);
        if (!wi) {
            TW(&g_line, L" unbound");
            continue;
        }
        TW(&g_line, S32(wi, B->OFF_WiRaycast + B->OFF_WriInContact) ? L" on the ground, suspension " : L" in the air, suspension ");
        TFloat(&g_line, F32(wi, B->OFF_WiRaycast + B->OFF_WriSuspLength), 3);
        TW(&g_line, L" m, ");
        TFloat(&g_line, F32(wi, B->OFF_WiSuspForce), 0);
        TW(&g_line, L" N, drive ");
        TFloat(&g_line, F32(wi, B->OFF_WiEngineForce), 0);
        TW(&g_line, L" N, brake ");
        TFloat(&g_line, F32(wi, B->OFF_WiBrakingForce), 0);
        TW(&g_line, L" N, rolls ");
        TFloat(&g_line, w->fSpinVelocity, 1);
        TW(&g_line, w->bAttached ? L" rad/s (adjuster on the model)" : L" rad/s (no adjuster on the model)");
    }
    DiagEnd();
}

static void Beh_Step(Behavior *b)
{
    void *veh = b->penOwner;
    WheeledBehaviorParams *wp = BEH_PARAMS(b);
    BodyState bs;
    float dt = StepDelta(veh);
    int op;
    if (!b->bInit || !wp) return;
    if (!GetBody(veh, &bs)) {
        if (!b->bDiagStepped) { b->bDiagStepped = 1; DiagLine(veh, L"first step: it has no physics body yet"); }
        return;
    }
    if (b->bDiagStepped < 2) {
        b->bDiagStepped = 2;
        if (DiagBegin(veh)) {
            TW(&g_line, L"first step with a body (dt ");
            TFloat(&g_line, dt, 4);
            TW(&g_line, L" s): mechanism ");
            THex(&g_line, (u64)PTR(veh, B->OFF_Mechanism));
            TW(&g_line, PTR(veh, B->OFF_Mechanism) == b->pmchBound && b->pmchBound ? L" (bound already)" : L" (to bind)");
            DiagEnd();
        }
    }
    /* bind to the physics again when the mechanism, its raycast joint or the joint's wheels changed */
    if (!BindingHolds(b)) BindPhysics(b, &bs);
    /* the log: a rider got on or off */
    op = OperatorKind(veh);
    if (op != b->iDiagOperator) {
        DiagLine(veh, op == 1 ? L"a player is its operator now" : op == 2 ? L"a puppet (AI) is its operator now" :
                                L"it has no operator now");
        b->iDiagOperator = op;
        b->fDiagNext = b->fDiagTime + 0.5f;
    }
    ComputeControls(b, &bs, dt);
    /* the driver drives: the body must be in the physics (a body that went to sleep would not move, whatever the
       wheels do); and for a moment after a binding */
    if (b->wvpmActivePhysicsModel != PM_NONE &&
        (b->fWakeTime > 0 || Abs(b->fDesiredDrivingRatio) > 0.01f || Abs(b->fDesiredSteeringRatio) > 0.01f))
        BodyActivate(bs.body);
    if (b->fWakeTime > 0) b->fWakeTime -= dt > 0 ? dt : 1.0f / 60.0f;
    /* the log: a status line every 2 s in its first 10 s and while it is driven */
    b->fDiagTime += dt;
    if (b->nDiagLines < DIAG_STATUS_LINES && b->fDiagTime >= b->fDiagNext &&
        (b->fDiagTime <= DIAG_SETTLE || op || b->bAIDriving || Abs(b->fDesiredDrivingRatio) > 0.01f)) {
        b->nDiagLines++;
        b->fDiagNext = b->fDiagTime + DIAG_PERIOD;
        DiagStatus(b, &bs);
    }
    /* SS4's vehicle gravity multiplier (1: the program's own) */
    if (wp->fGravityMultiplier != 1.0f && IsFinite(wp->fGravityMultiplier) && wp->fGravityMultiplier >= 0)
        F32(bs.body, B->OFF_BodyGravity) = wp->fGravityMultiplier;
    /* fully submerged for vbp_fSubmergedTimeToDisable: the vehicle turns off */
    if (wp->fSubmergedTimeToDisable > 0) {
        float fluid = F32(veh, B->OFF_FluidRatio);
        if (IsFinite(fluid) && fluid >= 0.95f) {
            b->fSubmergedTime += dt;
            if (b->fSubmergedTime >= wp->fSubmergedTimeToDisable && S32(veh, B->OFF_TurnedOn)) {
                b->fSubmergedTime = 0;
                (*(PFN_Void **)veh)[B->SLOT_TurnOff](veh);
                LogVehicle(veh, L"fully submerged: turned off");
            }
        } else {
            b->fSubmergedTime = 0;
        }
    }
    /* the steering wheel (or handlebar) and the speedometer needle */
    if (b->pwvsaSkeletonAdjuster) {
        SkelSchemeParams *sc = (SkelSchemeParams *)ParamsOf(wp->pwvsasSkeletonAdjusterScheme, C_SkelScheme);
        float a, ratio = SteeringAngleNow(veh, &a) ? Clamp(a / MaxSteeringAngle(veh), -1, 1) : b->fDesiredSteeringRatio;
        if (sc) {
            F32(b->pwvsaSkeletonAdjuster, B->OFF_SaSteeringAngle) = ratio * DEG2RAD(sc->fMaxSteeringWheelAngle);
            F32(b->pwvsaSkeletonAdjuster, B->OFF_SaNeedleAngle) =
                Clamp(Abs(bs.fwd) / VehicleMaxVelocity(veh), 0, 1) * DEG2RAD(sc->fMaxSpeedometerNeedleAngle);
        }
        if (!b->bAttached) b->bAttached = AttachHandler(veh, b->pwvsaSkeletonAdjuster);
    }
}

/* the wrapped behavior gets every call the vehicle makes (asm: any arguments, any result) */
#define FWD(slot, deflt) \
    __asm__(".text\n.globl BehFwd" #slot "\nBehFwd" #slot ":\n" \
            "\tmovq 0x18(%rcx), %rax\n\ttestq %rax, %rax\n\tjz 1f\n\tmovq %rax, %rcx\n\tmovq (%rax), %rax\n" \
            "\tjmpq *" #slot "*8(%rax)\n1:\n" deflt "\tret\n"); \
    extern void BehFwd##slot(void);
#define RET0 "\txorps %xmm0, %xmm0\n\txorl %eax, %eax\n"
FWD(6, RET0)  FWD(7, RET0)  FWD(11, RET0) FWD(12, RET0) FWD(13, RET0) FWD(14, RET0) FWD(16, RET0)
FWD(17, RET0) FWD(18, RET0) FWD(19, RET0) FWD(20, RET0) FWD(21, RET0)
FWD(8, "\tmovl %r8d, %eax\n")                                    /* passes its third argument through */
FWD(15, "\tmovl $0x3f800000, %eax\n\tmovd %eax, %xmm0\n")         /* a speed multiplier: 1 */
_Static_assert(__builtin_offsetof(Behavior, pvbVehicleBehavior) == 0x18, "BehFwd uses the inner behavior at 0x18");

static void InnerCall(Behavior *b, int slot) { void *i = b->pvbVehicleBehavior; if (i) (*(PFN_Void **)i)[slot](i); }

static void Beh_vInit(void *o)     { Beh_Init((Behavior *)o); }
static void Beh_vDeinit(void *o)   { Beh_Deinit((Behavior *)o); }
/* the vehicle's model is ready: the motion handlers go on it */
static void Beh_vActivate(void *o)
{
    Behavior *b = (Behavior *)o;
    BodyState bs;
    if (b->pwvsaSkeletonAdjuster) b->bAttached = AttachHandler(b->penOwner, b->pwvsaSkeletonAdjuster) || b->bAttached;
    if (!b->bDiagActivated) {
        b->bDiagActivated = 1;
        DiagLine(b->penOwner, L"its model is ready (activated)");
    }
    /* bound to the physics as soon as it has some */
    if (b->bInit && BEH_PARAMS(b) && PTR(b->penOwner, B->OFF_Mechanism) && !BindingHolds(b) && GetBody(b->penOwner, &bs))
        BindPhysics(b, &bs);
    InnerCall(b, 4);
}
static void Beh_vStep(void *o)     { Beh_Step((Behavior *)o); InnerCall((Behavior *)o, 5); }
static void Beh_vTurnOff(void *o)  { DiagLine(((Behavior *)o)->penOwner, L"turned off"); InnerCall((Behavior *)o, 9); }
static void Beh_vTurnOn(void *o)   { DiagLine(((Behavior *)o)->penOwner, L"turned on"); InnerCall((Behavior *)o, 10); }

/* ---------------------------------------------------------------------------------------------------------------- */
/* transmissions                                                                                                    */
/* ---------------------------------------------------------------------------------------------------------------- */

/* the total ratio engine speed / wheel speed of the gear in use (0: none), and how far the clutch is engaged */
static float Trans_Ratio(Transmission *t, float *clutch)
{
    *clutch = 1;
    if (IsA(t, C_ManualTransmission)) {
        ManualTransmissionParams *mp = (ManualTransmissionParams *)ParamsOf(t->pvtpParams, C_ManualTransmissionParams);
        TransmissionGear *g;
        float total, el;
        if (!mp || mp->atgGears.count <= 0) return 0;
        if (t->iGear < 0) t->iGear = 0;
        if (t->iGear >= mp->atgGears.count) t->iGear = mp->atgGears.count - 1;
        if (t->iTargetGear < 0 || t->iTargetGear >= mp->atgGears.count) t->iTargetGear = t->iGear;
        if (t->fShiftTimer > 0) {
            /* clutch pressed, gear changed, clutch released */
            total = Max(0.01f, mp->fClutchPressDuration + mp->fGearShiftDuration + mp->fClutchReleaseDuration);
            el = total - t->fShiftTimer;
            if (el < mp->fClutchPressDuration) *clutch = 1 - el / Max(mp->fClutchPressDuration, 0.001f);
            else if (el < mp->fClutchPressDuration + mp->fGearShiftDuration) *clutch = 0;
            else *clutch = Min(1, (el - mp->fClutchPressDuration - mp->fGearShiftDuration) / Max(mp->fClutchReleaseDuration, 0.001f));
            if (el >= mp->fClutchPressDuration) t->iGear = t->iTargetGear;
            *clutch = Clamp(*clutch, 0, 1);
        }
        g = &((TransmissionGear *)mp->atgGears.data)[t->iGear];
        return Abs(g->fGearRatio) * (mp->fFinalDriveRatio > 0 ? mp->fFinalDriveRatio : 1.0f);
    }
    return t->fRatio;
}

/* the manual transmission shifts up or down by the engine speed */
static void Trans_Update(Transmission *t, float rpm, float dt)
{
    ManualTransmissionParams *mp = (ManualTransmissionParams *)ParamsOf(t->pvtpParams, C_ManualTransmissionParams);
    if (!IsA(t, C_ManualTransmission) || !mp || mp->atgGears.count <= 0) return;
    if (t->fShiftTimer > 0) {
        t->fShiftTimer -= dt;
        if (t->fShiftTimer < 0) t->fShiftTimer = 0;
        return;
    }
    {
        TransmissionGear *g = &((TransmissionGear *)mp->atgGears.data)[t->iGear];
        int to = t->iGear;
        if (rpm > g->fUpShiftRPM && t->iGear + 1 < mp->atgGears.count) to = t->iGear + 1;
        else if (rpm < g->fDownShiftRPM && t->iGear > 0) to = t->iGear - 1;
        if (to != t->iGear) {
            t->iTargetGear = to;
            t->fShiftTimer = Max(0.01f, mp->fClutchPressDuration + mp->fGearShiftDuration + mp->fClutchReleaseDuration);
        }
    }
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the ground propulsion: engine, transmission, drive and brakes of the wheels                                      */
/* ---------------------------------------------------------------------------------------------------------------- */

static void Prop_CollectWheels(Propulsion *pr, GroundPropulsionParams *pp)
{
    StackArr *parts = VehParts(pr->penOwner);
    pr->nWheels = 0;
    for (s32 i = 0; i < parts->count && pr->nWheels < MAX_WHEELS; i++) {
        Wheel *w = (Wheel *)VehPartAt(pr->penOwner, i);
        if (!IsA(w, C_Wheel)) continue;
        /* SS4: vpp_aidPropulsorsParts lists the propulsors; empty: all the wheels */
        if (pp->aidPropulsorsParts.count > 0 && !ArrHasIdent(&pp->aidPropulsorsParts, w->p.idPartName)) continue;
        w->pvpPropulsion = pr;
        pr->apWheels[pr->nWheels++] = w;
    }
}

static void Prop_Init(Propulsion *pr)
{
    GroundPropulsionParams *pp;
    void *veh = pr->penOwner;
    ResourceReady(pr->pvppParams);
    pp = PROP_PARAMS(pr);
    if (!pp) return;
    Prop_CollectWheels(pr, pp);
    /* the engine part (vpp_idEnginePart; else the first CICEngine) */
    pr->pveEngine = VehPart(veh, pp->idEnginePart, C_ICEngine);
    if (!pr->pveEngine) {
        StackArr *parts = VehParts(veh);
        for (s32 i = 0; i < parts->count; i++)
            if (IsA(VehPartAt(veh, i), C_ICEngine)) { pr->pveEngine = VehPartAt(veh, i); break; }
    }
    if (pr->pveEngine) ((Engine *)pr->pveEngine)->pvpPropulsion = pr;
    /* the transmission */
    if (pp->pvtpTransmissionParams) {
        Transmission *t = (Transmission *)CreateFromParams(pp->pvtpTransmissionParams);
        if (t) {
            t->penOwner = veh;
            t->pvpPropulsion = pr;
            PtrSet(&t->pvtpParams, pp->pvtpTransmissionParams);
            pr->pvtTransmission = t;
        }
    }
    pr->fTurboCapacity = 1;
    pr->iDirection = 1;
    pr->bRunning = S32(veh, B->OFF_TurnedOn) != 0;
}

static void Prop_Deinit(Propulsion *pr)
{
    if (pr->pvtTransmission) { DeleteObject(pr->pvtTransmission); pr->pvtTransmission = 0; }
    pr->pveEngine = 0;
    pr->nWheels = 0;
}
static void Done_Propulsion(void *o)
{
    Propulsion *pr = (Propulsion *)o;
    if (pr->pvtTransmission) { DeleteObject(pr->pvtTransmission); pr->pvtTransmission = 0; }
    PtrClear(&pr->pvppParams);
}

/* the engine's torque [Nm] at rpm for a throttle 0..1 (no engine part: a plain 400 Nm motor) */
static float EngineTorque(ICEngineParams *ep, float rpm, float throttle)
{
    float t;
    if (!ep) return throttle * 400.0f;
    t = GraphValue(ep->pgrTorque, rpm, 400.0f);
    if (!IsFinite(t) || rpm >= ep->fMaxSpeed) t = 0;                /* the rev limiter */
    return throttle * Max(t, 0);
}

static void Prop_Step(Propulsion *pr)
{
    void *veh = pr->penOwner;
    GroundPropulsionParams *pp = PROP_PARAMS(pr);
    Behavior *b = VehBehavior(veh);
    Engine *e = (Engine *)pr->pveEngine;
    ICEngineParams *ep = e ? (ICEngineParams *)ParamsOf(ResourceReady(e->p.pvppPartParams), C_ICEngineParams) : 0;
    Transmission *t = (Transmission *)pr->pvtTransmission;
    TransmissionParams *tp = t ? (TransmissionParams *)t->pvtpParams : 0;
    BodyState bs;
    float dt, cmd, throttle, brake = 0, ratio, implicitRatio, r0 = 0.5f, clutch = 1, eff, wheelOmega = 0, rpm, torque;
    float minRpm, maxRpm, maxFwd, maxRev, turboTorque = 0;
    int nDriving = 0, dir;

    if (!pp || !b || b->wvpmActivePhysicsModel == PM_NONE || !GetBody(veh, &bs)) return;
    dt = StepDelta(veh);
    pr->fForwardVelocity = bs.fwd;
    minRpm = ep ? Max(ep->fMinSpeed, 100.0f) : 800.0f;
    maxRpm = ep ? Max(ep->fMaxSpeed, minRpm + 100.0f) : 6000.0f;
    maxFwd = VehicleMaxVelocity(veh);
    maxRev = pp->fMaxReverseVelocity > 0.1f ? pp->fMaxReverseVelocity : 10.0f;

    /* the desired driving ratio: against the motion it brakes, from a standstill it drives that way. It runs while
       the vehicle is turned on (Fusion turns it on when a rider takes its operator seat), and while its own AI drives
       it (no rider: SS4's AI rider would turn it on), unless the vehicle's TurnOff turned it off */
    {
        int op = HandleToPtr(U32(veh, B->OFF_Operator)) != 0, running;
        if (op && !pr->bHadOperator) pr->bTurnedOff = 0;      /* a rider got on: SS4 turns its vehicle on */
        pr->bHadOperator = op;
        running = pr->bRunning || ((op || b->bAIDriving) && !pr->bTurnedOff);
        pr->bRunningNow = running;
        cmd = running ? b->fDesiredDrivingRatio : 0;
        if (!running) brake = 0.3f;
    }
    dir = pr->iDirection ? pr->iDirection : 1;
    if (cmd > 0.05f) {
        if (bs.fwd < -0.5f) { brake = cmd; cmd = 0; } else dir = 1;
    } else if (cmd < -0.05f) {
        if (bs.fwd > 0.5f) { brake = -cmd; cmd = 0; } else dir = -1;
    } else {
        cmd = 0;
    }
    pr->iDirection = dir;
    /* the throttle, with SS4's press and release times */
    {
        float target = Abs(cmd);
        float up = pp->fThrottlePressDuration > 0.001f ? dt / pp->fThrottlePressDuration : 1;
        float dn = pp->fThrottleReleaseDuration > 0.001f ? dt / pp->fThrottleReleaseDuration : 1;
        if (target > pr->fThrottle) pr->fThrottle = Min(target, pr->fThrottle + up);
        else pr->fThrottle = Max(target, pr->fThrottle - dn);
    }
    throttle = pr->fThrottle;
    pr->fBrake = brake;

    /* the driving wheels' speed */
    for (s32 i = 0; i < pr->nWheels; i++) {
        Wheel *w = pr->apWheels[i];
        if (!w->bDriving) continue;
        if (!nDriving) r0 = w->fRadius;
        nDriving++;
        wheelOmega += Abs(bs.fwd) / Max(w->fRadius, 0.05f);
    }
    if (nDriving) wheelOmega /= (float)nDriving;
    /* the gear ratio: the transmission's; a simple transmission (and none) has one ratio, so that the engine reaches
       its max speed at the vehicle's max velocity */
    implicitRatio = (maxRpm * (2 * PI_F / 60.0f)) * r0 / Max(maxFwd, 1.0f);
    if (t && IsA(t, C_SimpleTransmission)) t->fRatio = implicitRatio;
    ratio = t ? Trans_Ratio(t, &clutch) : 0;
    if (!(ratio > 0) || !IsFinite(ratio)) { ratio = implicitRatio; clutch = 1; }
    eff = tp ? Clamp(tp->fTransmissionEfficiency, 0.01f, 1.0f) : 1.0f;
    /* the engine speed: through the gears, or its own while it idles or the clutch slips */
    rpm = wheelOmega * ratio * (60.0f / (2 * PI_F));
    if (rpm < minRpm || clutch < 1) {
        float free = (e && e->fRPM > 0) ? e->fRPM : minRpm, inertia = ep ? Max(ep->fMomentOfInertia, 0.01f) : 1.0f;
        float tq = EngineTorque(ep, free, throttle) - (ep ? ep->fBrakingTorque : 50.0f);
        free = Clamp(free + tq / inertia * dt * (60.0f / (2 * PI_F)), minRpm, maxRpm);
        rpm = clutch < 1 ? free + (Max(rpm, minRpm) - free) * clutch : Max(rpm, minRpm);
    }
    torque = EngineTorque(ep, rpm, throttle) * ratio * eff * clutch;
    if (e) { e->fRPM = rpm; e->fTorque = torque; }
    if (t) Trans_Update(t, rpm, dt);

    /* SS4's turbo: extra torque while its capacity lasts */
    pr->bTurboActive = 0;
    if (pp->bEnableTurbo && b->bTurbo && throttle > 0.1f && pp->fTurboTorque > 0 &&
        (pp->bInfiniteTurbo || !pr->bTurboDepleted) &&
        Abs(bs.fwd) < maxFwd * Max(pp->fTurboMaxAllowedVelocityMultiplier, 0.01f)) {
        turboTorque = pp->fTurboTorque;
        pr->bTurboActive = 1;
        if (!pp->bInfiniteTurbo && pp->fTurboDuration > 0) {
            pr->fTurboCapacity = Max(0, pr->fTurboCapacity - dt / pp->fTurboDuration);
            if (pr->fTurboCapacity <= 0) pr->bTurboDepleted = 1;
        }
    } else {
        /* it recharges while it is not used; used up, it works again once full */
        pr->fTurboCapacity = pp->fTurboRechargeDuration > 0 ? Min(1, pr->fTurboCapacity + dt / pp->fTurboRechargeDuration) : 1;
        if (pr->fTurboCapacity >= 1) pr->bTurboDepleted = 0;
    }
    /* the speed limits: forward the vehicle's vp_fMaxVelocity (more with the turbo), backward vpp_fMaxReverseVelocity */
    {
        float limit = dir > 0 ? maxFwd * (pr->bTurboActive ? Max(pp->fTurboMaxAllowedVelocityMultiplier, 1.0f) : 1.0f) : maxRev;
        float v = dir > 0 ? bs.fwd : -bs.fwd;
        if (v > limit) torque = turboTorque = 0;
        else if (v > limit * 0.9f) torque *= (limit - v) / (limit * 0.1f);
    }
    /* to the wheels: drive torque, brakes, handbrake (rear wheels) and engine braking (driving wheels) */
    for (s32 i = 0; i < pr->nWheels; i++) {
        Wheel *w = pr->apWheels[i];
        WheelParams *wp = (WheelParams *)ParamsOf(w->p.pvppPartParams, C_WheelParams);
        float bt = brake * (wp ? wp->fMaxBrakingTorque : 1500.0f);
        if (b->bHandbrake && !w->bFront) bt += pp->fHandbrakingTorque;
        w->fDriveTorque = (w->bDriving && nDriving && bt <= 0) ? dir * (torque + turboTorque) / (float)nDriving : 0;
        if (w->bDriving && throttle < 0.05f && bt <= 0 && Abs(bs.fwd) > 1.0f && clutch > 0.5f)
            bt = ((ep ? ep->fBrakingTorque : 0) * ratio + pp->fEngineBrakingTorque) / (float)(nDriving ? nDriving : 1);
        w->fBrakeTorque = Max(bt, 0);
    }
    /* into the physics */
    if (b->wvpmActivePhysicsModel == PM_RAYCAST) {
        void *j = b->pjoVehicleJoint;
        StackArr *fwdAbs = (StackArr *)AT(j, B->OFF_RvForwardAbs);
        for (s32 i = 0; i < pr->nWheels; i++) {
            Wheel *w = pr->apWheels[i];
            u8 *wi = WheelInfoOf(b, w);
            float r = Max(w->fRadius, 0.05f);
            if (!wi) continue;
            /* the joint pushes along its own forward of each wheel: against the vehicle's, the force turns around */
            if (fwdAbs->data && w->iWheelIndex < fwdAbs->count) {
                V3 f = ((V3 *)fwdAbs->data)[w->iWheelIndex];
                float d = -Dot(f, bs.back);
                if (IsFinite(d) && Abs(d) > 0.3f) w->fForwardSign = d > 0 ? 1.0f : -1.0f;
            }
            F32(wi, B->OFF_WiEngineForce) = w->fForwardSign * w->fDriveTorque / r;
            F32(wi, B->OFF_WiBrakingForce) = w->fBrakeTorque / r;
        }
    } else if (b->wvpmActivePhysicsModel == PM_SOLVER) {
        /* the wheel joint's drive motor turns the wheel at the speed the engine allows, with the torque it has; the
           brakes hold it; its drive axis is the joint's second axis (forward rolling turns about the vehicle's left) */
        float omegaMax = maxRpm * (2 * PI_F / 60.0f) / ratio;
        for (s32 i = 0; i < pr->nWheels; i++) {
            Wheel *w = pr->apWheels[i];
            u8 *lim;
            float s;
            if (!w->pjoWheelJoint) continue;
            lim = AT(w->pjoWheelJoint, B->OFF_DriveLimit);
            s = ((V3 *)AT(w->pjoWheelJoint, B->OFF_WjAxes))[1].x > 0 ? -1.0f : 1.0f;
            if (w->fBrakeTorque > 0) {
                F32(lim, B->OFF_LimVelocity) = 0;
                F32(lim, B->OFF_LimFmax) = w->fBrakeTorque;
            } else if (Abs(w->fDriveTorque) > 1e-3f) {
                F32(lim, B->OFF_LimVelocity) = s * Sign(w->fDriveTorque) * omegaMax;
                F32(lim, B->OFF_LimFmax) = Abs(w->fDriveTorque);
            } else {
                F32(lim, B->OFF_LimVelocity) = 0;
                F32(lim, B->OFF_LimFmax) = 0;
            }
        }
    }
}

static void Prop_vInit(void *o)    { Prop_Init((Propulsion *)o); }
static void Prop_vDeinit(void *o)  { Prop_Deinit((Propulsion *)o); }
static void Prop_vStep(void *o)    { Prop_Step((Propulsion *)o); }
static void Prop_SetRunning(Propulsion *pr, int on)
{
    pr->bRunning = on;
    pr->bTurnedOff = !on;
    if (pr->pveEngine) ((Engine *)pr->pveEngine)->bRunning = on;
}
static void Prop_vTurnOff(void *o) { Prop_SetRunning((Propulsion *)o, 0); }
static void Prop_vTurnOn(void *o)  { Prop_SetRunning((Propulsion *)o, 1); }

/* ---------------------------------------------------------------------------------------------------------------- */
/* the ground steering                                                                                              */
/* ---------------------------------------------------------------------------------------------------------------- */

static void Steer_Init(Steering *st)
{
    GroundSteeringParams *sp;
    StackArr *parts = VehParts(st->penOwner);
    ResourceReady(st->pvspParams);
    sp = STEER_PARAMS(st);
    if (!sp) return;
    st->nWheels = 0;
    for (s32 i = 0; i < parts->count && st->nWheels < MAX_WHEELS; i++) {
        Wheel *w = (Wheel *)VehPartAt(st->penOwner, i);
        if (!IsA(w, C_Wheel)) continue;
        /* SS4: vsp_aidSteeringParts lists the steered wheels; empty: those with a steering bone */
        if (sp->aidSteeringParts.count > 0 ? ArrHasIdent(&sp->aidSteeringParts, w->p.idPartName) : IdentSet(w->idSteeringBone)) {
            w->bSteering = 1;
            w->pgsSteering = st;
            st->apWheels[st->nWheels++] = w;
        }
    }
}

/* a steered wheel's angle into the physics: the raycast joint's wheel, or the wheel joint's steering stops (its
   steering axis is its first axis: up, + turns left), turned with the torque given (below 0: the joint's own; 0: the
   joint's own, or 4000 N-m if it has none) */
static void ApplyWheelSteering(Behavior *b, Wheel *w, float a, float torque)
{
    u8 *wi;
    w->fSteeringAngle = a;
    wi = WheelInfoOf(b, w);
    if (wi) {
        F32(wi, B->OFF_WiSteering) = a;
    } else if (b && b->wvpmActivePhysicsModel == PM_SOLVER && w->pjoWheelJoint) {
        u8 *lim = AT(w->pjoWheelJoint, B->OFF_SteerLimit);
        float s = ((V3 *)AT(w->pjoWheelJoint, B->OFF_WjAxes))[0].y < 0 ? -1.0f : 1.0f;
        F32(lim, B->OFF_LimLo) = s * a;
        F32(lim, B->OFF_LimHi) = s * a;
        if (torque > 0) F32(lim, B->OFF_LimFmax) = torque;
        else if (torque == 0 && !(F32(lim, B->OFF_LimFmax) > 1.0f)) F32(lim, B->OFF_LimFmax) = 4000.0f;
    }
}

static void Steer_Step(Steering *st)
{
    void *veh = st->penOwner;
    GroundSteeringParams *sp = STEER_PARAMS(st);
    Behavior *b = VehBehavior(veh);
    Propulsion *pr = VehPropulsion(veh);
    float dt, maxA, target, rate;
    if (!sp || !b || b->wvpmActivePhysicsModel == PM_NONE) return;
    dt = StepDelta(veh);
    /* the max angle scaled by the ratio for the speed, approached at the wheels' steering speed */
    maxA = DEG2RAD(sp->fMaxSteeringAngle) * Clamp(GraphValue(sp->pgrMaxSteeringAngleRatio, Abs(b->fForwardVelocity), 1.0f), 0, 1);
    target = Clamp(b->fDesiredSteeringRatio, -1, 1) * maxA;
    rate = sp->fWheelSteeringSpeed > 0 ? DEG2RAD(sp->fWheelSteeringSpeed) * dt : 1e6f;
    st->fSteeringAngle += Clamp(target - st->fSteeringAngle, -rate, rate);
    if (!IsFinite(st->fSteeringAngle)) st->fSteeringAngle = 0;
    for (s32 i = 0; i < st->nWheels; i++) {
        Wheel *w = st->apWheels[i];
        float a = st->fSteeringAngle;
        /* Ackermann: every steered wheel aims at the same turning centre on the rear axle line (rear steered wheels
           turn the other way) */
        if (pr && pr->fWheelbaseDistance > 0.1f && Abs(a) > 1e-4f) {
            float R = pr->fWheelbaseDistance / Tan(a);                 /* > 0: turning left, the centre at x = -R */
            float zi = -w->vRelPosition.z - pr->fRearAxleDistance, d = w->vRelPosition.x + R;
            a = Abs(d) < 1e-3f ? Sign(a) * 0.5f * PI_F : Atan(zi / d);
        }
        ApplyWheelSteering(b, w, a, sp->fWheelSteeringTorque > 0 ? sp->fWheelSteeringTorque : -1);
    }
}

static void Steer_vInit(void *o)   { Steer_Init((Steering *)o); }
static void Steer_vDeinit(void *o) { ((Steering *)o)->nWheels = 0; }
static void Steer_vStep(void *o)   { Steer_Step((Steering *)o); }

/* ---------------------------------------------------------------------------------------------------------------- */
/* two-wheelers: SS4's CTwoWheelVehicleSteering and CTwoWheeledVehicleBehavior                                      */
/*                                                                                                                  */
/* Fusion's raycast vehicle joint balances a vehicle of exactly 2 wheels by itself: in every physics step it turns  */
/* the chassis about its back axis so that its banking approaches jo_fDesiredLeaningAngle (0: upright), at most at   */
/* jo_fLeaningVelocity (180 deg/s). SS4's two-wheel steering turns its bike the same way toward the lean it works    */
/* out (into the turns, the idling lean at a standstill): here it sets that joint's desired lean and leaning speed, */
/* and without the joint (physics model Solver) turns the body like the joint would. SS4's two-wheeled behavior      */
/* keeps the balance or lets the bike fall over, steers a bike its rider left at speed to one side, and turns it in  */
/* the air to fly nose first (fly balancing).                                                                       */
/* ---------------------------------------------------------------------------------------------------------------- */

#define TW_CASTER     DEG2RAD(10.0f)   /* SS4's two-wheel steering: the caster angle of the fork */
#define TW_IDLE_SPEED 5.0f             /* below it [m/s] the idling lean */
#define TW_IDLE_LEAN  10.0f            /* [deg] SS4's steering's (vbp_fIdlingLeaningAngle's default) */
#define SS4_STEP_RATE 60.0f            /* SS4's steering speeds up by its acceleration once per physics step: this many a second */
#define G_EARTH       9.81f


static int TwRandomSide(u32 *seed)
{
    *seed = *seed * 1103515245u + 12345u;
    return ((*seed >> 16) & 1) ? 1 : -1;
}

/* the raycast vehicle joint of exactly 2 wheels of a mechanism (it balances), 0: none */
static void *TwoWheelJoint(void *mch)
{
    void *j = mch ? FindJointOfType(mch, TypeOf(B->rvaTS_RaycastVehicleJoint)) : 0;
    return (j && WheelInfos(j)->count == 2) ? j : 0;
}

/* no wheel touches the ground (the raycast joint's wheels; without that joint this cannot tell: 0) */
static int TwInAir(void *joint)
{
    StackArr *a;
    if (!joint) return 0;
    a = WheelInfos(joint);
    for (s32 i = 0; i < a->count; i++)
        if (S32(WheelInfo(joint, i), B->OFF_WiRaycast + B->OFF_WriInContact)) return 0;
    return a->count > 0;
}

/* the body the joint turns (its chassis), else the vehicle's */
static void *TwBody(void *veh, void *joint)
{
    void *body = joint ? PTR(joint, B->OFF_JointSrc) : 0;
    return body ? body : PTR(veh, B->OFF_Body);
}

/* the gravity on it [m/s^2]: 9.81 times the body's multiplier */
static float TwGravity(void *body)
{
    float m = body ? F32(body, B->OFF_BodyGravity) : 1.0f;
    return G_EARTH * ((IsFinite(m) && m > 0.01f) ? m : 1.0f);
}

/* the height of the chassis' centre over the ground (SS4: of the centre of mass over the bottom of the vehicle):
   from the raycast joint's wheels (connection points, directions, suspension lengths, radii, in the body's space),
   else 0.7 m */
static float TwCentreHeight(void *joint)
{
    StackArr *a = joint ? WheelInfos(joint) : 0;
    float h = 0;
    s32 n = 0;
    for (s32 i = 0; a && i < a->count; i++) {
        u8 *wi = WheelInfo(joint, i);
        V3 c = *(V3 *)AT(wi, B->OFF_WiConnection), d = *(V3 *)AT(wi, B->OFF_WiDirection);
        int contact = S32(wi, B->OFF_WiRaycast + B->OFF_WriInContact) != 0;
        float len = contact ? F32(wi, B->OFF_WiRaycast + B->OFF_WriSuspLength) : F32(wi, B->OFF_WiRestLength);
        float bottom = c.y + d.y * len - F32(wi, B->OFF_WiRadius);     /* the wheel's centre, then its radius down */
        if (IsFinite(bottom)) { h -= bottom; n++; }
    }
    h = n ? h / (float)n : 0.7f;
    return (IsFinite(h) && h > 0.2f) ? h : 0.7f;
}

/* turns the body about its back axis at rate [rad/s], the rest of its turning kept (as the raycast joint does it) */
static void SetRollRate(void *body, V3 back, float rate)
{
    V3 w = BodyAngVel(body);
    float c = rate - Dot(w, back);
    w.x += c * back.x; w.y += c * back.y; w.z += c * back.z;
    SetBodyAngVel(body, w);
}

/* SS4's damping toward a target: x = target - e^(-factor dt) (target - x), the 'in' factor while x comes back
   toward 0 (the lean: on the same side as the target and no farther out; the steering: the target on x's inner
   side), else the 'out' factor; a factor of 0 or less: the target at once */
static float DampToward(float x, float target, float outFactor, float inFactor, int lean, float dt)
{
    int in = lean ? ((x >= 0 && x >= target && target >= 0) || (x <= 0 && target >= x && target <= 0))
                  : ((x >= 0 && x >= target) || (x <= 0 && target >= x));
    float f = in ? inFactor : outFactor, r;
    if (!(f > 0) || !IsFinite(f)) return target;
    r = target - Exp(-f * dt) * (target - x);
    return IsFinite(r) ? r : target;
}

/* the wheel joint's wheel body's position (solver) */
static int WheelBodyPos(Wheel *w, void *chassis, V3 *p)
{
    void *j = w ? w->pjoWheelJoint : 0, *bd;
    if (!j) return 0;
    bd = PTR(j, B->OFF_JointDst);
    if (!bd || bd == chassis) bd = PTR(j, B->OFF_JointSrc);
    if (!bd || bd == chassis) return 0;
    *p = *(V3 *)AT(bd, B->OFF_AbsPlacement + 16);
    return 1;
}

/* ---- the two-wheel steering ---- */

static void TWS_Init(TwoWheelSteering *s)
{
    void *veh = s->penOwner;
    StackArr *parts = VehParts(veh);
    TwoWheelSteeringParams *sp;
    ResourceReady(s->pvspParams);
    sp = TWS_PARAMS(s);
    s->pvwFrontWheel = s->pvwRearWheel = 0;
    if (!sp) return;
    /* the wheel parts it names (SS4 reports a missing one, and then does not steer) */
    if (IdentSet(sp->idFrontWheel)) {
        s->pvwFrontWheel = (Wheel *)VehPart(veh, sp->idFrontWheel, C_Wheel);
        if (!s->pvwFrontWheel) LogVehicleName(veh, L"CTwoWheelVehicleSteering can't find its front wheel part \"", sp->idFrontWheel, L"\"");
    }
    if (IdentSet(sp->idRearWheel)) {
        s->pvwRearWheel = (Wheel *)VehPart(veh, sp->idRearWheel, C_Wheel);
        if (!s->pvwRearWheel) LogVehicleName(veh, L"CTwoWheelVehicleSteering can't find its back wheel part \"", sp->idRearWheel, L"\"");
    }
    /* none named: the wheel with a steering bone (else the first wheel) is the front one, the next one the rear */
    if (!IdentSet(sp->idFrontWheel)) {
        for (s32 i = 0; i < parts->count && !s->pvwFrontWheel; i++) {
            Wheel *w = (Wheel *)VehPartAt(veh, i);
            if (IsA(w, C_Wheel) && w != s->pvwRearWheel && IdentSet(w->idSteeringBone)) s->pvwFrontWheel = w;
        }
        for (s32 i = 0; i < parts->count && !s->pvwFrontWheel; i++) {
            Wheel *w = (Wheel *)VehPartAt(veh, i);
            if (IsA(w, C_Wheel) && w != s->pvwRearWheel) s->pvwFrontWheel = w;
        }
    }
    if (!IdentSet(sp->idRearWheel))
        for (s32 i = 0; i < parts->count && !s->pvwRearWheel; i++) {
            Wheel *w = (Wheel *)VehPartAt(veh, i);
            if (IsA(w, C_Wheel) && w != s->pvwFrontWheel) s->pvwRearWheel = w;
        }
    /* the front wheel is the steered one */
    if (s->pvwFrontWheel) {
        s->pvwFrontWheel->bSteering = 1;
        s->pvwFrontWheel->pgsSteering = s;
    }
}

/* the raycast joint's own lean values, kept before it sets them and put back when it is gone */
static void TWS_TouchJoint(TwoWheelSteering *s, void *joint, void *mch)
{
    if (s->pjoTouched == joint && s->pmchTouched == mch) return;
    s->pjoTouched = joint;
    s->pmchTouched = mch;
    s->fSavedLeaningVelocity = F32(joint, B->OFF_RvLeaningVelocity);
    s->fSavedDesiredLeaning = F32(joint, B->OFF_RvDesiredLeaning);
}
static void TWS_RestoreJoint(TwoWheelSteering *s)
{
    if (s->pjoTouched && PTR(s->penOwner, B->OFF_Mechanism) == s->pmchTouched) {
        F32(s->pjoTouched, B->OFF_RvLeaningVelocity) = s->fSavedLeaningVelocity;
        F32(s->pjoTouched, B->OFF_RvDesiredLeaning) = s->fSavedDesiredLeaning;
    }
    s->pjoTouched = s->pmchTouched = 0;
}

/* the distance between its wheels: the raycast joint's connection points, or the wheel bodies; else 1.4 m */
static float TwWheelbase(TwoWheelSteering *s, void *joint, void *chassis)
{
    float L = 0;
    V3 a, c;
    if (joint) {
        a = *(V3 *)AT(WheelInfo(joint, 0), B->OFF_WiConnection);
        c = *(V3 *)AT(WheelInfo(joint, 1), B->OFF_WiConnection);
        a.x -= c.x; a.y -= c.y; a.z -= c.z;
        L = Len(a);
    } else if (WheelBodyPos(s->pvwFrontWheel, chassis, &a) && WheelBodyPos(s->pvwRearWheel, chassis, &c)) {
        a.x -= c.x; a.y -= c.y; a.z -= c.z;
        L = Len(a);
    }
    return (IsFinite(L) && L > 0.3f) ? L : 1.4f;
}

/* half the width of the wider tire (SS4: the radius of the tire's crown): its wheels' params, else the joint's */
static float TwTireHalfWidth(TwoWheelSteering *s, void *joint)
{
    Wheel *ws[2] = { s->pvwFrontWheel, s->pvwRearWheel };
    float w = 0;
    for (int i = 0; i < 2; i++) {
        WheelParams *p = ws[i] ? (WheelParams *)ParamsOf(ws[i]->p.pvppPartParams, C_WheelParams) : 0;
        if (p && p->fWidth > w) w = p->fWidth;
    }
    for (s32 i = 0; !(w > 0) && joint && i < 2; i++) w = Max(w, F32(WheelInfo(joint, i), B->OFF_WiWidth));
    return (IsFinite(w) && w > 0) ? 0.5f * w : 0.1f;
}

/* SS4's lean of a two-wheeler [rad, + left]: below 5 m/s the idling lean, fading out with the speed; in the air
   none; else the lean that balances its turn - tan = v^2 / (g R), the turning radius R = L cos(lean now) /
   (cos(caster 10 deg) steering angle) - taken over the tire's crown (half the tire width t) under the centre (at the
   height h): asin(t sin(that lean) / (h - t)), at most the max leaning angle */
static float TwLean(float v, float steer, float bank, float L, float g, float t, float h, float idle, int inAir, float maxLean)
{
    float x = 0, cb = Cos(bank), lean;
    if (Abs(v) < TW_IDLE_SPEED) return (1.0f - Abs(v) / TW_IDLE_SPEED) * idle;
    if (inAir) return 0;
    if (Abs(cb) > 1e-4f) x = v * v * Cos(TW_CASTER) * steer / (cb * L * g);
    if (!IsFinite(x)) x = 0;
    lean = Asin(Clamp(Sin(Atan(x)) * t / Max(h - t, 0.05f), -1, 1));
    maxLean = Abs(maxLean);
    return Clamp(lean, -maxLean, maxLean);
}

static void TWS_Step(TwoWheelSteering *s)
{
    void *veh = s->penOwner, *mch = PTR(veh, B->OFF_Mechanism), *joint, *body, *vp = PTR(veh, B->OFF_PuppetParams);
    TwoWheelSteeringParams *sp = TWS_PARAMS(s);
    Behavior *b = VehBehavior(veh);
    TwoWheeledBehavior *tw = VehTwoWheeled(veh);
    TwoWheeledBehaviorParams *tp = tw ? TW_PARAMS(tw) : 0;
    BodyState bs;
    float dt, v, input, maxA, target, diff, bank, pitch, idle;
    int inAir;
    if (!sp || !GetBody(veh, &bs)) return;
    dt = StepDelta(veh);
    if (dt <= 0) return;
    joint = TwoWheelJoint(mch);
    body = TwBody(veh, joint);
    v = bs.fwd;
    inAir = TwInAir(joint);

    /* the driver's steering, damped as SS4's vehicle damps it, by the vehicle's params' steering damping factors */
    input = b ? Clamp(b->fDesiredSteeringRatio, -1, 1) : 0;
    s->fSteeringRatio = DampToward(s->fSteeringRatio, input, vp ? F32(vp, B->OFF_SteerOutDamping) : 10.0f,
                                   vp ? F32(vp, B->OFF_SteerInDamping) : 10.0f, 0, dt);
    /* the steering angle: toward that times the max allowed angle for the speed; its speed changes by the steering
       (out) acceleration per SS4 step, up to the max steering speed, never past the target */
    maxA = GraphValue(sp->pgrMaxAllowedSteeringAngleRatio, Abs(v), 1.0f) * DEG2RAD(sp->fMaxSteeringAngle);
    if (!IsFinite(maxA)) maxA = 0;
    target = s->fSteeringRatio * maxA;
    diff = target - s->fSteeringAngle;
    if (Abs(diff) <= 0.01f) {
        s->fSteeringVelocity = 0;
        s->fSteeringAngle = target;
    } else {
        float maxSpeed = Abs(DEG2RAD(sp->fMaxSteeringSpeed));
        float acc = DEG2RAD(sp->fSteeringOutAcceleration) * dt * SS4_STEP_RATE;
        float vel = Clamp(s->fSteeringVelocity + (diff > 0 ? acc : -acc), -maxSpeed, maxSpeed);
        float a = s->fSteeringAngle + vel * dt;
        if (diff > 0 ? a > target : a < target) a = target;
        s->fSteeringVelocity = (a - s->fSteeringAngle) / dt;
        s->fSteeringAngle = a;
    }
    if (!IsFinite(s->fSteeringAngle)) s->fSteeringAngle = s->fSteeringVelocity = 0;
    if (s->pvwFrontWheel) ApplyWheelSteering(b, s->pvwFrontWheel, s->fSteeringAngle, 0);

    /* the lean, damped (out / in) */
    BankPitch(*(Q4 *)AT(body, B->OFF_AbsPlacement), &bank, &pitch);
    idle = DEG2RAD(tp ? tp->fIdlingLeaningAngle : TW_IDLE_LEAN);
    s->fLeanTarget = TwLean(v, s->fSteeringAngle, bank, TwWheelbase(s, joint, body), TwGravity(body),
                            TwTireHalfWidth(s, joint), TwCentreHeight(joint), idle, inAir, DEG2RAD(sp->fMaxLeaningAngle));
    s->fLeaningAngle = DampToward(s->fLeaningAngle, s->fLeanTarget, sp->fLeaningOutDampingFactor,
                                  sp->fLeaningInDampingFactor, 1, dt);
    /* toward it (unless the two-wheeled behavior let the balance go): at most the max leaning speed (0: the joint's
       own, 180 deg/s) */
    if (!tw || tw->bBalanceBanking) {
        float maxRate = sp->fMaxLeaningSpeed > 0 ? DEG2RAD(sp->fMaxLeaningSpeed) : 0;
        if (joint) {
            TWS_TouchJoint(s, joint, mch);
            F32(joint, B->OFF_RvDesiredLeaning) = s->fLeaningAngle;
            F32(joint, B->OFF_RvLeaningVelocity) = maxRate > 0 ? maxRate : s->fSavedLeaningVelocity;
        } else if (body && Abs(pitch) < DEG2RAD(45.0f)) {
            Q4 q = *(Q4 *)AT(body, B->OFF_AbsPlacement);
            V3 r, u, k;
            float lim = maxRate > 0 ? maxRate : PI_F;
            QuatAxes(q, &r, &u, &k);
            SetRollRate(body, k, Clamp((s->fLeaningAngle - bank) / dt, -lim, lim));
        }
    }
}

static void TWS_vInit(void *o)   { TWS_Init((TwoWheelSteering *)o); }
static void TWS_vDeinit(void *o)
{
    TwoWheelSteering *s = (TwoWheelSteering *)o;
    TWS_RestoreJoint(s);
    s->pvwFrontWheel = s->pvwRearWheel = 0;
}
static void TWS_vStep(void *o)   { TWS_Step((TwoWheelSteering *)o); }
static void Done_TwoWheelSteering(void *o) { PtrClear(&((TwoWheelSteering *)o)->pvspParams); }

/* ---- the two-wheeled behavior ---- */

/* the raycast joint's lean values back as they were (after a fall) */
static void TW_RestoreJoint(TwoWheeledBehavior *t)
{
    if (t->bJointTouched && t->pjoRaycast && PTR(t->penOwner, B->OFF_Mechanism) == t->pmchBound) {
        F32(t->pjoRaycast, B->OFF_RvLeaningVelocity) = t->fSavedLeaningVelocity;
        F32(t->pjoRaycast, B->OFF_RvDesiredLeaning) = t->fSavedDesiredLeaning;
    }
    t->bJointTouched = 0;
}
/* vb_pjoBalanceJoint (SS4 makes one, here the mechanism's if it has one): enabled while it balances */
static void TW_ApplyBalanceJoint(TwoWheeledBehavior *t)
{
    if (t->pjoBalanceJoint && PTR(t->penOwner, B->OFF_Mechanism) == t->pmchBound) {
        u32 *f = (u32 *)AT(t->pjoBalanceJoint, B->OFF_JointFlags);
        *f = t->bBalanceBanking ? (*f | 1u) : (*f & ~1u);
    }
}
static void TW_Unbind(TwoWheeledBehavior *t)
{
    TW_RestoreJoint(t);
    if (t->pjoBalanceJoint && PTR(t->penOwner, B->OFF_Mechanism) == t->pmchBound) {
        u32 *f = (u32 *)AT(t->pjoBalanceJoint, B->OFF_JointFlags);
        *f = t->bBalanceWasEnabled ? (*f | 1u) : (*f & ~1u);
    }
    t->pjoBalanceJoint = t->pjoRaycast = t->pmchBound = 0;
}
/* the mechanism's joints (SS4: makes its balance joint when the vehicle's model and physics are ready) */
static void TW_Bind(TwoWheeledBehavior *t)
{
    void *mch = PTR(t->penOwner, B->OFF_Mechanism);
    TW_Unbind(t);
    t->pmchBound = mch;
    if (!mch) return;
    t->pjoBalanceJoint = FindJointOfType(mch, TypeOf(B->rvaTS_BalanceJoint));
    if (t->pjoBalanceJoint) t->bBalanceWasEnabled = (U32(t->pjoBalanceJoint, B->OFF_JointFlags) & 1) != 0;
    t->pjoRaycast = TwoWheelJoint(mch);
    if (t->pjoRaycast) {
        t->fSavedLeaningVelocity = F32(t->pjoRaycast, B->OFF_RvLeaningVelocity);
        t->fSavedDesiredLeaning = F32(t->pjoRaycast, B->OFF_RvDesiredLeaning);
    }
    TW_ApplyBalanceJoint(t);
}

/* someone drives it: the player operating it, or its AI (the wheeled behavior had a driver in its last step) */
static int TwHasDriver(void *veh)
{
    Behavior *b = VehBehavior(veh);
    return HandleToPtr(U32(veh, B->OFF_Operator)) != 0 || (b && b->bHadDriver && b->fNoDriverTime <= 0);
}

/* SS4: turned off (its rider got off): at speed it steers to one side - away from where it drifts, at random if it
   does not - until it is slower than 1 m/s; at a standstill it is parked and keeps its balance */
static void TW_Left(TwoWheeledBehavior *t)
{
    BodyState bs;
    if (!GetBody(t->penOwner, &bs)) return;
    if (Abs(bs.fwd) > 0.1f) {
        float lat = Dot(bs.vel, bs.right);
        t->bShouldFallDown = 1;
        t->fSteerSide = lat > 0 ? 1.0f : lat < 0 ? -1.0f : (float)TwRandomSide(&t->uRandom);
    } else {
        t->bParked = 1;
        t->bBalanceBanking = 1;
    }
}
/* SS4: turned on (a rider got on): balanced, no longer parked */
static void TW_Entered(TwoWheeledBehavior *t)
{
    t->bParked = 0;
    t->bBalanceBanking = 1;
}
/* SS4: damaged (no longer parked): without a driver it loses its balance */
static void TW_Damaged(TwoWheeledBehavior *t)
{
    t->bParked = 0;
    if (!TwHasDriver(t->penOwner)) t->bBalanceBanking = 0;
}

/* no balance: it falls over to the side it leans to (upright: a random one), faster and faster like a pendulum of
   its centre's height - the raycast joint (which would hold it up) turns it so */
static void TW_Fall(TwoWheeledBehavior *t, float dt)
{
    void *j = t->pjoRaycast, *body = TwBody(t->penOwner, j);
    Q4 q;
    V3 r, u, k;
    float bank, pitch, a, rate;
    if (!j || !body || dt <= 0) return;
    q = *(Q4 *)AT(body, B->OFF_AbsPlacement);
    QuatAxes(q, &r, &u, &k);
    BankPitch(q, &bank, &pitch);
    if (!t->fFallSide)
        t->fFallSide = bank > DEG2RAD(0.5f) ? 1.0f : bank < -DEG2RAD(0.5f) ? -1.0f : (float)TwRandomSide(&t->uRandom);
    a = Clamp(bank * t->fFallSide, DEG2RAD(1.0f), 0.5f * PI_F);
    rate = Max(Dot(BodyAngVel(body), k) * t->fFallSide, 0) + TwGravity(body) / TwCentreHeight(j) * Sin(a) * dt;
    t->bJointTouched = 1;
    F32(j, B->OFF_RvDesiredLeaning) = t->fFallSide * 0.5f * PI_F;
    F32(j, B->OFF_RvLeaningVelocity) = Min(rate, 2 * PI_F);
}

/* SS4's fly balancing: in the air it turns (all of its turning replaced) toward flying nose first - its back
   against its velocity, which counts only when rising, upright - at most vbp_fFlyBalancingSpeed */
static void TW_FlyBalance(TwoWheeledBehavior *t, float maxRate, float dt)
{
    void *body = TwBody(t->penOwner, t->pjoRaycast);
    Q4 qc, qt, d;
    V3 v, k, r, u, ax, up = { 0, 1, 0 };
    float len, sn, ang;
    if (!body) return;
    qc = *(Q4 *)AT(body, B->OFF_AbsPlacement);
    v = *(V3 *)AT(body, B->OFF_BodyVelocity);
    if (v.y < 0) v.y = 0;
    k = Normalize(Scale(v, -1), &len);
    if (len < 0.1f) return;
    r = Normalize(Cross(up, k), &sn);
    if (sn < 1e-3f) return;                                      /* straight up: no heading */
    u = Cross(k, r);
    qt = QuatFromAxes(r, u, k);
    d = QuatMul(qt, QuatConj(qc));
    if (d.w < 0) { d.x = -d.x; d.y = -d.y; d.z = -d.z; d.w = -d.w; }
    ax.x = d.x; ax.y = d.y; ax.z = d.z;
    ax = Normalize(ax, &sn);
    ang = sn > 1e-6f ? 2 * Atan2(sn, d.w) : 0;
    SetBodyAngVel(body, Scale(ax, Min(ang / dt, Abs(maxRate))));
}

static void TW_Step(TwoWheeledBehavior *t)
{
    void *veh = t->penOwner;
    TwoWheeledBehaviorParams *p = TW_PARAMS(t);
    BodyState bs;
    float dt = StepDelta(veh);
    int op;
    if (!t->bInit || !GetBody(veh, &bs)) return;
    if (PTR(veh, B->OFF_Mechanism) != t->pmchBound) TW_Bind(t);
    /* SS4's vehicle turns off when its rider gets off and on when one gets on; Fusion's does not (and its own TurnOff
       and TurnOn do the same here): the player getting off or on */
    op = HandleToPtr(U32(veh, B->OFF_Operator)) != 0;
    if (op != t->bOperator) {
        if (op) TW_Entered(t); else TW_Left(t);
        t->bOperator = op;
    }
    /* damage: the vehicle's time of its last damage changed */
    {
        u64 tm = *(u64 *)AT(veh, B->OFF_LastDamage);
        if (t->bDamageTimeKnown && tm != t->tmLastDamage) TW_Damaged(t);
        t->tmLastDamage = tm;
        t->bDamageTimeKnown = 1;
    }
    /* slower than 1 m/s: no more steering to the side */
    if (t->bShouldFallDown && bs.fwd < 1.0f) t->bShouldFallDown = 0;
    /* in the air for more than 0.1 s: fly balancing */
    t->fAirTime = TwInAir(t->pjoRaycast) ? t->fAirTime + dt : 0;
    if (p && t->fAirTime > 0.1f && dt > 0) TW_FlyBalance(t, DEG2RAD(p->fFlyBalancingSpeed), dt);
    /* the balance */
    if (!t->bBalanceBanking) {
        TW_Fall(t, dt);
    } else if (t->bJointTouched) {
        TW_RestoreJoint(t);
        t->fFallSide = 0;
    }
    TW_ApplyBalanceJoint(t);
}

static void TW_vInit(void *o)
{
    TwoWheeledBehavior *t = (TwoWheeledBehavior *)o;
    StackArr *parts = VehParts(t->penOwner);
    ResourceReady(t->pvbpBehaviorParams);
    /* its first two wheel parts */
    t->pvwFirstWheel = t->pvwSecondWheel = 0;
    for (s32 i = 0; i < parts->count && !t->pvwSecondWheel; i++) {
        Wheel *w = (Wheel *)VehPartAt(t->penOwner, i);
        if (!IsA(w, C_Wheel)) continue;
        if (!t->pvwFirstWheel) t->pvwFirstWheel = w; else t->pvwSecondWheel = w;
    }
    if (!t->pvwSecondWheel) LogVehicle(t->penOwner, L"CTwoWheeledVehicleBehavior can't find two wheels");
    t->uRandom = (u32)(u64)t ^ 0x9e3779b9u;
    t->bOperator = HandleToPtr(U32(t->penOwner, B->OFF_Operator)) != 0;
    t->bInit = 1;
}
static void TW_vDeinit(void *o)
{
    TwoWheeledBehavior *t = (TwoWheeledBehavior *)o;
    TW_Unbind(t);
    t->pvwFirstWheel = t->pvwSecondWheel = 0;
    t->bInit = 0;
}
/* the vehicle's model and physics are ready */
static void TW_vActivate(void *o) { TW_Bind((TwoWheeledBehavior *)o); }
static void TW_vStep(void *o)     { TW_Step((TwoWheeledBehavior *)o); }
static void TW_vTurnOff(void *o)  { if (((TwoWheeledBehavior *)o)->bInit) TW_Left((TwoWheeledBehavior *)o); }
static void TW_vTurnOn(void *o)   { TW_Entered((TwoWheeledBehavior *)o); }
static void Done_TwoWheeledBehavior(void *o) { PtrClear(&((TwoWheeledBehavior *)o)->pvbpBehaviorParams); }

/* the base behavior's answers to the calls it does not take: the chained value through, a speed multiplier of 1 */
__asm__(".text\n.globl BehPass8\nBehPass8:\n\tmovl %r8d, %eax\n\tret\n");
__asm__(".text\n.globl BehOne15\nBehOne15:\n\tmovl $0x3f800000, %eax\n\tmovd %eax, %xmm0\n\tret\n");
extern void BehPass8(void);
extern void BehOne15(void);

/* ---------------------------------------------------------------------------------------------------------------- */
/* the parts: wheels, suspensions, engine                                                                           */
/* ---------------------------------------------------------------------------------------------------------------- */

static void Part_InitFrom(Part *p, PartProps *props)
{
    p->idPartName = props->idPartName ? props->idPartName : IdentEmpty();
    PtrSet(&p->pvppPartParams, props->pvppPartParams);
    ResourceReady(p->pvppPartParams);
}

static void Wheel_vInit(void *o, void *props)
{
    Wheel *w = (Wheel *)o;
    WheelProps *wp = (WheelProps *)props;
    Part_InitFrom(&w->p, &wp->p);
    if (!IsA(wp, C_WheelProps)) return;
    w->idBone = wp->idBone ? wp->idBone : IdentEmpty();
    w->idSteeringBone = wp->idSteeringBone ? wp->idSteeringBone : IdentEmpty();
    w->bDriving = wp->bDriving != 0;
    /* its look: the program's CWheelAdjuster turns the wheel bone and the steering bone, moves the suspension bone */
    if (IdentSet(w->idBone) || IdentSet(w->idSteeringBone)) {
        void *h = NewMotionHandler(1);
        if (h) {
            PTR(h, B->OFF_WaBone) = (void *)w->idBone;
            PTR(h, B->OFF_WaSteeringBone) = (void *)w->idSteeringBone;
            w->pwaAdjuster = h;
        }
    }
}

static void Wheel_vDeinit(void *o)
{
    Wheel *w = (Wheel *)o;
    if (w->pwaAdjuster) {
        if (w->bAttached) DetachHandler(w->p.penOwner, w->pwaAdjuster);
        DeleteMotionHandler(w->pwaAdjuster, 1);
        w->pwaAdjuster = 0;
        w->bAttached = 0;
    }
}
/* destruction without a deinit first: no access to the vehicle */
static void Done_Wheel(void *o)
{
    Wheel *w = (Wheel *)o;
    if (w->pwaAdjuster) { DeleteMotionHandler(w->pwaAdjuster, 1); w->pwaAdjuster = 0; }
}
/* the vehicle's model is ready */
static void Wheel_vActivate(void *o)
{
    Wheel *w = (Wheel *)o;
    if (w->pwaAdjuster) w->bAttached = AttachHandler(w->p.penOwner, w->pwaAdjuster) || w->bAttached;
}

/* the wheel's look: with the raycast joint it rolls with the vehicle's speed (slowing down in the air), steers and
   moves with its suspension; the solver's wheel bodies move their bones themselves */
static void Wheel_vStep(void *o)
{
    Wheel *w = (Wheel *)o;
    void *veh = w->p.penOwner;
    Behavior *b = VehBehavior(veh);
    V3 *ang, *pos;
    u8 *wi;
    float dt;
    if (!w->pwaAdjuster || !b) return;
    if (!w->bAttached) w->bAttached = AttachHandler(veh, w->pwaAdjuster);
    ang = (V3 *)AT(w->pwaAdjuster, B->OFF_WaAngle);
    pos = (V3 *)AT(w->pwaAdjuster, B->OFF_WaPosition);
    wi = WheelInfoOf(b, w);
    if (!wi) {
        ang->x = ang->y = 0;
        pos->y = 0;
        return;
    }
    dt = StepDelta(veh);
    {
        int contact = S32(wi, B->OFF_WiRaycast + B->OFF_WriInContact) != 0;
        float len = contact ? F32(wi, B->OFF_WiRaycast + B->OFF_WriSuspLength) : F32(wi, B->OFF_WiRestLength);
        if (contact) w->fSpinVelocity = b->fForwardVelocity / Max(w->fRadius, 0.05f);
        else w->fSpinVelocity *= 0.99f;
        if (!IsFinite(w->fSpinVelocity)) w->fSpinVelocity = 0;
        w->fSpin = WrapAngle(w->fSpin + w->fSpinVelocity * dt);
        ang->x = F32(wi, B->OFF_WiSteering);              /* heading of the steering bone: + left */
        ang->y = -w->fSpin;                               /* pitch of the wheel bone: rolling forward */
        /* the suspension bone: up when the suspension is shorter than where the model has the wheel (in the air it
           is at its rest length); in the model's lengths */
        pos->y = IsFinite(len) ? Clamp((w->fModelSuspLength - len) / Max(w->fStretch, 0.01f), -2, 2) : 0;
    }
}

static void Susp_vInit(void *o, void *props)
{
    Suspension *s = (Suspension *)o;
    SuspensionProps *sp = (SuspensionProps *)props;
    Part_InitFrom(&s->p, &sp->p);
    if (!IsA(sp, C_TelescopicSuspensionProps)) return;
    s->idSuspendedPart = sp->idSuspendedPart ? sp->idSuspendedPart : IdentEmpty();
    s->idSuspensionBone = sp->idSuspensionBone ? sp->idSuspensionBone : IdentEmpty();
    s->fHardpointOffset = sp->fHardpointOffset;
}

static void Engine_vInit(void *o, void *props)
{
    Engine *e = (Engine *)o;
    Part_InitFrom(&e->p, (PartProps *)props);
    e->bRunning = S32(e->p.penOwner, B->OFF_TurnedOn) != 0;
}

/* the part properties create their parts (CVehiclePartProperties vtable slot 2) and the params their objects
   (slot 19): the vehicle uses what they return without a check, so they always return one */
static void *Create(int cls)
{
    void *obj = Alloc(g_cls[cls].size, g_typeSlot[cls]);
    if (obj) Obj_Construct(cls, obj);
    return obj;
}
static void *WheelProps_vCreate(void *props)  { (void)props; return Create(C_Wheel); }
static void *SuspProps_vCreate(void *props)   { (void)props; return Create(C_TelescopicSuspension); }
static void *EngineProps_vCreate(void *props) { (void)props; return Create(C_ICEngine); }
static void *WheeledParams_vCreate(void *p)   { (void)p; return Create(C_WheeledBehavior); }
static void *PropParams_vCreate(void *p)      { (void)p; return Create(C_GroundPropulsion); }
static void *SteerParams_vCreate(void *p)     { (void)p; return Create(C_GroundSteering); }
static void *SimpleTrans_vCreate(void *p)     { (void)p; return Create(C_SimpleTransmission); }
static void *ManualTrans_vCreate(void *p)     { (void)p; return Create(C_ManualTransmission); }
static void *TwoWheeledParams_vCreate(void *p) { (void)p; return Create(C_TwoWheeledBehavior); }
static void *TwoWheelSteerParams_vCreate(void *p) { (void)p; return Create(C_TwoWheelSteering); }

static u64 PartNothing(void *o) { (void)o; return 0; }      /* also "not broken" (slot 12) */

/* ================================================================================================================ */
/* the vtables                                                                                                      */
/* ================================================================================================================ */

static void BuildVtables(void)
{
    void *const *res = (void *const *)EXE(B->rvaResourceVtbl);
    for (int c = 0; c < NUM_CLASSES; c++) {
        const ClassDef *d = &g_cls[c];
        if (d->kind == K_RESOURCE) {
            void **vt = g_vtParams[c];
            for (int i = 0; i < VT_PARAMS + 4; i++) vt[i] = (void *)Stub0;
            for (int i = 2; i < 19; i++) vt[i] = res[i];      /* CResource's own virtual functions */
            vt[0] = g_md[c][MD_GETTYPE];
            vt[1] = (void *)VDtor;
        } else if (d->kind == K_POLY) {
            void **vt = g_vtPoly[c];
            for (int i = 0; i < VT_SLOTS; i++) vt[i] = (void *)Stub0;
            vt[0] = g_md[c][MD_GETTYPE];
            vt[1] = (void *)VDtor;
        }
    }
    /* params slot 19: the factory of the vehicle's components */
    g_vtParams[C_WheeledBehaviorParams][19] = (void *)WheeledParams_vCreate;
    g_vtParams[C_GroundPropulsionParams][19] = (void *)PropParams_vCreate;
    g_vtParams[C_GroundSteeringParams][19] = (void *)SteerParams_vCreate;
    g_vtParams[C_SimpleTransmissionParams][19] = (void *)SimpleTrans_vCreate;
    g_vtParams[C_ManualTransmissionParams][19] = (void *)ManualTrans_vCreate;
    g_vtParams[C_TwoWheeledBehaviorParams][19] = (void *)TwoWheeledParams_vCreate;
    g_vtParams[C_TwoWheelSteeringParams][19] = (void *)TwoWheelSteerParams_vCreate;
    /* part properties slot 2: the part */
    g_vtPoly[C_WheelProps][2] = (void *)WheelProps_vCreate;
    g_vtPoly[C_TelescopicSuspensionProps][2] = (void *)SuspProps_vCreate;
    g_vtPoly[C_ICEngineProps][2] = (void *)EngineProps_vCreate;
    /* the behavior: 2 init, 3 deinit, 4 the model is ready, 5 step, 9 turn off, 10 turn on; all the others go to the
       behavior it wraps */
    {
        void **vt = g_vtPoly[C_WheeledBehavior];
        vt[2] = (void *)Beh_vInit;     vt[3] = (void *)Beh_vDeinit;  vt[4] = (void *)Beh_vActivate;
        vt[5] = (void *)Beh_vStep;     vt[6] = (void *)BehFwd6;      vt[7] = (void *)BehFwd7;
        vt[8] = (void *)BehFwd8;       vt[9] = (void *)Beh_vTurnOff; vt[10] = (void *)Beh_vTurnOn;
        vt[11] = (void *)BehFwd11;     vt[12] = (void *)BehFwd12;    vt[13] = (void *)BehFwd13;
        vt[14] = (void *)BehFwd14;     vt[15] = (void *)BehFwd15;    vt[16] = (void *)BehFwd16;
        vt[17] = (void *)BehFwd17;     vt[18] = (void *)BehFwd18;    vt[19] = (void *)BehFwd19;
        vt[20] = (void *)BehFwd20;     vt[21] = (void *)BehFwd21;
    }
    /* the two-wheeled behavior: 2 init, 3 deinit, 4 the model is ready, 5 step, 9 turn off, 10 turn on; the base
       behavior's answers to the others (8 passes its third argument through, 15 is a speed multiplier: 1) */
    {
        void **vt = g_vtPoly[C_TwoWheeledBehavior];
        vt[2] = (void *)TW_vInit;    vt[3] = (void *)TW_vDeinit;   vt[4] = (void *)TW_vActivate;
        vt[5] = (void *)TW_vStep;    vt[8] = (void *)BehPass8;     vt[9] = (void *)TW_vTurnOff;
        vt[10] = (void *)TW_vTurnOn; vt[15] = (void *)BehOne15;
    }
    /* the propulsion: 2 init, 3 deinit, 4 step, 5 turn off, 6 turn on */
    {
        void **vt = g_vtPoly[C_GroundPropulsion];
        vt[2] = (void *)Prop_vInit; vt[3] = (void *)Prop_vDeinit; vt[4] = (void *)Prop_vStep;
        vt[5] = (void *)Prop_vTurnOff; vt[6] = (void *)Prop_vTurnOn;
    }
    /* the steerings: 2 init, 3 deinit, 4 step */
    {
        void **vt = g_vtPoly[C_GroundSteering];
        vt[2] = (void *)Steer_vInit; vt[3] = (void *)Steer_vDeinit; vt[4] = (void *)Steer_vStep;
        vt = g_vtPoly[C_TwoWheelSteering];
        vt[2] = (void *)TWS_vInit; vt[3] = (void *)TWS_vDeinit; vt[4] = (void *)TWS_vStep;
    }
    /* the parts: 2 init (from their properties), 3 deinit, 4 the model is ready, 5 step, 6..11 events, 12 broken */
    for (int c = 0; c < NUM_CLASSES; c++)
        if (c == C_Wheel || c == C_TelescopicSuspension || c == C_ICEngine)
            for (int i = 2; i <= 12; i++) g_vtPoly[c][i] = (void *)PartNothing;
    g_vtPoly[C_Wheel][2] = (void *)Wheel_vInit;      g_vtPoly[C_Wheel][3] = (void *)Wheel_vDeinit;
    g_vtPoly[C_Wheel][4] = (void *)Wheel_vActivate;  g_vtPoly[C_Wheel][5] = (void *)Wheel_vStep;
    g_vtPoly[C_TelescopicSuspension][2] = (void *)Susp_vInit;
    g_vtPoly[C_ICEngine][2] = (void *)Engine_vInit;
}

/* ================================================================================================================ */
/* class definitions                                                                                                */
/* ================================================================================================================ */

static const ClassDef g_cls[NUM_CLASSES] = {
    /* name, base, display, size, abstract, kind, member defaults, member destruction */
    { "CWheeledVehicleBehaviorParams", "CVehicleBehaviorParams", "", sizeof(WheeledBehaviorParams), 0, K_RESOURCE,
      Init_WheeledBehaviorParams, Done_WheeledBehaviorParams },
    { "CWheeledVehicleSkeletonAdjusterScheme", "CResource", "Wheeled vehicle skeleton adjuster scheme", sizeof(SkelSchemeParams), 0, K_RESOURCE,
      Init_SkelScheme, 0 },
    { "CVehicleTransmissionParams", "CResource", "", sizeof(TransmissionParams), 1, K_RESOURCE,
      Init_TransmissionParams, 0 },
    { "CSimpleTransmissionParams", "CVehicleTransmissionParams", "", sizeof(TransmissionParams), 0, K_RESOURCE, 0, 0 },
    { "CManualTransmissionParams", "CVehicleTransmissionParams", "", sizeof(ManualTransmissionParams), 0, K_RESOURCE,
      Init_ManualTransmissionParams, Done_ManualTransmissionParams },
    { "CTransmissionGear", 0, "", sizeof(TransmissionGear), 0, K_POD, Init_TransmissionGear, 0 },
    { "CGroundPropulsionParams", "CVehiclePropulsionParams", "", sizeof(GroundPropulsionParams), 0, K_RESOURCE,
      Init_GroundPropulsionParams, Done_GroundPropulsionParams },
    { "CGroundSteeringParams", "CVehicleSteeringParams", "", sizeof(GroundSteeringParams), 0, K_RESOURCE,
      Init_GroundSteeringParams, Done_GroundSteeringParams },
    { "CICEngineParams", "CVehicleEngineParams", "", sizeof(ICEngineParams), 0, K_RESOURCE,
      Init_ICEngineParams, Done_ICEngineParams },
    { "CVehiclePropulsorParams", "CVehiclePartParams", "", sizeof(Resource), 1, K_RESOURCE, 0, 0 },
    { "CGroundPropulsorParams", "CVehiclePropulsorParams", "", sizeof(Resource), 1, K_RESOURCE, 0, 0 },
    { "CVehicleWheelParams", "CGroundPropulsorParams", "", sizeof(WheelParams), 0, K_RESOURCE, Init_WheelParams, 0 },
    { "CVehicleSuspensionParams", "CVehiclePartParams", "", sizeof(SuspensionParams), 1, K_RESOURCE,
      Init_SuspensionParams, 0 },
    { "CTelescopicSuspensionParams", "CVehicleSuspensionParams", "", sizeof(SuspensionParams), 0, K_RESOURCE, 0, 0 },
    { "CVehiclePropulsorProperties", "CVehiclePartProperties", "", sizeof(PartProps), 1, K_POLY,
      Init_PartProps, Done_PartProps },
    { "CGroundPropulsorProperties", "CVehiclePropulsorProperties", "", sizeof(PartProps), 1, K_POLY, 0, 0 },
    { "CVehicleWheelProperties", "CGroundPropulsorProperties", "", sizeof(WheelProps), 0, K_POLY, Init_WheelProps, 0 },
    { "CVehicleSuspensionProperties", "CVehiclePartProperties", "", sizeof(SuspensionProps), 1, K_POLY,
      Init_SuspensionProps, Done_PartProps },
    { "CTelescopicSuspensionProperties", "CVehicleSuspensionProperties", "", sizeof(SuspensionProps), 0, K_POLY, 0, 0 },
    { "CICEngineProperties", "CVehicleEngineProperties", "", sizeof(PartProps), 0, K_POLY,
      Init_PartProps, Done_PartProps },
    { "CWheeledVehicleBehavior", "CVehicleBehavior", "", sizeof(Behavior), 0, K_POLY, 0, Done_Behavior },
    { "CGroundPropulsion", "CVehiclePropulsion", "", sizeof(Propulsion), 0, K_POLY, 0, Done_Propulsion },
    { "CGroundSteering", "CVehicleSteering", "", sizeof(Steering), 0, K_POLY, 0, Done_Steering },
    { "CICEngine", "CVehicleEngine", "", sizeof(Engine), 0, K_POLY, Init_Engine, Done_Part },
    { "CVehiclePropulsor", "CVehiclePart", "", 0x28, 1, K_POLY, Init_Part, Done_Part },
    { "CGroundPropulsor", "CVehiclePropulsor", "", 0x30, 1, K_POLY, 0, 0 },
    { "CVehicleWheel", "CGroundPropulsor", "", sizeof(Wheel), 0, K_POLY, Init_Wheel, Done_Wheel },
    { "CVehicleSuspension", "CVehiclePart", "", 0x40, 1, K_POLY, Init_Suspension, Done_Part },
    { "CTelescopicSuspension", "CVehicleSuspension", "", sizeof(Suspension), 0, K_POLY, 0, 0 },
    { "CVehicleTransmission", 0, "", 0x20, 1, K_POLY, 0, Done_Transmission },
    { "CSimpleTransmission", "CVehicleTransmission", "", sizeof(Transmission), 0, K_POLY, 0, 0 },
    { "CManualTransmission", "CVehicleTransmission", "", sizeof(Transmission), 0, K_POLY, 0, 0 },
    { "CTwoWheeledVehicleBehaviorParams", "CVehicleBehaviorParams", "", sizeof(TwoWheeledBehaviorParams), 0, K_RESOURCE,
      Init_TwoWheeledBehaviorParams, 0 },
    { "CTwoWheelVehicleSteeringParams", "CVehicleSteeringParams", "", sizeof(TwoWheelSteeringParams), 0, K_RESOURCE,
      Init_TwoWheelSteeringParams, Done_TwoWheelSteeringParams },
    { "CTwoWheeledVehicleBehavior", "CVehicleBehavior", "", sizeof(TwoWheeledBehavior), 0, K_POLY,
      Init_TwoWheeledBehavior, Done_TwoWheeledBehavior },
    { "CTwoWheelVehicleSteering", "CVehicleSteering", "", sizeof(TwoWheelSteering), 0, K_POLY, 0, Done_TwoWheelSteering },
};

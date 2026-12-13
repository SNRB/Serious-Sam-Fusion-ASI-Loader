/*
 * Sam2017_SS4Vehicles: the declarations of the plugin's classes for the program's metadata (one table, registered
 * right after the program's own vehicle tables). Names, member names, ids, display names, flags and attributes are
 * Serious Sam 4's; members SS4 declares in a base class that Fusion has without them are declared in the derived
 * class instead (with ids above SS4's).
 *
 * Record formats (all qwords, strings are pointers, "" never NULL):
 *   compound type  1, kind (2 X*, 7 CStaticStackArray<X>, 11 Ptr<X>), index, name, 0, size, 0, 0, 1, "X"
 *   enumeration    1, 1, index, name, 0, 4, 0, 0, flags?, count, (value, name, display) * count, &type
 *   class          1, 5, index, name, highest member id, size, flags (0x40 abstract), 0, 1, base name ("" none),
 *                  display, description, count, members, 0 (methods), attribute count, (name, value) *,
 *                  function count, (flag, function) *, &type
 *   member         1, type name (or 2, index of a type of this table), id, display, code name, id as text, "",
 *                  offset, flags, 0, 0, attribute count, (name, value) *
 *   end            -1
 */

/* the compound types the members use (the program has some already: it keeps one of each name) */
enum { T_PTR_BEHAVIOR_PARAMS, T_PTR_SKEL_SCHEME, T_PTR_TRANSMISSION_PARAMS, T_ARRAY_IDENT, T_ARRAY_GEAR, T_GRAPH_PTR,
       NUM_COMPOUND };
static const struct { u32 kind, size; const char *name, *target; } g_compound[NUM_COMPOUND] = {
    { 11, 8,    "Ptr<CVehicleBehaviorParams>",                "CVehicleBehaviorParams" },
    { 11, 8,    "Ptr<CWheeledVehicleSkeletonAdjusterScheme>", "CWheeledVehicleSkeletonAdjusterScheme" },
    { 11, 8,    "Ptr<CVehicleTransmissionParams>",            "CVehicleTransmissionParams" },
    { 7,  0x18, "CStaticStackArray<IDENT>",                   "IDENT" },
    { 7,  0x18, "CStaticStackArray<CTransmissionGear>",       "CTransmissionGear" },
    { 2,  8,    "CGraph*",                                    "CGraph" },
};
#define T_ENUM_PHYSICS_MODEL   "WheeledVehiclePhysicsModel"
#define T_ENUM_PHYSICS_MODEL_W L"WheeledVehiclePhysicsModel"

/* member flags (as SS4 and Fusion declare such members) */
#define MF_PTR_EMBEDDED 0x000B          /* Ptr<params>: a new one in place or a file */
#define MF_ARRAY        0x0030          /* CStaticStackArray: elements can be added and removed */
#define MF_OWNED_GRAPH  0x2001          /* CGraph*: owned */

typedef struct MemberDecl {
    const char *type;                   /* a type name, or "#n": the compound type n of this table */
    u32 id;
    const char *code, *display;
    u32 offset, flags;
    const char *attrs[4];               /* name, value, name, value */
} MemberDecl;

#define M_(type, id, code, display, T, m, flags) { type, id, code, display, OFFSETOF(T, m), flags, { 0, 0, 0, 0 } }
#define MA(type, id, code, display, T, m, flags, a, b, c, d) { type, id, code, display, OFFSETOF(T, m), flags, { a, b, c, d } }

static const char *const g_compoundRef[NUM_COMPOUND] = { "#0", "#1", "#2", "#3", "#4", "#5" };
#define REF(t) g_compoundRef[t]

static const MemberDecl md_WheeledBehaviorParams[] = {
    M_(REF(T_PTR_BEHAVIOR_PARAMS), 1, "vbp_pvbpVehicleBehaviorParams", "Vehicle behavior",
       WheeledBehaviorParams, pvbpVehicleBehaviorParams, MF_PTR_EMBEDDED),
    M_(REF(T_PTR_SKEL_SCHEME), 4, "vbp_pwvsasSkeletonAdjusterScheme", "Skeleton adjuster scheme",
       WheeledBehaviorParams, pwvsasSkeletonAdjusterScheme, MF_PTR_EMBEDDED),
    M_(T_ENUM_PHYSICS_MODEL, 45, "vbp_wvpmVehiclePhysicsModel", "Vehicle physics model",
       WheeledBehaviorParams, wvpmVehiclePhysicsModel, 0),
    M_("BOOL", 37, "vbp_bForceMinThrottleWhenSteering", "Force min throttle when steering",
       WheeledBehaviorParams, bForceMinThrottleWhenSteering, 0),
    M_("FLOAT", 49, "vbp_fSubmergedTimeToDisable", "Time fully submerged to disable vehicle [s]",
       WheeledBehaviorParams, fSubmergedTimeToDisable, 0),
    /* SS4 has these two in CVehicleParams, which Fusion has without them */
    M_("FLOAT", 56, "vp_fGravityMultiplier", "Gravity multiplier",
       WheeledBehaviorParams, fGravityMultiplier, 0),
    M_("FLOAT", 57, "vp_fTimeToStopOnOperatorExit", "Time to stop on operator exit [s]",
       WheeledBehaviorParams, fTimeToStopOnOperatorExit, 0),
};
static const MemberDecl md_SkelScheme[] = {
    M_("IDENT", 1, "wvsas_idSteeringWheelBone", "Steering wheel bone", SkelSchemeParams, idSteeringWheelBone, 0),
    M_("FLOAT", 2, "wvsas_fMaxSteeringWheelAngle", "Max steering wheel angle [deg]", SkelSchemeParams, fMaxSteeringWheelAngle, 0),
    M_("IDENT", 3, "wvsas_idSpeedometerNeedleBone", "Speedometer needle bone", SkelSchemeParams, idSpeedometerNeedleBone, 0),
    MA("FLOAT", 4, "wvsas_fMaxSpeedometerNeedleAngle", "Max speedometer needle angle [deg]", SkelSchemeParams,
       fMaxSpeedometerNeedleAngle, 0, "min", "0", "max", "360"),
};
static const MemberDecl md_TransmissionParams[] = {
    M_("FLOAT", 1, "vtp_fTransmissionEfficiency", "Transmission efficiency", TransmissionParams, fTransmissionEfficiency, 0),
};
static const MemberDecl md_ManualTransmissionParams[] = {
    M_(REF(T_ARRAY_GEAR), 1, "vtp_atgGears", "Gears", ManualTransmissionParams, atgGears, MF_ARRAY),
    M_("FLOAT", 2, "vtp_fFinalDriveRatio", "Final drive ratio", ManualTransmissionParams, fFinalDriveRatio, 0),
    M_("FLOAT", 3, "vtp_fClutchPressDuration", "Clutch press duration [s]", ManualTransmissionParams, fClutchPressDuration, 0),
    M_("FLOAT", 4, "vtp_fClutchReleaseDuration", "Clutch release duration [s]", ManualTransmissionParams, fClutchReleaseDuration, 0),
    M_("FLOAT", 5, "vtp_fGearShiftDuration", "Gear shift duration [s]", ManualTransmissionParams, fGearShiftDuration, 0),
};
static const MemberDecl md_TransmissionGear[] = {
    M_("FLOAT", 1, "tg_fGearRatio", "Gear ratio", TransmissionGear, fGearRatio, 0),
    M_("FLOAT", 2, "tg_fUpShiftRPM", "Up shift rpm", TransmissionGear, fUpShiftRPM, 0),
    M_("FLOAT", 3, "tg_fDownShiftRPM", "Down shift rpm", TransmissionGear, fDownShiftRPM, 0),
};
static const MemberDecl md_GroundPropulsionParams[] = {
    /* SS4 has these four in CVehiclePropulsionParams (Fusion's has only vpp_idEnginePart) */
    M_(REF(T_ARRAY_IDENT), 21, "vpp_aidPropulsorsParts", "Propulsor parts", GroundPropulsionParams, aidPropulsorsParts, MF_ARRAY),
    M_(REF(T_PTR_TRANSMISSION_PARAMS), 22, "vpp_pvtpTransmissionParams", "Transmission", GroundPropulsionParams,
       pvtpTransmissionParams, MF_PTR_EMBEDDED),
    M_("FLOAT", 23, "vpp_fThrottlePressDuration", "Throttle press duration", GroundPropulsionParams, fThrottlePressDuration, 0),
    M_("FLOAT", 24, "vpp_fThrottleReleaseDuration", "Throttle release duration", GroundPropulsionParams, fThrottleReleaseDuration, 0),
    M_("FLOAT", 3, "vpp_fHandbrakingTorque", "Handbrake torque [N*m]", GroundPropulsionParams, fHandbrakingTorque, 0),
    M_("FLOAT", 5, "vpp_fEngineBrakingTorque", "Engine braking torque [N*m]", GroundPropulsionParams, fEngineBrakingTorque, 0),
    M_("FLOAT", 6, "vpp_fMaxReverseVelocity", "Max reverse velocity", GroundPropulsionParams, fMaxReverseVelocity, 0),
    M_("BOOL", 17, "vpp_bEnableTurbo", "Enable turbo", GroundPropulsionParams, bEnableTurbo, 0),
    M_("BOOL", 18, "vpp_bInfiniteTurbo", "Infinite turbo", GroundPropulsionParams, bInfiniteTurbo, 0),
    M_("FLOAT", 13, "vpp_fTurboTorque", "Turbo torque", GroundPropulsionParams, fTurboTorque, 0),
    M_("FLOAT", 14, "vpp_fTurboDuration", "Turbo duration", GroundPropulsionParams, fTurboDuration, 0),
    M_("FLOAT", 15, "vpp_fTurboRechargeDuration", "Turbo recharge duration", GroundPropulsionParams, fTurboRechargeDuration, 0),
    M_("FLOAT", 16, "vpp_fTurboMaxAllowedVelocityMultiplier", "Turbo max. allowed velocity multiplier", GroundPropulsionParams,
       fTurboMaxAllowedVelocityMultiplier, 0),
};
static const MemberDecl md_GroundSteeringParams[] = {
    M_(REF(T_ARRAY_IDENT), 1, "vsp_aidSteeringParts", "Vehicle steering parts", GroundSteeringParams, aidSteeringParts, MF_ARRAY),
    M_("FLOAT", 2, "vsp_fMaxSteeringAngle", "Max steering angle [deg]", GroundSteeringParams, fMaxSteeringAngle, 0),
    M_(REF(T_GRAPH_PTR), 3, "vsp_pgrMaxSteeringAngleRatio", "Max steering angle ratio per velocity [ratio]-[m/s]",
       GroundSteeringParams, pgrMaxSteeringAngleRatio, MF_OWNED_GRAPH),
    M_("FLOAT", 4, "vsp_fWheelSteeringTorque", "Wheel steering torque [N-m]", GroundSteeringParams, fWheelSteeringTorque, 0),
    M_("FLOAT", 5, "vsp_fWheelSteeringSpeed", "Wheel steering speed [deg/s]", GroundSteeringParams, fWheelSteeringSpeed, 0),
};
static const MemberDecl md_ICEngineParams[] = {
    /* SS4 has the torque graph in CVehicleEngineParams (Fusion's has no members) */
    M_(REF(T_GRAPH_PTR), 14, "vpp_pgrTorque", "Torque graph [Nm]-[rpm]", ICEngineParams, pgrTorque, MF_OWNED_GRAPH),
    M_("FLOAT", 7, "vpp_fMomentOfInertia", "Moment of inertia [kg*m^2]", ICEngineParams, fMomentOfInertia, 0),
    M_("FLOAT", 1, "vpp_fMinSpeed", "Min speed [rpm]", ICEngineParams, fMinSpeed, 0),
    M_("FLOAT", 2, "vpp_fMaxSpeed", "Max speed [rpm]", ICEngineParams, fMaxSpeed, 0),
    M_("FLOAT", 8, "vpp_fBrakingTorque", "Braking torque [Nm]", ICEngineParams, fBrakingTorque, 0),
};
static const MemberDecl md_WheelParams[] = {
    MA("FLOAT", 10, "vpp_fRadius", "Radius [m]", WheelParams, fRadius, 0, "min", "0", 0, 0),
    MA("FLOAT", 11, "vpp_fWidth", "Width [m]", WheelParams, fWidth, 0, "min", "0", 0, 0),
    MA("FLOAT", 20, "vpp_fMaxBrakingTorque", "Max. braking torque [Nm]", WheelParams, fMaxBrakingTorque, 0, "min", "0", 0, 0),
};
static const MemberDecl md_SuspensionParams[] = {
    M_("FLOAT", 2, "vpp_fSuspensionStiffness", "Suspension stiffness [N/m]", SuspensionParams, fSuspensionStiffness, 0),
    M_("FLOAT", 4, "vpp_fSuspensionCompressionDampingCoefficient", "Suspension compression damping coefficient",
       SuspensionParams, fCompressionDamping, 0),
    M_("FLOAT", 9, "vpp_fSuspensionReboundDampingCoefficient", "Suspension rebound damping coefficient",
       SuspensionParams, fReboundDamping, 0),
    M_("FLOAT", 3, "vpp_fSuspensionRestLength", "Suspension rest length [m]", SuspensionParams, fRestLength, 0),
    M_("FLOAT", 7, "vpp_fSuspensionMinLength", "Suspension min. length [m]", SuspensionParams, fMinLength, 0),
    M_("FLOAT", 8, "vpp_fSuspensionMaxTravel", "Suspension max. travel [m]", SuspensionParams, fMaxTravel, 0),
};
static const MemberDecl md_WheelProps[] = {
    M_("IDENT", 1, "vpp_idBone", "Wheel bone", WheelProps, idBone, 0),
    M_("IDENT", 3, "vpp_idSteeringBone", "Steering bone", WheelProps, idSteeringBone, 0),
    M_("BOOL", 6, "vpp_bDriving", "Driving", WheelProps, bDriving, 0),
};
static const MemberDecl md_SuspensionProps[] = {
    M_("IDENT", 1, "vpp_idSuspendedPart", "Suspended part name", SuspensionProps, idSuspendedPart, 0),
    M_("IDENT", 2, "vpp_idSuspensionBone", "Suspenison bone name", SuspensionProps, idSuspensionBone, 0),
};
static const MemberDecl md_TelescopicSuspensionProps[] = {
    M_("FLOAT", 2, "vpp_fHardpointOffset", "Hard point offset", SuspensionProps, fHardpointOffset, 0),
};

static const MemberDecl md_TwoWheeledBehaviorParams[] = {
    M_("FLOAT", 1, "vbp_fMaxLeaningAngle", "Max leaning angle [deg]", TwoWheeledBehaviorParams, fMaxLeaningAngle, 0),
    M_("FLOAT", 2, "vbp_fLeaningTorque", "Leaning torque [N-m]", TwoWheeledBehaviorParams, fLeaningTorque, 0),
    M_("FLOAT", 6, "vbp_fLeaningDampingFactor", "Leaning damping factor", TwoWheeledBehaviorParams, fLeaningDampingFactor, 0),
    MA("FLOAT", 4, "vbp_fIdlingLeaningAngle", "Idling leaning angle [deg]", TwoWheeledBehaviorParams, fIdlingLeaningAngle, 0,
       "min", "0", "max", "60"),
    M_("FLOAT", 5, "vbp_fFlyBalancingSpeed", "Fly balancing speed [deg/s]", TwoWheeledBehaviorParams, fFlyBalancingSpeed, 0),
};
static const MemberDecl md_TwoWheelSteeringParams[] = {
    M_("IDENT", 1, "vsp_idFrontWheel", "Front wheel", TwoWheelSteeringParams, idFrontWheel, 0),
    M_("IDENT", 2, "vsp_idRearWheel", "Back wheel", TwoWheelSteeringParams, idRearWheel, 0),
    M_("FLOAT", 3, "vsp_fMaxSteeringAngle", "Max steering angle [deg]", TwoWheelSteeringParams, fMaxSteeringAngle, 0),
    M_(REF(T_GRAPH_PTR), 10, "vsp_pgrMaxAllowedSteeringAngleRatioForVelocityGraph",
       "Max. allowed steering angle ratio for velocity [m/s]-[ratio]", TwoWheelSteeringParams,
       pgrMaxAllowedSteeringAngleRatio, MF_OWNED_GRAPH),
    M_("FLOAT", 11, "vsp_fSteeringOutAcceleration", "Steering out acceleration [deg/s^2]", TwoWheelSteeringParams,
       fSteeringOutAcceleration, 0),
    M_("FLOAT", 12, "vsp_fSteeringInAcceleration", "Steering in acceleration [deg/s^2]", TwoWheelSteeringParams,
       fSteeringInAcceleration, 0),
    M_("FLOAT", 13, "vsp_fMaxSteeringSpeed", "Max steering speed [deg/s]", TwoWheelSteeringParams, fMaxSteeringSpeed, 0),
    M_("FLOAT", 7, "vsp_fLeaningOutDampingFactor", "Leaning out damping factor", TwoWheelSteeringParams,
       fLeaningOutDampingFactor, 0),
    M_("FLOAT", 19, "vsp_fLeaningInDampingFactor", "Leaning in damping factor", TwoWheelSteeringParams,
       fLeaningInDampingFactor, 0),
    M_("FLOAT", 16, "vsp_fMaxLeaningSpeed", "Max leaning speed [deg/s]", TwoWheelSteeringParams, fMaxLeaningSpeed, 0),
    M_("FLOAT", 6, "vsp_fMaxLeaningAngle", "Max. leaning angle [deg]", TwoWheelSteeringParams, fMaxLeaningAngle, 0),
};

typedef struct ClassDecl { const MemberDecl *m; u32 n; } ClassDecl;
#define CD(arr) { arr, sizeof(arr) / sizeof(arr[0]) }
static const ClassDecl g_decl[NUM_CLASSES] = {
    [C_WheeledBehaviorParams]      = CD(md_WheeledBehaviorParams),
    [C_SkelScheme]                 = CD(md_SkelScheme),
    [C_TransmissionParams]         = CD(md_TransmissionParams),
    [C_ManualTransmissionParams]   = CD(md_ManualTransmissionParams),
    [C_TransmissionGear]           = CD(md_TransmissionGear),
    [C_GroundPropulsionParams]     = CD(md_GroundPropulsionParams),
    [C_GroundSteeringParams]       = CD(md_GroundSteeringParams),
    [C_ICEngineParams]             = CD(md_ICEngineParams),
    [C_WheelParams]                = CD(md_WheelParams),
    [C_SuspensionParams]           = CD(md_SuspensionParams),
    [C_WheelProps]                 = CD(md_WheelProps),
    [C_SuspensionProps]            = CD(md_SuspensionProps),
    [C_TelescopicSuspensionProps]  = CD(md_TelescopicSuspensionProps),
    [C_TwoWheeledBehaviorParams]   = CD(md_TwoWheeledBehaviorParams),
    [C_TwoWheelSteeringParams]     = CD(md_TwoWheelSteeringParams),
};

/* WheeledVehiclePhysicsModel (SS4's values; Auto: the raycast vehicle joint if the vehicle's mechanism has one,
   else the wheel joints) */
static const struct { u32 value; const char *name, *display; } g_physicsModel[] = {
    { 0, "WVPM_SOLVER", "Solver" }, { 1, "WVPM_RAYCAST", "Raycast" }, { 2, "WVPM_AUTO", "Auto" },
};
static void *g_physicsModelSlot;

/* ---------------------------------------------------------------------------------------------------------------- */
/* the table                                                                                                        */
/* ---------------------------------------------------------------------------------------------------------------- */

#define DECL_TABLE_MAX 2600
static u64 g_declTable[DECL_TABLE_MAX];
static u32 g_declLen, g_declIndex;
static int g_declOverflow;

static const char g_idText[64][3] = {
    "0","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19","20","21","22","23",
    "24","25","26","27","28","29","30","31","32","33","34","35","36","37","38","39","40","41","42","43","44","45","46",
    "47","48","49","50","51","52","53","54","55","56","57","58","59","60","61","62","63" };

static void Q(u64 v) { if (g_declLen < DECL_TABLE_MAX) g_declTable[g_declLen++] = v; else g_declOverflow = 1; }
static void S(const char *s) { Q((u64)(s ? s : "")); }

static void DeclTypeRef(const char *type)
{
    if (type[0] == '#') { Q(2); Q((u64)(type[1] - '0')); }       /* a compound type of this table, by index */
    else { Q(1); S(type); }                                      /* by name */
}

static void DeclCompound(int t)
{
    Q(1); Q(g_compound[t].kind); Q(g_declIndex++); S(g_compound[t].name);
    Q(0); Q(g_compound[t].size); Q(0); Q(0); Q(1); S(g_compound[t].target);
}

static void DeclEnum(void)
{
    u32 n = sizeof(g_physicsModel) / sizeof(g_physicsModel[0]);
    Q(1); Q(1); Q(g_declIndex++); S(T_ENUM_PHYSICS_MODEL); Q(0); Q(4); Q(0); Q(0);
    Q(0); Q(n);
    for (u32 i = 0; i < n; i++) { Q(g_physicsModel[i].value); S(g_physicsModel[i].name); S(g_physicsModel[i].display); }
    Q((u64)&g_physicsModelSlot);
}

static void DeclClass(int c)
{
    const ClassDef *d = &g_cls[c];
    const ClassDecl *cd = &g_decl[c];
    u32 nFuncs;
    u32 maxId = 0;
    for (u32 i = 0; cd->m && i < cd->n; i++) if (cd->m[i].id > maxId) maxId = cd->m[i].id;
    Q(1); Q(5); Q(g_declIndex++); S(d->name); Q(maxId); Q(d->size); Q(d->abstract ? 0x40 : 0); Q(0);
    Q(1); S(d->base);
    S(d->display); S("");
    Q(cd->m ? cd->n : 0);
    for (u32 i = 0; cd->m && i < cd->n; i++) {
        const MemberDecl *m = &cd->m[i];
        u32 na = m->attrs[0] ? (m->attrs[2] ? 2 : 1) : 0;
        DeclTypeRef(m->type);
        Q(m->id); S(m->display); S(m->code); S(g_idText[m->id & 63]); S("");
        Q(m->offset); Q(m->flags); Q(0); Q(0);
        Q(na);
        for (u32 k = 0; k < na; k++) { S(m->attrs[2 * k]); S(m->attrs[2 * k + 1]); }
    }
    Q(0);                                                         /* methods */
    Q(0);                                                         /* attributes */
    /* the metadata functions: abstract classes only tell their objects' type and delete them */
    nFuncs = d->abstract ? 2 : 5;
    Q(nFuncs);
    if (!d->abstract) {
        Q(0x200000); Q((u64)g_md[c][MD_CONSTRUCT]);
        Q(0x400000); Q((u64)g_md[c][MD_DESTRUCT]);
        Q(0x1);      Q((u64)g_md[c][MD_NEW]);
    }
    Q(0x8); Q((u64)g_md[c][MD_DYNTYPE]);
    Q(0x2); Q((u64)g_md[c][MD_DELETE]);
    Q((u64)&g_typeSlot[c]);
}

/* the order of the classes in the table: bases first */
static const int g_declOrder[NUM_CLASSES] = {
    C_TransmissionGear, C_TransmissionParams, C_SimpleTransmissionParams, C_ManualTransmissionParams, C_SkelScheme,
    C_WheeledBehaviorParams, C_TwoWheeledBehaviorParams, C_GroundPropulsionParams, C_GroundSteeringParams,
    C_TwoWheelSteeringParams, C_ICEngineParams, C_PropulsorParams,
    C_GroundPropulsorParams, C_WheelParams, C_SuspensionParams, C_TelescopicSuspensionParams, C_PropulsorProps,
    C_GroundPropulsorProps, C_WheelProps, C_SuspensionProps, C_TelescopicSuspensionProps, C_ICEngineProps,
    C_WheeledBehavior, C_TwoWheeledBehavior, C_GroundPropulsion, C_GroundSteering, C_TwoWheelSteering, C_ICEngine,
    C_Propulsor, C_GroundPropulsor, C_Wheel,
    C_Suspension, C_TelescopicSuspension, C_Transmission, C_SimpleTransmission, C_ManualTransmission,
};

static int BuildDeclarationTable(void)
{
    g_declLen = g_declIndex = 0;
    g_declOverflow = 0;
    for (int t = 0; t < NUM_COMPOUND; t++) DeclCompound(t);
    DeclEnum();
    for (int i = 0; i < NUM_CLASSES; i++) DeclClass(g_declOrder[i]);
    Q((u64)-1);
    return !g_declOverflow;
}

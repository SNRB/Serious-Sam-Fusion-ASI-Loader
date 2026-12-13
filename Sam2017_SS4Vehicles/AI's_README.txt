# Sam2017_SS4Vehicles.asi

ASI plugin for Serious Sam Fusion 2017: Serious Sam 4's wheeled vehicles and two-wheelers (motorbikes), for the editor
(`Sam2017_SeriousEditor.exe`) and the game (`Sam2017_Unrestricted.exe`). It was made from the builds of 7 June 2019,
19 November 2026 and 27 November 2026, and it is not tied to them: it finds what it uses in the program it is loaded
into (see "Finding and checks" below).

**11 December 2026: not tied to the three builds.** The plugin no longer recognizes the exe by its date and
checksum. When it starts it finds what it uses in the program: the program functions it calls (by a pattern of
their code, as entries of the function tables of their classes, or read from a place found before), the call it
redirects (the only call of the initializer that registers the vehicle engine declarations, found through the
program's type descriptions), the vehicle entity's vtable (from its constructor) and the type slots of the classes
it uses. The offsets of the members it reads and writes, and the sizes of the classes, it reads from the program's
type descriptions by name: a program whose classes moved their members is handled as it is. Then it checks that
every function it calls or relies on is the same code as in one of the three builds (73 functions: a hash of each
whole function, with the addresses that differ between builds left out) and that the program's classes its own
derive from are as they expect (sizes, members, the types of the members it reads). If anything is not found, or
differs, it changes nothing and says so in a message box: "This version of the program is not compatible with it:
... The program may have been updated; the plugin needs an update for it." What it changes is the same as before.

**7 December 2026:** it also works with the editor and the game of 27 November 2026 (and still with the others). The
update moved the program's code without changing what this plugin uses; `src/gen_expect.py` found everything in the new
exes the same way as in the others (from their metadata and code) and checks it there.

**8 December 2026:** made from SS4's Bike_Chopper as rebuilt in Fusion:

- The raycast joint's wheels are placed as SS4 places its wheels, from the model's bones: a joint wheel left without a
  chassis connection point (as the editor makes it) gets its hard point and suspension direction from the wheel bone,
  the suspension bone and SS4's hard point offset. Before, both of the bike's wheels stayed at the chassis' centre.
- SS4's hard point offset is used as SS4 uses it. The earlier version moved the hard point the other way.
- SS4's lengths (wheel radius and width, suspension lengths, hard point offset) are stretched with the model.
- A wheel part without a wheel bone takes the model's bone named like it, so it rolls.
- The suspension bone is where the model has it when the suspension is as long as there (before: at its rest length).
- A vehicle driven by its own AI (nobody on it) drives without being turned on first, unless the vehicle's TurnOff
  turned it off.
- The log names a vehicle that has seats but no operator seat: no rider can drive it.

See "Building a vehicle", "Driving" and "Without the plugin".

**8 December 2026, second update** (the rebuilt Bike_Chopper still sank onto its hulls and did not drive):

- The vehicle is bound to the physics as soon as it has some: when its wheeled behavior is made (Fusion makes the
  model and the mechanism first) and when its model is ready, not only at its first step. A bike placed in a level
  stood on the raycast joint's own default suspensions until then, which are far too soft for its weight.
- After a binding, and in every step in which someone drives it (keys or AI), the chassis body is kept awake with the
  body's own Activate. A body that went to sleep (Fusion's "Quick sleep") is not simulated, and neither is its
  raycast joint: whatever the wheels did, the vehicle did not move.
- The binding is checked in every step: if the mechanism, its raycast joint or the joint's wheels were set up anew
  (their values back to the template's), the vehicle is bound again.
- A rider taking the operator seat runs the engine, as SS4's vehicle turns on for its rider, also when Fusion does
  not call the vehicle's TurnOn.
- Fusion's own vehicle control (the puppet's move type "drive steer look") is read too: the desired tempo's x
  steers and its z drives, as Fusion's hovercraft reads them.
- The log says much more about each vehicle (see "What the log says"), so that the next test shows where it stops.

Fusion already has SS4's vehicle entity: `CVehicleEntity` ("Vehicle", with `CVehicleProperties` and
`CVehicleParams`). It is a character puppet like any other, so spawners, scripts, tactics and the AI handle it as
before. The entity is built from components that its params list: parts, a propulsion, a steering and behaviors. But
Fusion has none of SS4's components; its only one is the tank turret behavior. This plugin adds SS4's components for
wheeled vehicles and for two-wheelers, under SS4's names. They are written anew for Fusion's base classes and physics,
because SS4's code cannot run in Fusion.

## What it changes in the program

| What | How much |
|---|---|
| Program code changed | **4 bytes**: the target of one call. The game module's registration calls the initializer of the vehicle engine table; that call now goes to the plugin, which calls the initializer and then registers its own table. |
| Call site per build | editor 2019 `0x140CDD546`, editor 19 Nov 2026 `0x140D15166`, editor 27 Nov 2026 `0x140D158C6`, game 2019 `0x14005C9AC`, game 19 and 27 Nov 2026 `0x14005C6DC` (found in the running program: the only call of the vehicle engine declarations' initializer) |
| Declarations added | 1 table of 1889 qwords (15.1 KB), registered through the program's own `RegisterDeclarations`: 36 classes (25 concrete), 1 enumeration (`WheeledVehiclePhysicsModel`) and 6 compound types. Three of the compound types are new (`Ptr<CWheeledVehicleSkeletonAdjusterScheme>`, `Ptr<CVehicleTransmissionParams>`, `CStaticStackArray<CTransmissionGear>`). The other three (`Ptr<CVehicleBehaviorParams>`, `CStaticStackArray<IDENT>`, `CGraph*`) are shared with Fusion's, as the program does for every table. |
| Fusion classes changed | in the editor only, **1 value**: the flags of the member `vpp_pvppPartParams` ("Part params") of Fusion's `CVehiclePartProperties`, in the type information the program builds at start, go from 0x8 to 0xb. 0xb is what Fusion declares for the vehicle's own "Vehicle propulsion" and "Vehicle steering" members. With 0x8 the editor offered only Browse for a part's params; with 0xb it also offers New (and Save). Nothing else of `CVehicleEntity`, `CVehicleParams`, `CPuppetEntity` or the vehicle base classes changes: declarations, vtables and code stay as they are. The game keeps 0x8, because the flags only matter to the editor. |
| Memory of its own | a 64 KB block next to the program for the 16-byte jump of the redirected call (the other Sam2017 mods use blocks of their own), plus the plugin's own data |
| Files changed | none; the .exe files are not modified |

While a vehicle runs, the plugin writes only into objects that its own components own or use:

- the wheels of the mechanism's `CRaycastVehicleJoint`: engine force, braking force, steering, driving and steering
  flags, radius, width, suspension values and max suspension force, and the connection point, direction and axle of
  a wheel that has no connection point (placed from the model's bones);
- or the limits of its `CWheelJoint`s (the Solver model);
- the body's gravity multiplier, only when it is not 1;
- the bones and angles of the motion handlers it creates: Fusion's `CWheelAdjuster` and
  `CWheeledVehicleSkeletonAdjuster`;
- the chassis body's sleep: it calls the body's own Activate (vtable slot 14, what the body's SetVelocity calls), which
  puts a sleeping body back into the physics;
- for two-wheelers:
  - the raycast joint's `jo_fDesiredLeaningAngle` and `jo_fLeaningVelocity`, which it puts back when the vehicle is
    torn down;
  - without that joint, and in the air, the chassis body's angular velocity, through the body's own functions that
    the joint uses too;
  - the enabled flag of a `CBalanceJoint` in the mechanism, if it has one, which it also puts back.

It reads the driver's keys, the puppet's desired movement and move type, and the model's skeleton (its bones' rest
placements); for the log also the body's flags, the joint's ray category and the wheels' suspension forces. When the
vehicle is submerged it calls the vehicle's own TurnOff. It never writes the vehicle entity's own members.

## Install

1. Put `Sam2017_SS4Vehicles.asi` in the `plugins` folder next to the exe, with the `msimg32.dll` loader next to the
   exe. Install it for the editor and for the game.
2. It is independent of the other Sam2017 plugins and works with all of them installed (see "Other plugins").
3. At start it writes to `Sam2017_SeriousEditor.asi.log` (or `Sam2017_Unrestricted.asi.log`) next to the exe:

        [Sam2017_SS4Vehicles.asi] applied to Sam2017_SeriousEditor.exe of 27 November 2026 (1 call redirect at 0x140d158c6, stub at 0x...): declares SS4's wheeled and two-wheeled vehicle classes when the program declares its vehicle classes
        [Sam2017_SS4Vehicles.asi] declared 36 classes (25 concrete), the enumeration WheeledVehiclePhysicsModel and 6 compound types; table of 1889 qwords at 0x...
        [Sam2017_SS4Vehicles.asi] the part params of vehicle parts can be made with New in the editor (CVehiclePartProperties::vpp_pvppPartParams: the flags of the vehicle's propulsion and steering params, 0xb)

The third line is written by the editor only.

It needs a loader that loads plugins before the program starts, because the program declares its classes at
start. If it is loaded later, it changes nothing and says so in the log and in a message box. It also changes nothing
if the call it redirects, or any code it relies on, is not the original. In that case it names the address.

Levels and resources that use these classes need the plugin in the editor and in the game. Without it, the program
does not know the classes (see "Without the plugin").

## Building a vehicle

A vehicle is Fusion's **Vehicle** entity (`CVehicleProperties`) whose **Vehicle parameters** (`CVehicleParams`)
list these:

| CVehicleParams member | Put there |
|---|---|
| Vehicle parts (`vp_apvppVehicleParts`) | a `CVehicleWheelProperties` per wheel; optionally a `CTelescopicSuspensionProperties` per wheel and one `CICEngineProperties`. Each part's **Part params** take `CVehicleWheelParams`, `CTelescopicSuspensionParams` or `CICEngineParams`: with New in the editor (made in place), or with Browse (a saved params file). |
| Vehicle propulsion (`vp_pvppPropulsionParams`) | `CGroundPropulsionParams` |
| Vehicle steering (`vp_pvspSteeringParams`) | `CGroundSteeringParams`, or for a two-wheeler `CTwoWheelVehicleSteeringParams` |
| Vehicle behaviors (`vp_apvbpVehicleBehaviorsParams`) | `CWheeledVehicleBehaviorParams`. It can wrap another behavior, e.g. Fusion's `CTankBehaviorParams` for a turret; see below. A two-wheeler also gets `CTwoWheeledVehicleBehaviorParams`. |
| Max velocity (`vp_fMaxVelocity`) | top speed forward [m/s] (also the speedometer's full scale) |

The model's **mechanism** gives the physics:

- **Raycast** (SS4's raycast model): the chassis body with a `CRaycastVehicleJoint`, and no wheel bodies. Each of the
  joint's wheels is matched to a `CVehicleWheelProperties` by name: the joint wheel's name equals the wheel's bone
  (`vpp_idBone`) or its part name (`vpp_idPartName`). Wheels without a matching name take the joint's remaining wheels
  in order. The plugin puts the wheel params (radius, width) and the suspension params into the joint's wheels.
  - **Where the wheels are.** Leave the joint wheel's "Chassis connection point" at 0, 0, 0 (as the editor makes a
    new wheel): the plugin places the wheel as SS4 does, from the model's bones (the skeleton's rest pose). The
    wheel's centre is its wheel bone. Its suspension runs along the line from the suspension's bone
    (`vpp_idSuspensionBone`) to the wheel bone; without a suspension part, along the joint wheel's direction. The
    hard point (the connection point) is on that line where SS4's hard point offset puts it: counted from the
    suspension bone toward the wheel, so SS4's negative offsets put it above the bone (Bike_Chopper: 0.3 m in front,
    0.2 m at the back). The model has the wheel where the suspension is that long; without an offset (or one of 0 or
    more), at its rest length. The positions are taken in the chassis body's space: the chassis' mechanism part is
    named like a bone, and its body's aspect offset (Place body in center of mass) is taken into account.
  - A connection point set in the joint is used as it is: it is the hard point, and the joint wheel's direction the
    suspension's.
  - SS4's lengths (radius, width, suspension lengths, hard point offset) are in the model's size: they are multiplied
    by the model's stretch (the puppet's `pbp_fStretch`).
  - A wheel part without a wheel bone takes the model's bone named like its joint wheel or its part (and says so in
    the log). SS4 needs the bone; there it is named like the part.
  - The wheelbase and track come from the wheel centres (forward is -Z).
- **Solver**: separate wheel bodies, each held by a `CWheelJoint`. The mechanism part is named like the wheel's bone or
  part name. The joint's first axis is the steering axis and its second axis is the drive axis.
- `vbp_wvpmVehiclePhysicsModel` chooses the model: Solver, Raycast, or Auto (SS4's default). Auto uses the raycast
  joint if the mechanism has one, else the wheel joints.

If neither fits, the log says once per vehicle that its mechanism has neither, and the vehicle does not drive.

The model needs no puppet movement joint: the wheels move the vehicle. Don't put wheel bodies (parts with a body and a
`CWheelJoint`) into a mechanism that has the raycast joint: they would roll on the ground besides the raycast
wheels, and their bones would follow those bodies instead of the plugin. SS4's own models have two mechanisms:
"Default" with wheel bodies (its Solver model, used below 5 m/s) and "RaycastWheels" with the chassis only (SS4's own
raycast code, which is not a joint). Here the mechanism the vehicle uses ("Default") is one or the other: the chassis
with its hulls and the raycast joint, or the chassis with wheel bodies on wheel joints.

The puppet params need SS4's **operator seat** (`pp_opOperatingParams.op_idOperatorSeat`, e.g. "Default", the
seat's name). Fusion makes the rider of that seat the vehicle's operator and turns the vehicle on when one takes it
(and off when the operator gets off). Without it a rider is only a passenger: the vehicle does not take his keys.
The log says so once for a vehicle that has seats but no operator seat. SS4's bikes also have no moving abilities
(`pp_maMovingAbilities`: none), and the vehicle needs none: its wheels move it.

What the log says about a vehicle (once per vehicle): that its mechanism has no joint to drive with; that it has
seats but no operator seat; that a wheel part without a wheel bone uses the model's bone of that name; that a
raycast wheel has no connection point and the model has no bone to place it by. See also "What the log says".

## What the log says

Besides the problems above, each vehicle gets these lines in `Sam2017_SeriousEditor.asi.log` /
`Sam2017_Unrestricted.asi.log` (each line starts with "vehicle at <address>:"):

| Line | When | What it shows |
|---|---|---|
| `wheeled vehicle behavior made (physics model ...); its mechanism ..., body ...` | the vehicle is set up | the behavior exists; 0x0 for the mechanism or body: no physics yet |
| `physics bound (1st time): mechanism ..., model Raycast, raycast joint ... (flags ..., ray category "...", 2 wheels); body ... awake, mass ... kg, gravity x..., flags ...; the model's bones place the wheels (stretch ...)` | each binding (up to 4) | which joint drives it, its rays' collision category (empty: they hit everything), the chassis body: awake or asleep, its mass and gravity multiplier |
| `  wheel part "..." = joint wheel 0 "...": hard point (x, y, z), direction (...), rest ..., travel ..., radius ..., stiffness ... and damping ... / ... per kg, max force ... N, driving ..., steering ..., wheel bone "..."` | with each binding, one per wheel part | where the wheel is in the chassis body's space and what its suspension got |
| `its model is ready (activated)` | once | |
| `first step with a body (dt ... s): mechanism ...` | its first step | the vehicle is stepped (no such line: it never was) |
| `a player is its operator now` / `a puppet (AI) is its operator now` / `it has no operator now` | a rider gets on or off | |
| `first drive from the player's keys` / `... from its own AI's desired movement` / `... from its rider's desired movement` | the first time someone drives it | the input reaches it |
| `turned on` / `turned off` | the vehicle's TurnOn and TurnOff | |
| `after 2.0 s: position (...), ... m/s ahead, ... up; body awake ...; turned on ..., rider ..., move type ..., desired tempo (...); drive ..., steer ...; engine running, throttle ..., brake ..., ... rpm; "FrontWheel" on the ground, suspension ... m, ... N, drive ... N, brake ... N, rolls ... rad/s (adjuster on the model); ...` | every 2 s in its first 10 s, then every 2 s while it is driven (30 lines at most per vehicle) | the body's height and speed, whether it sleeps, the controls, and for each wheel: touching the ground or not, the suspension's length and force, the drive and brake forces, how fast the wheel bone rolls and whether its adjuster is on the model |

All vehicles together write at most 400 such lines in a session.

## Building a two-wheeler

SS4's motorbikes have two behaviors: the wheeled vehicle behavior (the driver, the physics binding) and the
two-wheeled vehicle behavior (the balance). The two-wheeler is built the same way here:

| CVehicleParams member | Put there |
|---|---|
| Vehicle parts | two `CVehicleWheelProperties`: the front one with its steering bone (the fork), the rear one with `vpp_bDriving`; optionally suspensions and a `CICEngineProperties` |
| Vehicle propulsion | `CGroundPropulsionParams` |
| Vehicle steering | `CTwoWheelVehicleSteeringParams`, with `vsp_idFrontWheel` and `vsp_idRearWheel` set to the two wheels' part names (left empty: the wheel with a steering bone is the front one). Set `vsp_fMaxLeaningAngle` and `vsp_fMaxLeaningSpeed`: SS4's defaults are 0, which means no lean into turns. |
| Vehicle behaviors | `CWheeledVehicleBehaviorParams` and `CTwoWheeledVehicleBehaviorParams` |

In SS4's editor the behaviors dropdown shows `CTwoWheeledVehicleBehaviorProperties`. SS4 wraps each behavior's params in
a `...Properties` object (name, enabled flag, params). Fusion's "Vehicle behaviors" list holds the params directly, so
its dropdown shows `CTwoWheeledVehicleBehaviorParams`, next to `CWheeledVehicleBehaviorParams` and Fusion's
`CTankBehaviorParams`. The same goes for the wheeled behavior.

The mechanism:

- **Raycast**: a `CRaycastVehicleJoint` with exactly 2 wheels. Fusion's raycast joint already keeps a vehicle with 2
  wheels upright. In every physics step it turns the chassis about its back axis so that its banking approaches
  `jo_fDesiredLeaningAngle`, at most at `jo_fLeaningVelocity`. Its defaults are 0 (upright) and 180 deg/s. SS4's
  joint does the same. The two-wheel steering sets these two values: the lean SS4 works out, at the steering's max
  leaning speed.
- **Solver**: wheel bodies on `CWheelJoint`s. Nothing in Fusion balances them, so the steering turns the chassis body
  itself, the way the raycast joint would. Fly balancing needs the raycast joint, because it needs to know when the
  wheels leave the ground.
- Optionally a `CBalanceJoint` (Fusion has SS4's balance joint). SS4's behavior makes its own when the vehicle's model
  and physics are ready. Here the behavior uses the balance joint of the model's mechanism, if it has one
  (`vb_pjoBalanceJoint`). It enables it while the bike keeps its balance and disables it when the bike falls over, as
  SS4 does. When the vehicle is torn down, the joint gets back the enabled flag it had.

## The classes

All names, member names, member ids, display names, flags, attributes and defaults are Serious Sam 4's. A member that
SS4 declares in a base class which Fusion has without it is declared in the derived class instead, with an id above
SS4's. These members are marked "(moved)".

**`CWheeledVehicleBehaviorParams`** : `CVehicleBehaviorParams`, which creates the `CWheeledVehicleBehavior`:

- `vbp_pvbpVehicleBehaviorParams` "Vehicle behavior": a behavior it wraps. It gets every call the vehicle makes, so
  a `CTankBehaviorParams` here gives a wheeled vehicle a turret.
- `vbp_pwvsasSkeletonAdjusterScheme` "Skeleton adjuster scheme": the steering wheel and the speedometer needle.
- `vbp_wvpmVehiclePhysicsModel` "Vehicle physics model": Solver, Raycast or Auto.
- `vbp_bForceMinThrottleWhenSteering`: a little throttle while steering at a standstill.
- `vbp_fSubmergedTimeToDisable` (2 s): fully submerged that long, the vehicle turns off.
- `vp_fGravityMultiplier` (moved from SS4's `CVehicleParams`, 1): the body's gravity multiplier.
- `vp_fTimeToStopOnOperatorExit` (moved from `CVehicleParams`, 2 s): without a driver, the vehicle brakes to a stop
  in this time and then holds.

**`CWheeledVehicleSkeletonAdjusterScheme`** : `CResource`, "Wheeled vehicle skeleton adjuster scheme":

- `wvsas_idSteeringWheelBone`, `wvsas_fMaxSteeringWheelAngle` (45 deg at full lock);
- `wvsas_idSpeedometerNeedleBone`, `wvsas_fMaxSpeedometerNeedleAngle` (180 deg at max velocity, 0..360).

Both bones turn about their heading axis (Fusion's `CWheeledVehicleSkeletonAdjuster`).

**`CGroundPropulsionParams`** : `CVehiclePropulsionParams`, which creates the `CGroundPropulsion`. Fusion's
`vpp_idEnginePart` names the engine part (empty: the first `CICEngine`).

- (moved from SS4's `CVehiclePropulsionParams`) `vpp_aidPropulsorsParts`: the wheels it drives and brakes (empty:
  all). `vpp_pvtpTransmissionParams`: the transmission. `vpp_fThrottlePressDuration` (0.3 s) and
  `vpp_fThrottleReleaseDuration` (0.2 s).
- `vpp_fHandbrakingTorque` (3000 Nm, on the rear wheels), `vpp_fEngineBrakingTorque` (600 Nm, on the driving
  wheels when coasting), `vpp_fMaxReverseVelocity` (10 m/s).
- `vpp_bEnableTurbo`, `vpp_bInfiniteTurbo`, `vpp_fTurboTorque`, `vpp_fTurboDuration`, `vpp_fTurboRechargeDuration`
  (10 s; once used up, the turbo works again when fully recharged), `vpp_fTurboMaxAllowedVelocityMultiplier`.

**Transmissions** : `CVehicleTransmissionParams` (`vtp_fTransmissionEfficiency`, 0.7):

- `CSimpleTransmissionParams`: one ratio, so that the engine reaches its max speed at the vehicle's max velocity.
- `CManualTransmissionParams`: `vtp_atgGears` (`CTransmissionGear`: `tg_fGearRatio`, `tg_fUpShiftRPM`,
  `tg_fDownShiftRPM`), `vtp_fFinalDriveRatio`, `vtp_fClutchPressDuration`, `vtp_fClutchReleaseDuration`,
  `vtp_fGearShiftDuration`. It shifts by engine speed; the clutch is pressed, the gear changed, the clutch released.
- Without a transmission the propulsion uses the simple transmission's ratio.

**`CGroundSteeringParams`** : `CVehicleSteeringParams`, which creates the `CGroundSteering`:

- `vsp_aidSteeringParts`: the steered wheels (empty: the wheels with a steering bone);
- `vsp_fMaxSteeringAngle` (30 deg);
- `vsp_pgrMaxSteeringAngleRatio` (ratio per speed; none: 1);
- `vsp_fWheelSteeringTorque` (Solver);
- `vsp_fWheelSteeringSpeed` (180 deg/s).

The steered wheels follow Ackermann geometry: they aim at one turning centre on the rear axle line, so the inner
wheel turns more. Rear steered wheels turn the other way.

**`CICEngineParams`** : `CVehicleEngineParams`, and **`CICEngineProperties`** : `CVehicleEngineProperties` (the part):

- `vpp_pgrTorque` (moved from SS4's `CVehicleEngineParams`): torque [Nm] per rpm (none: 400 Nm);
- `vpp_fMomentOfInertia`;
- `vpp_fMinSpeed` / `vpp_fMaxSpeed` (1000 / 6000 rpm; no torque at max: the rev limiter);
- `vpp_fBrakingTorque`.

**Wheels**: `CVehicleWheelProperties` : `CGroundPropulsorProperties` : `CVehiclePropulsorProperties` :
`CVehiclePartProperties`. Its members are `vpp_idBone`, `vpp_idSteeringBone` and `vpp_bDriving`. Its params are
`CVehicleWheelParams` (`vpp_fRadius` 0.5, `vpp_fWidth` 0.4, `vpp_fMaxBrakingTorque` 1500 Nm). The wheel's look uses a
Fusion `CWheelAdjuster`:

- the wheel bone rolls with the vehicle's speed and slows down in the air;
- the steering bone turns with the wheel's steering (about its own up axis: a raked fork turns about its rake);
- the suspension bone moves along its own up axis with the suspension: it is where the model has it when the
  suspension is as long as there, higher when it is shorter, and lower in the air (rest length).

**Suspensions**: `CTelescopicSuspensionProperties` : `CVehicleSuspensionProperties`, with `vpp_idSuspendedPart` (the
wheel's part name), `vpp_idSuspensionBone` and `vpp_fHardpointOffset` (where the hard point is on the line from the
suspension bone to the wheel, counted toward the wheel; see "Building a vehicle"). Its params are
`CTelescopicSuspensionParams` : `CVehicleSuspensionParams`:

- `vpp_fSuspensionStiffness` (150000 N/m);
- `vpp_fSuspensionCompressionDampingCoefficient` and `vpp_fSuspensionReboundDampingCoefficient` (1000);
- `vpp_fSuspensionRestLength`, `vpp_fSuspensionMinLength` and `vpp_fSuspensionMaxTravel` (1 m).

SS4's values are per wheel. The raycast joint's are per kilogram of the vehicle, so the plugin divides by the
chassis mass. It also raises the joint's max suspension force so that a heavy vehicle does not sit on its bump stops.

**`CTwoWheelVehicleSteeringParams`** : `CVehicleSteeringParams`, which creates the `CTwoWheelVehicleSteering`
(`vs_pvwFrontWheel`, `vs_pvwRearWheel`):

- `vsp_idFrontWheel` "Front wheel", `vsp_idRearWheel` "Back wheel": the two wheel parts. A named wheel part that is
  missing is reported in the log, as SS4 does. Without its front wheel the bike does not steer.
- `vsp_fMaxSteeringAngle` (30 deg), times `vsp_pgrMaxAllowedSteeringAngleRatioForVelocityGraph` (a ratio per speed;
  none: 1).
- `vsp_fSteeringOutAcceleration` (30) and `vsp_fMaxSteeringSpeed` (90 deg/s): the steering's speed grows by the
  acceleration once per SS4 physics step, up to the max speed, and never goes past the target angle. Here it grows
  by the acceleration times 60 per second (SS4's physics at 60 steps a second), whatever Fusion's step is.
  `vsp_fSteeringInAcceleration` (30) is declared like SS4's; SS4's code never reads it.
- The driver's steering is damped first, like SS4's vehicle damps it, by the vehicle's own
  `vp_fSteeringOutDampingFactor` and `vp_fSteeringInDampingFactor`. Fusion's `CVehicleParams` has both (default 10).
- The lean (positive = left), SS4's formula:
  - below 5 m/s, the idling lean, fading out with the speed. SS4's steering has 10 deg written in its code; here it
    is the two-wheeled behavior's `vbp_fIdlingLeaningAngle`, whose default is the same 10 deg (10 deg without the
    behavior);
  - in the air, none;
  - else the lean that balances the turn: tan = v^2 / (g R), with R = wheelbase * cos(current lean) / (cos(caster 10
    deg) * steering angle). SS4 then applies it over the tire's crown: asin(t sin(lean) / (h - t)). Here t is half the
    wider tire's width and h the height of the chassis' centre over the ground, both from the wheels. The result is
    at most `vsp_fMaxLeaningAngle`.
- `vsp_fLeaningOutDampingFactor` and `vsp_fLeaningInDampingFactor` (3 and 3): the lean is damped toward that value.
- `vsp_fMaxLeaningSpeed`: how fast the bike leans. SS4's default is 0. In SS4, 0 freezes the bike's roll; here 0
  leaves the raycast joint's own 180 deg/s.

**`CTwoWheeledVehicleBehaviorParams`** : `CVehicleBehaviorParams`, which creates the `CTwoWheeledVehicleBehavior`
(`vb_pjoBalanceJoint`, `vb_bBalanceBanking`, `vb_bShouldFallDown`, `vb_pvwFirstWheel`, `vb_pvwSecondWheel`):

- `vbp_fFlyBalancingSpeed` (30 deg/s): after 0.1 s in the air, the bike turns toward flying nose first, at most this
  fast, and stays upright. Its nose follows its velocity, but only the rising part counts: a falling bike keeps its
  nose level. All of its turning is replaced, as in SS4.
- `vbp_fIdlingLeaningAngle` (10 deg, 0..60): the steering's idling lean (see above).
- `vbp_fMaxLeaningAngle` (30 deg), `vbp_fLeaningTorque` (4000 N-m) and `vbp_fLeaningDampingFactor` (3): declared
  with SS4's names, ids and defaults. SS4's code reads none of them. The steering's own values do this work.
- Its balance (`vb_bBalanceBanking`), as in SS4:
  - on when a rider gets on;
  - on when the rider gets off at a standstill: the bike is parked;
  - off when the bike takes damage while nobody drives it. Then it falls over.
- A rider who gets off at more than 0.1 m/s makes the bike steer fully to one side (`vb_bShouldFallDown`), away from
  the side it drifts to (if it does not drift, a random side). This lasts until it is slower than 1 m/s. Meanwhile
  the wheeled behavior brakes it to a stop, as it does whenever nobody drives.

Here is how SS4's events and physics map onto Fusion's:

- **Getting on and off.** SS4's vehicle turns off when its rider gets off and on when a rider gets on. Fusion's does
  not, so the behavior treats the player getting on or off (the vehicle's operator) like TurnOn and TurnOff. Fusion's
  TurnOn and TurnOff work too.
- **Damage.** SS4's vehicle tells its behaviors when it takes damage. Fusion's does not, so the behavior watches the
  vehicle's `en_tmLastDamage`. "Nobody drives" means no operator and no AI driving it.
- **Falling over.** In SS4, disabling the balance joint lets the physics drop the bike. Fusion's raycast joint would
  keep a vehicle with 2 wheels upright, so the behavior turns it toward lying on its side. It falls to the side it
  leans to (if upright, a random one), faster and faster, like a pendulum of the chassis' height. When it is balanced
  again, it rights itself at the steering's max leaning speed (0: the joint's own 180 deg/s). With the Solver model,
  the steering stops holding it and the physics drops it.

**Runtime classes**: `CWheeledVehicleBehavior`, `CTwoWheeledVehicleBehavior`, `CGroundPropulsion`, `CGroundSteering`,
`CTwoWheelVehicleSteering`, `CICEngine`, `CVehicleWheel`, `CTelescopicSuspension`, `CSimpleTransmission`,
`CManualTransmission`, and the abstract `CVehiclePropulsor`, `CGroundPropulsor`, `CVehicleSuspension` and
`CVehicleTransmission`. Like the tank's turret behavior, they are not
saved with the game: Fusion's vehicle marks its components as not saved.

## Driving

- **The player** in the driver's seat (the vehicle's operator):
  - W / S: throttle and brake. S at a standstill reverses; W while rolling backwards brakes.
  - A / D: steering.
  - Jump: the handbrake.
  - Alternative fire: the turbo, if enabled.

  These come from the operator's movement keys (`pci_vOperatorRelMove`).
- **The AI and scripts**: the vehicle drives toward the puppet's desired movement (`en_vDesiredTempoAbs`), which is
  what Fusion's AI and scripts set for any puppet:
  - it steers toward it and slows down in sharp turns;
  - if the desired movement is behind it and the vehicle is slow, it reverses.
- **Nobody drives**: the vehicle brakes to a stop and holds.
- **A two-wheeler** drives the same way. It leans into turns by itself; there are no lean keys. If the player gets
  off at speed, it brakes and steers to one side until it is slower than 1 m/s.
- The vehicle runs while it is turned on, or while a rider is in its operator seat (SS4 turns its vehicle on for its
  rider). Fusion turns it on when a rider takes its operator seat (see "Building a vehicle") and off when the operator
  gets off; scripts can call TurnOn/TurnOff. A vehicle turned off while its rider stays on it (submerged, or a
  script's TurnOff) stays off until its TurnOn or until a rider gets on again. With nobody on it, its own AI drives it
  also when it was never turned on (SS4's AI rider would turn it on), but not after the vehicle's TurnOff, until its
  TurnOn.
- **Fusion's vehicle control**: when the puppet's move type is "drive steer look" (`en_mtMoveType`
  `MT_DRIVE_STEER_LOOK`), the desired tempo is not a velocity: its x steers (to the right) and its z drives (backward),
  as Fusion's hovercraft reads them. The vehicle reads them so too.
- **Asleep**: the chassis body is woken (its own Activate) in every step in which someone drives the vehicle, and for
  a second after the plugin binds it to the physics. A parked vehicle that nobody drives may sleep.
- The vehicle HUD needs nothing new. Fusion's vehicle HUD elements show what they showed before.

## What of SS4's wheeled vehicle is not here

| SS4 member or class | Why |
|---|---|
| `vbp_fRaycastSpeedTrigger` | SS4 switches between the solver and the raycast model at a speed. Fusion's mechanism has one or the other; switching would take the wheel bodies out of the mechanism. |
| `vbp_fSubmergedTimeToDestroy` | There is no safe way to destroy the vehicle from inside its own step in Fusion (in multiplayer too). It turns off instead (`vbp_fSubmergedTimeToDisable`). |
| `vbp_bTeleportToTheNearestRoad` and the three submerged-teleport values | Fusion has no road network. |
| `vbp_asmSpeedMultipliers` (speed per ground material) | It would need the ground material under each wheel. |
| `wvsas_bUseHandlebar` | Fusion's skeleton adjuster always turns about the heading axis, which is the handlebar way. |
| `CVehicleWheelParams`: mass, tire thickness, material, touching materials, slip, slip-angle and camber curves, physics subdivisions, damage per wheel speed, tire smoke, sound scheme | SS4's tire model and effects. Fusion's raycast joint has its own tire friction (the joint's friction slip). |
| `CICEngineParams` engine and exhaust sound schemes, exhaust smoke; `CICEngineProperties` exhaust attachments | Effects and sounds of SS4's vehicle framework, which Fusion does not have. |
| `CVehiclePropulsorProperties::vpp_ulFlags` (add force / add torque) | Flags of SS4's own wheel physics. |
| SS4's other vehicle kinds: caterpillar tracks with dual drivetrain steering, hydraulic suspensions, air propulsion, airplane and helicopter steering, jet engines, propellers, wings, vehicle weapons, script behaviors, and the `_SaveData` classes | Not wheeled vehicles: not part of this port. |
| `CTwoWheeledVehicleBehavior_SaveData`, `CTwoWheelVehicleSteering_SaveData` | SS4's save system. Fusion's vehicle does not save its components (see "Runtime classes"). |
| The two-wheel steering's adjustment of SS4's force and torque accumulators (after it sets the lean) | SS4's own vehicle physics adds forces into accumulators of the vehicle entity. Fusion's physics has none; its raycast joint applies its forces itself. |
| SS4's rider animation on the bike, with the commands `plcmdVehicleLeanForward` and `plcmdVehicleLeanBackward` | The rider's animation is the only SS4 code that reads the two commands (the same code puts the rider's hands on the handlebars). They lean the rider's pose forward or back; the bike's physics does not read them. Fusion has no SS4 riders: its operator is the player. |
| Fly balancing with the Solver model | It needs to know when the wheels leave the ground, which only the raycast joint tells. |

## Without the plugin

The vehicle stays Fusion's own `CVehicleEntity`; the plugin adds only the classes of its components. A level or a
params file that uses them, opened by an editor or a game without the plugin, loads as a Fusion vehicle without
SS4's components. This is what the program's code does (its reader of binary files and its vehicle):

- For every class it does not know, the reader writes "Unknown type ..." to the log and goes on. The file describes
  the members of each of its classes, so the reader skips their data. It makes no objects of them.
- A pointer to such an object is left empty (null): the reader's assignment of a pointer takes an empty one without
  an error.
- The vehicle's parts list (`vp_apvppVehicleParts`) gets none of them: the reader adds a missing object to a list of
  pointers only if the member allows empty entries (flag 0x2). That member's flags are 0x2039.
- The propulsion and the steering are then empty, and so are the plugin's entries in the behaviors list. Fusion's
  vehicle checks each of those for null when it sets itself up, and skips them.

So such a vehicle stands there: its model, its physics (the raycast joint is Fusion's) and its seats, with nothing to
drive it. It does not crash the program. Saved again without the plugin, it loses its SS4 components for good.

A class of its own for the vehicle (derived from `CVehicleEntity`) would make the vehicle disappear without the plugin
instead. But it would be a new entity class in the program's entity system (with its properties class, its network
description and saved games), every vehicle already placed would have to be placed again, and the plugin would
change more than the components of a vehicle. The components alone need none of that, and a level loads without
them. So the plugin keeps extending Fusion's vehicle.

## Finding and checks

When the program loads it (the loader loads plugins into `Sam2017_SeriousEditor.exe` and `Sam2017_Unrestricted.exe`
only), the plugin:

- skips if a copy of it was applied already (its environment variable, or its stub block next to the program);
- finds its places (`src/places.h`, a set for the editor and one for the game, made by `tools/gen_sigs.py` from the
  six exes; `tools/gen_expect.py` holds their analysis):
  - by a pattern of the program's code around the place, found exactly once (the addresses that differ between
    builds, and the bytes the plugins of the set change, left out);
  - through the program's type descriptions: the function tables of classes (the metadata functions of
    `CWheelAdjuster`, `CWheeledVehicleSkeletonAdjuster`, `CVehiclePartProperties`, `CVehicleBehaviorParams`, the
    construct function of `CVehicleEntity`), the type slots of the classes, the initializer that registers the
    stream with `CVehicleEngineProperties`;
  - read from a place found before: a vtable entry (the vehicle entity's virtual functions, CResource's, the dynamic
    body's...), a call or an address in its code, the only call of a function (the call it redirects);
- reads from the type descriptions the offsets of the 87 members it reads or writes, and the sizes of 3 classes, by
  name (`k_metaOffsets`, `k_metaSizes` in `src/places.h`);
- checks there the sizes of the 14 classes its own classes derive from or read, the offsets of 29 members they use,
  and the types of 25 members it reads;
- checks the 73 functions it calls or relies on, each as a whole: the vehicle entity's virtual functions that call its
  components (the interface its classes answer) and their two helpers, the program functions it calls, CResource's
  virtual functions its resource classes keep, the dynamic body's angular velocity and Activate, a value graph's
  value, the wheel and skeleton adjusters' apply functions, the raycast joint's leaning and the step that calls it,
  the member parser of the declarations, and the functions around the call it redirects;
- checks that the call it redirects still calls the initializer.

If something is not found exactly once, or differs, it changes nothing and says what in the log file and a message
box.

## Other plugins

Every Sam2017 plugin was checked against every other one with a test program that maps each original exe, loads the
plugins in a given order the way the loader does (`_PortTools/probe`), runs their install and compares the program
before and after. On 11 December 2026, with all twelve plugins as they are now (each not tied to a build):

- No two plugins change the same bytes, or bytes within 32 bytes of each other, in any of the six builds, and each
  changes exactly the same places when they are all installed as when it is alone (87 changed ranges in the editor of
  2019, 79 in each editor of 2026, 43 in each game; the counts include the three places in the editors that
  MoreConsoleCommandsSED changes only when its `asi_ns_bSignatures` is set to 0). SS4Vehicles changes 4 bytes in each
  build. `test/run_probe.sh <folder with the .asi files>` repeats this check.
- Every ordered pair of plugins (132 pairs, in an editor and in a game): each plugin gives the same result with the
  other one loaded before it as alone.
- All of them installed together apply, loaded in alphabetical order, in the reverse order and in random orders, on
  the six builds: 12 of 12 in the editors, and 7 of 7 in the games, where the other 5 are editor plugins.
- No other plugin declares any of these class names, or touches `CVehiclePartProperties`.

One interaction had to be fixed for that. This plugin reads members of `CPuppetEntity` (for example
`en_vDesiredTempoAbs`) from the program's type descriptions, and the stream that declares `CPuppetEntity` is the one
AutoPatrol registers a changed copy of. Until 7 December AutoPatrol (like MultiSpawnerOrder for the Multi spawner)
replaced the whole static initializer that registers it, so a plugin loaded after it no longer found the program's
own declarations. Now AutoPatrol and MultiSpawnerOrder redirect only the call (the `lea rcx,[stream]` of the program
stays), and the readers of the type descriptions of all the plugins accept a registration whose call another plugin
redirected; so this plugin finds `CPuppetEntity` whether AutoPatrol is loaded before or after it. What AutoPatrol and
MultiSpawnerOrder register is unchanged.

## Tests

`test/` holds the harness (Linux). It maps each original exe, loads the plugin with a fake kernel32 and runs the
program's own code. 54 runs pass: 9 modes on 6 builds, 132 checks in the full mode. What the plugin must have found in
each build comes from `test/exe_expect.h`, written by `tools/gen_expect.py` from the analysis of each.

- **Install**: the call redirected to the plugin's stub, and the plugin pinned.
- **Registration**:
  - the program's basic types, its Core module and the game module's 1201 declaration calls run, and the
    redirected call registers the table;
  - the program's types are checked: the 36 names, as the program's type lookup finds them; members (code and
    display names, offsets); the metadata functions in each type's function table;
  - inheritance against Fusion's own vehicle classes;
  - the part params' flags: 0xb in the editors (New), 0x8 kept in the games.
- **Objects of every class**, made and deleted through the functions the program got:
  - SS4's defaults, including those that come from base classes;
  - arrays of gears;
  - a `Ptr<>` reference released at deletion, and a resource deleted by the program when its last reference goes;
  - nothing leaked.
- **A vehicle** set up and stepped the way `CVehicleEntity` does it, on a made-up mechanism with a raycast joint of 4
  wheels. It was checked for (besides what the log says):
  - the wheels' params and suspension in the joint;
  - engine forces in 1st gear, including the joint's own forward;
  - the upshift to 2nd gear at 20 m/s, and no drive above max velocity;
  - brakes, the handbrake and engine braking;
  - Ackermann steering: 35.3 and 26.0 deg at 30 deg;
  - the adjusters: steering, suspension, rolling, steering wheel and speedometer;
  - the turbo and its use-up;
  - the AI driving ahead, steering, and reversing;
  - stopping without a driver;
  - Fusion's vehicle control (move type "drive steer look"): ahead and steering right;
  - the calls a wrapped behavior gets;
  - turning off when submerged (the player on it), and running again when the player gets off and on;
  - the log lines of riders getting off and on;
  - the teardown, which leaves nothing behind.
- **A two-wheeler**, on a raycast joint with 2 wheels and a balance joint, with both behaviors. It was checked for:
  - the plugin's banking and pitch against the program's own Euler angle function;
  - the wheels found by name; the balance joint taken and enabled;
  - the idling lean (10 deg, damped) and the leaning speed in the joint;
  - the steering's speed growing per SS4 step, and the front wheel at 30 deg;
  - SS4's lean of a turn at 15 m/s: 0.1999 rad, worked out by hand from the formula;
  - without the joint, the body turned at the max leaning speed, the rest of its turning kept;
  - fly balancing: not before 0.1 s, then nose up at 30 deg/s when rising;
  - a rider getting off at speed (steering to the side until it is slow), parking, damage without a rider (balance
    lost, the fall at the pendulum's speeds), and getting on again;
  - the base behavior's answers (the chained call, the speed multiplier 1);
  - the teardown: the joint's values and the balance joint put back, nothing left.
- **SS4's Bike_Chopper as built in Fusion**: the model's skeleton with the chopper's bones (their rest placements from
  its .skl), stretched 1.2; a raycast joint with 2 wheels as the editor makes them (no connection point); wheel parts
  without wheel bones; SS4's two telescopic suspensions with their hard point offsets (-0.3, -0.2) and lengths. It was
  checked for:
  - each wheel's hard point and suspension direction against the same geometry worked out from the bones in the
    test (the line from the suspension bone to the wheel bone, 0.36 and 0.24 m above the wheel bones);
  - the axles; the radius, width and suspension lengths stretched 1.2; the stiffness and damping per kilogram; the
    wheelbase from the wheel centres (2.1485 m);
  - the wheel bones taken by name (logged) and the 2 wheel adjusters with their wheel, fork and suspension bones;
  - the suspension bones where the model has them at the modeled lengths, 5 cm up in the model when compressed 6 cm,
    down at the rest length in the air;
  - bound when its behavior is made (before its first step), the body woken, and the log lines of the binding (each
    wheel's place and suspension, the ray category), of the model ready, the first step and a status line;
  - the joint set up anew with the template's values (no connection point, 5.88 per kg, radius 0.5): bound again in
    the next step, the body woken and kept awake about a second (60 steps);
  - asleep with nobody driving: not woken; its AI driving it: woken in every step;
  - the log line for seats without an operator seat;
  - its AI driving it without a TurnOn first; no drive after the vehicle's TurnOff, and driving again after its TurnOn;
  - the teardown: nothing left.
- **The other modes**: loaded late, two copies (and a third with the marker variable cleared: found by its stub
  block), a changed call (not found: not applied), changed code it relies on (the vehicle entity's virtual function
  388: not applied, "not compatible"), a member it reads renamed in the type descriptions (`member`: not applied, the
  member named), another program (nothing done), and another build with the same code (`wrongbuild`: applied, and the
  registration runs as in `full`).

Run `test/build.sh` and then `test/run_all.sh` (it takes the exes of 27 November 2026 as `Sam2017_SeriousEditor_1.exe`
and `Sam2017_Unrestricted_1.exe`; their harnesses are those of 19 November 2026 with the addresses of `addr_2026b.txt`
and `addr_game2026b.txt`). `test/run_probe.sh <folder with the .asi files>` runs the check against the other plugins
described above.

Not tested: driving in the running game or editor (Windows only), and the Solver model with real wheel bodies. Nor
does the harness test how the bikes feel with Fusion's physics. Some things depend on how the model is built:

- The wheel bone's roll assumes the bone's axes are the vehicle's (X right, Y up, -Z forward).
- The suspension bone moves along its own up axis (Fusion's `CWheelAdjuster`), SS4's along the line to the wheel:
  for Bike_Chopper's bones these are 3 and 4 degrees apart.
- The wheels placed from the bones assume that Fusion stretches the mechanism with the model, as it stretches a
  puppet's collision.
- The Solver model assumes the `CWheelJoint` axes are in the chassis's frame.

## Source

- `src/Sam2017_SS4Vehicles.c`: install, the hook, DllMain.
- `src/ss4v_classes.h`: the classes, their metadata functions and vtables, and the vehicle logic.
- `src/ss4v_decl.h`: the table of declarations.
- `src/ss4v_engine.h`: the program's functions and data it uses.
- `src/ss4v_platform.h`: the Windows side.
- `src/places.h`: what it looks for in the program, generated by `tools/gen_sigs.py` (with `_PortTools/sigkit`;
  `python3 tools/gen_sigs.py`, the exes in `SAM2017_EXES`). It runs `tools/gen_expect.py`'s analysis of the six
  original exes, which derives every address and offset from the program's code and metadata and asserts the vehicle
  framework's calls, the members' types and the base classes' sizes (also of the model, skeleton and mechanism
  members the wheels are placed by, and the layout of `CStaticArray` in the program's own reader of it); from that it
  makes the patterns, the derived places and the checks of each program, and the tables of members, classes and
  types the plugin reads and checks in the type descriptions. `tools/gen_expect.py` also writes `test/exe_expect.h`
  (what each build has) for the tests.
- `src/build.sh`: builds the .asi with clang and lld, without a Windows SDK or C runtime.

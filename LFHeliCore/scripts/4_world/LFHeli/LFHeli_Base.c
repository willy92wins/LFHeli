// ============================================================================
// LFHeli_Base - reusable Core for the LFHeli custom helicopter (phase 1).
//
// A CarScript-as-aviation entity (native Helicopter/HelicopterScript are stubs).
// Server-authoritative kinematic flight tick with a state machine, a single
// per-tick snapshot, fail-closed inputs, an adaptive net-sync bank, the W0
// spike harness, the W2 kinematic solver, and the W3 envelope stabilizer. Flight
// keeps the body simulated/awake (dBodyActive ACTIVE) and trusts native CarScript
// replication for the client pose (RFFS approach); the client smoothing pass is
// disabled but retained. X.6 closes the flight-state transitions; W4 binds inputs.
//
// Load-bearing: CarScript's ctor registers only POSTSIMULATE/POSTFRAME
// (carscript.c:325-326), so EOnSimulate (EntityEvent.SIMULATE, enentity.c:94,201)
// never fires unless SIMULATE is added here - same as RFFS (Core.c:180-181).
// The script chain extends CarScript, not the config parent OffroadHatchback, so
// every runtime contract OffroadHatchback overrides is restored here explicitly
// (seated pose, get-in, vital parts): base Transport/CarScript otherwise Error or
// block get-in / engine start (R21-008, verified against offroadhatchback.c).
//
// Death is unified through CrashTransition, reachable from EEKilled (any state,
// incl. a PARKED entity the tick early-out never visits) and the tick ruin check;
// EEDelete closes any open spike CSV as incomplete (R21-006/011).
//
// ApplyActuation is the single authoritative per-tick actuator seam (plan 3.4)
// for SetOrientation/SetVelocity, with the binding W2/W3 signature (targets, dt).
// (plan post-R21 changelog, R21-009), so a W0 NO-GO pivots kinematic->force in
// one place.
// ============================================================================

enum LFHeliState
{
    PARKED,               // 0 - idle; early-out before snapshot (SC-012)
    SPOOLING,             // 1 - rotor spooling up/down; no flight solve
    GROUND_READY,         // 2 - spun up on the ground; no full solve
    FLIGHT,               // 3 - full W2/W3 pipeline
    EMERGENCY_RECOVERY,   // 4 - stabilizer forced to max gain (W3)
    CRASHED,              // 5 - dead; early-out
    SPIKE                 // 6 - W0 harness scripted trajectory
}

// Preallocated actuator target holder (SetOrientation + SetVelocity inputs).
// m_LiftMagnitude / m_Up feed the D3-2/D3-3 force commit; unused on the pure
// kinematic path.
class LFHeliTargets
{
    vector m_Orient;
    vector m_Velocity;
    float m_PitchRate;
    float m_RollRate;
    float m_YawRate;
    float m_PendulumRoll;
    float m_PendulumRollRate;
    float m_LiftMagnitude;
    vector m_Up;
}

class LFHeli_Base extends CarScript
{
    // Rotor spool + readiness (SPOOLING budget, not a flight solve).
    static const float ROTOR_READY = 0.9;       // spin at which SPOOLING -> GROUND_READY
    static const float MOUNT_WAKE_S = 12.0;   // failsafe accept->command + damage wake
    // The server body scan walks every player (GetPlayers + per-player vehicle
    // command) from EOnFrame, so an idle PARKED hull would cost H*P*F checks/s
    // forever. Cache the result for this long: at most 4 scans/s per heli, and a
    // bare vehicle command with no crew and no mount window may lag by this much.
    // Occupied seats and the mount window are checked before the cache, so those
    // still wake the hull in the same frame.
    static const float BODY_SCAN_INTERVAL_S = 0.25;
    static const float SLEEP_MAX_SPEED_MPS = 0.5;   // PARKED sleep gate: |v| above this is not settled
    static const float SLEEP_MAX_AGL_M = 0.4;       // PARKED sleep gate: AGL ceiling; also caps hand-tuned TouchdownAglM
    static const float SLEEP_WARMUP_S = 3.0;        // physics grace before the first sleep, see OnFirstServerStep
    static const float SUNK_MIN_M = 0.15;           // restored deeper than this under its rest height: raised
    static const float SUNK_MAX_M = 8.0;            // deeper than this it is not a hull that sank by starts
    static const float SUNK_CLEARANCE_M = 0.05;     // a raised hull settles from this height
    static const float STORED_PLACE_MAX_M = 5.0;    // farther than this from the hull, the stored place is not used
    static const float ROTOR_IDLE  = 0.05;      // spin at which a down-spool settles to PARKED
    static const float ROTOR_SPOOL_TAU = 3.0;   // spool / down-spool time constant (s)

    // Visual rotor spin (client-side cosmetic, phase-2 model). Independent of the
    // flight-spool scalar m_RotorSpin (server/owner-only, NOT synced to remote viewers):
    // each client ramps a LOCAL spin scalar toward the natively-synced EngineIsOn() and
    // advances a looped animation phase. Rev/s kept modest so the baked rotor mesh reads
    // as spinning without strobing at low frame rates (tunable).
    static const float ROTOR_VIS_SPOOL_TAU = 3.0;      // client spin-up/down time constant (s)
    static const float MAIN_ROTOR_REV_PER_SEC = 2.0;   // main rotor visual revolutions / s
    static const float TAIL_ROTOR_REV_PER_SEC = 3.0;   // tail rotor visual revolutions / s

    // Reject denormal dt while preserving the last finite state (flight_sim_ref.py:81-83).
    static const float DT_MIN = 0.000001;

    // Server/client authority liveness probe cadence. Lowered 5.0 -> 1.0 on 2026-08-13:
    // at 5 s a full cell yielded 13 samples per side, below the >=18 positive witness that
    // B3 of the flight battery requires, so B3 could only ever return INCONCLUSO. The tighter
    // cadence also shrinks the enter<->AUTH pairing window from 5 s to 1 s, which is what makes
    // "the AUTH in force for this enter" a defensible claim instead of a temporal guess.
    static const float AUTH_PROBE_INTERVAL_S = 1.0;

    // Diagnostic probes are armed only by -lfheliFlightProbes on DIAG processes.
    // Thresholds describe the largest between-tick residual treated as integrable.
    static const float FRAME_PROBE_POS_THRESHOLD_M = 0.50;
    static const float FRAME_PROBE_VEL_THRESHOLD_MPS = 4.0;
    static const float FRAME_PROBE_HEARTBEAT_S = 2.0;
    static const float FRAME_PROBE_MUTANT_OFFSET_M = 5.0;
    static const float AH_PROBE_INTERVAL_S = 0.10;
    static const int PROBE_FLOAT_TEXT_MAX = 16;

    // P3: persistent collective lever, equivalent to RFFS's 0..20 levels. Level 10
    // maps to the old neutral input (0), so the flight model and tuning stay unchanged.
    // Held input moves the continuous mirror at the v11 ramp rate; the integer
    // level remains the rounded 0..20 representation.
    static const int COLLECTIVE_LEVEL_MIN = 0;
    static const int COLLECTIVE_LEVEL_NEUTRAL = 10;
    static const int COLLECTIVE_LEVEL_MAX = 20;
    static const float COLLECTIVE_NET_STEP = 0.01;     // the precision m_CollectiveNet is registered with

#ifdef DIAG
    // Consecutive invalid-dt ticks tolerated before an active spike is aborted (R21-013).
    static const int DT_INVALID_BUDGET = 20;
#endif

    // D3-1 touchdown contact path. Freshness is shorter than the hold so a
    // single graze cannot arm the counter; the AGL ceiling covers the measured
    // slope case (origin-AGL 2.1) with margin while excluding low-flight
    // scrapes; |Normal[1]| above the minimum keeps any slope up to 60 deg and
    // rejects near-horizontal side contacts.
    static const float TOUCHDOWN_CONTACT_FRESH_S = 0.10;
    static const float TOUCHDOWN_CONTACT_AGL_MAX_M = 2.5;
    static const int TOUCHDOWN_CONTACT_HOLD_TICKS = 8;
    static const float TOUCHDOWN_CONTACT_NORMAL_MIN_Y = 0.5;
    // Owner takeoff window: the mirrored FSM pair is trusted only this long after the last
    // full-bank restore. Measured rewind spacing around liftoff: p50 0.25 s, max 0.55 s.
    static const float OWNER_MIRROR_FRESH_S = 1.0;
    static const float ENGINE_ORDER_WAIT_S = 3.0;    // longest wait for the server to show an engine order
    static const float ENGINE_ORDER_RETRY_S = 0.05;  // an order needs a simulation step to show here
    static const int ENGINE_ORDER_RETRIES = 6;
    // The contact path must see a SETTLED airframe, not merely a low one. An
    // airframe caught on a small ground feature keeps contact while still
    // travelling vertically, and completes the hold in the air: GroundClamp then
    // zeroes its velocity half a metre up with the CoM at 1.295 m and it topples.
    // Measured over 70 such rollovers, the hull was moving 0.30-2.38 m/s when the
    // gate fired (>= 0.060 m across one hold), while a settled airframe moves
    // 0.0006 m/s at p95 of 4154 samples (0.0001 m across a hold) - the two do not
    // overlap. Anchoring on the AGL where the hold began and requiring it to stay
    // inside this band separates them; 0.02 m sits 200x above settled noise and 3x
    // below the slowest rollover. A per-tick velocity limit does NOT substitute:
    // a bouncing airframe passes it at the apex, which is why TouchdownVyMaxMps
    // 1.0 -> 0.20 only took the rollover rate from 79% to 33% (run 20260902-tdg3).
    static const float TOUCHDOWN_CONTACT_AGL_DRIFT_MAX_M = 0.02;
    // Height is not enough on its own: an airframe toppling over a skid
    // rotates about its contact point with the origin's height nearly fixed,
    // and two rollovers completed the hold inside the band on 15.8 mm and
    // 1.2 mm of drift. Roll separates them: over 7536 settled samples the
    // rate stays at 0.145 deg/s at p99 (0.029 deg across one hold) while the
    // second before a rollover runs at 6.96 deg/s median (1.39 deg per hold),
    // a 48x gap. 0.5 deg fires on 0 of those 7536 settled samples and sits
    // below the rollover median. A roll wrapping past +-180 yields a large
    // delta, which resets the counter - the safe direction.
    static const float TOUCHDOWN_CONTACT_ROLL_DRIFT_MAX_DEG = 0.5;

    // DIAG-only auto-conditioning: self-trigger OnDebugSpawn (parts + fluids) so test
    // helicopters stay drive-ready when spawned. Retail builds skip the consumer and
    // preserve normal vehicle conditioning.
    static const bool AUTO_CONDITION_ON_SPAWN = true;

    // SF-8: snapshot, FSM, solver and actuation run only on the server.
    // Clients retain input priming, native CarScript replication and presentation probes.

    // Client presentation smoothing (the 3.7 pass). DISABLED: LFHeli trusts the
    // CarScript's native replication for the client pose, like RFFS. The 3.7
    // dead-reckoning + per-frame SetPosition fought native replication and caused
    // the rubberband. Kept inert (not deleted) so one flip A/B-tests native vs
    // smoothed feel under dBodyActive(ACTIVE); removed in cleanup once confirmed.
    static const bool CLIENT_SMOOTHING_ENABLED = false;

    protected bool  m_LoggedCrewGeom;         // one-shot crew geometry dump (front B)
    protected bool  m_LoggedWheelCensus;      // one-shot wheel census on each simulation side
    protected float m_MountWakeUntil;
    protected float m_BodyScanNextTime;       // server: earliest tick to rerun the player scan
    protected bool  m_BodyScanResult;         // server: cached result of the last player scan
    protected float m_SleepWarmupUntil;
    protected bool  m_ServerStepSeen;         // server: the physics already ran for this hull
    protected bool  m_SunkCheckPending;       // server: restored from storage, height not looked at yet
    protected vector m_StoredPlace;           // server: where the hull was created or restored, see RaiseSunkHull
    protected ref array<Man> m_PlayerScratch;
    protected bool m_SleepStreakActive;
    // The 75 ms correction tau spans three measured 40 Hz proxy updates; 150 ms is a
    // six-update fail-safe horizon. Only used when CLIENT_SMOOTHING_ENABLED.
    static const float CLIENT_SMOOTH_CORRECTION_TAU = 0.075;
    static const float CLIENT_SMOOTH_STALE_S = 0.150;
    // LF-001: the ex-owner client keeps presenting the last pre-possession proxy snapshot
    // (the spawn pose) after it leaves the seat and receives no further transform updates
    // (exit3-06/08: a client SetPosition reverts within 50 ms, a 10 cm server move never
    // arrives). Re-registering the network tree makes every client rebuild the proxy at
    // the authority transform (game.c:707/709; vanilla replaceitemwithnewlambdabase.c:117-123).
    // 200 ms, not 500: the pilot sees the stale proxy for exactly this window before the
// re-registration repairs it (2026-08-19 flight: client presented the hull 140.2 m away
// and 28.5 m below the authority until the resync landed). Measured floor to try.
    static const int EXIT_REMOTE_RESYNC_DELAY_MS = 200;

    // Net-sync presentation bank - fixed order on both sides (E17). m_State and
    // m_RotorSpin remain plain logical fields and are intentionally not registered.
    // The nine registrations below are frozen, with m_EngineOnSync last.
    protected int   m_State;
    protected bool  m_SpikeRunning;
    protected float m_RotorSpin;
    protected int   m_SpikeRunId;
    protected float m_CollectiveNet;
    protected bool  m_RecoverActiveNet;
    protected bool  m_HoverLeverAsked;    // authority: the pilot moves the collective on this step
    protected float m_CollectiveSent;      // what the last SyncThrottle publication carried (server)
    protected bool  m_RecoverActiveSent;

    // Door state (server-authoritative, synced). Baked door geometry is driven by the
    // door_1_open..door_4_open user AnimationSources; toggled by ToggleDoor (server) and
    // reflected on clients via OnVariablesSynchronized. AfterStoreLoad adopts the
    // engine-persisted animation phase for the two OH-1 attachments without adding bytes
    // to the storage stream. m_Door*AnimShown is the last-applied cache (both sides).
    protected bool m_Door1Open;
    protected bool m_Door2Open;
    // Front-door contract cache: an airframe that declares the attachment slot makes
    // doors 1/2 detachable; one that does not carries them as part of the model.
    protected int  m_Door1SlotId;
    protected int  m_Door2SlotId;
    protected bool m_Door1SlotExists;
    protected bool m_Door2SlotExists;
    protected bool m_DoorSlotsResolved;
    protected bool m_Door3Open;
    protected bool m_Door4Open;
    protected bool m_Door1AnimShown;
    protected bool m_Door2AnimShown;
    protected bool m_Door3AnimShown;
    protected bool m_Door4AnimShown;

    // Client-side visual rotor accumulators (cosmetic; see the *_REV_PER_SEC consts).
    protected float m_MainRotorPhase;   // looped [0,1) main rotor animation phase
    protected float m_TailRotorPhase;   // looped [0,1) tail rotor animation phase
    protected float m_RotorVisSpin;     // client-local spin scalar 0..1 (ramps to EngineIsOn)
    protected float m_RotorVisKPerSec;  // dt-invariant ramp base = Pow(EULER,-1/TAU)

    // Static/blur rotor swap (cosmetic, opt-in per airframe via lfheliRotorBlurSwap).
    // Airframes carrying separate static + blur rotor meshes (HH-60G) hide the static
    // pair and show the blur pair above ROTOR_BLUR_SWAP_SPIN; OH-1 / placeholder omit the
    // flag and keep both meshes as authored. Driven from the same m_RotorVisSpin scalar,
    // via user AnimationSources rotor_static_hide / rotor_blur_hide (type="hide" in
    // model.cfg, hideValue midpoint 0.5). Hide semantics verified against A6_SR2M
    // model.cfg:49-57 (in-game): type="hide" hides at source >= hideValue, no unHideValue.
    static const float ROTOR_BLUR_SWAP_SPIN = 0.25;   // spin fraction at which blur takes over
    protected bool m_RotorBlurSwap;     // cached lfheliRotorBlurSwap (both sides, EEInit)
    protected bool m_HasFlir;           // cached lfheliHasFlir (both sides, EEInit)
    protected bool m_PredictCollective; // cached lfheliPredictCollective (both sides, EEInit)
    protected ref LFHeliOwnerSync m_Sync; // lfheliOwnerExact (both sides, EEInit), null = entity pose
    protected float m_RotorRestS;       // time since the last pass over a stopped rotor (client)
    protected float m_FuelHours;        // cached lfheliFuelHours (EEInit), 0 = native fuel use only
    protected float m_FuelBurnS;        // flight seconds still to be charged (server)
    protected bool m_HasPipper;         // cached lfheliPipper*MS pair (both sides, EEInit)
    protected vector m_PipperNoseMS;    // model-space pipper boresight nose point
    protected vector m_PipperTailMS;    // model-space pipper boresight tail point
    protected bool m_HasCrewSeatCount;  // cached lfheliCrewSeatCount (both sides, EEInit)

    // The HH-60G client frame probe uses persistent scalars to avoid per-frame allocations.
    protected float m_FpsWinAccum;
    protected int m_FpsWinFrames;
    protected int m_FpsWinCount;

    // Server-side tuning + preallocated tick buffers (zero new in tick, ENF-R8).
    protected ref LFHeliTuningData m_Tuning;
    protected ref LFHeliSnapshot   m_Snap;
    protected ref LFHeliInputs     m_Inputs;
    protected ref LFHeliTargets    m_Targets;
#ifdef DIAG
    protected ref LFHeliSpike      m_Spike;
#endif

    // Server-side scratch.
    protected float m_SyncAccum;          // sync-throttle accumulator (keeps its remainder)
    protected bool  m_SyncFlightCadenceLast;  // cadence in effect on the previous SyncThrottle call
    protected float m_RotorSpoolKPerSec;  // precomputed dt-invariant spool decay base
    protected bool  m_LoggedFirstTick;    // first-tick SIMULATE-mask assert
    protected int   m_InvalidDtStreak;    // consecutive invalid-dt ticks (R21-013)
    protected int   m_LiftoffTicks;        // explicit anti-spurious liftoff hold counter
    protected int   m_TouchdownTicks;      // explicit two-tick touchdown anti-flicker counter
    protected float m_OracleHoldS;         // server landing oracle: continuous settled time in GROUND_READY
    protected bool  m_OracleEmitted;       // server landing oracle: one settled line per landing
    protected bool  m_FlightAirborne;      // touchdown is armed only after real airborne AGL
    protected int   m_CollectiveLevel;     // persistent 0..20 lever position; 10 maps to input 0
    protected float m_CollectiveLevelF;    // continuous lever mirror; the int is Round() of this for HUD/net/state

    protected int   m_SyncFireCount;      // sync fires in the current 1 s window (cadence trace)
    protected float m_SyncWindowAccum;    // cadence-trace window accumulator (s)
    protected float m_InputProbeAccum;    // server input-probe window accumulator (s)
    protected float m_YawTelemetryPrevRaw;
    protected bool m_YawTelemetryTracking;
    protected float m_YawTelemetryReleaseHeading;
    protected float m_YawTelemetryReleaseRate;
    protected float m_VertTelemetryAccum;

    // Engine-on presentation sync: native EngineIsOn() does not reach a client
    // that connects after the start (engine looks dead until a mount resyncs
    // native state - 2026-08-03 report). Server-written; remote rotor visual
    // reads it alongside the native flag.
    protected bool m_EngineOnSync;

    // Append-only authority channel. In flight vAuth is measured post-actuation
    // velocity; in PARKED+crew it is the authoritative zero-velocity target.
    protected int m_AuthSeq;
    protected float m_AuthVelX;
    protected float m_AuthVelY;
    protected float m_AuthVelZ;
    protected int m_LastAuthSeq;
    protected float m_LastAuthRecvTime;
    protected vector m_LastAuthVelocity;
    protected bool m_AuthChangedThisFrame;
    protected float m_GroundAuthAccum;

    // Server-side water-contact latch. The soft/violent classification is retained
    // only while submerged so drown suppression cannot leak into a later entry.
    protected bool m_WaterContact;
    protected bool m_WaterContactSoft;

    // Client-only presentation cache. These fields exist on both sides but are
    // touched only behind the client frame guards; no authoritative state writes.
    protected vector m_ClientSyncedPos;
    // Last pose the owner tick presented; the exit snap (LF-001) restores it when the
    // hull is re-presented at a stale non-owner transform on unpossess.
    protected vector m_LastOwnerPos;
    protected bool m_HaveLastOwnerPos;
    protected vector m_ClientSyncedVelocity;
    protected vector m_ClientRenderPos;
    protected float m_ClientSyncAge;
    protected float m_ClientCorrectionKPerSec;
    protected bool m_ClientSmoothingReady;
    protected bool m_ClientSmoothingStale;

    // Preallocated authority/telemetry probe state (no tick allocation).
    protected float m_AuthProbeLastTime;
    protected float m_AuthSolveFed;

    // D3-1 touchdown contact witness + Pawn round-trip log state.
    protected float m_LastContactTime;
    protected float m_MirrorRestoreTime;       // owner-local clock of the last full-bank restore
    protected int m_ContactTouchdownTicks;
    // AGL where the current contact hold began, re-armed whenever the counter is
    // zero. Deliberately NOT carried in LFHeliPawnState: that struct is the
    // serialised prediction payload (LFHeliPawnState.c:105-139), and adding a slot
    // would change the wire format for a field that does not need to survive a
    // rewind. After a correction restores a non-zero counter the anchor is stale,
    // the band check fails, the counter resets and the next tick re-arms it - the
    // failure direction is a delayed touchdown, never an early one.
    protected float m_ContactTouchdownAgl;
    // Roll where the current contact hold began. Same lifetime, same re-arm
    // and same reason for staying out of LFHeliPawnState as the height anchor.
    protected float m_ContactTouchdownRoll;
    protected string m_TouchdownVia;
    protected bool m_ContactWitnessLogged;
    protected bool m_PawnFirstObtainLogged;
    protected bool m_PawnFirstConsumeLogged;
    protected int m_PawnObtained;
    protected int m_PawnConsumed;
    protected int m_PawnReplayed;
    protected int m_PawnLastObtainId;
    protected int m_PawnLastConsumeId;
    protected float m_PawnCountLastLog;

    // F-C owner ground-adjudication probes (preallocated; no tick allocation).
    protected bool m_GndownSettledSampled;
    protected bool m_GndownSettledLast;
    protected int m_GndownSettledTicks;
    protected int m_GndownForceTicks;
    protected int m_GndownEdgeDrops;
    protected int m_GndownEdgeLinesThisWindow;
    protected float m_GndownCountLastLog;
    protected int m_GndownRewindLinesThisWindow;
    protected float m_GndownRewindWindowStart;
    protected float m_RewindDriftAccumS;       // continuous valid drift time across skip rewinds
    protected float m_RewindDriftLastNow;      // last skip timestamp (gap/pause detection)
    protected int   m_RewindLastMoveId;        // duplicate/regressed move-id epoch detector
    protected float m_RewindSkipWindowStart;   // rate-limit window for the drift log
    protected int   m_RewindSkipLinesThisWindow;
    protected float m_ComPivotLastPeriodicLog;
    protected int m_ComPivotLastState;
    protected float m_RefProbeLastPeriodicLog;
    protected int m_RefProbeLinesThisWindow;
    protected float m_RefProbeWindowStart;
    protected float m_GndContactLastProbeTime;
    protected int m_GndContactLinesThisWindow;
    protected float m_GndContactWindowStart;
    protected bool m_GndownRunSampled;
    protected bool m_GndownRunNowIs;
    protected float m_GndownRunNowS;
    protected float m_GndownRunTrueMaxS;
    protected float m_GndownRunFalseMaxS;

    // D3-2/D3-3 force-commit state (preallocated; zero new on the tick path).
    // Clamp budgets are TIME accumulators (FIX-B4), not tick counts.
    protected float m_VertForceClampAccumS;
    protected float m_AttForceClampAccumS;
    protected float m_AlphaForceClampAccumS;
    protected bool m_ForceClampAborted;
    protected float m_ForceClampAbortClearAccumS;
    protected bool m_EngineOnAuthority;   // OwnerState engine snapshot for autoPark (FIX-M5)
    protected bool m_EngineOrderOn;       // owner: last order given to the engine
    protected float m_EngineOrderUntil;   // owner: the server has not shown that order yet; 0 = nothing pending
    protected int m_EngineOrderRetries;   // owner: times that order has been given again
    protected bool m_EngineOrderRepeating; // owner: the order in hand is a repeat
    protected bool m_D32ModeEntered;
    protected bool m_D33ModeEntered;
    protected bool m_IllegalAttComboLogged;
    protected float m_ForceCommitLogAccum;
    protected float m_FeelTelemetryAccum;
    protected bool m_FlightProbeEnabled;
    protected bool m_ExitResyncDisabled;
    protected bool m_FrameProbeMutantEnabled;
    protected bool m_FrameProbeMutantInjected;
    protected bool m_FrameProbeHavePrevious;
    protected vector m_FrameProbePreviousEndPos;
    protected vector m_FrameProbePreviousEndVel;
    protected float m_FrameProbePreviousEndTime;
    protected int m_FrameProbeRewindCount;
    protected int m_FrameProbePreviousRewindCount;
    protected int m_FrameProbeLastAuthSeq;
    protected int m_FrameProbeTick;
    protected int m_FrameProbeSeq;
    protected float m_FrameProbeLastHeartbeat;
    protected float m_AHProbeAccum;
    protected int m_AHProbeSeq;
    protected int m_B3EligibilitySeq;
    protected float m_ForceCommitLastAy;
    protected float m_ForceCommitLastErrDeg;
    protected float m_ForceCommitLastOmegaDegS;
    // m5: falsifiable solve-vs-move accounting (1 Hz).
    protected int m_ForceSolvesSinceLog;
    protected int m_ForceMovesSinceLog;
    protected float m_ForceSolveLogAccum;


    // The client keeps a tuning mirror for IsGroundedForSleep. Seat entry sends a
    // guaranteed REQUEST and the server replies with the effective tuning in PUSH.
    // The explicit FLIR ids below remain unchanged when retired ids are removed.
    static const int LFHELI_RPC_TUNING_REQUEST = 0x4C48A101;
    static const int LFHELI_RPC_TUNING_PUSH    = 0x4C48A102;
    static const int LFHELI_RPC_FLIR_ENTER_REQUEST = 0x4C48A106;
    static const int LFHELI_RPC_FLIR_ENTER_RESULT  = 0x4C48A107;
    static const int LFHELI_RPC_FLIR_EXIT_REQUEST  = 0x4C48A108;
    static const int LFHELI_RPC_FLIR_EXIT_CONFIRM  = 0x4C48A109;
    static const int LFHELI_RPC_FLIR_FORCE_EXIT    = 0x4C48A10A;
    protected int  m_TuningGen;      // server generation; client generation of the last PUSH
    protected float m_HandshakeRetryAccum;   // client retry timer until the tuning PUSH arrives

    // m_StoreCrashed carries the sidecar flag (LFHeliCrashStore) from AfterStoreLoad
    // to RestoreCrashedFromStorage. The trailing OnStore stream block is retired:
    // J showed CanRead() stays true after a t3 save and a Read corrupts EntityAI.
    protected bool m_StoreCrashed;
    // Bounded retry for sidecar write/read while GetPersistentID is still the
    // vanilla zero sentinel (0,0,0,0). OnStoreSave also calls WriteFor; when the
    // id exists that save writes, the retry covers a close with no save first.
    static const int CRASH_STORE_MAX_RETRIES = 20;
    static const int CRASH_STORE_RETRY_DELAY_MS = 500;
    protected int m_CrashStoreWriteRetries;
    protected int m_CrashStoreReadRetries;

    void LFHeli_Base()
    {
        string probeCliValue;

        // Enable the server flight tick and the client presentation frame hook
        // (the 3.7 smoothing pass is gated off by CLIENT_SMOOTHING_ENABLED).
        // Signatures: P:\scripts\1_core\proto\enentity.c:183,201.
        // RFFS precedent: RFFSHeli_Core.c:178-181.
        SetEventMask(EntityEvent.SIMULATE);
        SetEventMask(EntityEvent.FRAME);
        // CONTACT feeds the touchdown contact path: the Car damage OnContact
        // override received ZERO callbacks for the skid-on-ground case in the
        // D3-1 flight (measured), so the contact witness listens to the raw
        // solver channel instead. enentity.c:97 (mask), :213 (EOnContact).
        SetEventMask(EntityEvent.CONTACT);

        if (!GetGame().IsDedicatedServer())
            s_Here.Insert(this);

        m_State = LFHeliState.PARKED;
        m_MountWakeUntil = 0;
        m_BodyScanNextTime = 0;
        m_BodyScanResult = false;
        m_SleepWarmupUntil = 0;
        m_ServerStepSeen = false;
        m_SunkCheckPending = false;
        m_StoredPlace = vector.Zero;
        m_PlayerScratch = new array<Man>();
        m_SleepStreakActive = false;
        m_SpikeRunning = false;
        m_RotorSpin = 0;
        m_SpikeRunId = 0;
        m_CollectiveNet = 0;
        m_RecoverActiveNet = false;
        m_AuthSeq = 0;
        m_AuthVelX = 0;
        m_AuthVelY = 0;
        m_AuthVelZ = 0;

        // Frozen nine-field presentation bank. m_State and m_RotorSpin remain plain
        // logical fields; native CarScript replication owns client pose presentation.
        RegisterNetSyncVariableBool("m_SpikeRunning");
        RegisterNetSyncVariableInt("m_SpikeRunId", 0, 1023);
        RegisterNetSyncVariableFloat("m_CollectiveNet", -1, 1, 2);
        RegisterNetSyncVariableBool("m_RecoverActiveNet");
        // Door presentation state, appended AFTER the existing bank. Both sides run this
        // same ctor so the registration order stays bitstream-aligned (ENF rule 17 / E17).
        RegisterNetSyncVariableBool("m_Door1Open");
        RegisterNetSyncVariableBool("m_Door2Open");
        RegisterNetSyncVariableBool("m_Door3Open");
        RegisterNetSyncVariableBool("m_Door4Open");
        // Engine presentation state, appended after the door bank (same ordering rule).
        RegisterNetSyncVariableBool("m_EngineOnSync");
        RegisterNetSyncVariableInt("m_AuthSeq", 0, 1023);
        RegisterNetSyncVariableFloat("m_AuthVelX", -120, 120, 2);
        RegisterNetSyncVariableFloat("m_AuthVelY", -120, 120, 2);
        RegisterNetSyncVariableFloat("m_AuthVelZ", -120, 120, 2);

        m_Snap = new LFHeliSnapshot();
        m_Inputs = new LFHeliInputs();
        m_Targets = new LFHeliTargets();
#ifdef DIAG
        m_Spike = new LFHeliSpike();
#endif

        m_SyncAccum = 0;
        m_SyncFlightCadenceLast = false;
        // Spool decay base is a pure constant of ROTOR_SPOOL_TAU (no server state), so it MUST
        // be set on BOTH sides here - not inside EEInit's IsServer block. On the owner an
        // uninitialized 0 makes Math.Pow(0,dt)=0 -> instant spool -> owner reaches FLIGHT
        // seconds before the authority -> takeoff rubberband (audit Finding 1).
        m_RotorSpoolKPerSec = Math.Pow(Math.EULER, -1.0 / ROTOR_SPOOL_TAU);
        m_LoggedFirstTick = false;
        m_InvalidDtStreak = 0;
        m_LiftoffTicks = 0;
        m_TouchdownTicks = 0;
        m_FlightAirborne = false;
        m_LastContactTime = -1000.0;
        m_MirrorRestoreTime = -1000.0;
        m_ContactTouchdownTicks = 0;
        m_ContactTouchdownAgl = 0.0;
        m_ContactTouchdownRoll = 0.0;
        m_TouchdownVia = "agl";
        m_ContactWitnessLogged = false;
        m_PawnFirstObtainLogged = false;
        m_PawnFirstConsumeLogged = false;
        m_PawnObtained = 0;
        m_PawnConsumed = 0;
        m_PawnReplayed = 0;
        m_PawnLastObtainId = -1;
        m_PawnLastConsumeId = -1;
        m_PawnCountLastLog = 0;
        m_GndownSettledSampled = false;
        m_GndownSettledLast = false;
        m_GndownSettledTicks = 0;
        m_GndownForceTicks = 0;
        m_GndownEdgeDrops = 0;
        m_GndownEdgeLinesThisWindow = 0;
        m_GndownCountLastLog = 0;
        m_GndownRewindLinesThisWindow = 0;
        m_GndownRewindWindowStart = 0;
        m_ComPivotLastPeriodicLog = -1000.0;
        m_ComPivotLastState = m_State;
        m_RefProbeLastPeriodicLog = -1000.0;
        m_RefProbeLinesThisWindow = 0;
        m_RefProbeWindowStart = 0;
        m_GndContactLastProbeTime = -1.0;
        m_GndContactLinesThisWindow = 0;
        m_GndContactWindowStart = 0;
        m_GndownRunSampled = false;
        m_GndownRunNowIs = false;
        m_GndownRunNowS = 0;
        m_GndownRunTrueMaxS = 0;
        m_GndownRunFalseMaxS = 0;
        m_VertForceClampAccumS = 0;
        m_AttForceClampAccumS = 0;
        m_AlphaForceClampAccumS = 0;
        m_ForceClampAborted = false;
        m_ForceClampAbortClearAccumS = 0;
        m_EngineOnAuthority = false;
        m_D32ModeEntered = false;
        m_D33ModeEntered = false;
        m_IllegalAttComboLogged = false;
        m_ForceCommitLogAccum = 0;
        m_FeelTelemetryAccum = 0;
        m_FlightProbeEnabled = false;
        m_FrameProbeMutantEnabled = false;
        m_ExitResyncDisabled = false;
#ifdef DIAG
        m_ExitResyncDisabled = GetGame().CommandlineGetParam("lfheliNoExitResync", probeCliValue);
        m_FlightProbeEnabled = GetGame().CommandlineGetParam("lfheliFlightProbes", probeCliValue);
        m_FrameProbeMutantEnabled = GetGame().CommandlineGetParam("lfheliFrameProbeMutant", probeCliValue);
        if (m_FrameProbeMutantEnabled)
            m_FlightProbeEnabled = true;
#endif
        m_FrameProbeMutantInjected = false;
        m_FrameProbeHavePrevious = false;
        m_FrameProbePreviousEndPos = vector.Zero;
        m_FrameProbePreviousEndVel = vector.Zero;
        m_FrameProbePreviousEndTime = 0;
        m_FrameProbeRewindCount = 0;
        m_FrameProbePreviousRewindCount = 0;
        m_FrameProbeLastAuthSeq = 0;
        m_FrameProbeTick = 0;
        m_FrameProbeSeq = 0;
        m_FrameProbeLastHeartbeat = -1000.0;
        m_AHProbeAccum = 0;
        m_AHProbeSeq = 0;
        m_B3EligibilitySeq = 0;
        m_ForceCommitLastAy = 0;
        m_ForceCommitLastErrDeg = 0;
        m_ForceCommitLastOmegaDegS = 0;
        m_ForceSolvesSinceLog = 0;
        m_ForceMovesSinceLog = 0;
        m_ForceSolveLogAccum = 0;
        m_CollectiveLevel = COLLECTIVE_LEVEL_NEUTRAL;
        m_CollectiveLevelF = COLLECTIVE_LEVEL_NEUTRAL;

        m_SyncFireCount = 0;
        m_SyncWindowAccum = 0;
        m_InputProbeAccum = 0;
        m_YawTelemetryPrevRaw = 0;
        m_YawTelemetryTracking = false;
        m_YawTelemetryReleaseHeading = 0;
        m_YawTelemetryReleaseRate = 0;
        m_VertTelemetryAccum = 0;
        m_WaterContact = false;
        m_WaterContactSoft = false;
        m_ClientSyncedPos = "0 0 0";
        m_ClientSyncedVelocity = "0 0 0";
        m_LastOwnerPos = "0 0 0";
        m_HaveLastOwnerPos = false;
        m_ClientRenderPos = "0 0 0";
        m_ClientSyncAge = 0;
        m_ClientCorrectionKPerSec = Math.Pow(Math.EULER, -1.0 / CLIENT_SMOOTH_CORRECTION_TAU);
        m_ClientSmoothingReady = false;
        m_ClientSmoothingStale = false;
        m_AuthProbeLastTime = 0;
        m_AuthSolveFed = 0;
        m_LastAuthSeq = 0;
        m_LastAuthRecvTime = 0;
        m_LastAuthVelocity = vector.Zero;
        m_AuthChangedThisFrame = false;
        m_GroundAuthAccum = 0;
        m_TuningGen = 0;
        m_HandshakeRetryAccum = 0;
        m_Door1Open = false;
        m_Door2Open = false;
        m_Door3Open = false;
        m_Door4Open = false;
        m_Door1AnimShown = false;
        m_Door2AnimShown = false;
        m_Door3AnimShown = false;
        m_Door4AnimShown = false;
        m_MainRotorPhase = 0;
        m_TailRotorPhase = 0;
        m_RotorVisSpin = 0;
        m_RotorRestS = 1.0;   // the first frame draws
        m_RotorVisKPerSec = Math.Pow(Math.EULER, -1.0 / ROTOR_VIS_SPOOL_TAU);
        m_RotorBlurSwap = false;
        m_StoreCrashed = false;
        m_CrashStoreWriteRetries = 0;
        m_CrashStoreReadRetries = 0;
    }

    override void EEInit()
    {
        super.EEInit();

        // Physics grace before the first PARKED sleep: a body slept in the same
        // tick as its EEInit never registers its collider (phantom collision on
        // restored hulls; boot evidence 2026-08-02). IsGroundedForSleep reports
        // not-settled during this window, so the un-settled wake keeps the body
        // ACTIVE through it.
        m_SleepWarmupUntil = GetGame().GetTickTime() + SLEEP_WARMUP_S;
        m_StoredPlace = GetPosition();

        // Cache the cosmetic rotor-swap opt-in on both sides: DriveRotorVisual runs
        // client-side, and reading config once here avoids a per-frame config lookup.
        // ConfigIsExisting/ConfigGetInt read the entity config root (object.c:882,925).
        m_RotorBlurSwap = ConfigIsExisting("lfheliRotorBlurSwap") && ConfigGetInt("lfheliRotorBlurSwap") > 0;

        // Per-airframe capability reads, cached once on both sides (EEInit) so
        // per-frame and per-action call sites do not repeat the config lookup.
        if (m_Snap && ConfigIsExisting("lfheliAglOriginShiftM"))
            m_Snap.m_AglOriginShiftM = ConfigGetFloat("lfheliAglOriginShiftM");
        if (m_Snap)
            m_Snap.m_RollHold = ConfigIsExisting("lfheliRollHold") && ConfigGetInt("lfheliRollHold") > 0;
        if (m_Snap && ConfigIsExisting("lfheliCruiseDrag"))
            m_Snap.m_CruiseDrag = Math.Clamp(ConfigGetFloat("lfheliCruiseDrag"), 0.0, 0.1);
        m_PredictCollective = ConfigIsExisting("lfheliPredictCollective") && ConfigGetInt("lfheliPredictCollective") > 0;
        // The owner flies the same step as the authority (LFHeliOwnerSync.c). It goes with the
        // lever prediction unless the airframe declares its own value.
        bool ownerExact = m_PredictCollective;
        if (ConfigIsExisting("lfheliOwnerExact"))
            ownerExact = ConfigGetInt("lfheliOwnerExact") > 0;
        if (ownerExact)
            m_Sync = new LFHeliOwnerSync();
        if (ConfigIsExisting("lfheliFuelHours"))
            m_FuelHours = ConfigGetFloat("lfheliFuelHours");
        m_HasFlir = ConfigIsExisting("lfheliHasFlir") && ConfigGetInt("lfheliHasFlir") > 0;

        // Pipper boresight: both model-space points must be declared, each with
        // exactly 3 floats. Anything else leaves m_HasPipper false and the HUD
        // draws no pipper and casts no ray for this airframe.
        m_HasPipper = false;
        if (ConfigIsExisting("lfheliPipperNoseMS") && ConfigIsExisting("lfheliPipperTailMS"))
        {
            TFloatArray noseMS = new TFloatArray;
            TFloatArray tailMS = new TFloatArray;
            ConfigGetFloatArray("lfheliPipperNoseMS", noseMS);
            ConfigGetFloatArray("lfheliPipperTailMS", tailMS);
            if (noseMS.Count() == 3 && tailMS.Count() == 3)
            {
                m_PipperNoseMS = Vector(noseMS[0], noseMS[1], noseMS[2]);
                m_PipperTailMS = Vector(tailMS[0], tailMS[1], tailMS[2]);
                m_HasPipper = true;
            }
        }

        m_HasCrewSeatCount = ConfigIsExisting("lfheliCrewSeatCount");

#ifdef DIAG
        // The HH-60G get-in probe runs once on the authority after model initialization.
        if (GetGame().IsServer() && ConfigIsExisting("lfheliCrewSeatCount"))
        {
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.DumpGetInProbe, 3000, false);
        }

        // DIAG: remove before release - one-shot OH-1 animation-source enumeration.
        // APIs: entity.c:12,15,17,19; tools.c:61; client-only load guard.
        if (!GetGame().IsDedicatedServer() && GetType() == "LFHeli_OH1")
        {
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliDumpAnimationSources, 2000, false);
        }

        // DIAG: remove before release - one-shot OH-1 texture/material state dump.
        if (!GetGame().IsDedicatedServer() && GetType() == "LFHeli_OH1")
        {
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliDumpTextureState, 2200, false);
        }
#endif

        // JSON tuning + physics are server-only (SC-015). Vanilla vehicles use
        // this same IsServer gate in EEInit (offroadhatchback.c:40).
        if (GetGame().IsServer())
        {
            m_Tuning = LFHeliTuningData.LoadOrCreate(GetType());
            m_Inputs.Reset();
            // m_RotorSpoolKPerSec is set in the ctor (both sides, audit Finding 1).
#ifdef DIAG
            if (m_Tuning.SpikeMode == 1)
            {
                m_Spike.Arm(GetGame().GetTickTime() + m_Tuning.SpikeStartDelayS);
                // Spike harness only: the engine sleeps an idle uncrewed CarScript and a
                // sleeping body receives no EOnSimulate, so the arm countdown is never
                // evaluated on an empty heli (batch #1 finding). Production idle keeps
                // the native sleep (SC-012, plan 3.8).
                dBodyActive(this, ActiveState.ALWAYS_ACTIVE);   // enphysics.c:64, physics/activestate.c:16
                DbgLog("spike keep-awake applied (ALWAYS_ACTIVE)");
                int spikeDelayMs = Math.Round(m_Tuning.SpikeStartDelayS * 1000.0);
                GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(TrySpikeStart, spikeDelayMs, false);   // game.c:1525, tools.c:61
                DbgLog("TrySpikeStart scheduled delay_ms=" + spikeDelayMs.ToString());
            }
#endif
            DbgLog("EEInit server: tuning loaded, SpikeMode=" + m_Tuning.SpikeMode.ToString());
            Print("[LFHELI-BOOT] t=" + GetGame().GetTickTime().ToString() + " type=" + GetType() + " pos=" + GetPosition().ToString() + " agl=" + m_Snap.ComputeAGL(GetPosition()).ToString() + " v=" + GetVelocity(this).Length().ToString());
#ifdef DIAG
            // J hook: $profile:LFHeli\force_crash is consumed once and fires
            // CrashTransition() (emits [LFHELI-CRASH]). A 100 m drop does not.
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(TryDiagForceCrash, 800, false);
#endif

            // Auto-condition the dev placeholder on spawn (parts + fluids via OnDebugSpawn).
            // A short delay lets the inventory settle before CreateInInventory (game.c:1525).
#ifdef DIAG
            if (AUTO_CONDITION_ON_SPAWN)
            {
                GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliAutoCondition, 700, false);
                // Do not pin production airframes in ALWAYS_ACTIVE. Engine/pilot/state
                // transitions wake the body through EOnFrame/EOnSimulate; allowing the
                // contact solver to sleep prevents idle ground oscillation.
            }
#endif
        }
    }

#ifdef DIAG
    // HH-60G get-in mappings are captured once without changing vehicle state.
    protected void DumpGetInProbe()
    {
        if (!GetGame().IsServer() || !ConfigIsExisting("lfheliCrewSeatCount"))
            return;

        string typeName = GetType();
        Print("[LFHELI-GETIN-PROBE] type=" + typeName + " pos=" + GetPosition().ToString() + " ori=" + GetOrientation().ToString() + " dir=" + GetDirection().ToString());

        TStringArray defaultNames = new TStringArray;
        TStringArray viewNames = new TStringArray;
        int componentIndex;
        for (componentIndex = 0; componentIndex <= 20; componentIndex++)
        {
            defaultNames.Clear();
            viewNames.Clear();
            GetActionComponentNameList(componentIndex, defaultNames);
            GetActionComponentNameList(componentIndex, viewNames, LOD.NAME_VIEW);

            string componentLine = "[LFHELI-GETIN-PROBE] type=" + typeName + " comp=" + componentIndex.ToString();
            componentLine = componentLine + " crew=" + CrewPositionIndex(componentIndex).ToString();
            componentLine = componentLine + " def=" + FormatGetInProbeNames(defaultNames);
            componentLine = componentLine + " view=" + FormatGetInProbeNames(viewNames);
            Print(componentLine);
        }

        DumpGetInProbePoint("lfheli_con_driver");
        DumpGetInProbePoint("lfheli_con_codriver");
        DumpGetInProbePoint("lfheli_con_gunnerl");
        DumpGetInProbePoint("lfheli_con_gunnerr");
        DumpGetInProbePoint("lfheli_con_cargo1");
        DumpGetInProbePoint("lfheli_con_cargo2");
        DumpGetInProbePoint("lfheli_con_cargo3");
        DumpGetInProbePoint("lfheli_con_cargo4");
        DumpGetInProbePoint("lfheli_con_cargo5");
        DumpGetInProbePoint("lfheli_con_cargo6");
        DumpGetInProbePoint("door_1_con");
        DumpGetInProbePoint("door_2_con");
        DumpGetInProbePoint("door_3_con");
        DumpGetInProbePoint("door_4_con");
        DumpGetInProbePoint("pos_driver");
        DumpGetInProbePoint("pos_coDriver");
        DumpGetInProbePoint("pos_gunner_l");
        DumpGetInProbePoint("pos_gunner_r");
        DumpGetInProbePoint("pos_cargo1");
        DumpGetInProbePoint("pos_cargo2");
        DumpGetInProbePoint("pos_cargo3");
        DumpGetInProbePoint("pos_cargo4");
        DumpGetInProbePoint("pos_cargo5");
        DumpGetInProbePoint("pos_cargo6");
    }

    // Component names use a compact form so empty and populated lists share one contract.
    protected string FormatGetInProbeNames(TStringArray names)
    {
        string result = "[";
        int nameIndex;
        for (nameIndex = 0; nameIndex < names.Count(); nameIndex++)
        {
            if (nameIndex > 0)
                result = result + ",";
            result = result + names.Get(nameIndex);
        }
        return result + "]";
    }

    // World space is emitted only for memory points present in the deployed model.
    protected void DumpGetInProbePoint(string pointName)
    {
        bool exists = MemoryPointExists(pointName);
        string pointLine = "[LFHELI-GETIN-PROBE] type=" + GetType() + " point=" + pointName;
        pointLine = pointLine + " exists=" + exists.ToString();
        if (exists)
            pointLine = pointLine + " ws=" + ModelToWorld(GetMemoryPointPos(pointName)).ToString();
        Print(pointLine);
    }
#endif

    // Persist CRASHED on a profile sidecar, not on the entity stream.
    // Engine signature: _vanilla_130\3_game\entities\entityai.c:2910.
    override void OnStoreSave(ParamsWriteContext ctx)
    {
        super.OnStoreSave(ctx);
        if (!GetGame().IsServer())
            return;
        LFHeliCrashStore.WriteFor(this, m_State == LFHeliState.CRASHED);
    }

    // Super only: do not Read past EntityAI's stream (J t3->p4 / storefix:
    // CanRead stays true, a magic Read corrupts scripted variables).
    // Engine signature: _vanilla_130\3_game\entities\entityai.c:2978.
    override bool OnStoreLoad(ParamsReadContext ctx, int version)
    {
        if (!super.OnStoreLoad(ctx, version))
            return false;
        m_StoreCrashed = false;
        return true;
    }

    // Silent server-side CRASHED restore for storage loads. Avoids CrashTransition(),
    // which emits a live [LFHELI-CRASH] bench marker and cancels active sessions.
    protected void RestoreCrashedFromStorage()
    {
        m_RotorSpin = 0;
        InvalidateAuthChannel();
        m_EngineOnSync = false;
        SetHeliState(LFHeliState.CRASHED, true);
        if (EngineIsOn())
            EngineStop();
        Print("[LFHELI-STORE] restored state=CRASHED");
    }

    // Storage restores animation phases natively. Adopt those phases only after every
    // attachment is loaded, then publish matching action state without changing the
    // persistent stream (EntityAI.AfterStoreLoad contract: entityai.c:1390-1393).
    override void AfterStoreLoad()
    {
        vector doorRefPoint;
        super.AfterStoreLoad();
        if (!GetGame().IsServer())
            return;
        m_SunkCheckPending = true;

        // Doors 1 and 2 also have seated actions, so keep their existing reconciliation.
        // Doors 3 and 4 are world-action only; adopt state only when a model reference makes them reachable.
        if (IsDoorMounted(1))
            m_Door1Open = GetAnimationPhase("door_1_open") >= 0.5;
        else
        {
            m_Door1Open = false;
            SetAnimationPhase("door_1_open", 0.0);
        }

        if (IsDoorMounted(2))
            m_Door2Open = GetAnimationPhase("door_2_open") >= 0.5;
        else
        {
            m_Door2Open = false;
            SetAnimationPhase("door_2_open", 0.0);
        }

        if (GetToggleDoorRefPoint(3, doorRefPoint))
        {
            if (IsDoorMounted(3))
                m_Door3Open = GetAnimationPhase("door_3_open") >= 0.5;
            else
            {
                m_Door3Open = false;
                SetAnimationPhase("door_3_open", 0.0);
            }
            m_Door3AnimShown = m_Door3Open;
        }

        if (GetToggleDoorRefPoint(4, doorRefPoint))
        {
            if (IsDoorMounted(4))
                m_Door4Open = GetAnimationPhase("door_4_open") >= 0.5;
            else
            {
                m_Door4Open = false;
                SetAnimationPhase("door_4_open", 0.0);
            }
            m_Door4AnimShown = m_Door4Open;
        }

        m_Door1AnimShown = m_Door1Open;
        m_Door2AnimShown = m_Door2Open;
        if (LFHeliCrashStore.ReadCrashed(this))
            m_StoreCrashed = true;
        if (m_StoreCrashed || IsRuined())
        {
            RestoreCrashedFromStorage();
            m_StoreCrashed = false;
        }
        else if (!LFHeliCrashStore.HasPersistentId(this))
        {
            // Id still zero: ReadCrashed rejected it above. Retry the read
            // until the id is assigned (bounded by RetryCrashStoreRead).
            m_CrashStoreReadRetries = 0;
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(RetryCrashStoreRead, CRASH_STORE_RETRY_DELAY_MS, false);
        }
        SetSynchDirty();
    }

#ifdef DIAG
    // DIAG / J: one-shot force CRASHED. Create $profile:LFHeli\force_crash;
    // the first server-side hull that wakes consumes it and calls CrashTransition().
    protected void TryDiagForceCrash()
    {
        if (!GetGame().IsServer())
            return;
        if (m_State == LFHeliState.CRASHED)
            return;
        if (!LFHeliCrashStore.ConsumeForceCrashMarker())
            return;
        CrashTransition();
    }

    // DIAG: remove before release - enumerate sources and force-test the two OH-1 doors.
    // GetNumUserAnimationSourceNames/GetUserAnimationSourceName and phase APIs: entity.c:12-19.
    protected void LFHeliDumpAnimationSources()
    {
        int n;
        int i;
        string source;

        if (GetGame().IsDedicatedServer() || GetType() != "LFHeli_OH1")
            return;

        n = GetNumUserAnimationSourceNames();
        for (i = 0; i < n; i++)
            Print("[LFHELI-SRC] idx=" + i.ToString() + " name=" + GetUserAnimationSourceName(i));

        source = "door_1_open";
        Print("[LFHELI-SRC] read src=" + source + " phaseNow=" + GetAnimationPhase(source).ToString());
        source = "door_2_open";
        Print("[LFHELI-SRC] read src=" + source + " phaseNow=" + GetAnimationPhase(source).ToString());
    }

    // DIAG: remove before release - dump effective config/model/hidden/material state.
    protected void LFHeliDumpTextureState()
    {
        string typeName;
        string cfgPath;
        string cfgModel;
        bool cfgModelOk;
        string cfgModelOkText;
        TStringArray selections;
        TStringArray configTextures;
        TStringArray configMaterials;
        int i;
        string configTexture;
        string configMaterial;
        string shapePath;
        vobject visualObject;
        string embeddedMaterials[64];
        int materialCount;

        if (GetGame().IsDedicatedServer() || GetType() != "LFHeli_OH1")
            return;

        typeName = GetType();
        cfgPath = "configFile CfgVehicles " + typeName + " model";
        cfgModelOk = GetGame().ConfigGetTextRaw(cfgPath, cfgModel);
        cfgModelOkText = "0";
        if (cfgModelOk)
            cfgModelOkText = "1";
        Print("[LFHELI-TEX] kind=header type=" + typeName + " cfg_model_ok=" + cfgModelOkText + " cfg_model=" + cfgModel + " model_name=" + GetModelName() + " shape=" + GetShapeName());

        selections = GetHiddenSelections();
        configTextures = GetHiddenSelectionsTextures();
        configMaterials = GetHiddenSelectionsMaterials();
        Print("[LFHELI-TEX] kind=hidden_counts selections=" + selections.Count().ToString() + " config_textures=" + configTextures.Count().ToString() + " config_materials=" + configMaterials.Count().ToString());

        for (i = 0; i < selections.Count(); i++)
        {
            configTexture = "";
            configMaterial = "";
            if (i < configTextures.Count())
                configTexture = configTextures.Get(i);
            if (i < configMaterials.Count())
                configMaterial = configMaterials.Get(i);
            Print("[LFHELI-TEX] kind=hidden index=" + i.ToString() + " selection=" + selections.Get(i) + " cfg_texture=" + configTexture + " cfg_material=" + configMaterial + " runtime_texture=" + GetObjectTexture(i) + " runtime_material=" + GetObjectMaterial(i));
        }

        if (!cfgModelOk)
        {
            Print("[LFHELI-TEX] kind=error reason=cfg_model_missing");
            Print("[LFHELI-TEX] kind=end");
            return;
        }

        // GetObject takes a RESOURCE path. cfgModel is the raw config text and keeps
        // the leading separator the model= property requires ("\LFHeli\models\..."),
        // which never resolves; the resource manager then logs one
        // `Failed to open object @"/LFHeli/models/LFHeli_OH1.p3d"` per instance into the
        // client RPT, and that self-inflicted line reads exactly like the engine
        // refusing the hull. GetShapeName returns the path the engine actually holds,
        // already resolved and separator-free (lfheli\models\lfheli_oh1.p3d).
        // GetShapeName: object.c:509. GetObject: envisual.c:7.
        shapePath = GetShapeName();
        if (shapePath == "")
        {
            Print("[LFHELI-TEX] kind=inconclusive reason=shape_unnamed");
            Print("[LFHELI-TEX] kind=end");
            return;
        }

        visualObject = GetObject(shapePath);
        if (!visualObject)
        {
            Print("[LFHELI-TEX] kind=inconclusive reason=vobject_unavailable shape=" + shapePath);
            Print("[LFHELI-TEX] kind=end");
            return;
        }

        materialCount = GetObjectMaterials(visualObject, embeddedMaterials);
        Print("[LFHELI-TEX] kind=visual object=" + vtoa(visualObject) + " api_count=" + materialCount.ToString());
        for (i = 0; i < materialCount && i < 64; i++)
            Print("[LFHELI-TEX] kind=embedded_material index=" + i.ToString() + " path=" + embeddedMaterials[i]);
        ReleaseObject(visualObject);
        Print("[LFHELI-TEX] kind=end");
    }
#endif


#ifdef DIAG
    // The one-shot arm gate must not depend on EOnSimulate: an empty, stationary
    // CarScript can sleep and stop receiving that event. The callback is harness-only
    // (SpikeMode==1), and rechecks the state/arm deadline so it cannot start twice.
    protected void TrySpikeStart()
    {
        DbgLog("TrySpikeStart fired state=" + m_State.ToString());
        if (!GetGame().IsServer() || !m_Tuning || m_Tuning.SpikeMode != 1)
            return;

        // Clockless arm consume: the queue enforced the 60 s, GetTickTime may trail
        // m_ArmTime by ms right at the due time (cycle-3 race). The awake-tick path
        // in EOnSimulate keeps the clocked ShouldStart.
        if (m_State == LFHeliState.PARKED && m_Spike.IsArmedNotStarted())
        {
            dBodyActive(this, ActiveState.ALWAYS_ACTIVE);   // enphysics.c:64, physics/activestate.c:16
            DbgLog("TrySpikeStart entering spike (clockless arm)");
            EnterSpike();
            return;
        }

        DbgLog("TrySpikeStart skipped state=" + m_State.ToString());
    }
#endif

    // ---- Config-parent runtime contract (restored from OffroadHatchback, R21-008) ----
    // The script chain is LFHeli_Base:CarScript, not OffroadHatchback, so these do
    // not inherit and must be restored method-by-method. Get3rdPersonCameraType is
    // NOT restored: OffroadHatchback does not override it either - it inherits
    // CarScript's (carscript.c:2785-2789), which LFHeli_Base also inherits.

    // OH-1 is longer than a vanilla car: keep the third-person orbit outside the
    // tail. Exact Transport overrides: transport.c:452-463; RFFS precedent :211-220.
    override float GetTransportCameraDistance()
    {
        return 15.0;
    }

    override vector GetTransportCameraOffset()
    {
        return "0.000000 0.104555 1.826049";
    }

    // Seated-pose contract (base Transport Errors without these, transport.c:465,475).
    override int GetAnimInstance()
    {
        return VehicleAnimInstances.SEDAN;
    }

    // Seat 0 MUST stay VEHICLESEAT_DRIVER. Tried and REFUTED IN-GAME (2026-07-29): giving
    // seat 0 VEHICLESEAT_CODRIVER to fix the exit side cost the driver role outright - no
    // engine start and no gear HUD. The animation type is handed to StartCommand_Vehicle
    // (dayzplayerimplement.c:2375-2376) and is what makes the occupant the DRIVER, not just
    // a seated pose. So the exit side cannot be moved from here; whatever GetOutVehicle
    // (human.c:700) reads to pick a side, it is not separable from the driver role.
    override int GetSeatAnimationType(int posIdx)
    {
        // HH-60G maps ten crew slots without changing the shared OH-1 mapping below.
        if (m_HasCrewSeatCount)
        {
            switch (posIdx)
            {
            case 0:
                return DayZPlayerConstants.VEHICLESEAT_DRIVER;
            case 1:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
            case 2:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
            case 3:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
            case 4:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
            case 5:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
            case 6:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
            case 7:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
            case 8:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
            case 9:
                return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
            default:
                return 0;
            }
        }

        switch (posIdx)
        {
        case 0:
            return DayZPlayerConstants.VEHICLESEAT_DRIVER;
        case 1:
            // Both OH-1 crew seats leave through the left side. Keep seat 0 as
            // DRIVER (role/HUD contract above); seat 1 only needs the left-hand
            // vanilla left-passenger command pose/exit mapping.
            return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
        case 2:
            return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
        case 3:
            return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
        }
        return 0;
    }

    // Get-in gate: base Transport returns false (transport.c:493-499). Airframes opt in
    // to a larger crew bank via lfheliCrewSeatCount; the inherited default remains four.
    override bool CrewCanGetThrough(int posIdx)
    {
        // Get-out and pull-body call sites share this gate (actiongetouttransport.c:77,
        // actionpullbodyfromtransport.c:44), so it decides leaving as well as boarding.
        // An occupied seat used to be escapable unconditionally, as an anti-trap guard from
        // when no action could open a door from inside. ActionLFHeliOpenDoorFromSeat now
        // covers that, so a closed door blocks both directions - what a closed door should do.
        // The one case still exempt is a door that is not mounted at all: no action can open
        // what is not there, and the doorway is physically clear anyway.

        if (!MemoryPointExists("door_1_axis") && !MemoryPointExists("door_2_axis"))
        {
            int crewSeatCount = 4;
            if (ConfigIsExisting("lfheliCrewSeatCount"))
                crewSeatCount = ConfigGetInt("lfheliCrewSeatCount");
            return posIdx >= 0 && posIdx < crewSeatCount;
        }

        int door = GetSeatDoorIndex(posIdx);
        if (door == 1)
            return m_Door1Open || !IsDoorMounted(1);
        if (door == 2)
            return m_Door2Open || !IsDoorMounted(2);
        return true;
    }

    // Virtual seat-to-door mapping for door-gated entry; 0 = no managed door (permissive).
    int GetSeatDoorIndex(int posIdx)
    {
        if (posIdx == 0)
            return 1;
        if (posIdx == 1)
            return 2;
        return 0;
    }

    // One condition point per seat, and the input normalised before the switch.
    // ActionGetInTransport hands the geometry component's selection names to
    // CanReachSeatFromDoors (actiongetintransport.c:68-79), which resolves them here and
    // then measures IN PLAN against a 1.0 m radius (carscript.c:2708-2731).
    // Two measured defects this replaces:
    //   - three cases were camelCase; every vanilla case is lowercase
    //     (carscript.c:2681, offroadhatchback.c:356) and so is the vanilla model. Whether
    //     the engine normalises is not measured, so the model now emits them lowercase AND
    //     this switch lowercases its input: correct under either engine behaviour.
    //   - eight seats shared door_3_con / door_4_con at y=-0.47, which left the gunners and
    //     cargo5/6 at 1.02 m from their own action island. Ten points, one per seat.
    // The four door_N_con points stay: CrewCanGetThrough and the door actions use them.
    override string GetDoorConditionPointFromSelection(string selection)
    {
        if (!ConfigIsExisting("lfheliCrewSeatCount"))
            return super.GetDoorConditionPointFromSelection(selection);

        string key = selection;
        key.ToLower();

        switch (key)
        {
            case "seat_driver": return "lfheli_con_driver";
            case "seat_codriver": return "lfheli_con_codriver";
            case "seat_gunnerl": return "lfheli_con_gunnerl";
            case "seat_gunnerr": return "lfheli_con_gunnerr";
            case "seat_cargo1": return "lfheli_con_cargo1";
            case "seat_cargo2": return "lfheli_con_cargo2";
            case "seat_cargo3": return "lfheli_con_cargo3";
            case "seat_cargo4": return "lfheli_con_cargo4";
            case "seat_cargo5": return "lfheli_con_cargo5";
            case "seat_cargo6": return "lfheli_con_cargo6";

            // --- G-B component alias table: filled by the RECEIVER from the extracted p3d. ---
            // Inert until the receiver uncomments and fills the numbering verified on the deployed PBO.
            // case "componentNN": return "lfheli_con_driver";
            // case "componentNN": return "lfheli_con_codriver";
            // case "componentNN": return "lfheli_con_gunnerl";
            // case "componentNN": return "lfheli_con_gunnerr";
            // case "componentNN": return "lfheli_con_cargo1";
            // case "componentNN": return "lfheli_con_cargo2";
            // case "componentNN": return "lfheli_con_cargo3";
            // case "componentNN": return "lfheli_con_cargo4";
            // case "componentNN": return "lfheli_con_cargo5";
            // case "componentNN": return "lfheli_con_cargo6";
        }
        return super.GetDoorConditionPointFromSelection(selection);
    }

    // Electricity source (DayZ 1.30). CarScript asks the vehicle for its battery through
    // these three Transport hooks (transport.c:830-843, carscript.c:1768, :2437). The
    // script chain skips OffroadHatchback, whose overrides (offroadhatchback.c:61-76)
    // would otherwise answer, so without them GetBattery() is null and the engine can
    // never start (NO_BATTERY). The airframes declare the CarBattery slot in config.
    // The other vital parts (SparkPlug/Radiator/EngineBelt/FuelTank) stay true - the
    // inherited Niva config provides them.
    override bool NeedElectricitySourceDevice()
    {
        return true;
    }

    override EntityAI GetElectricitySourceDevice()
    {
        return GetInventory().FindAttachment(CarBattery.SLOT_ID);
    }

    override string GetElectricitySourceDeviceType()
    {
        return "CarBattery";
    }

    // IsVitalGlowPlug true + no GlowPlug attached sets NO_IGNITER
    // (carscript.c:2011-2015) and the engine can never start; the Niva uses SparkPlug.
    override bool IsVitalGlowPlug()
    {
        return false;
    }

    // Vital-item check is authority-only. In 1.30 the check runs through
    // CheckVitalItemCallback (carscript.c:846-854, transport.c:423), and CarScript runs
    // it on the owner too; an owner whose inventory replica has not received the
    // SparkPlug/CarBattery yet stops a healthy engine one second after sitting down
    // (measured 2026-08-17, exit3-09: OnEngineStop <- vital-item check on the client with
    // plug=0 battery=0). The server repeats the same check every second, so nothing is lost.
    override protected void CheckVitalItemCallback(bool isVital, int slotId, Object caller = null, string callbackMethodName = "", Param params = null)
    {
        if (!GetGame().IsServer())
            return;
        super.CheckVitalItemCallback(isVital, slotId, caller, callbackMethodName, params);
    }

    // What a debug spawn leaves ready to fly: every tank full and one part in each slot this
    // airframe declares. CarScript.SpawnUniversalParts and SpawnAdditionalItems are for cars: they
    // create four bulbs, two spark plugs, radiators and tools with CreateInInventory, so whatever
    // has no slot here ended up loose in the cargo. FillUpCarFluids pours 200 litres, less than
    // the larger tanks hold.
    override void OnDebugSpawn()
    {
        if (!GetGame().IsServer() || m_State == LFHeliState.CRASHED)
            return;

        LFHeliFillTanks();
        LFHeliFitPart("CarBattery", "CarBattery");
        LFHeliFitPart("SparkPlug", "SparkPlug");
        LFHeliFitPart("Reflector_1_1", "HeadlightH7");
        LFHeliFitPart("Reflector_2_1", "HeadlightH7");
        if (IsVitalRadiator())
            LFHeliFitPart("CarRadiator", "CarRadiator");

        // Wheels intentionally NOT created: the Niva wheel suspension re-anchors the vertical
        // velocity whenever the wheels touch the ground and blocks liftoff. The engine starts
        // without them.
    }

    protected void LFHeliFillTanks()
    {
        Fill(CarFluid.FUEL, GetFluidCapacity(CarFluid.FUEL));
        Fill(CarFluid.OIL, GetFluidCapacity(CarFluid.OIL));
        Fill(CarFluid.BRAKE, GetFluidCapacity(CarFluid.BRAKE));
        Fill(CarFluid.COOLANT, GetFluidCapacity(CarFluid.COOLANT));
    }

    // Only into a slot of this airframe that is still empty, never into the cargo.
    protected void LFHeliFitPart(string slotName, string itemType)
    {
        int slotId = InventorySlots.GetSlotIdFromString(slotName);
        if (slotId == InventorySlots.INVALID || !GetInventory().HasAttachmentSlot(slotId))
            return;
        if (!GetInventory().FindAttachment(slotId))
            GetInventory().CreateAttachmentEx(itemType, slotId);
    }

#ifdef DIAG
    // Runs 700 ms after every spawn, loaded vehicles included. An airframe that must keep the
    // inventory it was saved with overrides this one and leaves OnDebugSpawn to the debug menus.
    protected void LFHeliAutoCondition()
    {
        OnDebugSpawn();
    }
#endif

    // ---- read-only pilot HUD telemetry ----

    float LFHeliHudAGL()
    {
        if (!m_Snap)
            return 0;
        return m_Snap.ComputeAGL(GetPosition());
    }

    // Velocity of the flight itself, without the extra one that pays a hidden correction.
    protected vector HudVelocity()
    {
        vector velocity = GetVelocity(this);
        if (m_Sync)
            velocity = m_Sync.Shown(velocity);
        return velocity;
    }

    float LFHeliHudVerticalSpeed()
    {
        vector velocity = HudVelocity();
        return velocity[1];
    }

    float LFHeliHudHeadingDeg()
    {
        vector orientation = GetOrientation();
        float heading = orientation[0];
        while (heading < 0)
            heading = heading + 360.0;
        while (heading >= 360.0)
            heading = heading - 360.0;
        return heading;
    }

    float LFHeliHudGroundSpeedKmh()
    {
        vector velocity = HudVelocity();
        float horizontalMps = Math.Sqrt(
            velocity[0] * velocity[0] + velocity[2] * velocity[2]);
        return horizontalMps * 3.6;
    }

    // Engine state as any CLIENT can see it: the native flag is not reliable on a proxy
    // (m_EngineOnSync exists for exactly that reason, :395/:1116/:1129), so callers that run on a
    // non-owner client must OR both. Server keeps reading the native state directly.
    bool LFHeliEngineOnReplicated()
    {
        return EngineIsOn() || m_EngineOnSync;
    }

    // Per-airframe FLIR capability, cached from lfheliHasFlir in EEInit.
    bool LFHeliHasFlir()
    {
        return m_HasFlir;
    }

    // Per-airframe pipper boresight, cached from the lfheliPipper*MS config pair
    // in EEInit. Airframes without both valid points get no pipper.
    bool LFHeliHasPipper()
    {
        return m_HasPipper;
    }

    vector LFHeliPipperNoseMS()
    {
        return m_PipperNoseMS;
    }

    vector LFHeliPipperTailMS()
    {
        return m_PipperTailMS;
    }

    // The boresight on the hull of this very moment. The direction comes from the axes of
    // the hull, not from two world points: those are only good to a millimetre far from
    // the origin of the map, and that already shakes a crosshair 300 m ahead.
    void LFHeliBoresight(out vector origin, out vector direction)
    {
        origin = ModelToWorld(m_PipperNoseMS);
        direction = VectorToParent(m_PipperNoseMS - m_PipperTailMS);
        direction.Normalize();
    }

    // First thing a straight line meets: ground, whatever stops a bullet, or water.
    // False when the way is clear; contact is then the end of the line.
    static bool LFHeliTrace(vector from, vector to, Object ignore, out vector contact)
    {
        vector side;
        int component;
        bool hit = DayZPhysics.RaycastRV(from, to, contact, side, component, NULL, NULL, ignore, false, false, ObjIntersectFire);
        if (!hit)
            contact = to;
        float under = GetGame().GetWaterDepth(contact);
        if (under <= 0)
            return hit;
        // The line went under water: bring the contact back to the surface.
        float drop = from[1] - contact[1];
        float back = 1.0;
        if (drop > under)
            back = under / drop;
        contact = contact + (from - contact) * back;
        return true;
    }

    // The auto-hover is at work, for the list of controls of the pilot.
    bool LFHeliHudHover()
    {
        return m_RecoverActiveNet && CrewMember(0) && (EngineIsOn() || m_EngineOnSync);
    }

    // ---- weapons ----
    // An airframe with weapons overrides both; the rest of the fleet carries none.

    // Shots left on each side and how many a side holds, for the HUD of the pilot.
    // False when the airframe carries no weapons.
    bool LFHeliHudAmmo(out int left, out int right, out int perSide)
    {
        left = 0;
        right = 0;
        perSide = 0;
        return false;
    }

    // One shot, asked by LFHeliTrigger on the client of the pilot. True if it went off.
    bool LFHeliShoot()
    {
        return false;
    }

    // Raw replicated flag, for probes that need to separate the two sources.
    bool LFHeliEngineOnSynced()
    {
        return m_EngineOnSync;
    }

    float LFHeliHudFuelFraction()
    {
        return GetFluidFraction(CarFluid.FUEL);
    }

    // ---- lifecycle / death ----

    // Exact callback: CarScript.OnBeforeEngineStart (carscript.c:1713). A crashed hull
    // is a terminal sim state (EOnSimulate returns early in CRASHED), so the vanilla ignition
    // must not admit it and leave the engine spinning under a frozen FSM.
    override bool OnBeforeEngineStart()
    {
        if (GetGame().IsServer() && m_State == LFHeliState.CRASHED)
        {
            // Same first step as CarScript.OnBeforeEngineStart: OnIgnition may already
            // have published the STARTING sound state, and a refusal must clear it.
            SetCarEngineSoundState(CarEngineSoundState.NONE);
            Print("[LFHELI-IGNITION] refused side=S reason=crashed");
            return false;
        }
        return super.OnBeforeEngineStart();
    }

    // Exact callback: Car.OnEngineStart (car.c:392). The server mirrors the
    // native engine state into m_EngineOnSync for late-join presentation.
    override void OnEngineStart()
    {
        super.OnEngineStart();
        NoteEngineOrder(true);
#ifdef DIAG
        LogEngineEdge("start");
#endif
#ifdef SERVER
        m_EngineOnSync = true;
        SetSynchDirty();
        // Backup for the crash contract: it is not proven on which side the engine
        // evaluates OnBeforeEngineStart, so stop a CRASHED hull from the start callback
        // itself. Deferred because EngineStop inside OnEngineStart hits the start path.
        if (m_State == LFHeliState.CRASHED)
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHeliStopEngineIfCrashed, 0, false);
#endif
    }

    // Queued from OnEngineStart; cancels a native start that slipped past the gate.
    protected void LFHeliStopEngineIfCrashed()
    {
        if (m_State == LFHeliState.CRASHED && EngineIsOn())
        {
            Print("[LFHELI-IGNITION] stopped side=S reason=crashed");
            EngineStop();
        }
    }

    // Exact callback: Car.OnEngineStop (car.c:397), not native EngineStop.
    override void OnEngineStop()
    {
        super.OnEngineStop();
        NoteEngineOrder(false);
#ifdef DIAG
        LogEngineEdge("stop");
#endif
#ifdef SERVER
        m_EngineOnSync = false;
        SetSynchDirty();
        LFHeliFLIRServerSession.CancelForHeli(this, "engine_stop");
#endif
    }

    // Vanilla CarScript.OnDriverExit stops a healthy engine when the gearbox is
    // engaged (carscript.c:1207-1215), and OnInput holds FIRST whenever the engine
    // runs. Shift to neutral instead so a pilot dismount never kills the engine
    // (AC-B18); deliberate stop, damage, battery/plug detach, unconscious/dead and
    // vital-item callbacks are untouched (they live outside OnDriverExit). The
    // super chain above CarScript is an empty stub (transport.c:161) - intentionally
    // not called: with super, native ShiftTo timing would decide whether the stop
    // still fires.
    //
    // G5: seat-0 empty ends owner flight prediction. Drop ALWAYS_ACTIVE left by
    // OwnerForceSimulate, kill residual flight energy, and ForceCorrection so the
    // still-owning client rewinds to the authority pose (pawn.c:206).
    override void OnDriverExit(Human player)
    {
        // One-shot EXIT pose vs CrewEntry(0) WS - reviews/2026-08-14-forense-lf001-exit-grok.md (ModelToWorld object.c:869; CrewEntry MS transport.c:131)
        if (m_FlightProbeEnabled && player != null)
        {
            vector crewEntryMS;
            vector crewEntryDir;
            CrewEntry(0, crewEntryMS, crewEntryDir);
            vector crewEntryWS = ModelToWorld(crewEntryMS);
            vector playerPos = player.GetPosition();
            vector heliPos = GetPosition();
            Print("[LFHELI-EXIT] t=" + GetGame().GetTickTime().ToString() + " playerPos=" + playerPos.ToString() + " heliPos=" + heliPos.ToString() + " crewEntryWS=" + crewEntryWS.ToString() + " dPH=" + vector.Distance(playerPos, heliPos).ToString() + " dPC=" + vector.Distance(playerPos, crewEntryWS).ToString());
        }
        // Pilot left: a mirror restored before this exit must not open the owner takeoff window later.
        m_MirrorRestoreTime = -1000.0;
        ShiftTo(GetNeutralGear());
        if (ForceCommitEnabled())
        {
            dBodyActive(this, ActiveState.ACTIVE);
            SetVelocity(this, "0 0 0");
            dBodySetAngularVelocity(this, vector.Zero);
        }
        if (GetGame().IsServer())
        {
            InvalidateAuthChannel();
            SetSynchDirty();
            if (ForceCommitEnabled())
                ForceCorrection();
            // A/B handle for the character-ghost question (2026-08-19): the exiting player is
            // placed relative to the CLIENT's hull, which can still be stale, so the remote
            // re-registration is either the cure or an amplifier. -lfheliNoExitResync on the
            // server suppresses it for a run, no rebuild needed.
            if (m_ExitResyncDisabled)
                Print("[LFHELI-EXITSYNC] resync suppressed by -lfheliNoExitResync");
            else
                GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ExitRemoteResync, EXIT_REMOTE_RESYNC_DELAY_MS, false);
        }
        else
        {
            SnapToLastOwnerPose(player);
        }
    }

    // LF-001 (server): rebuild the network representation once the seat change has settled,
    // only while nobody is aboard (a seated crew member is linked to the hull).
    protected void ExitRemoteResync()
    {
        int seat;
        string line;

        if (!GetGame().IsServer())
            return;
        for (seat = 0; seat < CrewSize(); seat++)
        {
            if (CrewMember(seat))
                return;
        }
#ifdef SERVER
        // Fail-closed against the seat-release race (FLIR review 2026-08-17): a session may still
        // be in the table for a couple of hundred ms after the operator leaves seat 1. Skipping the
        // resync costs LF-001 for that get-out; destroying the hull under the session costs the
        // operator's camera and possibly their control.
        if (LFHeliFLIRServerSession.HasSessionForHeli(this))
        {
            if (m_FlightProbeEnabled)
                Print("[LFHELI-EXITSYNC] ev=resync-skipped reason=flir-session t=" + GetGame().GetTickTime().ToString());
            return;
        }
#endif
        GetGame().RemoteObjectTreeDelete(this);
        GetGame().RemoteObjectTreeCreate(this);
        if (m_FlightProbeEnabled)
        {
            line = "[LFHELI-EXITSYNC] ev=remote-resync t=" + GetGame().GetTickTime().ToString() + " pos=" + GetPosition().ToString();
            Print(line);
        }
    }

    // Client witness of the presented pose after the exit snap (LF-001).
    protected void ProbeExitSnap(int tagMs)
    {
        vector nowPos;
        string line;

        if (!m_FlightProbeEnabled)
            return;
        nowPos = GetPosition();
        line = "[LFHELI-EXITSNAP] ev=after ms=" + tagMs.ToString() + " t=" + GetGame().GetTickTime().ToString();
        line = line + " pos=" + nowPos.ToString() + " want=" + m_LastOwnerPos.ToString() + " d=" + vector.Distance(nowPos, m_LastOwnerPos).ToString();
        line = line + " own=" + IsOwner().ToString() + " crew0=" + (CrewMember(0) != null).ToString();
        Print(line);
    }

    // LF-001 (measured 2026-08-17, exit3 cells): on unpossess the client re-presents the
    // hull at its creation transform (spawn XZ, sunk) although the owner tick tracked the
    // authority until ~1.5 s before. Restore the last owner pose and carry the local player
    // by the same delta; the authority already holds the correct poses.
    protected void SnapToLastOwnerPose(Human player)
    {
        vector ghostPos;
        vector delta;
        float snapDelta;
        string line;

        if (!m_HaveLastOwnerPos)
            return;
        ghostPos = GetPosition();
        snapDelta = vector.Distance(ghostPos, m_LastOwnerPos);
        if (snapDelta <= 2.0)
            return;
        // OBSERVER ONLY since 2026-08-19. This used to SetPosition the hull to the last
        // owner pose, zero its velocity and carry the player by the same delta. The hull
        // move is measured INERT - it reverts inside 50 ms (EXITSNAP ev=after, exit3-08 and
        // the 2026-08-19 flight) - but the player teleport was never measured to revert, so
        // a client-side jump of up to the full ghost delta (140.2 m that flight) rode on a
        // correction that did nothing. Only the server re-registration repairs the proxy.
        if (m_FlightProbeEnabled)
        {
            line = "[LFHELI-EXITSNAP] t=" + GetGame().GetTickTime().ToString() + " delta=" + snapDelta.ToString();
            line = line + " from=" + ghostPos.ToString() + " to=" + m_LastOwnerPos.ToString();
            Print(line);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 50, false, 50);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 250, false, 250);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 500, false, 500);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 1000, false, 1000);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 2000, false, 2000);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeExitSnap, 4000, false, 4000);
        }
    }

    // Unify death handling across every state (R21-011). Fires server-side; a
    // PARKED entity that the tick early-out never reaches still crashes here.
    override void EEKilled(Object killer)
    {
        super.EEKilled(killer);   // carscript.c:1447 sets m_EngineDestroyed
#ifdef SERVER
        LFHeliFLIRServerSession.CancelForHeli(this, "killed");
#endif
        CrashTransition();
    }

    // Entity removed from the world: close any open spike CSV as incomplete so the
    // analyzer rejects the survivor prefix (R21-006). Each side owns only its run.
    override void EEDelete(EntityAI parent)
    {
#ifdef SERVER
        LFHeliFLIRServerSession.CancelForHeli(this, "deleted");
#endif
        // OnDriverExit arms ExitRemoteResync 200 ms out. Without this cancel the callback
        // can land on a hull that was removed inside that window and re-register a dead
        // entity's network tree. Remove is a no-op when nothing is queued.
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ExitRemoteResync);
        // Every other deferred call this hull queues on itself, cancelled for the same
        // reason: a callback on a removed entity runs against a dead instance.
#ifdef DIAG
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(DumpGetInProbe);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHeliDumpAnimationSources);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHeliDumpTextureState);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(TrySpikeStart);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHeliAutoCondition);
#endif
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ProbeExitSnap);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ProbeDoorPhasePostServer);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ProbeDoorPhasePostClient);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHeliStopEngineIfCrashed);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(FlushCrashStoreWrite);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(RetryCrashStoreRead);
        super.EEDelete(parent);   // carscript.c:539 client CleanupEffects
#ifdef DIAG
        if (m_Spike)
            m_Spike.OnLifecycleClose();
#endif
    }

    // CarScript embeds the drown timer in OnUpdate (carscript.c:1385-1422), so
    // soft water entries must neutralize its protected timer before the single
    // vanilla call. Detection uses the same engine point as vanilla (carscript.c:486-489).
    override void OnUpdate(float dt)
    {
        bool submerged;
        float contactSpeed;
        string contactType;

        if (GetGame().IsServer() && m_Tuning)
        {
            submerged = GetGame().GetWaterDepth(GetEnginePosWS()) > 0;
            if (submerged)
            {
                if (!m_WaterContact)
                {
                    m_WaterContact = true;
                    contactSpeed = GetVelocity(this).Length();
                    if (contactSpeed < m_Tuning.WaterCrashSpeedMps)
                    {
                        m_WaterContactSoft = true;
                        contactType = "soft";
                        EngineStop();   // car.c:247; one stop per dry-to-submerged transition
                    }
                    else
                    {
                        m_WaterContactSoft = false;
                        contactType = "violent";
                        CrashTransition();
                        EngineStop();
                        ForceCorrection();   // pawn.c:205-206; request native authoritative correction immediately
                    }
                    DbgLog("water contact v=" + FormatWaterSpeed(contactSpeed) + " -> " + contactType);
                }
                if (m_WaterContactSoft)
                {
                    if (EngineIsOn())
                        EngineStop();
                    m_DrownTime = -dt;   // vanilla adds dt below, leaving the soft-contact timer exactly 0
                }
            }
            else if (m_WaterContact)
            {
                m_WaterContact = false;
                m_WaterContactSoft = false;
                DbgLog("water exit");
            }
        }

        super.OnUpdate(dt);   // exactly once: preserves battery, brakes, and vanilla vehicle logic
    }

    // CarScript input is evaluated before this hook (transport.c:254-262). Keep
    // the inherited engine/vitals, but neutralize its wheel drivetrain so W/A/S/D,
    // Q/E and Shift cannot fight the Pawn flight channels or over-rev the motor.
    // Engine off is N; engine on is the single direct ratio configured by OH-1.
    override void OnInput(float dt)
    {
        super.OnInput(dt);
        SetThrottle(0.0);
        SetSteering(0.0);
        SetBrake(0.0);
        SetHandbrake(0.0);

        int desiredGear = CarGear.NEUTRAL;
        if (EngineIsOn())
            desiredGear = CarGear.FIRST;
        if (GetGear() != desiredGear)
            ShiftTo(desiredGear);
    }

    // Server-only flight tick (SF-8). super stays first; owner clients sample feel
    // telemetry and return before the authority FSM or actuation. Order on the
    // server is tuning/state/dt gates -> raw input -> restore -> snapshot -> scale
    // -> FSM/actuation -> sync throttle.
    override void EOnSimulate(IEntity other, float dt)
    {
        // super is the empty enentity.c EOnSimulate stub; CarScript engine, fluids and
        // part health remain in EOnPostSimulate. Keep this call first on both sides.
        super.EOnSimulate(other, dt);
        FrameProbeBegin();
        if (!GetGame().IsServer())
        {
            if (IsOwner())
            {
                bool ownerFeelTickReady = false;
                bool ownerForceEligible;
                bool replayStep = false;
                string ownerForceReason;

                if (m_Sync)
                    replayStep = m_Sync.StepBegin(this, OwnerSoftAllowed());

                // FIX-B1: with force flags the Move channel is the only input
                // source (ObtainMove samples; ReplayMove restores history).
                // ReadRawLocal here would re-predict every replay with the LIVE
                // stick and break deterministic re-sim. Flags 0 keep the prior
                // present path (bit-parity). ForceSpikeOwnerTick reads
                // m_Inputs.m_Recover: under force that is the Move value; under
                // kinematic it is refreshed by ReadRawLocal just below.
                if (!ForceCommitEnabled())
                    m_Inputs.ReadRawLocal(CrewMember(0));
                else if (m_Sync && !replayStep)
                    SampleStepStick();
                if (CrewMember(0))
                {
                    m_LastOwnerPos = GetPosition();
                    m_HaveLastOwnerPos = true;
                }
                ForceSpikeOwnerTick();
                // FIX-B3: owner abort clear arrives through rewind/authoritative state.
                if (m_Tuning && m_Snap && dt == dt && dt >= DT_MIN && dt <= m_Tuning.DtMax)
                {
                    FillSnapshot(dt);
                    if (m_Sync)
                        m_Sync.BeforeForces(this, OwnerSoftAllowed(), dt);
                    ownerFeelTickReady = true;
                }
                // G5 invariant: seat-0 empty => owner does not predict flight.
                // OwnerForceCommitEligible already requires a pilot for forces;
                // also release the ALWAYS_ACTIVE latch and residual energy so
                // native gravity cannot walk the local body off the authority.
                ownerForceEligible = OwnerForceCommitEligible(ownerForceReason);
                EmitB3Eligibility(ownerForceEligible, ownerForceReason);
                if (CrewMember(0))
                {
                    if (ownerForceEligible)
                        OwnerForceSimulate(dt);
                }
                else
                {
                    OwnerReleaseUncrewedPrediction(dt);
                }
                if (ownerFeelTickReady && m_Sync && CrewMember(0))
                {
                    m_Sync.StepEnd(this, OwnerSoftAllowed(), dt);
#ifdef DIAG
                    m_Sync.Report(dt);
#endif
                }
                if (ownerFeelTickReady)
                    MaybeLogCollectiveTelemetry(dt);
            }
            else if (m_Sync)
            {
                m_Sync.Reset();
            }
            RunAuthorityProbe();
            FrameProbeEnd();
            return;
        }
        if (m_SunkCheckPending)
            RaiseSunkHull();
        if (!m_ServerStepSeen)
            OnFirstServerStep();
        RunAuthorityProbe();

        if (CrewMember(0) && !m_LoggedWheelCensus)
        {
            m_LoggedWheelCensus = true;
            LogWheelCensus();
        }

        // The authority loads tuning in EEInit; without it there is no valid solve.
        if (!m_Tuning)
        {
            FrameProbeEnd();
            return;
        }

        if (GetGame().IsServer() && !m_LoggedFirstTick)
        {
            m_LoggedFirstTick = true;
            DbgLog("EOnSimulate firing (EntityEvent.SIMULATE mask OK)");
        }

        float now = GetGame().GetTickTime();

#ifdef DIAG
        // Spike arm may promote PARKED -> SPIKE before the early-out (server harness only).
        if (m_State == LFHeliState.PARKED && m_Spike.ShouldStart(now))
            EnterSpike();
#endif

        // Idle early-out BEFORE the snapshot (SC-012). PARKED wakes to SPOOLING
        // only on engine start (a single O(1) check, not flight logic).
        if (m_State == LFHeliState.PARKED)
        {
            if (EngineIsOn())
                SetHeliState(LFHeliState.SPOOLING);
            else
            {
                FrameProbeEnd();
                return;
            }
        }
        if (m_State == LFHeliState.CRASHED)
        {
            FrameProbeEnd();
            return;
        }

        // dt guard: reject NaN / denormal / oversized dt and keep the last finite
        // state. A sustained budget of invalid dt aborts an active spike cleanly
        // (CSV marked incomplete) instead of freezing while the client CSV keeps
        // growing (R21-013).
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax)
        {
            m_InvalidDtStreak = m_InvalidDtStreak + 1;
#ifdef DIAG
            if (m_State == LFHeliState.SPIKE && m_InvalidDtStreak >= DT_INVALID_BUDGET)
            {
                AbortSpike();
                SetHeliState(LFHeliState.PARKED);
            }
#endif
            FrameProbeEnd();
            return;
        }
        m_InvalidDtStreak = 0;

        // Sole entry to the real solve. With any force flag the axes come from
        // ConsumeMove (Pawn channel), not SyncedValue - bit-parity preserved when
        // both flags are 0 (ReadRawLocal path unchanged).
        if (ForceCommitEnabled())
            m_Inputs.RestoreRawForSolve();
        else
        {
            m_Inputs.ReadRawLocal(CrewMember(0));
            m_Inputs.RestoreRawForSolve();
        }
        // Ease the attitude command before anything consumes it. Must sit AFTER
        // RestoreRawForSolve (which rehydrates from raw) or the ease is discarded
        // every tick.
        m_Inputs.FilterCommandAxes(m_Tuning, dt);
        if (CrewMember(0))
            m_AuthSolveFed = m_AuthSolveFed + dt;
        FillSnapshot(dt);                                               // SC-013 single sample
        // Read before the reset below, which clears it: it ends the auto-hover.
        m_HoverLeverAsked = Math.AbsFloat(m_Inputs.m_CollectiveRaw) > 0.5;
        if (!CrewMember(0))
        {
            m_Inputs.Reset();
            ResetCollectiveLevel();
        }
        else if (m_State == LFHeliState.EMERGENCY_RECOVERY)
        {
            // Recovery may preserve the raw recover button for its exit gate, but it
            // must not bank a collective level that reappears on return to FLIGHT.
            ResetCollectiveLevel();
        }
        // FIX-B2: activity flags MUST use the RAW Move axes. FilterCommandAxes
        // writes m_CyclicPitch = m_CyclicPitchCmd, which decays asymptotically
        // and never hits exact 0 - so smoothed values keep attack tau forever and
        // AutoHover activity must use raw input. Diagnostic probe still samples
        // both raw and smoothed; only the StepStateMachine activity path uses raw.
        // FIX-m4: collective step source is always m_CollectiveRaw (same as owner).
        float probeCollectiveRaw = m_Inputs.m_CollectiveRaw;
        float probePitchRaw = m_Inputs.m_CyclicPitchRaw;
        float probeRollRaw = m_Inputs.m_CyclicRollRaw;
        float probeYawRaw = m_Inputs.m_YawRaw;
        float probePitchSmoothed = m_Inputs.m_CyclicPitch;
        float probeRollSmoothed = m_Inputs.m_CyclicRoll;
        ForceSpikeCaptureRecover();
        // Recovery flies on the neutral lever that the reset above left. One step of the
        // released lever on every tick was a constant order to sink.
        if (m_State != LFHeliState.EMERGENCY_RECOVERY)
            StepCollectiveLevel(probeCollectiveRaw, dt);
        m_Inputs.ApplyAuthorityScale(m_Snap, m_Tuning);
        // Force body cannot sleep under force modes (FIX-B5): ACTIVE allows sleep.
        if (ForceCommitEnabled() && IsFlightActiveState())
            dBodyActive(this, ActiveState.ALWAYS_ACTIVE);
        else if (IsFlightActiveState())
            dBodyActive(this, ActiveState.ACTIVE);
        CaptureYawReleaseEdge();
        m_InputProbeAccum = m_InputProbeAccum + dt;
        // 5 Hz during the desync diagnosis: at Vx~20 m/s a 1 Hz probe leaves ~20 m
        // between samples - the same order as the divergence being measured - and
        // interpolating through turns would eat the signal. Restore 1.0 after.
        if (m_InputProbeAccum >= 0.2)
        {
            if (m_Tuning.DebugLog == 1)
            {
                bool probeHasPilot;
                vector probePos;
                float srfY;
                float srfRoad;
                string probeMsg;

                probeHasPilot = CrewMember(0) != null;
                probePos = GetPosition();
                // SurfaceY: scripts\3_game\global\game.c:1162
                // SurfaceRoadY3D: game.c:1164; RoadSurfaceDetection.UNDER: scripts\3_game\constants.c:43
                srfY = GetGame().SurfaceY(probePos[0], probePos[2]);
                srfRoad = GetGame().SurfaceRoadY3D(probePos[0], probePos[1] + 0.5, probePos[2], RoadSurfaceDetection.UNDER);
                // Field ORDER is load-bearing: the client-side script logger truncates
                // lines at ~255 chars (the server logger does not), so the fields the
                // desync analysis depends on (pos/agl/vy/attitude) go FIRST and the
                // sacrificial raw/scaled input channels go last. pos is the absolute
                // world X/Y/Z - agl alone is terrain-relative and hides horizontal
                // divergence (and reads differently over water, sea Y=0).
                // srfY/srfRoad sit after tgtVy (own concatenations) so a truncated
                // client line still carries both surface samples from this same GetPosition.
                probeMsg = "[input probe] side=" + GetGame().IsServer().ToString() + " state=" + m_State.ToString() + " pos=" + probePos.ToString();
                probeMsg = probeMsg + " agl=" + m_Snap.m_AGL.ToString() + " realVy=" + m_Snap.m_Velocity[1].ToString() + " tgtVy=" + m_Targets.m_Velocity[1].ToString();
                probeMsg = probeMsg + " srfY=" + srfY.ToString();
                probeMsg = probeMsg + " srfRoad=" + srfRoad.ToString();
                probeMsg = probeMsg + " pitchDeg=" + m_Snap.m_Orient[1].ToString() + " rollDeg=" + m_Snap.m_Orient[2].ToString() + " coll=" + m_Inputs.m_Collective.ToString() + " collRaw=" + probeCollectiveRaw.ToString() + " collLvl=" + m_CollectiveLevel.ToString();
                probeMsg = probeMsg + " rec=" + m_Inputs.m_Recover.ToString() + " eng=" + EngineIsOn().ToString() + " pilot=" + probeHasPilot.ToString() + " airborne=" + m_FlightAirborne.ToString() + " yaw=" + m_Inputs.m_Yaw.ToString();
                probeMsg = probeMsg + " pitchRaw=" + probePitchRaw.ToString() + " rollRaw=" + probeRollRaw.ToString() + " pitchScl=" + probePitchSmoothed.ToString() + " rollScl=" + probeRollSmoothed.ToString();
                probeMsg = probeMsg + " rpm=" + EngineGetRPM().ToString() + " rpmIdle=" + EngineGetRPMIdle().ToString() + " fuel=" + GetFluidFraction(CarFluid.FUEL).ToString() + " engH=" + GetHealth01("Engine", "").ToString();
                DbgLog(probeMsg);
            }
            m_InputProbeAccum = 0;
        }

        StepStateMachine(probePitchRaw != 0.0, probeRollRaw != 0.0, probeYawRaw != 0.0);
        BurnFlightFuel(dt);
        MaybeLogCollectiveTelemetry(dt);
        // FIX-B3: abort expiry while force path is disabled by the latch.
        if (m_ForceClampAborted)
            TickForceClampAbortExpiry(dt, false);
        EmitCycleTelemetry(dt);

        // Non-spike actuation is owned by the FLIGHT / EMERGENCY_RECOVERY branches
        // in StepStateMachine. The spike harness and sync publish remain server-only.
        if (GetGame().IsServer())
        {
#ifdef DIAG
            if (m_State == LFHeliState.SPIKE)
                m_Spike.Step(this, m_Snap, dt);   // scripted trajectory via ApplyActuation
#endif
            bool authSolveEligible = m_State == LFHeliState.FLIGHT || m_State == LFHeliState.EMERGENCY_RECOVERY || m_State == LFHeliState.SPIKE;
            if (authSolveEligible && m_FlightProbeEnabled)
                PublishAuthChannel(GetVelocity(this));   // only the flight probes read it
            SyncThrottle(dt);
        }
        FrameProbeEnd();
    }

    // The native engine charges fuel by the gearbox, which stays at idle in the air: ten
    // minutes of flight cost 0.06 litres. An airframe with lfheliFuelHours empties a full
    // tank in that many hours of flight, and in twice as many with the rotor turning on
    // the ground. On an empty tank the native check stops the engine and recovery lands it.
    protected void BurnFlightFuel(float dt)
    {
        if (m_FuelHours <= 0 || !EngineIsOn())
            return;
        if (m_FlightAirborne)
            m_FuelBurnS = m_FuelBurnS + dt;
        else
            m_FuelBurnS = m_FuelBurnS + dt * 0.5;
        if (m_FuelBurnS < 1.0)
            return;
        Leak(CarFluid.FUEL, GetFluidCapacity(CarFluid.FUEL) * m_FuelBurnS / (m_FuelHours * 3600.0));
        m_FuelBurnS = 0;
    }

    // Flight-probe liveness evidence while a crew member is present; silent unless
    // m_FlightProbeEnabled. The client reaches this before its early return; only
    // the server increments m_AuthSolveFed, immediately before the real
    // snapshot/FSM/actuation pipeline.
    protected void RunAuthorityProbe()
    {
        if (!m_FlightProbeEnabled)
            return;
        Human pilot = CrewMember(0);
        if (!pilot)
        {
            m_AuthProbeLastTime = 0;
            m_AuthSolveFed = 0;
            return;
        }

        float now = GetGame().GetTickTime();
        if (m_AuthProbeLastTime > 0 && now - m_AuthProbeLastTime < AUTH_PROBE_INTERVAL_S)
            return;
        m_AuthProbeLastTime = now;

        string side = "C";
        if (GetGame().IsServer())
            side = "S";
        string line = "[LFHELI-AUTH] side=" + side + " solveFed=" + m_AuthSolveFed.ToString();
        line = line + " state=" + m_State.ToString() + " inQ=" + m_Inputs.m_CollectiveRaw.ToString();
        line = line + "," + m_Inputs.m_CyclicPitchRaw.ToString() + "," + m_Inputs.m_CyclicRollRaw.ToString() + "," + m_Inputs.m_YawRaw.ToString();
        Print(line);
        m_AuthSolveFed = 0;
    }

    // ---- Client tuning mirror (server <-> seated client) ----

    // Seat entry asks the server for the effective tuning used by mirrored sleep/wake.
    void OwnerRequestTuning()
    {
        if (GetGame().IsDedicatedServer())
            return;
        ScriptRPC rpc = new ScriptRPC();
        rpc.Send(this, LFHELI_RPC_TUNING_REQUEST, true, null);   // target=heli, identity=null -> server
    }

    override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
    {
        super.OnRPC(sender, rpc_type, ctx);

        if (rpc_type == LFHELI_RPC_TUNING_REQUEST)
        {
            PlayerBase pilot;
            PlayerIdentity pilotIdentity;
            ScriptRPC push;

            // Server: require a seated driver, then return the effective tuning to the requester.
            if (!GetGame().IsServer() || !m_Tuning || !sender)
                return;
            if (!CrewMember(0))
            {
                DbgLog("tuning REQUEST deferred: no driver in seat yet (client retries)");
                return;
            }
            pilot = PlayerBase.Cast(CrewMember(0));
            if (!pilot || !pilot.IsAlive())
            {
                DbgLog("tuning REQUEST rejected: seat 0 occupant is not a live player");
                return;
            }
            pilotIdentity = pilot.GetIdentity();
            if (!pilotIdentity || pilotIdentity.GetId() != sender.GetId())
            {
                DbgLog("tuning REQUEST rejected: sender identity does not match seat 0");
                return;
            }
            m_TuningGen = m_TuningGen + 1;
            push = new ScriptRPC();
            push.Write(m_TuningGen);
            WriteTuningToRPC(push);
            push.Send(this, LFHELI_RPC_TUNING_PUSH, true, sender);
            DbgLog("tuning PUSH gen=" + m_TuningGen.ToString() + " -> sender");
            return;
        }

        if (rpc_type == LFHELI_RPC_TUNING_PUSH)
        {
            // Client: apply the server tuning mirror used by sleep/wake presentation.
            // Side gate (R21L-001): the server-authoritative m_Tuning must never be
            // writable through this client-bound RPC; fail closed on the authority.
            if (GetGame().IsServer())
                return;
            int gen;
            if (!ctx.Read(gen))
                return;
            if (!ReadTuningFromRPC(ctx))
                return;
            m_TuningGen = gen;
            DbgLog("tuning PUSH gen=" + gen.ToString() + " applied");
            return;
        }
    }

    // Serialize the effective v12 solver fields into a PUSH. Order MUST match
    // ReadTuningFromRPC. IV-4 appends after DebugLog to preserve the v12 prefix.
    protected void WriteTuningToRPC(ScriptRPC rpc)
    {
        rpc.Write(m_Tuning.DtMax);
        rpc.Write(m_Tuning.HoverLiftBase);
        rpc.Write(m_Tuning.CollectiveAuthority);
        rpc.Write(m_Tuning.DragTauVertS);
        rpc.Write(m_Tuning.CyclicRateMaxDegS);
        rpc.Write(m_Tuning.TauAngularS);
        rpc.Write(m_Tuning.DragTauHorizS);
        rpc.Write(m_Tuning.YawRateMaxDegS);
        rpc.Write(m_Tuning.TorqueCouplingDegS);
        rpc.Write(m_Tuning.StabSoftDeg);
        rpc.Write(m_Tuning.StabHardDeg);
        rpc.Write(m_Tuning.StabAttenMax);
        rpc.Write(m_Tuning.StabRateMaxDegS);
        rpc.Write(m_Tuning.RecoverClimbMps);
        rpc.Write(m_Tuning.RecoverVelTauS);
        rpc.Write(m_Tuning.LiftoffCollective);
        rpc.Write(m_Tuning.LiftoffAglM);
        rpc.Write(m_Tuning.TouchdownAglM);
        rpc.Write(m_Tuning.TouchdownVyMaxMps);
        rpc.Write(m_Tuning.UncrewedRecoveryAglM);
        rpc.Write(m_Tuning.RecoverLevelDeg);
        rpc.Write(m_Tuning.RecoverParkDescentMps);
        rpc.Write(m_Tuning.LiftoffHoldTicks);
        rpc.Write(m_Tuning.TouchdownHoldTicks);
        rpc.Write(m_Tuning.TauAngularAttackS);
        rpc.Write(m_Tuning.TauAngularReleaseS);
        rpc.Write(m_Tuning.ClientPresentMode);
        rpc.Write(m_Tuning.ForceSpikeMode);
        rpc.Write(m_Tuning.VerticalForceMode);
        rpc.Write(m_Tuning.AttitudeForceMode);
        rpc.Write(m_Tuning.VertForceMaxAccel);
        rpc.Write(m_Tuning.VertForceClampAbortTicks);
        rpc.Write(m_Tuning.AttitudePGainPerS2);
        rpc.Write(m_Tuning.AttitudeDGainPerS);
        rpc.Write(m_Tuning.AttitudeAlphaMaxRadS2);
        rpc.Write(m_Tuning.YawResponseTauScale);
        // orden v11: AutoHoverMode, KTiltDegPerMps, AutoHoverMaxTiltDeg,
        // AutoHoverVelDeadbandMps, TurnCoordMode, TurnCoordGain,
        // CollectiveRampLevelsPerSec, AttitudeRateDampK.
        rpc.Write(m_Tuning.AutoHoverMode);
        rpc.Write(m_Tuning.KTiltDegPerMps);
        rpc.Write(m_Tuning.AutoHoverMaxTiltDeg);
        rpc.Write(m_Tuning.AutoHoverVelDeadbandMps);
        rpc.Write(m_Tuning.TurnCoordMode);
        rpc.Write(m_Tuning.TurnCoordGain);
        rpc.Write(m_Tuning.CollectiveRampLevelsPerSec);
        rpc.Write(m_Tuning.AttitudeRateDampK);
        // orden v12: CollectiveMode, CollectiveReleaseTargetLevel,
        // CollectiveReleaseDecayTauS, AutoHoverPitchAxis.
        rpc.Write(m_Tuning.CollectiveMode);
        rpc.Write(m_Tuning.CollectiveReleaseTargetLevel);
        rpc.Write(m_Tuning.CollectiveReleaseDecayTauS);
        rpc.Write(m_Tuning.AutoHoverPitchAxis);
        // Legacy v12 prefix ends at the diagnostic gate; IV-4 stays additive.
        rpc.Write(m_Tuning.DebugLog);
        rpc.Write(m_Tuning.RecoverTrackZeta);
        rpc.Write(m_Tuning.RecoverTrackOmegaNRadS);
        rpc.Write(m_Tuning.NormalRollTrackZeta);
        rpc.Write(m_Tuning.NormalRollTrackOmegaNRadS);
    }

    // Client side: read the fields in the SAME order into a temporary object.
    // Every ctx.Read is checked; a truncated packet fails closed with no tuning change.
    protected bool ReadTuningFromRPC(ParamsReadContext ctx)
    {
        LFHeliTuningData incoming = new LFHeliTuningData();   // ctor keeps defaults for fields not sent
        if (!ctx.Read(incoming.DtMax)) return false;
        if (!ctx.Read(incoming.HoverLiftBase)) return false;
        if (!ctx.Read(incoming.CollectiveAuthority)) return false;
        if (!ctx.Read(incoming.DragTauVertS)) return false;
        if (!ctx.Read(incoming.CyclicRateMaxDegS)) return false;
        if (!ctx.Read(incoming.TauAngularS)) return false;
        if (!ctx.Read(incoming.DragTauHorizS)) return false;
        if (!ctx.Read(incoming.YawRateMaxDegS)) return false;
        if (!ctx.Read(incoming.TorqueCouplingDegS)) return false;
        if (!ctx.Read(incoming.StabSoftDeg)) return false;
        if (!ctx.Read(incoming.StabHardDeg)) return false;
        if (!ctx.Read(incoming.StabAttenMax)) return false;
        if (!ctx.Read(incoming.StabRateMaxDegS)) return false;
        if (!ctx.Read(incoming.RecoverClimbMps)) return false;
        if (!ctx.Read(incoming.RecoverVelTauS)) return false;
        if (!ctx.Read(incoming.LiftoffCollective)) return false;
        if (!ctx.Read(incoming.LiftoffAglM)) return false;
        if (!ctx.Read(incoming.TouchdownAglM)) return false;
        if (!ctx.Read(incoming.TouchdownVyMaxMps)) return false;
        if (!ctx.Read(incoming.UncrewedRecoveryAglM)) return false;
        if (!ctx.Read(incoming.RecoverLevelDeg)) return false;
        if (!ctx.Read(incoming.RecoverParkDescentMps)) return false;
        if (!ctx.Read(incoming.LiftoffHoldTicks)) return false;
        if (!ctx.Read(incoming.TouchdownHoldTicks)) return false;
        if (!ctx.Read(incoming.TauAngularAttackS)) return false;
        if (!ctx.Read(incoming.TauAngularReleaseS)) return false;
        if (!ctx.Read(incoming.ClientPresentMode)) return false;
        if (!ctx.Read(incoming.ForceSpikeMode)) return false;
        if (!ctx.Read(incoming.VerticalForceMode)) return false;
        if (!ctx.Read(incoming.AttitudeForceMode)) return false;
        if (!ctx.Read(incoming.VertForceMaxAccel)) return false;
        if (!ctx.Read(incoming.VertForceClampAbortTicks)) return false;
        if (!ctx.Read(incoming.AttitudePGainPerS2)) return false;
        if (!ctx.Read(incoming.AttitudeDGainPerS)) return false;
        if (!ctx.Read(incoming.AttitudeAlphaMaxRadS2)) return false;
        if (!ctx.Read(incoming.YawResponseTauScale)) return false;
        // orden v11: AutoHoverMode, KTiltDegPerMps, AutoHoverMaxTiltDeg,
        // AutoHoverVelDeadbandMps, TurnCoordMode, TurnCoordGain,
        // CollectiveRampLevelsPerSec, AttitudeRateDampK.
        if (!ctx.Read(incoming.AutoHoverMode)) return false;
        if (!ctx.Read(incoming.KTiltDegPerMps)) return false;
        if (!ctx.Read(incoming.AutoHoverMaxTiltDeg)) return false;
        if (!ctx.Read(incoming.AutoHoverVelDeadbandMps)) return false;
        if (!ctx.Read(incoming.TurnCoordMode)) return false;
        if (!ctx.Read(incoming.TurnCoordGain)) return false;
        if (!ctx.Read(incoming.CollectiveRampLevelsPerSec)) return false;
        if (!ctx.Read(incoming.AttitudeRateDampK)) return false;
        // orden v12: CollectiveMode, CollectiveReleaseTargetLevel,
        // CollectiveReleaseDecayTauS, AutoHoverPitchAxis.
        if (!ctx.Read(incoming.CollectiveMode)) return false;
        if (!ctx.Read(incoming.CollectiveReleaseTargetLevel)) return false;
        if (!ctx.Read(incoming.CollectiveReleaseDecayTauS)) return false;
        if (!ctx.Read(incoming.AutoHoverPitchAxis)) return false;
        if (!ctx.Read(incoming.DebugLog)) return false;
        if (!ctx.Read(incoming.RecoverTrackZeta)) return false;
        if (!ctx.Read(incoming.RecoverTrackOmegaNRadS)) return false;
        if (!ctx.Read(incoming.NormalRollTrackZeta)) return false;
        if (!ctx.Read(incoming.NormalRollTrackOmegaNRadS)) return false;
        incoming.Precompute();
        m_Tuning = incoming;
        return true;
    }

    // Sample the current engine-replicated pose when a bank packet arrives. The
    // callback is client-side by contract (P:\scripts\3_game\entities\entityai.c:3071-3075).
    override void OnVariablesSynchronized()
    {
        super.OnVariablesSynchronized();
        // Reflect the synced door state on the client (idempotent via the *AnimShown
        // cache). MUST run before the CLIENT_SMOOTHING early-out below.
        ApplyDoorAnim();
        if (m_AuthSeq != m_LastAuthSeq)
            m_AuthChangedThisFrame = true;
        m_LastAuthSeq = m_AuthSeq;
        m_LastAuthRecvTime = GetGame().GetTickTime();
        m_LastAuthVelocity = Vector(m_AuthVelX, m_AuthVelY, m_AuthVelZ);
        if (!CLIENT_SMOOTHING_ENABLED)
            return;   // client smoothing off: native CarScript replication owns the pose (RFFS)
        if (GetGame().IsDedicatedServer() || GetGame().IsServer())
            return;
        if (!IsClientSmoothingState())
        {
            ResetClientSmoothing();
            return;
        }
        CaptureClientSync(GetPosition(), GetVelocity(this));
    }

    // The frame average uses a stable two-decimal log field.
    protected string FormatFpsAverageMs(float averageMs)
    {
        int hundredths = Math.Round(averageMs * 100.0);
        int whole = hundredths / 100;
        int fraction = hundredths % 100;
        string fractionText = fraction.ToString();
        if (fraction < 10)
            fractionText = "0" + fractionText;
        return whole.ToString() + "." + fractionText;
    }

    // Server hook that runs at the START of a get-in or get-out, before the possession
    // is released. In 1.29 the actions called CarScript.ForceUpdateLightsStart here;
    // 1.30 marked it [Obsolete("1.30: no replacement")] (carscript.c:2802-2806) and
    // nothing calls it, so the modified ActionGetInTransport/ActionGetOutTransport in
    // LFHeliCrewTransitionHooks.c call this method directly instead. Push a fresh
    // transport state and, while the owner still possesses the pawn, force its
    // correction: the client otherwise re-presents a stale non-owner transform (the
    // spawn pose) at the moment of the exit (LF-001, measured 2026-08-17 with the
    // bilateral EXIT probe and the exit3 cell).
    void LFHeliOnCrewTransitionStart()
    {
        if (GetGame().IsServer())
        {
            m_MountWakeUntil = GetGame().GetTickTime() + MOUNT_WAKE_S;
            // Get-out only: the same hook fires at get-in start
            // (actiongetintransport.c:100-107), where a sync/correction is not wanted.
            if (CrewMember(0))
            {
                Synchronize();
                if (ForceCommitEnabled())
                    ForceCorrection();
                if (m_FlightProbeEnabled)
                    Print("[LFHELI-EXITSYNC] t=" + GetGame().GetTickTime().ToString() + " pos=" + GetPosition().ToString() + " crew0=1");
            }
        }
    }

    // True while anything real interacts with this hull: any occupied seat (all
    // CrewSize() indices - the HH-60G shares this base with 10 seats), the
    // accept->command failsafe window, or a live vehicle command targeting this
    // hull (covers mount, ownership transfer, seat switch and dismount without
    // a clock). PARKED sleep must never fight these.
    protected bool IsBodyInteractionActive()
    {
        int i;
        float now;
        for (i = 0; i < CrewSize(); i++)
        {
            if (CrewMember(i))
                return true;
        }
        if (GetGame().GetTickTime() < m_MountWakeUntil)
            return true;
        if (GetGame().IsServer())
        {
            now = GetGame().GetTickTime();
            if (now < m_BodyScanNextTime)
                return m_BodyScanResult;
            m_BodyScanResult = false;
            GetGame().GetPlayers(m_PlayerScratch);
            for (i = 0; i < m_PlayerScratch.Count(); i++)
            {
                Human h = Human.Cast(m_PlayerScratch[i]);
                if (!h)
                    continue;
                HumanCommandVehicle hcv = h.GetCommand_Vehicle();
                if (hcv && hcv.GetTransport() == this)
                {
                    m_BodyScanResult = true;
                    break;
                }
            }
            m_BodyScanNextTime = now + BODY_SCAN_INTERVAL_S;
            return m_BodyScanResult;
        }
        Human lp = Human.Cast(GetGame().GetPlayer());
        if (!lp)
            return false;
        HumanCommandVehicle lcv = lp.GetCommand_Vehicle();
        return lcv && lcv.GetTransport() == this;
    }

    // PARKED sleep must only freeze a body that is actually settled: near-zero
    // velocity and AGL at ground level. A hull restored from storage mid-flight
    // fails this gate, stays awake via the mirrored un-settled wake below, falls
    // under native physics, settles, then sleeps - self-recovering the stored
    // instance (bug-ledger 2026-08-02 "restaurado EN VUELO"). AGL is sampled
    // live: m_Snap is stale in PARKED (EOnSimulate does not tick a sleeping
    // body); ComputeAGL reads no snapshot state (LFHeliSnapshot.c). The AGL
    // ceiling is capped locally: the tuning loader's ClampMinValue has no upper
    // bound, so a hand-tuned TouchdownAglM cannot re-open airborne sleep.
    // m_Tuning is null on a fresh client until the tuning RPC applies - grounded
    // is unknown without it, so neither sleep nor forced wake fires.
    protected bool IsGroundedForSleep()
    {
        if (GetGame().IsServer() && !m_ServerStepSeen)
            return false;
        if (GetGame().GetTickTime() < m_SleepWarmupUntil)
            return false;
        if (!m_Tuning)
            return false;
        if (GetVelocity(this).Length() > SLEEP_MAX_SPEED_MPS)
            return false;
        float aglLimit = Math.Min(m_Tuning.TouchdownAglM, SLEEP_MAX_AGL_M);
        return m_Snap.ComputeAGL(GetPosition()) < aglLimit;
    }

    // Server. A start of the server restores the hulls several seconds before the physics runs
    // (5 to 6 s measured on a loaded one), so the grace of EEInit is over before the first
    // step. A body put to sleep without a single step is saved at its centre of mass instead of
    // its origin, and every start moved the hull by that distance: the Gaviota sank 20 cm each
    // time. Nothing sleeps before the first step, and the grace counts from it.
    protected void OnFirstServerStep()
    {
        m_ServerStepSeen = true;
        m_SleepWarmupUntil = GetGame().GetTickTime() + SLEEP_WARMUP_S;
    }

    // Server, before the physics moves a hull that came back from storage: one that sank by
    // earlier starts goes back to its rest height. Measured against the terrain and not with
    // ComputeAGL, which counts from the water: a hull on the seabed stays there. The place is
    // the one of EEInit: from AfterStoreLoad to the first step GetPosition answers with the
    // centre of mass, and a height taken from it finds sunk a hull that is not, and moves it
    // aside at every start.
    protected void RaiseSunkHull()
    {
        vector place = m_StoredPlace;
        float depth;

        m_SunkCheckPending = false;
        if (!m_Snap || m_State != LFHeliState.PARKED || EngineIsOn() || CrewMember(0))
            return;
        if (vector.Distance(place, GetPosition()) > STORED_PLACE_MAX_M)
            return;
        depth = GetGame().SurfaceY(place[0], place[2]) + m_Snap.m_AglOriginShiftM - place[1];
        if (depth < SUNK_MIN_M || depth > SUNK_MAX_M)
            return;
        place[1] = place[1] + depth + SUNK_CLEARANCE_M;
        SetPosition(place);
        Print("[LFHELI-STORE] raised type=" + GetType() + " by=" + depth.ToString() + " to=" + place.ToString());
    }

    // Client: every helicopter there is. One that goes leaves a null behind.
    protected static ref array<LFHeli_Base> s_Here = new array<LFHeli_Base>;
    // Client: everybody else in a seat of this one that has an animation instance of its own.
    protected ref array<PlayerBase> m_SeatedOthers = new array<PlayerBase>;

    // Client, on every frame, from the mission.
    static void TickSeatedOthers()
    {
        for (int i = s_Here.Count() - 1; i >= 0; i--)
        {
            if (s_Here[i])
                s_Here[i].WatchSeatedOthers();
            else
                s_Here.Remove(i);
        }
    }

    // Such a seat keeps its instance until the server takes it away, a moment after the item in the hands
    // is shown again. That item would then be held with one hand from there on, for everybody but its
    // owner. The instance of the game is put back on the frame the seat is left, before the item is seen.
    protected void WatchSeatedOthers()
    {
        for (int i = m_SeatedOthers.Count() - 1; i >= 0; i--)
        {
            PlayerBase gone = m_SeatedOthers[i];
            if (gone && CrewMemberIndex(gone) >= 0)
                continue;
            if (gone)
                gone.LFHeliSeatLeft();
            m_SeatedOthers.Remove(i);
        }
        for (int seat = 0; seat < CrewSize(); seat++)
        {
            PlayerBase person = PlayerBase.Cast(CrewMember(seat));
            if (!person || !person.IsAlive() || person == GetGame().GetPlayer() || m_SeatedOthers.Find(person) >= 0)
                continue;
            if (!person.GetItemAccessor().IsAutoAnimInstUpdateOnHandsChangeEnabled())
                m_SeatedOthers.Insert(person);
        }
    }

    // Client presentation smoothing (the 3.7 pass), DISABLED by CLIENT_SMOOTHING_ENABLED.
    // RFFS registers FRAME and drives a server-side dBodyActive there
    // (RFFSHeli_Core.c:1005-1006, replicated in EOnSimulate) plus a periodic client
    // re-sim; it carries no client pose smoothing. LFHeli follows suit; body retained
    // for the A/B flip (SC-C1b).
    // EOnFrame signature: P:\scripts\1_core\proto\enentity.c:183.
    override void EOnFrame(IEntity other, float timeSlice)
    {
        vector targetPos;
        vector smoothedPos;
        float alpha;

        // FRAME breaks the sleeping-body circle that EOnSimulate cannot. Keep motor-off
        // auto-park on the owner and uncrewed down-spool on the server ticking until
        // PARKED (bug-ledger 2026-07-17; R22-09); PARKED remains sleepable. enphysics.c:64.
        if (GetGame().IsServer())
        {
            if (m_SunkCheckPending)
                RaiseSunkHull();
            // Native ownership acquisition can wake a stationary Car body. PARKED has no
            // solver output to settle that body, so keep the engine-off authority asleep.
            if (m_State == LFHeliState.PARKED && !EngineIsOn() && !IsBodyInteractionActive() && IsGroundedForSleep())
            {
                dBodyActive(this, ActiveState.INACTIVE);
                if (!m_SleepStreakActive)
                {
                    DbgLog("[LFHELI-SLEEP] streak start side=S");
                    m_SleepStreakActive = true;
                }
                return;
            }
            if (m_SleepStreakActive)
            {
                DbgLog("[LFHELI-SLEEP] streak end side=S");
                m_SleepStreakActive = false;
            }
            // Un-settled PARKED body must keep simulating: a hull restored from
            // storage mid-flight has no autonomous exit from a sleeping state
            // (INACTIVE integrates nothing) and the wakes below all require an
            // engine or a pilot. Grounding re-enters the INACTIVE branch above.
            // Surfaces SurfaceY cannot see (roofs) keep the body awake - accepted
            // degradation, pre-sleep behavior.
            if (m_State == LFHeliState.PARKED && !EngineIsOn() && m_Tuning && !IsGroundedForSleep())
                dBodyActive(this, ActiveState.ACTIVE);
            if ((EngineIsOn() && CrewMember(0)) || IsFlightActiveState() || m_State == LFHeliState.SPOOLING)
                dBodyActive(this, ActiveState.ACTIVE);
            RunGroundAuthHeartbeat(timeSlice);
            return;   // server owns no client-presentation work below
        }
        RepeatLostEngineOrder();

#ifdef DIAG
        if (m_FlightProbeEnabled && m_HasCrewSeatCount && !GetGame().IsDedicatedServer())
        {
            m_FpsWinAccum = m_FpsWinAccum + timeSlice;
            m_FpsWinFrames = m_FpsWinFrames + 1;
            if (m_FpsWinAccum >= 5.0)
            {
                m_FpsWinCount = m_FpsWinCount + 1;
                float averageMs = 1000.0 * m_FpsWinAccum / m_FpsWinFrames;
                Print("[LFHELI-FPS] type=" + GetType() + " win=" + m_FpsWinCount.ToString() + " frames=" + m_FpsWinFrames.ToString() + " avg_ms=" + FormatFpsAverageMs(averageMs));
                m_FpsWinAccum = 0;
                m_FpsWinFrames = 0;
            }
        }
#endif

        // Client-side visual rotor spin (all clients; RFFS/MH6 baked-rotor pattern).
        // Cosmetic and client-local; no server work, no network sync.
        // A hull with a stopped rotor and nobody at the controls has nothing new to draw: one
        // pass a second, with the time gone by, keeps its dials and puts back the look the
        // engine restores now and then.
        if (m_RotorVisSpin >= 0.0001 || EngineIsOn() || m_EngineOnSync || CrewMember(0))
        {
            m_RotorRestS = 0;
            DriveRotorVisual(timeSlice);
        }
        else
        {
            m_RotorRestS = m_RotorRestS + timeSlice;
            if (m_RotorRestS >= 1.0)
            {
                DriveRotorVisual(m_RotorRestS);
                m_RotorRestS = 0;
            }
        }

        // Mirror the PARKED sleep on the physics owner: entering a stopped heli wakes the
        // native body client-side too. Engine start falls through to the existing ACTIVE wake.
        if (IsOwner() && m_State == LFHeliState.PARKED && !EngineIsOn() && !IsBodyInteractionActive() && IsGroundedForSleep())
        {
            dBodyActive(this, ActiveState.INACTIVE);
            if (!m_SleepStreakActive)
            {
                DbgLog("[LFHELI-SLEEP] streak start side=C");
                m_SleepStreakActive = true;
            }
            return;
        }
        if (m_SleepStreakActive)
        {
            DbgLog("[LFHELI-SLEEP] streak end side=C");
            m_SleepStreakActive = false;
        }

        // Mirror of the server-side un-settled PARKED wake: the physics owner
        // must integrate the fall of a hull restored airborne.
        if (IsOwner() && m_State == LFHeliState.PARKED && !EngineIsOn() && m_Tuning && !IsGroundedForSleep())
            dBodyActive(this, ActiveState.ACTIVE);

        // Keep the owner-side native body awake while its pilot remains seated.
        if (LFHeliOwnerWakeEnabled() && IsOwner() && CrewMember(0) && (EngineIsOn() || IsFlightActiveState() || m_State == LFHeliState.SPOOLING))
            dBodyActive(this, ActiveState.ACTIVE);

        if (IsOwner() && CrewMember(0) && !m_LoggedCrewGeom)
        {
            m_LoggedCrewGeom = true;
            LogCrewGeometry();
        }

        // Keep retrying until the client tuning mirror arrives. This preserves the
        // settled PARKED sleep/wake checks; it does not enable a client flight solve.
        if (IsOwner() && !m_Tuning)
        {
            m_HandshakeRetryAccum = m_HandshakeRetryAccum + timeSlice;
            if (m_HandshakeRetryAccum >= 0.5)
            {
                m_HandshakeRetryAccum = 0;
                OwnerRequestTuning();
            }
        }

        if (!CLIENT_SMOOTHING_ENABLED)
            return;   // client smoothing off: native replication owns the client pose (RFFS)
        if (GetGame().IsDedicatedServer() || GetGame().IsServer())
            return;
        if (timeSlice != timeSlice || timeSlice <= 0)
            return;
        if (!IsClientSmoothingState())
        {
            ResetClientSmoothing();
            return;
        }

        if (!m_ClientSmoothingReady)
            CaptureClientSync(GetPosition(), GetVelocity(this));
        else if (m_ClientSmoothingStale)
            return;
        else
            m_ClientSyncAge = m_ClientSyncAge + timeSlice;

        if (m_ClientSyncAge > CLIENT_SMOOTH_STALE_S)
        {
            // Fail-safe: stop extrapolating and snap the local replica to the
            // last server snapshot until a fresh SyncVar packet arrives.
            SetPosition(m_ClientSyncedPos);   // P:\scripts\3_game\entities\object.c:300
            m_ClientRenderPos = m_ClientSyncedPos;
            m_ClientSmoothingStale = true;
            return;
        }

        targetPos = m_ClientSyncedPos + m_ClientSyncedVelocity * m_ClientSyncAge;
        alpha = 1.0 - Math.Pow(m_ClientCorrectionKPerSec, timeSlice);
        smoothedPos = m_ClientRenderPos + (targetPos - m_ClientRenderPos) * alpha;
        if (!IsFiniteVector(smoothedPos))
            return;

        // Client-replica presentation only. The server never executes this hook
        // and remains the sole writer of logical flight state (SC-015).
        SetPosition(smoothedPos);   // P:\scripts\3_game\entities\object.c:300
        m_ClientRenderPos = smoothedPos;
    }

    protected void CaptureClientSync(vector pos, vector velocity)
    {
        if (!m_ClientSmoothingReady)
            m_ClientRenderPos = pos;
        m_ClientSyncedPos = pos;
        m_ClientSyncedVelocity = velocity;
        m_ClientSyncAge = 0;
        m_ClientSmoothingReady = true;
        m_ClientSmoothingStale = false;
    }

    protected void ResetClientSmoothing()
    {
        m_ClientSyncAge = 0;
        m_ClientSmoothingReady = false;
        m_ClientSmoothingStale = false;
    }

    // The four appended fields form one coherent bank when the caller dirties it.
    // Overflow is fail-closed: seq=0 is published and the previous velocity payload
    // is left untouched, so no clipped value can masquerade as authority.
    protected void PublishAuthChannel(vector realVelocity)
    {
        if (!GetGame().IsServer())
            return;
        if (!IsFiniteVector(realVelocity) || Math.AbsFloat(realVelocity[0]) > 120.0 || Math.AbsFloat(realVelocity[1]) > 120.0 || Math.AbsFloat(realVelocity[2]) > 120.0)
        {
            m_AuthSeq = 0;
            return;
        }
        m_AuthVelX = realVelocity[0];
        m_AuthVelY = realVelocity[1];
        m_AuthVelZ = realVelocity[2];
        m_AuthSeq = m_AuthSeq + 1;
        if (m_AuthSeq < 1 || m_AuthSeq > 1023)
            m_AuthSeq = 1;
    }

    protected void InvalidateAuthChannel()
    {
        if (GetGame().IsServer())
            m_AuthSeq = 0;
    }

    // PARKED+engine-off+crew keeps a distinct 10 Hz accumulator. Crew presence
    // makes IsBodyInteractionActive return true, so the sleep return is bypassed.
    protected void RunGroundAuthHeartbeat(float dt)
    {
        if (!m_FlightProbeEnabled || !m_Tuning || m_State != LFHeliState.PARKED || EngineIsOn() || !CrewMember(0))
        {
            m_GroundAuthAccum = 0;
            return;
        }
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax || m_Tuning.SyncHzIdle <= 0)
            return;
        float interval = 1.0 / m_Tuning.SyncHzIdle;
        m_GroundAuthAccum = m_GroundAuthAccum + dt;
        if (m_GroundAuthAccum < interval)
            return;
        PublishAuthChannel(vector.Zero);
        SetSynchDirty();
        m_GroundAuthAccum = m_GroundAuthAccum - interval;
        if (m_GroundAuthAccum > interval)
            m_GroundAuthAccum = interval;
    }

    // Capture the release edge from RAW Q/E. A filtered command approaches zero
    // asymptotically and would hide the release path that this cycle measures.
    protected void CaptureYawReleaseEdge()
    {
        float rawYaw = m_Inputs.m_YawRaw;
        if (!IsFlightActiveState())
        {
            m_YawTelemetryTracking = false;
            m_YawTelemetryPrevRaw = rawYaw;
            return;
        }
        if (m_YawTelemetryTracking && rawYaw != 0.0)
            m_YawTelemetryTracking = false;
        if (m_YawTelemetryPrevRaw != 0.0 && rawYaw == 0.0)
        {
            m_YawTelemetryTracking = true;
            m_YawTelemetryReleaseHeading = m_Snap.m_Orient[0];
            m_YawTelemetryReleaseRate = m_Targets.m_YawRate;
        }
        m_YawTelemetryPrevRaw = rawYaw;
    }

    // Emit one yaw result per completed release and a 1 Hz vertical flight sample.
    protected void EmitCycleTelemetry(float dt)
    {
        float headingDeltaDeg;
        float overshootDeg;
        string yawLine;
        string vertLine;

        if (!m_Tuning || m_Tuning.DebugLog < 1)
            return;
        if (m_YawTelemetryTracking && m_Inputs.m_YawRaw != 0.0)
            m_YawTelemetryTracking = false;
        if (m_YawTelemetryTracking && m_Targets.m_YawRate < 1.0 && m_Targets.m_YawRate > -1.0)
        {
            headingDeltaDeg = NormalizeHeadingDelta(m_Targets.m_Orient[0] - m_YawTelemetryReleaseHeading);
            overshootDeg = Math.AbsFloat(headingDeltaDeg);
            yawLine = "[LFHELI-YAW] releaseHeadingDeg=" + m_YawTelemetryReleaseHeading.ToString() + " releaseYawRateDegS=" + m_YawTelemetryReleaseRate.ToString();
            yawLine = yawLine + " stopHeadingDeg=" + m_Targets.m_Orient[0].ToString() + " headingDeltaDeg=" + headingDeltaDeg.ToString() + " overshootDeg=" + overshootDeg.ToString() + " maxDegS=" + m_Tuning.YawRateMaxDegS.ToString();
            DbgLog(yawLine);
            m_YawTelemetryTracking = false;
        }

        if (!EngineIsOn())
        {
            m_VertTelemetryAccum = 0;
            return;
        }
        m_VertTelemetryAccum = m_VertTelemetryAccum + dt;
        if (m_VertTelemetryAccum >= 1.0)
        {
            m_VertTelemetryAccum = m_VertTelemetryAccum - 1.0;
            vertLine = "[LFHELI-VERT] level=" + m_CollectiveLevel.ToString() + " coll=" + m_Inputs.m_Collective.ToString();
            vertLine = vertLine + " Vy=" + m_Snap.m_Velocity[1].ToString() + " agl=" + m_Snap.m_AGL.ToString();
            DbgLog(vertLine);
        }
    }

    protected float NormalizeHeadingDelta(float delta)
    {
        while (delta > 180.0)
            delta = delta - 360.0;
        while (delta < -180.0)
            delta = delta + 360.0;
        return delta;
    }

    // Presentation-mode seams use the mirrored server tuning. The wake seam
    // remains enabled before the handshake so a normal null mirror cannot sleep
    // the owner during acquisition.
    bool LFHeliOwnerWakeEnabled()
    {
        if (!m_Tuning)
            return true;
        return m_Tuning.ClientPresentMode == 0 || m_Tuning.ClientPresentMode == 1;
    }

    // States that keep the body simulated (awake) via server-side dBodyActive(ACTIVE). SPIKE is
    // excluded: it uses ALWAYS_ACTIVE from EnterSpike. = IsClientSmoothingState minus SPIKE.
    protected bool IsFlightActiveState()
    {
        return m_State == LFHeliState.FLIGHT || m_State == LFHeliState.EMERGENCY_RECOVERY;
    }

    protected bool IsClientSmoothingState()
    {
        return m_State == LFHeliState.FLIGHT || m_State == LFHeliState.EMERGENCY_RECOVERY || m_State == LFHeliState.SPIKE;
    }

    protected bool IsFiniteVector(vector value)
    {
        return value[0] == value[0] && value[1] == value[1] && value[2] == value[2] && value[0] < float.MAX && value[0] > float.LOWEST && value[1] < float.MAX && value[1] > float.LOWEST && value[2] < float.MAX && value[2] > float.LOWEST;
    }

    // ---- D3-1/D3-2 Pawn armature. Contract: pawn.c:274 ConsumeMove, :283
    // ReplayMove, :310 RewindState. ExpansionVehicleHelicopter.ReplayMove
    // :879-897 restores targets only (no solve/commit). Physical commit lives
    // exclusively in the EOnSimulate simulation branch (server authority /
    // owner IsOwner), calcando Expansion CarScript.c:2402-2424.

    protected override event typename GetMoveType()
    {
        return LFHeliMove;
    }

    protected override event typename GetOwnerStateType()
    {
        return LFHeliOwnerState;
    }

    // Owner: capture the pilot's RAW input into the move. ReadRawLocal runs
    // HERE because the native ObtainMove<->EOnSimulate order is not exposed to
    // script; relying on the last EOnSimulate read could serialize stale or
    // zero channels and gate G2 would validate an empty wiring.
    // G5: with no seat-0 occupant ReadRawLocal fails closed to neutral axes so
    // the still-owning client cannot inject live stick into the move buffer.
    protected override event void ObtainMove(/*inout*/ PawnMove pMove)
    {
        super.ObtainMove(pMove);
        LFHeliMove move = LFHeliMove.Cast(pMove);
        if (!move)
            return;
        // The step of this Move is already simulated: with LFHeliOwnerSync it carries the
        // stick that the step flew.
        if (!m_Sync || !m_Sync.m_StickSampled)
        {
            m_Inputs.ReadRawLocal(CrewMember(0));
#ifdef DIAG
            LFHeliScriptedPilot.OverrideRaw(this, m_Inputs);
#endif
        }
        m_Inputs.WriteToMove(move);
        if (m_Sync)
            m_Sync.OnObtain(move.GetMoveId());
        m_PawnObtained = m_PawnObtained + 1;
        m_PawnLastObtainId = move.GetMoveId();
        if (!m_PawnFirstObtainLogged)
        {
            m_PawnFirstObtainLogged = true;
            Print("[LFHELI-PAWN] ev=first-obtain side=" + PawnSideTag() + " t=" + GetGame().GetTickTime().ToString());
        }
        if (move.GetMoveId() % 64 == 0)
            PawnLogMovePayload("move", move);
        PawnMaybeLogCounters();
    }

    // Authority: store the five raw axes when any force flag is on so the
    // server solve consumes the Pawn Move (not SyncedValue). With both flags
    // off the solve path stays byte-identical to D3-1 (SyncedValue only).
    protected override event void ConsumeMove(PawnMove pMove)
    {
        super.ConsumeMove(pMove);
        LFHeliMove move = LFHeliMove.Cast(pMove);
        if (!move)
            return;
        if (ForceCommitEnabled())
        {
            m_Inputs.ReadFromMove(move);
            m_ForceMovesSinceLog = m_ForceMovesSinceLog + 1;
        }
        m_PawnConsumed = m_PawnConsumed + 1;
        m_PawnLastConsumeId = move.GetMoveId();
        if (!m_PawnFirstConsumeLogged)
        {
            m_PawnFirstConsumeLogged = true;
            Print("[LFHELI-PAWN] ev=first-consume side=" + PawnSideTag() + " t=" + GetGame().GetTickTime().ToString());
        }
        if (move.GetMoveId() % 64 == 0)
            PawnLogMovePayload("move", move);
        PawnMaybeLogCounters();
    }

    // Owner: restore the five raw axes from the Move and return. NO Solve and
    // NO physical commit here (ExpansionVehicleHelicopter.ReplayMove :879-897).
    // FIX-m1: only touch m_Inputs when force flags are on (bit-parity with D3-1
    // baseline when both flags are 0).
    // G5: with no seat-0 occupant skip restoring force inputs so replay cannot
    // re-arm a stick sample after the pilot has left.
    protected override event bool ReplayMove(PawnMove pMove)
    {
        LFHeliMove move = LFHeliMove.Cast(pMove);
        // Decided before anything else sees the Move: LFHeliOwnerSync takes the step after a
        // Move that it was given for a repeated one, and none follows a refused one.
        if (EndsReplayOnGround(move))
        {
            m_Inputs.ReadFromMove(move);
            return false;
        }
        bool allowed = super.ReplayMove(pMove);
        if (!allowed)
            return false;
        m_PawnReplayed = m_PawnReplayed + 1;
        if (move)
        {
            if (ForceCommitEnabled() && CrewMember(0))
                m_Inputs.ReadFromMove(move);
            if (m_Sync)
                m_Sync.OnReplay(move.GetMoveId());
            if (m_FlightProbeEnabled && move.GetMoveId() % 64 == 0)
                Print("[LFHELI-PAWN] ev=replay side=" + PawnSideTag() + " id=" + move.GetMoveId().ToString());
        }
        return true;
    }

    // Owner. Repeating Moves on the ground integrates gravity again without the contact: in
    // the picture of the pilot the hull falls through the runway and the next correction puts
    // it back, about four times a second (up to 64 cm at the take-off of the HH-60G). The local
    // replay ends while nothing flies the helicopter; new Moves are still sampled and sent.
    protected bool EndsReplayOnGround(LFHeliMove move)
    {
        // Rotor below working speed: nothing flies the helicopter, whatever the pilot holds.
        bool idle = m_State == LFHeliState.PARKED || m_State == LFHeliState.SPOOLING;
        bool atRest = m_State == LFHeliState.GROUND_READY && !m_FlightAirborne;
        bool landing = m_State == LFHeliState.FLIGHT && m_FlightAirborne;
        float now;

        if ((!idle && !atRest && !landing) || m_LiftoffTicks != 0)
            return false;
        if (GetGame().IsServer() || !IsOwner() || !CrewMember(0) || !m_Tuning || !m_Snap || !m_Inputs || !ForceCommitEnabled())
            return false;
        if (!move)
            return false;
        // Held down, the lever lifts nothing off the ground, and most landings end with it down.
        if (!idle && (move.m_CollectiveRaw > 0 || move.m_RecoverRaw || move.m_CyclicPitchRaw != 0 || move.m_CyclicRollRaw != 0 || move.m_YawRaw != 0))
            return false;
        now = GetGame().GetTickTime();
        if (landing && (now - m_LastContactTime > TOUCHDOWN_CONTACT_FRESH_S || IsForceSpikeWindowCli()))
            return false;
        if (now - m_MirrorRestoreTime > OWNER_MIRROR_FRESH_S)
            return false;
        if (landing)
            return IsGroundedForSleep();
        // The server already says that it is not airborne. The height over the terrain cannot
        // tell that on a roof, a slab or a slope; a hull that falls is told by its speed.
        return GetVelocity(this).Length() <= SLEEP_MAX_SPEED_MPS;
    }

    // Owner. An order to the engine travels once, inside a single Move. A Move can be lost on
    // its way, mostly in the first minutes in the seat, and the order goes with it.
    protected void NoteEngineOrder(bool on)
    {
        if (GetGame().IsServer() || !IsOwner())
            return;
        m_EngineOrderOn = on;
        m_EngineOrderUntil = GetGame().GetTickTime() + ENGINE_ORDER_WAIT_S;
        m_EngineOrderRetries = 0;
    }

    protected bool IsEngineOrderPending()
    {
        return m_EngineOrderUntil > 0 && GetGame().GetTickTime() < m_EngineOrderUntil;
    }

    // Owner, once per frame. When the server has not carried out the order, its next state
    // puts the engine back as it was: right after a start it went off by itself, and after a
    // stop it stayed on. The order is given again as soon as that shows here.
    protected void RepeatLostEngineOrder()
    {
        int retries;

        if (!IsEngineOrderPending() || EngineIsOn() == m_EngineOrderOn || m_EngineOrderRetries >= ENGINE_ORDER_RETRIES)
            return;
        if (m_EngineOrderUntil - GetGame().GetTickTime() > ENGINE_ORDER_WAIT_S - ENGINE_ORDER_RETRY_S)
            return;
        if (!IsOwner() || !CrewMember(0) || m_State == LFHeliState.CRASHED)
            return;
        // Never cut the engine of a helicopter that has left the ground meanwhile.
        if (!m_EngineOrderOn && IsFlightActiveState())
            return;
        retries = m_EngineOrderRetries + 1;
        m_EngineOrderRepeating = true;
        if (m_EngineOrderOn)
            EngineStart();
        else
            EngineStop();
        m_EngineOrderRepeating = false;
        m_EngineOrderRetries = retries;   // the order given again has just cleared it
    }

    // The pilot has already heard the first order.
    override void HandleEngineSound(CarEngineSoundState state)
    {
        if (m_EngineOrderRepeating)
            return;
        super.HandleEngineSound(state);
    }

    // Authority: snapshot the 21 predictive fields into the owner-bound state.
    // super first (CarScript writes m_fTime, carscript.c:2581).
    protected override event void ObtainState(/*inout*/ PawnOwnerState pState)
    {
        super.ObtainState(pState);
        LFHeliOwnerState state = LFHeliOwnerState.Cast(pState);
        if (!state)
            return;
        state.m_StatePred = m_State;
        state.m_RotorSpinPred = m_RotorSpin;
        state.m_PitchRatePred = m_Targets.m_PitchRate;
        state.m_RollRatePred = m_Targets.m_RollRate;
        state.m_YawRatePred = m_Targets.m_YawRate;
        state.m_EngineOnPred = EngineIsOn();
        state.m_FlightAirbornePred = m_FlightAirborne;
        state.m_LiftoffTicksPred = m_LiftoffTicks;
        state.m_TouchdownTicksPred = m_TouchdownTicks;
        state.m_InvalidDtStreakPred = m_InvalidDtStreak;
        state.m_CollectiveLevelPred = m_CollectiveLevel;
        state.m_CyclicPitchCmdPred = m_Inputs.m_CyclicPitchCmd;
        state.m_CyclicRollCmdPred = m_Inputs.m_CyclicRollCmd;
        state.m_PendulumRollPred = m_Targets.m_PendulumRoll;
        state.m_PendulumRollRatePred = m_Targets.m_PendulumRollRate;
        state.m_CollectiveLevelFPred = m_CollectiveLevelF;
        state.m_ContactTouchdownTicksPred = m_ContactTouchdownTicks;
        // Age, not a timestamp: GetTickTime() is per-process, so the owner cannot compare
        // an authority instant with its own clock (measured contactAge -31..-472 s).
        state.m_LastContactAgePred = Math.Clamp(GetGame().GetTickTime() - m_LastContactTime, 0.0, 1000.0);
        // Legacy OwnerState slots remain zero-filled for payload compatibility;
        // the continuous ramp has no repeat accumulator (LFHeliPawnState.c:90-91).
        state.m_CollectiveRepeatDirPred = 0;
        state.m_CollectiveRepeatAccumPred = 0;
        state.m_ForceClampAbortedPred = m_ForceClampAborted;
        if (m_FlightProbeEnabled && GetGame().IsServer())
        {
            vector comPivotStateTransform[4];
            vector comPivotEntityTransform[4];
            vector comPivotBodyTransform[4];
            vector comPivotA;
            vector comPivotB;
            vector comPivotC;
            vector comPivotOrientation;
            float comPivotNow;
            bool comPivotPeriodic;
            bool comPivotStateChanged;
            int comPivotMoveId;
            string comPivotLine;

            state.GetWorldTransform(comPivotStateTransform);
            GetTransform(comPivotEntityTransform);
            dBodyGetWorldTransform(this, comPivotBodyTransform);
            comPivotA = comPivotStateTransform[3] - comPivotEntityTransform[3];
            comPivotB = comPivotStateTransform[3] - comPivotBodyTransform[3];
            comPivotC = comPivotBodyTransform[3] - comPivotEntityTransform[3];
            comPivotOrientation = GetOrientation();
            comPivotNow = GetGame().GetTickTime();
            comPivotPeriodic = comPivotNow - m_ComPivotLastPeriodicLog >= 1.0;
            comPivotStateChanged = m_ComPivotLastState != m_State;
            if (comPivotPeriodic || comPivotStateChanged)
            {
                comPivotMoveId = state.GetMoveId();
                comPivotLine = "[LFHELI-COMPIVOT] side=srv id=" + comPivotMoveId.ToString() + " A=" + comPivotA.ToString() + " B=" + comPivotB.ToString();
                comPivotLine = comPivotLine + " C=" + comPivotC.ToString() + " orient=" + comPivotOrientation.ToString();
                Print(comPivotLine);
                if (comPivotPeriodic)
                    m_ComPivotLastPeriodicLog = comPivotNow;
                m_ComPivotLastState = m_State;
            }
        }
    }

    // Owner: native rewind. super exactly once. FIX-B8: ADDITIVE and DROP do
    // not restore custom predictive state (ExpansionVehicleHelicopter.c:922-924
    // pattern; pawn.c:154-168). REPLAY restores all 21 fields 1:1.
    protected string ProbeClip(string value, int maxLength)
    {
        if (value.Length() <= maxLength)
            return value;
        return value.Substring(0, maxLength);
    }

    protected string ProbeFloatText(float value)
    {
        return ProbeClip(value.ToString(), PROBE_FLOAT_TEXT_MAX);
    }

    protected void FrameProbeBegin()
    {
        float now;
        float gap;
        float dPos;
        float dVel;
        vector startPos;
        vector startVel;
        vector measuredPos;
        vector expectedPos;
        int rewindDelta;
        int discValue;
        int mutantValue;
        int authValue;
        bool discontinuity;
        bool heartbeat;
        bool mutantApplied;
        bool authContact;
        string kind;
        string side;
        string line;

        if (!m_FlightProbeEnabled)
            return;
        if (!GetGame().IsServer() && !IsOwner())
            return;

        m_FrameProbeTick = m_FrameProbeTick + 1;
        now = GetGame().GetTickTime();
        startPos = GetPosition();
        startVel = GetVelocity(this);
        if (!m_FrameProbeHavePrevious)
            return;

        gap = now - m_FrameProbePreviousEndTime;
        measuredPos = startPos;
        mutantApplied = false;
        if (m_FrameProbeMutantEnabled && !m_FrameProbeMutantInjected && m_FrameProbeSeq > 0)
        {
            measuredPos = measuredPos + Vector(FRAME_PROBE_MUTANT_OFFSET_M, 0, 0);
            m_FrameProbeMutantInjected = true;
            mutantApplied = true;
        }

        expectedPos = m_FrameProbePreviousEndPos;
        if (gap > 0)
            expectedPos = expectedPos + m_FrameProbePreviousEndVel * gap;
        dPos = vector.Distance(expectedPos, measuredPos);
        dVel = vector.Distance(m_FrameProbePreviousEndVel, startVel);
        discontinuity = dPos >= FRAME_PROBE_POS_THRESHOLD_M || dVel >= FRAME_PROBE_VEL_THRESHOLD_MPS;
        rewindDelta = m_FrameProbeRewindCount - m_FrameProbePreviousRewindCount;
        authContact = !GetGame().IsServer() && IsOwner() && m_AuthSeq != m_FrameProbeLastAuthSeq;
        heartbeat = now - m_FrameProbeLastHeartbeat >= FRAME_PROBE_HEARTBEAT_S;
        if (!discontinuity && rewindDelta <= 0 && !heartbeat)
            return;

        kind = "hb";
        if (discontinuity || rewindDelta > 0)
            kind = "event";
        discValue = 0;
        if (discontinuity)
            discValue = 1;
        mutantValue = 0;
        if (mutantApplied)
            mutantValue = 1;
        authValue = 0;
        if (authContact)
            authValue = 1;
        m_FrameProbeSeq = m_FrameProbeSeq + 1;
        side = PawnSideTag();

        line = "[LFHELI-FRAME] v=2 seq=" + m_FrameProbeSeq.ToString() + " part=1/3 side=" + side + " kind=" + kind;
        line = line + " disc=" + discValue.ToString() + " mut=" + mutantValue.ToString() + " rw=" + m_FrameProbeRewindCount.ToString() + " rwD=" + rewindDelta.ToString();
        line = line + " auth=" + authValue.ToString() + " gap=" + ProbeFloatText(gap) + " dP=" + ProbeFloatText(dPos) + " dV=" + ProbeFloatText(dVel) + " tick=" + m_FrameProbeTick.ToString();
        Print(line);

        line = "[LFHELI-FRAME] v=2 seq=" + m_FrameProbeSeq.ToString() + " part=2/3 side=" + side + " t0=" + ProbeFloatText(m_FrameProbePreviousEndTime);
        line = line + " p0x=" + ProbeFloatText(m_FrameProbePreviousEndPos[0]) + " p0y=" + ProbeFloatText(m_FrameProbePreviousEndPos[1]) + " p0z=" + ProbeFloatText(m_FrameProbePreviousEndPos[2]);
        line = line + " v0x=" + ProbeFloatText(m_FrameProbePreviousEndVel[0]) + " v0y=" + ProbeFloatText(m_FrameProbePreviousEndVel[1]) + " v0z=" + ProbeFloatText(m_FrameProbePreviousEndVel[2]);
        Print(line);

        line = "[LFHELI-FRAME] v=2 seq=" + m_FrameProbeSeq.ToString() + " part=3/3 side=" + side + " t1=" + ProbeFloatText(now);
        line = line + " p1x=" + ProbeFloatText(measuredPos[0]) + " p1y=" + ProbeFloatText(measuredPos[1]) + " p1z=" + ProbeFloatText(measuredPos[2]);
        line = line + " v1x=" + ProbeFloatText(startVel[0]) + " v1y=" + ProbeFloatText(startVel[1]) + " v1z=" + ProbeFloatText(startVel[2]);
        Print(line);
        if (heartbeat)
            m_FrameProbeLastHeartbeat = now;
    }

    protected void FrameProbeEnd()
    {
        if (!m_FlightProbeEnabled)
            return;
        if (!GetGame().IsServer() && !IsOwner())
            return;
        m_FrameProbePreviousEndPos = GetPosition();
        m_FrameProbePreviousEndVel = GetVelocity(this);
        m_FrameProbePreviousEndTime = GetGame().GetTickTime();
        m_FrameProbePreviousRewindCount = m_FrameProbeRewindCount;
        m_FrameProbeLastAuthSeq = m_AuthSeq;
        m_FrameProbeHavePrevious = true;
    }

    protected override event void RewindState(PawnOwnerState pState, /*inout*/ PawnMove pMove, inout NetworkRewindType pRewindType)
    {
        if (m_FlightProbeEnabled && (GetGame().IsServer() || IsOwner()))
            m_FrameProbeRewindCount = m_FrameProbeRewindCount + 1;

        vector prePos = GetPosition();
        vector preVel = GetVelocity(this);
        vector incomingTransform[4];
        vector incomingVelocity;
        vector entityTransform[4];
        vector bodyTransform[4];
        vector entMinusPos;
        vector bodyMinusEnt;
        vector stateMinusBody;
        vector stateMinusEnt;
        vector velocityDelta;
        float incomingDPos;
        float incomingDVel;
        float rewindProbeNow;
        float refProbeNow;
        float refStateBodyDistance;
        bool refPeriodic;
        bool refPeak;
        int incomingMoveId;
        int refMoveId;
        string rewindProbeLine;
        string refProbeLine;
        LFHeliOwnerState state = LFHeliOwnerState.Cast(pState);

        // TransportOwnerState exposes the native correction target through
        // GetWorldTransform(out vector[4]) and GetLinearVelocity(out vector) (transport.c:13-17).
        if (m_FlightProbeEnabled && state && IsOwner())
        {
            state.GetWorldTransform(incomingTransform);
            state.GetLinearVelocity(incomingVelocity);

            GetTransform(entityTransform);
            dBodyGetWorldTransform(this, bodyTransform);
            entMinusPos = entityTransform[3] - prePos;
            bodyMinusEnt = bodyTransform[3] - entityTransform[3];
            stateMinusBody = incomingTransform[3] - bodyTransform[3];
            stateMinusEnt = incomingTransform[3] - entityTransform[3];
            velocityDelta = incomingVelocity - preVel;
            refStateBodyDistance = vector.Distance(incomingTransform[3], bodyTransform[3]);
            refProbeNow = GetGame().GetTickTime();
            if (refProbeNow - m_RefProbeWindowStart >= 1.0)
            {
                m_RefProbeWindowStart = refProbeNow;
                m_RefProbeLinesThisWindow = 0;
            }
            refPeriodic = refProbeNow - m_RefProbeLastPeriodicLog >= 2.0;
            refPeak = refStateBodyDistance > 6.0;
            if ((refPeriodic || refPeak) && m_RefProbeLinesThisWindow < 10)
            {
                refMoveId = state.GetMoveId();
                refProbeLine = "[LFHELI-REF] id=" + refMoveId.ToString() + " entMinusPos=" + entMinusPos.ToString() + " bodyMinusEnt=" + bodyMinusEnt.ToString();
                refProbeLine = refProbeLine + " stateMinusBody=" + stateMinusBody.ToString() + " velDelta=" + velocityDelta.ToString();
                Print(refProbeLine);
                refProbeLine = "[LFHELI-REF2] id=" + refMoveId.ToString() + " stateMinusEnt=" + stateMinusEnt.ToString() + " orient=" + GetOrientation().ToString();
                Print(refProbeLine);
                m_RefProbeLinesThisWindow = m_RefProbeLinesThisWindow + 1;
                if (refPeriodic)
                    m_RefProbeLastPeriodicLog = refProbeNow;
            }

            incomingDPos = vector.Distance(prePos, incomingTransform[3]);
            incomingDVel = vector.Distance(preVel, incomingVelocity);
            rewindProbeNow = GetGame().GetTickTime();
            if (rewindProbeNow - m_GndownRewindWindowStart >= 1.0)
            {
                m_GndownRewindWindowStart = rewindProbeNow;
                m_GndownRewindLinesThisWindow = 0;
            }
            if ((incomingDPos >= 3.0 || incomingDVel >= 0.05) && m_GndownRewindLinesThisWindow < 2)
            {
                incomingMoveId = state.GetMoveId();
                rewindProbeLine = "[LFHELI-GNDOWN] rewind id=" + incomingMoveId.ToString() + " dPos=" + incomingDPos.ToString() + " dVel=" + incomingDVel.ToString();
                Print(rewindProbeLine);
                m_GndownRewindLinesThisWindow = m_GndownRewindLinesThisWindow + 1;
            }
        }

        super.RewindState(pState, pMove, pRewindType);

        // ADDITIVE: moves become deltas — restoring absolute FSM/rates would
        // permanently jump the owner backward. DROP: acknowledgement only.
        // Skips are measured, never blindly corrected (design review 2026-08-31):
        // valid-time drift accumulation plus two fail-closed flag transitions are
        // the only writes allowed on this path.
        if (pRewindType == NetworkRewindType.ADDITIVE || pRewindType == NetworkRewindType.DROP)
        {
            int skipId = -1;
            if (pState)
                skipId = pState.GetMoveId();

            float driftNow = GetGame().GetTickTime();
            float driftGap = driftNow - m_RewindDriftLastNow;
            m_RewindDriftLastNow = driftNow;
            string driftMask = "";
            if (state)
            {
                if (state.m_StatePred != m_State)
                    driftMask = driftMask + "FSM;";
                if (Math.AbsFloat(state.m_CollectiveLevelFPred - m_CollectiveLevelF) > 0.05)
                    driftMask = driftMask + "COLL;";
                if (state.m_EngineOnPred != m_EngineOnAuthority)
                    driftMask = driftMask + "ENG;";
            }
            // Epoch breaks reset continuity: convergence, duplicate/regressed move
            // id (owner handoff, net re-creation), spike teleport, or a stale gap
            // (pause / invalid dt). Only forward ids with a sane gap accumulate.
            if (driftMask == "" || m_SpikeRunning || driftGap <= 0 || driftGap > 0.5)
                m_RewindDriftAccumS = 0;
            else if (state && skipId > m_RewindLastMoveId)
                m_RewindDriftAccumS = m_RewindDriftAccumS + driftGap;
            else if (state && skipId <= m_RewindLastMoveId)
                m_RewindDriftAccumS = 0;
            if (skipId > m_RewindLastMoveId)
                m_RewindLastMoveId = skipId;

            // Rate-limited drift line (max 2 per rolling second): the old
            // unconditional rewind-skip print flooded exactly when it mattered.
            if (driftNow - m_RewindSkipWindowStart >= 1.0)
            {
                m_RewindSkipWindowStart = driftNow;
                m_RewindSkipLinesThisWindow = 0;
            }
            if (m_FlightProbeEnabled && m_RewindSkipLinesThisWindow < 2)
            {
                Print(string.Format("[LFHELI-PAWN] ev=rewind-drift type=%1 id=%2 mask=%3 accumS=%4", pRewindType.ToString(), skipId, driftMask, m_RewindDriftAccumS));
                m_RewindSkipLinesThisWindow = m_RewindSkipLinesThisWindow + 1;
            }

            // The only mutations allowed on the skip path (review: O2 cut to
            // 2/19): each flag may move only in its fail-closed direction. A
            // stale ack can only make the owner MORE conservative; the next
            // REPLAY rewind restores the full bank either way.
            if (state)
            {
                if (m_EngineOnAuthority && !state.m_EngineOnPred)
                    m_EngineOnAuthority = false;
                if (!m_ForceClampAborted && state.m_ForceClampAbortedPred)
                    m_ForceClampAborted = true;
            }
            return;
        }

        // A non-skip rewind restores the full bank below: measured drift resolves.
        m_RewindDriftAccumS = 0;

        if (state)
        {
            m_State = state.m_StatePred;
            m_RotorSpin = state.m_RotorSpinPred;
            m_Targets.m_PitchRate = state.m_PitchRatePred;
            m_Targets.m_RollRate = state.m_RollRatePred;
            m_Targets.m_YawRate = state.m_YawRatePred;
            m_EngineOnAuthority = state.m_EngineOnPred;
            if (m_EngineOnAuthority == m_EngineOrderOn)
                m_EngineOrderUntil = 0;
            m_FlightAirborne = state.m_FlightAirbornePred;
            m_LiftoffTicks = state.m_LiftoffTicksPred;
            m_TouchdownTicks = state.m_TouchdownTicksPred;
            m_InvalidDtStreak = state.m_InvalidDtStreakPred;
            m_CollectiveLevel = state.m_CollectiveLevelPred;
            m_Inputs.m_CyclicPitchCmd = state.m_CyclicPitchCmdPred;
            m_Inputs.m_CyclicRollCmd = state.m_CyclicRollCmdPred;
            m_Targets.m_PendulumRoll = state.m_PendulumRollPred;
            m_Targets.m_PendulumRollRate = state.m_PendulumRollRatePred;
            m_CollectiveLevelF = state.m_CollectiveLevelFPred;
            m_ContactTouchdownTicks = state.m_ContactTouchdownTicksPred;
            m_LastContactTime = GetGame().GetTickTime() - state.m_LastContactAgePred;

            m_ForceClampAborted = state.m_ForceClampAbortedPred;
            // Owner-local stamp: OwnerForceSimulate trusts the mirrored FSM pair only while fresh.
            m_MirrorRestoreTime = GetGame().GetTickTime();
        }
        if (m_Sync)
            m_Sync.OnRewind();
    }

    protected string PawnSideTag()
    {
        if (GetGame().IsServer())
            return "A";
        return "O";
    }

    // One payload line per sampled move id, both sides; pawn_verdict.py pairs
    // them by exact id (gate G2). On the authority the line also carries the
    // delta vs the SyncedValue channel the solve still consumes.
    protected void PawnLogMovePayload(string eventTag, LFHeliMove move)
    {
        if (!m_FlightProbeEnabled)
            return;
        string payloadLine = "[LFHELI-PAWN] ev=" + eventTag + " side=" + PawnSideTag() + " id=" + move.GetMoveId().ToString();
        payloadLine = payloadLine + " coll=" + move.m_CollectiveRaw.ToString() + " pitch=" + move.m_CyclicPitchRaw.ToString();
        payloadLine = payloadLine + " roll=" + move.m_CyclicRollRaw.ToString() + " yaw=" + move.m_YawRaw.ToString();
        if (move.m_RecoverRaw)
            payloadLine = payloadLine + " rec=1";
        else
            payloadLine = payloadLine + " rec=0";
        if (GetGame().IsServer())
            payloadLine = payloadLine + " dColl=" + (move.m_CollectiveRaw - m_Inputs.m_CollectiveRaw).ToString();
        Print(payloadLine);
    }

    // 1 Hz aggregate per side, emitted from whichever hook ticks that side.
    protected void PawnMaybeLogCounters()
    {
        if (!m_FlightProbeEnabled)
            return;
        float now = GetGame().GetTickTime();
        if (now - m_PawnCountLastLog < 1.0)
            return;
        m_PawnCountLastLog = now;
        int lastId = m_PawnLastObtainId;
        if (GetGame().IsServer())
            lastId = m_PawnLastConsumeId;
        string countLine = "[LFHELI-PAWN] ev=count side=" + PawnSideTag() + " obtained=" + m_PawnObtained.ToString() + " consumed=" + m_PawnConsumed.ToString();
        countLine = countLine + " replayed=" + m_PawnReplayed.ToString() + " lastId=" + lastId.ToString() + " own=" + IsOwner().ToString();
        Print(countLine);
    }

    // Client-side per-frame input priming and spike frame logging. In 1.30
    // CarScript.EOnPostFrame is no longer empty (carscript.c:675): it plays car exhaust
    // smoke, vapour and wheel dust through m_VFXComponent. Those effects are car-shaped
    // and have not been tried on the airframe, so this override deliberately does not
    // call super until they are checked in game.
    override void EOnPostFrame(IEntity other, int extra)
    {
        if (GetGame().IsDedicatedServer())   // client-only (checklist 2.3)
            return;
        Human localPilot = CrewMember(0);
        if (localPilot && localPilot == GetGame().GetPlayer())
            m_Inputs.SampleClientInputs(localPilot);
#ifdef DIAG
        m_Spike.LogClientFrame(this, m_SpikeRunning);
#endif
    }


    // ---- ForceSpike E diagnostic (plan 2026-08-06-forcespike-e, v2 post-R21) ----
    // Answers one question: under NetworkMoveStrategy.PHYSICS (str=2 measured),
    // does the engine integrate dBodyApplyForce on the owner client locally,
    // without the reconciliation reverting it (D1 transform experiment is the
    // negative control)? Armed by tuning ForceSpikeMode=1; triggered by the
    // Recover edge. While armed, the Recover channel is captured and suppressed
    // in the common solve BEFORE any consumer (authority scale, recovery
    // transition, stabilizer arrest): the key is fully hijacked server-side.
    // The server skips the kinematic actuator only inside the force window.
    // Any FLIGHT exit (touchdown, crash, recovery) aborts the window, and both
    // sides abort mid-window on engine-off or empty seat (R21 F1/F2/F3).
    // Force = counter-gravity + eastward pulse: nothing in the normal model
    // pushes along world +X, so the signature is unambiguous in the traces.

    static const float FSPIKE_WIN_S = 1.5;       // force window length (s)
    static const float FSPIKE_POST_S = 1.0;      // post-window trace tail (s)
    static const float FSPIKE_COOLDOWN_S = 8.0;  // min gap between pulses (s)
    static const float FSPIKE_MIN_AGL_M = 8.0;   // server arm gate (m)
    static const float FSPIKE_EAST_ACCEL = 1.5;  // lateral pulse (m/s^2, ~0.15 g)

    protected bool  m_FSpikePrevRecoverSrv;
    protected bool  m_FSpikeEdgeSrv;             // Recover rising edge THIS tick
    protected float m_FSpikeWinT0Srv;            // 0 = idle
    protected float m_FSpikeCooldownUntilSrv;
    protected float m_FSpikePostUntilSrv;
    protected bool  m_FSpikePrevRecoverCli;
    protected float m_FSpikeWinT0Cli;            // 0 = idle
    protected float m_FSpikeCooldownUntilCli;
    protected float m_FSpikePostUntilCli;

    protected bool ForceSpikeArmed()
    {
        return m_Tuning && m_Tuning.ForceSpikeMode == 1;
    }

    // Server, common solve, before the collective ramp/ApplyAuthorityScale:
    // capture the raw Recover edge for this tick, then suppress the channel so
    // no downstream consumer (authority scale :1294, recovery transition,
    // stabilizer arrest) ever sees it while the diagnostic is armed (R21 F5).
    protected void ForceSpikeCaptureRecover()
    {
        if (!ForceSpikeArmed())
        {
            m_FSpikeEdgeSrv = false;
            return;
        }
        bool rawRecover = m_Inputs.m_Recover;
        m_FSpikeEdgeSrv = rawRecover && !m_FSpikePrevRecoverSrv;
        m_FSpikePrevRecoverSrv = rawRecover;
        m_Inputs.m_Recover = false;
    }

    // Abort helpers: clear the window, start cooldown + post tail, trace the
    // reason. No-ops when idle, so SetHeliState can call unconditionally.
    protected void ForceSpikeServerAbort(string reason)
    {
        if (m_FSpikeWinT0Srv <= 0)
            return;
        float now = GetGame().GetTickTime();
        m_FSpikeWinT0Srv = 0;
        m_FSpikeCooldownUntilSrv = now + FSPIKE_COOLDOWN_S;
        m_FSpikePostUntilSrv = now + FSPIKE_POST_S;
        Print("[LFHELI-SPIKE] side=A ph=abort reason=" + reason + " t=" + now.ToString());
    }

    protected void ForceSpikeOwnerAbort(string reason)
    {
        if (m_FSpikeWinT0Cli <= 0)
            return;
        float now = GetGame().GetTickTime();
        m_FSpikeWinT0Cli = 0;
        m_FSpikeCooldownUntilCli = now + FSPIKE_COOLDOWN_S;
        m_FSpikePostUntilCli = now + FSPIKE_POST_S;
        Print("[LFHELI-SPIKE] side=O ph=abort reason=" + reason + " t=" + now.ToString());
    }

    // Force + trace for one window tick. Gated like the Expansion commit:
    // active AND dynamic body only (ExpansionPhysicsState.c:209-218 pattern).
    protected void ForceSpikeApply(string side)
    {
        bool bodyOk = dBodyIsActive(this) && dBodyIsDynamic(this);
        if (!bodyOk)
        {
            ForceSpikeTrace(side, "inert");
            return;
        }
        float mass = dBodyGetMass(this);
        vector force = Vector(mass * FSPIKE_EAST_ACCEL, mass * LFHeliFlightModel.GRAVITY, 0);
        dBodyApplyForce(this, force);   // enphysics.c:146, world space
        ForceSpikeTrace(side, "win");
    }

    protected void ForceSpikeTrace(string side, string phase)
    {
        float now = GetGame().GetTickTime();
        vector p = GetPosition();
        vector v = GetVelocity(this);
        Print("[LFHELI-SPIKE] side=" + side + " ph=" + phase + " t=" + now.ToString() + " p=" + p.ToString() + " v=" + v.ToString());
    }

    // Server hook at the top of the FLIGHT case. Returns true when a window
    // tick was consumed (caller breaks: no Solve, no kinematic actuation).
    // Uses the edge captured by ForceSpikeCaptureRecover this tick. Mid-window
    // engine-off or empty seat aborts and hands the tick back to the FSM the
    // same tick, so the uncrewed/engine-off fail-safes are never delayed.
    protected bool ForceSpikeServerTick()
    {
        if (!ForceSpikeArmed())
            return false;
        float now = GetGame().GetTickTime();
        if (m_FSpikeWinT0Srv <= 0)
        {
            bool armOk = m_FSpikeEdgeSrv && now >= m_FSpikeCooldownUntilSrv && m_Snap.m_AGL > FSPIKE_MIN_AGL_M && EngineIsOn();
            if (!armOk)
            {
                if (m_FSpikePostUntilSrv > 0 && now <= m_FSpikePostUntilSrv)
                    ForceSpikeTrace("A", "post");
                else
                    m_FSpikePostUntilSrv = 0;
                return false;
            }
            m_FSpikeWinT0Srv = now;
            Print("[LFHELI-SPIKE] side=A ph=edge t=" + now.ToString() + " agl=" + m_Snap.m_AGL.ToString());
        }
        if (now - m_FSpikeWinT0Srv <= FSPIKE_WIN_S)
        {
            bool abortNow = !EngineIsOn() || !CrewMember(0);
            if (abortNow)
            {
                ForceSpikeServerAbort("engine-or-seat");
                return false;
            }
            ForceSpikeApply("A");
            return true;
        }
        m_FSpikeCooldownUntilSrv = now + FSPIKE_COOLDOWN_S;
        m_FSpikePostUntilSrv = now + FSPIKE_POST_S;
        m_FSpikeWinT0Srv = 0;
        return false;
    }

    // Owner-client hook (EOnSimulate client branch, after ReadRawLocal). The
    // window arms on the LOCAL Recover edge: the owner-vs-server start offset
    // is the sync delay itself and is part of the measurement. The channel is
    // NOT suppressed here - the synced stream must still carry the edge to the
    // server so its window arms too. Known limitation (R21 F4): the client has
    // no AGL/FSM mirror, so a ground-side pulse arms only the owner; the
    // offline verdict tool flags the asymmetry ("server never applied force").
    // Protocol: only pulse in stabilized flight.
    protected void ForceSpikeOwnerTick()
    {
        if (!ForceSpikeArmed())
            return;
        bool rawRecover = m_Inputs.m_Recover;
        float now = GetGame().GetTickTime();
        bool edge = rawRecover && !m_FSpikePrevRecoverCli;
        m_FSpikePrevRecoverCli = rawRecover;
        if (m_FSpikeWinT0Cli <= 0)
        {
            bool armOk = edge && now >= m_FSpikeCooldownUntilCli && EngineIsOn();
            if (!armOk)
            {
                if (m_FSpikePostUntilCli > 0 && now <= m_FSpikePostUntilCli)
                    ForceSpikeTrace("O", "post");
                else
                    m_FSpikePostUntilCli = 0;
                return;
            }
            m_FSpikeWinT0Cli = now;
            Print("[LFHELI-SPIKE] side=O ph=edge t=" + now.ToString());
        }
        if (now - m_FSpikeWinT0Cli <= FSPIKE_WIN_S)
        {
            bool abortNow = !EngineIsOn() || !CrewMember(0);
            if (abortNow)
            {
                ForceSpikeOwnerAbort("engine-or-seat");
                return;
            }
            ForceSpikeApply("O");
            return;
        }
        m_FSpikeCooldownUntilCli = now + FSPIKE_COOLDOWN_S;
        m_FSpikePostUntilCli = now + FSPIKE_POST_S;
        m_FSpikeWinT0Cli = 0;
    }

    // THE authoritative kinematic actuator seam (plan 3.4): SetOrientation +
    // dBodySetAngularVelocity + SetVelocity. Used by GROUND clamp, transitions,
    // the spike harness, and the kinematic FLIGHT path (force flags off or
    // clamp-abort fail-safe). Force-commit FLIGHT/RECOVERY never calls this on
    // the owner; D3-3 never calls it for flight ticks at all.
    void ApplyActuation(LFHeliTargets targets, float dt)
    {
        vector poseBefore[4];
        vector poseAfter[4];

        GetTransform(poseBefore);                // enentity.c:288
        SetOrientation(targets.m_Orient);        // object.c:317
        GetTransform(poseAfter);
        // Publish rotation as a derivative instead of zeroing it (R21 F-02).
        // With omega pinned to zero the attitude existed only at the instants of
        // SetOrientation, so orientation could not extrapolate between
        // authoritative states while translation could through SetVelocity -
        // the structural asymmetry behind "vertical smooth, rotation stepped".
        // Residual spin is still not free-running: the value below is exactly the
        // spin the commanded pose implies, so it cannot fight the next
        // SetOrientation the way an uncontrolled body spin did (the judder the
        // previous vector.Zero was added to stop). enphysics.c:165.
        dBodySetAngularVelocity(this, AngularVelocityFromPoseDelta(poseBefore, poseAfter, dt));
        SetVelocity(this, targets.m_Velocity);   // enphysics.c:111
    }

    // D3-2 server residual: kinematic X/Z + attitude, preserve the engine-
    // integrated Y so the vertical force is not overwritten by SetVelocity.
    protected void ApplyActuationPreserveVelY(LFHeliTargets targets, float dt)
    {
        vector poseBefore[4];
        vector poseAfter[4];
        vector v;

        GetTransform(poseBefore);
        SetOrientation(targets.m_Orient);
        GetTransform(poseAfter);
        dBodySetAngularVelocity(this, AngularVelocityFromPoseDelta(poseBefore, poseAfter, dt));
        v = targets.m_Velocity;
        v[1] = GetVelocity(this)[1];
        SetVelocity(this, v);
    }

    // FLIR pan knobs as the authority sees them. The client no longer reads the profile
    // JSON (that only worked when both processes shared $profile), so the effective,
    // already-clamped tuning values travel out in the enter-result RPC. Clients never
    // load m_Tuning, hence the constant fallback.
    void LFHeliGetFlirPanLimits(out float yawLimitDeg, out float pitchLimitDeg, out float speedDegS)
    {
        if (m_Tuning)
        {
            yawLimitDeg = m_Tuning.FlirPanYawLimitDeg;
            pitchLimitDeg = m_Tuning.FlirPanPitchLimitDeg;
            speedDegS = m_Tuning.FlirPanSpeedDegS;
            return;
        }

        yawLimitDeg = LFHeliTuningData.FLIR_PAN_YAW_LIMIT_DEG;
        pitchLimitDeg = LFHeliTuningData.FLIR_PAN_PITCH_LIMIT_DEG;
        speedDegS = LFHeliTuningData.FLIR_PAN_SPEED_DEG_S;
    }

#ifdef DIAG
    // Scripted-cell probe: exposes the owner-side state the DIAG pilot needs
    // without widening the visibility of the flight members.
    bool ScriptedPilotProbe(out LFHeliSnapshot snap, out int heliState, out bool forceOn, out bool probesOn)
    {
        snap = m_Snap;
        heliState = m_State;
        forceOn = ForceCommitEnabled();
        probesOn = m_FlightProbeEnabled;
        return m_Snap != null;
    }

    // LF-001 forensic: possession edges with world pose and network id on both
    // sides. Pawn fires OnPossess/OnUnPossess around get-in/get-out (pawn.c:224-232);
    // a client pose that jumps to the spawn transform on unpossess separates the
    // "stale non-owner presentation" hypothesis from a jump inside CrewGetOut.
    protected void LogPossessionEdge(string ev)
    {
        int netLow;
        int netHigh;
        string line;

        if (!m_FlightProbeEnabled)
            return;
        GetNetworkID(netLow, netHigh);
        line = "[LFHELI-OWN] ev=" + ev + " side=" + PawnSideTag() + " t=" + GetGame().GetTickTime().ToString();
        line = line + " own=" + IsOwner().ToString() + " proxy=" + IsProxy().ToString();
        line = line + " pos=" + GetPosition().ToString() + " net=" + netLow.ToString() + ":" + netHigh.ToString();
        line = line + " crew0=" + (CrewMember(0) != null).ToString();
        Print(line);
    }

    protected override event void OnPossess()
    {
        super.OnPossess();
        LogPossessionEdge("possess");
    }

    protected override event void OnUnPossess()
    {
        super.OnUnPossess();
        LogPossessionEdge("unpossess");
    }

    // Engine edge witness (exit3-04/05: the engine died ~1 s after the crew sat down with
    // no script caller visible). Both sides; the script stack names the caller when the
    // stop originates in script (in carscript.c: the fluids tick, a vital part being
    // detached, and the crew going unconscious or dead); a bare stack means native
    // (stall / replication).
    // APIs, named without line numbers because those move with every game version:
    // EngineGetRPM, EngineGetRPMIdle, GetGear and GetFluidFraction (car.c), GetHealth01
    // and IsDamageDestroyed (object.c), FindAttachmentBySlotName (entityai.c),
    // GetBattery (carscript.c), DumpStackString (endebug.c).
    protected void LogEngineEdge(string ev)
    {
        string line;
        string stack;
        float engineHealth;
        EntityAI plugItem;
        EntityAI batteryItem;

        if (!m_FlightProbeEnabled)
            return;
        plugItem = FindAttachmentBySlotName("SparkPlug");
        batteryItem = GetBattery();
        line = "[LFHELI-ENG] ev=" + ev + " side=" + PawnSideTag() + " t=" + GetGame().GetTickTime().ToString();
        line = line + " crew0=" + (CrewMember(0) != null).ToString() + " state=" + m_State.ToString() + " own=" + IsOwner().ToString();
        line = line + " rpm=" + EngineGetRPM().ToString() + " rpmIdle=" + EngineGetRPMIdle().ToString() + " gear=" + GetGear().ToString();
        // GetHealth01 is server-only (client VM exception, exit3-06); -1 marks "not readable here".
        engineHealth = -1.0;
        if (GetGame().IsServer())
            engineHealth = GetHealth01("Engine", "");
        line = line + " fuel=" + GetFluidFraction(CarFluid.FUEL).ToString() + " engH=" + engineHealth.ToString() + " ruined=" + IsDamageDestroyed().ToString();
        line = line + " plug=" + (plugItem != null).ToString() + " battery=" + (batteryItem != null).ToString() + " pos=" + GetPosition().ToString();
        Print(line);
        DumpStackString(stack);
        Print("[LFHELI-ENG] stack ev=" + ev + " side=" + PawnSideTag());
        Print(stack);
    }
#endif

    // True when any force-commit flag is on (VerticalForceMode or AttitudeForceMode).
    // AttitudeForceMode=1 illegally paired with VerticalForceMode=0 still enables
    // the vertical channel (plan: treat attitude as implying vertical) and logs once.
    protected bool ForceCommitEnabled()
    {
        if (!m_Tuning)
            return false;
        if (m_ForceClampAborted)
            return false;
        if (m_Tuning.AttitudeForceMode == 1)
        {
            if (m_Tuning.VerticalForceMode != 1 && !m_IllegalAttComboLogged)
            {
                m_IllegalAttComboLogged = true;
                Print(string.Format("[LFHELI-D33] illegal combo AttitudeForceMode=1 VerticalForceMode=0; implying vertical"));
            }
            return true;
        }
        return m_Tuning.VerticalForceMode == 1;
    }

    protected bool AttitudeForceEnabled()
    {
        if (!m_Tuning)
            return false;
        if (m_ForceClampAborted)
            return false;
        return m_Tuning.AttitudeForceMode == 1;
    }

    // Clamp abort time budget: VertForceClampAbortTicks interpreted at 50 Hz
    // (40 -> 0.8 s). FIX-B4: threshold is time, not tick count.
    protected float ForceClampAbortBudgetS()
    {
        if (!m_Tuning)
            return 0.8;
        return m_Tuning.VertForceClampAbortTicks * 0.02;
    }

    protected void ResetForceClampStreaks()
    {
        m_VertForceClampAccumS = 0;
        m_AttForceClampAccumS = 0;
        m_AlphaForceClampAccumS = 0;
    }

    // FIX-B3: abort is authority-owned, expires after a clear budget of non-clamp
    // flight, and clears when leaving FLIGHT/RECOVERY (SetHeliState).
    protected void TickForceClampAbortExpiry(float dt, bool clampedThisTick)
    {
        if (!GetGame().IsServer())
            return;
        if (!m_ForceClampAborted)
        {
            m_ForceClampAbortClearAccumS = 0;
            return;
        }
        if (clampedThisTick)
        {
            m_ForceClampAbortClearAccumS = 0;
            return;
        }
        m_ForceClampAbortClearAccumS = m_ForceClampAbortClearAccumS + dt;
        if (m_ForceClampAbortClearAccumS >= ForceClampAbortBudgetS() * 2.0)
        {
            m_ForceClampAborted = false;
            m_ForceClampAbortClearAccumS = 0;
            ResetForceClampStreaks();
            Print(string.Format("[LFHELI-D32] clamp_abort cleared side=%1", PawnSideTag()));
        }
    }

    // FIX-B6: owner force arming uses two ground defenses. The rewound state
    // mirror must be FLIGHT/EMERGENCY_RECOVERY, blocking commits in
    // PARKED/SPOOLING/GROUND_READY (startup bounce G13, logs 2026-08-11).
    // OwnerLocalGroundSettled remains the second layer for a stale FLIGHT
    // mirror during the post-touchdown window (G4).
    //
    // G5 invariant (force commit call-site): a client without a seat-0 occupant
    // must not apply owner flight forces. Companion call-sites that only gated
    // forces here left ObtainMove/Replay/ALWAYS_ACTIVE alive after get-out -
    // see OwnerReleaseUncrewedPrediction and OnDriverExit.
    protected bool OwnerForceCommitEligible(out string reason)
    {
        bool hasPilot;
        bool eng;

        reason = "no_tuning";
        if (!m_Tuning)
            return false;
        // A seat-0 occupant is REQUIRED. The engine-only branch used to let the
        // client keep predicting a helicopter it had just stepped out of (engine
        // left running): the local body kept taking flight forces while the
        // authority pinned the airframe on the ground, so the two copies walked
        // apart and the vehicle vanished for that client alone. Measured
        // 2026-08-07: server GROUND_READY, pos frozen, realVy oscillating 2-3 m/s,
        // client still side=O own=true with the move counter climbing.
        hasPilot = CrewMember(0) != null;
        if (!hasPilot)
        {
            reason = "no_pilot";
            return false;
        }
        reason = "force_disabled";
        if (!ForceCommitEnabled())
            return false;
        if (IsForceSpikeWindowCli())
        {
            reason = "spike_window";
            return false;
        }
        // Engine state still gates: a rotor-off airframe is authority business.
        eng = EngineIsOn() || m_EngineOnAuthority;
        if (!eng)
        {
            reason = "engine_off";
            return false;
        }
        if (!IsFlightActiveState())
        {
            reason = "state";
            return false;
        }
        reason = "eligible";
        return true;
    }

    protected void EmitB3Eligibility(bool eligible, string reason)
    {
#ifdef DIAG
        if (!m_FlightProbeEnabled)
            return;
        int eligibleValue = 0;
        if (eligible)
            eligibleValue = 1;
        m_B3EligibilitySeq = m_B3EligibilitySeq + 1;
        string line = "[LFHELI-B3ELIG] v=1 seq=" + m_B3EligibilitySeq.ToString() + " side=O eligible=" + eligibleValue.ToString();
        line = line + " reason=" + reason + " state=" + m_State.ToString() + " t=" + ProbeFloatText(GetGame().GetTickTime());
        line = line + " natEng=" + EngineIsOn().ToString() + " authEng=" + m_EngineOnAuthority.ToString() + " rpm=" + EngineGetRPM().ToString() + " gear=" + GetGear().ToString();
        Print(line);
#endif
    }

    // G5: seat-0 empty on the owner. Drop ALWAYS_ACTIVE left by the force path
    // (ActiveState.ALWAYS_ACTIVE never sleeps - enphysics activestate.c:16) and
    // zero residual velocity when the local body is already on the ground so
    // gravity cannot walk it under the map after get-out.
    protected void OwnerReleaseUncrewedPrediction(float dt)
    {
        if (m_Sync)
            m_Sync.Reset();
        if (!ForceCommitEnabled())
            return;
        dBodyActive(this, ActiveState.ACTIVE);
        if (!m_Snap || !m_Tuning)
            return;
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax)
            return;
        // Snapshot was sampled in EOnSimulate before this owner step.
        if (!OwnerLocalGroundSettled() && m_Snap.m_AGL > m_Tuning.LiftoffAglM)
            return;
        SetVelocity(this, "0 0 0");
        dBodySetAngularVelocity(this, vector.Zero);
    }

    // Local ground settle: low AGL, soft vertical rate, recent contact witness.
    // Prevents post-touchdown owner forces while m_State is still FLIGHT.
    protected bool OwnerLocalGroundSettled()
    {
        float now;
        bool contactFresh;
        bool lowAgl;
        bool softVy;

        if (!m_Tuning || !m_Snap)
            return false;
        now = GetGame().GetTickTime();
        contactFresh = (now - m_LastContactTime) <= 1.0;
        lowAgl = m_Snap.m_AGL <= m_Tuning.LiftoffAglM;
        softVy = Math.AbsFloat(m_Snap.m_Velocity[1]) <= m_Tuning.TouchdownVyMaxMps;
        if (lowAgl && softVy && contactFresh)
            return true;
        if (lowAgl && softVy && m_Snap.m_AGL <= m_Tuning.TouchdownAglM)
            return true;
        return false;
    }

    // F-C GNDOWN: transition-only ground gate trace plus one-second counters.
    protected void OwnerProbeGroundSettled(bool settled)
    {
        if (!m_FlightProbeEnabled)
            return;
        float now;
        float contactAge;
        int settledValue;
        int runNowValue;
        string countLine;
        string edgeLine;

        now = GetGame().GetTickTime();
        if (now - m_GndownCountLastLog >= 1.0)
        {
            runNowValue = 0;
            if (m_GndownRunNowIs)
                runNowValue = 1;
            countLine = "[LFHELI-GNDOWN] cnt settledTicks=" + m_GndownSettledTicks.ToString() + " forceTicks=" + m_GndownForceTicks.ToString() + " edgeDrops=" + m_GndownEdgeDrops.ToString();
            countLine = countLine + " runTrueMaxS=" + m_GndownRunTrueMaxS.ToString() + " runFalseMaxS=" + m_GndownRunFalseMaxS.ToString() + " runNowS=" + m_GndownRunNowS.ToString() + " runNowIs=" + runNowValue.ToString();
            Print(countLine);
            m_GndownSettledTicks = 0;
            m_GndownForceTicks = 0;
            m_GndownEdgeDrops = 0;
            m_GndownEdgeLinesThisWindow = 0;
            m_GndownRunTrueMaxS = 0;
            m_GndownRunFalseMaxS = 0;
            m_GndownCountLastLog = now;
        }

        if (!m_GndownSettledSampled)
        {
            m_GndownSettledSampled = true;
            m_GndownSettledLast = settled;
            return;
        }
        if (settled == m_GndownSettledLast)
            return;

        m_GndownSettledLast = settled;
        if (m_GndownEdgeLinesThisWindow >= 20)
        {
            m_GndownEdgeDrops = m_GndownEdgeDrops + 1;
            return;
        }

        settledValue = 0;
        if (settled)
            settledValue = 1;
        contactAge = now - m_LastContactTime;
        edgeLine = "[LFHELI-GNDOWN] edge settled=" + settledValue.ToString() + " state=" + m_State.ToString() + " agl=" + m_Snap.m_AGL.ToString();
        edgeLine = edgeLine + " vy=" + m_Snap.m_Velocity[1].ToString() + " contactAge=" + contactAge.ToString() + " levelF=" + m_CollectiveLevelF.ToString();
        Print(edgeLine);
        m_GndownEdgeLinesThisWindow = m_GndownEdgeLinesThisWindow + 1;
    }

    protected bool IsForceSpikeWindowSrv()
    {
        return m_FSpikeWinT0Srv > 0;
    }

    protected bool IsForceSpikeWindowCli()
    {
        return m_FSpikeWinT0Cli > 0;
    }

    // Counter-gravity for the kinematic path only. With force flags on the
    // engine supplies g on the dynamic body; applying +g here would double-count.
    // forceApply: when true, always add (kinematic fail-safe after abort).
    protected void ApplyCounterGravityToTargets()
    {
        ApplyCounterGravityToTargetsEx(false);
    }

    protected void ApplyCounterGravityToTargetsEx(bool forceApply)
    {
        vector cgVel;

        if (!forceApply && ForceCommitEnabled())
            return;
        cgVel = m_Targets.m_Velocity;
        cgVel[1] = cgVel[1] + LFHeliFlightModel.GRAVITY * m_Snap.m_Dt;
        m_Targets.m_Velocity = cgVel;
    }

    // Transition hold: under AttitudeForceMode skip pose/omega write (FIX-M3)
    // and still compensate one tick of engine g (FIX-m3).
    protected void ApplyTransitionHold()
    {
        vector v;

        m_Targets.m_Orient = m_Snap.m_Orient;
        if (AttitudeForceEnabled())
        {
            v = m_Snap.m_Velocity;
            v[1] = v[1] + LFHeliFlightModel.GRAVITY * m_Snap.m_Dt;
            SetVelocity(this, v);
            return;
        }
        m_Targets.m_Velocity = m_Snap.m_Velocity;
        ApplyCounterGravityToTargets();
        ApplyActuation(m_Targets, m_Snap.m_Dt);
    }

    // Single state sample of a step, both sides. With LFHeliOwnerSync it is the pose of the
    // rigid body, the only one that is current on the owner.
    protected void FillSnapshot(float dt)
    {
        if (m_Sync && m_Sync.ReadPose(this, m_Snap, dt))
            return;
        m_Snap.Fill(this, dt);
    }

    // Owner, start of a live step: the stick that this step flies. ObtainMove sends the same
    // sample, so the authority and every replay fly it in the same step.
    protected void SampleStepStick()
    {
        if (!m_Sync.PartOn(LFHeliOwnerSync.PART_STICK))
            return;
        m_Inputs.ReadRawLocal(CrewMember(0));
#ifdef DIAG
        LFHeliScriptedPilot.OverrideRaw(this, m_Inputs);
#endif
        m_Sync.m_StickSampled = true;
    }

    // Owner: a correction may be hidden only in free flight under the force path. Close to the
    // ground and right after a contact the native correction stays.
    protected bool OwnerSoftAllowed()
    {
        string reason;

        if (!m_Snap || !OwnerForceCommitEligible(reason))
            return false;
        if (!AttitudeForceEnabled() || m_Snap.m_AGL < LFHeliOwnerSync.SOFT_MIN_AGL_M)
            return false;
        return GetGame().GetTickTime() - m_LastContactTime > LFHeliOwnerSync.SOFT_CONTACT_QUIET_S;
    }

    // Owner-side force simulation (EOnSimulate only). Inputs from ObtainMove /
    // ReplayMove only (FIX-B1). Eligibility requires the rewound flight-state
    // mirror; the local settle gate remains the touchdown defense (FIX-B6).
    protected void OwnerForceSimulate(float dt)
    {
        bool pitchActive;
        bool rollActive;
        bool yawActive;
        bool autoPark;
        bool stabOk;
        bool levelled;
        bool recoveryLike;
        bool engAuth;
        bool groundSettled;
        bool takeoffWindow;
        bool mirrorFresh;
        vector recoverOmegaDegS;

        if (!m_Tuning || !m_Inputs || !m_Snap || !m_Targets)
            return;
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax)
            return;
        if (IsForceSpikeWindowCli())
            return;

        m_Inputs.RestoreRawForSolve();
        m_Inputs.FilterCommandAxes(m_Tuning, dt);
        // The authority moves the lever on every step it simulates. With the trait the owner
        // moves it too, from the same Move: a correction restores the level that belongs to
        // its own Move and each replayed one adds its step. Without the trait the owner flies
        // on the level of the last correction, one round trip old, and every lever movement
        // is answered by more corrections. Same limits as the Scrap: only after a confirmed
        // lift-off, clear of the ground, with the engine on and outside recovery, where the
        // authority parks the lever.
        if (m_PredictCollective && m_State == LFHeliState.FLIGHT && m_FlightAirborne && m_Snap.m_AGL > 1.0 && !m_Inputs.m_RecoverRaw && (EngineIsOn() || m_EngineOnAuthority))
            StepCollectiveLevel(m_Inputs.m_CollectiveRaw, dt);
        // Snapshot was sampled in EOnSimulate so solve and bilateral telemetry share this tick.
        groundSettled = OwnerLocalGroundSettled();
        OwnerProbeGroundSettled(groundSettled);
        if (!m_GndownRunSampled)
        {
            m_GndownRunSampled = true;
            m_GndownRunNowIs = groundSettled;
            m_GndownRunNowS = dt;
        }
        else if (groundSettled == m_GndownRunNowIs)
        {
            m_GndownRunNowS = m_GndownRunNowS + dt;
        }
        else
        {
            if (m_GndownRunNowIs)
            {
                if (m_GndownRunNowS > m_GndownRunTrueMaxS)
                    m_GndownRunTrueMaxS = m_GndownRunNowS;
            }
            else
            {
                if (m_GndownRunNowS > m_GndownRunFalseMaxS)
                    m_GndownRunFalseMaxS = m_GndownRunNowS;
            }
            m_GndownRunNowIs = groundSettled;
            m_GndownRunNowS = dt;
        }
        // Takeoff window: a fresh mirror says the authority is in FLIGHT and has not yet
        // confirmed airborne (m_FlightAirborne, set above LiftoffAglM). The settle veto is a
        // touchdown defense; holding it here keeps the owner on the ground while the authority
        // is already lifting (measured 0.20-0.53 s, 14/14 fast-frame cells). Recover and a
        // stale mirror keep the veto.
        mirrorFresh = (GetGame().GetTickTime() - m_MirrorRestoreTime) <= OWNER_MIRROR_FRESH_S;
        takeoffWindow = (m_State == LFHeliState.FLIGHT && !m_FlightAirborne && !m_Inputs.m_Recover && mirrorFresh);
        if (groundSettled && !takeoffWindow)
        {
            m_GndownSettledTicks = m_GndownSettledTicks + 1;
            return;
        }

        if (!CrewMember(0))
        {
            m_Inputs.Reset();
        }
        engAuth = EngineIsOn() || m_EngineOnAuthority;
        recoveryLike = m_Inputs.m_Recover || !engAuth || !CrewMember(0) || m_State == LFHeliState.EMERGENCY_RECOVERY;
        // OwnerState rehydrates the authority-owned level on every correction.
        m_Inputs.m_Collective = (m_CollectiveLevelF - COLLECTIVE_LEVEL_NEUTRAL) / 10.0;
        m_Inputs.ApplyAuthorityScale(m_Snap, m_Tuning);
        pitchActive = m_Inputs.m_CyclicPitchRaw != 0.0;
        rollActive = m_Inputs.m_CyclicRollRaw != 0.0;
        yawActive = m_Inputs.m_YawRaw != 0.0;

        // FIX-B5: ALWAYS_ACTIVE under force so the body cannot sleep mid-hover.
        dBodyActive(this, ActiveState.ALWAYS_ACTIVE);

        if (OwnerPredictHover(engAuth, pitchActive, rollActive))
            return;

        if (recoveryLike)
        {
            autoPark = !CrewMember(0) || !engAuth;
            levelled = IsRecoveryLevelled();
            m_Inputs.m_Recover = true;
            m_Inputs.m_StabGainPitch = 1.0;
            m_Inputs.m_StabGainRoll = 1.0;
            if (!LFHeliFlightModel.Solve(m_Snap, m_Inputs, pitchActive, rollActive, yawActive, m_Tuning, dt, m_Targets))
                return;
            MaybeLogAHV2(dt, pitchActive, rollActive);
            recoverOmegaDegS = ReadAttitudeOmegaDegS();
            stabOk = LFHeliStabilizer.Apply(m_Snap, m_Inputs, m_Tuning, dt, m_Targets, !autoPark || !levelled, recoverOmegaDegS);
            if (!stabOk)
                return;
            m_ForceSolvesSinceLog = m_ForceSolvesSinceLog + 1;
            m_GndownForceTicks = m_GndownForceTicks + 1;
            CommitFlightPhysics(true, dt, autoPark);
            MaybeLogForceSolveRate(dt);
            return;
        }

        if (!LFHeliFlightModel.Solve(m_Snap, m_Inputs, pitchActive, rollActive, yawActive, m_Tuning, dt, m_Targets))
            return;
        MaybeLogAHV2(dt, pitchActive, rollActive);
        if (!LFHeliStabilizer.Apply(m_Snap, m_Inputs, m_Tuning, dt, m_Targets, true, vector.Zero))
            return;
        if (!m_FlightAirborne && m_Snap.m_AGL <= m_Tuning.LiftoffAglM)
            LevelBeforeLiftoff(dt);
        m_ForceSolvesSinceLog = m_ForceSolvesSinceLog + 1;
        m_GndownForceTicks = m_GndownForceTicks + 1;
        CommitFlightPhysics(true, dt, false);
        MaybeLogForceSolveRate(dt);
    }

    // Both peers, until lift-off: the target is a level hull. The torque controller divides
    // the angle by dt, so a hard zero asks for the whole tilt of a slope in one physics step;
    // with it the skids let go of the slope at a damped rate instead.
    protected void LevelBeforeLiftoff(float dt)
    {
        float remain = 0.0;

        if (m_Tuning.AttitudeForceMode == 1)
            remain = 1.0 - Math.Clamp(0.25 * m_Tuning.AttitudeDGainPerS * dt, 0.0, 1.0);
        m_Targets.m_Orient = Vector(m_Targets.m_Orient[0], m_Snap.m_Orient[1] * remain, m_Snap.m_Orient[2] * remain);
    }

    // Owner: the button starts the auto-hover and the stick ends it on the step that carries
    // them, as the authority does with the same Move. Left to the next correction, the first
    // answer of the helicopter came late and with a jump. A correction restores the state that
    // belongs to its own Move, and the replayed ones come through here again. True on a step
    // of transition, which only carries the motion on (see ApplyTransitionHold).
    protected bool OwnerPredictHover(bool engineOn, bool pitchActive, bool rollActive)
    {
        if (!engineOn || !CrewMember(0) || !AttitudeForceEnabled())
            return false;
        if (m_State == LFHeliState.FLIGHT && m_Inputs.m_Recover)
        {
            m_State = LFHeliState.EMERGENCY_RECOVERY;
            m_CollectiveLevel = COLLECTIVE_LEVEL_NEUTRAL;
            m_CollectiveLevelF = COLLECTIVE_LEVEL_NEUTRAL;
        }
        else if (m_State == LFHeliState.EMERGENCY_RECOVERY && HoverHandsOver(IsRecoveryLevelled(), pitchActive, rollActive, Math.AbsFloat(m_Inputs.m_CollectiveRaw) > 0.5))
        {
            m_State = LFHeliState.FLIGHT;
        }
        else
        {
            return false;
        }
        // The engine takes one step of gravity off afterwards.
        dBodyApplyForce(this, Vector(0, dBodyGetMass(this) * LFHeliFlightModel.GRAVITY, 0));
        return true;
    }

    protected void MaybeLogForceSolveRate(float dt)
    {
        if (!m_FlightProbeEnabled)
            return;
        m_ForceSolveLogAccum = m_ForceSolveLogAccum + dt;
        if (m_ForceSolveLogAccum < 1.0)
            return;
        m_ForceSolveLogAccum = m_ForceSolveLogAccum - 1.0;
        Print(string.Format("[LFHELI-D32] solves=%1 moves=%2 side=%3", m_ForceSolvesSinceLog, m_ForceMovesSinceLog, PawnSideTag()));
        m_ForceSolvesSinceLog = 0;
        m_ForceMovesSinceLog = 0;
    }

    // Physical commit for FLIGHT/RECOVERY under force flags. ownerSide=true:
    // never writes pose/velocity (B2). A false return means CommitFlightPhysics
    // applied no force, torque, or cinematic residual. This contract excludes
    // body wake-up already performed by the caller and script-state mutations
    // (streaks, latch, telemetry). Spike windows return true deliberately. FIX-B5.
    protected bool CommitFlightPhysics(bool ownerSide, float dt, bool autoPark)
    {
        float mass;
        float tauH;
        float tauV;
        float recoverTau;
        float sinkTarget;
        float ay;
        float ax;
        float az;
        float accelMag;
        float maxAccel;
        float alphaMax;
        float kd;
        float abortBudgetS;
        float netAy;
        float errLen;
        float omegaLen;
        vector force;
        vector vel;
        vector up;
        vector omegaCmd;
        vector omega;
        vector alpha;
        vector torque;
        vector Ilocal;
        vector alphaLocal;
        vector torqueLocal;
        vector poseBefore[4];
        vector poseAfter[4];
        vector targetMat[3];
        vector transform[4];
        bool attitude;
        bool clamped;
        bool alphaClamped;
        bool bodyOk;
        float tiltDeg;
        float brakeRate;

        if (!ForceCommitEnabled())
        {
            ResetForceClampStreaks();
            return false;
        }
        // Spike windows consume the tick — no kinematic double-actuate (M6).
        if (ownerSide && IsForceSpikeWindowCli())
        {
            ResetForceClampStreaks();
            return true;
        }
        if (!ownerSide && IsForceSpikeWindowSrv())
        {
            ResetForceClampStreaks();
            return true;
        }

        bodyOk = dBodyIsActive(this) && dBodyIsDynamic(this);
        if (!bodyOk)
        {
            // FIX-B5: allow kinematic fallback to wake/hold the body.
            ResetForceClampStreaks();
            return false;
        }

        mass = dBodyGetMass(this);
        if (mass <= 0)
        {
            ResetForceClampStreaks();
            return false;
        }

        LFHeliFlightModel.RefreshUpAxis(m_Targets);
        up = m_Targets.m_Up;
        vel = GetVelocity(this);
        if (!IsFiniteScalar(vel[0]) || !IsFiniteScalar(vel[1]) || !IsFiniteScalar(vel[2]))
        {
            ResetForceClampStreaks();
            return false;
        }
        tauH = LFHeliFlightModel.HorizontalDragTau(vel, m_Snap.m_CruiseDrag, m_Tuning.DragTauHorizS);
        tauV = m_Tuning.DragTauVertS;
        if (tauH < LFHeliFlightModel.MIN_DENOM)
            tauH = LFHeliFlightModel.MIN_DENOM;
        if (tauV < LFHeliFlightModel.MIN_DENOM)
            tauV = LFHeliFlightModel.MIN_DENOM;

        attitude = AttitudeForceEnabled();
        maxAccel = m_Tuning.VertForceMaxAccel;
        clamped = false;
        alphaClamped = false;
        abortBudgetS = ForceClampAbortBudgetS();

        if (attitude)
        {
            ax = m_Targets.m_LiftMagnitude * up[0] - vel[0] / tauH;
            ay = m_Targets.m_LiftMagnitude * up[1] - vel[1] / tauV;
            az = m_Targets.m_LiftMagnitude * up[2] - vel[2] / tauH;
        }
        else
        {
            ax = 0;
            ay = m_Targets.m_LiftMagnitude * up[1] - vel[1] / tauV;
            az = 0;
        }

        // Auto-hover: with a pilot and the engine on, recovery also takes the speed off and
        // makes up what the lift is short of the weight, or the height would creep down.
        if (m_Inputs.m_Recover && !autoPark)
        {
            tiltDeg = LFHeliFlightModel.TiltDeg(m_Snap.m_Orient);
            ay = ay + (LFHeliFlightModel.GRAVITY - m_Targets.m_LiftMagnitude * up[1]) * LFHeliFlightModel.HoverShare(tiltDeg);
            brakeRate = LFHeliFlightModel.HoverBrakeRate(Math.AbsFloat(vel[1]), tiltDeg, tauV, m_Tuning.RecoverVelTauS);
            ay = ay - vel[1] * brakeRate;
            if (attitude)
            {
                brakeRate = LFHeliFlightModel.HoverBrakeRate(Math.Sqrt(vel[0] * vel[0] + vel[2] * vel[2]), tiltDeg, tauH, m_Tuning.RecoverVelTauS);
                ax = ax - vel[0] * brakeRate;
                az = az - vel[2] * brakeRate;
            }
        }

        // autoPark: chase -RecoverParkDescentMps (RecoverParkDescentMps + RecoverVelTauS).
        if (autoPark)
        {
            sinkTarget = -m_Tuning.RecoverParkDescentMps;
            recoverTau = m_Tuning.RecoverVelTauS;
            if (recoverTau < LFHeliFlightModel.MIN_DENOM)
                recoverTau = LFHeliFlightModel.MIN_DENOM;
            ay = LFHeliFlightModel.GRAVITY + (sinkTarget - vel[1]) / recoverTau;
        }

        if (attitude)
        {
            // FIX-M1: autoPark clamp uses NET accel (exclude included GRAVITY).
            if (autoPark)
            {
                netAy = ay - LFHeliFlightModel.GRAVITY;
                accelMag = Math.Sqrt(ax * ax + netAy * netAy + az * az);
            }
            else
            {
                accelMag = Math.Sqrt(ax * ax + ay * ay + az * az);
            }
            if (accelMag > maxAccel && accelMag > LFHeliFlightModel.MIN_DENOM)
            {
                if (autoPark)
                {
                    // Scale only the net part of ay so g offset stays.
                    netAy = (ay - LFHeliFlightModel.GRAVITY) * (maxAccel / accelMag);
                    ax = ax * (maxAccel / accelMag);
                    az = az * (maxAccel / accelMag);
                    ay = LFHeliFlightModel.GRAVITY + netAy;
                }
                else
                {
                    ax = ax * (maxAccel / accelMag);
                    ay = ay * (maxAccel / accelMag);
                    az = az * (maxAccel / accelMag);
                    clamped = true;
                }
            }
            force = Vector(mass * ax, mass * ay, mass * az);
        }
        else
        {
            if (autoPark)
            {
                // FIX-M1: compare |ay - g|; do not feed abort streak (exempt).
                netAy = ay - LFHeliFlightModel.GRAVITY;
                if (netAy > maxAccel)
                    ay = LFHeliFlightModel.GRAVITY + maxAccel;
                else if (netAy < -maxAccel)
                    ay = LFHeliFlightModel.GRAVITY - maxAccel;
            }
            else if (ay > maxAccel)
            {
                ay = maxAccel;
                clamped = true;
            }
            else if (ay < -maxAccel)
            {
                ay = -maxAccel;
                clamped = true;
            }
            force = Vector(0, mass * ay, 0);
        }

        // FIX-B4: time accumulators; early-outs reset (above). autoPark exempt (M1).
        // Both sides may retain local counters for telemetry, but only the authority
        // can latch the abort flag below; the owner obeys the transported bool.
        if (!autoPark)
        {
            if (clamped)
            {
                if (attitude)
                    m_AttForceClampAccumS = m_AttForceClampAccumS + dt;
                else
                    m_VertForceClampAccumS = m_VertForceClampAccumS + dt;
            }
            else
            {
                if (attitude)
                    m_AttForceClampAccumS = 0;
                else
                    m_VertForceClampAccumS = 0;
            }
        }

        if (GetGame().IsServer() && !autoPark && !attitude && m_VertForceClampAccumS >= abortBudgetS)
        {
            m_ForceClampAborted = true;
            m_ForceClampAbortClearAccumS = 0;
            Print(string.Format("[LFHELI-D32] side=%1 clamp_abort accumS=%2 budgetS=%3 applied=0", PawnSideTag(), m_VertForceClampAccumS, abortBudgetS));
            TickForceClampAbortExpiry(dt, true);
            return false;
        }
        if (GetGame().IsServer() && !autoPark && attitude && m_AttForceClampAccumS >= abortBudgetS)
        {
            m_ForceClampAborted = true;
            m_ForceClampAbortClearAccumS = 0;
            Print(string.Format("[LFHELI-D33] side=%1 clamp_abort accumS=%2 budgetS=%3 applied=0", PawnSideTag(), m_AttForceClampAccumS, abortBudgetS));
            TickForceClampAbortExpiry(dt, true);
            return false;
        }

        // FIX-B7: reject non-finite force before apply.
        if (!IsFiniteScalar(force[0]) || !IsFiniteScalar(force[1]) || !IsFiniteScalar(force[2]))
        {
            ResetForceClampStreaks();
            return false;
        }

        if (attitude)
        {
            // FIX-B1 RATE LOOP: targets.m_Orient is snap + dAngle this tick, so
            // pose-delta/dt is the commanded angular rate omega_cmd (rad/s), not
            // an accumulating attitude error. alpha = Kd * (omega_cmd - omega).
            // AttitudePGainPerS2 is unused here (kept for JSON/RPC compat).
            // Sign: positive rate error produces positive alpha -> torque along
            // the same world axis as the commanded spin (correction toward cmd).
            if (m_Sync && m_Sync.m_HavePose)
            {
                poseBefore[0] = m_Sync.m_Pose[0];
                poseBefore[1] = m_Sync.m_Pose[1];
                poseBefore[2] = m_Sync.m_Pose[2];
            }
            else
            {
                GetTransform(poseBefore);
            }
            Math3D.YawPitchRollMatrix(m_Targets.m_Orient, targetMat);
            poseAfter[0] = targetMat[0];
            poseAfter[1] = targetMat[1];
            poseAfter[2] = targetMat[2];
            omegaCmd = AngularVelocityFromPoseDelta(poseBefore, poseAfter, dt);
            omega = dBodyGetAngularVelocity(this);
            if (!IsFiniteScalar(omega[0]) || !IsFiniteScalar(omega[1]) || !IsFiniteScalar(omega[2]))
            {
                ResetForceClampStreaks();
                return false;
            }
            kd = m_Tuning.AttitudeDGainPerS;
            // Existing rate damping is alpha = Kd*(omegaCmd - omega). With no
            // stick input and AutoHover inside deadband, omegaCmd is zero on
            // that axis, so the existing term damps omega toward zero.
            // AttitudeRateDampK stays at default 0; do not duplicate the term.
            alpha = Vector(kd * (omegaCmd[0] - omega[0]), kd * (omegaCmd[1] - omega[1]), kd * (omegaCmd[2] - omega[2]));
            alphaMax = m_Tuning.AttitudeAlphaMaxRadS2;
            accelMag = Math.Sqrt(alpha[0] * alpha[0] + alpha[1] * alpha[1] + alpha[2] * alpha[2]);
            if (accelMag > alphaMax && accelMag > LFHeliFlightModel.MIN_DENOM)
            {
                alpha = alpha * (alphaMax / accelMag);
                alphaClamped = true;
            }

            // FIX-M7: alpha saturation has its own time streak.
            if (alphaClamped)
                m_AlphaForceClampAccumS = m_AlphaForceClampAccumS + dt;
            else
                m_AlphaForceClampAccumS = 0;
            if (GetGame().IsServer() && m_AlphaForceClampAccumS >= abortBudgetS)
            {
                m_ForceClampAborted = true;
                m_ForceClampAbortClearAccumS = 0;
                Print(string.Format("[LFHELI-D33] side=%1 alpha_clamp_abort accumS=%2 applied=0", PawnSideTag(), m_AlphaForceClampAccumS));
                TickForceClampAbortExpiry(dt, true);
                return false;
            }

            Ilocal = dBodyGetLocalInertia(this);   // enphysics.c:129
            if (m_Sync && m_Sync.m_HavePose)
            {
                transform[0] = m_Sync.m_Body[0];
                transform[1] = m_Sync.m_Body[1];
                transform[2] = m_Sync.m_Body[2];
            }
            else
            {
                GetTransform(transform);
            }
            alphaLocal = alpha.InvMultiply3(transform);
            torqueLocal = Vector(Ilocal[0] * alphaLocal[0], Ilocal[1] * alphaLocal[1], Ilocal[2] * alphaLocal[2]);
            torque = torqueLocal.Multiply3(transform);
            if (!IsFiniteScalar(torque[0]) || !IsFiniteScalar(torque[1]) || !IsFiniteScalar(torque[2]))
            {
                ResetForceClampStreaks();
                return false;
            }
            errLen = Math.Sqrt(omegaCmd[0] * omegaCmd[0] + omegaCmd[1] * omegaCmd[1] + omegaCmd[2] * omegaCmd[2]);
            omegaLen = Math.Sqrt(omega[0] * omega[0] + omega[1] * omega[1] + omega[2] * omega[2]);
            m_ForceCommitLastErrDeg = errLen * Math.RAD2DEG;
            m_ForceCommitLastOmegaDegS = omegaLen * Math.RAD2DEG;
        }

        dBodyApplyForce(this, force);   // enphysics.c:146
        if (attitude)
        {
            dBodyApplyTorque(this, torque);   // enphysics.c:153
        }
        else if (!ownerSide)
        {
            ApplyActuationPreserveVelY(m_Targets, dt);
        }
        if (m_Sync)
        {
            m_Sync.m_Accel = Vector(force[0] / mass, force[1] / mass - LFHeliFlightModel.GRAVITY, force[2] / mass);
            if (attitude)
                m_Sync.m_Alpha = alpha;
        }

        m_ForceCommitLastAy = ay;
        TickForceClampAbortExpiry(dt, clamped || alphaClamped);
        MaybeLogForceCommit(ownerSide, attitude, dt);
        return true;
    }

    protected bool IsFiniteScalar(float value)
    {
        return value == value && value < float.MAX && value > float.LOWEST;
    }

    // 1 Hz D32/D33 force-commit telemetry + one-shot enter logs. Preallocated accum only.
    protected void MaybeLogForceCommit(bool ownerSide, bool attitude, float dt)
    {
        if (!m_FlightProbeEnabled)
            return;
        string side;
        float vy;

        if (attitude)
        {
            if (!m_D33ModeEntered)
            {
                m_D33ModeEntered = true;
                // state= added 2026-08-13: B3 asks whether force is committed before FLIGHT.
                // Without it the gate has to infer the state from the nearest preceding AUTH
                // line, which is an inference; carrying the state on the event itself makes it
                // a measurement. The AUTH pairing stays as the fallback for older logs.
                Print(string.Format("[LFHELI-D33] enter side=%1 state=%2", PawnSideTag(), m_State.ToString()));
            }
        }
        else if (!m_D32ModeEntered)
        {
            m_D32ModeEntered = true;
            Print(string.Format("[LFHELI-D32] enter side=%1", PawnSideTag()));
        }

        m_ForceCommitLogAccum = m_ForceCommitLogAccum + dt;
        if (m_ForceCommitLogAccum < 1.0)
            return;
        m_ForceCommitLogAccum = m_ForceCommitLogAccum - 1.0;
        side = PawnSideTag();
        vy = GetVelocity(this)[1];

        if (attitude)
        {
            // D33 keeps the force attitude and command observables.
            Print(string.Format("[LFHELI-D33] side=%1 aY_cmd=%2 vy=%3 rateDegS=%4 omegaDegS=%5 pitch=%6 roll=%7 cmdP=%8 cmdR=%9", side, m_ForceCommitLastAy, vy, m_ForceCommitLastErrDeg, m_ForceCommitLastOmegaDegS, GetOrientation()[1], GetOrientation()[2], m_Targets.m_Orient[1], m_Targets.m_Orient[2]));
        }
        else
            Print(string.Format("[LFHELI-D32] side=%1 aY_cmd=%2 vy=%3", side, m_ForceCommitLastAy, vy));

    }

    // Preserve the existing collective witness at 1 Hz. AH v2 has an independent
    // accumulator and is emitted only immediately after a successful Solve.
    protected void MaybeLogCollectiveTelemetry(float dt)
    {
        if (!m_FlightProbeEnabled)
            return;
        if (!m_Tuning || !m_Inputs || !m_Snap || !m_Targets)
            return;
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax)
            return;
        m_FeelTelemetryAccum = m_FeelTelemetryAccum + dt;
        if (m_FeelTelemetryAccum < 1.0)
            return;
        m_FeelTelemetryAccum = m_FeelTelemetryAccum - 1.0;
        Print(string.Format("[LFHELI-COLL] side=%1 level=%2 levelF=%3 raw=%4", PawnSideTag(), m_CollectiveLevel, m_CollectiveLevelF, m_Inputs.m_CollectiveRaw));
    }

    protected void MaybeLogAHV2(float dt, bool pitchActive, bool rollActive)
    {
        string side;
        string line;
        vector orientationBasis[3];
        vector fwdFlat;
        vector rightFlat;
        float fwdLen;
        float rightLen;
        float vfwd;
        float vright;
        float tgtP;
        float tgtR;
        int axisPValue;
        int pitchActiveValue;
        int rollActiveValue;

        if (!m_FlightProbeEnabled)
            return;
        if (!m_Tuning || !m_Inputs || !m_Snap || !m_Targets)
            return;
        if (dt != dt || dt < DT_MIN || dt > m_Tuning.DtMax)
            return;
        m_AHProbeAccum = m_AHProbeAccum + dt;
        if (m_AHProbeAccum < AH_PROBE_INTERVAL_S)
            return;
        m_AHProbeAccum = m_AHProbeAccum - AH_PROBE_INTERVAL_S;

        Math3D.YawPitchRollMatrix(m_Snap.m_Orient, orientationBasis);
        fwdFlat = Vector(orientationBasis[2][0], 0, orientationBasis[2][2]);
        rightFlat = Vector(orientationBasis[0][0], 0, orientationBasis[0][2]);
        fwdLen = Math.Sqrt(fwdFlat[0] * fwdFlat[0] + fwdFlat[2] * fwdFlat[2]);
        rightLen = Math.Sqrt(rightFlat[0] * rightFlat[0] + rightFlat[2] * rightFlat[2]);
        vfwd = 0;
        vright = 0;
        if (fwdLen >= 0.001)
        {
            fwdFlat = fwdFlat * (1.0 / fwdLen);
            vfwd = m_Snap.m_Velocity[0] * fwdFlat[0] + m_Snap.m_Velocity[2] * fwdFlat[2];
        }
        if (rightLen >= 0.001)
        {
            rightFlat = rightFlat * (1.0 / rightLen);
            vright = m_Snap.m_Velocity[0] * rightFlat[0] + m_Snap.m_Velocity[2] * rightFlat[2];
        }

        tgtP = 0;
        tgtR = 0;
        if (m_Tuning.AutoHoverMode >= 1)
        {
            if (!pitchActive && m_Tuning.AutoHoverPitchAxis >= 1 && Math.AbsFloat(vfwd) >= m_Tuning.AutoHoverVelDeadbandMps)
                tgtP = Math.Clamp(m_Tuning.KTiltDegPerMps * vfwd, -m_Tuning.AutoHoverMaxTiltDeg, m_Tuning.AutoHoverMaxTiltDeg);
            if (!rollActive && (!m_Snap.m_RollHold || m_Inputs.m_Recover) && Math.AbsFloat(vright) >= m_Tuning.AutoHoverVelDeadbandMps)
                tgtR = Math.Clamp(-m_Tuning.KTiltDegPerMps * vright, -m_Tuning.AutoHoverMaxTiltDeg, m_Tuning.AutoHoverMaxTiltDeg);
        }

        axisPValue = 0;
        if (m_Tuning.AutoHoverPitchAxis >= 1)
            axisPValue = 1;
        pitchActiveValue = 0;
        if (pitchActive)
            pitchActiveValue = 1;
        rollActiveValue = 0;
        if (rollActive)
            rollActiveValue = 1;
        m_AHProbeSeq = m_AHProbeSeq + 1;
        side = PawnSideTag();

        line = "[LFHELI-AH2] v=2 seq=" + m_AHProbeSeq.ToString() + " part=1/2 side=" + side + " axisP=" + axisPValue.ToString();
        line = line + " pAct=" + pitchActiveValue.ToString() + " rAct=" + rollActiveValue.ToString() + " tgtP=" + ProbeFloatText(tgtP) + " tgtR=" + ProbeFloatText(tgtR);
        line = line + " t=" + ProbeFloatText(GetGame().GetTickTime()) + " dt=" + ProbeFloatText(dt);
        Print(line);
        line = "[LFHELI-AH2] v=2 seq=" + m_AHProbeSeq.ToString() + " part=2/2 side=" + side;
        line = line + " rateP=" + ProbeFloatText(m_Targets.m_PitchRate) + " rateR=" + ProbeFloatText(m_Targets.m_RollRate);
        line = line + " outP=" + ProbeFloatText(m_Targets.m_Orient[1]) + " outR=" + ProbeFloatText(m_Targets.m_Orient[2]);
        line = line + " vfwd=" + ProbeFloatText(vfwd) + " vright=" + ProbeFloatText(vright);
        Print(line);
    }
    // Read-only physical omega for IV-4: dBodyGetAngularVelocity is world-axis rad/s;
    // InvMultiply3 gives local axes; attitude mapping is yaw=+Y, pitch=-X, roll=-Z.
    // Authorities: LFHeliFlightModel.c:271-273 up-vector + CrossProduct (:3646-3657); vanilla camera routing is cosmetic, not a physical precedent, and permutes differently.
    protected vector ReadAttitudeOmegaDegS()
    {
        vector transform[4];
        vector omegaWorld;
        vector omegaLocal;

        omegaWorld = dBodyGetAngularVelocity(this);
        if (m_Sync && m_Sync.m_HavePose)
        {
            transform[0] = m_Sync.m_Pose[0];
            transform[1] = m_Sync.m_Pose[1];
            transform[2] = m_Sync.m_Pose[2];
        }
        else
        {
            GetTransform(transform);
        }
        omegaLocal = omegaWorld.InvMultiply3(transform);
        return Vector(omegaLocal[1] * Math.RAD2DEG, -omegaLocal[0] * Math.RAD2DEG, -omegaLocal[2] * Math.RAD2DEG);
    }

    // Angular velocity that carries the body from its current pose to the pose
    // this tick commands. Derived from the pose DELTA, never from the solver's
    // rate accumulators: the yaw-roll pendulum (LFHeliFlightModel.c:180-181),
    // the stabilizer nudge (LFHeliStabilizer.c:199-200) and the liftoff level
    // assist (see the FLIGHT branch) all move m_Orient without touching
    // m_PitchRate / m_RollRate, so those rates are not the derivative of what
    // SetOrientation writes. The hold and clamp call sites command the sampled
    // pose, so their delta is zero and this returns zero unchanged.
    //
    // Frame: enphysics.c:163 states angvel is rotation about x/y/z, NOT
    // yaw/pitch/roll. The basis vectors come straight from GetTransform, whose
    // mat[0..2] are the world-space model axes, so no Euler convention is
    // assumed here. Cross-checked for handedness against the enmath3d.c:125-131
    // worked example; the right-handed CrossProduct below remains the authority.
    // The vanilla vehicle camera (dayzplayercameravehicles.c:133-139) performs a
    // cosmetic Y/Z/X permutation and is not omega-map authority.
    //
    // Rotation rate from pose delta. Base formula: rot = 1/2 sum (b_i x a_i)
    // equals sin(theta)*n (not theta*n). FIX-m1: scale by theta/sin(theta) for
    // |sin| < 0.99 so the rate loop (B1) tracks large commanded steps; beyond
    // that the small-angle form is left as-is (theta near 180 is undefined here).
    protected vector AngularVelocityFromPoseDelta(vector before[4], vector after[4], float dt)
    {
        vector sum;
        float s;
        float theta;
        float scale;

        if (dt < DT_MIN)
            return vector.Zero;
        sum = CrossProduct(before[0], after[0]);
        sum = sum + CrossProduct(before[1], after[1]);
        sum = sum + CrossProduct(before[2], after[2]);
        sum = sum * 0.5;
        s = Math.Sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
        if (s > LFHeliFlightModel.MIN_DENOM && s < 0.99)
        {
            theta = Math.Asin(s);
            scale = theta / s;
            sum = sum * scale;
        }
        return sum * (1.0 / dt);
    }

    // Right-handed cross product. Enforce exposes no vector cross primitive.
    protected vector CrossProduct(vector a, vector b)
    {
        float cx;
        float cy;
        float cz;

        cx = a[1] * b[2] - a[2] * b[1];
        cy = a[2] * b[0] - a[0] * b[2];
        cz = a[0] * b[1] - a[1] * b[0];
        return Vector(cx, cy, cz);
    }

#ifdef DIAG
    // Read-only accessor for the client spike logger (CSV manifest pairing).
    int GetSpikeRunId()
    {
        return m_SpikeRunId;
    }

    // Begin the W0 spike: place the body airborne at the trajectory start (the
    // only SetPosition; per-tick actuation stays SetVelocity, plan 3.4) and
    // switch to the SPIKE state. A fresh run id is minted and synced for pairing.
    void EnterSpike()
    {
        m_SpikeRunId = (m_SpikeRunId + 1) % 1024;
        m_InvalidDtStreak = 0;   // fresh dt-abort budget per run (R21-013)
        vector center = GetPosition();
        center = Vector(center[0], center[1] + LFHeliSpike.SAFETY_Y, center[2]);
        m_Spike.OnEnter(m_Tuning, center, GetGame().GetTickTime(), m_SpikeRunId);
        SetPosition(m_Spike.GetTrajectoryStart());
        m_SpikeRunning = true;
        SetHeliState(LFHeliState.SPIKE);   // server-only SetSynchDirty publishes running + runId (m_State is no longer synced)
        DbgLog("SPIKE start runid=" + m_SpikeRunId.ToString());
    }

    // Clean spike end: flush + close the CSV with a complete trailer, back to PARKED.
    void ExitSpike()
    {
        m_Spike.OnExit();
        m_SpikeRunning = false;
        SetHeliState(LFHeliState.PARKED);
        DbgLog("SPIKE end");
    }

    // Abort an in-flight spike (dt-budget or crash): mark the CSV incomplete, close
    // it, drop the sync flag so the client closes its own CSV. Caller sets the next
    // state; SetSynchDirty here guarantees the client sees the falling edge.
    protected void AbortSpike()
    {
        m_Spike.OnAbort();
        m_SpikeRunning = false;
        SetSynchDirty();
        DbgLog("SPIKE aborted");
    }
#endif

    // Write the CRASHED sidecar, or retry (bounded) while the persistent id
    // is still zero. WriteFor rejects 0,0,0,0 and returns false; OnStoreSave
    // (not edited) writes again once the id exists.
    protected void FlushCrashStoreWrite()
    {
        if (!GetGame().IsServer())
            return;
        if (m_State != LFHeliState.CRASHED)
        {
            m_CrashStoreWriteRetries = 0;
            return;
        }
        if (LFHeliCrashStore.WriteFor(this, true))
        {
            m_CrashStoreWriteRetries = 0;
            return;
        }
        if (m_CrashStoreWriteRetries >= CRASH_STORE_MAX_RETRIES)
        {
            Print("[LFHELI-STORE] crash sidecar write abandoned after retries id_zero_or_write_failed");
            m_CrashStoreWriteRetries = 0;
            return;
        }
        m_CrashStoreWriteRetries = m_CrashStoreWriteRetries + 1;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(FlushCrashStoreWrite, CRASH_STORE_RETRY_DELAY_MS, false);
    }

    // Retry the AfterStoreLoad sidecar read while the persistent id is zero.
    protected void RetryCrashStoreRead()
    {
        if (!GetGame().IsServer())
            return;
        if (m_State == LFHeliState.CRASHED)
        {
            m_CrashStoreReadRetries = 0;
            return;
        }
        if (LFHeliCrashStore.HasPersistentId(this))
        {
            m_CrashStoreReadRetries = 0;
            if (LFHeliCrashStore.ReadCrashed(this))
            {
                m_StoreCrashed = true;
                RestoreCrashedFromStorage();
                m_StoreCrashed = false;
                SetSynchDirty();
            }
            return;
        }
        if (m_CrashStoreReadRetries >= CRASH_STORE_MAX_RETRIES)
        {
            Print("[LFHELI-STORE] crash sidecar read abandoned after retries id_still_zero");
            m_CrashStoreReadRetries = 0;
            return;
        }
        m_CrashStoreReadRetries = m_CrashStoreReadRetries + 1;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(RetryCrashStoreRead, CRASH_STORE_RETRY_DELAY_MS, false);
    }

    // Single idempotent crash entry (R21-011). Cleans up an active spike and stops
    // the rotor before latching CRASHED.
    protected void CrashTransition()
    {
        string crashLine;

        if (m_State == LFHeliState.CRASHED)
            return;
        if (!GetGame().IsServer())   // server is the sole crash/FSM authority
            return;
#ifdef SERVER
        LFHeliFLIRServerSession.CancelForHeli(this, "crashed");
#endif
#ifdef DIAG
        if (m_State == LFHeliState.SPIKE)
            AbortSpike();
#endif
        m_RotorSpin = 0;
        InvalidateAuthChannel();
        // Transition marker consumed by the bench parser to classify a crash even
        // when the probe stream is cut short. Built in steps to keep the line short.
        crashLine = "[LFHELI-CRASH] side=" + PawnSideTag();
        crashLine = crashLine + " t=" + GetGame().GetTickTime().ToString();
        crashLine = crashLine + " prev=" + m_State.ToString();
        if (m_Snap)
        {
            crashLine = crashLine + " agl=" + m_Snap.m_AGL.ToString();
            crashLine = crashLine + " vy=" + m_Snap.m_Velocity[1].ToString();
        }
        Print(crashLine);
        SetHeliState(LFHeliState.CRASHED);
        m_CrashStoreWriteRetries = 0;
        FlushCrashStoreWrite();
    }

    protected void ResetCollectiveLevel()
    {
        m_CollectiveLevel = COLLECTIVE_LEVEL_NEUTRAL;
        m_CollectiveLevelF = COLLECTIVE_LEVEL_NEUTRAL;

        if (m_Inputs)
            m_Inputs.ClearCollectiveRaw();
    }

    // Advance the authority-owned collective lever from the raw Up/Down move channel.
    // Held input moves the continuous 0..20 mirror at CollectiveRampLevelsPerSec;
    // released input decays toward the v12 target in mode 2, while mode 1 stays latched.
    // The integer HUD/state representation remains Math.Round(levelF).
    protected void StepCollectiveLevel(float rawCollective, float dt)
    {
        int direction = 0;
        if (rawCollective > 0.5)
            direction = 1;
        else if (rawCollective < -0.5)
            direction = -1;

        if (direction > 0)
            m_CollectiveLevelF = Math.Clamp(m_CollectiveLevelF + m_Tuning.CollectiveRampLevelsPerSec * dt, COLLECTIVE_LEVEL_MIN, COLLECTIVE_LEVEL_MAX);
        else if (direction < 0)
            m_CollectiveLevelF = Math.Clamp(m_CollectiveLevelF - m_Tuning.CollectiveRampLevelsPerSec * dt, COLLECTIVE_LEVEL_MIN, COLLECTIVE_LEVEL_MAX);
        else if (direction == 0 && m_Tuning.CollectiveMode == 2)
        {
            m_CollectiveLevelF = m_Tuning.CollectiveReleaseTargetLevel + (m_CollectiveLevelF - m_Tuning.CollectiveReleaseTargetLevel) * Math.Pow(m_Tuning.m_CollectiveReleaseKPerSec, dt);
            m_CollectiveLevelF = Math.Clamp(m_CollectiveLevelF, COLLECTIVE_LEVEL_MIN, COLLECTIVE_LEVEL_MAX);
        }

        m_CollectiveLevel = Math.Round(m_CollectiveLevelF);
        m_Inputs.m_Collective = (m_CollectiveLevelF - COLLECTIVE_LEVEL_NEUTRAL) / 10.0;
    }
    // State transitions plus the W2/W3 solve branches.
    // Reached only for non-PARKED/CRASHED states (those early-out in the tick).
    // pitchActive/rollActive/yawActive are RAW Move activity flags captured before
    // authority scaling; response selection must not depend on scaled commands.
    protected void StepStateMachine(bool pitchActive, bool rollActive, bool yawActive)
    {
        Human pilot;
        bool levelled;
        bool autoPark;
        vector recoverOmegaDegS;

        if (IsRuined() && m_State != LFHeliState.CRASHED)
        {
            CrashTransition();
            return;
        }

        // Verified APIs: CrewMember(int) at scripts/3_game/vehicles/transport.c:124;
        // EngineIsOn() at scripts/3_game/vehicles/car.c:241.
        pilot = CrewMember(0);

        switch (m_State)
        {
        case LFHeliState.SPIKE:
            // Trajectory + exit are driven by LFHeliSpike.Step after this call.
            break;

        case LFHeliState.SPOOLING:
            if (EngineIsOn())
            {
                SpoolRotorToward(1.0);
                if (m_RotorSpin >= ROTOR_READY)
                    SetHeliState(LFHeliState.GROUND_READY);
            }
            else
            {
                // Engine off: spin DOWN so the next start re-spools from rest
                // instead of skipping the spool (R21-012). Settles to PARKED.
                SpoolRotorToward(0.0);
                if (m_RotorSpin <= ROTOR_IDLE)
                {
                    m_RotorSpin = 0;
                    SetHeliState(LFHeliState.PARKED);
                }
            }
            break;

        case LFHeliState.GROUND_READY:
            SpoolRotorToward(1.0);
            // Touchdown performs one GroundClamp. Afterwards the native contact
            // solver owns settling; rewriting pose/velocity every tick caused bounce.
            if (!EngineIsOn())
            {
                SetHeliState(LFHeliState.SPOOLING);   // walk down via SPOOLING (down-spool)
                break;
            }

            // Fail-safe composition: a present pilot, engine ON, rotor at regime,
            // and collective above threshold arm liftoff. AGL confirms FLIGHT early;
            // otherwise an explicit N-tick hold completes it. No pilot can never arm.
            if (pilot && m_RotorSpin >= ROTOR_READY && m_Inputs.m_Collective > m_Tuning.LiftoffCollective)
            {
                m_LiftoffTicks = m_LiftoffTicks + 1;
                if (m_Snap.m_AGL > m_Tuning.LiftoffAglM || m_LiftoffTicks >= m_Tuning.LiftoffHoldTicks)
                    EnterFlightFromGround();
            }
            else
            {
                m_LiftoffTicks = 0;
            }

            // Server landing oracle (SC-002): after touchdown the authority holds
            // the sleep-gate predicate for 1 s of continuous sim time, then emits
            // one line the cell verdict consumes. Any break restarts the hold.
            if (!m_OracleEmitted && GetGame().IsServer())
            {
                if (IsGroundedForSleep())
                    m_OracleHoldS = m_OracleHoldS + m_Snap.m_Dt;
                else
                    m_OracleHoldS = 0;
                if (m_OracleHoldS >= 1.0)
                {
                    m_OracleEmitted = true;
                    Print(string.Format("[LFHELI-ORACLE] ev=settled type=%1 t=%2 agl=%3 vy=%4 state=%5", GetType(), GetGame().GetTickTime(), m_Snap.m_AGL, m_Snap.m_Velocity[1], m_State));
                }
            }
            break;

        case LFHeliState.FLIGHT:
            if (m_Snap.m_AGL > m_Tuning.LiftoffAglM)
                m_FlightAirborne = true;
            if (m_FlightAirborne && IsTouchdownStable())
            {
                PrintTouchdownGate();
                SetHeliState(LFHeliState.GROUND_READY);
                GroundClamp();
                break;
            }
            if (ForceSpikeServerTick())
            {
                // Window tick consumed: no Solve, no kinematic ApplyActuation,
                // no force commit (M6 - spike owns the force channel).
                break;
            }
            // M6: if a spike window is still marked active, skip force commit.
            if (ForceCommitEnabled() && IsForceSpikeWindowSrv())
                break;
            if (!EngineIsOn() || m_Inputs.m_Recover || (!pilot && m_Snap.m_AGL > m_Tuning.UncrewedRecoveryAglM))
            {
                // Transition discriminator: three spurious RECOVERY entries were
                // measured on 2026-08-06 with all probe conditions green at 5 Hz.
                // One unconditional line per real transition names the culprit.
                Print("[LFHELI-RECGATE] t=" + GetGame().GetTickTime().ToString() + " eng=" + EngineIsOn().ToString() + " rec=" + m_Inputs.m_Recover.ToString() + " pilot=" + (pilot != null).ToString() + " agl=" + m_Snap.m_AGL.ToString());
                SetHeliState(LFHeliState.EMERGENCY_RECOVERY);
                // FIX-M3/m3: attitude-force skips pose/omega zeroing; still +g for the tick.
                ApplyTransitionHold();
                break;
            }
            if (LFHeliFlightModel.Solve(m_Snap, m_Inputs, pitchActive, rollActive, yawActive, m_Tuning, m_Snap.m_Dt, m_Targets))
            {
                MaybeLogAHV2(m_Snap.m_Dt, pitchActive, rollActive);
                if (LFHeliStabilizer.Apply(m_Snap, m_Inputs, m_Tuning, m_Snap.m_Dt, m_Targets, true, vector.Zero))
                {
                    // Liftoff level assist: until airborne, force level pitch/roll so the
                    // wheelless placeholder's ground tilt cannot collapse the lift vector
                    // (upY) and send thrust sideways at liftoff. Once airborne the attitude
                    // is fully manual on the cyclic; AutoHover (when enabled) handles
                    // release braking. Yaw preserved.
                    if (!m_FlightAirborne)
                        LevelBeforeLiftoff(m_Snap.m_Dt);
                    if (ForceCommitEnabled())
                    {
                        m_ForceSolvesSinceLog = m_ForceSolvesSinceLog + 1;
                        if (!CommitFlightPhysics(false, m_Snap.m_Dt, false))
                        {
                            // FIX-M6 order: counter-g AFTER abort may have cleared force mode.
                            ApplyCounterGravityToTargetsEx(true);
                            ApplyActuation(m_Targets, m_Snap.m_Dt);
                        }
                        MaybeLogForceSolveRate(m_Snap.m_Dt);
                    }
                    else
                    {
                        ApplyCounterGravityToTargets();
                        ApplyActuation(m_Targets, m_Snap.m_Dt);
                    }
                }
            }
            break;

        case LFHeliState.EMERGENCY_RECOVERY:
            levelled = IsRecoveryLevelled();
            autoPark = !pilot || !EngineIsOn();

            // A crewed, powered heli stays here after recover is released: it levels,
            // brakes and holds the spot until the pilot moves the cyclic or the
            // collective. The forced recover channel is applied below, after this gate.
            if (!autoPark && HoverHandsOver(levelled, pitchActive, rollActive, m_HoverLeverAsked))
            {
                SetHeliState(LFHeliState.FLIGHT);
                ApplyTransitionHold();
                break;
            }

            if (autoPark && levelled && IsTouchdownStable())
            {
                // Leaving the seat may auto-level and park, but must not change engine state.
                PrintTouchdownGate();
                SetHeliState(LFHeliState.GROUND_READY);
                GroundClamp();
                break;
            }

            m_Inputs.m_Recover = true;
            m_Inputs.m_StabGainPitch = 1.0;
            m_Inputs.m_StabGainRoll = 1.0;
            if (ForceCommitEnabled() && IsForceSpikeWindowSrv())
            {
                ResetForceClampStreaks();
                break;
            }
            if (LFHeliFlightModel.Solve(m_Snap, m_Inputs, pitchActive, rollActive, yawActive, m_Tuning, m_Snap.m_Dt, m_Targets))
            {
                MaybeLogAHV2(m_Snap.m_Dt, pitchActive, rollActive);
                // Enforce-only invariant: autoPark uses the single park-descent filter;
                // the +climb arrest must never compose with it.
                // Nor with a level hover, which holds its height.
                recoverOmegaDegS = ReadAttitudeOmegaDegS();
                if (LFHeliStabilizer.Apply(m_Snap, m_Inputs, m_Tuning, m_Snap.m_Dt, m_Targets, !levelled, recoverOmegaDegS))
                {
                    if (!autoPark)
                        BrakeHoverTargets(m_Snap.m_Dt, levelled);
                    bool shouldActuate = !autoPark || !levelled;
                    if (!shouldActuate)
                        shouldActuate = ApplyRecoveryDescentTarget();
                    if (shouldActuate)
                    {
                        if (ForceCommitEnabled())
                        {
                            m_ForceSolvesSinceLog = m_ForceSolvesSinceLog + 1;
                            // FIX-M6: do NOT call counter-g before commit (it no-ops
                            // while force is still enabled). Apply on abort fallback.
                            if (!CommitFlightPhysics(false, m_Snap.m_Dt, autoPark))
                            {
                                if (!autoPark)
                                    ApplyCounterGravityToTargetsEx(true);
                                ApplyActuation(m_Targets, m_Snap.m_Dt);
                            }
                            MaybeLogForceSolveRate(m_Snap.m_Dt);
                        }
                        else
                        {
                            if (!autoPark)
                                ApplyCounterGravityToTargets();
                            ApplyActuation(m_Targets, m_Snap.m_Dt);
                        }
                    }
                }
            }
            break;
        }
    }

    // End of the auto-hover: the button is up, the airframe is level and the pilot asks for
    // something with the cyclic or the collective. The pedals turn it on the spot.
    protected bool HoverHandsOver(bool levelled, bool pitchActive, bool rollActive, bool leverAsked)
    {
        if (m_Inputs.m_Recover || !levelled)
            return false;
        return pitchActive || rollActive || leverAsked;
    }

    // Auto-hover where the velocity is written instead of forced: same damping and same weight
    // as in CommitFlightPhysics. The climb arrest of the stabilizer rules the height until level.
    protected void BrakeHoverTargets(float dt, bool levelled)
    {
        float tiltDeg;
        float rate;
        float decay;
        vector v;

        v = m_Targets.m_Velocity;
        tiltDeg = LFHeliFlightModel.TiltDeg(m_Snap.m_Orient);
        rate = LFHeliFlightModel.HoverBrakeRate(Math.Sqrt(v[0] * v[0] + v[2] * v[2]), tiltDeg, LFHeliFlightModel.HorizontalDragTau(v, m_Snap.m_CruiseDrag, m_Tuning.DragTauHorizS), m_Tuning.RecoverVelTauS);
        decay = Math.Pow(Math.EULER, -rate * dt);
        v[0] = v[0] * decay;
        v[2] = v[2] * decay;
        if (levelled)
        {
            rate = LFHeliFlightModel.HoverBrakeRate(Math.AbsFloat(v[1]), tiltDeg, m_Tuning.DragTauVertS, m_Tuning.RecoverVelTauS);
            v[1] = (v[1] + (LFHeliFlightModel.GRAVITY - m_Targets.m_LiftMagnitude) * dt) * Math.Pow(Math.EULER, -rate * dt);
        }
        m_Targets.m_Velocity = v;
    }

    // One-shot touchdown clamp: clear carried motion before the native contact
    // solver owns steady ground settling.
    protected void GroundClamp()
    {
        m_Targets.m_Orient = m_Snap.m_Orient;
        m_Targets.m_Velocity = "0 0 0";
        m_Targets.m_PitchRate = 0;
        m_Targets.m_RollRate = 0;
        m_Targets.m_YawRate = 0;
        m_Targets.m_PendulumRoll = 0;
        m_Targets.m_PendulumRollRate = 0;
        ApplyActuation(m_Targets, m_Snap.m_Dt);
    }

    protected void EnterFlightFromGround()
    {
        // Reset carried angular state so no rate from a previous flight session
        // can survive a ground cycle (including the first takeoff after spawn).
        m_Targets.m_PitchRate = 0;
        m_Targets.m_RollRate = 0;
        m_Targets.m_YawRate = 0;
        m_Targets.m_PendulumRoll = 0;
        m_Targets.m_PendulumRollRate = 0;
        m_FlightAirborne = m_Snap.m_AGL > m_Tuning.LiftoffAglM;
        SetHeliState(LFHeliState.FLIGHT);
    }

    // Ground contact witness for the touchdown contact path (D3-1b). The Car
    // damage OnContact override received ZERO callbacks for the soft
    // skid-on-ground case (measured over a full flight with a real landing), so
    // the witness listens to the raw solver channel: EntityEvent.CONTACT +
    // EOnContact (enentity.c:97,:213; mask set in the ctor). Only ground-like
    // contacts refresh the timestamp: |Normal[1]| > 0.5 keeps any playable
    // slope (cos 30 deg ~ 0.87) and rejects tree/wall/vehicle side scrapes.
    // Absolute value guards against the normal sign convention (contact.c:27 is
    // the pair's collision axis, not a semantic ground normal).
    override void EOnContact(IEntity other, Contact extra)
    {
        float contactProbeNow;
        float contactProbeGap;
        string contactProbeLine;

        super.EOnContact(other, extra);
        if (Math.AbsFloat(extra.Normal[1]) <= TOUCHDOWN_CONTACT_NORMAL_MIN_Y)
            return;
        // Owner also stamps contact for local ground-settle gate (FIX-B6);
        // server remains the TDGATE authority.
        m_LastContactTime = GetGame().GetTickTime();
        if (!GetGame().IsServer())
        {
            if (m_FlightProbeEnabled)
            {
                if (!m_Snap)
                    return;
                contactProbeNow = m_LastContactTime;
                contactProbeGap = -1.0;
                if (m_GndContactLastProbeTime >= 0.0)
                    contactProbeGap = contactProbeNow - m_GndContactLastProbeTime;
                m_GndContactLastProbeTime = contactProbeNow;
                if (contactProbeNow - m_GndContactWindowStart >= 1.0)
                {
                    m_GndContactWindowStart = contactProbeNow;
                    m_GndContactLinesThisWindow = 0;
                }
                if (m_GndContactLinesThisWindow < 5)
                {
                    contactProbeLine = "[LFHELI-GND] contact t=" + contactProbeNow.ToString() + " gap=" + contactProbeGap.ToString() + " ny=" + extra.Normal[1].ToString();
                    contactProbeLine = contactProbeLine + " agl=" + m_Snap.m_AGL.ToString() + " vy=" + m_Snap.m_Velocity[1].ToString();
                    Print(contactProbeLine);
                    m_GndContactLinesThisWindow = m_GndContactLinesThisWindow + 1;
                }
            }
            return;
        }
        if (m_State == LFHeliState.FLIGHT && m_FlightAirborne && !m_ContactWitnessLogged)
        {
            m_ContactWitnessLogged = true;
            Print("[LFHELI-PAWN] ev=first-ground-contact t=" + m_LastContactTime.ToString() + " agl=" + m_Snap.m_AGL.ToString() + " ny=" + extra.Normal[1].ToString());
        }
    }

    // Touchdown completes through either of two independent counters:
    //  - AGL path (unchanged): origin-AGL below TouchdownAglM. Unreachable on a
    //    slope, where the settled origin sits > 0.4 m above the downhill ground.
    //  - CONTACT path: repeated ground contact (fresh within 0.10 s, so a
    //    single graze cannot arm it) while low and slow, held ~0.2 s. Longer
    //    hold than the AGL path: a fast skim ALONG the ground does not sustain
    //    it, a settled slope landing does. The flat-ground landing keeps
    //    completing through the AGL path, so the stricter contact hold cannot
    //    regress any case that works today.
    protected bool IsTouchdownStable()
    {
        float absVy = m_Snap.m_Velocity[1];
        if (absVy < 0)
            absVy = -absVy;
        bool slowEnough = absVy <= m_Tuning.TouchdownVyMaxMps;

        if (m_Snap.m_AGL < m_Tuning.TouchdownAglM && slowEnough)
            m_TouchdownTicks = m_TouchdownTicks + 1;
        else
            m_TouchdownTicks = 0;

        bool contactFresh = GetGame().GetTickTime() - m_LastContactTime <= TOUCHDOWN_CONTACT_FRESH_S;
        // Settled, not merely low: the hold must run at a standing height. The
        // anchor is armed on the tick the counter leaves zero, so the first tick
        // always passes and every later one is measured against it. An airframe
        // caught on a ground feature drifts out of the band within ~3 ticks and
        // restarts the count; one resting on a slope never leaves it.
        float contactAglDrift = Math.AbsFloat(m_Snap.m_AGL - m_ContactTouchdownAgl);
        float contactRollDrift = Math.AbsFloat(m_Snap.m_Orient[2] - m_ContactTouchdownRoll);
        bool contactStill = contactAglDrift <= TOUCHDOWN_CONTACT_AGL_DRIFT_MAX_M && contactRollDrift <= TOUCHDOWN_CONTACT_ROLL_DRIFT_MAX_DEG;
        bool contactSettled = m_ContactTouchdownTicks == 0 || contactStill;
        if (contactFresh && m_Snap.m_AGL < TOUCHDOWN_CONTACT_AGL_MAX_M && slowEnough && contactSettled)
        {
            if (m_ContactTouchdownTicks == 0)
            {
                m_ContactTouchdownAgl = m_Snap.m_AGL;
                m_ContactTouchdownRoll = m_Snap.m_Orient[2];
            }
            m_ContactTouchdownTicks = m_ContactTouchdownTicks + 1;
        }
        else
            m_ContactTouchdownTicks = 0;

        if (m_TouchdownTicks >= m_Tuning.TouchdownHoldTicks)
        {
            m_TouchdownVia = "agl";
            return true;
        }
        if (m_ContactTouchdownTicks >= TOUCHDOWN_CONTACT_HOLD_TICKS)
        {
            m_TouchdownVia = "contact";
            return true;
        }
        return false;
    }

    // One line per real touchdown transition (RECGATE pattern): names the path
    // that fired so a failed slope landing separates "OnContact never fired"
    // from "freshness expired" from "hold never completed". Gate G5/G5-b.
    protected void PrintTouchdownGate()
    {
        string gateLine = "[LFHELI-TDGATE] t=" + GetGame().GetTickTime().ToString() + " via=" + m_TouchdownVia;
        gateLine = gateLine + " agl=" + m_Snap.m_AGL.ToString() + " vy=" + m_Snap.m_Velocity[1].ToString();
        gateLine = gateLine + " aglTicks=" + m_TouchdownTicks.ToString() + " conTicks=" + m_ContactTouchdownTicks.ToString();
        // conAgl is the height the contact hold was anchored at, so a trace shows
        // whether the settle band was what held the gate back rather than leaving
        // it to be inferred from conTicks alone.
        gateLine = gateLine + " conAgl=" + m_ContactTouchdownAgl.ToString();
        gateLine = gateLine + " conRoll=" + m_ContactTouchdownRoll.ToString() + " roll=" + m_Snap.m_Orient[2].ToString();
        Print(gateLine);
        m_ContactWitnessLogged = false;
    }

    protected bool IsRecoveryLevelled()
    {
        float absPitch = m_Snap.m_Orient[1];
        float absRoll = m_Snap.m_Orient[2];
        if (absPitch < 0)
            absPitch = -absPitch;
        if (absRoll < 0)
            absRoll = -absRoll;
        return absPitch < m_Tuning.RecoverLevelDeg && absRoll < m_Tuning.RecoverLevelDeg;
    }

    protected bool ApplyRecoveryDescentTarget()
    {
        vector velocity = m_Targets.m_Velocity;
        float decay = Math.Pow(m_Tuning.m_RecoverVelKPerSec, m_Snap.m_Dt);
        float targetVy = -m_Tuning.RecoverParkDescentMps;
        float newVy = targetVy + (velocity[1] - targetVy) * decay;
        if (newVy != newVy || newVy >= float.MAX || newVy <= float.LOWEST)
            return false;
        velocity[1] = newVy;
        m_Targets.m_Velocity = velocity;
        return true;
    }

    // Rotor spin toward `target`, dt-invariant (SPOOLING budget scalar only; the
    // AnimationSource blur swap needs the .p3d selection names, deferred to phase 2
    // / SC-008). target=1 spools up (engine on), target=0 spools down (engine off).
    // decay = Pow(K_PER_SEC, dt) with K precomputed at EEInit.
    protected void SpoolRotorToward(float target)
    {
        float decay = Math.Pow(m_RotorSpoolKPerSec, m_Snap.m_Dt);
        m_RotorSpin = target + (m_RotorSpin - target) * decay;
    }

    // Client-side cosmetic rotor spin. Ramps a client-LOCAL spin scalar toward the
    // natively-synced EngineIsOn() (m_RotorSpin is server/owner-only, not synced to remote
    // viewers) and advances two looped animation phases. Phases wrap in [0,1) so a long
    // session never accumulates a large float (the CallLater-4.5h float concern is avoided
    // here by wrapping, not by any timer - this runs on the existing per-frame EOnFrame,
    // never CallLater). SetAnimationPhase is a local render call (entity.c:15); on the
    // phase-1 hatchback placeholder the rotor sources do not exist and the calls no-op.
    protected void DriveRotorVisual(float timeSlice)
    {
        if (timeSlice != timeSlice || timeSlice <= 0)
            return;
        float target = 0.0;
        // m_EngineOnSync covers late joiners; the native flag covers server/owner.
        if (EngineIsOn() || m_EngineOnSync)
            target = 1.0;
        float decay = Math.Pow(m_RotorVisKPerSec, timeSlice);
        m_RotorVisSpin = target + (m_RotorVisSpin - target) * decay;

        // Static/blur swap: exactly one rotor mesh visible. Written BEFORE the spun-down
        // early-out so the static pair reappears when the rotor settles (F-05). Value 1.0
        // hides via the type="hide" midpoint (hideValue 0.5); the complement shows the
        // other pair. If the swap reads inverted in-game, flip the two constants.
        if (m_RotorBlurSwap)
        {
            float staticHide = 0.0;   // show static, hide blur (at rest)
            float blurHide = 1.0;
            if (m_RotorVisSpin >= ROTOR_BLUR_SWAP_SPIN)
            {
                staticHide = 1.0;     // hide static, show blur (spinning)
                blurHide = 0.0;
            }
            SetAnimationPhase("rotor_static_hide", staticHide);
            SetAnimationPhase("rotor_blur_hide", blurHide);
        }

        if (m_RotorVisSpin < 0.0001)
            return;   // fully spun down: freeze the phase (no visible motion)
        m_MainRotorPhase = m_MainRotorPhase + MAIN_ROTOR_REV_PER_SEC * m_RotorVisSpin * timeSlice;
        while (m_MainRotorPhase >= 1.0)
            m_MainRotorPhase = m_MainRotorPhase - 1.0;
        m_TailRotorPhase = m_TailRotorPhase + TAIL_ROTOR_REV_PER_SEC * m_RotorVisSpin * timeSlice;
        while (m_TailRotorPhase >= 1.0)
            m_TailRotorPhase = m_TailRotorPhase - 1.0;
        SetAnimationPhase("main_rotor_spin", m_MainRotorPhase);   // entity.c:15
        SetAnimationPhase("tail_rotor_spin", m_TailRotorPhase);
    }

    // ---- Doors (server-authoritative, synced) ----

    // Resolve a stable, single-point door reference when available; axis fallback preserves
    // compatibility with existing airframes. Memory point APIs: object.c:457-460,869.
    protected bool GetToggleDoorRefPoint(int idx, out vector pos)
    {
        if (idx < 1 || idx > 4)
            return false;
        string suffix = idx.ToString();
        string conPoint = "door_" + suffix + "_con";
        string axisPoint = "door_" + suffix + "_axis";
        if (MemoryPointExists(conPoint))
        {
            pos = ModelToWorld(GetMemoryPointPos(conPoint));
            return true;
        }
        if (MemoryPointExists(axisPoint))
        {
            pos = ModelToWorld(GetMemoryPointPos(axisPoint));
            return true;
        }
        return false;
    }

    // Shared client/server gate: any configured door participates; an airframe with no
    // managed reference keeps the legacy placeholder behavior.
    bool IsPlayerNearToggleableDoor(PlayerBase player)
    {
        if (!player)
            return false;
        vector playerPos = player.GetPosition();
        playerPos[1] = 0;
        vector doorPos;
        bool haveManagedDoor = false;
        for (int idx = 1; idx <= 4; idx++)
        {
            if (GetToggleDoorRefPoint(idx, doorPos))
            {
                haveManagedDoor = true;
                doorPos[1] = 0;
                if (vector.Distance(playerPos, doorPos) <= UAMaxDistances.DEFAULT)
                    return true;
            }
        }
        return !haveManagedDoor;
    }

    // Pure shared resolver: null is the only no-door sentinel. A valid player always
    // resolves references 1..4 or the legacy local-X fallback, independent of distance.
    int GetNearestDoorIndex(PlayerBase player)
    {
        if (!player)
            return -1;
        vector playerPos = player.GetPosition();
        playerPos[1] = 0;
        vector doorPos;
        float distance;
        float bestDistance = float.MAX;
        int bestIdx = 0;
        for (int idx = 1; idx <= 4; idx++)
        {
            if (GetToggleDoorRefPoint(idx, doorPos))
            {
                doorPos[1] = 0;
                distance = vector.Distance(playerPos, doorPos);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    bestIdx = idx;
                }
            }
        }
        if (bestIdx == 0)
        {
            vector localPos = WorldToModel(player.GetPosition());
            bestIdx = 1;
            if (localPos[0] > 0)
                bestIdx = 2;
        }
        return bestIdx;
    }

    void ToggleDoorForPlayer(PlayerBase player)
    {
        if (!GetGame().IsServer())
            return;
        int idx = GetNearestDoorIndex(player);
        if (idx == -1)
            return;
        ToggleDoor(idx);
    }

    // Server-authoritative door toggle (idx 1..4). No-op off-server or out of range.
    void ToggleDoor(int idx)
    {
        if (!GetGame().IsServer())
            return;
        if (idx == 1)
            SetDoorOpen(1, !m_Door1Open);
        else if (idx == 2)
            SetDoorOpen(2, !m_Door2Open);
        else if (idx == 3)
            SetDoorOpen(3, !m_Door3Open);
        else if (idx == 4)
            SetDoorOpen(4, !m_Door4Open);
    }

    // Front doors are detachable only on airframes whose inventory declares the
    // matching attachment slot (OH-1). Without the slot the door is part of the
    // model, so it is always mounted. Indices 3/4 remain permissive for future
    // built-in doors.
    protected void ResolveDoorSlots()
    {
        if (m_DoorSlotsResolved)
            return;
        m_Door1SlotExists = false;
        m_Door2SlotExists = false;
        GameInventory inv = GetInventory();
        if (!inv)
            return;
        m_DoorSlotsResolved = true;
        m_Door1SlotId = InventorySlots.GetSlotIdFromString("LFHeli_door_1");
        m_Door2SlotId = InventorySlots.GetSlotIdFromString("LFHeli_door_2");
        m_Door1SlotExists = inv.HasAttachmentSlot(m_Door1SlotId);
        m_Door2SlotExists = inv.HasAttachmentSlot(m_Door2SlotId);
    }

    bool IsDoorMounted(int idx)
    {
        if (idx == 1)
        {
            ResolveDoorSlots();
            if (!m_Door1SlotExists)
                return true;
            return FindAttachmentBySlotName("LFHeli_door_1") != null;
        }
        if (idx == 2)
        {
            ResolveDoorSlots();
            if (!m_Door2SlotExists)
                return true;
            return FindAttachmentBySlotName("LFHeli_door_2") != null;
        }
        return true;
    }

    // CarDoor.CanDetachAttachment (inventoryitem.c:571-586) only lets a door be
    // detached while the parent reports DOORS_OPEN, so report the real state here.
    override int GetCarDoorsState(string slotType)
    {
        if (slotType == "LFHeli_door_1")
        {
            if (FindAttachmentBySlotName("LFHeli_door_1") == null)
                return CarDoorState.DOORS_MISSING;
            if (m_Door1Open)
                return CarDoorState.DOORS_OPEN;
            return CarDoorState.DOORS_CLOSED;
        }
        if (slotType == "LFHeli_door_2")
        {
            if (FindAttachmentBySlotName("LFHeli_door_2") == null)
                return CarDoorState.DOORS_MISSING;
            if (m_Door2Open)
                return CarDoorState.DOORS_OPEN;
            return CarDoorState.DOORS_CLOSED;
        }
        return super.GetCarDoorsState(slotType);
    }

    bool IsDoorOpen(int idx)
    {
        if (idx == 1)
            return m_Door1Open;
        if (idx == 2)
            return m_Door2Open;
        if (idx == 3)
            return m_Door3Open;
        if (idx == 4)
            return m_Door4Open;
        return false;
    }

    void SetDoorOpen(int idx, bool open)
    {
        if (!GetGame().IsServer())
            return;
        if (!IsDoorMounted(idx))
            return;
        if (idx == 1)
            m_Door1Open = open;
        else if (idx == 2)
            m_Door2Open = open;
        else if (idx == 3)
            m_Door3Open = open;
        else if (idx == 4)
            m_Door4Open = open;
        else
            return;
        ApplyDoorAnim();
        SetSynchDirty();
        DbgLog("door " + idx.ToString() + " open=" + open.ToString());
    }

    void ProbeDoorPhaseServer(int idx)
    {
        if (!m_FlightProbeEnabled)
            return;
        string source = GetDoorAnimSource(idx);
        if (source == "")
            return;
        Print("[LFHELI-DOORPH] side=S idx=" + idx.ToString() + " ph0=" + GetAnimationPhase(source).ToString());
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeDoorPhasePostServer, 1500, false, idx);   // tools.c:61
    }

    protected void ProbeDoorPhaseClient(int idx)
    {
        if (!m_FlightProbeEnabled)
            return;
        string source = GetDoorAnimSource(idx);
        if (source == "")
            return;
        Print("[LFHELI-DOORPH] side=C idx=" + idx.ToString() + " ph0=" + GetAnimationPhase(source).ToString());
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ProbeDoorPhasePostClient, 1500, false, idx);
    }

    protected void ProbeDoorPhasePostServer(int idx)
    {
        if (!m_FlightProbeEnabled)
            return;
        string source = GetDoorAnimSource(idx);
        if (source != "")
            Print("[LFHELI-DOORPH] side=S idx=" + idx.ToString() + " ph1=" + GetAnimationPhase(source).ToString());
    }

    protected void ProbeDoorPhasePostClient(int idx)
    {
        if (!m_FlightProbeEnabled)
            return;
        string source = GetDoorAnimSource(idx);
        if (source != "")
            Print("[LFHELI-DOORPH] side=C idx=" + idx.ToString() + " ph1=" + GetAnimationPhase(source).ToString());
    }

    protected string GetDoorAnimSource(int idx)
    {
        if (idx == 1)
            return "door_1_open";
        if (idx == 2)
            return "door_2_open";
        if (idx == 3)
            return "door_3_open";
        if (idx == 4)
            return "door_4_open";
        return "";
    }

    // Apply synced animation phases. The caches avoid restarting one-second door motion.
    protected void ApplyDoorAnim()
    {
        float phase;
        if (m_Door1Open != m_Door1AnimShown)
        {
            phase = 0.0;
            if (m_Door1Open)
                phase = 1.0;
            if (!GetGame().IsServer())
                ProbeDoorPhaseClient(1);
            SetAnimationPhase("door_1_open", phase);
            m_Door1AnimShown = m_Door1Open;
        }
        if (m_Door2Open != m_Door2AnimShown)
        {
            phase = 0.0;
            if (m_Door2Open)
                phase = 1.0;
            if (!GetGame().IsServer())
                ProbeDoorPhaseClient(2);
            SetAnimationPhase("door_2_open", phase);
            m_Door2AnimShown = m_Door2Open;
        }
        if (m_Door3Open != m_Door3AnimShown)
        {
            phase = 0.0;
            if (m_Door3Open)
                phase = 1.0;
            if (!GetGame().IsServer())
                ProbeDoorPhaseClient(3);
            SetAnimationPhase("door_3_open", phase);
            m_Door3AnimShown = m_Door3Open;
        }
        if (m_Door4Open != m_Door4AnimShown)
        {
            phase = 0.0;
            if (m_Door4Open)
                phase = 1.0;
            if (!GetGame().IsServer())
                ProbeDoorPhaseClient(4);
            SetAnimationPhase("door_4_open", phase);
            m_Door4AnimShown = m_Door4Open;
        }
    }

    // RFFS-style flight sync. Three cadences share one entry point: resting states look
    // for a change at SyncHzIdle, flight states at SyncHzFlying, and a flight session with
    // the bench probes armed publishes on every tick so the measurement channel stays
    // tick-aligned. Clients draw the lever from this bank and nothing else, so a lever at
    // rest publishes nothing. Discrete state changes still sync immediately.
    protected void SyncThrottle(float dt)
    {
        // Server-only (gated by the caller): refresh the presentation net-input fields,
        // then SetSynchDirty below publishes one coherent bank.
        m_CollectiveNet = m_Inputs.m_Collective;
        m_RecoverActiveNet = m_State == LFHeliState.EMERGENCY_RECOVERY || m_Inputs.m_Recover;

        bool flightSolveCadence = m_State == LFHeliState.FLIGHT || m_State == LFHeliState.SPIKE || m_State == LFHeliState.EMERGENCY_RECOVERY;
        float hz = m_Tuning.SyncHzIdle;
        float interval = 1.0;
        if (flightSolveCadence)
            hz = m_Tuning.SyncHzFlying;
        if (hz > 0)
            interval = 1.0 / hz;   // non-positive cadence falls back to a 1 s interval

        // The remainder of one cadence must not advance marks of the other: on a
        // cadence switch the new interval starts from zero.
        if (flightSolveCadence != m_SyncFlightCadenceLast)
        {
            m_SyncAccum = 0;
            m_SyncFlightCadenceLast = flightSolveCadence;
        }

        if (flightSolveCadence && m_FlightProbeEnabled)
        {
            // The per-tick measurement channel is a bench instrument; a normal
            // session does not pay for it.
            SetSynchDirty();
            m_SyncAccum = 0;
            m_SyncFireCount = m_SyncFireCount + 1;
        }
        else
        {
            m_SyncAccum = m_SyncAccum + dt;
            if (m_SyncAccum >= interval)
            {
                m_SyncAccum = m_SyncAccum - interval;
                if (m_RecoverActiveNet != m_RecoverActiveSent || Math.AbsFloat(m_CollectiveNet - m_CollectiveSent) >= COLLECTIVE_NET_STEP)
                {
                    SetSynchDirty();
                    m_CollectiveSent = m_CollectiveNet;
                    m_RecoverActiveSent = m_RecoverActiveNet;
                    m_SyncFireCount = m_SyncFireCount + 1;
                }
            }
            if (m_SyncAccum > interval)
                m_SyncAccum = interval;   // bound the remainder when ticks are slower than the target
        }

        m_SyncWindowAccum = m_SyncWindowAccum + dt;
        if (m_SyncWindowAccum >= 1.0)
        {
            DbgLog("sync cadence ~" + m_SyncFireCount.ToString() + " Hz (state " + m_State.ToString() + ")");
            m_SyncFireCount = 0;
            m_SyncWindowAccum = 0;
        }
    }

    // FSM mutation is server-only under SF-8. Discrete transitions publish the
    // frozen presentation bank through SetSynchDirty.
    protected void SetHeliState(int newState, bool quiet = false)
    {
        bool leavingForceFlight;

        if (m_State == newState)
            return;
        leavingForceFlight = (m_State == LFHeliState.FLIGHT || m_State == LFHeliState.EMERGENCY_RECOVERY);
        leavingForceFlight = leavingForceFlight && (newState != LFHeliState.FLIGHT && newState != LFHeliState.EMERGENCY_RECOVERY);
        m_State = newState;
        if (newState != LFHeliState.FLIGHT)
            ForceSpikeServerAbort("state");
        if (newState == LFHeliState.GROUND_READY || newState == LFHeliState.SPOOLING)
            InvalidateAuthChannel();
        m_LiftoffTicks = 0;
        m_TouchdownTicks = 0;
        m_ContactTouchdownTicks = 0;
        // Server landing oracle re-arms whenever the heli returns to an airborne
        // state, so every landing emits its own settled line.
        if (newState == LFHeliState.FLIGHT || newState == LFHeliState.EMERGENCY_RECOVERY)
        {
            m_OracleHoldS = 0;
            m_OracleEmitted = false;
        }
        // FIX-B3/B4: clear force fail-safe and clamp time budgets when leaving flight.
        if (leavingForceFlight)
        {
            m_ForceClampAborted = false;
            m_ForceClampAbortClearAccumS = 0;
            ResetForceClampStreaks();
            // Drop ALWAYS_ACTIVE so the body may sleep on the ground (FIX-B5).
            dBodyActive(this, ActiveState.ACTIVE);
        }
        if (newState == LFHeliState.PARKED || newState == LFHeliState.SPOOLING || newState == LFHeliState.GROUND_READY || newState == LFHeliState.CRASHED)
            m_FlightAirborne = false;
        if (newState == LFHeliState.PARKED || newState == LFHeliState.SPOOLING || newState == LFHeliState.GROUND_READY || newState == LFHeliState.EMERGENCY_RECOVERY || newState == LFHeliState.CRASHED)
            ResetCollectiveLevel();
        if (GetGame().IsServer())
            SetSynchDirty();
        // Storage restore must not emit the "state -> 5" trace, which the bench parser counts as a live crash.
        if (!quiet)
            DbgLog("state -> " + newState.ToString() + " side=" + GetGame().IsServer().ToString());
    }

    // Transition-only formatter for the compact water-contact log contract.
    protected string FormatWaterSpeed(float speed)
    {
        int hundredths = Math.Round(speed * 100.0);
        int whole = hundredths / 100;
        int fraction = hundredths % 100;
        string fractionText = fraction.ToString();
        if (fraction < 10)
            fractionText = "0" + fractionText;
        return whole.ToString() + "." + fractionText;
    }

    // DIAG: one-shot wheel-slot, mounted-wheel and contact census on server and owner.
    protected void LogWheelCensus()
    {
        if (!m_FlightProbeEnabled)
            return;
        int slots = WheelCount();
        int mounted = WheelCountPresent();
        int sampleCount = slots;
        if (sampleCount > 4)
            sampleCount = 4;

        string contact = "";
        string entities = "";
        int i;
        for (i = 0; i < sampleCount; i++)
        {
            if (i > 0)
            {
                contact = contact + ",";
                entities = entities + ",";
            }
            contact = contact + WheelHasContact(i).ToString();
            if (WheelGetEntity(i) != null)
                entities = entities + "1";
            else
                entities = entities + "0";
        }

        string side = "C";
        if (GetGame().IsServer())
            side = "S";

        string line = "[LFHELI-WHEELS] side=" + side + " type=" + GetType();
        line = line + " slots=" + slots.ToString() + " mounted=" + mounted.ToString();
        line = line + " contact=" + contact + " ent=" + entities;
        Print(line);
    }

    // DIAG (remove before release): front B. The exit side is placed by proto native
    // GetOutVehicle (human.c:700), which takes NO arguments - it reads the HumanCommandVehicle
    // state fixed at get-in, whose only per-seat term is GetSeatAnimationType. Dump the seat
    // geometry the engine actually resolved, so a wrong side can be told apart from a memory
    // point that never resolved (CrewEntry returning the origin) and from a phantom seat bank
    // (CrewSize 4 instead of 2, via the Crew block inherited from the Niva).
    protected void LogCrewGeometry()
    {
        if (!m_FlightProbeEnabled)
            return;
        int seats = CrewSize();                      // transport.c:112
        Print("[LFHELI-CREW] crewSize=" + seats.ToString() + " localIdx=" + CrewMemberIndex(CrewMember(0)).ToString());
        int i;
        vector entryPos;
        vector entryDir;
        string crewLine;
        for (i = 0; i < seats; i++)
        {
            CrewEntry(i, entryPos, entryDir);        // transport.c:131 (proto, callable)
            crewLine = "[LFHELI-CREW] seat=" + i.ToString() + " animType=" + GetSeatAnimationType(i).ToString();
            crewLine = crewLine + " entryPos=" + entryPos.ToString() + " entryDir=" + entryDir.ToString();
            crewLine = crewLine + " doorFree=" + IsAreaAtDoorFree(i).ToString() + " canGetThrough=" + CrewCanGetThrough(i).ToString();
            Print(crewLine);
        }
    }

    protected void DbgLog(string msg)
    {
        if (!m_Tuning || m_Tuning.DebugLog < 1)
            return;
        // t= is the local GetTickTime (per-process clock). Script log lines carry no
        // wall-clock, so the desync analysis calibrates the server<->owner clock
        // offset from paired handshake lines (PUSH/ACK, ENABLE) that both carry t=.
        string line = "[LFHELI-DBG] t=" + GetGame().GetTickTime().ToString() + " " + msg;
        Print(line);
    }
}

// Phase-1 flyable placeholder. The config class LFHeli_Placeholder inherits
// OffroadHatchback (model/simulation); this script class must exist so the
// config binds to LFHeli_Base's flight behaviour rather than walking up to the
// OffroadHatchback script class (plan 4-W4).
class LFHeli_Placeholder extends LFHeli_Base
{
}

#ifdef DIAG
// DIAGNOSTIC wheel-mounted cell. The same-named config/script pair is required
// because LFHeli_Base owns the only OnDebugSpawn override; without this binding,
// every diagnostic cell would resolve to identical spawn behavior.
class LFHeli_OH1_W extends LFHeli_Placeholder
{
    override void OnDebugSpawn()
    {
        if (m_State == LFHeliState.CRASHED)
            return;
        super.OnDebugSpawn();
        GetInventory().CreateAttachment("HatchbackWheel");
        GetInventory().CreateAttachment("HatchbackWheel");
        GetInventory().CreateAttachment("HatchbackWheel");
        GetInventory().CreateAttachment("HatchbackWheel");
    }
}
#endif

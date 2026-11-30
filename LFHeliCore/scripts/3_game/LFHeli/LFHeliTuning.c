// ============================================================================
// LFHeliTuning - typed, server-side flight/spike tuning for LFHeli.
//
// Named fields + ConfigVersion (RFFS HeliConfig style, helicopters.md; not the
// SIB positional map). Persisted at $profile:LFHeli\<classname>.json,
// auto-created from defaults and version-migrated on load. JSON keys are the
// public field names, kept prefix-free so the file stays human-editable (the
// standard DayZ config-DTO convention); the runtime-only precomputed value uses
// the m_ prefix and is excluded from the file with [NonSerialized()].
//
// Server-only: LoadOrCreate and the flight tick run on the server (SC-015); the
// client never loads this. Layer 3_game (pure data, no world context).
//
// K_PER_SEC channels are precomputed once here so the tick applies
// Math.Pow(K_PER_SEC, dt) for dt-invariant smoothing. The exponential helper is unavailable
// (R22-001); K = Math.Pow(Math.EULER, -1/TAU) uses the verified primitives
// (enmath.c:11 EULER, :183 Pow; vanilla precedent Pow(EULER,-mean) at :710).
// ============================================================================

class LFHeliTuningData
{
    // Config store constants.
    static const int CONFIG_VERSION = 12;
    static const string PROFILE_DIR = "$profile:LFHeli";
    // Time constant of the fail-closed ease-to-neutral input filter (s). Kept as
    // an engineering constant, not a per-server JSON knob in v1.
    static const float INPUT_NEUTRAL_TAU = 0.25;
    // FLIR pan schema defaults (v10). Shared with the client FLIR session so the
    // JSON knobs and the runtime fallback stay on the same numbers.
    static const float FLIR_PAN_YAW_LIMIT_DEG = 90.0;
    static const float FLIR_PAN_PITCH_LIMIT_DEG = 45.0;
    static const float FLIR_PAN_SPEED_DEG_S = 30.0;

    // Persisted fields (session-1 set).
    int   ConfigVersion;
    int   DebugLog;             // >= 1 = emit [LFHELI-DBG] traces
    int   ClientPresentMode;    // 0..3: pump/wake presentation A/B mode
    float DtMax;               // reject a tick dt above this (s)
    float SyncHzFlying;        // net-sync cadence while flying/spiking (Hz)
    float SyncHzIdle;          // net-sync cadence while grounded/idle (Hz)
    int   SpikeMode;           // 0 = off, 1 = run the W0 spike harness
    float SpikeStartDelayS;    // delay from EEInit to PARKED->SPIKE (s)
    float SpikeDurationS;      // spike run length before the soft stop (s)
    float SpikeAmpVertM;       // vertical sinusoid amplitude (m)
    float SpikePeriodS;        // vertical sinusoid period (s)
    float SpikeCircleRadiusM;  // horizontal circle radius (m)
    float SpikeCircleSpeedMps; // horizontal circle tangential speed (m/s)
    int   ForceSpikeMode;      // 0 = off, 1 = ForceSpike E diagnostic armed (Recover key = lateral force pulse)

    // W2 - vertical / collective.
    float HoverLiftBase;         // base rotor lift at neutral collective; 9.80 nearly balances GRAVITY(9.81)
    float CollectiveAuthority;
    float DragTauVertS;

    // W2 - cyclic / attitude.
    float CyclicRateMaxDegS;
    float TauAngularS;              // Deprecated JSON compatibility field; no new consumers.
    float TauAngularAttackS;
    float TauAngularReleaseS;
    float DragTauHorizS;

    // W2 - anti-torque / yaw.
    float YawRateMaxDegS;
    float TorqueCouplingDegS;
    float WeathervaneMinSpeedMps;
    float WeathervaneRampMps;
    float WeathervaneTauS;

    // W2 - translational lift + ground effect.
    float EtlMinSpeedMps;
    float EtlFullSpeedMps;
    float EtlLiftBonus;
    float GroundEffectCeilM;
    float GroundEffectBonus;

    // W3 - envelope protection + recover.
    float StabSoftDeg;
    float StabHardDeg;
    float StabAttenMax;
    float StabRateMaxDegS;
    float RecoverClimbMps;
    float RecoverVelTauS;
    float RecoverTrackZeta;       // dimensionless damping ratio, recover attitude only
    float RecoverTrackOmegaNRadS; // natural frequency (rad/s), recover attitude only
    float NormalRollTrackZeta;       // dimensionless damping ratio, released AutoHover roll only
    float NormalRollTrackOmegaNRadS; // natural frequency (rad/s), released AutoHover roll only

    // X.6 state-machine thresholds. [DESIGN] batch #2 tunes.
    float LiftoffCollective;
    float LiftoffAglM;
    int   LiftoffHoldTicks;
    float TouchdownAglM;
    float TouchdownVyMaxMps;
    int   TouchdownHoldTicks;
    float UncrewedRecoveryAglM;
    float RecoverLevelDeg;
    float RecoverParkDescentMps;

    // Server-only water impact threshold. Serialized for crash handling; not sent to the owner.
    float WaterCrashSpeedMps;

    // D3-2 / D3-3 force-commit knobs (schema v9). Defaults keep the kinematic
    // path; flags are live-toggleable for the flight A/B without rebuild.
    int   VerticalForceMode;         // 0 = kinematic Y, 1 = vertical force commit
    int   AttitudeForceMode;         // 0 = kinematic attitude, 1 = force+torque (implies vertical)

    float VertForceMaxAccel;         // |F_y/m| clamp (m/s^2)
    int   VertForceClampAbortTicks;  // consecutive clamp hits before kinematic fail-safe
    float AttitudePGainPerS2;        // PD proportional gain on attitude error (1/s^2)
    float AttitudeDGainPerS;         // PD derivative gain on world omega (1/s)
    float AttitudeAlphaMaxRadS2;     // |alpha_cmd| clamp (rad/s^2)
    float YawResponseTauScale;       // yaw attack/release tau multiplier vs cyclic

    // F1 feel-expansion knobs (schema v11).
    int   AutoHoverMode;              // 0 = hold attitude, 1 = AutoHover on released cyclic axis
    float KTiltDegPerMps;             // target attitude degrees per residual horizontal m/s
    float AutoHoverMaxTiltDeg;        // maximum AutoHover braking target (deg)
    float AutoHoverVelDeadbandMps;    // residual speed below which AutoHover correction is off
    int   TurnCoordMode;              // 0 = off, 1 = coordinate yaw from commanded roll input
    float TurnCoordGain;              // yaw deg/s per commanded roll degree
    float CollectiveRampLevelsPerSec; // continuous 0..20 collective ramp speed
    float AttitudeRateDampK;          // reserved D-83 field; existing rate loop supplies damping

    // Feel correction knobs (schema v12).
    int   CollectiveMode;                   // 1 = latch legacy, 2 = momentary decay on release
    float CollectiveReleaseTargetLevel;     // released target on the continuous 0..20 scale
    float CollectiveReleaseDecayTauS;       // released collective decay time constant (s)
    int   AutoHoverPitchAxis;                // 0 = attitude hold, 1 = legacy velocity braking

    // FLIR pan knobs (schema v10). The authority sends its values to the client in
    // the enter-result RPC: the live profile ones, or the constants above when it has
    // no tuning loaded. The client starts from those same constants and adopts each
    // value it receives.
    float FlirPanYawLimitDeg;        // +/- yaw offset from heli nose (deg)
    float FlirPanPitchLimitDeg;      // +/- pitch offset from heli attitude (deg)
    float FlirPanSpeedDegS;          // WASD pan rate (deg/s)

    // Runtime-only, precomputed at load; never serialized.
    [NonSerialized()] float m_InputNeutralKPerSec;
    [NonSerialized()] float m_AngularKPerSec;
    [NonSerialized()] float m_AngularAttackKPerSec;
    [NonSerialized()] float m_AngularReleaseKPerSec;
    [NonSerialized()] float m_DragHorizKPerSec;
    [NonSerialized()] float m_DragVertKPerSec;
    [NonSerialized()] float m_WeathervaneKPerSec;
    [NonSerialized()] float m_RecoverVelKPerSec;
    [NonSerialized()] float m_CollectiveReleaseKPerSec;
    [NonSerialized()] float m_StabInvMargin;
    [NonSerialized()] bool  m_ValidationAdjusted;
    // True when this instance is the defaults-in-memory fallback of an unreadable
    // file, with the loader's error text: a cached fallback must keep saying so.
    [NonSerialized()] bool  m_LoadFallback;
    [NonSerialized()] string m_LoadFallbackErr;

    // Non-DIAG load cache: one validated instance per class for the whole
    // session, so N helis of a class read and validate the JSON once. The
    // server restart is the intended invalidation; DIAG builds keep reloading
    // per spawn so a hand-edit is picked up without a rebuild.
    protected static ref map<string, ref LFHeliTuningData> s_LoadedByClass;

    void LFHeliTuningData()
    {
        SetDefaults();
    }

    // Envelope-representative spike defaults (R22-007): circle 30 m @ 12 m/s
    // ~= 43 km/h (SC-003 scale) with ~23 deg/s heading rate; vertical 5 m / 8 s
    // -> ~3.9 m/s peak vertical rate (SC-002 scale).
    void SetDefaults()
    {
        ConfigVersion       = CONFIG_VERSION;
        DebugLog            = 0;
        ClientPresentMode   = 0;
        DtMax               = 0.1;
        SyncHzFlying        = 30;
        SyncHzIdle          = 10;
        SpikeMode           = 0;
        SpikeStartDelayS    = 20;
        SpikeDurationS      = 60;
        SpikeAmpVertM       = 5;
        SpikePeriodS        = 8;
        SpikeCircleRadiusM  = 30;
        SpikeCircleSpeedMps = 12;
        ForceSpikeMode      = 0;

        SetW2W3Defaults();
        SetX6Defaults();
        TauAngularAttackS = 0.55;
        TauAngularReleaseS = 0.45;
        WaterCrashSpeedMps = 9.0;
        SetD32D33Defaults();
        SetFlirPanDefaults();
    }

    // FLIR pan defaults (schema v10). Reused by construction and v9 -> v10 migration.
    protected void SetFlirPanDefaults()
    {
        FlirPanYawLimitDeg   = FLIR_PAN_YAW_LIMIT_DEG;
        FlirPanPitchLimitDeg = FLIR_PAN_PITCH_LIMIT_DEG;
        FlirPanSpeedDegS     = FLIR_PAN_SPEED_DEG_S;
    }

    // W2/W3 defaults transcribed from LFHeli_dev/data/tuning_candidate_w2.json.
    // Reused by construction and the explicit ConfigVersion 1 -> 2 migration.
    protected void SetW2W3Defaults()
    {
        HoverLiftBase          = 9.80;  // neutral level 10 nearly balances GRAVITY(9.81)
        CollectiveAuthority    = 4.5;   // weight-model authority (was 6.0 hover-trim); collective +1 climbs ~+7 m/s
        DragTauVertS           = 2.6;
        CyclicRateMaxDegS      = 38.0;
        TauAngularS            = 0.30;
        DragTauHorizS          = 2.6;   // isotropic drag (== DragTauVertS): redirected thrust responds the same H and V (rework v2)
        YawRateMaxDegS         = 22.0;  // D3 F1: code default 55 -> 22 (mission JSON may still hand-tune)
        TorqueCouplingDegS     = 0.0;   // 0 = no rotor-torque yaw coupling; a collective climb induces no heading drift
        WeathervaneMinSpeedMps = 5.0;
        WeathervaneRampMps     = 5.0;
        WeathervaneTauS        = 2.0;
        EtlMinSpeedMps         = 2.0;
        EtlFullSpeedMps        = 12.0;
        EtlLiftBonus           = 0.12;
        GroundEffectCeilM      = 4.0;
        GroundEffectBonus      = 0.15;
        StabSoftDeg            = 25.0;
        StabHardDeg            = 45.0;
        StabAttenMax           = 0.85;
        StabRateMaxDegS        = 45.0;
        RecoverClimbMps          = 1.5;
        RecoverVelTauS           = 0.55;
        RecoverTrackZeta         = 1.10;
        RecoverTrackOmegaNRadS   = 3.50;
        NormalRollTrackZeta      = 1.10;
        NormalRollTrackOmegaNRadS = 3.50;
    }

    // X.6 transition defaults. [DESIGN] batch #2 tunes.
    protected void SetX6Defaults()
    {
        LiftoffCollective      = 0.15;
        LiftoffAglM            = 0.5;
        LiftoffHoldTicks       = 8;
        TouchdownAglM          = 0.4;
        TouchdownVyMaxMps      = 1.0;
        TouchdownHoldTicks     = 2;
        UncrewedRecoveryAglM   = 0.5;
        RecoverLevelDeg        = 3.0;
        RecoverParkDescentMps  = 0.5;
    }

    // D3-2/D3-3 force-commit + feel defaults (schemas v11-v12).
    protected void SetD32D33Defaults()
    {
        AutoHoverMode             = 1;
        KTiltDegPerMps            = 2.0;
        AutoHoverMaxTiltDeg       = 6.0;
        AutoHoverVelDeadbandMps   = 0.5;
        TurnCoordMode             = 1;
        TurnCoordGain             = 0.5;
        CollectiveRampLevelsPerSec = 5.0;
        AttitudeRateDampK         = 0.0;
        CollectiveMode               = 2;
        CollectiveReleaseTargetLevel = 8.8;
        CollectiveReleaseDecayTauS   = 1.5;
        AutoHoverPitchAxis            = 0;
        VerticalForceMode        = 0;
        AttitudeForceMode        = 0;
        // m2: attitude full-F headroom; was 25 with only ~0.9 m/s2 margin.
        VertForceMaxAccel        = 35.0;
        // Interpreted as time budget at 50 Hz (40 * 0.02 = 0.8 s) — see commit.
        VertForceClampAbortTicks = 40;
        // AttitudePGainPerS2 retained for JSON/RPC compatibility; the attitude
        // commit is a RATE loop driven by AttitudeDGainPerS (FIX-B1).
        AttitudePGainPerS2       = 9.0;
        AttitudeDGainPerS        = 8.0;  // rate-loop gain on (omega_cmd - omega)
        AttitudeAlphaMaxRadS2    = 1.6;
        YawResponseTauScale      = 1.4;
    }

    // Clamp every protection, recover, decay, speed, radius, and X.6 threshold
    // before Precompute. Each adjustment emits one DbgLog line.
    protected bool ValidateSemantic()
    {
        m_ValidationAdjusted = false;

        if (ClientPresentMode < 0 || ClientPresentMode > 3)
        {
            ClientPresentMode = 0;
            m_ValidationAdjusted = true;
            DbgLog("clamp ClientPresentMode -> 0");
        }

        if (ForceSpikeMode < 0 || ForceSpikeMode > 1)
        {
            ForceSpikeMode = 0;
            m_ValidationAdjusted = true;
            DbgLog("clamp ForceSpikeMode -> 0");
        }


        if (VerticalForceMode < 0 || VerticalForceMode > 1)
        {
            VerticalForceMode = 0;
            m_ValidationAdjusted = true;
            DbgLog("clamp VerticalForceMode -> 0");
        }
        if (AttitudeForceMode < 0 || AttitudeForceMode > 1)
        {
            AttitudeForceMode = 0;
            m_ValidationAdjusted = true;
            DbgLog("clamp AttitudeForceMode -> 0");
        }
        if (AutoHoverMode < 0 || AutoHoverMode > 1)
        {
            AutoHoverMode = 1;
            m_ValidationAdjusted = true;
            DbgLog("clamp AutoHoverMode -> 1");
        }
        KTiltDegPerMps = ClampRangeValue("KTiltDegPerMps", KTiltDegPerMps, 0.5, 6.0, 2.0);
        AutoHoverMaxTiltDeg = ClampRangeValue("AutoHoverMaxTiltDeg", AutoHoverMaxTiltDeg, 5.0, 25.0, 6.0);
        AutoHoverVelDeadbandMps = ClampRangeValue("AutoHoverVelDeadbandMps", AutoHoverVelDeadbandMps, 0.05, 2.0, 0.5);
        if (TurnCoordMode < 0 || TurnCoordMode > 1)
        {
            TurnCoordMode = 1;
            m_ValidationAdjusted = true;
            DbgLog("clamp TurnCoordMode -> 1");
        }
        TurnCoordGain = ClampRangeValue("TurnCoordGain", TurnCoordGain, 0.0, 2.0, 0.5);
        CollectiveRampLevelsPerSec = ClampRangeValue("CollectiveRampLevelsPerSec", CollectiveRampLevelsPerSec, 1.0, 10.0, 5.0);
        AttitudeRateDampK = ClampRangeValue("AttitudeRateDampK", AttitudeRateDampK, 0.0, 1.0, 0.0);
        if (CollectiveMode < 1 || CollectiveMode > 2)
        {
            CollectiveMode = 2;
            m_ValidationAdjusted = true;
            DbgLog("clamp CollectiveMode -> 2");
        }
        CollectiveReleaseTargetLevel = ClampRangeValue("CollectiveReleaseTargetLevel", CollectiveReleaseTargetLevel, 0.0, 10.0, 8.8);
        CollectiveReleaseDecayTauS = ClampRangeValue("CollectiveReleaseDecayTauS", CollectiveReleaseDecayTauS, 0.2, 10.0, 1.5);
        if (AutoHoverPitchAxis < 0 || AutoHoverPitchAxis > 1)
        {
            AutoHoverPitchAxis = 0;
            m_ValidationAdjusted = true;
            DbgLog("clamp AutoHoverPitchAxis -> 0");
        }
        VertForceMaxAccel = ClampMinValue("VertForceMaxAccel", VertForceMaxAccel, 0.1, 35.0);
        VertForceClampAbortTicks = ClampIntMinValue("VertForceClampAbortTicks", VertForceClampAbortTicks, 1, 40);
        AttitudePGainPerS2 = ClampMinValue("AttitudePGainPerS2", AttitudePGainPerS2, 0.0, 9.0);
        AttitudeDGainPerS = ClampRangeValue("AttitudeDGainPerS", AttitudeDGainPerS, 0.1, 100.0, 8.0);   // zero gain stalls the recover track loop every tick
        AttitudeAlphaMaxRadS2 = ClampMinValue("AttitudeAlphaMaxRadS2", AttitudeAlphaMaxRadS2, 0.01, 1.6);
        YawResponseTauScale = ClampMinValue("YawResponseTauScale", YawResponseTauScale, 0.1, 1.4);

        FlirPanYawLimitDeg = ClampMinValue("FlirPanYawLimitDeg", FlirPanYawLimitDeg, 1.0, FLIR_PAN_YAW_LIMIT_DEG);
        FlirPanPitchLimitDeg = ClampMinValue("FlirPanPitchLimitDeg", FlirPanPitchLimitDeg, 1.0, FLIR_PAN_PITCH_LIMIT_DEG);
        FlirPanSpeedDegS = ClampMinValue("FlirPanSpeedDegS", FlirPanSpeedDegS, 1.0, FLIR_PAN_SPEED_DEG_S);

        // Hard caps for the pan cone: 90 deg of pitch makes the camera direction
        // collinear with the up vector of the heli that the camera matrix uses, and it degenerates.
        if (FlirPanYawLimitDeg > 180.0)
        {
            FlirPanYawLimitDeg = 180.0;
            m_ValidationAdjusted = true;
            DbgLog("clamp FlirPanYawLimitDeg -> " + FlirPanYawLimitDeg.ToString());
        }
        if (FlirPanPitchLimitDeg > 89.0)
        {
            FlirPanPitchLimitDeg = 89.0;
            m_ValidationAdjusted = true;
            DbgLog("clamp FlirPanPitchLimitDeg -> " + FlirPanPitchLimitDeg.ToString());
        }

        StabAttenMax = ClampRangeValue("StabAttenMax", StabAttenMax, 0.0, 1.0, 0.85);
        StabRateMaxDegS = ClampMinValue("StabRateMaxDegS", StabRateMaxDegS, 0.0, 45.0);
        CyclicRateMaxDegS = ClampMinValue("CyclicRateMaxDegS", CyclicRateMaxDegS, 0.0, 38.0);
        YawRateMaxDegS = ClampMinValue("YawRateMaxDegS", YawRateMaxDegS, 0.0, 22.0);
        RecoverClimbMps = ClampMinValue("RecoverClimbMps", RecoverClimbMps, 0.0, 1.5);
        HoverLiftBase = ClampRangeValue("HoverLiftBase", HoverLiftBase, 0.0, 9.81, 9.80);   // neutral level 10 remains just below the gravity balance point
        CollectiveAuthority = ClampMinValue("CollectiveAuthority", CollectiveAuthority, 0.0, 4.5);
        EtlLiftBonus = ClampMinValue("EtlLiftBonus", EtlLiftBonus, 0.0, 0.12);
        GroundEffectBonus = ClampMinValue("GroundEffectBonus", GroundEffectBonus, 0.0, 0.15);

        TauAngularS = ClampMinValue("TauAngularS", TauAngularS, 0.01, 0.30);
        TauAngularAttackS = ClampMinValue("TauAngularAttackS", TauAngularAttackS, 0.01, 0.55);
        TauAngularReleaseS = ClampMinValue("TauAngularReleaseS", TauAngularReleaseS, 0.01, 0.45);
        DragTauHorizS = ClampMinValue("DragTauHorizS", DragTauHorizS, 0.01, 5.0);
        DragTauVertS = ClampMinValue("DragTauVertS", DragTauVertS, 0.01, 2.6);
        WeathervaneTauS = ClampMinValue("WeathervaneTauS", WeathervaneTauS, 0.01, 2.0);
        RecoverVelTauS = ClampMinValue("RecoverVelTauS", RecoverVelTauS, 0.01, 0.55);
        RecoverTrackZeta = ClampRangeValue("RecoverTrackZeta", RecoverTrackZeta, 1.0, 1.2, 1.10);
        RecoverTrackOmegaNRadS = ClampRangeValue("RecoverTrackOmegaNRadS", RecoverTrackOmegaNRadS, 0.1, 20.0, 3.50);
        NormalRollTrackZeta = ClampRangeValue("NormalRollTrackZeta", NormalRollTrackZeta, 1.0, 1.2, 1.10);
        NormalRollTrackOmegaNRadS = ClampRangeValue("NormalRollTrackOmegaNRadS", NormalRollTrackOmegaNRadS, 0.1, 20.0, 3.50);
        DtMax = ClampRangeValue("DtMax", DtMax, 0.01, 0.2, 0.1);   // a large dt starves the rate loops of updates

        StabSoftDeg = ClampMinValue("StabSoftDeg", StabSoftDeg, 0.0, 25.0);
        StabHardDeg = ClampMinValue("StabHardDeg", StabHardDeg, 0.0, 45.0);
        if (StabHardDeg <= StabSoftDeg)
        {
            StabHardDeg = StabSoftDeg + 1.0;
            m_ValidationAdjusted = true;
            DbgLog("clamp StabHardDeg -> " + StabHardDeg.ToString());
        }

        WeathervaneMinSpeedMps = ClampMinValue("WeathervaneMinSpeedMps", WeathervaneMinSpeedMps, 0.0, 5.0);
        WeathervaneRampMps = ClampMinValue("WeathervaneRampMps", WeathervaneRampMps, 0.0, 5.0);
        EtlMinSpeedMps = ClampMinValue("EtlMinSpeedMps", EtlMinSpeedMps, 0.0, 2.0);
        EtlFullSpeedMps = ClampMinValue("EtlFullSpeedMps", EtlFullSpeedMps, 0.0, 12.0);
        GroundEffectCeilM = ClampMinValue("GroundEffectCeilM", GroundEffectCeilM, 0.0, 4.0);
        SpikeAmpVertM = ClampMinValue("SpikeAmpVertM", SpikeAmpVertM, 0.0, 5.0);
        SpikeCircleRadiusM = ClampMinValue("SpikeCircleRadiusM", SpikeCircleRadiusM, 0.0, 30.0);
        SpikeCircleSpeedMps = ClampMinValue("SpikeCircleSpeedMps", SpikeCircleSpeedMps, 0.0, 12.0);

        LiftoffCollective = ClampRangeValue("LiftoffCollective", LiftoffCollective, 0.0, 0.95, 0.15);   // the collective never exceeds 1.0, so 1.0 blocks liftoff
        LiftoffAglM = ClampMinValue("LiftoffAglM", LiftoffAglM, 0.0, 0.5);
        LiftoffHoldTicks = ClampIntMinValue("LiftoffHoldTicks", LiftoffHoldTicks, 1, 8);
        TouchdownAglM = ClampMinValue("TouchdownAglM", TouchdownAglM, 0.0, 0.4);
        TouchdownVyMaxMps = ClampMinValue("TouchdownVyMaxMps", TouchdownVyMaxMps, 0.0, 1.0);
        TouchdownHoldTicks = ClampIntMinValue("TouchdownHoldTicks", TouchdownHoldTicks, 2, 2);
        UncrewedRecoveryAglM = ClampMinValue("UncrewedRecoveryAglM", UncrewedRecoveryAglM, 0.0, 0.5);
        RecoverLevelDeg = ClampRangeValue("RecoverLevelDeg", RecoverLevelDeg, 0.5, 45.0, 3.0);   // zero can never satisfy the strict level check on exit
        RecoverParkDescentMps = ClampMinValue("RecoverParkDescentMps", RecoverParkDescentMps, 0.0, 0.5);
        WaterCrashSpeedMps = ClampMinValue("WaterCrashSpeedMps", WaterCrashSpeedMps, 0.0, 9.0);

        return m_ValidationAdjusted;
    }

    protected float ClampMinValue(string name, float value, float minimum, float fallback)
    {
        float adjusted = value;
        if (!IsFiniteScalar(value))
            adjusted = fallback;
        else if (value < minimum)
            adjusted = minimum;
        if (adjusted != value)
        {
            m_ValidationAdjusted = true;
            DbgLog("clamp " + name + " -> " + adjusted.ToString());
        }
        return adjusted;
    }

    protected float ClampRangeValue(string name, float value, float minimum, float maximum, float fallback)
    {
        float adjusted = value;
        if (!IsFiniteScalar(value))
            adjusted = fallback;
        else
            adjusted = Math.Clamp(value, minimum, maximum);
        if (adjusted != value)
        {
            m_ValidationAdjusted = true;
            DbgLog("clamp " + name + " -> " + adjusted.ToString());
        }
        return adjusted;
    }

    protected int ClampIntMinValue(string name, int value, int minimum, int fallback)
    {
        int adjusted = value;
        if (value < minimum)
            adjusted = minimum;
        if (adjusted != value)
        {
            m_ValidationAdjusted = true;
            DbgLog("clamp " + name + " -> " + adjusted.ToString());
        }
        return adjusted;
    }

    protected bool IsFiniteScalar(float value)
    {
        return value == value && value < float.MAX && value > float.LOWEST;
    }

    protected void DbgLog(string msg)
    {
        if (DebugLog >= 1)
            Print("[LFHELI-DBG] tuning " + msg);
    }

    // Precompute every per-channel dt-invariant decay base once at load.
    void Precompute()
    {
        m_InputNeutralKPerSec = Math.Pow(Math.EULER, -1.0 / INPUT_NEUTRAL_TAU);
        m_AngularKPerSec        = ComputeKPerSec(TauAngularS);
        m_AngularAttackKPerSec  = ComputeKPerSec(TauAngularAttackS);
        m_AngularReleaseKPerSec = ComputeKPerSec(TauAngularReleaseS);
        m_DragHorizKPerSec       = ComputeKPerSec(DragTauHorizS);
        m_DragVertKPerSec     = ComputeKPerSec(DragTauVertS);
        m_WeathervaneKPerSec  = ComputeKPerSec(WeathervaneTauS);
        m_RecoverVelKPerSec          = ComputeKPerSec(RecoverVelTauS);
        m_CollectiveReleaseKPerSec   = ComputeKPerSec(CollectiveReleaseDecayTauS);

        float margin = StabHardDeg - StabSoftDeg;
        m_StabInvMargin = 0;
        if (margin > 0)
            m_StabInvMargin = 1.0 / margin;
    }

    // Mirrors flight_sim_ref.py:k_per_sec. Invalid hand-edited taus fail closed.
    protected float ComputeKPerSec(float tau)
    {
        if (tau <= 0)
            return 0;
        return Math.Pow(Math.EULER, -1.0 / tau);
    }

    // Emit the unconditional per-class tuning-load marker. Shared by the cached
    // and the freshly loaded paths so the text stays byte-identical: the offline
    // batch runner parses it to confirm which tuning each heli loaded. "loaded"
    // means the file was read (or created on first run); "fallback" means it was
    // not, so the tuning in force is not the one in the JSON.
    protected static void PrintLoadMarker(string classname, LFHeliTuningData data)
    {
        if (data.m_LoadFallback)
            Print(string.Format("[LFHELI-TUNING] fallback %1 reason=unreadable file kept, defaults in memory: %2", classname, data.m_LoadFallbackErr));
        else
            Print(string.Format("[LFHELI-TUNING] loaded %1 v%2 SpikeStartDelayS=%3", classname, data.ConfigVersion, data.SpikeStartDelayS));
    }

    // Load $profile:LFHeli\<classname>.json, creating it from defaults when
    // absent and migrating it forward when its ConfigVersion is older. Never
    // throws on a parse error: falls back to defaults so a bad hand-edit cannot
    // brick the server. Server-only (caller gates on IsServer).
    // Hand-tuned values present in the JSON are preserved; only missing schema
    // fields receive defaults (R21-F1).
    static LFHeliTuningData LoadOrCreate(string classname)
    {
#ifndef DIAG
        // Same class already loaded this session: reuse the validated instance
        // instead of re-reading the file, but keep the marker unconditional.
        if (s_LoadedByClass && s_LoadedByClass.Contains(classname))
        {
            LFHeliTuningData cached = s_LoadedByClass.Get(classname);
            PrintLoadMarker(classname, cached);
            return cached;
        }
#endif
        LFHeliTuningData data = new LFHeliTuningData();   // defaults pre-loaded
        string path = PROFILE_DIR + "\\" + classname + ".json";
        string backupV4Path = path + ".v4.bak";
        string backupV5Path = path + ".v5.bak";
        string backupV6Path = path + ".v6.bak";
        string backupV7Path = path + ".v7.bak";
        string backupV8Path = path + ".v8.bak";
        string backupV9Path = path + ".v9.bak";
        string backupV10Path = path + ".v10.bak";
        string backupV11Path = path + ".v11.bak";
        string err;
        bool needSave = false;
        bool canSave = true;
        bool unreadable = false;

        if (FileExist(path))
        {
            if (!JsonFileLoader<LFHeliTuningData>.LoadFile(path, data, err))
            {
                // The file exists but could not be parsed. Fly this session on
                // defaults but keep the owner's file untouched so the hand-edit
                // can be fixed instead of silently replaced by a save.
                data.SetDefaults();
                canSave = false;
                unreadable = true;
            }
            else
            {
                int loadedVersion = data.ConfigVersion;
                // FIX-m6: future schema must not be silently accepted (binary
                // rollback would amputate unknown fields on next save).
                if (loadedVersion > CONFIG_VERSION)
                {
                    string backupFuturePath = path + ".v" + loadedVersion.ToString() + ".bak";
                    if (!FileExist(backupFuturePath) && !CopyFile(path, backupFuturePath))
                        Print("[LFHELI-DBG] tuning future backup failed; keeping defaults without overwrite");
                    else
                        Print(string.Format("[LFHELI-DBG] tuning future version %1 > %2; defaults applied", loadedVersion, CONFIG_VERSION));
                    data.SetDefaults();
                    needSave = false;
                    canSave = false;
                }
                if (loadedVersion < 2)
                    data.SetW2W3Defaults();
                if (loadedVersion < 3)
                    data.SetX6Defaults();
                if (loadedVersion < 4)
                {
                    // Weight-lift model: add the new base-lift field and retune authority.
                    // Set ONLY these two - a full SetW2W3Defaults() here would wipe a v3
                    // file's hand-tuned Stab*/TorqueCoupling/etc. (R21-F1). CA is forced off
                    // the old 6.0 hover default onto the weight value (R21-F4).
                    data.HoverLiftBase = 9.80;
                    data.CollectiveAuthority = 4.5;
                }
                if (loadedVersion < 5)
                {
                    // Preserve the original v4 JSON before its first schema overwrite.
                    if (loadedVersion == 4 && !FileExist(backupV4Path) && !CopyFile(path, backupV4Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v4 backup failed; JSON overwrite skipped");
                    }
                    // Add only the v5 fields; preserve every hand-tuned legacy value.
                    data.TauAngularAttackS = 0.55;
                    data.TauAngularReleaseS = 0.45;
                    data.WaterCrashSpeedMps = 9.0;
                }
                if (loadedVersion < 6)
                {
                    // Preserve the original v5 JSON before adding the presentation mode.
                    if (loadedVersion == 5 && !FileExist(backupV5Path) && !CopyFile(path, backupV5Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v5 backup failed; JSON overwrite skipped");
                    }
                    data.ClientPresentMode = 0;
                }
                if (loadedVersion < 7)
                {
                    // Preserve the original v6 JSON before adding the force-spike gate.
                    if (loadedVersion == 6 && !FileExist(backupV6Path) && !CopyFile(path, backupV6Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v6 backup failed; JSON overwrite skipped");
                    }
                    data.ForceSpikeMode = 0;
                }
                if (loadedVersion < 8)
                {
                    // Preserve the original v7 JSON before the v8 migration reshaped it.
                    if (loadedVersion == 7 && !FileExist(backupV7Path) && !CopyFile(path, backupV7Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v7 backup failed; JSON overwrite skipped");
                    }
                }

                if (loadedVersion < 9)
                {
                    // Preserve the original v8 JSON before adding the D3-2/D3-3 knobs.
                    if (loadedVersion == 8 && !FileExist(backupV8Path) && !CopyFile(path, backupV8Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v8 backup failed; JSON overwrite skipped");
                    }
                    // Add only the v9 fields; preserve every hand-tuned legacy value
                    // (including YawRateMaxDegS already present in the live JSON).
                    data.VerticalForceMode = 0;
                    data.AttitudeForceMode = 0;
                    data.VertForceMaxAccel = 25.0;
                    data.VertForceClampAbortTicks = 40;
                    data.AttitudePGainPerS2 = 9.0;
                    data.AttitudeDGainPerS = 5.0;
                    data.AttitudeAlphaMaxRadS2 = 1.6;
                    data.YawResponseTauScale = 1.4;
                }
                if (loadedVersion < 10)
                {
                    // Preserve the original v9 JSON before adding the FLIR pan knobs.
                    if (loadedVersion == 9 && !FileExist(backupV9Path) && !CopyFile(path, backupV9Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v9 backup failed; JSON overwrite skipped");
                    }
                    // Add only the v10 fields; preserve every hand-tuned legacy value.
                    data.SetFlirPanDefaults();
                }
                if (loadedVersion < 11)
                {
                    // Preserve the original v10 JSON before adding the F1 feel fields.
                    if (loadedVersion == 10 && !FileExist(backupV10Path) && !CopyFile(path, backupV10Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v10 backup failed; JSON overwrite skipped");
                    }
                    // v10 legacy keys SelfLevelMode, SelfLevelTauS, PassiveDescentMode,
                    // PassiveLiftMps2 and PassiveDecayTauS are unknown in the v11 data
                    // class. JsonFileLoader maps current public fields and ignores unknown
                    // JSON keys; they are not copied into the new object.
                    data.AutoHoverMode = 1;
                    data.KTiltDegPerMps = 2.0;
                    data.AutoHoverMaxTiltDeg = 6.0;
                    data.AutoHoverVelDeadbandMps = 0.5;
                    data.TurnCoordMode = 1;
                    data.TurnCoordGain = 0.5;
                    data.CollectiveRampLevelsPerSec = 5.0;
                    data.AttitudeRateDampK = 0.0;
                }
                if (loadedVersion < 12)
                {
                    // Preserve the original v11 JSON before adding the feel correction fields.
                    if (loadedVersion == 11 && !FileExist(backupV11Path) && !CopyFile(path, backupV11Path))
                    {
                        canSave = false;
                        Print("[LFHELI-DBG] tuning v11 backup failed; JSON overwrite skipped");
                    }
                    // Add only the v12 fields; preserve every hand-tuned legacy value.
                    data.CollectiveMode = 2;
                    data.CollectiveReleaseTargetLevel = 8.8;
                    data.CollectiveReleaseDecayTauS = 1.5;
                    data.AutoHoverPitchAxis = 0;
                }
                if (loadedVersion < CONFIG_VERSION)
                {
                    data.ConfigVersion = CONFIG_VERSION;
                    needSave = true;
                }
            }
        }
        else
        {
            needSave = true;                         // first run -> write defaults
        }

        // Validation is after load/migration and before any decay precompute.
        if (data.ValidateSemantic())
            needSave = true;

        if (needSave && canSave)
        {
            if (!FileExist(PROFILE_DIR))
                MakeDirectory(PROFILE_DIR);
            JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err);
        }

        // Tuning-load marker for the offline batch runner: one line per
        // classname per boot, unconditional so the check never depends on
        // DebugLog. "loaded" means the file was read (or created on first run);
        // "fallback" means it was not, so the tuning in force is not the one in
        // the JSON. The happy path is otherwise silent.
        if (unreadable)
        {
            data.m_LoadFallback = true;
            data.m_LoadFallbackErr = err;
        }
        PrintLoadMarker(classname, data);

        data.Precompute();
#ifndef DIAG
        // Cache the validated instance so later spawns of this class skip the
        // read, migration and validation above. A fallback is cached too: every
        // heli of the class flies the same tuning for the session, and the marker
        // keeps saying "fallback" for it.
        if (!s_LoadedByClass)
            s_LoadedByClass = new map<string, ref LFHeliTuningData>();
        s_LoadedByClass.Set(classname, data);
#endif
        return data;
    }
};

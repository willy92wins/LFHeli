// ============================================================================
// LFHeliInputs - fail-closed pilot input channels for LFHeli.
//
// The client primes custom actions each frame through SampleClientInputs. The
// server reads those synced channels directly with ReadRawLocal at the start of
// each real solve, caches the raw values, then restores them before snapshot-based
// scaling and the FSM. Every channel is sanitized (NaN / either infinity rejected,
// clamped to [-1,1]); with no pilot the channels fail closed to 0 (never hold a
// stale collective). Preallocated once by LFHeli_Base; refilled per tick with no
// allocation (ENF-R8).
//
// W4 wiring: channels read the UALFHeli* actions declared in LFHeli/inputs.xml
// (Expansion-mirror preset) through the pilot's input interface. Opposing action
// pairs compose to [-1,1]; an analog deadzone snaps small residue to exactly 0.0,
// preserving the solver's strict pedal == 0.0 weathervane gate on analog
// hardware. The owner primes the actions each frame via SampleClientInputs.
// ============================================================================

class LFHeliInputs
{
    // UA action names declared in LFHeli/inputs.xml (registered through the
    // CfgMods inputs entry). SyncedValue returns <0,1> per action
    // (P:\scripts\3_game\inputapi\uainput.c:106-110).
    static const string INPUT_COLLECTIVE_UP   = "UALFHeliCollectiveUp";
    static const string INPUT_COLLECTIVE_DOWN = "UALFHeliCollectiveDown";
    static const string INPUT_CYCLIC_FORWARD  = "UALFHeliCyclicForward";
    static const string INPUT_CYCLIC_BACKWARD = "UALFHeliCyclicBackward";
    static const string INPUT_CYCLIC_LEFT     = "UALFHeliCyclicLeft";
    static const string INPUT_CYCLIC_RIGHT    = "UALFHeliCyclicRight";
    static const string INPUT_YAW_LEFT        = "UALFHeliYawLeft";
    static const string INPUT_YAW_RIGHT       = "UALFHeliYawRight";
    static const float HELD_BANK_MARGIN = 0.25;   // last share of the soft-to-hard margin, for a held bank
    static const string INPUT_RECOVER         = "UALFHeliRecover";
    static const string INPUT_FIRE            = "UALFHeliShoot";

    // Custom actions must be resolved on the owning client before their
    // state participates in the player input stream. Expansion keeps the
    // same persistent UA wrappers (expansioninterpolatedinput.c:10,23).
    protected static UAIDWrapper s_ClientCollectiveUp;
    protected static UAIDWrapper s_ClientCollectiveDown;
    protected static UAIDWrapper s_ClientCyclicForward;
    protected static UAIDWrapper s_ClientCyclicBackward;
    protected static UAIDWrapper s_ClientCyclicLeft;
    protected static UAIDWrapper s_ClientCyclicRight;
    protected static UAIDWrapper s_ClientYawLeft;
    protected static UAIDWrapper s_ClientYawRight;
    protected static UAIDWrapper s_ClientRecover;
    protected static bool s_ClientInputsRegistered;
    protected static UAIDWrapper s_ClientFire;

    // Analog deadzone: a composed |channel| below this snaps to exactly 0.0,
    // the remainder rescales for a continuous response. Keyboard input (0/1)
    // is unaffected. Applied at capture, so the weathervane's strict
    // pedal == 0.0 gate holds regardless of client input configuration.
    static const float INPUT_DEADZONE = 0.10;

    float m_Collective;   // [-1,1] working value; P3 replaces it with the latched level
    float m_CyclicPitch;  // [-1,1] working value; authority scale mutates it per solve
    float m_CyclicRoll;   // [-1,1] working value; authority scale mutates it per solve
    float m_Yaw;          // [-1,1] pedals, right (+)
    bool  m_Recover;      // working auto-level request

    // Immutable raw cache from the latest direct input read. Every solve restores
    // this cache before scale/FSM mutations can touch the working channels.
    float m_CollectiveRaw;
    float m_CyclicPitchRaw;
    float m_CyclicRollRaw;
    float m_YawRaw;
    bool  m_RecoverRaw;

    // Cyclic command ease (INPUT_NEUTRAL_TAU). Carried across ticks; the raw
    // channels stay untouched so telemetry and the FSM see the pilot's real input.
    float m_CyclicPitchCmd;
    float m_CyclicRollCmd;

    // Pre-solve W3 scratch, recomputed from the current snapshot every tick.
    float m_StabGainPitch;
    float m_StabGainRoll;

    // Client-only subscription. GetInputByName/GetPersistentWrapper are
    // verified at uainput.c:178 and :89. Any missing action leaves the
    // registration incomplete so the reader remains fail-closed.
    static void RegisterClientInputs()
    {
        if (GetGame().IsDedicatedServer() || s_ClientInputsRegistered)
            return;

        UAInputAPI api = GetUApi();
        if (!api)
            return;

        s_ClientCollectiveUp = RegisterClientInput(api, INPUT_COLLECTIVE_UP);
        s_ClientCollectiveDown = RegisterClientInput(api, INPUT_COLLECTIVE_DOWN);
        s_ClientCyclicForward = RegisterClientInput(api, INPUT_CYCLIC_FORWARD);
        s_ClientCyclicBackward = RegisterClientInput(api, INPUT_CYCLIC_BACKWARD);
        s_ClientCyclicLeft = RegisterClientInput(api, INPUT_CYCLIC_LEFT);
        s_ClientCyclicRight = RegisterClientInput(api, INPUT_CYCLIC_RIGHT);
        s_ClientYawLeft = RegisterClientInput(api, INPUT_YAW_LEFT);
        s_ClientYawRight = RegisterClientInput(api, INPUT_YAW_RIGHT);
        s_ClientRecover = RegisterClientInput(api, INPUT_RECOVER);

        if (!s_ClientCollectiveUp || !s_ClientCollectiveDown || !s_ClientCyclicForward || !s_ClientCyclicBackward || !s_ClientCyclicLeft || !s_ClientCyclicRight || !s_ClientYawLeft || !s_ClientYawRight || !s_ClientRecover)
            return;
        s_ClientInputsRegistered = true;
    }

    // Owner-client input priming. RFFS - a shipped CarScript heli - primes the
    // pilot custom actions through the input interface with SyncedValue every
    // client tick (RFFSHeli_Core.c:491-501,1145). This enrolls each action in
    // the synced input stream consumed by the server-side ReadRawLocal call.
    static void SampleClientInputs(Human player)
    {
        UAInterface input = null;
        if (player)
            input = player.GetInputInterface();

        if (input)
        {
            input.SyncedValue(INPUT_COLLECTIVE_UP);
            input.SyncedValue(INPUT_COLLECTIVE_DOWN);
            input.SyncedValue(INPUT_CYCLIC_FORWARD);
            input.SyncedValue(INPUT_CYCLIC_BACKWARD);
            input.SyncedValue(INPUT_CYCLIC_LEFT);
            input.SyncedValue(INPUT_CYCLIC_RIGHT);
            input.SyncedValue(INPUT_YAW_LEFT);
            input.SyncedValue(INPUT_YAW_RIGHT);
            input.SyncedValue(INPUT_RECOVER);
        }

        // Persistent UA wrapper registration retained (the A/B probe that read
        // them is gone). This zone broke silently once (W4H); keep it warm.
        if (!s_ClientInputsRegistered)
            RegisterClientInputs();
    }

    // Fire control of the local pilot. It keeps its own registration: if this action is
    // ever missing, the flight channels above must stay registered all the same.
    static bool ClientFirePressed(Human player)
    {
        if (!s_ClientFire && GetUApi())
            s_ClientFire = RegisterClientInput(GetUApi(), INPUT_FIRE);
        if (!player || !player.GetInputInterface())
            return false;
        return ReadAction(player, INPUT_FIRE) > 0.5;
    }

    protected static UAIDWrapper RegisterClientInput(UAInputAPI api, string action)
    {
        UAInput input = api.GetInputByName(action);
        if (!input)
            return null;
        return input.GetPersistentWrapper();
    }

    void Reset()
    {
        m_Collective = 0;
        m_CyclicPitch = 0;
        m_CyclicRoll = 0;
        m_Yaw = 0;
        m_Recover = false;
        m_CollectiveRaw = 0;
        m_CyclicPitchRaw = 0;
        m_CyclicRollRaw = 0;
        m_YawRaw = 0;
        m_RecoverRaw = false;
        m_CyclicPitchCmd = 0;
        m_CyclicRollCmd = 0;
        m_StabGainPitch = 0;
        m_StabGainRoll = 0;
    }

    // ---- Direct synced-input path (SF-8 server-only solve) ----

    // Read the pilot synced UA axes into the raw channels (compose + sanitize +
    // deadzone). The server uses this at solve entry; the owner client may reuse
    // it for AUTH telemetry only. No authority scale is applied here.
    // No pilot / no interface fails closed to neutral channels.
    void ReadRawLocal(Human pilot)
    {
        UAInterface input = null;
        if (pilot)
            input = pilot.GetInputInterface();

        if (input)
        {
            m_Collective = ComposeAxis(pilot, INPUT_COLLECTIVE_UP, INPUT_COLLECTIVE_DOWN);
            m_CyclicPitch = ComposeAxis(pilot, INPUT_CYCLIC_FORWARD, INPUT_CYCLIC_BACKWARD);
            m_CyclicRoll = ComposeAxis(pilot, INPUT_CYCLIC_RIGHT, INPUT_CYCLIC_LEFT);
            m_Yaw = ComposeAxis(pilot, INPUT_YAW_RIGHT, INPUT_YAW_LEFT);
            m_Recover = Sanitize(ReadAction(pilot, INPUT_RECOVER)) > 0.5;
        }
        else
        {
            m_Collective = 0;
            m_CyclicPitch = 0;
            m_CyclicRoll = 0;
            m_Yaw = 0;
            m_Recover = false;
        }

        m_CollectiveRaw = m_Collective;
        m_CyclicPitchRaw = m_CyclicPitch;
        m_CyclicRollRaw = m_CyclicRoll;
        m_YawRaw = m_Yaw;
        m_RecoverRaw = m_Recover;
    }

    // Rehydrate the working set before every server solve so scale/FSM mutations
    // from the prior tick cannot feed back as fresh pilot input.
    void RestoreRawForSolve()
    {
        m_Collective = m_CollectiveRaw;
        m_CyclicPitch = m_CyclicPitchRaw;
        m_CyclicRoll = m_CyclicRollRaw;
        m_Yaw = m_YawRaw;
        m_Recover = m_RecoverRaw;
    }

    // Copy the raw pilot channels into a Pawn move (D3-1). Raw values only:
    // authority scale and the FSM recover-force are recomputed per solve tick,
    // so baking them in would make the replay non-deterministic.
    void WriteToMove(LFHeliMove move)
    {
        move.m_CollectiveRaw = m_CollectiveRaw;
        move.m_CyclicPitchRaw = m_CyclicPitchRaw;
        move.m_CyclicRollRaw = m_CyclicRollRaw;
        move.m_YawRaw = m_YawRaw;
        move.m_RecoverRaw = m_RecoverRaw;
    }

    // Restore the raw pilot channels from a Pawn move (D3-2 ConsumeMove /
    // ReplayMove). Working axes are rehydrated to match so the next
    // RestoreRawForSolve / FilterCommandAxes path sees the Move contents.
    // Authority scale and recover-force are NOT applied here.
    // The Move comes from the client, so each float axis goes through Sanitize
    // to fail closed on NaN/infinity/out-of-range. Legitimate values are
    // already within [-1,1] because ComposeAxis clamps before WriteToMove, so
    // Sanitize leaves them untouched and the owner's move replay stays
    // deterministic (owner and authority execute this same code). ApplyDeadzone
    // is deliberately not repeated here: it rescales above the deadzone and
    // would alter legitimate values that were already filtered.
    void ReadFromMove(LFHeliMove move)
    {
        m_CollectiveRaw = Sanitize(move.m_CollectiveRaw);
        m_CyclicPitchRaw = Sanitize(move.m_CyclicPitchRaw);
        m_CyclicRollRaw = Sanitize(move.m_CyclicRollRaw);
        m_YawRaw = Sanitize(move.m_YawRaw);
        m_RecoverRaw = move.m_RecoverRaw;
        m_Collective = m_CollectiveRaw;
        m_CyclicPitch = m_CyclicPitchRaw;
        m_CyclicRoll = m_CyclicRollRaw;
        m_Yaw = m_YawRaw;
        m_Recover = m_RecoverRaw;
    }

    // Ease only the CYCLIC command toward the raw axis instead of stepping to it.
    // Pedal yaw stays raw so the solver can select attack/release from the actual
    // Q/E state rather than from an asymptotically decaying filtered command.
    // The same exact first-order integral keeps the cyclic path dt-invariant:
    //   cmd = raw + (cmd - raw) * Pow(kPerSec, dt)
    // INPUT_NEUTRAL_TAU and its precomputed rate are defined at
    // LFHeliTuning.c (INPUT_NEUTRAL_TAU and m_InputNeutralKPerSec).
    //
    // Collective is deliberately NOT filtered: it is a latched 0..20 lever
    // (StepCollectiveLevel), not a proportional axis, and easing it would fight
    // the latch.
    void FilterCommandAxes(LFHeliTuningData tuning, float dt)
    {
        float k;

        if (!tuning || dt <= 0)
            return;
        k = Math.Pow(tuning.m_InputNeutralKPerSec, dt);
        m_CyclicPitchCmd = m_CyclicPitch + (m_CyclicPitchCmd - m_CyclicPitch) * k;
        m_CyclicRollCmd = m_CyclicRoll + (m_CyclicRollCmd - m_CyclicRoll) * k;
        if (!IsFiniteScalar(m_CyclicPitchCmd) || !IsFiniteScalar(m_CyclicRollCmd))
        {
            m_CyclicPitchCmd = m_CyclicPitch;
            m_CyclicRollCmd = m_CyclicRoll;
            return;
        }
        m_CyclicPitch = m_CyclicPitchCmd;
        m_CyclicRoll = m_CyclicRollCmd;
    }

    protected static bool IsFiniteScalar(float value)
    {
        return value == value && value < float.MAX && value > float.LOWEST;
    }

    void ClearCollectiveRaw()
    {
        m_CollectiveRaw = 0;
        m_Collective = 0;
    }

    // One action of this player. An action that dayz-mcp holds for a test wins over the key;
    // without that addon loaded this is plain SyncedValue.
    protected static float ReadAction(Human player, string action)
    {
#ifdef DAYZ_MCP_HELD_INPUT
        float held;
        if (MCPHeldInput.Get(player, action, held))
            return held;
#endif
        return player.GetInputInterface().SyncedValue(action);
    }

    // Compose an opposing SyncedValue pair into one [-1,1] channel: sanitize
    // each half, subtract, clamp (the channel contract holds by construction
    // even if the engine violated its <0,1> per-action contract), then
    // deadzone-filter the composed value.
    protected static float ComposeAxis(Human pilot, string positiveAction, string negativeAction)
    {
        float composed = Sanitize(ReadAction(pilot, positiveAction)) - Sanitize(ReadAction(pilot, negativeAction));
        return ApplyDeadzone(Math.Clamp(composed, -1.0, 1.0));
    }

    // W3 gain schedule + authority scale, recomputed from the current snapshot
    // after RestoreRawForSolve. Mutates the working cyclic channels and gains.
    // Plan 4-W3: gain=proximity^2, authorityScale 1.0 for recovery input.
    void ApplyAuthorityScale(LFHeliSnapshot snap, LFHeliTuningData tuning)
    {
        float pitchCmdRate;
        float rollCmdRate;
        float pitchScale;
        float rollScale;

        if (m_Recover)
        {
            m_StabGainPitch = 1.0;
            m_StabGainRoll = 1.0;
        }
        else
        {
            m_StabGainPitch = LFHeliStabilizer.Gain(snap.m_Orient[1], tuning.StabSoftDeg, tuning.m_StabInvMargin);
            m_StabGainRoll = LFHeliStabilizer.Gain(snap.m_Orient[2], tuning.StabSoftDeg, tuning.m_StabInvMargin);
            // A held bank is left alone up to the last part of the margin, past what the
            // stick reaches: the soft limit would undo by itself what the pilot asked for.
            if (snap.m_RollHold && m_CyclicRollRaw == 0.0)
                m_StabGainRoll = LFHeliStabilizer.Gain(snap.m_Orient[2], tuning.StabHardDeg - HELD_BANK_MARGIN * (tuning.StabHardDeg - tuning.StabSoftDeg), tuning.m_StabInvMargin / HELD_BANK_MARGIN);
        }

        pitchCmdRate = -m_CyclicPitch;
        rollCmdRate = m_CyclicRoll;
        pitchScale = LFHeliStabilizer.AuthorityScale(snap.m_Orient[1], pitchCmdRate, m_StabGainPitch, tuning.StabAttenMax, m_Recover);
        rollScale = LFHeliStabilizer.AuthorityScale(snap.m_Orient[2], rollCmdRate, m_StabGainRoll, tuning.StabAttenMax, m_Recover);
        m_CyclicPitch = m_CyclicPitch * pitchScale;
        m_CyclicRoll = m_CyclicRoll * rollScale;
    }

    // Fail-closed channel sanitizer. NaN and either infinity become neutral
    // before the clamp, matching flight_sim_ref.py:143-149.
    static float Sanitize(float raw)
    {
        if (raw != raw)   // NaN
            return 0;
        if (raw >= float.MAX)   // positive infinity
            return 0;
        if (raw <= float.LOWEST)   // negative infinity
            return 0;
        return Math.Clamp(raw, -1.0, 1.0);
    }

    // Snap-to-zero below INPUT_DEADZONE; rescale above it so the response
    // stays continuous over the full [-1,1] range.
    static float ApplyDeadzone(float value)
    {
        float magnitude;
        float scaled;

        magnitude = Math.AbsFloat(value);   // P:\scripts\1_core\proto\enmath.c:225
        if (magnitude < INPUT_DEADZONE)
            return 0.0;
        scaled = (magnitude - INPUT_DEADZONE) / (1.0 - INPUT_DEADZONE);
        if (value < 0)
            return -scaled;
        return scaled;
    }
}

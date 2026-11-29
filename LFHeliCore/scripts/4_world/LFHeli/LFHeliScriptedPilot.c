#ifdef DIAG
// ============================================================================
// LFHeliScriptedPilot - DIAG-only scripted cell pilot on the owner client.
//
// Armed by -lfheliScriptedCell=<hover|iv3ab|exit3|land>. When armed it writes
// the five raw axes after ReadRawLocal so the owner Pawn Move carries the
// script and the server consumes that Move unchanged. Without the flag the
// class never allocates and OverrideRaw returns on the first null check.
// -lfheliCellMutant=1 arms the SC-001 negative fixture: LAND refuses the
// descent and holds a flight AGL, so the cell must time out airborne.
// ============================================================================

enum LFHeliCellPhase
{
    WAIT_SEATED,
    TAKEOFF,
    LEVEL,
    PRESTATE,
    HOVER,
    HOLD,
    FREE,
    LAND,
    EXIT,
    WAIT_REENTRY,
    DONE,
    ABORTED
}

class LFHeliScriptedPilot
{
    static const float WAIT_SEATED_TIMEOUT_S = 180.0;
    static const float TAKEOFF_TIMEOUT_S = 90.0;
    static const float PRESTATE_TIMEOUT_S = 45.0;
    static const float PRESTATE_FORCE_S = 30.0;
    static const float LAND_TIMEOUT_S = 120.0;
    static const float EXIT_TIMEOUT_S = 20.0;
    static const float RECOVER_HOLD_S = 1.5;
    static const float HOLD_DURATION_S = 2.0;
    static const float FREE_DURATION_S = 8.0;
    static const float LAST_FREE_MARGIN_S = 2.0;
    static const float PRESTATE_QUIET_S = 1.0;
    static const float HOVER_DURATION_HOVER_S = 60.0;
    static const float HOVER_DURATION_EXIT_S = 5.0;
    static const float TARGET_AGL_HOVER_M = 50.0;
    static const float TARGET_AGL_EXIT_M = 10.0;
    static const float TARGET_AGL_LAND_M = 30.0;
    static const float HOVER_DURATION_LAND_S = 3.0;
    static const float MUTANT_FLOOR_AGL_M = 20.0;
    static const float TAKEOFF_YIELD_AGL_OFFSET_M = 8.0;
    static const float TAKEOFF_YIELD_VY_MPS = 4.0;
    static const float LEVEL_AGL_TOL_M = 5.0;
    static const float LEVEL_VY_TOL_MPS = 1.5;
    static const float HEIGHT_BAND_M = 3.0;
    static const float HEIGHT_VY_DOWN_MPS = -0.5;
    static const float HEIGHT_VY_UP_MPS = 2.5;
    static const float PRESTATE_ROLL_DEG = 1.0;
    static const float PRESTATE_VEL_MPS = 0.5;
    static const float LAND_FAST_AGL_M = 3.0;
    static const float LAND_VY_FAST_MPS = -1.5;
    static const float LAND_VY_SLOW_MPS = -0.5;
    static const float LAND_VY_BAND_MPS = 0.3;
    static const float SETTLED_AGL_M = 0.7;
    // The bench parser treats "on the ground" as AGL <= REST_AG_MAX (1.5 m); that ceiling
    // also covers the owner hull bounce of 0.3-0.9 m over a landed authority (exit3-07).
    static const float STATE_GROUND_AGL_MAX_M = 1.5;
    // The AGL path must not report a settled landing from a low pass at speed.
    static const float SETTLED_SPEED_MAX_MS = 2.0;
    static const float SETTLED_HOLD_S = 1.5;
    static const float LAND_RELEASE_AGL_M = 1.0;
    static const float LANDED_WAIT_S = 3.0;
    static const float REENTRY_WAIT_S = 5.0;
    static const float SEATED_GRACE_S = 20.0;
    static const float HOLD_NO_WRITE_TIMEOUT_S = 10.0;
    static const float GETOUT_RETRY_S = 2.0;
    static const int IV3AB_WINDOW_COUNT = 6;
    static const int EXIT_CYCLE_COUNT = 3;
    static const int FLOAT_TEXT_MAX = 16;

    protected static ref LFHeliScriptedPilot s_Instance;
    protected static bool s_CliResolved;

    protected string m_CellName;
    protected int m_Phase;
    protected float m_PhaseElapsed;
    protected float m_PhaseEnterTick;
    protected float m_TargetAgl;
    protected float m_HoverDuration;
    protected float m_LastAgl;
    protected float m_LastVy;
    protected float m_LastOutR;
    protected float m_CmdCollective;
    protected float m_CmdPitch;
    protected float m_CmdRoll;
    protected float m_CmdYaw;
    protected bool m_CmdRecover;
    protected bool m_CmdActive;
    protected bool m_HasVehicleCommand;
    protected bool m_HoldWriteStarted;
    protected bool m_HoldEndEmitted;
    protected bool m_GetOutInjected;
    protected bool m_RearmIssued;
    protected bool m_Mutant;
    protected bool m_WaitSeatedWasSeated;
    protected bool m_WaitSeatedWasOwner;
    protected bool m_WaitSeatedHadForce;
    protected float m_HoldWriteStart;
    protected float m_GetOutNextTryAt;
    protected float m_SeatedOwnerNoForceStart;
    protected float m_PrestateQuietStart;
    protected float m_SettledStart;
    protected float m_LandedStart;
    protected bool m_LandMismatchLogged;
    protected int m_HoldSign;
    protected int m_HoldN;
    protected int m_WindowIndex;
    protected int m_ExitCount;
    protected LFHeli_Base m_TargetHeli;
    protected PlayerBase m_LocalPlayer;

    void LFHeliScriptedPilot()
    {
        m_CellName = "";
        m_Phase = LFHeliCellPhase.WAIT_SEATED;
        m_PhaseElapsed = 0;
        m_PhaseEnterTick = 0;
        m_TargetAgl = TARGET_AGL_HOVER_M;
        m_HoverDuration = HOVER_DURATION_HOVER_S;
        m_LastAgl = 0;
        m_LastVy = 0;
        m_LastOutR = 0;
        m_CmdCollective = 0;
        m_CmdPitch = 0;
        m_CmdRoll = 0;
        m_CmdYaw = 0;
        m_CmdRecover = false;
        m_CmdActive = false;
        m_HasVehicleCommand = false;
        m_HoldWriteStarted = false;
        m_HoldEndEmitted = false;
        m_GetOutInjected = false;
        m_RearmIssued = false;
        m_Mutant = false;
        m_WaitSeatedWasSeated = false;
        m_WaitSeatedWasOwner = false;
        m_WaitSeatedHadForce = false;
        m_HoldWriteStart = 0;
        m_GetOutNextTryAt = -1;
        m_SeatedOwnerNoForceStart = -1;
        m_PrestateQuietStart = -1;
        m_SettledStart = -1;
        m_LandedStart = -1;
        m_LandMismatchLogged = false;
        m_HoldSign = -1;
        m_HoldN = 1;
        m_WindowIndex = 0;
        m_ExitCount = 0;
        m_TargetHeli = null;
        m_LocalPlayer = null;
    }

    static void OnMissionUpdate(float timeslice)
    {
        string value;

        if (s_CliResolved)
        {
            if (s_Instance)
                s_Instance.Tick(timeslice);
            return;
        }

        s_CliResolved = true;
        value = "";
        if (!GetGame().CommandlineGetParam("lfheliScriptedCell", value))
            return;
        if (value != "hover" && value != "iv3ab" && value != "exit3" && value != "land")
            return;

        Arm(value);
        if (s_Instance)
            s_Instance.Tick(timeslice);
    }

    static void OverrideRaw(LFHeli_Base heli, LFHeliInputs inputs)
    {
        if (!s_Instance)
            return;
        s_Instance.ApplyRaw(heli, inputs);
    }

    static bool IsActive()
    {
        if (!s_Instance)
            return false;
        if (s_Instance.m_Phase == LFHeliCellPhase.DONE)
            return false;
        if (s_Instance.m_Phase == LFHeliCellPhase.ABORTED)
            return false;
        return true;
    }

    protected static void Arm(string cellName)
    {
        if (s_Instance)
            return;
        s_Instance = new LFHeliScriptedPilot();
        s_Instance.Configure(cellName);
    }

    protected void Configure(string cellName)
    {
        string mutantValue;

        m_CellName = cellName;
        m_TargetAgl = TARGET_AGL_HOVER_M;
        m_HoverDuration = HOVER_DURATION_HOVER_S;
        if (cellName == "exit3")
        {
            m_TargetAgl = TARGET_AGL_EXIT_M;
            m_HoverDuration = HOVER_DURATION_EXIT_S;
        }
        if (cellName == "land")
        {
            m_TargetAgl = TARGET_AGL_LAND_M;
            m_HoverDuration = HOVER_DURATION_LAND_S;
        }
        if (GetGame().CommandlineGetParam("lfheliCellMutant", mutantValue))
        {
            m_Mutant = true;
            Print("[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=mutant armed=1");
        }
        EnterPhase(LFHeliCellPhase.WAIT_SEATED);
    }

    void Tick(float timeslice)
    {
        LFHeliSnapshot snap;
        int heliState;
        bool forceOn;
        bool probesOn;
        bool probed;
        bool seated;
        int phaseAtTickStart;
        float agl;
        float vy;
        float outR;
        float speed;
        float vfwd;
        float vright;

        if (m_Phase == LFHeliCellPhase.DONE || m_Phase == LFHeliCellPhase.ABORTED)
            return;

        if (timeslice == timeslice && timeslice > 0)
            m_PhaseElapsed = m_PhaseElapsed + timeslice;

        ResolveTarget();

        snap = null;
        heliState = -1;
        forceOn = false;
        probesOn = false;
        probed = false;
        agl = 0;
        vy = 0;
        outR = 0;
        speed = 0;
        vfwd = 0;
        vright = 0;
        if (m_TargetHeli)
        {
            probed = m_TargetHeli.ScriptedPilotProbe(snap, heliState, forceOn, probesOn);
            if (probed && snap)
            {
                agl = snap.m_AGL;
                vy = snap.m_Velocity[1];
                outR = snap.m_Orient[2];
                speed = snap.m_Velocity.Length();
                ComputeBodyVelocities(snap, vfwd, vright);
            }
        }

        // A flight phase must fly on a real sample: the -1 placeholder and a null snapshot
        // are not "on the ground", they are lack of evidence, so abort instead of judging.
        if (PhaseIsFlight(m_Phase) && (!probed || !snap))
        {
            Abort("no-probes");
            return;
        }

        m_LastAgl = agl;
        m_LastVy = vy;
        m_LastOutR = outR;

        seated = false;
        if (m_TargetHeli)
        {
            if (m_TargetHeli.CrewMember(0) == GetGame().GetPlayer())
                seated = true;
        }

        phaseAtTickStart = m_Phase;
        if (!m_HasVehicleCommand)
        {
            if (m_Phase != LFHeliCellPhase.WAIT_SEATED && m_Phase != LFHeliCellPhase.WAIT_REENTRY && m_Phase != LFHeliCellPhase.EXIT)
            {
                Abort("no-pilot");
                return;
            }
        }

        // Judge clamp on the phase that entered this tick so WAIT_SEATED -> TAKEOFF
        // cannot abort from a forceOn that is still false on the transition frame.
        if (phaseAtTickStart >= LFHeliCellPhase.TAKEOFF && PhaseCommandsAxes(phaseAtTickStart) && probed && !forceOn)
        {
            Abort("clamp-abort");
            return;
        }

        if (m_Phase == LFHeliCellPhase.WAIT_SEATED)
            TickWaitSeated(seated, probed, forceOn, probesOn, heliState);
        else if (m_Phase == LFHeliCellPhase.TAKEOFF)
            TickTakeoff(agl, vy);
        else if (m_Phase == LFHeliCellPhase.LEVEL)
            TickLevel();
        else if (m_Phase == LFHeliCellPhase.PRESTATE)
            TickPrestate(outR, vfwd, vright);
        else if (m_Phase == LFHeliCellPhase.HOLD)
            TickHold();
        else if (m_Phase == LFHeliCellPhase.FREE)
            TickFree();
        else if (m_Phase == LFHeliCellPhase.HOVER)
            TickHover();
        else if (m_Phase == LFHeliCellPhase.LAND)
            TickLand(agl, speed, heliState);
        else if (m_Phase == LFHeliCellPhase.EXIT)
            TickExit();
        else if (m_Phase == LFHeliCellPhase.WAIT_REENTRY)
            TickWaitReentry();

        if (m_Phase == LFHeliCellPhase.DONE || m_Phase == LFHeliCellPhase.ABORTED)
            return;

        UpdateCommands(agl, vy);
    }

    protected void ApplyRaw(LFHeli_Base heli, LFHeliInputs inputs)
    {
        float now;
        float roll;
        float pitch;
        float yaw;
        float collective;
        bool recover;

        if (!s_Instance)
            return;
        if (!m_CmdActive)
            return;
        if (!heli || heli != m_TargetHeli)
            return;
        if (!inputs)
            return;

        now = GetGame().GetTickTime();
        collective = m_CmdCollective;
        pitch = m_CmdPitch;
        yaw = m_CmdYaw;
        recover = m_CmdRecover;
        roll = m_CmdRoll;

        if (m_Phase == LFHeliCellPhase.HOLD)
        {
            if (!m_HoldWriteStarted)
            {
                m_HoldWriteStarted = true;
                m_HoldWriteStart = now;
                EmitHoldStart();
            }
            if (m_HoldEndEmitted)
                roll = 0;
            else if (now - m_HoldWriteStart >= HOLD_DURATION_S)
            {
                roll = 0;
                EmitHoldEnd();
            }
            else
                roll = m_HoldSign;
        }
        else if (m_HoldWriteStarted && !m_HoldEndEmitted)
        {
            roll = 0;
            EmitHoldEnd();
        }

        inputs.m_Collective = collective;
        inputs.m_CyclicPitch = pitch;
        inputs.m_CyclicRoll = roll;
        inputs.m_Yaw = yaw;
        inputs.m_Recover = recover;
        inputs.m_CollectiveRaw = inputs.m_Collective;
        inputs.m_CyclicPitchRaw = inputs.m_CyclicPitch;
        inputs.m_CyclicRollRaw = inputs.m_CyclicRoll;
        inputs.m_YawRaw = inputs.m_Yaw;
        inputs.m_RecoverRaw = inputs.m_Recover;
    }

    protected void ResolveTarget()
    {
        HumanCommandVehicle vehCommand;
        LFHeli_Base heli;

        m_LocalPlayer = PlayerBase.Cast(GetGame().GetPlayer());
        m_HasVehicleCommand = false;
        heli = null;
        if (m_LocalPlayer)
        {
            vehCommand = m_LocalPlayer.GetCommand_Vehicle();
            if (vehCommand)
            {
                m_HasVehicleCommand = true;
                if (vehCommand.GetVehicleSeat() == DayZPlayerConstants.VEHICLESEAT_DRIVER)
                    heli = LFHeli_Base.Cast(vehCommand.GetTransport());
            }
        }
        if (heli)
            m_TargetHeli = heli;
    }

    protected void TickWaitSeated(bool seated, bool probed, bool forceOn, bool probesOn, int heliState)
    {
        bool engineOn;
        bool isOwner;
        float now;

        now = GetGame().GetTickTime();
        isOwner = false;
        if (m_TargetHeli && m_TargetHeli.IsOwner())
            isOwner = true;

        if (seated)
            m_WaitSeatedWasSeated = true;
        if (seated && isOwner)
            m_WaitSeatedWasOwner = true;
        if (seated && isOwner && forceOn)
            m_WaitSeatedHadForce = true;

        if (seated && isOwner && !forceOn)
        {
            if (m_SeatedOwnerNoForceStart < 0)
                m_SeatedOwnerNoForceStart = now;
            if (now - m_SeatedOwnerNoForceStart >= SEATED_GRACE_S)
            {
                Abort("forces-off");
                return;
            }
        }
        else
            m_SeatedOwnerNoForceStart = -1;

        if (m_PhaseElapsed >= WAIT_SEATED_TIMEOUT_S)
        {
            if (!m_WaitSeatedWasSeated)
                Abort("no-pilot");
            else if (!m_WaitSeatedWasOwner)
                Abort("not-owner");
            else if (!m_WaitSeatedHadForce)
                Abort("forces-off");
            else
                Abort("no-pilot");
            return;
        }

        if (!seated || !m_TargetHeli)
            return;

        engineOn = m_TargetHeli.EngineIsOn();
        if (!engineOn)
            return;
        if (heliState < LFHeliState.GROUND_READY)
            return;
        if (!probed)
            return;
        if (!probesOn)
        {
            Abort("no-probes");
            return;
        }
        if (!isOwner)
            return;
        if (!forceOn)
            return;

        EnterPhase(LFHeliCellPhase.TAKEOFF);
    }

    protected void TickTakeoff(float agl, float vy)
    {
        float aglErr;

        if (m_PhaseElapsed >= TAKEOFF_TIMEOUT_S)
        {
            Abort("timeout-TAKEOFF");
            return;
        }

        aglErr = agl - m_TargetAgl;
        if (Math.AbsFloat(aglErr) <= LEVEL_AGL_TOL_M && Math.AbsFloat(vy) <= LEVEL_VY_TOL_MPS)
            EnterPhase(LFHeliCellPhase.LEVEL);
    }

    protected void TickLevel()
    {
        float now;

        now = GetGame().GetTickTime();
        if (now - m_PhaseEnterTick < RECOVER_HOLD_S)
            return;

        if (m_CellName == "iv3ab")
            EnterPhase(LFHeliCellPhase.PRESTATE);
        else
            EnterPhase(LFHeliCellPhase.HOVER);
    }

    protected void TickPrestate(float outR, float vfwd, float vright)
    {
        float now;
        bool quiet;

        if (m_PhaseElapsed >= PRESTATE_TIMEOUT_S)
        {
            Abort("timeout-PRESTATE");
            return;
        }
        // The parser judges pre-state validity per window; a slow settle costs one
        // window, not the whole cell.
        if (m_PhaseElapsed >= PRESTATE_FORCE_S)
        {
            EmitPrestateForced();
            EnterPhase(LFHeliCellPhase.HOLD);
            return;
        }

        now = GetGame().GetTickTime();
        quiet = false;
        // Pre-registered §C.4 gate: roll and lateral drift only. Forward drift is not part
        // of the band (AutoHoverPitchAxis=0 holds attitude, so vfwd settles slowly).
        if (Math.AbsFloat(outR) <= PRESTATE_ROLL_DEG && Math.AbsFloat(vright) <= PRESTATE_VEL_MPS)
            quiet = true;

        if (quiet)
        {
            if (m_PrestateQuietStart < 0)
                m_PrestateQuietStart = now;
            if (now - m_PrestateQuietStart >= PRESTATE_QUIET_S)
                EnterPhase(LFHeliCellPhase.HOLD);
        }
        else
            m_PrestateQuietStart = -1;
    }

    protected void TickHold()
    {
        float now;

        if (!m_HoldWriteStarted)
        {
            if (m_PhaseElapsed >= HOLD_NO_WRITE_TIMEOUT_S)
                Abort("not-owner");
            return;
        }

        now = GetGame().GetTickTime();
        if (now - m_HoldWriteStart >= HOLD_DURATION_S)
            EnterPhase(LFHeliCellPhase.FREE);
    }

    protected void TickFree()
    {
        float now;
        float required;

        now = GetGame().GetTickTime();
        // The last tail gets a margin so the LAND recover (RECGATE) cannot fall on the
        // edge of the [t0, t0+8 s] band of the final window.
        required = FREE_DURATION_S;
        if (m_WindowIndex + 1 >= IV3AB_WINDOW_COUNT)
            required = FREE_DURATION_S + LAST_FREE_MARGIN_S;
        if (now - m_PhaseEnterTick < required)
            return;

        m_WindowIndex = m_WindowIndex + 1;
        if (m_WindowIndex >= IV3AB_WINDOW_COUNT)
            EnterPhase(LFHeliCellPhase.LAND);
        else
            EnterPhase(LFHeliCellPhase.PRESTATE);
    }

    protected void TickHover()
    {
        float now;

        now = GetGame().GetTickTime();
        if (now - m_PhaseEnterTick >= m_HoverDuration)
            EnterPhase(LFHeliCellPhase.LAND);
    }

    protected void TickLand(float agl, float speed, int heliState)
    {
        float now;
        bool settled;
        bool stateSaysGround;

        if (m_PhaseElapsed >= LAND_TIMEOUT_S)
        {
            Abort("timeout-LAND");
            return;
        }

        now = GetGame().GetTickTime();
        settled = false;
        // The owner state mirror is NOT the touchdown authority: it only refreshes on full
        // (non-additive) rewinds, so a stale GROUND_READY can survive a climb. When it says
        // ground, still demand a plausible height; the owner hull bounces at ~1 Hz with agl
        // 0.3-0.9 m over a landed authority (exit3-07), which STATE_GROUND_AGL_MAX_M covers.
        // Without that hint, the AGL threshold also has to pass a speed gate so a low pass
        // at speed is never mistaken for a settled landing.
        stateSaysGround = false;
        if (heliState == LFHeliState.PARKED || heliState == LFHeliState.GROUND_READY)
            stateSaysGround = true;

        if (stateSaysGround)
        {
            if (agl <= STATE_GROUND_AGL_MAX_M)
                settled = true;
            else if (!m_LandMismatchLogged)
            {
                m_LandMismatchLogged = true;
                EmitLandMismatch(heliState, agl, speed);
            }
        }
        else if (agl <= SETTLED_AGL_M && speed < SETTLED_SPEED_MAX_MS)
            settled = true;

        if (settled)
        {
            if (m_SettledStart < 0)
                m_SettledStart = now;
            if (now - m_SettledStart < SETTLED_HOLD_S)
                return;
            if (m_LandedStart < 0)
                m_LandedStart = now;
            if (now - m_LandedStart < LANDED_WAIT_S)
                return;
            if (m_CellName == "exit3")
                EnterPhase(LFHeliCellPhase.EXIT);
            else
                FinishOk();
        }
        else
        {
            m_SettledStart = -1;
            m_LandedStart = -1;
        }
    }

    protected void TickExit()
    {
        float now;
        bool injected;

        if (!m_HasVehicleCommand)
        {
            m_ExitCount = m_ExitCount + 1;
            if (m_ExitCount >= EXIT_CYCLE_COUNT)
                FinishOk();
            else
                EnterPhase(LFHeliCellPhase.WAIT_REENTRY);
            return;
        }

        now = GetGame().GetTickTime();
        if (!m_GetOutInjected && m_LocalPlayer && m_TargetHeli)
        {
            if (m_GetOutNextTryAt < 0 || now >= m_GetOutNextTryAt)
            {
                injected = m_LocalPlayer.LFHeliScriptedGetOut(m_TargetHeli);
                if (injected)
                    m_GetOutInjected = true;
                else
                    m_GetOutNextTryAt = now + GETOUT_RETRY_S;
            }
        }

        if (m_PhaseElapsed >= EXIT_TIMEOUT_S)
            Abort("timeout-EXIT");
    }

    protected void TickWaitReentry()
    {
        float now;

        now = GetGame().GetTickTime();
        if (now - m_PhaseEnterTick < REENTRY_WAIT_S)
            return;

        if (!m_RearmIssued && m_LocalPlayer)
        {
            m_LocalPlayer.LFHeliAutoGetInRearm();
            m_RearmIssued = true;
        }

        EnterPhase(LFHeliCellPhase.WAIT_SEATED);
    }

    protected void UpdateCommands(float agl, float vy)
    {
        float now;

        m_CmdPitch = 0;
        m_CmdYaw = 0;
        m_CmdRoll = 0;
        m_CmdRecover = false;
        m_CmdCollective = 0;
        m_CmdActive = PhaseCommandsAxes(m_Phase);
        if (!m_CmdActive)
            return;

        now = GetGame().GetTickTime();
        if (m_Phase == LFHeliCellPhase.TAKEOFF)
        {
            if (agl >= m_TargetAgl - TAKEOFF_YIELD_AGL_OFFSET_M || vy > TAKEOFF_YIELD_VY_MPS)
                m_CmdCollective = HeightCollective(agl, vy);
            else
                m_CmdCollective = 1.0;
        }
        else if (m_Phase == LFHeliCellPhase.LAND)
        {
            if (m_Mutant)
                m_CmdCollective = MutantHoldCollective(agl, vy);
            else if (m_LandedStart >= 0)
                m_CmdCollective = 0;
            else
                m_CmdCollective = LandCollective(agl, vy);
        }
        else
            m_CmdCollective = HeightCollective(agl, vy);

        if (m_Phase == LFHeliCellPhase.LEVEL || m_Phase == LFHeliCellPhase.LAND)
        {
            if (now - m_PhaseEnterTick < RECOVER_HOLD_S)
                m_CmdRecover = true;
        }

        if (m_Phase == LFHeliCellPhase.HOLD)
            m_CmdRoll = m_HoldSign;
    }

    // Collective latch decays toward release when raw is near 0, so the holder
    // must re-assert +1 whenever AGL or descent leaves the band.
    protected float HeightCollective(float agl, float vy)
    {
        if (agl < m_TargetAgl - HEIGHT_BAND_M || vy < HEIGHT_VY_DOWN_MPS)
            return 1.0;
        if (agl > m_TargetAgl + HEIGHT_BAND_M || vy > HEIGHT_VY_UP_MPS)
            return -1.0;
        return 0;
    }

    // SC-001 negative fixture: refuse the descent and hold a flight AGL, so
    // LAND can never satisfy the settle gate and must time out airborne. The
    // offline verdict has to classify such a run as non-PASS.
    protected float MutantHoldCollective(float agl, float vy)
    {
        if (agl < MUTANT_FLOOR_AGL_M - HEIGHT_BAND_M || vy < HEIGHT_VY_DOWN_MPS)
            return 1.0;
        if (agl > MUTANT_FLOOR_AGL_M + HEIGHT_BAND_M || vy > HEIGHT_VY_UP_MPS)
            return -1.0;
        return 0;
    }

    protected float LandCollective(float agl, float vy)
    {
        float targetVy;

        if (agl < LAND_RELEASE_AGL_M)
            return 0;
        targetVy = LAND_VY_FAST_MPS;
        if (agl < LAND_FAST_AGL_M)
            targetVy = LAND_VY_SLOW_MPS;
        if (vy < targetVy - LAND_VY_BAND_MPS)
            return 1.0;
        if (vy > targetVy + LAND_VY_BAND_MPS)
            return -1.0;
        return 0;
    }

    // Same body-axis projection as the AH2 probe (LFHeli_Base.c:3552-3568).
    protected void ComputeBodyVelocities(LFHeliSnapshot snap, out float vfwd, out float vright)
    {
        vector orientationBasis[3];
        vector fwdFlat;
        vector rightFlat;
        float fwdLen;
        float rightLen;

        vfwd = 0;
        vright = 0;
        if (!snap)
            return;

        Math3D.YawPitchRollMatrix(snap.m_Orient, orientationBasis);
        fwdFlat = Vector(orientationBasis[2][0], 0, orientationBasis[2][2]);
        rightFlat = Vector(orientationBasis[0][0], 0, orientationBasis[0][2]);
        fwdLen = Math.Sqrt(fwdFlat[0] * fwdFlat[0] + fwdFlat[2] * fwdFlat[2]);
        rightLen = Math.Sqrt(rightFlat[0] * rightFlat[0] + rightFlat[2] * rightFlat[2]);
        if (fwdLen >= 0.001)
        {
            fwdFlat = fwdFlat * (1.0 / fwdLen);
            vfwd = snap.m_Velocity[0] * fwdFlat[0] + snap.m_Velocity[2] * fwdFlat[2];
        }
        if (rightLen >= 0.001)
        {
            rightFlat = rightFlat * (1.0 / rightLen);
            vright = snap.m_Velocity[0] * rightFlat[0] + snap.m_Velocity[2] * rightFlat[2];
        }
    }

    protected void EnterPhase(int phase)
    {
        m_Phase = phase;
        m_PhaseElapsed = 0;
        m_PhaseEnterTick = GetGame().GetTickTime();
        m_CmdActive = PhaseCommandsAxes(phase);

        if (phase == LFHeliCellPhase.HOLD)
        {
            m_HoldWriteStarted = false;
            m_HoldEndEmitted = false;
            m_HoldSign = 1;
            if ((m_WindowIndex % 2) == 0)
                m_HoldSign = -1;
            m_HoldN = m_WindowIndex + 1;
        }
        if (phase == LFHeliCellPhase.PRESTATE)
            m_PrestateQuietStart = -1;
        if (phase == LFHeliCellPhase.LAND)
        {
            m_SettledStart = -1;
            m_LandedStart = -1;
            m_LandMismatchLogged = false;
        }
        if (phase == LFHeliCellPhase.EXIT)
        {
            m_GetOutInjected = false;
            m_GetOutNextTryAt = -1;
        }
        if (phase == LFHeliCellPhase.WAIT_REENTRY)
            m_RearmIssued = false;
        if (phase == LFHeliCellPhase.WAIT_SEATED)
        {
            m_WaitSeatedWasSeated = false;
            m_WaitSeatedWasOwner = false;
            m_WaitSeatedHadForce = false;
            m_SeatedOwnerNoForceStart = -1;
        }

        EmitPhase();
    }

    protected void Abort(string reason)
    {
        int phaseAtAbort;

        if (m_Phase == LFHeliCellPhase.ABORTED || m_Phase == LFHeliCellPhase.DONE)
            return;
        phaseAtAbort = m_Phase;
        m_Phase = LFHeliCellPhase.ABORTED;
        m_CmdActive = false;
        EmitAbort(reason, phaseAtAbort);
    }

    protected void FinishOk()
    {
        if (m_Phase == LFHeliCellPhase.DONE || m_Phase == LFHeliCellPhase.ABORTED)
            return;
        EnterPhase(LFHeliCellPhase.DONE);
        m_CmdActive = false;
        EmitDone();
    }

    protected bool PhaseCommandsAxes(int phase)
    {
        if (phase == LFHeliCellPhase.WAIT_SEATED)
            return false;
        if (phase == LFHeliCellPhase.WAIT_REENTRY)
            return false;
        if (phase == LFHeliCellPhase.EXIT)
            return false;
        if (phase == LFHeliCellPhase.DONE)
            return false;
        if (phase == LFHeliCellPhase.ABORTED)
            return false;
        return true;
    }

    protected bool PhaseIsFlight(int phase)
    {
        if (phase == LFHeliCellPhase.TAKEOFF)
            return true;
        if (phase == LFHeliCellPhase.LEVEL)
            return true;
        if (phase == LFHeliCellPhase.PRESTATE)
            return true;
        if (phase == LFHeliCellPhase.HOVER)
            return true;
        if (phase == LFHeliCellPhase.HOLD)
            return true;
        if (phase == LFHeliCellPhase.FREE)
            return true;
        if (phase == LFHeliCellPhase.LAND)
            return true;
        return false;
    }

    protected void EmitPhase()
    {
        string line;

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=phase name=" + PhaseName(m_Phase);
        line = line + " t=" + ClipFloat(GetGame().GetTickTime());
        line = line + " agl=" + ClipFloat(m_LastAgl);
        line = line + " vy=" + ClipFloat(m_LastVy);
        line = line + " outR=" + ClipFloat(m_LastOutR);
        Print(line);
    }

    protected void EmitHoldStart()
    {
        string line;

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=hold_start axis=roll sign=" + SignText(m_HoldSign);
        line = line + " n=" + m_HoldN.ToString() + " t=" + ClipFloat(GetGame().GetTickTime());
        Print(line);
    }

    protected void EmitHoldEnd()
    {
        string line;
        float held;

        m_HoldEndEmitted = true;
        held = GetGame().GetTickTime() - m_HoldWriteStart;
        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=hold_end axis=roll sign=" + SignText(m_HoldSign);
        line = line + " n=" + m_HoldN.ToString() + " t=" + ClipFloat(GetGame().GetTickTime());
        line = line + " held=" + ClipFloat(held);
        Print(line);
    }

    protected void EmitPrestateForced()
    {
        string line;

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=prestate_forced n=" + (m_WindowIndex + 1).ToString();
        line = line + " t=" + ClipFloat(GetGame().GetTickTime());
        line = line + " outR=" + ClipFloat(m_LastOutR);
        Print(line);
    }

    protected void EmitAbort(string reason, int phaseAtAbort)
    {
        string line;

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=abort reason=" + reason;
        line = line + " t=" + ClipFloat(GetGame().GetTickTime());
        line = line + " agl=" + ClipFloat(m_LastAgl);
        line = line + " vy=" + ClipFloat(m_LastVy);
        line = line + " phase=" + PhaseName(phaseAtAbort);
        Print(line);
    }

    protected void EmitLandMismatch(int heliState, float agl, float speed)
    {
        string line;

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=land_mismatch state=" + heliState.ToString();
        line = line + " agl=" + ClipFloat(agl);
        line = line + " speed=" + ClipFloat(speed);
        Print(line);
    }

    protected void EmitDone()
    {
        string line;
        LFHeliSnapshot snap;
        int state;
        bool forceOn;
        bool probesOn;

        snap = null;
        state = -1;
        forceOn = false;
        probesOn = false;
        if (m_TargetHeli)
            m_TargetHeli.ScriptedPilotProbe(snap, state, forceOn, probesOn);

        line = "[LFHELI-CELL] v=1 side=O cell=" + m_CellName + " ev=done reason=ok t=" + ClipFloat(GetGame().GetTickTime());
        line = line + " agl=" + ClipFloat(m_LastAgl);
        line = line + " vy=" + ClipFloat(m_LastVy);
        line = line + " state=" + state.ToString();
        Print(line);
    }

    protected string PhaseName(int phase)
    {
        if (phase == LFHeliCellPhase.WAIT_SEATED)
            return "WAIT_SEATED";
        if (phase == LFHeliCellPhase.TAKEOFF)
            return "TAKEOFF";
        if (phase == LFHeliCellPhase.LEVEL)
            return "LEVEL";
        if (phase == LFHeliCellPhase.PRESTATE)
            return "PRESTATE";
        if (phase == LFHeliCellPhase.HOVER)
            return "HOVER";
        if (phase == LFHeliCellPhase.HOLD)
            return "HOLD";
        if (phase == LFHeliCellPhase.FREE)
            return "FREE";
        if (phase == LFHeliCellPhase.LAND)
            return "LAND";
        if (phase == LFHeliCellPhase.EXIT)
            return "EXIT";
        if (phase == LFHeliCellPhase.WAIT_REENTRY)
            return "WAIT_REENTRY";
        if (phase == LFHeliCellPhase.DONE)
            return "DONE";
        return "ABORTED";
    }

    protected string ClipFloat(float value)
    {
        string text;

        text = value.ToString();
        if (text.Length() <= FLOAT_TEXT_MAX)
            return text;
        return text.Substring(0, FLOAT_TEXT_MAX);
    }

    protected string SignText(int sign)
    {
        if (sign < 0)
            return "-1";
        return "+1";
    }
}
#endif

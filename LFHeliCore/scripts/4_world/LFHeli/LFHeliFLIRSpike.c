// ============================================================================
// OH-1 FLIR F0/F3a spike.
// Spectator-from-seat lifecycle + client vision modes/zoom.
// No P3D, gimbal, thermal entity paint, network vision state, or flight changes.
// ============================================================================


// Eye point of the sight, in MODEL space. Picked on the front lens of the FLIR ball with
// LFHeli_dev/tools/make_flir_viewer.py (2026-08-19): the previous value shared the ball's Y
// but sat 3.59 m aft of it along Z, so the operator looked from above and behind the mast.
// The sight assembly is roof-mounted and gimbals about (0, 1.6648, -2.5825); this point is
// 0.26 m forward of that centre, so it must orbit the gimbal once pitch/yaw are driven.
// Z is POSITIVE here. py3d reports this model's Z with the opposite sign to the engine
// (measured 2026-08-19: the eye placed at py3d Z -2.8433 landed on the tail boom, and the
// probe read GetDirection() = <0,0,+1> with the nose forward). Everything derived from the
// p3d - eye point, gimbal centres, island roles - must have Z negated before it is fed to
// ModelToWorld. The [LFHELI-FLIR-CAM] mpLanding/mpBeacon probe pins the sign each run.
static const vector LFHELI_FLIR_F0_LOCAL_OFFSET = "-0.002800 1.675500 2.843300";
// Nose direction in ENGINE model space. Yaw 0 points at model +Z (enconvert.c:355-368:
// AnglesToVector of yaw 45 returns <0.707107,0,0.707107>) and the probe confirmed the hull
// agrees: GetDirection() = <-0.005, -0.019, +0.9998> with the aircraft pointing where the
// pilot calls forward. The p3d geometry reads nose-at-negative-Z only because py3d flips
// the sign; do not "correct" this back without re-reading mpLanding from the probe.
// Length is the aim lever arm; 10 m keeps VectorToAngles well conditioned.
static const vector LFHELI_FLIR_F0_NOSE_DIR_MS = "0 0 10";
// Aim lever arm in metres. Only sets how far ahead the aim point is placed; the direction
// carries the angle, so this value never changes where the sight looks. It is long because
// the camera gets the eye and the aim point as world positions, and those resolve about
// 1 mm: over 10 m the rounding shook the picture by about a pixel at x8.
static const float LFHELI_FLIR_AIM_LEVER_M = 1000.0;
static const float LFHELI_FLIR_F0_ENTER_TIMEOUT_S = 5.0;
static const float LFHELI_FLIR_F0_EXIT_TIMEOUT_S = 5.0;
static const int LFHELI_FLIR_F0_WATCHDOG_MS = 250;
static const int LFHELI_FLIR_F0_CANCEL_TIMEOUT_MS = 5000;
// M1: RequestInterruptAction no-ops when !CanStoreInputUserData (actionmanagerclient.c:1280-1288).
// Budget is wall-clock time, not frames (~2 s for post-repossess channel free).
static const float LFHELI_FLIR_INTERRUPT_RETRY_S = 2.0;
// A2: private exclude group (not shared "menu"). Requires inputs.xml registration — see flir_fixes.md.
static const string LFHELI_FLIR_INPUT_EXCLUDE = "lfheliflir";
// Kept alongside the private group: a modded_inputs <exclude> resolving a vanilla
// <include> group is unverified, and an unresolved group would suppress nothing.
static const string LFHELI_FLIR_INPUT_EXCLUDE_FALLBACK = "menu";
// m3: FileExist poll interval for autotest flag (not every frame).
#ifdef DIAG
static const float LFHELI_FLIR_AUTOTEST_FLAG_POLL_S = 0.5;
static const int LFHELI_FLIR_AUTOTEST_FLAG_POLL_MS = 500;
#endif

// F3a vision (client-only). Cycle: normal -> NVG -> thermal -> normal.
static const int LFHELI_FLIR_VIS_NORMAL = 0;
static const int LFHELI_FLIR_VIS_NVG = 1;
static const int LFHELI_FLIR_VIS_THERMAL = 2;
static const int LFHELI_FLIR_ZOOM_MIN = 1;
// Raised from 4 on pilot request (2026-08-19). Zoom is a fov multiplier on vanilla's
// camera result, so the step is the divisor: x8 is an eighth of the base field.
static const int LFHELI_FLIR_ZOOM_MAX = 8;
// FOV unit factor (Math.RAD2DEG). GetUserFOV is radians (gameplay.c:1316-1317; plugincharplacement.c:66); kept for probe logs / fallback.
static const float LFHELI_FLIR_FOV_DEG_PER_RAD = 57.295779513;
// Thermal day/night threshold (ThermalScripts DayZPlayerCameraBase.c:60,106).
static const float LFHELI_FLIR_THERMAL_DAY_SUN_THRESHOLD = 0.75;
// false = PPERequester desat (M3). true = REQ_CAMERANV green (looks like NVG).
static const bool LFHELI_FLIR_THERMAL_USES_NV_REQUESTER = false;
// R3: set true if first-test raw wheel delta has inverted zoom direction.
static const bool LFHELI_FLIR_WHEEL_INVERT = false;

// M3 thermal saturation requester moved to scripts/3_game/LFHeli/
// LFHeliFLIRThermalPPE.c: a modded class must be declared in the module that
// owns the base class (PPERequesterBank is 3_game). Referencing the bank from
// here is fine - 3_game compiles first.

// Autotest hook flag (TEST-ONLY). Presence arms both halves; absence re-arms state.

// Harness drops the same relative name into client AND server profiles.
#ifdef DIAG
static const string LFHELI_FLIR_AUTOTEST_FLAG = "$profile:lfheli_flir_autotest.txt";
static const float LFHELI_FLIR_AUTOTEST_RADIUS_M = 30.0;
#endif
static const int LFHELI_FLIR_AUTOTEST_CREW_INDEX = 1;
#ifdef DIAG
static const int LFHELI_FLIR_AUTOTEST_SETTLE_FRAMES = 15;
// Fail-closed stage budgets (engine needs AUTO_CONDITION_ON_SPAWN ~700 ms first).
static const int LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_MS = 10000;
static const float LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_S = 10.0;
static const int LFHELI_FLIR_AUTOTEST_SEAT_RETRY_MS = 500;
static const float LFHELI_FLIR_AUTOTEST_SEAT_RETRY_S = 0.5;
static const int LFHELI_FLIR_AUTOTEST_SEAT_MAX_ATTEMPTS = 6;
#endif

// MissionBaseWorld lives in 4_World. PlayerBase can therefore set the ResetGUI
// transition flag without an invalid dependency on the 5_Mission layer.

modded class MissionBaseWorld
{
    protected bool m_LFHeliFLIRSkipResetGUI;

    void LFHeliFLIR_SetSkipResetGUI(bool skip)
    {
        m_LFHeliFLIRSkipResetGUI = skip;
    }
};

#ifdef SERVER

class LFHeliFLIRServerEntry
{
    PlayerBase m_Player;
    PlayerIdentity m_Identity;
    LFHeli_Base m_Heli;
    int m_Generation;
    bool m_CancelRequested;
    int m_CancelStartedMs;
};

class LFHeliFLIRServerSession
{
    protected static ref array<ref LFHeliFLIRServerEntry> s_Entries;
    protected static int s_NextGeneration;
    protected static bool s_WatchdogQueued;

    protected static void EnsureEntries()
    {
        if (!s_Entries)
            s_Entries = new array<ref LFHeliFLIRServerEntry>;
    }

    protected static int FindPlayerIndex(PlayerBase player)
    {
        int i;
        EnsureEntries();
        for (i = 0; i < s_Entries.Count(); i = i + 1)
        {
            if (s_Entries[i] && s_Entries[i].m_Player == player)
                return i;
        }
        return -1;
    }

    protected static int FindHeliIndex(LFHeli_Base heli)
    {
        int i;
        EnsureEntries();
        for (i = 0; i < s_Entries.Count(); i = i + 1)
        {
            if (s_Entries[i] && s_Entries[i].m_Heli == heli)
                return i;
        }
        return -1;
    }

    protected static int FindIdentityIndex(PlayerIdentity identity)
    {
        int i;
        string identityId;

        EnsureEntries();
        if (!identity)
            return -1;

        identityId = identity.GetId();
        for (i = 0; i < s_Entries.Count(); i = i + 1)
        {
            if (s_Entries[i] && s_Entries[i].m_Identity && s_Entries[i].m_Identity.GetId() == identityId)
                return i;
        }
        return -1;
    }

    static bool HasPlayer(PlayerBase player)
    {
        return FindPlayerIndex(player) != -1;
    }

    static void Dispatch(PlayerBase player, PlayerIdentity sender, int rpcType, ParamsReadContext ctx)
    {
        if (rpcType == LFHeli_Base.LFHELI_RPC_FLIR_ENTER_REQUEST)
        {
            HandleEnterRequest(player, sender, ctx);
            return;
        }

        if (rpcType == LFHeli_Base.LFHELI_RPC_FLIR_EXIT_REQUEST)
        {
            HandleExitRequest(player, sender, ctx);
            return;
        }
    }

    protected static void HandleEnterRequest(PlayerBase player, PlayerIdentity sender, ParamsReadContext ctx)
    {
        int netLow;
        int netHigh;
        Object resolvedObject;
        LFHeli_Base heli;
        PlayerIdentity playerIdentity;
        LFHeliFLIRServerEntry entry;
        vector cameraPosition;

        if (!ctx.Read(netLow))
            return;
        if (!ctx.Read(netHigh))
            return;
        if (!player || !sender)
            return;

        playerIdentity = player.GetIdentity();
        if (!playerIdentity || playerIdentity.GetId() != sender.GetId())
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "identity");
            return;
        }

        resolvedObject = GetGame().GetObjectByNetworkId(netLow, netHigh);
        if (!Class.CastTo(heli, resolvedObject))
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "vehicle");
            return;
        }

        if (!heli.LFHeliHasFlir())
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "no_flir");
            return;
        }

        if (!player.IsAlive() || player.IsUnconscious())
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "operator_state");
            return;
        }

        if (!heli.IsAlive() || heli.IsRuined() || !heli.EngineIsOn())
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "engine_or_health");
            return;
        }

        if (heli.CrewMember(1) != player)
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "seat");
            return;
        }

        if (FindPlayerIndex(player) != -1 || FindHeliIndex(heli) != -1)
        {
            SendEnterResult(player, sender, false, 0, netLow, netHigh, "busy");
            return;
        }

        s_NextGeneration = s_NextGeneration + 1;
        if (s_NextGeneration <= 0)
            s_NextGeneration = 1;

        entry = new LFHeliFLIRServerEntry;
        entry.m_Player = player;
        entry.m_Identity = sender;
        entry.m_Heli = heli;
        entry.m_Generation = s_NextGeneration;
        entry.m_CancelRequested = false;
        entry.m_CancelStartedMs = 0;
        s_Entries.Insert(entry);

        // No SelectPlayer/SelectSpectator: the operator keeps the pawn and the seat for the
        // whole session. The server side is now pure bookkeeping - validation, the entry
        // table and the watchdog - which is also why nothing here has to be undone on exit.
        SendEnterAccepted(player, sender, entry.m_Generation, netLow, netHigh, heli);
        Print("[LFHELI-FLIR-F0] server enter gen=" + entry.m_Generation.ToString() + " player=" + sender.GetName());
        ScheduleWatchdog();
    }

    // The client chooses this string and the server both logs it and echoes it back, so it
    // must not carry newlines or arbitrary bytes into a log that the test parsers read by
    // tag. Normalise to [a-z0-9_], 32 chars max; every other byte becomes '_'.
    protected static string SanitizeExitReason(string reason)
    {
        string lowered;
        string sanitized;
        string c;
        int i;
        int count;
        int code;

        if (reason == "")
            return "";

        lowered = reason;
        lowered.ToLower();
        count = lowered.Length();
        if (count > 32)
            count = 32;

        sanitized = "";
        for (i = 0; i < count; i = i + 1)
        {
            c = lowered.Get(i);
            code = c.ToAscii();
            if ((code >= 97 && code <= 122) || (code >= 48 && code <= 57) || code == 95)
                sanitized = sanitized + c;
            else
                sanitized = sanitized + "_";
        }
        return sanitized;
    }

    protected static void HandleExitRequest(PlayerBase player, PlayerIdentity sender, ParamsReadContext ctx)
    {
        int generation;
        string reason;
        int index;
        LFHeliFLIRServerEntry entry;

        if (!ctx.Read(generation))
            return;
        if (!ctx.Read(reason))
            return;
        reason = SanitizeExitReason(reason);
        if (!player || !sender)
            return;

        index = FindIdentityIndex(sender);
        if (index < 0)
            return;

        entry = s_Entries[index];
        if (!entry || entry.m_Player != player)
            return;
        if (generation != 0 && generation != entry.m_Generation)
            return;

        SendExitConfirm(entry, reason);
        Print("[LFHELI-FLIR-F0] server exit gen=" + entry.m_Generation.ToString() + " reason=" + reason);
        s_Entries.Remove(index);
    }

    protected static void SendEnterResult(PlayerBase player, PlayerIdentity identity, bool accepted, int generation, int netLow, int netHigh, string reason)
    {
        ScriptRPC rpc;

        if (!player || !identity)
            return;

        rpc = new ScriptRPC;
        rpc.Write(accepted);
        rpc.Write(generation);
        rpc.Write(netLow);
        rpc.Write(netHigh);
        rpc.Write(reason);
        rpc.Send(player, LFHeli_Base.LFHELI_RPC_FLIR_ENTER_RESULT, true, identity);
    }

    // Success-only result. Rejections keep SendEnterResult's five-field layout; the accepted
    // path appends the effective FLIR pan limits so a remote operator uses the values the
    // server validated instead of a local profile file.
    protected static void SendEnterAccepted(PlayerBase player, PlayerIdentity identity, int generation, int netLow, int netHigh, LFHeli_Base heli)
    {
        ScriptRPC rpc;
        float yawLimitDeg;
        float pitchLimitDeg;
        float speedDegS;

        if (!player || !identity)
            return;

        if (heli)
            heli.LFHeliGetFlirPanLimits(yawLimitDeg, pitchLimitDeg, speedDegS);
        else
        {
            yawLimitDeg = LFHeliTuningData.FLIR_PAN_YAW_LIMIT_DEG;
            pitchLimitDeg = LFHeliTuningData.FLIR_PAN_PITCH_LIMIT_DEG;
            speedDegS = LFHeliTuningData.FLIR_PAN_SPEED_DEG_S;
        }

        rpc = new ScriptRPC;
        rpc.Write(true);
        rpc.Write(generation);
        rpc.Write(netLow);
        rpc.Write(netHigh);
        rpc.Write("ok");
        rpc.Write(yawLimitDeg);
        rpc.Write(pitchLimitDeg);
        rpc.Write(speedDegS);
        rpc.Send(player, LFHeli_Base.LFHELI_RPC_FLIR_ENTER_RESULT, true, identity);
    }

    protected static void SendForceExit(LFHeliFLIRServerEntry entry, string reason)
    {
        ScriptRPC rpc;

        if (!entry || !entry.m_Player || !entry.m_Identity)
            return;

        rpc = new ScriptRPC;
        rpc.Write(entry.m_Generation);
        rpc.Write(reason);
        rpc.Send(entry.m_Player, LFHeli_Base.LFHELI_RPC_FLIR_FORCE_EXIT, true, entry.m_Identity);
    }

    protected static void SendExitConfirm(LFHeliFLIRServerEntry entry, string reason)
    {
        ScriptRPC rpc;

        if (!entry || !entry.m_Player || !entry.m_Identity)
            return;

        rpc = new ScriptRPC;
        rpc.Write(entry.m_Generation);
        rpc.Write(reason);
        rpc.Send(entry.m_Player, LFHeli_Base.LFHELI_RPC_FLIR_EXIT_CONFIRM, true, entry.m_Identity);
    }

    protected static void RequestCancel(LFHeliFLIRServerEntry entry, string reason)
    {
        if (!entry || entry.m_CancelRequested)
            return;

        entry.m_CancelRequested = true;
        entry.m_CancelStartedMs = GetGame().GetTime();
        SendForceExit(entry, reason);
        Print("[LFHELI-FLIR-F0] server cancel gen=" + entry.m_Generation.ToString() + " reason=" + reason);
    }

    // True while the server table still holds a FLIR session for this hull. The exit resync
    // (LFHeli_Base.ExitRemoteResync) must not destroy the client instance underneath a live
    // camera session: the client Tick would then take the ForceCleanupLocal("session_invalid")
    // path, which does not send FLIR_EXIT_REQUEST, so the operator can be left spectating.
    static bool HasSessionForHeli(LFHeli_Base heli)
    {
        if (!heli)
            return false;
        return FindHeliIndex(heli) >= 0;
    }

    static void CancelForHeli(LFHeli_Base heli, string reason)
    {
        int index = FindHeliIndex(heli);
        if (index < 0)
            return;

        RequestCancel(s_Entries[index], reason);
    }

    protected static bool IsEntryConnected(LFHeliFLIRServerEntry entry)
    {
        Man identityPlayer;

        if (!entry || !entry.m_Identity || !entry.m_Player)
            return false;

        identityPlayer = entry.m_Identity.GetPlayer();
        return identityPlayer == entry.m_Player;
    }

    protected static string InvalidReason(LFHeliFLIRServerEntry entry)
    {
        if (!entry || !entry.m_Player || !entry.m_Heli)
            return "entity";
        if (!entry.m_Player.IsAlive())
            return "operator_dead";
        if (entry.m_Player.IsUnconscious())
            return "operator_unconscious";
        if (!entry.m_Heli.IsAlive() || entry.m_Heli.IsRuined())
            return "heli_destroyed";
        if (!entry.m_Heli.EngineIsOn())
            return "engine_stop";
        if (entry.m_Heli.CrewMember(1) != entry.m_Player)
            return "seat";
        return "";
    }

    protected static void ScheduleWatchdog()
    {
        EnsureEntries();
        if (s_WatchdogQueued || s_Entries.Count() == 0)
            return;

        s_WatchdogQueued = true;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Watchdog, LFHELI_FLIR_F0_WATCHDOG_MS, false);
    }

    protected static void Watchdog()
    {
        int i;
        string reason;
        LFHeliFLIRServerEntry entry;

        s_WatchdogQueued = false;
        EnsureEntries();

        for (i = s_Entries.Count() - 1; i >= 0; i = i - 1)
        {
            entry = s_Entries[i];
            if (!IsEntryConnected(entry))
            {
                Print("[LFHELI-FLIR-F0] server disconnect cleanup");
                s_Entries.Remove(i);
                continue;
            }

            if (entry.m_CancelRequested)
            {
                if ((GetGame().GetTime() - entry.m_CancelStartedMs) >= LFHELI_FLIR_F0_CANCEL_TIMEOUT_MS)
                {
                    g_Game.SelectPlayer(entry.m_Identity, entry.m_Player);
                    SendExitConfirm(entry, "server_cancel_timeout");
                    Print("[LFHELI-FLIR-F0] server forced cancel timeout gen=" + entry.m_Generation.ToString());
                    s_Entries.Remove(i);
                }
                continue;
            }

            reason = InvalidReason(entry);
            if (reason != "")
                RequestCancel(entry, reason);
        }

        ScheduleWatchdog();
    }
};

#ifdef DIAG
// Flag-gated FLIR F0 autotest (server half). FileExist gate only when disarmed.
// Seats crew index 1 and starts the engine so HandleEnterRequest can accept
// the client RequestEnter. Re-arms when the flag file disappears.
class LFHeliFLIRAutotestServer
{
    protected static bool s_FlagWasPresent;
    protected static bool s_FlagLogged;
    protected static bool s_EngineCmdLogged;
    protected static bool s_EngineOnLogged;
    protected static bool s_SeatCmdLogged;
    protected static bool s_SeatFixedLogged;
    protected static bool s_Done;
    protected static bool s_Aborted;
    protected static int s_SeatStageStartMs;
    protected static int s_EngineStageStartMs;
    protected static int s_LastSeatCmdMs;
    protected static int s_SeatAttempts;
    // m3: cached FileExist result; polled on an interval, not every frame.
    protected static int s_LastFlagPollMs;
    protected static bool s_FlagPresentCached;
    protected static ref array<Man> s_Players;
    protected static ref array<Object> s_Objects;
    protected static ref array<CargoBase> s_ProxyCargos;

    protected static void EnsureBuffers()
    {
        if (!s_Players)
            s_Players = new array<Man>;
        if (!s_Objects)
            s_Objects = new array<Object>;
        if (!s_ProxyCargos)
            s_ProxyCargos = new array<CargoBase>;
    }

    protected static void ResetState()
    {
        s_FlagLogged = false;
        s_EngineCmdLogged = false;
        s_EngineOnLogged = false;
        s_SeatCmdLogged = false;
        s_SeatFixedLogged = false;
        s_Done = false;
        s_Aborted = false;
        s_SeatStageStartMs = 0;
        s_EngineStageStartMs = 0;
        s_LastSeatCmdMs = 0;
        s_SeatAttempts = 0;
    }

    protected static void Abort(string reason)
    {
        if (s_Aborted || s_Done)
            return;

        s_Aborted = true;
        s_Done = true;
        Print("[LFHELI-FLIR-AUTOTEST] abort (server) reason=" + reason);
    }

    protected static void ResolvePair(out PlayerBase outPlayer, out LFHeli_Base outHeli)
    {
        int i;
        int j;
        Man man;
        PlayerBase player;
        Object obj;
        LFHeli_Base heli;
        float dist;
        float bestDist;
        PlayerBase bestPlayer;
        LFHeli_Base bestHeli;

        outPlayer = null;
        outHeli = null;
        bestDist = LFHELI_FLIR_AUTOTEST_RADIUS_M + 1.0;
        bestPlayer = null;
        bestHeli = null;

        EnsureBuffers();
        s_Players.Clear();
        GetGame().GetPlayers(s_Players);

        for (i = 0; i < s_Players.Count(); i = i + 1)
        {
            man = s_Players[i];
            player = PlayerBase.Cast(man);
            if (!player)
                continue;
            if (!player.IsAlive() || player.IsUnconscious())
                continue;

            s_Objects.Clear();
            s_ProxyCargos.Clear();
            GetGame().GetObjectsAtPosition3D(player.GetPosition(), LFHELI_FLIR_AUTOTEST_RADIUS_M, s_Objects, s_ProxyCargos);

            for (j = 0; j < s_Objects.Count(); j = j + 1)
            {
                obj = s_Objects[j];
                if (!Class.CastTo(heli, obj))
                    continue;
                if (!heli.IsAlive() || heli.IsRuined())
                    continue;

                dist = vector.Distance(player.GetPosition(), heli.GetPosition());
                if (dist > LFHELI_FLIR_AUTOTEST_RADIUS_M)
                    continue;
                if (dist >= bestDist)
                    continue;

                bestDist = dist;
                bestPlayer = player;
                bestHeli = heli;
            }
        }

        outPlayer = bestPlayer;
        outHeli = bestHeli;
    }

    protected static void CommandSeat(PlayerBase player, LFHeli_Base heli)
    {
        int seat;
        int nowMs;
        HumanCommandVehicle vehCommand;
        Transport existingTransport;

        nowMs = GetGame().GetTime();
        if (s_SeatAttempts > 0 && (nowMs - s_LastSeatCmdMs) < LFHELI_FLIR_AUTOTEST_SEAT_RETRY_MS)
            return;

        if (s_SeatAttempts >= LFHELI_FLIR_AUTOTEST_SEAT_MAX_ATTEMPTS)
        {
            Abort("seat_timeout");
            return;
        }

        seat = heli.GetSeatAnimationType(LFHELI_FLIR_AUTOTEST_CREW_INDEX);
        vehCommand = player.GetCommand_Vehicle();
        if (vehCommand)
        {
            existingTransport = vehCommand.GetTransport();
            if (existingTransport == heli)
            {
                vehCommand.SwitchSeat(LFHELI_FLIR_AUTOTEST_CREW_INDEX, seat);
            }
            else
            {
                Abort("player_in_other_vehicle");
                return;
            }
        }
        else
        {
            vehCommand = player.StartCommand_Vehicle(heli, LFHELI_FLIR_AUTOTEST_CREW_INDEX, seat);
            if (vehCommand)
                vehCommand.SetVehicleType(heli.GetAnimInstance());
        }

        s_SeatAttempts = s_SeatAttempts + 1;
        s_LastSeatCmdMs = nowMs;

        if (!s_SeatCmdLogged)
        {
            s_SeatCmdLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] seat commanded (server) crew=" + LFHELI_FLIR_AUTOTEST_CREW_INDEX.ToString());
        }
    }

    protected static bool PollAutotestFlag()
    {
        int nowMs;

        nowMs = GetGame().GetTime();
        if (s_LastFlagPollMs == 0 || (nowMs - s_LastFlagPollMs) >= LFHELI_FLIR_AUTOTEST_FLAG_POLL_MS)
        {
            s_LastFlagPollMs = nowMs;
            s_FlagPresentCached = FileExist(LFHELI_FLIR_AUTOTEST_FLAG);
        }
        return s_FlagPresentCached;
    }

    static void OnMissionUpdate()
    {
        bool flagPresent;
        PlayerBase player;
        LFHeli_Base heli;
        Human occupant;
        int nowMs;

        flagPresent = PollAutotestFlag();
        if (s_FlagWasPresent && !flagPresent)
        {
            ResetState();
            s_FlagWasPresent = false;
            Print("[LFHELI-FLIR-AUTOTEST] disarmed (server)");
            return;
        }

        s_FlagWasPresent = flagPresent;
        if (!flagPresent)
            return;

        if (s_Done || s_Aborted)
            return;

        if (!s_FlagLogged)
        {
            s_FlagLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] flag detected (server)");
        }

        ResolvePair(player, heli);
        if (!player || !heli)
            return;

        if (!player.IsAlive() || player.IsUnconscious())
        {
            Abort("operator_state");
            return;
        }

        if (!heli.IsAlive() || heli.IsRuined())
        {
            Abort("heli_destroyed");
            return;
        }

        occupant = heli.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX);
        if (occupant && occupant != player)
        {
            Abort("seat_occupied");
            return;
        }

        nowMs = GetGame().GetTime();

        if (!heli.EngineIsOn())
        {
            if (s_EngineStageStartMs == 0)
                s_EngineStageStartMs = nowMs;

            if ((nowMs - s_EngineStageStartMs) >= LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_MS)
            {
                Abort("engine_timeout");
                return;
            }

            // EngineStart fails before OnDebugSpawn auto-condition (~700 ms after spawn; LFHeli_Base.c:449-451).
            heli.EngineStart();
            if (!s_EngineCmdLogged)
            {
                s_EngineCmdLogged = true;
                Print("[LFHELI-FLIR-AUTOTEST] engine start commanded (server)");
            }
        }
        else if (!s_EngineOnLogged)
        {
            s_EngineOnLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] engine running (server)");
        }

        if (heli.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX) != player)
        {
            if (s_SeatStageStartMs == 0)
                s_SeatStageStartMs = nowMs;

            if ((nowMs - s_SeatStageStartMs) >= LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_MS)
            {
                Abort("seat_timeout");
                return;
            }

            CommandSeat(player, heli);
            return;
        }

        if (!s_SeatFixedLogged)
        {
            s_SeatFixedLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] seat fixed (server) crew=" + LFHELI_FLIR_AUTOTEST_CREW_INDEX.ToString());
        }

        if (heli.EngineIsOn() && heli.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX) == player)
        {
            s_Done = true;
            Print("[LFHELI-FLIR-AUTOTEST] server half ready (seat+engine)");
        }
    }
};
#endif

#endif

#ifndef SERVER

class LFHeliFLIRClientSession

{
    protected static ref LFHeliFLIRClientSession s_Instance;

    // M1: interrupt retry survives ForceCleanupLocal / session null (static).
    protected static PlayerBase s_InterruptRetryPlayer;
    protected static float s_InterruptRetryRemainingS;

    protected PlayerBase m_PlayerRef;
    protected LFHeli_Base m_HeliRef;
    // Kept declared but never assigned: the sight no longer owns a Camera entity.
    protected Camera m_Camera;
    // Eye and aim point of the sight in the MODEL space of the airframe, where only the pan
    // moves them. LFHeliFLIRViewPose puts them in the world.
    protected static vector s_ViewEyeMS;
    protected static vector s_ViewAimMS;
    protected static bool s_ViewActive;
    protected bool m_PendingEnter;
    protected bool m_ActivationPending;
    protected bool m_Active;
    protected int m_ExitPhase;
    protected int m_Generation;
    protected float m_EnterTimer;
    protected float m_ExitTimer;
    protected bool m_ExitInputArmed;
    protected bool m_InputExcludeActive;
    // Perspective the operator had before the sight took over, restored on every exit.
    protected bool m_WasThirdPersonBeforeFLIR;
    protected bool m_CamProbeDone;
    // Edge state for ESC/Space exit and Q vision cycle (KeyState under exclude).
    protected bool m_ExitHeld;
    protected bool m_QHeld;
    protected bool m_ZoomInHeld;
    protected bool m_ZoomOutHeld;
    // G10-b: true only after this session called SetDisabled(true). Restore calls
    // SetDisabled(false) only while this flag is set, on every exit path.
    protected bool m_HicDisabledByFLIR;
    // G10-c: refcount-style game focus lock (ChangeGameFocus +1/-1).
    protected bool m_FocusLockedByFLIR;
    // True only after this session actually hid the HUD/quickbar; RestoreHUD is a no-op otherwise.
    protected bool m_HudHiddenByFLIR;
    // G9: pan offsets relative to heli orientation (deg). Applied inside
    // UpdateCameraTransform so the per-tick heli rewrite cannot wipe them.
    protected float m_FlirYaw;
    protected float m_FlirPitch;
    protected float m_PanYawLimitDeg;
    protected float m_PanPitchLimitDeg;
    protected float m_PanSpeedDegS;
    // Effective pan limits pushed by the server in the enter-result RPC. Valid only when
    // the received flag is set: a remote operator no longer reads a local profile JSON.
    protected bool m_ServerPanLimitsReceived;
    protected float m_ServerPanYawLimitDeg;
    protected float m_ServerPanPitchLimitDeg;
    protected float m_ServerPanSpeedDegS;
    protected int m_VisionMode;
    protected int m_ZoomStep;
    protected float m_BaseFOVRad;
    protected bool m_NVRequesterActive;
    protected bool m_ThermalRequesterActive;
    // True only after FLIR applied legacy PPEffects statics that must be reset.
    protected bool m_VisionPPActive;
    protected int m_LastThermalDay;
    protected float m_LastThermalSunMoon;

    protected static LFHeliFLIRClientSession Get()

    {
        if (!s_Instance)
            s_Instance = new LFHeliFLIRClientSession;
        return s_Instance;
    }

    static bool IsBusy()
    {
        if (!s_Instance)
            return false;
        return s_Instance.m_PendingEnter || s_Instance.m_ActivationPending || s_Instance.m_Active || s_Instance.m_ExitPhase != 0;
    }

    static void RequestEnter(PlayerBase player, LFHeli_Base heli)
    {
        LFHeliFLIRClientSession session = Get();
        session.RequestEnterInternal(player, heli);
    }

    static void HandleEnterResult(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        Get().ReadEnterResult(rpcTarget, ctx);
    }

    static void HandleForceExit(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        Get().ReadForceExit(rpcTarget, ctx);
    }

    static void HandleExitConfirm(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        Get().ReadExitConfirm(rpcTarget, ctx);
    }

    static void TickClient(float timeSlice)
    {
        // M1: runs even when s_Instance was cleared by ForceCleanupLocal.
        TickInterruptRetry(timeSlice);
        if (s_Instance)
            s_Instance.Tick(timeSlice);
    }

    static void ResetClient()
    {
        if (!s_Instance)
            return;

        s_Instance.ForceCleanupLocal("mission_finish");
        s_Instance = null;
    }

    // M1: arm post-cleanup interrupt retries (static; survives session reset).
    protected static void ScheduleInterruptRetry(PlayerBase player)
    {
        if (!player)
            return;
        s_InterruptRetryPlayer = player;
        s_InterruptRetryRemainingS = LFHELI_FLIR_INTERRUPT_RETRY_S;
    }

    protected static void ClearInterruptRetry()
    {
        s_InterruptRetryPlayer = null;
        s_InterruptRetryRemainingS = 0;
    }

    // M1: time budget; do not burn budget on frames without a valid player.
    protected static void TickInterruptRetry(float timeSlice)
    {
        ActionManagerClient actionManager;
        float dt;

        if (s_InterruptRetryRemainingS <= 0)
            return;

        if (!s_InterruptRetryPlayer)
        {
            Print("[LFHELI-FLIR-F0] interrupt_retry result=gave_up reason=no_player");
            ClearInterruptRetry();
            return;
        }

        if (!ScriptInputUserData.CanStoreInputUserData())
        {
            dt = timeSlice;
            if (dt != dt || dt < 0)
                dt = 0;
            s_InterruptRetryRemainingS = s_InterruptRetryRemainingS - dt;
            if (s_InterruptRetryRemainingS <= 0)
            {
                Print("[LFHELI-FLIR-F0] interrupt_retry result=gave_up reason=can_store_timeout");
                ClearInterruptRetry();
            }
            return;
        }

        actionManager = ActionManagerClient.Cast(s_InterruptRetryPlayer.GetActionManager());
        if (actionManager)
            actionManager.RequestInterruptAction();
        Print("[LFHELI-FLIR-F0] interrupt_retry result=sent");
        ClearInterruptRetry();
    }

    // B1: clear MissionBaseWorld skip flag without needing a player ref.
    protected static void ClearSkipResetGUIFlag()
    {
        MissionBaseWorld missionWorld;

        missionWorld = MissionBaseWorld.Cast(g_Game.GetMission());
        if (missionWorld)
            missionWorld.LFHeliFLIR_SetSkipResetGUI(false);
    }

    // m1: null-safe NV requester access (GetRequester may return null and only Debug.Log).
    protected static PPERequesterBase GetCameraNVRequester()
    {
        return PPERequesterBank.GetRequester(PPERequesterBank.REQ_CAMERANV);
    }

    protected static PPERequesterBase GetFLIRThermalRequester()
    {
        return PPERequesterBank.GetRequester(PPERequesterBank.REQ_LFHELI_FLIR_THERMAL);
    }

    protected void RequestEnterInternal(PlayerBase player, LFHeli_Base heli)
    {
        int netLow;
        int netHigh;
        ScriptRPC rpc;

        Print("[LFHELI-FLIR-F0] client enter request begin busy=" + IsBusy().ToString());
        if (IsBusy() || !player || !heli)
            return;

        m_PlayerRef = player;
        m_HeliRef = heli;
        m_PendingEnter = true;
        m_ActivationPending = false;
        m_Active = false;
        s_ViewActive = false;
        m_ExitPhase = 0;
        m_Generation = 0;
        m_EnterTimer = 0;
        m_ExitTimer = 0;

        heli.GetNetworkID(netLow, netHigh);
        player.LFHeliFLIR_SetSkipOnSelectPlayer(true);

        rpc = new ScriptRPC;
        rpc.Write(netLow);
        rpc.Write(netHigh);
        rpc.Send(player, LFHeli_Base.LFHELI_RPC_FLIR_ENTER_REQUEST, true, null);
        Print("[LFHELI-FLIR-F0] client enter request low=" + netLow.ToString() + " high=" + netHigh.ToString());
    }

    // Reads the three pan limits appended to an accepted enter result, in the order
    // SendEnterAccepted writes them. False on a malformed tail: the caller keeps defaults.
    protected bool ReadServerPanLimits(ParamsReadContext ctx)
    {
        float panYawLimitDeg;
        float panPitchLimitDeg;
        float panSpeedDegS;

        if (!ctx.Read(panYawLimitDeg))
            return false;
        if (!ctx.Read(panPitchLimitDeg))
            return false;
        if (!ctx.Read(panSpeedDegS))
            return false;

        m_ServerPanYawLimitDeg = panYawLimitDeg;
        m_ServerPanPitchLimitDeg = panPitchLimitDeg;
        m_ServerPanSpeedDegS = panSpeedDegS;
        return true;
    }

    protected void ReadEnterResult(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        bool accepted;
        int generation;
        int netLow;
        int netHigh;
        string reason;
        Object resolvedObject;
        LFHeli_Base resolvedHeli;

        m_ServerPanLimitsReceived = false;

        if (!ctx.Read(accepted))
            return;
        if (!ctx.Read(generation))
            return;
        if (!ctx.Read(netLow))
            return;
        if (!ctx.Read(netHigh))
            return;
        if (!ctx.Read(reason))
            return;

        if (!m_PendingEnter || rpcTarget != m_PlayerRef)
            return;

        if (!accepted)
        {
            Print("[LFHELI-FLIR-F0] client enter rejected reason=" + reason);
            ClearRejectedEnter();
            return;
        }

        // Accepted results append the three limits after reason, in the same order as
        // SendEnterAccepted. A malformed tail leaves the flag false so CapturePanLimits keeps
        // the schema defaults.
        m_ServerPanLimitsReceived = ReadServerPanLimits(ctx);

        resolvedObject = GetGame().GetObjectByNetworkId(netLow, netHigh);
        if (Class.CastTo(resolvedHeli, resolvedObject))
            m_HeliRef = resolvedHeli;

        m_Generation = generation;
        m_PendingEnter = false;
        m_ActivationPending = true;
        Print("[LFHELI-FLIR-F0] client enter confirmed gen=" + generation.ToString());
    }

    protected void ReadForceExit(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        int generation;
        string reason;

        if (!ctx.Read(generation))
            return;
        if (!ctx.Read(reason))
            return;
        if (rpcTarget != m_PlayerRef)
            return;
        if (m_Generation == 0 || generation != m_Generation)
            return;

        BeginExit(reason);
    }

    protected void ReadExitConfirm(PlayerBase rpcTarget, ParamsReadContext ctx)
    {
        int generation;
        string reason;

        if (!ctx.Read(generation))
            return;
        if (!ctx.Read(reason))
            return;
        if (rpcTarget != m_PlayerRef)
            return;
        if (m_Generation != 0)
        {
            if (generation != m_Generation)
                return;
        }
        else if (m_ExitPhase != 2)
        {
            return;
        }

        Print("[LFHELI-FLIR-F0] client exit confirmed gen=" + generation.ToString() + " reason=" + reason);
        ForceCleanupLocal("confirmed");
    }

    protected void Tick(float timeSlice)
    {
        string invalidReason;
        float pitchPhase;
        bool uiBlocksKeys;
        UIManager uiManager;

        if (timeSlice != timeSlice || timeSlice <= 0)
            return;

        // FIX-3: server may drop the entry on disconnect without RPC (Watchdog Remove only).
        // Destroyed Managed refs become null; local cleanup restores controller/HUD.
        if (m_PendingEnter || m_ActivationPending || m_Active || m_ExitPhase != 0)
        {
            if (!m_PlayerRef || !m_HeliRef)
            {
                ForceCleanupLocal("session_invalid");
                return;
            }
        }

        if (m_PendingEnter)
        {
            m_EnterTimer = m_EnterTimer + timeSlice;
            if (m_EnterTimer >= LFHELI_FLIR_F0_ENTER_TIMEOUT_S)
                BeginExit("enter_timeout");
        }

        if (m_ActivationPending)
            ActivateConfirmedCamera();

        if (m_ExitPhase == 2)
        {
            m_ExitTimer = m_ExitTimer + timeSlice;
            // Exit-confirm silence: server gone after BeginExit with no RPC.
            if (m_ExitTimer >= LFHELI_FLIR_F0_EXIT_TIMEOUT_S)
                ForceCleanupLocal("exit_timeout");
            return;
        }

        if (!m_Active)
            return;


        invalidReason = InvalidClientReason();
        if (invalidReason != "")
        {
            BeginExit(invalidReason);
            return;
        }

        // KeyState is raw keyboard state and keeps reporting while the chat or a menu is open.
        uiBlocksKeys = false;
        uiManager = g_Game.GetUIManager();
        if (uiManager && uiManager.GetMenu())
            uiBlocksKeys = true;

        if (uiBlocksKeys)
        {
            // Force a release before ESC/Space count again once the menu closes.
            m_ExitInputArmed = false;
        }
        else
        {
            UpdatePanInput(timeSlice);
        }
        // Operator-local probe: does the engine animate hull faces against a bone?
        // The doors answered no on 2026-07-29 and only moved once they became
        // sub-p3d proxies. If the ball tilts here, `flir` is the exception and the
        // proxy extraction is unnecessary. Phase 0.5 is zero pitch.
        pitchPhase = (m_FlirPitch + 45.0) / 90.0;
        m_HeliRef.SetAnimationPhaseNow("flir_pitch", pitchPhase);
        UpdateCameraTransform();
        if (!uiBlocksKeys)
        {
            UpdateExitInput(timeSlice);
            ProbeMouseWheel();
            ProbeZoomKeys();
        }
    }

    protected void ActivateConfirmedCamera()
    {
        m_ActivationPending = false;
        if (!m_PlayerRef || !m_HeliRef)
        {
            BeginExit("activation_refs");
            return;
        }

        CapturePanLimits();
        m_FlirYaw = 0;
        m_FlirPitch = 0;
        UpdateCameraTransform();

        // A sight is a first-person instrument. Entering in 3rd person left the operator
        // in the vanilla vehicle 3rd-person camera (dayzplayerimplement.c:2861-2868 picks
        // it whenever m_Camera3rdPerson is set), which is what the pilot reported on
        // 2026-08-19: FLIR "open" but the view still outside the aircraft. Remember the
        // perspective and restore it on every exit path (getter/setter :300/:305).
        if (m_PlayerRef)
        {
            m_WasThirdPersonBeforeFLIR = m_PlayerRef.IsInThirdPerson();
            if (m_WasThirdPersonBeforeFLIR)
                m_PlayerRef.SetIsInThirdPerson(false);
        }

        // No HIC disable, no focus lock, no input exclude. Those existed to protect a
        // spectator session that no longer happens: the operator stays possessed, seated and
        // under vanilla's own crew rules, so the sight only has to own the camera. Removing
        // them also removes the exclude-ordering hazard that dropped the operator out of the
        // aircraft on exit, and the third lock that kept the mouse from reaching the pan.
        m_Active = true;
        s_ViewActive = true;
        m_ExitInputArmed = false;
        m_ExitHeld = false;
        m_QHeld = false;
        // m2: seed held state from real keys so a held key does not fire a spurious zoom step.
        m_ZoomInHeld = KeyState(KeyCode.KC_ADD) != 0 || KeyState(KeyCode.KC_EQUALS) != 0;
        m_ZoomOutHeld = KeyState(KeyCode.KC_SUBTRACT) != 0 || KeyState(KeyCode.KC_MINUS) != 0;

        // Session always starts normal x1; vision state does not carry across sessions.
        m_VisionMode = LFHELI_FLIR_VIS_NORMAL;
        m_ZoomStep = LFHELI_FLIR_ZOOM_MIN;
        m_NVRequesterActive = false;
        m_ThermalRequesterActive = false;
        m_VisionPPActive = false;
        m_LastThermalDay = 0;
        m_LastThermalSunMoon = 0;
        CaptureBaseFOV();
        ApplyZoomFOV();
        ShowFLIRStatus();
        Print("[LFHELI-FLIR-VIS] mode=normal zoom=x1 enter");
        // X2 root cause unproven (chat vs action prompt) — see flir_fixes.md.
        Print(string.Format("[LFHELI-FLIR-F0] client camera active gen=%1", m_Generation.ToString()));
        if (m_HeliRef)
            Print("[LFHELI-FLIR-F0] client engine view natEng=" + m_HeliRef.EngineIsOn().ToString() + " syncEng=" + m_HeliRef.LFHeliEngineOnSynced().ToString());
    }


    protected string InvalidClientReason()
    {
        if (!m_PlayerRef || !m_HeliRef)
            return "client_entity";
        if (!m_PlayerRef.IsAlive())
            return "client_operator_dead";
        if (m_PlayerRef.IsUnconscious())
            return "client_operator_unconscious";
        if (!m_HeliRef.IsAlive() || m_HeliRef.IsRuined())
            return "client_heli_destroyed";
        if (!m_HeliRef.LFHeliEngineOnReplicated())
        {
            // Probe both components: a proxy reads the native flag as false while the synced one is
            // the authority's truth (autotest 2026-08-17: instant client_engine_stop with the server
            // engine running).
            Print("[LFHELI-FLIR-F0] client_engine_stop natEng=" + m_HeliRef.EngineIsOn().ToString() + " syncEng=" + m_HeliRef.LFHeliEngineOnSynced().ToString());
            return "client_engine_stop";
        }
        if (m_HeliRef.CrewMember(1) != m_PlayerRef)
            return "client_seat";
        return "";
    }

    // Snapshot pan knobs once per session. Schema defaults first, then the effective server
    // values carried by the enter-result RPC. The profile JSON is no longer read: on a
    // dedicated server its $profile is not the client's, so it only ever reflected an
    // unrelated local file.
    protected void CapturePanLimits()
    {
        m_PanYawLimitDeg = LFHeliTuningData.FLIR_PAN_YAW_LIMIT_DEG;
        m_PanPitchLimitDeg = LFHeliTuningData.FLIR_PAN_PITCH_LIMIT_DEG;
        m_PanSpeedDegS = LFHeliTuningData.FLIR_PAN_SPEED_DEG_S;

        if (!m_ServerPanLimitsReceived)
            return;

        if (m_ServerPanYawLimitDeg > 0.01)
            m_PanYawLimitDeg = m_ServerPanYawLimitDeg;
        if (m_ServerPanPitchLimitDeg > 0.01)
            m_PanPitchLimitDeg = m_ServerPanPitchLimitDeg;
        if (m_ServerPanSpeedDegS > 0.01)
            m_PanSpeedDegS = m_ServerPanSpeedDegS;

        // Hard caps: at 90 deg of pitch the aim direction is collinear with the up vector
        // of the heli (heliTM[1]) and Math3D.DirectionAndUpMatrix degenerates. Yaw stays below a full
        // turn so the client never captures a limit the server validation would reject.
        if (m_PanPitchLimitDeg > 89.0)
            m_PanPitchLimitDeg = 89.0;
        if (m_PanYawLimitDeg > 180.0)
            m_PanYawLimitDeg = 180.0;
    }

    // Pan input. Two independent sources, both needed:
    //  - WASD via KeyState: raw keyboard, immune to excludes and focus (ensystem.c:291).
    //  - Mouse via the UAAim* axes, exactly as the vanilla spectator drives its camera
    //    (dayzspectator.c:39-44). Before 2026-08-19 nothing read a look axis at all -
    //    zero GetAimChange/UAAim/GetMouse callers in this file - so the sight answered
    //    the keyboard and ignored the mouse. The companion half of that fix is in
    //    inputs.xml: the lfheliflir exclude used to pull in "inventory", which pulls in
    //    "aiming" (P:/bin/specific.xml:245), which IS the four UAAim axes (:149-154),
    //    so reading them here without that change would still have returned zero.
    // A/D = yaw, W/S = pitch. Offsets are applied inside UpdateCameraTransform.
    protected void UpdatePanInput(float timeSlice)
    {
        float panStep;
        float aimYaw;
        float aimPitch;
        float zoomScale;
        UAInputAPI ua;
        UAInput aimRightInput;
        UAInput aimLeftInput;
        UAInput aimUpInput;
        UAInput aimDownInput;

        if (timeSlice <= 0)
            return;

        // Pan rate scales with magnification so the image moves at the same apparent speed
        // at every zoom step: at x8 the field is an eighth as wide, so an unscaled rate is
        // eight times as twitchy. Same convention real sights use.
        zoomScale = 1.0;
        if (m_ZoomStep > 0)
            zoomScale = 1.0 / m_ZoomStep;

        panStep = m_PanSpeedDegS * timeSlice * zoomScale;

        ua = GetUApi();
        if (ua)
        {
            // Vanilla's own arithmetic (RAD2DEG * value * timeSlice), with the sign
            // flipped to match this camera: right/up are positive here, as with D/W.
            // GetInputByID is proto native and can return null when the input profile
            // fails; a null axis counts as 0 instead of dereferencing it.
            aimRightInput = ua.GetInputByID(UAAimRight);
            aimLeftInput = ua.GetInputByID(UAAimLeft);
            aimUpInput = ua.GetInputByID(UAAimUp);
            aimDownInput = ua.GetInputByID(UAAimDown);
            aimYaw = 0;
            if (aimRightInput)
                aimYaw = aimYaw + aimRightInput.LocalValue();
            if (aimLeftInput)
                aimYaw = aimYaw - aimLeftInput.LocalValue();
            aimPitch = 0;
            if (aimUpInput)
                aimPitch = aimPitch + aimUpInput.LocalValue();
            if (aimDownInput)
                aimPitch = aimPitch - aimDownInput.LocalValue();
            m_FlirYaw = m_FlirYaw + Math.RAD2DEG * aimYaw * timeSlice * zoomScale;
            m_FlirPitch = m_FlirPitch + Math.RAD2DEG * aimPitch * timeSlice * zoomScale;
        }

        if (KeyState(KeyCode.KC_A) != 0)
            m_FlirYaw = m_FlirYaw - panStep;
        if (KeyState(KeyCode.KC_D) != 0)
            m_FlirYaw = m_FlirYaw + panStep;
        if (KeyState(KeyCode.KC_W) != 0)
            m_FlirPitch = m_FlirPitch + panStep;
        if (KeyState(KeyCode.KC_S) != 0)
            m_FlirPitch = m_FlirPitch - panStep;

        if (m_FlirYaw > m_PanYawLimitDeg)
            m_FlirYaw = m_PanYawLimitDeg;
        if (m_FlirYaw < -m_PanYawLimitDeg)
            m_FlirYaw = -m_PanYawLimitDeg;
        if (m_FlirPitch > m_PanPitchLimitDeg)
            m_FlirPitch = m_PanPitchLimitDeg;
        if (m_FlirPitch < -m_PanPitchLimitDeg)
            m_FlirPitch = -m_PanPitchLimitDeg;
    }

    protected void UpdateCameraTransform()
    {
        vector cameraPosition;
        vector aimPosition;
        vector localDir;
        vector worldDir;
        vector dirAngles;
        float yawRad;
        float pitchRad;
        float baseYaw;
        vector heliPos;
        vector zPlus;
        vector zMinus;
        vector mpLanding;
        vector mpBeacon;
        string probe;

        if (!m_HeliRef)
            return;

        // The aim direction is built in MODEL space from the pan angles and then rotated
        // into the world by the hull's own basis, so the pan is part of the direction
        // instead of a correction bolted onto angles nobody reads. R24 transformed a fixed
        // nose point and applied m_FlirYaw/m_FlirPitch to a cameraOrientation it then threw
        // away - that is why WASD stopped panning along with the mouse.
        // Shape from kt_roadkill_scum_armed_base.c:494-507, with +Z for this model's nose:
        // at yaw 0 / pitch 0 localDir is exactly LFHELI_FLIR_F0_NOSE_DIR_MS normalized.
        yawRad = m_FlirYaw * Math.DEG2RAD;
        pitchRad = m_FlirPitch * Math.DEG2RAD;
        localDir[0] = Math.Cos(pitchRad) * Math.Sin(yawRad);
        localDir[1] = Math.Sin(pitchRad);
        localDir[2] = Math.Cos(pitchRad) * Math.Cos(yawRad);

        // Read by the modded DayZPlayerCamera1stPersonVehicle; no Camera entity involved.
        s_ViewEyeMS = LFHELI_FLIR_F0_LOCAL_OFFSET;
        s_ViewAimMS = s_ViewEyeMS + localDir * LFHELI_FLIR_AIM_LEVER_M;

        // One-shot geometry probe (2026-08-19). Two pieces of visual evidence disagree about
        // which way this model faces, and the eye point was derived from the p3d assuming the
        // nose sits at negative Z. GetDirection() is the engine's own forward vector
        // (object.c:320), so comparing it against ModelToWorld of +Z/-Z settles it with a
        // number instead of a screenshot.
        if (!m_CamProbeDone)
        {
            m_CamProbeDone = true;
            cameraPosition = m_HeliRef.ModelToWorld(s_ViewEyeMS);
            aimPosition = m_HeliRef.ModelToWorld(s_ViewAimMS);
            worldDir = aimPosition - cameraPosition;
            dirAngles = worldDir.VectorToAngles();
            baseYaw = dirAngles[0];
            heliPos = m_HeliRef.GetPosition();
            zPlus = m_HeliRef.ModelToWorld("0 0 5");
            zMinus = m_HeliRef.ModelToWorld("0 0 -5");
            probe = "[LFHELI-FLIR-CAM] heliPos=" + heliPos.ToString();
            probe = probe + " camPos=" + cameraPosition.ToString();
            Print(probe);
            probe = "[LFHELI-FLIR-CAM] fwd=" + m_HeliRef.GetDirection().ToString();
            probe = probe + " ori=" + m_HeliRef.GetOrientation().ToString();
            Print(probe);
            probe = "[LFHELI-FLIR-CAM] mZplus=" + zPlus.ToString();
            probe = probe + " mZminus=" + zMinus.ToString();
            Print(probe);
            probe = "[LFHELI-FLIR-CAM] dCamFwd=" + vector.Distance(cameraPosition, zPlus).ToString();
            probe = probe + " dCamAft=" + vector.Distance(cameraPosition, zMinus).ToString();
            Print(probe);
            // The aim itself, so the model-derived heading is judged by number and not by
            // screenshot: dAimFwd is the distance from the aim point to the hull's +Z probe
            // and dAimAft to the -Z one. The nose is -Z here, so dAimAft must be the small one.
            probe = "[LFHELI-FLIR-CAM] aimWS=" + aimPosition.ToString();
            probe = probe + " baseYaw=" + baseYaw.ToString();
            Print(probe);
            probe = "[LFHELI-FLIR-CAM] dAimFwd=" + vector.Distance(aimPosition, zPlus).ToString();
            probe = probe + " dAimAft=" + vector.Distance(aimPosition, zMinus).ToString();
            Print(probe);
            // Engine model-space coordinates of two unambiguous landmarks, to be read against
            // the p3d: py3d puts light_landing_pos at Z -5.885 and light_beacon_pos at +5.358.
            // If the engine reports the opposite signs, every p3d-derived offset needs its Z
            // negated - which is exactly the error that put the eye on the tail boom.
            mpLanding = vector.Zero;
            mpBeacon = vector.Zero;
            if (m_HeliRef.MemoryPointExists("light_landing_pos"))
                mpLanding = m_HeliRef.GetMemoryPointPos("light_landing_pos");
            if (m_HeliRef.MemoryPointExists("light_beacon_pos"))
                mpBeacon = m_HeliRef.GetMemoryPointPos("light_beacon_pos");
            probe = "[LFHELI-FLIR-CAM] mpLanding=" + mpLanding.ToString();
            probe = probe + " mpBeacon=" + mpBeacon.ToString();
            Print(probe);
        }
    }

    // Exit = ESC or Space edge. Vision cycle = Q edge. F has no FLIR role.
    // KeyState survives the exclude (ensystem.c:291); UAInput does not.
    protected void UpdateExitInput(float timeSlice)
    {
        bool exitPressed;
        bool visionPressed;

        exitPressed = KeyState(KeyCode.KC_ESCAPE) != 0 || KeyState(KeyCode.KC_SPACE) != 0;
        visionPressed = KeyState(KeyCode.KC_Q) != 0;

        if (!m_ExitInputArmed)
        {
            // Wait for residual enter keys to release before arming.
            if (!exitPressed && !visionPressed)
                m_ExitInputArmed = true;
            return;
        }

        if (exitPressed && !m_ExitHeld)
        {
            m_ExitHeld = true;
            BeginExit("user_exit");
            return;
        }
        if (!exitPressed)
            m_ExitHeld = false;

        if (visionPressed && !m_QHeld)
        {
            m_QHeld = true;
            CycleVisionMode();
            ShowFLIRStatus();
        }
        if (!visionPressed)
            m_QHeld = false;
    }


    // Telemetry + zoom. GetMouseState(WHEEL) returns the per-frame step and
    // clears; use it directly (not as a monotonic accumulator).
    protected void ProbeMouseWheel()
    {
        int wheelValue;
        int step;

        wheelValue = GetMouseState(MouseState.WHEEL);
        if (wheelValue == 0)
            return;

        // R3: raw delta logged; inversion behind one constant for first-test adjudication.
        step = wheelValue;
        if (LFHELI_FLIR_WHEEL_INVERT)
            step = -step;

        Print(string.Format("[LFHELI-FLIR-VIS] wheel raw=%1 step=%2 zoom=x%3", wheelValue.ToString(), step.ToString(), m_ZoomStep.ToString()));
        if (step > 0)
            ApplyZoomStepDelta(1, "wheel");
        else
            ApplyZoomStepDelta(-1, "wheel");
    }

    // Official zoom keys (KeyState survives FLIR exclude):
    //   zoom in  = KC_ADD (numpad+) or KC_EQUALS (main row =)
    //   zoom out = KC_SUBTRACT (numpad-) or KC_MINUS (main row -)
    // Names: ensystem.c:169-170, :231-235.
    protected void ProbeZoomKeys()
    {
        bool zoomIn;
        bool zoomOut;

        zoomIn = KeyState(KeyCode.KC_ADD) != 0 || KeyState(KeyCode.KC_EQUALS) != 0;
        zoomOut = KeyState(KeyCode.KC_SUBTRACT) != 0 || KeyState(KeyCode.KC_MINUS) != 0;

        if (zoomIn && !m_ZoomInHeld)
            ApplyZoomStepDelta(1, "key");
        if (zoomOut && !m_ZoomOutHeld)
            ApplyZoomStepDelta(-1, "key");

        m_ZoomInHeld = zoomIn;
        m_ZoomOutHeld = zoomOut;
    }

    protected void ApplyZoomStepDelta(int delta, string source)
    {
        int nextZoom;

        if (delta == 0)
            return;

        nextZoom = m_ZoomStep + delta;
        if (nextZoom < LFHELI_FLIR_ZOOM_MIN)
            nextZoom = LFHELI_FLIR_ZOOM_MIN;
        if (nextZoom > LFHELI_FLIR_ZOOM_MAX)
            nextZoom = LFHELI_FLIR_ZOOM_MAX;

        if (nextZoom == m_ZoomStep)
        {
            Print(string.Format("[LFHELI-FLIR-VIS] zoom src=%1 clamp=1 zoom=x%2", source, m_ZoomStep.ToString()));
            return;
        }

        m_ZoomStep = nextZoom;
        ApplyZoomFOV();
        Print(string.Format("[LFHELI-FLIR-VIS] zoom src=%1 zoom=x%2 fov=%3 mode=%4", source, m_ZoomStep.ToString(), (m_BaseFOVRad / m_ZoomStep).ToString(), VisionModeName(m_VisionMode)));
    }


    protected void BeginExit(string reason)
    {
        ScriptRPC rpc;

        if (m_ExitPhase != 0)
            return;
        if (!m_PlayerRef)
        {
            ForceCleanupLocal("no_player_ref");
            return;
        }

        m_PendingEnter = false;
        m_ActivationPending = false;
        m_Active = false;
        s_ViewActive = false;

        // Phase 1: re-enable HIC and unlock focus BEFORE the exit RPC so
        // SelectPlayer on the server does not repossess with a disabled
        // controller (LFPG order; camera stays active until ForceCleanupLocal).
        RestoreHumanInputController();
        UnlockGameFocus();

        // Drop FLIR vision immediately; player NV re-assert runs in ForceCleanupLocal after SelectPlayer.
        ClearVisionEffects();

        // The exclude used to come off HERE, before the exit RPC. That left every action
        // input live while the operator was still a spectator and the HumanCommandVehicle
        // had not been rebuilt yet (the rebuild runs in ForceCleanupLocal), so vanilla's
        // get-out action - same ContinuousInteractActionInput the enter action uses
        // (actiongetouttransport.c:58-61) - could fire into that window and drop the
        // operator outside the aircraft on foot. That is the 2026-08-19 report, and it
        // explains a log that shows the vehicle command rebuilt AND the operator walking.
        // ForceCleanupLocal now removes the exclude after RestoreOperatorControl; every
        // exit path reaches that call, including the timeout and the force paths.
        InterruptPlayerAction();
        ClearSkipResetGUIFlag();
        m_PlayerRef.LFHeliFLIR_SetSkipOnSelectPlayer(false);

        rpc = new ScriptRPC;
        rpc.Write(m_Generation);
        rpc.Write(reason);
        rpc.Send(m_PlayerRef, LFHeli_Base.LFHELI_RPC_FLIR_EXIT_REQUEST, true, null);

        m_ExitTimer = 0;
        m_ExitPhase = 2;
        Print(string.Format("[LFHELI-FLIR-F0] client exit request gen=%1 reason=%2", m_Generation.ToString(), reason));
    }

    // Immediate best-effort interrupt; may no-op when !CanStoreInputUserData (spectator / same frame).
    protected void InterruptPlayerAction()
    {
        ActionManagerClient actionManager;

        if (!m_PlayerRef)
            return;

        actionManager = ActionManagerClient.Cast(m_PlayerRef.GetActionManager());
        if (actionManager)
            actionManager.RequestInterruptAction();
    }

    // Exclude restore shared by every exit path (BeginExit + ForceCleanupLocal).
    // Guarded by the flag so an exit that never activated stays a no-op.
    // bForceSupress=true is vanilla menu-close style (missiongameplay.c:1220,1309);
    // exclude removal + RefreshExcludes always happen regardless (missiongameplay.c:911-937).
    protected void RemoveFLIRInputExclude()
    {
        if (!m_InputExcludeActive)
            return;
        m_InputExcludeActive = false;
        if (g_Game.GetMission())
            // Symmetric with the add: the fallback group is no longer applied. Removing a
            // group that was never added would clear it for whoever else holds it.
            g_Game.GetMission().RemoveActiveInputExcludes({LFHELI_FLIR_INPUT_EXCLUDE}, true);
    }

    protected void ClearRejectedEnter()
    {
        // Enter never reached ActivateConfirmedCamera; HIC restore is still
        // idempotent in case a future path disables earlier.
        RestoreHumanInputController();
        UnlockGameFocus();

        ClearSkipResetGUIFlag();
        if (m_PlayerRef)
            m_PlayerRef.LFHeliFLIR_SetSkipOnSelectPlayer(false);

        m_PlayerRef = null;
        m_HeliRef = null;
        m_PendingEnter = false;
        m_ActivationPending = false;
        m_Active = false;
        s_ViewActive = false;
        m_ExitPhase = 0;
        m_Generation = 0;
        m_EnterTimer = 0;
        m_ExitTimer = 0;
        m_FlirYaw = 0;
        m_FlirPitch = 0;
    }

    // G10-b: SetDisabled(true) on activate only.
    protected void DisableHumanInputController()
    {
        HumanInputController hic;

        if (!m_PlayerRef)
            return;

        hic = m_PlayerRef.GetInputController();
        if (!hic)
            return;

        hic.SetDisabled(true);
        m_HicDisabledByFLIR = true;
        Print("[LFHELI-FLIR-F0] HIC SetDisabled(true)");
    }

    // G10-b: idempotent SetDisabled(false) for every session exit path.
    // Falls back to g_Game.GetPlayer when m_PlayerRef is already cleared.
    protected void RestoreHumanInputController()
    {
        HumanInputController hic;
        PlayerBase player;
        Human humanPlayer;

        player = m_PlayerRef;
        if (!player)
        {
            humanPlayer = g_Game.GetPlayer();
            if (humanPlayer)
                Class.CastTo(player, humanPlayer);
        }

        // Only re-enable a controller this session actually disabled. Restoring a
        // foreign disable (another system's HIC lock) is not ours to undo.
        if (m_HicDisabledByFLIR && player)
        {
            hic = player.GetInputController();
            if (hic)
                hic.SetDisabled(false);
        }

        if (m_HicDisabledByFLIR)
            Print("[LFHELI-FLIR-F0] HIC SetDisabled(false) was_disabled=1");
        m_HicDisabledByFLIR = false;
    }

    // G10-c: ChangeGameFocus(1) while FLIR owns the view (input.c:20).
    protected void LockGameFocus()
    {
        Input inp;

        if (m_FocusLockedByFLIR)
            return;

        inp = g_Game.GetInput();
        if (inp)
            inp.ChangeGameFocus(1);
        m_FocusLockedByFLIR = true;
    }

    // G10-c: ChangeGameFocus(-1); idempotent when never locked.
    protected void UnlockGameFocus()
    {
        Input inp;

        if (!m_FocusLockedByFLIR)
            return;

        inp = g_Game.GetInput();
        if (inp)
            inp.ChangeGameFocus(-1);
        m_FocusLockedByFLIR = false;
    }

    // Status line: vision mode + exit key hint (stringtable, ES/EN).
    protected void ShowFLIRStatus()
    {
        string modeKey;
        string modeName;
        string statusFmt;
        string status;

        if (!m_PlayerRef)
            return;

        modeKey = "#STR_LFHELI_FLIR_MODE_NORMAL";
        if (m_VisionMode == LFHELI_FLIR_VIS_NVG)
            modeKey = "#STR_LFHELI_FLIR_MODE_NVG";
        else if (m_VisionMode == LFHELI_FLIR_VIS_THERMAL)
            modeKey = "#STR_LFHELI_FLIR_MODE_THERMAL";

        modeName = Widget.TranslateString(modeKey);
        statusFmt = Widget.TranslateString("#STR_LFHELI_FLIR_STATUS");
        status = string.Format(statusFmt, modeName);
        m_PlayerRef.MessageStatus(status);
    }

    // Distance player-to-hull, for the seat probe. Kept out of the log line because Enforce
    // does not parse a multi-statement expression there (R11b bit this file on 2026-08-19).
    protected float LFHeliFLIRPlayerHeliDistance(PlayerBase p, LFHeli_Base h)
    {
        if (!p || !h)
            return -1;
        return vector.Distance(p.GetPosition(), h.GetPosition());
    }

    // Hand the operator back everything the session took: perspective and the vehicle
    // command. The last one is the gap that left the pilot frozen on
    // 2026-08-19 with a log that said the cleanup had succeeded: SelectPlayer restores the
    // pawn but nothing rebuilds the HumanCommandVehicle, and vanilla's own camera pick
    // needs it (dayzplayerimplement.c:2849-2868). Vanilla rebuilds a lost vehicle command
    // exactly this way after unconsciousness (:2372-2377; proto human.c:1492).
    // Game focus is not touched here: only UnlockGameFocus may undo a Lock this session took.
    protected void RestoreOperatorControl()
    {
        HumanCommandVehicle vehCommand;
        int seat;
        string line;
        bool seatOk;
        bool parented;
        bool hasCmd;
        bool inVehicle;

        if (!m_PlayerRef)
            return;

        if (m_WasThirdPersonBeforeFLIR)
            m_PlayerRef.SetIsInThirdPerson(true);
        m_WasThirdPersonBeforeFLIR = false;

        vehCommand = m_PlayerRef.GetCommand_Vehicle();
        // Never rebuild a vehicle command over a dead or unconscious operator: vanilla
        // waits for the unconscious command to end (dayzplayerimplement.c:2387-2397) and
        // does not relaunch while still unconscious (playerbase.c:3355-3368).
        if (!vehCommand && m_HeliRef && m_PlayerRef.IsAlive() && !m_PlayerRef.IsUnconscious() && m_HeliRef.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX) == m_PlayerRef)
        {
            seat = m_HeliRef.GetSeatAnimationType(LFHELI_FLIR_AUTOTEST_CREW_INDEX);
            // The 4th argument is fromUnconscious, NOT fullCreate (human.c:1492). It assumes
            // the player is already in the transport, which the CrewMember guard above
            // establishes. Vanilla's normal get-in omits it (actiongetintransport.c:91) and
            // only the unconscious wake-up passes it (dayzplayerimplement.c:2372-2376).
            // Whether the parent link survives the spectator round trip is what the parent=
            // probe below decides; if it reads false, this call is seating nothing.
            vehCommand = m_PlayerRef.StartCommand_Vehicle(m_HeliRef, LFHELI_FLIR_AUTOTEST_CREW_INDEX, seat, true);
        }

        // R11b: one concatenation per statement. A multi-line Print(a + b + c) does not
        // parse here - it cost the World module on 2026-08-19.
        // R11g: no compound boolean inside a ToString() call. Each predicate resolves into
        // its own bool first; the compact form crashed the client at World load with an
        // ACCESS_VIOLATION and no compile error (2026-08-19, twice, same fault address).
        seatOk = false;
        if (m_HeliRef)
            seatOk = m_HeliRef.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX) == m_PlayerRef;
        parented = m_PlayerRef.GetParent() != null;
        hasCmd = vehCommand != null;
        inVehicle = m_PlayerRef.IsInVehicle();
        line = "[LFHELI-FLIR-F0] restore control vehCmd=" + hasCmd.ToString();
        line = line + " seat1=" + seatOk.ToString();
        line = line + " parent=" + parented.ToString();
        line = line + " dPlayerHeli=" + LFHeliFLIRPlayerHeliDistance(m_PlayerRef, m_HeliRef).ToString();
        // cmdId is logged for continuity only: the script enum is "overridden from C++"
        // (dayzplayer.c:697), so its ordinal proves nothing about the runtime value. The
        // adjudicating predicate is vanilla's own IsInVehicle(), which is command OR
        // Transport parent (dayzplayerimplement.c:465-468).
        line = line + " cmdId=" + m_PlayerRef.GetCurrentCommandID().ToString();
        line = line + " inVeh=" + inVehicle.ToString();
        line = line + " person=" + m_PlayerRef.IsInThirdPerson().ToString();
        Print(line);
        // Pan totals at exit separate "input never arrived" from "input arrived and the
        // transform ignored it" without needing a per-frame trace.
        line = "[LFHELI-FLIR-F0] pan totals yaw=" + m_FlirYaw.ToString();
        line = line + " pitch=" + m_FlirPitch.ToString();
        Print(line);
    }

    protected void ForceCleanupLocal(string reason)
    {
        PlayerBase interruptPlayer;
        string person;
        bool camWasActive;
        bool hicWasDisabled;

        // G10-0: capture person/HIC state before restore clears the flag.
        hicWasDisabled = m_HicDisabledByFLIR;
        person = "unknown";
        if (m_PlayerRef)
        {
            person = "1pp";
            if (m_PlayerRef.IsInThirdPerson())
                person = "3pp";
        }
        camWasActive = m_Camera != null;
        Print(string.Format("[LFHELI-FLIR-F0] cleanup_state reason=%1 person=%2 cam_was_active=%3 hic_flag=%4", reason, person, camWasActive.ToString(), hicWasDisabled.ToString()));

        // G10-b/c: every cleanup path re-enables HIC and unlocks focus
        // (idempotent if BeginExit already did Phase 1).
        RestoreHumanInputController();
        UnlockGameFocus();

        // Idempotent FLIR vision restore (safe if BeginExit already cleared).
        ClearVisionEffects();

        RestoreOperatorControl();
        // Reassert before clearing m_PlayerRef; the helper exits without that reference.
        ReAssertPlayerNV();

        RemoveFLIRInputExclude();
        RestoreHUD();
        Print(string.Format("[LFHELI-FLIR-F0] client cleanup reason=%1", reason));

        // Disarm the selection skips on every cleanup path, including the ones that never
        // reach BeginExit, so a later OnSelectPlayer/ResetGUI is not swallowed.
        ClearSkipResetGUIFlag();
        if (m_PlayerRef)
            m_PlayerRef.LFHeliFLIR_SetSkipOnSelectPlayer(false);

        m_PlayerRef = null;
        m_HeliRef = null;
        m_PendingEnter = false;
        m_ActivationPending = false;
        m_Active = false;
        s_ViewActive = false;
        m_ExitPhase = 0;
        m_Generation = 0;
        m_EnterTimer = 0;
        m_ExitTimer = 0;
        m_ExitInputArmed = false;
        m_ExitHeld = false;
        m_QHeld = false;
        m_ZoomInHeld = false;
        m_ZoomOutHeld = false;
        m_FlirYaw = 0;
        m_FlirPitch = 0;
        m_PanYawLimitDeg = 0;
        m_PanPitchLimitDeg = 0;
        m_PanSpeedDegS = 0;
        m_VisionMode = LFHELI_FLIR_VIS_NORMAL;
        m_ZoomStep = LFHELI_FLIR_ZOOM_MIN;
        m_HudHiddenByFLIR = false;
        m_BaseFOVRad = 0;
        m_NVRequesterActive = false;
        m_ThermalRequesterActive = false;
        m_VisionPPActive = false;
        m_LastThermalDay = 0;
        m_LastThermalSunMoon = 0;
    }


    protected string VisionModeName(int mode)
    {
        if (mode == LFHELI_FLIR_VIS_NVG)
            return "nvg";
        if (mode == LFHELI_FLIR_VIS_THERMAL)
            return "thermal";
        return "normal";
    }

    // X3: zoom base is the active spectator FOV (Camera.GetCurrentFOV), not GetUserFOV.
    // Measured enter: camFov=1.0 rad, userFov=0.74 rad — different values, same unit.
    protected void CaptureBaseFOV()
    {
        float userFov;
        float camFov;
        float ratio;
        DayZGame dayzGame;

        userFov = 0;
        camFov = Camera.GetCurrentFOV();
        dayzGame = GetDayZGame();
        if (dayzGame)
            userFov = dayzGame.GetUserFOV();

        Print(string.Format("[LFHELI-FLIR-VIS] fov_probe userFov=%1 camFov=%2 degPerRad=%3", userFov.ToString(), camFov.ToString(), LFHELI_FLIR_FOV_DEG_PER_RAD.ToString()));

        // SetFOV / GetCurrentFOV are radians (camera.c:64-67, :13). GetUserFOV is radians (options 0.75..1.30).
        if (camFov > 0.01)
        {
            m_BaseFOVRad = camFov;
            if (userFov > 0.01)
            {
                ratio = userFov / camFov;
                Print(string.Format("[LFHELI-FLIR-VIS] fov_ratio user/cam=%1 base=cam", ratio.ToString()));
            }
            return;
        }

        // Fallback only when spectator FOV is unavailable.
        if (userFov > Math.PI)
        {
            m_BaseFOVRad = userFov / LFHELI_FLIR_FOV_DEG_PER_RAD;
            Print(string.Format("[LFHELI-FLIR-VIS] fov_base userFov converted deg->rad base=%1", m_BaseFOVRad.ToString()));
            return;
        }

        if (userFov > 0.01)
        {
            m_BaseFOVRad = userFov;
            Print(string.Format("[LFHELI-FLIR-VIS] fov_base userFov as radians base=%1", m_BaseFOVRad.ToString()));
            return;
        }

        m_BaseFOVRad = 1.0;
        Print("[LFHELI-FLIR-VIS] fov_base fallback=1.0");
    }

    // Read by the modded vehicle camera. Static because the camera class has no route to
    // the session instance, and there is at most one local session by construction.
    // The world pose is worked out here, on the hull as it stands now. The camera asks after
    // the mission tick, when the hull has already moved on: a pose kept from the tick left the
    // eye behind in flight, looking into the mast and the canopy.
    static bool LFHeliFLIRViewPose(out vector eyeWS, out vector aimWS)
    {
        vector heliTM[4];

        if (!s_ViewActive)
            return false;
        if (!s_Instance || !s_Instance.m_HeliRef)
            return false;
        s_Instance.m_HeliRef.GetTransform(heliTM);
        eyeWS = s_ViewEyeMS.Multiply4(heliTM);
        aimWS = s_ViewAimMS.Multiply4(heliTM);
        return true;
    }

    // One call for the whole overlay readout, so the UI never reaches into session state.
    // Returns false when the sight is not up, which is also the overlay's hide condition.
    static bool LFHeliFLIRViewHud(out int visionMode, out int zoomStep, out float yaw, out float pitch)
    {
        if (!s_ViewActive)
            return false;
        if (!s_Instance)
            return false;
        visionMode = s_Instance.m_VisionMode;
        zoomStep = s_Instance.m_ZoomStep;
        yaw = s_Instance.m_FlirYaw;
        pitch = s_Instance.m_FlirPitch;
        return true;
    }

    static float LFHeliFLIRViewZoom()
    {
        if (!s_Instance)
            return 1.0;
        return s_Instance.m_ZoomStep;
    }

    protected void ApplyZoomFOV()
    {
        // Zoom is a fov MULTIPLIER on vanilla's camera result now (see the modded
        // DayZPlayerCamera1stPersonVehicle); there is no Camera entity to call SetFOV on.
        if (m_ZoomStep < LFHELI_FLIR_ZOOM_MIN)
            m_ZoomStep = LFHELI_FLIR_ZOOM_MIN;
        if (m_ZoomStep > LFHELI_FLIR_ZOOM_MAX)
            m_ZoomStep = LFHELI_FLIR_ZOOM_MAX;

    }

    // Stops requesters we started; legacy PP statics only if FLIR applied them (M4).
    // Does not call ResetPPMask / OverrideDOF (Bug M).
    protected void ClearVisionEffects()
    {
        PPERequesterBase nvReq;
        PPERequesterBase thermalReq;

        // Unpaint first: this runs on the exit request, on forced cleanup and on every
        // mode change, so no painted entity can outlive the session down any path.
        LFHeliFLIRThermalPaint.SetActive(false);

        if (m_NVRequesterActive)
        {
            nvReq = GetCameraNVRequester();
            if (nvReq)
                nvReq.Stop();
            m_NVRequesterActive = false;
        }

        if (m_ThermalRequesterActive)
        {
            thermalReq = GetFLIRThermalRequester();
            if (thermalReq)
                thermalReq.Stop();
            m_ThermalRequesterActive = false;
        }

        // M4: never poke global PPEffects unless this session actually wrote them.
        if (m_VisionPPActive)
        {
            PPEffects.SetEVValuePP(0.0);
            PPEffects.SetColorizationNV(0.0, 0.0, 0.0);
            // ppeffects.c:116 default / reset values.
            PPEffects.SetNVParams(1.0, 0.0, 2.35, 2.75);
            m_VisionPPActive = false;
        }
    }

    // R2: re-apply vanilla player NV after FLIR Stop() of the shared REQ_CAMERANV.
    protected void ReAssertPlayerNV()
    {
        int nvType;
        DayZPlayerCamera playerCam;
        DayZPlayerCameraBase camBase;

        if (!m_PlayerRef)
            return;

        if (!m_PlayerRef.IsNVGWorking())
        {
            Print("[LFHELI-FLIR-VIS] nvg_reassert skip working=0");
            return;
        }

        // PlayerBase.GetNVType (playerbase.c:9093); camera path uses same value via GetCameraNVType.
        nvType = m_PlayerRef.GetNVType();
        if (nvType == NVTypes.NONE)
        {
            Print("[LFHELI-FLIR-VIS] nvg_reassert skip type=NONE");
            return;
        }

        // DayZPlayer.GetCurrentCamera (dayzplayer.c:1216) -> DayZPlayerCameraBase.SetNVPostprocess (dayzplayercamera_base.c:478).
        playerCam = m_PlayerRef.GetCurrentCamera();
        if (Class.CastTo(camBase, playerCam))
        {
            camBase.SetNVPostprocess(nvType);
            Print("[LFHELI-FLIR-VIS] nvg_reassert type=" + nvType.ToString() + " via=SetNVPostprocess");
            return;
        }

        Print("[LFHELI-FLIR-VIS] nvg_reassert fail type=" + nvType.ToString() + " reason=no_player_camera_base");
    }

    protected void ApplyVisionMode()
    {
        Mission mission;
        World world;
        float sunMoon;
        bool isDay;
        string variantTag;
        PPERequesterBase nvReq;
        PPERequesterBase thermalReq;

        if (m_VisionMode == LFHELI_FLIR_VIS_NORMAL)
            return;

        if (m_VisionMode == LFHELI_FLIR_VIS_NVG)
        {
            nvReq = GetCameraNVRequester();
            if (nvReq)
            {
                nvReq.Start(new Param1<int>(PPERequester_CameraNV.NV_DEFAULT_OPTICS));
                m_NVRequesterActive = true;
            }

            mission = g_Game.GetMission();
            if (mission && mission.GetEffectWidgets())
                mission.GetEffectWidgets().RemoveActiveEffects({EffectWidgetsTypes.NVG_OCCLUDER, EffectWidgetsTypes.PUMPKIN_OCCLUDER});
            return;
        }

        // Thermal look only (no entity paint — F3b).
        sunMoon = 0;
        isDay = false;
        world = GetGame().GetWorld();
        if (world)
        {
            sunMoon = world.GetSunOrMoon();
            if (sunMoon > LFHELI_FLIR_THERMAL_DAY_SUN_THRESHOLD)
                isDay = true;
        }
        m_LastThermalSunMoon = sunMoon;
        if (isDay)
            m_LastThermalDay = 1;
        else
            m_LastThermalDay = 0;

        // X6: NV requester is green NV_DEFAULT_OPTICS (ppercameranv.c:28-34) — identical to NVG.
        if (LFHELI_FLIR_THERMAL_USES_NV_REQUESTER)
        {
            variantTag = "nv";
            nvReq = GetCameraNVRequester();
            if (nvReq)
            {
                nvReq.Start(new Param1<int>(PPERequester_CameraNV.NV_DEFAULT_OPTICS));
                m_NVRequesterActive = true;
            }

            mission = g_Game.GetMission();
            if (mission && mission.GetEffectWidgets())
                mission.GetEffectWidgets().RemoveActiveEffects({EffectWidgetsTypes.NVG_OCCLUDER, EffectWidgetsTypes.PUMPKIN_OCCLUDER});

            // Statics after Start; green requester still dominates each PPE tick.
            if (isDay)
            {
                PPEffects.SetEVValuePP(-3.0);
                PPEffects.SetColorizationNV(1.0, 1.0, 1.0);
                PPEffects.SetNVParams(1.0, 15.0, 15.0, 1.0);
            }
            else
            {
                PPEffects.SetEVValuePP(-1.25);
                PPEffects.SetColorizationNV(1.0, 1.0, 1.0);
                PPEffects.SetNVParams(1.0, 2.0, 15.0, 1.0);
            }
            m_VisionPPActive = true;
        }
        else
        {
            // M3: desat via own PPERequester layer (not deprecated SetBloodSaturation).
            // Layer 200 > bloodloss 100 (ppeglow.c:50); Stop leaves bloodloss intact.
            variantTag = "pure";
            m_NVRequesterActive = false;
            thermalReq = GetFLIRThermalRequester();
            if (thermalReq)
            {
                thermalReq.Start();
                m_ThermalRequesterActive = true;
            }
        }
    }

    protected void SetVisionMode(int mode)
    {
        string variantTag;
        bool thermalOn;

        ClearVisionEffects();
        m_VisionMode = mode;
        // Entity paint is what actually makes bodies stand out: the post-process only
        // desaturates the frame and has no per-entity heat information, which is why a
        // zombie crossing the sight looked identical to the terrain (pilot, 2026-08-19).
        // Resolved into its own bool first - a compound expression inside a call argument
        // is the shape that crashed the World module earlier today.
        thermalOn = m_VisionMode == LFHELI_FLIR_VIS_THERMAL;
        LFHeliFLIRThermalPaint.SetActive(thermalOn);
        ApplyVisionMode();
        ApplyZoomFOV();

        if (m_VisionMode == LFHELI_FLIR_VIS_THERMAL)
        {
            if (LFHELI_FLIR_THERMAL_USES_NV_REQUESTER)
                variantTag = "nv";
            else
                variantTag = "pure";
            Print("[LFHELI-FLIR-VIS] mode=thermal variant=" + variantTag + " day=" + m_LastThermalDay.ToString() + " sunMoon=" + m_LastThermalSunMoon.ToString() + " zoom=x" + m_ZoomStep.ToString());
            return;
        }

        Print("[LFHELI-FLIR-VIS] mode=" + VisionModeName(m_VisionMode) + " zoom=x" + m_ZoomStep.ToString());
    }

    protected void CycleVisionMode()
    {
        int nextMode;

        nextMode = m_VisionMode + 1;
        if (nextMode > LFHELI_FLIR_VIS_THERMAL)
            nextMode = LFHELI_FLIR_VIS_NORMAL;
        SetVisionMode(nextMode);
    }

    // HideHUD on activate; RestoreHUD restores HUD/quickbar only (not cursor — M2).
    protected void HideHUD()
    {
        Mission mission;
        Hud hud;
        UIManager uiManager;

        mission = g_Game.GetMission();
        if (mission)
        {
            hud = mission.GetHud();
            if (hud)
            {
                hud.ShowHudPlayer(false);
                hud.ShowQuickbarPlayer(false);
                m_HudHiddenByFLIR = true;
            }
        }

        // Cursor off only while FLIR owns the view; RestoreHUD must not re-force it.
        uiManager = g_Game.GetUIManager();
        if (uiManager)
            uiManager.ShowUICursor(false);
    }

    // Restores HUD flags FLIR hid. Cursor is menu state — vanilla owns it (M2).
    protected void RestoreHUD()
    {
        Mission mission;
        Hud hud;

        // Never force the HUD visible if this session did not hide it: HideHUD has no
        // callers today, so a plain exit must leave the player's HUD preference untouched.
        if (!m_HudHiddenByFLIR)
            return;

        mission = g_Game.GetMission();
        if (!mission)
            return;

        hud = mission.GetHud();
        if (!hud)
            return;

        hud.ShowHudPlayer(true);
        hud.ShowQuickbarPlayer(true);
        m_HudHiddenByFLIR = false;
    }
};

#ifdef DIAG
// Flag-gated FLIR F0 autotest (client half). Predicts seat 1, waits for engine,
// then fires RequestEnter once after settle. Re-arms when the flag disappears.
class LFHeliFLIRAutotestClient
{
    protected static bool s_FlagWasPresent;
    protected static bool s_FlagLogged;
    protected static bool s_SeatCmdLogged;
    protected static bool s_SeatFixedLogged;
    protected static bool s_EngineOnLogged;
    protected static bool s_EngineAdvisoryLogged;
    protected static bool s_EnterLogged;
    protected static bool s_Done;
    protected static bool s_Aborted;
    protected static int s_SettleFrames;
    protected static int s_SeatAttempts;
    protected static float s_SeatStageElapsedS;
    protected static float s_EngineStageElapsedS;
    protected static float s_SeatRetryElapsedS;
    // m3: cached FileExist; polled on interval, not every frame.
    protected static float s_FlagPollAccumS;
    protected static bool s_FlagPresentCached;
    protected static bool s_FlagPollInited;
    protected static ref array<Object> s_Objects;
    protected static ref array<CargoBase> s_ProxyCargos;

    protected static void EnsureBuffers()
    {
        if (!s_Objects)
            s_Objects = new array<Object>;
        if (!s_ProxyCargos)
            s_ProxyCargos = new array<CargoBase>;
    }

    protected static void ResetState()
    {
        s_FlagLogged = false;
        s_SeatCmdLogged = false;
        s_SeatFixedLogged = false;
        s_EngineOnLogged = false;
        s_EngineAdvisoryLogged = false;
        s_EnterLogged = false;
        s_Done = false;
        s_Aborted = false;
        s_SettleFrames = 0;
        s_SeatAttempts = 0;
        s_SeatStageElapsedS = 0;
        s_EngineStageElapsedS = 0;
        s_SeatRetryElapsedS = 0;
    }

    protected static void Abort(string reason)
    {
        if (s_Aborted || s_Done)
            return;

        s_Aborted = true;
        s_Done = true;
        Print("[LFHELI-FLIR-AUTOTEST] abort (client) reason=" + reason);
    }

    protected static LFHeli_Base FindNearestHeli(PlayerBase player)
    {
        int i;
        Object obj;
        LFHeli_Base heli;
        LFHeli_Base bestHeli;
        float dist;
        float bestDist;

        bestHeli = null;
        bestDist = LFHELI_FLIR_AUTOTEST_RADIUS_M + 1.0;

        EnsureBuffers();
        s_Objects.Clear();
        s_ProxyCargos.Clear();
        GetGame().GetObjectsAtPosition3D(player.GetPosition(), LFHELI_FLIR_AUTOTEST_RADIUS_M, s_Objects, s_ProxyCargos);

        for (i = 0; i < s_Objects.Count(); i = i + 1)
        {
            obj = s_Objects[i];
            if (!Class.CastTo(heli, obj))
                continue;
            if (!heli.IsAlive() || heli.IsRuined())
                continue;

            dist = vector.Distance(player.GetPosition(), heli.GetPosition());
            if (dist > LFHELI_FLIR_AUTOTEST_RADIUS_M)
                continue;
            if (dist >= bestDist)
                continue;

            bestDist = dist;
            bestHeli = heli;
        }

        return bestHeli;
    }

    protected static void CommandSeat(PlayerBase player, LFHeli_Base heli)
    {
        int seat;
        HumanCommandVehicle vehCommand;
        Transport existingTransport;

        if (s_SeatAttempts > 0 && s_SeatRetryElapsedS < LFHELI_FLIR_AUTOTEST_SEAT_RETRY_S)
            return;

        if (s_SeatAttempts >= LFHELI_FLIR_AUTOTEST_SEAT_MAX_ATTEMPTS)
        {
            Abort("seat_timeout");
            return;
        }

        seat = heli.GetSeatAnimationType(LFHELI_FLIR_AUTOTEST_CREW_INDEX);
        vehCommand = player.GetCommand_Vehicle();
        if (vehCommand)
        {
            existingTransport = vehCommand.GetTransport();
            if (existingTransport == heli)
            {
                vehCommand.SwitchSeat(LFHELI_FLIR_AUTOTEST_CREW_INDEX, seat);
            }
            else
            {
                Abort("player_in_other_vehicle");
                return;
            }
        }
        else
        {
            vehCommand = player.StartCommand_Vehicle(heli, LFHELI_FLIR_AUTOTEST_CREW_INDEX, seat);
            if (vehCommand)
                vehCommand.SetVehicleType(heli.GetAnimInstance());
        }

        s_SeatAttempts = s_SeatAttempts + 1;
        s_SeatRetryElapsedS = 0;

        if (!s_SeatCmdLogged)
        {
            s_SeatCmdLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] seat commanded (client) crew=" + LFHELI_FLIR_AUTOTEST_CREW_INDEX.ToString());
        }
    }

    // Evaluates the real enter action the way the ActionManager would, and logs it.
    protected static void ProbeActionGate(PlayerBase player, LFHeli_Base heli)
    {
        ActionBase enterAction;
        ActionTarget probeTarget;
        bool can;
        bool condOk;
        bool seatedOk;

        if (!player || !heli)
            return;
        enterAction = ActionManagerBase.GetAction(ActionLFHeliEnterFLIR);
        if (!enterAction)
        {
            Print("[LFHELI-FLIR-F0] action gate can=? reason=no-action");
            return;
        }
        probeTarget = new ActionTarget(heli, null, -1, vector.Zero, -1);
        can = enterAction.Can(player, probeTarget, null);
        // ActionBase.ActionCondition is *protected* (calling it from outside breaks the compilation of the
        // World module and the client does not start). Its public predicates are reproduced here, the same
        // ones the action evaluates (ActionLFHeliEnterFLIR.c:80-101), to tell WHICH gate is closed.
        seatedOk = player.GetCommand_Vehicle() != null;
        condOk = seatedOk && player.IsAlive() && !player.IsUnconscious();
        condOk = condOk && heli.IsAlive() && !heli.IsRuined() && heli.LFHeliEngineOnReplicated();
        condOk = condOk && heli.CrewMember(1) == player;
        condOk = condOk && !LFHeliFLIRClientSession.IsBusy();
        Print("[LFHELI-FLIR-F0] action gate can=" + can.ToString() + " cond=" + condOk.ToString() + " vehCmd=" + seatedOk.ToString() + " natEng=" + heli.EngineIsOn().ToString() + " syncEng=" + heli.LFHeliEngineOnSynced().ToString());
    }

    protected static bool PollAutotestFlag(float timeslice)
    {
        float dt;

        dt = timeslice;
        if (dt != dt || dt < 0)
            dt = 0;

        s_FlagPollAccumS = s_FlagPollAccumS + dt;
        if (!s_FlagPollInited || s_FlagPollAccumS >= LFHELI_FLIR_AUTOTEST_FLAG_POLL_S)
        {
            s_FlagPollInited = true;
            s_FlagPollAccumS = 0;
            s_FlagPresentCached = FileExist(LFHELI_FLIR_AUTOTEST_FLAG);
        }
        return s_FlagPresentCached;
    }

    static void OnMissionUpdate(float timeslice)
    {
        bool flagPresent;
        PlayerBase player;
        LFHeli_Base heli;
        Human occupant;

        if (timeslice != timeslice || timeslice < 0)
            timeslice = 0;

        flagPresent = PollAutotestFlag(timeslice);
        if (s_FlagWasPresent && !flagPresent)
        {
            ResetState();
            s_FlagWasPresent = false;
            Print("[LFHELI-FLIR-AUTOTEST] disarmed (client)");
            return;
        }

        s_FlagWasPresent = flagPresent;
        if (!flagPresent)
            return;

        if (s_Done || s_Aborted)
            return;

        if (!s_FlagLogged)
        {
            s_FlagLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] flag detected (client)");
        }

        player = PlayerBase.Cast(GetGame().GetPlayer());
        if (!player)
            return;

        if (!player.IsAlive() || player.IsUnconscious())
        {
            Abort("operator_state");
            return;
        }

        heli = FindNearestHeli(player);
        if (!heli)
            return;

        if (!heli.IsAlive() || heli.IsRuined())
        {
            Abort("heli_destroyed");
            return;
        }

        occupant = heli.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX);
        if (occupant && occupant != player)
        {
            Abort("seat_occupied");
            return;
        }

        if (heli.CrewMember(LFHELI_FLIR_AUTOTEST_CREW_INDEX) != player)
        {
            s_SettleFrames = 0;
            s_SeatStageElapsedS = s_SeatStageElapsedS + timeslice;
            s_SeatRetryElapsedS = s_SeatRetryElapsedS + timeslice;

            if (s_SeatStageElapsedS >= LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_S)
            {
                Abort("seat_timeout");
                return;
            }

            CommandSeat(player, heli);
            return;
        }

        if (!s_SeatFixedLogged)
        {
            s_SeatFixedLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] seat fixed (client) crew=" + LFHELI_FLIR_AUTOTEST_CREW_INDEX.ToString());
        }

        // The native EngineIsOn() reads false on a non-owner client once the operator leaves the
        // driver seat (ownership moves with the seat) - that was LF-008, and the replicated flag is
        // the truth (LFHeli_Base.LFHeliEngineOnReplicated). The stage stays ADVISORY because
        // HandleEnterRequest is the authority on engine state.
        if (!heli.LFHeliEngineOnReplicated())
        {
            s_EngineStageElapsedS = s_EngineStageElapsedS + timeslice;

            if (s_EngineStageElapsedS < LFHELI_FLIR_AUTOTEST_STAGE_TIMEOUT_S)
            {
                s_SettleFrames = 0;
                return;
            }

            if (!s_EngineAdvisoryLogged)
            {
                s_EngineAdvisoryLogged = true;
                Print("[LFHELI-FLIR-AUTOTEST] engine gate advisory (client) - proceeding, server decides");
            }
        }
        else if (!s_EngineOnLogged)
        {
            s_EngineOnLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] engine running (client)");
        }

        s_SettleFrames = s_SettleFrames + 1;
        if (s_SettleFrames < LFHELI_FLIR_AUTOTEST_SETTLE_FRAMES)
            return;

        if (LFHeliFLIRClientSession.IsBusy())
        {
            s_Done = true;
            Print("[LFHELI-FLIR-AUTOTEST] skip RequestEnter already busy");
            return;
        }

        // LF-008 gate probe: the human path goes through the ACTION, whose ActionCondition also read
        // the native engine flag. Measuring Can() here proves the action is offerable without needing
        // a person at the keyboard (pattern: LFHeliPlayerBase auto-get-in).
        ProbeActionGate(player, heli);
        LFHeliFLIRClientSession.RequestEnter(player, heli);
        s_Done = true;
        if (!s_EnterLogged)
        {
            s_EnterLogged = true;
            Print("[LFHELI-FLIR-AUTOTEST] RequestEnter emitted");
        }
    }
};
#endif


// ============================================================================
// FLIR sight camera.
//
// Vanilla picks DAYZCAMERA_1ST_VEHICLE for a seated crew member
// (dayzplayerimplement.c:2855; registered in dayzplayercameras.c:60) and drives it through
// DayZPlayerCamera1stPersonVehicle (dayzplayercameravehicles.c:4). Overriding its OnUpdate
// and writing m_CameraTM is how kt_roadkill_armed runs its turret sight without ever
// unpossessing the gunner (KT_TurretCamera.c:177-220) - the pattern this replaced a
// SelectSpectator session with on 2026-08-19.
//
// m_CameraTM is expressed in the PLAYER's space, so the world pose is inverse-multiplied by
// the player transform. m_fUseHeading = 0 keeps the player's own head heading out of it.
// ============================================================================
modded class DayZPlayerCamera1stPersonVehicle
{
    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        vector eyeWS;
        vector aimWS;
        vector dirWorld;
        vector heliTM[4];
        vector camWorld[4];
        vector playerTM[4];
        vector camLocal[4];
        PlayerBase player;
        HumanCommandVehicle vehCommand;
        Transport transport;
        LFHeli_Base heli;
        float zoom;

        if (!LFHeliFLIRClientSession.LFHeliFLIRViewPose(eyeWS, aimWS))
        {
            super.OnUpdate(pDt, pOutResult);
            return;
        }

        player = PlayerBase.Cast(m_pPlayer);
        if (!player)
        {
            super.OnUpdate(pDt, pOutResult);
            return;
        }

        vehCommand = player.GetCommand_Vehicle();
        if (!vehCommand)
        {
            super.OnUpdate(pDt, pOutResult);
            return;
        }

        transport = vehCommand.GetTransport();
        if (!Class.CastTo(heli, transport))
        {
            super.OnUpdate(pDt, pOutResult);
            return;
        }

        dirWorld = aimWS - eyeWS;
        if (dirWorld.Length() < 0.001)
        {
            super.OnUpdate(pDt, pOutResult);
            return;
        }
        dirWorld = dirWorld.Normalized();

        heli.GetTransform(heliTM);
        Math3D.DirectionAndUpMatrix(dirWorld, heliTM[1], camWorld);
        camWorld[3] = eyeWS;

        m_pPlayer.GetTransform(playerTM);
        Math3D.MatrixInvMultiply4(playerTM, camWorld, camLocal);

        pOutResult.m_CameraTM[0] = camLocal[0];
        pOutResult.m_CameraTM[1] = camLocal[1];
        pOutResult.m_CameraTM[2] = camLocal[2];
        pOutResult.m_CameraTM[3] = camLocal[3];
        pOutResult.m_iDirectBone = -1;
        pOutResult.m_iDirectBoneMode = 0;
        pOutResult.m_fUseHeading = 0.0;
        pOutResult.m_fInsideCamera = 1.0;
        pOutResult.m_fNearPlane = 0.04;
        pOutResult.m_CollisionIgnoreEntity = heli;
        pOutResult.m_bUpdateEveryFrame = g_Game.IsPhysicsExtrapolationEnabled();

        StdFovUpdate(pDt, pOutResult);

        // Zoom rides the fov multiplier: x2 halves the field of view.
        zoom = LFHeliFLIRClientSession.LFHeliFLIRViewZoom();
        if (zoom >= 1.0)
            pOutResult.m_fFovMultiplier = 1.0 / zoom;
    }
};


// ============================================================================
// While the sight owns the view the operator must not be able to step out of the
// aircraft: the get-out action stays offered otherwise, and taking it mid-session
// leaves the camera up with nobody in the seat. Client-side condition only - it is
// what decides whether the option is presented (actiongetouttransport.c:68).
// ============================================================================
modded class ActionGetOutTransport
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        vector eyeWS;
        vector aimWS;

        if (LFHeliFLIRClientSession.LFHeliFLIRViewPose(eyeWS, aimWS))
            return false;
        return super.ActionCondition(player, target, item);
    }
};

#endif


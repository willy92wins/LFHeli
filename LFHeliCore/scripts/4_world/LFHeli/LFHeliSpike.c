// ============================================================================
// LFHeliSpike - W0 spike harness (MP jitter + dt-invariance) for LFHeli.
//
// Drives the placeholder through a deterministic closed-form trajectory
// (horizontal circle + vertical sinusoid) through the SAME actuator seam the
// flight model will use (LFHeli_Base.ApplyActuation -> SetVelocity), with real
// dt, then logs server (authoritative) and client (rendered) position so
// spike_analysis.py can decide GO/NO-GO on the kinematic write path (plan 4-W0).
//
// The trajectory is a pure feed-forward SetVelocity drive; a dt-invariant soft
// position lock (gain in Hz) keeps it on the analytic path against Euler drift
// without touching SetPosition per tick. The only SetPosition is a one-time
// airborne placement at spike start (done by LFHeli_Base.EnterSpike), so the
// per-tick write path under test stays exactly the v1 actuation (plan 3.4).
//
// Each CSV opens with a #MANIFEST line (run params, so the analyzer can rebuild
// the analytic reference and register phase/origin) and closes with a
// "#end complete=1" trailer; an incomplete run (crash / delete / dt-budget abort)
// writes "#end complete=0" or no trailer, which the analyzer rejects (R21-002/006).
// A per-row flush flag marks the frames that pay synchronous CSV I/O so the
// analyzer can exclude them from jitter attribution (R21-007). The harness itself
// is the ONE documented tick that allocates strings / does I/O (plan 4-W0).
//
// Server methods (Arm/ShouldStart/OnEnter/Step/OnExit/OnAbort) run server-side
// from EOnSimulate; LogClientFrame runs client-side from EOnPostFrame;
// OnLifecycleClose runs on either side from EEDelete. The object is allocated on
// both sides but each side only touches its own fields; the client path never
// reads the server tuning (which is null on the client).
// ============================================================================

#ifdef DIAG
class LFHeliSpike
{
    // Placement + control constants (code constants, not per-server JSON knobs).
    static const float SAFETY_Y = 30.0;          // spawn+Y airborne offset (m)
    static const float POS_LOCK_HZ = 2.0;        // analytic-path pull rate (1/s)
    static const float STOP_TAU = 0.6;           // soft-stop velocity decay TC (s)
    static const float STOP_SPEED_EPS = 0.5;     // soft-stop exit speed (m/s)
    static const float STOP_WINDOW_MAX = 4.0;    // soft-stop hard cap (s)
    static const float FLUSH_INTERVAL = 2.0;     // CSV flush cadence (s)
    static const float ERR_LOG_INTERVAL = 5.0;   // open-fail error log rate limit (s)

    // Preallocated actuator target holder (no per-tick alloc, ENF-R8).
    protected ref LFHeliTargets m_Targets;

    // Server-side run state.
    protected bool   m_Armed;
    protected bool   m_Started;
    protected float  m_ArmTime;        // GetTickTime at which the spike may start
    protected float  m_StartTick;      // GetTickTime at spike start
    protected vector m_Center;         // circle center (spawn + SAFETY_Y)
    protected float  m_Radius;
    protected float  m_Speed;
    protected float  m_AmpVert;
    protected float  m_PeriodVert;
    protected float  m_Duration;
    protected float  m_DtMax;          // tuning DtMax (manifest, informational)
    protected float  m_Omega;          // circle angular rate = Speed/Radius (rad/s)
    protected float  m_WVert;          // vertical angular rate = 2pi/Period (rad/s)
    protected float  m_StopKPerSec;    // soft-stop decay base = e^(-1/STOP_TAU)
    protected int    m_ServerRunId;    // synced pairing id (manifest), from LFHeli_Base
    protected float  m_ServerT0;       // GetTime() (ms) at spike start (manifest)
    protected string m_ServerPath;
    protected string m_ServerBuf;
    protected float  m_ServerFlushAccum;
    protected float  m_ServerNextErrTime;

    // Client-side (rendered-position) logger state.
    protected bool   m_ClientWasRunning;
    protected float  m_ClientStartTick;
    protected float  m_ClientLastTick;
    protected int    m_ClientRunId;
    protected string m_ClientPath;
    protected string m_ClientBuf;
    protected float  m_ClientFlushAccum;
    protected float  m_ClientNextErrTime;

    void LFHeliSpike()
    {
        m_Targets = new LFHeliTargets();
        m_Armed = false;
        m_Started = false;
        m_ArmTime = 0;
        m_ServerBuf = "";
        m_ServerFlushAccum = 0;
        m_ServerNextErrTime = 0;
        m_ClientWasRunning = false;
        m_ClientBuf = "";
        m_ClientFlushAccum = 0;
        m_ClientNextErrTime = 0;
    }

    // Arm the one-shot spike to start at armTime (EEInit + SpikeStartDelayS).
    void Arm(float armTime)
    {
        m_Armed = true;
        m_Started = false;
        m_ArmTime = armTime;
    }

    bool ShouldStart(float now)
    {
        return m_Armed && !m_Started && now >= m_ArmTime;
    }

    // Clockless variant for the CallLater arm path: the call queue itself already
    // enforced the deadline, and GetTickTime can trail the queue by milliseconds
    // at the exact due time, making ShouldStart false and losing the one-shot
    // (batch #1 cycle-3 finding: "fired state=0" then "skipped state=0").
    bool IsArmedNotStarted()
    {
        return m_Armed && !m_Started;
    }

    // Capture the trajectory + open the server CSV. center is spawn + SAFETY_Y;
    // runId is the synced pairing id minted by LFHeli_Base.EnterSpike.
    void OnEnter(LFHeliTuningData t, vector center, float now, int runId)
    {
        m_Center = center;
        m_StartTick = now;
        m_Started = true;

        m_Radius = t.SpikeCircleRadiusM;
        m_Speed = t.SpikeCircleSpeedMps;
        m_AmpVert = t.SpikeAmpVertM;
        m_PeriodVert = t.SpikePeriodS;
        m_Duration = t.SpikeDurationS;
        m_DtMax = t.DtMax;

        m_Omega = 0;
        if (m_Radius > 0)
            m_Omega = m_Speed / m_Radius;
        m_WVert = 0;
        if (m_PeriodVert > 0)
            m_WVert = Math.PI2 / m_PeriodVert;
        m_StopKPerSec = Math.Pow(Math.EULER, -1.0 / STOP_TAU);

        m_ServerRunId = runId;
        int t0 = GetGame().GetTime();
        m_ServerT0 = t0;
        m_ServerPath = LFHeliTuningData.PROFILE_DIR + "\\spike_server_" + t0.ToString() + ".csv";
        m_ServerBuf = "";
        m_ServerFlushAccum = 0;
        OpenServerLog();
    }

    // Trajectory start (theta = 0): circle center offset by +Radius on X.
    vector GetTrajectoryStart()
    {
        return Vector(m_Center[0] + m_Radius, m_Center[1], m_Center[2]);
    }

    // Server tick: drive the closed-form trajectory via ApplyActuation, or run
    // the soft stop past SpikeDurationS and hand back to PARKED.
    void Step(LFHeli_Base heli, LFHeliSnapshot snap, float dt)
    {
        float elapsed = GetGame().GetTickTime() - m_StartTick;

        if (elapsed >= m_Duration)
        {
            vector stopVel = snap.m_Velocity * Math.Pow(m_StopKPerSec, dt);
            m_Targets.m_Orient = snap.m_Orient;
            m_Targets.m_Velocity = stopVel;
            heli.ApplyActuation(m_Targets, dt);
            LogServerRow(elapsed, dt, snap.m_Pos, snap.m_Velocity, snap.m_AGL, snap.m_Orient);
            float speed = snap.m_Velocity.Length();
            if (speed < STOP_SPEED_EPS || elapsed >= m_Duration + STOP_WINDOW_MAX)
                heli.ExitSpike();
            return;
        }

        vector idealPos = ComputeIdealPos(elapsed);
        vector idealVel = ComputeIdealVel(elapsed);
        vector delta = idealPos - snap.m_Pos;
        vector correction = delta * POS_LOCK_HZ;
        vector targetVel = idealVel + correction;
        float heading = Math.Atan2(idealVel[0], idealVel[2]) * Math.RAD2DEG;
        m_Targets.m_Orient = Vector(heading, 0, 0);
        m_Targets.m_Velocity = targetVel;
        heli.ApplyActuation(m_Targets, dt);
        LogServerRow(elapsed, dt, snap.m_Pos, snap.m_Velocity, snap.m_AGL, snap.m_Orient);
    }

    // Clean end: flush + complete trailer, one-shot disarm.
    void OnExit()
    {
        WriteServerTrailer(1);
        m_Started = false;
        m_Armed = false;   // one-shot: do not re-arm after a completed run
    }

    // Aborted end (dt-budget / crash): flush + incomplete trailer, one-shot disarm.
    void OnAbort()
    {
        WriteServerTrailer(0);
        m_Started = false;
        m_Armed = false;
    }

    // EEDelete on either side: close a still-open run as incomplete so the analyzer
    // rejects the survivor prefix (R21-006). Each side owns only its own run.
    void OnLifecycleClose()
    {
        if (m_Started)
        {
            WriteServerTrailer(0);
            m_Started = false;
            m_Armed = false;
        }
        if (m_ClientWasRunning)
        {
            WriteClientTrailer(0);   // flushes internally (R21b-008)
            m_ClientWasRunning = false;
        }
    }

    // Analytic position: horizontal circle + vertical sinusoid about m_Center.
    vector ComputeIdealPos(float elapsed)
    {
        float theta = m_Omega * elapsed;
        float px = m_Center[0] + m_Radius * Math.Cos(theta);
        float pz = m_Center[2] + m_Radius * Math.Sin(theta);
        float py = m_Center[1] + m_AmpVert * Math.Sin(m_WVert * elapsed);
        return Vector(px, py, pz);
    }

    // Analytic velocity: d/dt of ComputeIdealPos.
    vector ComputeIdealVel(float elapsed)
    {
        float theta = m_Omega * elapsed;
        float vx = -m_Radius * m_Omega * Math.Sin(theta);
        float vz = m_Radius * m_Omega * Math.Cos(theta);
        float vy = m_AmpVert * m_WVert * Math.Cos(m_WVert * elapsed);
        return Vector(vx, vy, vz);
    }

    // ---- server CSV (manifest header, buffered rows, complete/incomplete trailer) ----

    void OpenServerLog()
    {
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        FileHandle h = OpenFile(m_ServerPath, FileMode.WRITE);
        if (h == 0)
        {
            ReportServerOpenFail();
            return;
        }
        // Build the manifest in <=9-arg Format chunks (float-safe) then concat.
        string m1 = string.Format("#MANIFEST mfv=1 side=server runid=%1 t0=%2", m_ServerRunId, m_ServerT0);
        string m2 = string.Format(" cx=%1 cy=%2 cz=%3 R=%4 v=%5", m_Center[0], m_Center[1], m_Center[2], m_Radius, m_Speed);
        string m3 = string.Format(" amp=%1 period=%2 dur=%3 dtmax=%4", m_AmpVert, m_PeriodVert, m_Duration, m_DtMax);
        string manifest = m1 + m2 + m3;
        FPrintln(h, manifest);
        FPrintln(h, "#note flush=1 rows pay synchronous CSV I/O (R21-007); exclude from jitter attribution");
        FPrintln(h, "t,dt,pos_x,pos_y,pos_z,vel_x,vel_y,vel_z,agl,yaw,pitch,roll,flush");
        CloseFile(h);
    }

    void LogServerRow(float t, float dt, vector pos, vector vel, float agl, vector orient)
    {
        m_ServerFlushAccum = m_ServerFlushAccum + dt;
        int flushFlag = 0;
        if (m_ServerFlushAccum >= FLUSH_INTERVAL)
            flushFlag = 1;
        // Row in two <=9-arg Format chunks (float-safe): kinematics then orient
        // (yaw/pitch/roll degrees from snap.m_Orient). flush stays the last column.
        string row = string.Format("%1,%2,%3,%4,%5,%6,%7,%8,%9", t, dt, pos[0], pos[1], pos[2], vel[0], vel[1], vel[2], agl);
        string orientChunk = string.Format("%1,%2,%3", orient[0], orient[1], orient[2]);
        row = row + "," + orientChunk + "," + flushFlag.ToString();
        m_ServerBuf = m_ServerBuf + row + "\n";
        if (flushFlag == 1)
        {
            FlushServer();
            m_ServerFlushAccum = 0;
        }
    }

    // Append the buffer. Returns true on success (nothing to flush, or OpenFile+write
    // succeeded and the buffer drained); false if OpenFile failed and the buffer was
    // retained for a later retry - the trailer reads this to decide complete (R21b-008).
    // On an open failure emit a rate-limited error instead of dropping data (R21-006).
    bool FlushServer()
    {
        if (m_ServerBuf == "")
            return true;
        FileHandle h = OpenFile(m_ServerPath, FileMode.APPEND);
        if (h != 0)
        {
            FPrint(h, m_ServerBuf);
            CloseFile(h);
            m_ServerBuf = "";
            return true;
        }
        ReportServerOpenFail();
        return false;
    }

    // complete=1 is written ONLY if the final flush succeeded and the buffer drained; a
    // retained buffer downgrades the trailer to complete=0 so the analyzer rejects a run
    // whose tail never reached disk (R21b-008).
    void WriteServerTrailer(int complete)
    {
        bool flushed = FlushServer();
        int effective = complete;
        if (!flushed || m_ServerBuf != "")
            effective = 0;
        FileHandle h = OpenFile(m_ServerPath, FileMode.APPEND);
        if (h != 0)
        {
            string trailer = "#end complete=" + effective.ToString();
            FPrintln(h, trailer);
            CloseFile(h);
        }
    }

    void ReportServerOpenFail()
    {
        float now = GetGame().GetTickTime();
        if (now < m_ServerNextErrTime)
            return;
        m_ServerNextErrTime = now + ERR_LOG_INTERVAL;
        string msg = "[LFHELI] server spike log open failed, buffer retained: " + m_ServerPath;
        Print(msg);
    }

    // ---- client CSV (rendered position per frame, EOnPostFrame) ----

    // spikeRunning is the net-synced m_SpikeRunning; a rising edge opens a run,
    // a falling edge flushes and closes it. The client stamps the server's synced
    // run id (heli.GetSpikeRunId) so the analyzer can confirm the pairing.
    void LogClientFrame(LFHeli_Base heli, bool spikeRunning)
    {
        float now = GetGame().GetTickTime();
        if (spikeRunning && !m_ClientWasRunning)
        {
            // Startup frame readies state only: StartClientRun sets m_ClientLastTick=now, so
            // logging here would emit frameDt=now-now=0 and the analyzer rejects dt<=0
            // (R21c-002). The first LogClientRow lands next frame with a real dt>0.
            StartClientRun(heli.GetSpikeRunId(), now);
            return;
        }
        if (!spikeRunning && m_ClientWasRunning)
            StopClientRun();
        if (spikeRunning && m_ClientWasRunning)
            LogClientRow(heli, now);
    }

    void StartClientRun(int runId, float now)
    {
        m_ClientWasRunning = true;
        m_ClientStartTick = now;
        m_ClientLastTick = now;
        m_ClientRunId = runId;
        int t0 = GetGame().GetTime();
        m_ClientPath = LFHeliTuningData.PROFILE_DIR + "\\spike_client_" + t0.ToString() + ".csv";
        m_ClientBuf = "";
        m_ClientFlushAccum = 0;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        FileHandle h = OpenFile(m_ClientPath, FileMode.WRITE);
        if (h == 0)
        {
            ReportClientOpenFail();
            return;
        }
        string manifest = string.Format("#MANIFEST mfv=1 side=client runid=%1", m_ClientRunId);
        FPrintln(h, manifest);
        FPrintln(h, "#note flush=1 rows pay synchronous CSV I/O (R21-007)");
        FPrintln(h, "t,dt,pos_x,pos_y,pos_z,yaw,pitch,roll,flush");
        CloseFile(h);
    }

    void LogClientRow(LFHeli_Base heli, float now)
    {
        float t = now - m_ClientStartTick;
        float frameDt = now - m_ClientLastTick;
        m_ClientLastTick = now;
        m_ClientFlushAccum = m_ClientFlushAccum + frameDt;
        int flushFlag = 0;
        if (m_ClientFlushAccum >= FLUSH_INTERVAL)
            flushFlag = 1;
        vector pos = heli.GetPosition();
        // GetOrientation is the RENDERED, replicated orientation (yaw/pitch/roll deg,
        // object.c:311) - the channel the occupant sees. Row in two <=9-arg chunks.
        vector orient = heli.GetOrientation();
        string row = string.Format("%1,%2,%3,%4,%5", t, frameDt, pos[0], pos[1], pos[2]);
        string orientChunk = string.Format("%1,%2,%3", orient[0], orient[1], orient[2]);
        row = row + "," + orientChunk + "," + flushFlag.ToString();
        m_ClientBuf = m_ClientBuf + row + "\n";
        if (flushFlag == 1)
        {
            FlushClient();
            m_ClientFlushAccum = 0;
        }
    }

    void StopClientRun()
    {
        WriteClientTrailer(1);   // flushes internally, then gates complete (R21b-008)
        m_ClientWasRunning = false;
    }

    // Returns true on success (empty buffer, or OpenFile+write drained the buffer); false
    // if OpenFile failed and the buffer was retained (R21b-008).
    bool FlushClient()
    {
        if (m_ClientBuf == "")
            return true;
        FileHandle h = OpenFile(m_ClientPath, FileMode.APPEND);
        if (h != 0)
        {
            FPrint(h, m_ClientBuf);
            CloseFile(h);
            m_ClientBuf = "";
            return true;
        }
        ReportClientOpenFail();
        return false;
    }

    // Flush + gate complete exactly like the server trailer (R21b-008): complete=1 only if
    // the final flush drained the buffer; otherwise complete=0.
    void WriteClientTrailer(int complete)
    {
        bool flushed = FlushClient();
        int effective = complete;
        if (!flushed || m_ClientBuf != "")
            effective = 0;
        FileHandle h = OpenFile(m_ClientPath, FileMode.APPEND);
        if (h != 0)
        {
            string trailer = "#end complete=" + effective.ToString();
            FPrintln(h, trailer);
            CloseFile(h);
        }
    }

    void ReportClientOpenFail()
    {
        float now = GetGame().GetTickTime();
        if (now < m_ClientNextErrTime)
            return;
        m_ClientNextErrTime = now + ERR_LOG_INTERVAL;
        string msg = "[LFHELI] client spike log open failed, buffer retained: " + m_ClientPath;
        Print(msg);
    }
}
#endif

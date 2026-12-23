// ============================================================================
// LFHeliOwnerSync - the pilot's machine flies the same step as the authority.
//
// One preallocated instance per airframe with lfheliOwnerExact (LFHeli_Base.EEInit).
// No call allocates. Three parts:
//
//  POSE   The solver reads the pose of the rigid body. On the owner GetPosition and
//         GetOrientation give the pose of the picture: it moves at the pace of the
//         frames and stands still while a correction repeats steps, so the repeated
//         steps flew with an old attitude and every correction left a new error.
//         The boats of the game read the body in EOnSimulate too (boatscript.c:381).
//  STICK  A live step flies the stick sampled at its own start, and that sample is the
//         one that travels in its Move. The engine calls EOnSimulate before ObtainMove,
//         so a stick sampled in ObtainMove was flown one step later than its Move says.
//  SOFT   When the authority loses Moves (a pause longer than its queue) the correction
//         puts the body several steps away from where the pilot saw it. The last repeated
//         step is moved so that it ends where the pilot saw the airframe, and the
//         difference is paid in the live steps with a limited extra velocity. The solver
//         keeps flying the authority state: pose of the body plus what is still owed.
//
// Every part checks itself in flight and gives way to the native behaviour when the
// engine does not answer as expected.
//
// Frames: pose[0] right, pose[1] up, pose[2] forward, pose[3] origin, as GetTransform.
// Rotation vectors and angular velocities are world axes in radians (enphysics.c:163),
// right-handed like LFHeli_Base.CrossProduct.
// ============================================================================

class LFHeliOwnerSync
{
    static const int PART_POSE = 1;
    static const int PART_STICK = 2;
    static const int PART_SOFT = 4;
    // A test build may switch parts off to compare them within one flight.
    static int s_Parts = 7;

    static const float SOFT_MIN_AGL_M = 2.0;       // closer to the ground the native correction stays
    static const float SOFT_CONTACT_QUIET_S = 0.5; // and so it does right after a contact

    static const float HIDE_MIN_M = 0.05;          // smaller differences are not seen
    static const float HIDE_MIN_RAD = 0.0025;
    static const float HIDE_MAX_M = 25.0;          // bigger ones are not lost Moves
    static const float HIDE_MAX_RAD = 0.4;
    static const float HIDE_MAX_DV_MPS = 8.0;
    static const float PULL_ACCEL_MPS2 = 5.0;
    static const float PULL_TOP_MIN_MPS = 1.5;
    static const float PULL_TOP_MAX_MPS = 7.0;
    static const float PULL_TOP_PER_MPS = 0.2;     // share of the airspeed that a payment may use
    static const float SPIN_ACCEL_RADS2 = 1.0;
    static const float SPIN_TOP_RADS = 0.25;

    static const float AXES_TOLERANCE = 0.002;     // distance between unit vectors, about 0.1 degrees
    static const float PLACE_TOLERANCE_M = 0.01;
    static const float MOVED_MISS_M = 0.05;        // moved step that did not end where it was asked
    static const float OWED_MISS_M = 0.25;         // something else moved the body during a payment
    static const float SPEED_TOLERANCE = 0.05;     // a velocity written has to read back at once
    static const int MAX_POSE_FAILS = 40;
    static const int MAX_SOFT_FAILS = 3;
    static const float REPORT_EVERY_S = 5.0;

    // Current step. CommitFlightPhysics writes the two accelerations, so the end of the step
    // is known before the physics runs.
    vector m_Pose[4];                    // pose the solver flies
    vector m_Body[4];                    // pose of the rigid body
    bool m_HavePose;                     // both belong to this step
    vector m_Accel;                      // m/s2, gravity included
    vector m_Alpha;                      // rad/s2
    bool m_StickSampled;                 // the Move of this step carries the sample already flown

    protected vector m_LastAccel;
    protected vector m_LastAlpha;
    protected bool m_NextIsReplay;
    protected int m_NextReplayId;
    protected bool m_Replay;
    protected int m_ReplayId;

    // Last step the pilot saw: where the body ends it and the Move that flew it, known once
    // the engine asks for that Move (-1 until then).
    protected vector m_Ref[4];
    protected vector m_RefVel;
    protected int m_RefId;
    protected bool m_RefNew;

    // Difference still owed, from the seen pose to the authority one, and its payment.
    protected bool m_Pending;
    protected bool m_Owed;
    protected vector m_Gap;
    protected vector m_Turn;
    protected vector m_Pull;
    protected vector m_Spin;
    protected bool m_PullOn;
    protected bool m_Moved;
    protected bool m_Rewound;

    protected bool m_PoseOff;
    protected bool m_SoftOff;
    protected int m_PoseFails;
    protected int m_SoftFails;

    protected int m_CountSteps;
    protected int m_CountRewinds;
    protected int m_CountRepeats;
    protected int m_CountMoved;
    protected int m_CountDropped;
    protected float m_PeakSize;
    protected float m_PeakAngle;
    protected float m_PeakLag;
    protected float m_PeakMiss;
    protected float m_PeakMissAngle;
    protected float m_ReportAccum;

    void LFHeliOwnerSync()
    {
        m_RefId = -1;
    }

    bool PartOn(int part)
    {
        return (s_Parts & part) != 0;
    }

    protected bool SoftOn()
    {
        return !m_SoftOff && !m_PoseOff && PartOn(PART_POSE) && PartOn(PART_SOFT);
    }

    // ---- pawn hooks (owner) ----

    // A correction that repeats Moves: the body already is at the authority state.
    void OnRewind()
    {
        m_CountRewinds = m_CountRewinds + 1;
        m_NextIsReplay = false;
        m_PullOn = false;
        m_Moved = false;
        m_Rewound = true;
        if (m_RefId < 0)
            Clear();
        else
            m_Pending = true;
    }

    void OnReplay(int moveId)
    {
        m_NextIsReplay = true;
        m_NextReplayId = moveId;
        m_StickSampled = false;
    }

    // The engine asks for the Move after the step was simulated: its id names that step.
    void OnObtain(int moveId)
    {
        m_NextIsReplay = false;
        m_StickSampled = false;
        m_RefId = -1;
        if (m_RefNew)
            m_RefId = moveId;
        m_RefNew = false;
    }

    // Nobody at the controls: nothing seen, nothing owed.
    void Reset()
    {
        Clear();
        m_RefId = -1;
        m_RefNew = false;
        m_PullOn = false;
        m_StickSampled = false;
    }

    // ---- step hooks ----

    // Owner, first call of EOnSimulate. True when the step repeats a Move.
    bool StepBegin(notnull LFHeli_Base heli, bool allowed)
    {
        float miss;
        vector missTurn;
        vector vel;

        m_HavePose = false;
        m_LastAccel = m_Accel;
        m_LastAlpha = m_Alpha;
        m_Accel = vector.Zero;
        m_Alpha = vector.Zero;
        m_Replay = m_NextIsReplay;
        m_ReplayId = m_NextReplayId;
        m_NextIsReplay = false;
        if (m_Replay)
        {
            m_CountRepeats = m_CountRepeats + 1;
            return true;
        }

        m_CountSteps = m_CountSteps + 1;
        if (m_PullOn)
        {
            vel = GetVelocity(heli) - m_Pull;
            SetVelocity(heli, vel);
            dBodySetAngularVelocity(heli, dBodyGetAngularVelocity(heli) - m_Spin);
            m_PullOn = false;
            if (vector.Distance(GetVelocity(heli), vel) > SPEED_TOLERANCE)
                Disable("a written velocity does not read back");
        }
        if (!m_Owed)
        {
            m_Pull = vector.Zero;
            m_Spin = vector.Zero;
        }
        if (m_RefId >= 0)
        {
            dBodyGetWorldTransform(heli, m_Body);
            miss = vector.Distance(m_Body[3], m_Ref[3]);
            if (!m_Rewound)
            {
                missTurn = TurnBetween(m_Ref, m_Body);
                m_PeakMiss = Math.Max(m_PeakMiss, miss);
                m_PeakMissAngle = Math.Max(m_PeakMissAngle, missTurn.Length());
            }
            if (m_Pending)
            {
                // No Move was left to repeat: the seen step is already behind the body.
                HideStep(heli, allowed, 0.0);
            }
            else if (m_Moved)
            {
                if (miss > MOVED_MISS_M)
                    Fail("moved step ended " + miss.ToString() + " m away");
                else
                    m_SoftFails = 0;
            }
            else if (m_Owed && miss > OWED_MISS_M)
            {
                Clear();
            }
        }
        m_Pending = false;
        m_Moved = false;
        m_Rewound = false;
        return false;
    }

    // Both sides, in place of LFHeliSnapshot.Fill. False: the caller samples the entity.
    bool ReadPose(notnull LFHeli_Base heli, notnull LFHeliSnapshot snap, float dt)
    {
        vector angles;
        float lag;

        m_HavePose = false;
        if (m_PoseOff || !PartOn(PART_POSE))
            return false;

        dBodyGetWorldTransform(heli, m_Body);
        if (m_Owed && !m_Replay)
        {
            m_Pose[0] = Turned(m_Body[0], m_Turn);
            m_Pose[1] = Turned(m_Body[1], m_Turn);
            m_Pose[2] = Turned(m_Body[2], m_Turn);
            m_Pose[3] = m_Body[3] + m_Gap;
        }
        else
        {
            m_Pose[0] = m_Body[0];
            m_Pose[1] = m_Body[1];
            m_Pose[2] = m_Body[2];
            m_Pose[3] = m_Body[3];
        }

        // The angles have to come back as the same pose through the function that builds the
        // target pose in CommitFlightPhysics; otherwise the entity angles stay in use.
        if (!AnglesOf(m_Pose, angles))
        {
            m_PoseFails = m_PoseFails + 1;
            if (m_PoseFails >= MAX_POSE_FAILS)
            {
                m_PoseOff = true;
                Clear();
                Print("[LFHELI-SYNC] body pose off: its angles do not match the engine, angles=" + angles.ToString());
            }
            return false;
        }
        m_PoseFails = 0;

        if (!m_Replay)
        {
            lag = vector.Distance(m_Body[3], heli.GetPosition());
            m_PeakLag = Math.Max(m_PeakLag, lag);
        }
        snap.FillPose(m_Pose[3], angles, GetVelocity(heli), dt);
        m_HavePose = true;
        return true;
    }

    // Owner, between the snapshot and the forces: the last repeated step has to end at the
    // pose the pilot saw, so the body is moved before it flies that step.
    void BeforeForces(notnull LFHeli_Base heli, bool allowed, float dt)
    {
        if (!m_Replay || !m_Pending || !m_HavePose || m_ReplayId < m_RefId)
            return;
        m_Pending = false;
        HideStep(heli, allowed, dt);
    }

    // Owner, last call of EOnSimulate: the forces are on the body and the physics has not run.
    void StepEnd(notnull LFHeli_Base heli, bool allowed, float dt)
    {
        vector vel;
        vector spin;

        if (m_Replay)
            return;
        if (!m_HavePose)
            dBodyGetWorldTransform(heli, m_Body);
        if (m_Owed)
        {
            if (allowed && m_HavePose)
                Pay(heli, dt);
            else
                Clear();
        }

        vel = GetVelocity(heli) + m_Accel * dt;
        spin = (dBodyGetAngularVelocity(heli) + m_Alpha * dt) * dt;
        m_Ref[0] = Turned(m_Body[0], spin);
        m_Ref[1] = Turned(m_Body[1], spin);
        m_Ref[2] = Turned(m_Body[2], spin);
        m_Ref[3] = m_Body[3] + vel * dt;
        m_RefVel = vel;
        if (m_PullOn)
            m_RefVel = vel - m_Pull;
        m_RefNew = true;
        m_RefId = -1;
    }

    // Velocity of the flight itself, without the extra one of a payment (HUD).
    vector Shown(vector velocity)
    {
        if (m_PullOn)
            return velocity - m_Pull;
        return velocity;
    }

    // ---- soft correction ----

    // m_Body stands at the authority state. dt above zero: it is about to repeat the last step
    // the pilot saw. dt zero: that step is already flown.
    protected void HideStep(notnull LFHeli_Base heli, bool allowed, float dt)
    {
        vector vel;
        vector spin;
        vector trueEnd[4];
        vector start[4];
        vector gap;
        vector turn;
        float size;
        float angle;

        vel = GetVelocity(heli) + m_LastAccel * dt;
        spin = (dBodyGetAngularVelocity(heli) + m_LastAlpha * dt) * dt;
        trueEnd[0] = Turned(m_Body[0], spin);
        trueEnd[1] = Turned(m_Body[1], spin);
        trueEnd[2] = Turned(m_Body[2], spin);
        trueEnd[3] = m_Body[3] + vel * dt;
        gap = trueEnd[3] - m_Ref[3];
        turn = TurnBetween(m_Ref, trueEnd);
        size = gap.Length();
        angle = turn.Length();
        m_PeakSize = Math.Max(m_PeakSize, size);
        m_PeakAngle = Math.Max(m_PeakAngle, angle);

        if (!allowed || !SoftOn() || size > HIDE_MAX_M || angle > HIDE_MAX_RAD || vector.Distance(vel, m_RefVel) > HIDE_MAX_DV_MPS)
        {
            Clear();
            return;
        }
        if (!m_Owed && size < HIDE_MIN_M && angle < HIDE_MIN_RAD)
            return;

        spin = spin * -1.0;
        start[0] = Turned(m_Ref[0], spin);
        start[1] = Turned(m_Ref[1], spin);
        start[2] = Turned(m_Ref[2], spin);
        start[3] = m_Ref[3] - vel * dt;
        if (!MoveBody(heli, start))
        {
            Fail("the body did not move");
            return;
        }
        m_Gap = gap;
        m_Turn = turn;
        m_Owed = true;
        m_Moved = true;
        m_CountMoved = m_CountMoved + 1;
    }

    // Moves entity and body without changing their motion. False: the body stayed behind.
    protected bool MoveBody(notnull LFHeli_Base heli, vector pose[4])
    {
        vector vel = GetVelocity(heli);
        vector spin = dBodyGetAngularVelocity(heli);
        vector angles;
        bool moved;

        heli.SetTransform(pose);
        moved = IsBodyAt(heli, pose);
        if (!moved && AnglesOf(pose, angles))
        {
            heli.SetPosition(pose[3]);
            heli.SetOrientation(angles);
            moved = IsBodyAt(heli, pose);
        }
        SetVelocity(heli, vel);
        dBodySetAngularVelocity(heli, spin);
        return moved;
    }

    protected bool IsBodyAt(notnull LFHeli_Base heli, vector pose[4])
    {
        dBodyGetWorldTransform(heli, m_Body);
        if (vector.Distance(m_Body[3], pose[3]) > PLACE_TOLERANCE_M)
            return false;
        return AxesApart(m_Body[0], m_Body[1], m_Body[2], pose) <= AXES_TOLERANCE;
    }

    // One live step of the payment. Runs after the forces: the drag of the solver must not see
    // the extra velocity, and SetVelocity keeps the forces already on the body.
    protected void Pay(notnull LFHeli_Base heli, float dt)
    {
        vector vel = GetVelocity(heli);
        vector omega = dBodyGetAngularVelocity(heli);
        float top = Math.Clamp(1.0 + PULL_TOP_PER_MPS * vel.Length(), PULL_TOP_MIN_MPS, PULL_TOP_MAX_MPS);

        m_Pull = Approach(m_Gap, m_Pull, top, PULL_ACCEL_MPS2, dt);
        m_Spin = Approach(m_Turn, m_Spin, SPIN_TOP_RADS, SPIN_ACCEL_RADS2, dt);
        SetVelocity(heli, vel + m_Pull);
        dBodySetAngularVelocity(heli, omega + m_Spin);
        m_PullOn = true;
        m_Gap = m_Gap - m_Pull * dt;
        m_Turn = m_Turn + Cross(omega, m_Turn) * dt - m_Spin * dt;
        if (m_Gap.Length() < 0.01 && m_Turn.Length() < 0.0005 && m_Pull.Length() < 0.4 && m_Spin.Length() < 0.03)
            m_Owed = false;
    }

    // Nothing owed any more. An extra velocity still on the body leaves with the next StepBegin.
    protected void Clear()
    {
        if (m_Owed)
            m_CountDropped = m_CountDropped + 1;
        m_Owed = false;
        m_Pending = false;
        m_Gap = vector.Zero;
        m_Turn = vector.Zero;
    }

    protected void Fail(string reason)
    {
        Clear();
        m_SoftFails = m_SoftFails + 1;
        Print("[LFHELI-SYNC] soft correction failed n=" + m_SoftFails.ToString() + " " + reason);
        if (m_SoftFails >= MAX_SOFT_FAILS)
            Disable("too many failures");
    }

    protected void Disable(string reason)
    {
        Clear();
        m_SoftOff = true;
        Print("[LFHELI-SYNC] soft correction off, native corrections from here: " + reason);
    }

    // ---- vectors ----

    // Next rate of a payment: brakes in time, limited in size and in change per step.
    static vector Approach(vector owed, vector rate, float top, float accel, float dt)
    {
        float dist = owed.Length();
        float speed;
        float change;
        vector want = vector.Zero;
        vector step;

        if (dist > 0.000001)
        {
            speed = Math.Min(Math.Sqrt(accel * dist), top);
            speed = Math.Min(speed, dist / dt);
            want = owed * (speed / dist);
        }
        step = want - rate;
        change = step.Length();
        if (change > accel * dt)
            step = step * (accel * dt / change);
        return rate + step;
    }

    static vector Cross(vector a, vector b)
    {
        return Vector(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]);
    }

    // v turned by a rotation vector.
    static vector Turned(vector v, vector turn)
    {
        float angle = turn.Length();
        float cosA;
        float sinA;
        float along;
        vector axis;

        if (angle < 0.0000001)
            return v;
        axis = turn * (1.0 / angle);
        cosA = Math.Cos(angle);
        sinA = Math.Sin(angle);
        along = vector.Dot(axis, v) * (1.0 - cosA);
        return v * cosA + Cross(axis, v) * sinA + axis * along;
    }

    // Rotation vector that carries the axes of one pose to another, below a quarter turn.
    static vector TurnBetween(vector poseA[4], vector poseB[4])
    {
        vector sum = Cross(poseA[0], poseB[0]) + Cross(poseA[1], poseB[1]) + Cross(poseA[2], poseB[2]);
        float sine;

        sum = sum * 0.5;
        sine = sum.Length();
        if (sine > 0.000001 && sine < 0.99)
            sum = sum * (Math.Asin(sine) / sine);
        return sum;
    }

    // Yaw, pitch and roll of a pose in degrees, in the order and signs of SetOrientation: the
    // inverse of LFHeliFlightModel.RefreshUpAxis. YawPitchRollMatrix builds the target pose of
    // CommitFlightPhysics, so it decides; the engine's own angles are the second choice.
    static bool AnglesOf(vector pose[4], out vector angles)
    {
        float yaw = Math.Atan2(pose[2][0], pose[2][2]) * Math.RAD2DEG;
        float pitch = Math.Asin(Math.Clamp(pose[2][1], -1.0, 1.0)) * Math.RAD2DEG;
        float roll = Math.Atan2(0.0 - pose[0][1], pose[1][1]) * Math.RAD2DEG;

        angles = Vector(yaw, pitch, roll);
        if (AreAnglesOf(angles, pose))
            return true;
        angles = Math3D.MatrixToAngles(pose);
        if (AreAnglesOf(angles, pose))
            return true;
        angles[2] = 0.0 - angles[2];
        return AreAnglesOf(angles, pose);
    }

    static bool AreAnglesOf(vector angles, vector pose[4])
    {
        vector check[3];

        Math3D.YawPitchRollMatrix(angles, check);
        return AxesApart(check[0], check[1], check[2], pose) <= AXES_TOLERANCE;
    }

    static float AxesApart(vector right, vector up, vector forward, vector pose[4])
    {
        float apart = vector.Distance(right, pose[0]);

        apart = Math.Max(apart, vector.Distance(up, pose[1]));
        return Math.Max(apart, vector.Distance(forward, pose[2]));
    }

#ifdef DIAG
    // Owner, one line every few seconds: what the corrections did, how far the picture was from
    // the body and how well the end of a step is known in advance.
    void Report(float dt)
    {
        string line;

        m_ReportAccum = m_ReportAccum + dt;
        if (m_ReportAccum < REPORT_EVERY_S)
            return;
        m_ReportAccum = 0;
        line = "[LFHELI-SYNC] t=" + GetGame().GetTickTime().ToString() + " steps=" + m_CountSteps.ToString() + " rewinds=" + m_CountRewinds.ToString() + " repeats=" + m_CountRepeats.ToString();
        line = line + " moved=" + m_CountMoved.ToString() + " dropped=" + m_CountDropped.ToString() + " size=" + m_PeakSize.ToString() + " turn=" + m_PeakAngle.ToString();
        line = line + " lag=" + m_PeakLag.ToString() + " miss=" + m_PeakMiss.ToString() + " missTurn=" + m_PeakMissAngle.ToString() + " parts=" + s_Parts.ToString();
        line = line + " poseOff=" + m_PoseOff.ToString() + " softOff=" + m_SoftOff.ToString() + " fails=" + m_SoftFails.ToString();
        Print(line);
        m_CountSteps = 0;
        m_CountRewinds = 0;
        m_CountRepeats = 0;
        m_CountMoved = 0;
        m_CountDropped = 0;
        m_PeakSize = 0;
        m_PeakAngle = 0;
        m_PeakLag = 0;
        m_PeakMiss = 0;
        m_PeakMissAngle = 0;
    }
#endif
}

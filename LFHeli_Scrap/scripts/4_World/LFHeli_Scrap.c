class LFScrap_Magnet extends LFK_Module {}
class LFScrap_Crop extends LFK_Module {}
class LFScrap_Sides extends LFK_Module {}
class LFScrap_FT extends LFK_Module {}

class LFHeli_Scrap extends LFHeli_Placeholder
{
    // Equipment extension. No flight move, transform or vehicle net variables.
    protected ref LFK_Control m_LFK;
    protected ref LFK_Cosmetics m_LFKShow;

    LFK_Control LFKController()
    {
        if (!m_LFK)
            m_LFK = new LFK_Control(this);
        return m_LFK;
    }

    bool LFKFlying()
    {
        if (!GetGame().IsDedicatedServer() || !EngineIsOn() || !IsFlightActiveState() || !m_Snap)
            return false;
        return m_Snap.ComputeAGL(GetPosition()) > 0.20;
    }

    // Server integrations can narrow the vanilla rules for protected areas.
    // LFK_Work also checks the first contact, crew, damage permissions and target class.
    bool LFKAllows(PlayerBase pilot, Object target, vector point, int mode)
    {
        return pilot && target && !IsRuined() && CrewMember(0) == pilot && pilot.IsAlive() && !pilot.IsUnconscious();
    }

    override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
    {
        if (rpc_type == LFK_Control.REQUEST)
        {
            if (GetGame().IsDedicatedServer() && sender && CrewMember(0))
                LFKController().ServerInput(sender, ctx);
            return;
        }
        if (rpc_type == LFK_Control.REPLY)
        {
            if (!GetGame().IsDedicatedServer() && m_LFK)
                m_LFK.Receive(ctx);
            return;
        }
        if (rpc_type == LFK_Control.EFFECT)
        {
            if (!GetGame().IsDedicatedServer() && GetGame().GetPlayer())
            {
                if (!m_LFKShow)
                    m_LFKShow = new LFK_Cosmetics(this);
                m_LFKShow.Receive(ctx);
            }
            return;
        }
        super.OnRPC(sender, rpc_type, ctx);
    }

    protected void LFKOff()
    {
        if (m_LFK)
            m_LFK.Invalidate();
        if (m_LFKShow)
            m_LFKShow.Stop();
    }

    override void OnDriverExit(Human player)
    {
        LFKOff();
        super.OnDriverExit(player);
    }

    override void OnEngineStop()
    {
        LFKOff();
        super.OnEngineStop();
    }

    override bool IsVitalRadiator()
    {
        return false;
    }

    override bool IsDoorMounted(int idx)
    {
        return false;
    }

    override bool CanReleaseAttachment(EntityAI attachment)
    {
        if (LFHeliEngineOnReplicated() || (LFK_Module.Cast(attachment) && GetVelocity(this).Length() > 0.15))
            return false;
        return super.CanReleaseAttachment(attachment);
    }

    override bool CanReceiveAttachment(EntityAI attachment, int slotId)
    {
        if (LFHeliEngineOnReplicated() || (LFK_Module.Cast(attachment) && GetVelocity(this).Length() > 0.15))
            return false;
        return super.CanReceiveAttachment(attachment, slotId);
    }

#ifdef DIAG
    // LFHeli_Base calls this after every spawn, loaded vehicles included. Keep the saved cargo,
    // fittings and fuel; a debug menu calls OnDebugSpawn and gets the airframe ready to fly.
    override protected void LFHeliAutoCondition()
    {
    }
#endif

    // The torque controller divides the requested angle change by dt.
    // Near lift-off a hard zero therefore asks for the entire tilt in one
    // physics step. Follow a damped rate on both peers until lift-off instead.
    override protected bool CommitFlightPhysics(bool ownerSide, float dt, bool autoPark)
    {
        if (m_State == LFHeliState.FLIGHT && !autoPark && !m_FlightAirborne && m_Tuning && m_Snap && m_Targets && m_Inputs)
        {
            if (m_Tuning.AttitudeForceMode == 1 && m_Snap.m_AGL <= m_Tuning.LiftoffAglM && !m_Inputs.m_Recover && dt >= DT_MIN && dt <= m_Tuning.DtMax)
            {
                vector tilt = m_Snap.m_Orient;
                float remain = 1.0 - Math.Clamp(0.25 * m_Tuning.AttitudeDGainPerS * dt, 0.0, 1.0);
                m_Targets.m_Orient = Vector(m_Targets.m_Orient[0], tilt[1] * remain, tilt[2] * remain);
            }
        }
        return super.CommitFlightPhysics(ownerSide, dt, autoPark);
    }

    // Only advance the pilot's lever after confirmed lift-off, clear of the
    // contact region. A rewind always restores the server's continuous level.
    override protected void OwnerForceSimulate(float dt)
    {
        if (m_State == LFHeliState.FLIGHT && m_FlightAirborne && m_Tuning && m_Inputs && m_Snap && m_Targets)
        {
            if (dt >= DT_MIN && dt <= m_Tuning.DtMax && m_Snap.m_AGL > 1.0 && !IsForceSpikeWindowCli() && !m_Inputs.m_RecoverRaw && (EngineIsOn() || m_EngineOnAuthority))
                StepCollectiveLevel(m_Inputs.m_CollectiveRaw, dt);
        }
        super.OwnerForceSimulate(dt);
    }

    // Replaying neutral moves after a soft contact can integrate gravity
    // again before the ground state arrives. End only the local replay
    // at rest. New moves are still sampled and sent to the server.
    // Decided before the Core sees the Move: LFHeliOwnerSync takes the step after a Move
    // that it was given for a repeated one, and none follows a refused Move.
    protected override event bool ReplayMove(PawnMove pMove)
    {
        LFHeliMove move = LFHeliMove.Cast(pMove);
        if (ScrapEndsReplay(move))
        {
            m_Inputs.ReadFromMove(move);
            return false;
        }
        return super.ReplayMove(pMove);
    }

    protected bool ScrapEndsReplay(LFHeliMove move)
    {
        // Rotor below working speed: nothing flies the helicopter, whatever the pilot holds.
        bool idle = m_State == LFHeliState.PARKED || m_State == LFHeliState.SPOOLING;
        bool atRest = m_State == LFHeliState.GROUND_READY && !m_FlightAirborne;
        bool landing = m_State == LFHeliState.FLIGHT && m_FlightAirborne;
        if ((!idle && !atRest && !landing) || m_LiftoffTicks != 0)
            return false;
        if (GetGame().IsServer() || !IsOwner() || !CrewMember(0) || !m_Tuning || !m_Snap || !m_Inputs || !ForceCommitEnabled())
            return false;
        if (!move)
            return false;
        if (!idle && (move.m_CollectiveRaw != 0 || move.m_RecoverRaw || move.m_CyclicPitchRaw != 0 || move.m_CyclicRollRaw != 0 || move.m_YawRaw != 0))
            return false;
        float now = GetGame().GetTickTime();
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

    // Two things around the start of the Core: the flight profile, written before the Core
    // looks for it, and the view of the other players' machines.
    override void EEInit()
    {
        if (GetGame() && GetGame().IsServer())
            ScrapWriteFirstProfile();
        super.EEInit();
#ifndef SERVER
        // Apply after gameplay updates so the next native sync does not
        // replace the adjustment before it can be drawn.
        if (GetGame() && !GetGame().IsServer() && !GetGame().IsDedicatedServer())
        {
            ScriptInvoker queue = GetGame().GetPostUpdateQueue(CALL_CATEGORY_GAMEPLAY);
            if (queue && queue.Count(ScrapUpdateRemoteView) == 0)
                queue.Insert(ScrapUpdateRemoteView);
        }
#endif
    }

    // The flight approved for this airframe: forces instead of written velocities, so the
    // pilot predicts the flight, and a touchdown decided by contact. By default the Core has
    // the forces off and closes the touchdown at 0.4 m. An existing file is never touched.
    protected void ScrapWriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.TouchdownAglM = 0.06;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LF-SCRAP] flight profile not written: " + err);
    }

#ifndef SERVER
    override void EEDelete(EntityAI parent)
    {
        if (GetGame())
        {
            ScriptInvoker queue = GetGame().GetPostUpdateQueue(CALL_CATEGORY_GAMEPLAY);
            if (queue)
                queue.Remove(ScrapUpdateRemoteView);
        }
        super.EEDelete(parent);
    }

    // A remote Car can deliver nearly continuous velocity but uneven steps of
    // position. Integrate the velocity for one frame, then reconcile
    // the residual with the native sample. Never filter the pilot or authority.
    protected bool m_ScrapViewReady;
    protected vector m_ScrapViewPos;
    protected vector m_ScrapViewVelocity;
    protected vector m_ScrapLastNative;

    protected void ScrapUpdateRemoteView(float timeSlice)
    {
        if (!GetGame().IsServer() && !GetGame().IsDedicatedServer() && !IsOwner() && !IsAuthority())
            ScrapUpdateRemotePosition(timeSlice);
        else
            m_ScrapViewReady = false;
    }

    protected void ScrapUpdateRemotePosition(float dt)
    {
        Human pilot = CrewMember(0);
        if (!pilot || pilot == GetGame().GetPlayer() || !EngineIsOn() || dt <= 0 || dt > 0.100 || dt != dt)
        {
            m_ScrapViewReady = false;
            return;
        }

        vector sample = GetPosition();
        vector velocity = GetVelocity(this);
        if (!IsFiniteVector(sample) || !IsFiniteVector(velocity))
        {
            m_ScrapViewReady = false;
            return;
        }

        // Leave ground contact and dismount completely to the native body.
        float height = LFHeliHudAGL();
        if (height <= 0.35 || height != height)
        {
            m_ScrapViewReady = false;
            return;
        }

        vector lastView = m_ScrapViewPos;
        vector lastVelocity = m_ScrapViewVelocity;
        vector lastNative = m_ScrapLastNative;
        m_ScrapLastNative = sample;
        m_ScrapViewPos = sample;
        m_ScrapViewVelocity = velocity;
        if (!m_ScrapViewReady)
        {
            m_ScrapViewReady = true;
            return;
        }

        // Do not advance frozen coordinates. Reject large discontinuities and
        // fade to the native body before landing. Bound each correction.
        float fade = Math.Clamp((height - 0.35) / 0.8, 0.0, 1.0);
        float lateral = Math.Pow(Math.EULER, -dt / 0.25);
        bool changed = false;
        for (int axis = 0; axis < 3; axis++)
        {
            if (lastView[axis] == sample[axis] || lastNative[axis] == sample[axis])
                continue;
            float advance = (lastVelocity[axis] + velocity[axis]) * (0.5 * dt);
            float correction;
            if (axis == 1)
            {
                float residual = (lastView[axis] + advance) - sample[axis];
                correction = residual * Math.Pow(Math.EULER, -dt / 0.19) * fade;
                if (Math.AbsFloat(correction) > 0.10)
                    continue;
            }
            else
            {
                // Use a local delta to preserve precision far from the origin.
                if (Math.AbsFloat(velocity[axis]) < 0.20)
                    continue;
                float delta = (lastView[axis] - sample[axis]) + advance;
                if (Math.AbsFloat(delta) > 0.28)
                    continue;
                correction = Math.Clamp(delta * lateral, -0.16, 0.16) * fade;
            }
            if (correction != correction || Math.AbsFloat(correction) < 0.00025)
                continue;
            sample[axis] = sample[axis] + correction;
            changed = true;
        }
        if (!changed)
            return;
        m_ScrapViewPos = sample;
        SetPosition(sample);
    }
#endif

    // The pilot pose and DrivingWheel share the native steering channel.
    // Keep the Core throttle and brake policy. The Scrap has no road wheels.
    protected float ScrapWheelDemand()
    {
        if (!m_Inputs || !CrewMember(0))
            return 0;
        return Math.Clamp(m_Inputs.m_CyclicRollRaw, -1.0, 1.0) * 0.20;
    }

    override void OnInput(float dt)
    {
        super.OnInput(dt);
        SetSteering(ScrapWheelDemand());
    }

    override protected void DriveRotorVisual(float timeSlice)
    {
        super.DriveRotorVisual(timeSlice);
        SetAnimationPhase("collective", Math.Clamp(0.5 + 0.5 * m_CollectiveNet, 0.0, 1.0));
        if (m_Inputs)
            SetAnimationPhase("pedals", Math.Clamp(0.5 + 0.5 * m_Inputs.m_Yaw, 0.0, 1.0));
    }
};

#ifndef SERVER
// Keep the outgoing exterior camera attached to its last valid pose while
// DayZ blends into the on-foot view. The camera result itself is engine-owned.
modded class DayZPlayerCamera3rdPersonVehicle
{
    protected bool m_LFScrapPoseValid;
    protected vector m_LFScrapPose[4];
    protected float m_LFScrapDistance;
#ifdef DIAG
    protected bool m_LFScrapRecordedExit;
#endif

    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        LFHeli_Scrap scrap = LFHeli_Scrap.Cast(m_Transport);
        HumanCommandVehicle cmd;
        if (scrap && m_pPlayer)
            cmd = m_pPlayer.GetCommand_Vehicle();

        if (m_LFScrapPoseValid && (!m_Transport || (scrap && (!cmd || cmd.GetTransport() != scrap || !dBodyIsSet(scrap)))))
        {
#ifdef DIAG
            if (!m_LFScrapRecordedExit)
            {
                m_LFScrapRecordedExit = true;
                Print("[LF-SCRAP] exterior blend null=" + (m_Transport == null).ToString() + " cmd=" + (cmd != null).ToString());
            }
#endif
            for (int j = 0; j < 4; ++j)
                pOutResult.m_CameraTM[j] = m_LFScrapPose[j];
            pOutResult.m_fDistance = m_LFScrapDistance;
            pOutResult.m_CollisionIgnoreEntity = scrap;
            pOutResult.m_fUseHeading = 0;
            pOutResult.m_fInsideCamera = 0;
            pOutResult.m_fIgnoreParentRoll = 1;
            pOutResult.m_fIgnoreParentPitch = 1;
            pOutResult.m_fIgnoreParentYaw = 0;
            pOutResult.m_bUpdateWhenBlendOut = false;
            StdFovUpdate(pDt, pOutResult);
            return;
        }
        super.OnUpdate(pDt, pOutResult);
        m_LFScrapPoseValid = scrap != null;
        if (m_LFScrapPoseValid)
        {
            for (int k = 0; k < 4; ++k)
                m_LFScrapPose[k] = pOutResult.m_CameraTM[k];
            m_LFScrapDistance = pOutResult.m_fDistance;
        }
    }
};
#endif

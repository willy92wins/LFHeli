// An air-cooled engine module. Only the vehicle tank drives flight consumption.
class LFHeli_Gaviota extends LFHeli_Placeholder
{
    // The inherited orbit is sized and centred for the OH-1.
    override float GetTransportCameraDistance()
    {
        return 9.0;
    }

    override vector GetTransportCameraOffset()
    {
        return "0 0.6 0";
    }

    protected float m_GaviotaServiceTime;
#ifdef DIAG
    protected float m_GaviotaSampleTime;
    protected int m_GaviotaSamples;
#endif

    // The flight profile, written before the Core looks for it.
    override void EEInit()
    {
        if (GetGame() && GetGame().IsServer())
            GaviotaWriteFirstProfile();
        super.EEInit();
    }

    // Forces instead of written velocities, so the pilot's machine predicts the flight, and a
    // touchdown decided by contact. By default the Core has the forces off and closes the
    // touchdown at 0.4 m. An existing file is never touched.
    protected void GaviotaWriteFirstProfile()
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
            Print("[GAVIOTA] flight profile not written: " + err);
    }

    // The Core asks for a level airframe until lift-off, and the torque controller divides the
    // angle by dt: on a slope that is the whole tilt in one physics step. The skids let go of
    // it at a damped rate instead, on both peers.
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

    // Replaying Moves on the ground integrates gravity again without the contact, and the
    // pilot sees the airframe jump. The local replay ends while nothing flies it; new Moves
    // are still sampled and sent. Decided before the Core sees the Move: LFHeliOwnerSync takes
    // the step after a Move that it was given for a repeated one, and none follows a refused one.
    protected override event bool ReplayMove(PawnMove pMove)
    {
        LFHeliMove move = LFHeliMove.Cast(pMove);
        if (GaviotaEndsReplay(move))
        {
            m_Inputs.ReadFromMove(move);
            return false;
        }
        return super.ReplayMove(pMove);
    }

    protected bool GaviotaEndsReplay(LFHeliMove move)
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

    // Fitted to the helicopter or to its bare airframe.
    static bool IsMountedDrive(Object candidate)
    {
        PowerGenerator drive = PowerGenerator.Cast(candidate);
        if (!drive)
            return false;
        EntityAI holder = drive.GetHierarchyParent();
        return LFHeli_Gaviota.Cast(holder) || LFGaviota_Frame.Cast(holder);
    }

    protected PowerGenerator GaviotaDrive()
    {
        return PowerGenerator.Cast(FindAttachmentBySlotName("LFGaviotaDrive"));
    }

    protected bool GaviotaDriveReady()
    {
        PowerGenerator drive = GaviotaDrive();
        if (!drive || drive.IsRuined() || !drive.HasEnergyManager() || !drive.HasSparkplug())
            return false;
        return drive.CanManipulate() && !drive.GetCompEM().IsSwitchedOn();
    }

    // The only spark plug is the one inside the power generator.
    override bool IsVitalSparkPlug()
    {
        return false;
    }

    override bool IsVitalRadiator()
    {
        return false;
    }

    override int CheckOperationalRequirements()
    {
        int result = super.CheckOperationalRequirements();
        if (!GaviotaDriveReady())
            result |= ECarOperationalState.NO_IGNITER;
        return result;
    }

    override bool CanReceiveAttachment(EntityAI attachment, int slotId)
    {
        if (!super.CanReceiveAttachment(attachment, slotId))
            return false;
        PowerGenerator drive = PowerGenerator.Cast(attachment);
        if (drive && (!drive.HasEnergyManager() || !drive.CanManipulate() || drive.GetCompEM().IsSwitchedOn()))
            return false;
        return true;
    }

    override bool CanReleaseAttachment(EntityAI attachment)
    {
        if (LFHeliEngineOnReplicated())
            return false;
        return super.CanReleaseAttachment(attachment);
    }

    // This open airframe has no doors, even if an LFHeli door slot is undefined.
    override bool IsDoorMounted(int idx)
    {
        return false;
    }

    override void OnUpdate(float dt)
    {
        super.OnUpdate(dt);
        if (!GetGame().IsServer() || !EngineIsOn())
            return;
        m_GaviotaServiceTime += dt;
        if (m_GaviotaServiceTime < 0.3)
            return;
        m_GaviotaServiceTime = 0;
        if (!GaviotaDriveReady())
            EngineStop();
    }

#ifdef DIAG
    // LFHeli_Base calls this after every spawn, loaded vehicles included.
    // Leave manual assembly and restored inventory alone unless requested.
    override protected void LFHeliAutoCondition()
    {
        string autoEquip;
        if (GetGame().CommandlineGetParam("lfheliGaviotaAutoEquip", autoEquip) && autoEquip == "1")
            OnDebugSpawn();
    }
#endif

    override void OnDebugSpawn()
    {
        if (!GetGame().IsServer() || m_State == LFHeliState.CRASHED)
            return;
        FillUpCarFluids();
        if (!GetBattery())
            GetInventory().CreateAttachment("CarBattery");
#ifdef DIAG
        int beforeDrive = CheckOperationalRequirements();
#endif
        PowerGenerator drive = GaviotaDrive();
        if (!drive)
            drive = PowerGenerator.Cast(GetInventory().CreateAttachment("PowerGenerator"));
#ifdef DIAG
        int beforePlug = CheckOperationalRequirements();
#endif
        if (drive && !drive.FindAttachmentBySlotName("SparkPlug"))
            drive.GetInventory().CreateAttachment("SparkPlug");
#ifdef DIAG
        Print("[GAVIOTA-SETUP] seats=" + CrewSize().ToString() + " beforeDrive=" + beforeDrive.ToString() + " beforePlug=" + beforePlug.ToString() + " final=" + CheckOperationalRequirements().ToString() + " ready=" + GaviotaDriveReady().ToString() + " fuel=" + LFHeliHudFuelFraction().ToString());
#endif
    }

    override protected void DriveRotorVisual(float timeSlice)
    {
        super.DriveRotorVisual(timeSlice);
        SetAnimationPhase("dial_spd", Math.Clamp(LFHeliHudGroundSpeedKmh() / 240.0, 0.0, 1.0));
        SetAnimationPhase("dial_agl", Math.Clamp(LFHeliHudAGL() / 500.0, 0.0, 1.0));
        SetAnimationPhase("dial_rpm", Math.Clamp(m_RotorVisSpin, 0.0, 1.0));
        SetAnimationPhase("dial_gas", Math.Clamp(LFHeliHudFuelFraction(), 0.0, 1.0));
        SetAnimationPhase("collective", Math.Clamp(m_CollectiveLevelF / 20.0, 0.0, 1.0));
        if (m_Inputs)
        {
            SetAnimationPhase("stick_pitch", Math.Clamp(0.5 + 0.5 * m_Inputs.m_CyclicPitch, 0.0, 1.0));
            SetAnimationPhase("stick_roll", Math.Clamp(0.5 + 0.5 * m_Inputs.m_CyclicRoll, 0.0, 1.0));
            SetAnimationPhase("pedals", Math.Clamp(0.5 + 0.5 * m_Inputs.m_Yaw, 0.0, 1.0));
        }
#ifdef DIAG
        if (m_GaviotaSamples < 12 && LFHeliEngineOnReplicated())
        {
            m_GaviotaSampleTime += timeSlice;
            if (m_GaviotaSampleTime > 1.13)
            {
                m_GaviotaSampleTime = 0;
                m_GaviotaSamples++;
                Print("[GAVIOTA-PANEL] rpm=" + GetAnimationPhase("dial_rpm").ToString() + " fuel=" + GetAnimationPhase("dial_gas").ToString() + " main=" + GetAnimationPhase("main_rotor_spin").ToString() + " tail=" + GetAnimationPhase("tail_rotor_spin").ToString() + " collective=" + GetAnimationPhase("collective").ToString() + " agl=" + LFHeliHudAGL().ToString());
            }
        }
#endif
    }
};

// The generator cannot also supply standalone appliances while installed.
modded class ActionTurnOnPowerGenerator
{
    protected bool GaviotaMounted(ActionTarget target)
    {
        return target && LFHeli_Gaviota.IsMountedDrive(target.GetObject());
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (GaviotaMounted(target))
            return false;
        return super.ActionCondition(player, target, item);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        if (action_data && action_data.m_Target && !GaviotaMounted(action_data.m_Target))
            super.OnExecuteServer(action_data);
    }
};

modded class ActionPlugIn
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!target || LFHeli_Gaviota.IsMountedDrive(target.GetObject()) || LFHeli_Gaviota.IsMountedDrive(item))
            return false;
        return super.ActionCondition(player, target, item);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        if (!action_data || !action_data.m_Target || LFHeli_Gaviota.IsMountedDrive(action_data.m_Target.GetObject()) || LFHeli_Gaviota.IsMountedDrive(action_data.m_MainItem))
            return;
        super.OnExecuteServer(action_data);
    }
};

modded class ActionPlugTargetIntoThis
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!target || LFHeli_Gaviota.IsMountedDrive(target.GetObject()) || LFHeli_Gaviota.IsMountedDrive(item))
            return false;
        return super.ActionCondition(player, target, item);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        if (!action_data || !action_data.m_Target || LFHeli_Gaviota.IsMountedDrive(action_data.m_Target.GetObject()) || LFHeli_Gaviota.IsMountedDrive(action_data.m_MainItem))
            return;
        super.OnExecuteServer(action_data);
    }
};

modded class PowerGenerator
{
    override bool CanAddFuel(ItemBase container)
    {
        if (LFHeli_Gaviota.IsMountedDrive(this))
            return false;
        return super.CanAddFuel(container);
    }

    override float AddFuel(float available_fuel)
    {
        if (LFHeli_Gaviota.IsMountedDrive(this))
            return 0;
        return super.AddFuel(available_fuel);
    }

    override bool CanReleaseAttachment(EntityAI attachment)
    {
        LFHeli_Gaviota heli = LFHeli_Gaviota.Cast(GetHierarchyParent());
        if (heli && heli.LFHeliEngineOnReplicated())
            return false;
        return super.CanReleaseAttachment(attachment);
    }
};

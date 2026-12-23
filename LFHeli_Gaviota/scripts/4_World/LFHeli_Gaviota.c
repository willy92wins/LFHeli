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

    static bool IsMountedDrive(Object candidate)
    {
        PowerGenerator drive = PowerGenerator.Cast(candidate);
        return drive && LFHeli_Gaviota.Cast(drive.GetHierarchyParent());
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

    override void OnDebugSpawn()
    {
        if (!GetGame().IsServer() || m_State == LFHeliState.CRASHED)
            return;
#ifdef DIAG
        // LFHeliCore also calls this for ordinary spawns after 700 ms.
        // Leave manual assembly and restored inventory alone unless requested.
        string autoEquip;
        if (!GetGame().CommandlineGetParam("lfheliGaviotaAutoEquip", autoEquip) || autoEquip != "1")
            return;
#endif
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

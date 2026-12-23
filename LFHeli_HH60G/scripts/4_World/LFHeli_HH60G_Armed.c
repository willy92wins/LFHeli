// Both Core solve paths call RestoreRawForSolve, then FilterCommandAxes.
// Only the working pedal command is reduced. The raw Move remains intact.
class LFHH_Pedals extends LFHeliInputs
{
    static const float TAIL_REMAINING = 0.35;
    bool m_TailRuined;

    override void FilterCommandAxes(LFHeliTuningData tuning, float dt)
    {
        super.FilterCommandAxes(tuning, dt);
        if (m_TailRuined)
            m_Yaw = m_YawRaw * TAIL_REMAINING;
    }
}

class LFHeli_HH60G_Armed extends LFHeli_Placeholder
{
    protected ref LFHH_Station m_LFHH_Left;
    protected ref LFHH_Station m_LFHH_Right;
    protected ref LFHH_Client m_LFHH_Local;
    protected ref LFHH_Effects m_LFHH_Effects;
    protected int m_LFHH_YawL;
    protected int m_LFHH_PitchL;
    protected int m_LFHH_YawR;
    protected int m_LFHH_PitchR;
    protected float m_LFHH_ShownYawL;
    protected float m_LFHH_ShownPitchL;
    protected float m_LFHH_ShownYawR;
    protected float m_LFHH_ShownPitchR;
    protected float m_LFHH_CheckAt;
    protected bool m_LFHH_TailRuined;
    protected ref LFHH_Pedals m_LFHH_Pedals;
    protected vector m_LFHH_Parked[4];
    protected float m_LFHH_ParkTime;
    protected bool m_LFHH_ParkValid;
    protected int m_LFHH_ParkCorrections;

    void LFHeli_HH60G_Armed()
    {
        RegisterNetSyncVariableInt("m_LFHH_YawL", -360, 360);
        RegisterNetSyncVariableInt("m_LFHH_PitchL", -300, 120);
        RegisterNetSyncVariableInt("m_LFHH_YawR", -360, 360);
        RegisterNetSyncVariableInt("m_LFHH_PitchR", -300, 120);
        RegisterNetSyncVariableBool("m_LFHH_TailRuined");
        m_LFHH_Pedals = new LFHH_Pedals();
        m_Inputs = m_LFHH_Pedals;
    }

    protected void LFHH_SetTailState(bool ruined)
    {
        m_LFHH_Pedals.m_TailRuined = ruined;
        if (m_LFHH_TailRuined == ruined)
            return;
        m_LFHH_TailRuined = ruined;
        SetSynchDirty();
    }

    override void EEHealthLevelChanged(int oldLevel, int newLevel, string zone)
    {
        super.EEHealthLevelChanged(oldLevel, newLevel, zone);
        if (zone == "TailRotor" && GetGame().IsServer() && m_LFHH_Pedals)
            LFHH_SetTailState(newLevel == GameConstants.STATE_RUINED);
    }

    override void AfterStoreLoad()
    {
        super.AfterStoreLoad();
        if (GetGame().IsServer())
            LFHH_SetTailState(GetHealthLevel("TailRotor") == GameConstants.STATE_RUINED);
    }

    override void OnVariablesSynchronized()
    {
        super.OnVariablesSynchronized();
        if (m_LFHH_Pedals)
            m_LFHH_Pedals.m_TailRuined = m_LFHH_TailRuined;
    }

#ifdef DIAG
    // LFHeli_Base schedules OnDebugSpawn even for a loaded vehicle. Keep its saved
    // cargo, fittings and fuel. Test fixtures can still supply each item normally.
    override void OnDebugSpawn()
    {
        if (GetGame().IsServer())
            Print("[LFHH] diag spawn preserved");
    }
#endif

    // The armed airframe has no CarRadiator slot or serviceable coolant circuit.
    // CarScript applies periodic Engine damage if the car radiator stays vital.
    override bool IsVitalRadiator()
    {
        return false;
    }

    override int GetSeatDoorIndex(int posIdx)
    {
        if (posIdx < 0 || posIdx >= 10)
            return 0;
        if (posIdx < 2)
            return posIdx + 1;
        if (posIdx % 2 == 0)
            return 3;
        return 4;
    }

    override bool IsDoorMounted(int idx)
    {
        if (idx < 1 || idx > 4)
            return false;
        return FindAttachmentBySlotName("LFHH_Door_" + idx.ToString()) != null;
    }

    override int GetCarDoorsState(string slotType)
    {
        for (int i = 1; i <= 4; i++)
        {
            if (slotType != "LFHH_Door_" + i.ToString())
                continue;
            if (!IsDoorMounted(i))
                return CarDoorState.DOORS_MISSING;
            if (IsDoorOpen(i))
                return CarDoorState.DOORS_OPEN;
            return CarDoorState.DOORS_CLOSED;
        }
        return super.GetCarDoorsState(slotType);
    }

    override bool CanReleaseAttachment(EntityAI attachment)
    {
        if (!attachment || !super.CanReleaseAttachment(attachment))
            return false;
        if (!CarDoor.Cast(attachment))
            return true;
        if (LFHeliEngineOnReplicated() || IsFlightActiveState() || GetVelocity(this).Length() > 0.15)
            return false;
        if (!m_Snap || m_Snap.ComputeAGL(GetPosition()) > 0.20 || GetGame().GetWaterDepth(GetPosition()) > 0)
            return false;
        for (int i = 1; i <= 4; i++)
        {
            if (attachment == FindAttachmentBySlotName("LFHH_Door_" + i.ToString()))
                return IsDoorOpen(i);
        }
        return false;
    }

    override vector GetTransportCameraOffset()
    {
        return "0 1.5 -1.2";
    }


    override bool CrewCanGetThrough(int posIdx)
    {
        int door = GetSeatDoorIndex(posIdx);
        return door > 0 && (!IsDoorMounted(door) || IsDoorOpen(door));
    }

    // Server-side integration point for server-specific area or friendly-fire rules.
    bool LFHH_Allows(PlayerBase gunner, Object target, vector point)
    {
        return GetGame().IsDedicatedServer() && gunner && target && !IsRuined() && LFHH_Mount.SeatOf(this, gunner) > 0 && gunner.IsAlive() && !gunner.IsUnconscious();
    }

    void LFHH_SetAim(int seat, int yaw, int pitch)
    {
        if (!GetGame().IsDedicatedServer() || !LFHH_Mount.InArc(yaw, pitch))
            return;
        if (seat == 2)
        {
            if (m_LFHH_YawL == yaw && m_LFHH_PitchL == pitch)
                return;
            m_LFHH_YawL = yaw;
            m_LFHH_PitchL = pitch;
            SetAnimationPhase("ph_yaw_l", 0.5 + yaw / 720.0);
            SetAnimationPhase("ph_pitch_l", 0.5 + pitch / 600.0);
        }
        else if (seat == 3)
        {
            if (m_LFHH_YawR == yaw && m_LFHH_PitchR == pitch)
                return;
            m_LFHH_YawR = yaw;
            m_LFHH_PitchR = pitch;
            SetAnimationPhase("ph_yaw_r", 0.5 + yaw / 720.0);
            SetAnimationPhase("ph_pitch_r", 0.5 + pitch / 600.0);
        }
        else
            return;
        SetSynchDirty();
    }

    protected float LFHH_Show(string channel, float seen, int demand, float span, float alpha)
    {
        if (seen == demand)
            return seen;
        float next = seen + (demand - seen) * alpha;
        if (Math.AbsFloat(next - demand) < 0.4)
            next = demand;
        SetAnimationPhase(channel, 0.5 + next / span);
        return next;
    }

    // A parked client can receive the same underground pose on consecutive
    // frames during handover. Hold the last stationary pilot sample for at
    // most 160 ms and three corrections. Never move an owner or the server.
    protected bool LFHH_LocalParked()
    {
        // With both engine flags off, SPOOLING is the spin-down after shutdown.
        if (m_State != LFHeliState.PARKED && m_State != LFHeliState.GROUND_READY && m_State != LFHeliState.SPOOLING)
            return false;
        Human pilot = CrewMember(0);
        return pilot && pilot == GetGame().GetPlayer() && !EngineIsOn() && !LFHeliEngineOnSynced();
    }

    protected void LFHH_RememberParked()
    {
        if (!IsOwner())
            return;
        m_LFHH_ParkValid = false;
        if (!LFHH_LocalParked() || GetVelocity(this).Length() > 0.5)
            return;
        vector pos = GetPosition();
        float above = pos[1] - GetGame().SurfaceY(pos[0], pos[2]);
        if (above < -0.15 || above > 0.40)
            return;
        vector sample[4];
        GetTransform(sample);
        for (int i = 0; i < 4; i++)
            m_LFHH_Parked[i] = sample[i];
        m_LFHH_ParkTime = GetGame().GetTickTime();
        m_LFHH_ParkCorrections = 0;
        m_LFHH_ParkValid = true;
    }

    protected void LFHH_CheckHandover()
    {
        if (IsOwner())
            return;
        float age = GetGame().GetTickTime() - m_LFHH_ParkTime;
        if (age < 0.0 || age > 0.16 || !LFHH_LocalParked())
        {
            m_LFHH_ParkValid = false;
            return;
        }
        vector pos = GetPosition();
        vector prev = m_LFHH_Parked[3];
        if (Math.AbsFloat(pos[0] - prev[0]) >= 1.0 || Math.AbsFloat(pos[2] - prev[2]) >= 1.0)
        {
            m_LFHH_ParkValid = false;
            return;
        }
        if (pos[1] >= prev[1] - 0.50 || pos[1] >= GetGame().SurfaceY(pos[0], pos[2]) - 0.40)
            return;
        m_LFHH_ParkCorrections++;
        if (m_LFHH_ParkCorrections >= 3)
            m_LFHH_ParkValid = false;
        vector restored[4];
        for (int j = 0; j < 4; j++)
            restored[j] = m_LFHH_Parked[j];
        SetTransform(restored);
    }

    override void EOnPostFrame(IEntity other, int extra)
    {
        if (m_LFHH_ParkValid && !GetGame().IsServer())
            LFHH_CheckHandover();
        // No super: the engine runs the handler of LFHeli_Base on its own.
    }

    override void EOnFrame(IEntity other, float timeSlice)
    {
        if (!GetGame().IsServer())
            LFHH_RememberParked();
        // No super here either: with it the rotor turned, and its work was done, twice per frame.
        if (GetGame().IsDedicatedServer())
        {
            if (!m_LFHH_Left && !m_LFHH_Right)
                return;
            float now = GetGame().GetTickTime();
            if (now < m_LFHH_CheckAt)
                return;
            m_LFHH_CheckAt = now + 0.08;
            if (m_LFHH_Left)
                m_LFHH_Left.Check(now);
            if (m_LFHH_Right)
                m_LFHH_Right.Check(now);
            return;
        }
        float blend = Math.Clamp(timeSlice * 18.0, 0.0, 1.0);
        m_LFHH_ShownYawL = LFHH_Show("ph_yaw_l", m_LFHH_ShownYawL, m_LFHH_YawL, 720.0, blend);
        m_LFHH_ShownPitchL = LFHH_Show("ph_pitch_l", m_LFHH_ShownPitchL, m_LFHH_PitchL, 600.0, blend);
        m_LFHH_ShownYawR = LFHH_Show("ph_yaw_r", m_LFHH_ShownYawR, m_LFHH_YawR, 720.0, blend);
        m_LFHH_ShownPitchR = LFHH_Show("ph_pitch_r", m_LFHH_ShownPitchR, m_LFHH_PitchR, 600.0, blend);
    }

    LFHH_Client LFHH_Link(int seat)
    {
        if (!m_LFHH_Local || m_LFHH_Local.m_Seat != seat)
            m_LFHH_Local = new LFHH_Client(this, seat);
        return m_LFHH_Local;
    }

    override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
    {
        if (rpc_type == LFHH_Mount.INPUT)
        {
            if (!GetGame().IsDedicatedServer() || !sender || IsRuined())
                return;
            int seat;
            if (!ctx.Read(seat))
                return;
            PlayerBase gunner = PlayerBase.Cast(sender.GetPlayer());
            if ((seat != 2 && seat != 3) || LFHH_Mount.SeatOf(this, gunner) != seat)
                return;
            if (seat == 2)
            {
                if (!m_LFHH_Left)
                    m_LFHH_Left = new LFHH_Station(this, 2);
                m_LFHH_Left.Receive(sender, gunner, ctx);
            }
            else
            {
                if (!m_LFHH_Right)
                    m_LFHH_Right = new LFHH_Station(this, 3);
                m_LFHH_Right.Receive(sender, gunner, ctx);
            }
            return;
        }
        if (rpc_type == LFHH_Mount.STATUS)
        {
            if (!GetGame().IsDedicatedServer() && m_LFHH_Local)
                m_LFHH_Local.Receive(ctx);
            return;
        }
        if (rpc_type == LFHH_Mount.SHOT)
        {
            if (!GetGame().IsDedicatedServer() && GetGame().GetPlayer())
            {
                if (!m_LFHH_Effects)
                    m_LFHH_Effects = new LFHH_Effects(this);
                m_LFHH_Effects.Show(ctx);
            }
            return;
        }
        super.OnRPC(sender, rpc_type, ctx);
    }

#ifdef SERVER
    protected bool LFHH_ExitOnGround()
    {
        if (m_State != LFHeliState.PARKED && m_State != LFHeliState.GROUND_READY && m_State != LFHeliState.SPOOLING)
            return false;
        if (!m_Snap || !dBodyIsSet(this) || EngineIsOn() || LFHeliEngineOnSynced())
            return false;
        return Math.AbsFloat(LFHeliHudAGL()) <= 0.40 && GetVelocity(this).Length() <= 0.5;
    }

    protected void LFHH_AfterBlend()
    {
        // Recheck the aircraft. Core rechecks all seats and the FLIR session.
        if (GetGame().IsServer() && !m_ExitResyncDisabled && LFHH_ExitOnGround())
            super.ExitRemoteResync();
    }

    override protected void ExitRemoteResync()
    {
        if (!GetGame().IsServer() || m_ExitResyncDisabled)
            return;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHH_AfterBlend);
        if (!LFHH_ExitOnGround())
        {
            super.ExitRemoteResync();
            return;
        }
        for (int seat = 0; seat < CrewSize(); seat++)
        {
            if (CrewMember(seat))
                return;
        }
        if (LFHeliFLIRServerSession.HasSessionForHeli(this))
            return;
        // Rebuilding the hull inside the 0.70 s vehicle-to-foot camera blend
        // pulls the eye to the runway. Keep the one-shot rebuild after it.
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHH_AfterBlend, 740, false);
    }
#endif

    override void EEDelete(EntityAI parent)
    {
#ifdef SERVER
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHH_AfterBlend);
#endif
        if (m_LFHH_Effects)
            m_LFHH_Effects.Clear();
        m_LFHH_Effects = null;
        m_LFHH_Local = null;
        m_LFHH_Left = null;
        m_LFHH_Right = null;
        super.EEDelete(parent);
    }
}

#ifndef SERVER
// The native third-person camera reads velocity even after the transport has
// gone away. Only finish a blend here if this camera last followed our HH-60G.
modded class DayZPlayerCamera3rdPersonVehicle
{
    protected bool m_LFHH_ExteriorValid;
    protected vector m_LFHH_ExteriorPose[4];
    protected float m_LFHH_ExteriorDistance;

    // Start only with an exterior view already following this driver. A late
    // change of camera during dismount must not start a second approach.
    protected bool m_LFHH_ExitReady;
    protected float m_LFHH_ExitBegin = -1;
    protected float m_LFHH_ExitHeight;
    protected float m_LFHH_ExitDistance;
    protected vector m_LFHH_ExitView;

    bool LFHH_PilotExit(float now)
    {
        if (!m_LFHH_ExteriorValid || !m_pPlayer || m_pPlayer != GetGame().GetPlayer()) return false;
        if (m_LFHH_ExitBegin < 0 || m_LFHH_ExteriorDistance > 0.20) return false;
        float age = now - m_LFHH_ExitBegin;
        return age >= 1.30 && age <= 1.95;
    }

    protected float LFHH_Ease(float u)
    {
        float a = Math.Clamp(u, 0.0, 1.0);
        return a * a * (3.0 - 2.0 * a);
    }

    protected float LFHH_Turn(float t, float total, float accel, float brake)
    {
        float u = Math.Clamp(t, 0.0, total);
        float area = total - 0.5 * (accel + brake);
        if (u < accel)
            return 0.5 * u * u / (accel * area);
        float remaining = total - u;
        if (remaining < brake)
            return 1.0 - 0.5 * remaining * remaining / (brake * area);
        return (u - 0.5 * accel) / area;
    }

    protected void LFHH_FinishView(LFHeli_HH60G_Armed craft, HumanCommandVehicle rider, out DayZPlayerCameraResult pOutResult)
    {
        if (!m_pPlayer || m_pPlayer != GetGame().GetPlayer() || !rider || rider.GetTransport() != craft)
            return;
        if (!rider.IsGettingOut() && (m_LFHH_ExitBegin < 0 || craft.CrewMember(0) == m_pPlayer))
        {
            m_LFHH_ExitBegin = -1;
            m_LFHH_ExitReady = craft.CrewMember(0) == m_pPlayer;
            return;
        }
        if (m_LFHH_ExitBegin < 0)
        {
            if (!m_LFHH_ExitReady)
                return;
            m_LFHH_ExitReady = false;
            if (!dBodyIsSet(craft))
                return;
        }
        float now = GetGame().GetTickTime();
        vector ownerPose[4];
        m_pPlayer.GetTransform(ownerPose);
        vector avatarAngles = m_pPlayer.GetOrientation();
        vector hullAngles = craft.GetOrientation();
        float relativeYaw = Math.DiffAngle(avatarAngles[0], hullAngles[0]);
        if (m_LFHH_ExitBegin < 0)
        {
            if (!rider.IsGettingOut() || craft.CrewMember(0) != m_pPlayer) return;
            if (craft.EngineIsOn() || craft.LFHeliEngineOnSynced()) return;
            if (Math.AbsFloat(craft.LFHeliHudAGL()) > 0.40 || GetVelocity(craft).Length() > 0.5) return;
            m_LFHH_ExitView = Math3D.MatrixToAngles(pOutResult.m_CameraTM);
            m_LFHH_ExitView[0] = Math.DiffAngle(m_LFHH_ExitView[0] + relativeYaw, 0.0);
            m_LFHH_ExitDistance = pOutResult.m_fDistance;
            float elevation = (pOutResult.m_CameraTM[2][1] + 0.25) / 0.42;
            m_LFHH_ExitHeight = 1.50 + 2.6 * LFHH_Ease(elevation);
            m_LFHH_ExitBegin = now;
        }
        float elapsed = now - m_LFHH_ExitBegin;
        // Turn clear of the tail before shortening the view. Aim back along the
        // fuselage once the eye is on the outside of the left door.
        float level = LFHH_Ease(elapsed / 0.78);
        float swing = LFHH_Turn(elapsed, 1.04, 0.12, 0.14);
        float settle = LFHH_Turn(elapsed - 0.90, 0.50, 0.14, 0.14);
        float pull = LFHH_Ease((elapsed - 0.44) / 0.94);
        vector angles = m_LFHH_ExitView * (1.0 - level);
        angles[0] = m_LFHH_ExitView[0] + Math.DiffAngle(52.0, m_LFHH_ExitView[0]) * swing - 90.0 * settle - relativeYaw;
        Math3D.YawPitchRollMatrix(angles, pOutResult.m_CameraTM);
        vector pivot = vector.Lerp(Vector(0.0, m_LFHH_ExitHeight, -1.2), "-3.04 2.19 2.18", pull);
        pivot[1] = Math.Lerp(m_LFHH_ExitHeight, 2.19, level);
        vector targetWS = craft.ModelToWorld(pivot);
        pOutResult.m_CameraTM[3] = targetWS.InvMultiply4(ownerPose);
        pOutResult.m_fDistance = Math.Lerp(m_LFHH_ExitDistance, 0.18, pull);
    }

    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        LFHeli_HH60G_Armed aircraft = LFHeli_HH60G_Armed.Cast(m_Transport);
        HumanCommandVehicle seat;
        if (aircraft && m_pPlayer)
            seat = m_pPlayer.GetCommand_Vehicle();

        if (m_LFHH_ExteriorValid && (!m_Transport || (aircraft && (!seat || seat.GetTransport() != aircraft || !dBodyIsSet(aircraft)))))
        {
            for (int j = 0; j < 4; ++j)
                pOutResult.m_CameraTM[j] = m_LFHH_ExteriorPose[j];
            pOutResult.m_fDistance = m_LFHH_ExteriorDistance;
            pOutResult.m_CollisionIgnoreEntity = aircraft;
            pOutResult.m_fUseHeading = 0;
            pOutResult.m_fInsideCamera = 0;
            pOutResult.m_fIgnoreParentRoll = 1;
            pOutResult.m_fIgnoreParentPitch = 1;
            pOutResult.m_fIgnoreParentYaw = 0;
            pOutResult.m_bUpdateWhenBlendOut = false;
            if (m_pPlayer)
                StdFovUpdate(pDt, pOutResult);
            return;
        }

        super.OnUpdate(pDt, pOutResult);
        m_LFHH_ExteriorValid = aircraft != null;
        if (m_LFHH_ExteriorValid)
        {
            // The previous view can leave the pilot looking up by ten degrees.
            // Raise only the exterior pivot as the view approaches that limit.
            // A level HH-60G keeps the eye above the runway at full distance.
            float elevation = Math.Clamp((pOutResult.m_CameraTM[2][1] + 0.25) / 0.42, 0.0, 1.0);
            float lift = 2.6 * elevation * elevation * (3.0 - 2.0 * elevation);
            pOutResult.m_CameraTM[3][1] = pOutResult.m_CameraTM[3][1] + lift;
            LFHH_FinishView(aircraft, seat, pOutResult);
            for (int k = 0; k < 4; ++k)
                m_LFHH_ExteriorPose[k] = pOutResult.m_CameraTM[k];
            m_LFHH_ExteriorDistance = pOutResult.m_fDistance;
        }
    }
};

// Keep the near view only during the blend from the local parked pilot seat.
modded class DayZPlayerCamera3rdPersonErc
{
    // The engine can replace the on-foot camera before the blend finishes.
    protected static DayZPlayer s_LFHH_ExitPilot;
    protected static float s_LFHH_ExitTime = -1;
    protected float m_LFHH_OnFootAt = -1;

    override void OnActivate(DayZPlayerCamera pPrevCamera, DayZPlayerCameraResult pPrevCameraResult)
    {
        super.OnActivate(pPrevCamera, pPrevCameraResult);
        m_LFHH_OnFootAt = -1;
        DayZPlayerCamera3rdPersonVehicle oldView = DayZPlayerCamera3rdPersonVehicle.Cast(pPrevCamera);
        if (!oldView || !m_pPlayer || m_pPlayer != GetGame().GetPlayer()) return;
        float now = GetGame().GetTickTime();
        if (oldView.LFHH_PilotExit(now))
        {
            s_LFHH_ExitPilot = m_pPlayer;
            s_LFHH_ExitTime = now;
            m_LFHH_OnFootAt = now;
        }
    }

    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        super.OnUpdate(pDt, pOutResult);
        if (s_LFHH_ExitTime < 0 || !m_pPlayer || m_pPlayer != s_LFHH_ExitPilot || m_pPlayer != GetGame().GetPlayer())
            return;
        float age = GetGame().GetTickTime() - s_LFHH_ExitTime;
        if (age < 0 || age >= 1.76)
        {
            s_LFHH_ExitPilot = null;
            s_LFHH_ExitTime = -1;
            m_LFHH_OnFootAt = -1;
            return;
        }
        // Only the original vehicle-to-foot blend overlaps the seated command.
        if (m_LFHH_OnFootAt != s_LFHH_ExitTime && m_pPlayer.GetCommand_Vehicle())
            return;
        float nativeDistance = pOutResult.m_fDistance;
        float u = Math.Clamp((age - 1.22) / 0.54, 0.0, 1.0);
        float start = Math.Min(0.18, nativeDistance);
        pOutResult.m_fDistance = Math.Lerp(start, nativeDistance, u * u * (3.0 - 2.0 * u));
        // Keep the native radius-to-distance ratio as the camera moves away.
        if (nativeDistance > 0.18 && pOutResult.m_fPredictCollisionRadius > 0.0)
            pOutResult.m_fPredictCollisionRadius = pOutResult.m_fPredictCollisionRadius * (pOutResult.m_fDistance / nativeDistance);
    }
};

// The normal engine state, FLIR and flight inputs remain authoritative.
modded class LFHeliHUD
{

    protected float m_LFHH_SignalAge;

    // On the ground a single local start can arrive just before the replicated
    // state. Leave the parked display alone until either signal is steady.
    protected bool LFHH_PendingStart(LFHeli_HH60G_Armed aircraft, float dt)
    {
        if (aircraft && m_Visible && m_Seeded && m_CurrentHeli == aircraft && m_LastEngineState == 0 && dt > 0.0)
        {
            if (aircraft.EngineIsOn() && !aircraft.LFHeliEngineOnSynced() && Math.AbsFloat(aircraft.LFHeliHudAGL()) <= 0.40)
            {
                m_LFHH_SignalAge += dt;
                if (m_LFHH_SignalAge < 0.20)
                    return true;
            }
        }
        m_LFHH_SignalAge = 0.0;
        return false;
    }

    override void Tick(LFHeli_Base heli, float dt)
    {
        if (!LFHH_PendingStart(LFHeli_HH60G_Armed.Cast(heli), dt))
            super.Tick(heli, dt);
    }
};
#endif

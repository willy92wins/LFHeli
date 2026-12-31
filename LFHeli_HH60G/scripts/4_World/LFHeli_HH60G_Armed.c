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
    protected int m_LFHH_HeldSeat;      // gun in the hands of the gunner of this client
    protected float m_LFHH_HeldAt;
    protected float m_LFHH_Recoil;
#ifdef DIAG
    protected int m_LFHH_Frames;
    protected int m_LFHH_Strange;
    protected float m_LFHH_LeftAt;
#endif
    protected float m_LFHH_DressAt;
    protected ref array<PlayerBase> m_LFHH_Dressed;

    void LFHeli_HH60G_Armed()
    {
        RegisterNetSyncVariableInt("m_LFHH_YawL", -600, 600);
        RegisterNetSyncVariableInt("m_LFHH_PitchL", -650, 650);
        RegisterNetSyncVariableInt("m_LFHH_YawR", -600, 600);
        RegisterNetSyncVariableInt("m_LFHH_PitchR", -650, 650);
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

    // The boxes of the guns are part of the airframe. An attachment made in the same tick as its parent
    // never reaches the clients, and one saved with the helicopter comes back on its own.
    override void EEInit()
    {
        if (GetGame().IsServer())
            LFHH_WriteFirstProfile();
        super.EEInit();
        if (GetGame().IsServer())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(LFHH_FitBoxes, 1000, false);
    }

    // The core fills a missing $profile:LFHeli\<class>.json with its old kinematic
    // defaults. Write the profile this airframe flies with before the core looks for
    // the file. An existing file is never touched.
    protected void LFHH_WriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.CyclicRateMaxDegS = 28.0;
        data.TauAngularAttackS = 0.45;
        data.TauAngularReleaseS = 0.36;
        data.YawRateMaxDegS = 20.0;
        data.TouchdownAglM = 0.06;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LFHH] flight profile not written: " + err);
    }

    protected void LFHH_FitBoxes()
    {
        if (IsRuined() || !GetInventory())
            return;
        for (int seat = 2; seat <= 3; seat++)
        {
            string slot = LFHH_Feed.SlotOf(seat);
            if (!FindAttachmentBySlotName(slot))
                GetInventory().CreateAttachmentEx(LFHH_Feed.BOX, InventorySlots.GetSlotIdFromString(slot));
        }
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
    // LFHeli_Base calls this after every spawn, loaded vehicles included. Keep the saved cargo,
    // fittings and fuel; a debug menu calls OnDebugSpawn and gets the airframe ready to fly.
    override protected void LFHeliAutoCondition()
    {
    }
#endif

    // The armed airframe has no CarRadiator slot or serviceable coolant circuit.
    // CarScript applies periodic Engine damage if the car radiator stays vital.
    override bool IsVitalRadiator()
    {
        return false;
    }

    // CarScript turns the impulse of a contact into damage with a coefficient sized for a car. This
    // airframe weighs 6020 kg and rests on a solid hull, so the least damage that counts came at
    // 0.43 m/s, slower than a soft landing. Scaled by mass it comes at 2.4 m/s. The crew keeps the
    // coefficient of CarScript, which is already divided by the mass.
    override protected float GetContactDamageCoef()
    {
        return 0.0105;
    }

    // 0 pilot, 1 copilot, 2 and 3 gunners, 4 to 9 the seats that face out, the left ones even, and 10
    // to 12 the rear row from left to right.
    override int GetSeatDoorIndex(int posIdx)
    {
        if (posIdx < 0 || posIdx >= CrewSize())
            return 0;
        if (posIdx < 2)
            return posIdx + 1;
        if (posIdx == 11)
            return 3;
        if (posIdx % 2 == 0 && posIdx != 12)
            return 3;
        return 4;
    }

    bool LFHH_Passable(int door)
    {
        return !IsDoorMounted(door) || IsDoorOpen(door);
    }

    override int GetSeatAnimationType(int posIdx)
    {
        if (posIdx == 12)
            return DayZPlayerConstants.VEHICLESEAT_PASSENGER_R;
        if (posIdx >= 10)
            return DayZPlayerConstants.VEHICLESEAT_PASSENGER_L;
        return super.GetSeatAnimationType(posIdx);
    }

    override string GetDoorConditionPointFromSelection(string selection)
    {
        string key = selection;
        key.ToLower();
        if (key == "seat_cargo7" || key == "seat_cargo8" || key == "seat_cargo9")
            return "lfheli_con_" + key.Substring(5, 6);
        return super.GetDoorConditionPointFromSelection(selection);
    }

    // The cabin is reached along the whole doorway of a side, not from a single point: the seats that
    // face out and the guns from their own side, the rear row from either. Sills in metres, right x
    // and nose z positive. A gunner is also reached from ahead of the gun, where the muzzle leaves room.
    override bool CanReachSeatFromDoors(string pSeatSelection, vector pFromPos, float pDistance = 1.0)
    {
        string key = pSeatSelection;
        key.ToLower();
        if (key == "seat_gunnerl")
            return LFHH_NearSill(pFromPos, -1.6, 0.55, 2.60, pDistance);
        if (key == "seat_gunnerr")
            return LFHH_NearSill(pFromPos, 1.6, 0.55, 2.60, pDistance);
        if (key.IndexOf("seat_cargo") != 0 || key.Length() != 11)
            return super.CanReachSeatFromDoors(pSeatSelection, pFromPos, pDistance);
        int number = key.Substring(10, 1).ToInt();
        bool fromLeft = LFHH_NearSill(pFromPos, -1.55, -0.85, 1.00, pDistance);
        bool fromRight = LFHH_NearSill(pFromPos, 1.55, -0.85, 1.00, pDistance);
        if (number >= 7)
            return (fromLeft && LFHH_Passable(3)) || (fromRight && LFHH_Passable(4));
        if (number % 2 == 0)
            return fromRight;
        return fromLeft;
    }

    protected bool LFHH_NearSill(vector from, float side, float aft, float fore, float range)
    {
        vector inner = WorldToModel(from);
        vector sill = ModelToWorld(Vector(side, inner[1], Math.Clamp(inner[2], aft, fore)));
        sill[1] = 0;
        from[1] = 0;
        return vector.Distance(from, sill) <= range;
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
        if (LFHH_FeedBox.Cast(attachment))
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
        if (door == 0)
            return false;
        if (posIdx >= 10)
            return LFHH_Passable(3) || LFHH_Passable(4);
        return LFHH_Passable(door);
    }

    // Server-side integration point for server-specific area or friendly-fire rules.
    bool LFHH_Allows(PlayerBase gunner, Object target, vector point)
    {
        return GetGame().IsDedicatedServer() && gunner && target && !IsRuined() && LFHH_Mount.SeatOf(this, gunner) > 0 && gunner.IsAlive() && !gunner.IsUnconscious();
    }

    // The angles travel in the synchronised variables and every client moves the guns from them. An
    // animation set here would also reach the client of the gunner, late and over his own.
    void LFHH_SetAim(int seat, int yaw, int pitch)
    {
        if (!GetGame().IsDedicatedServer() || !LFHH_Mount.InArc(seat, yaw, pitch))
            return;
        if (seat == 2)
        {
            if (m_LFHH_YawL == yaw && m_LFHH_PitchL == pitch)
                return;
            m_LFHH_YawL = yaw;
            m_LFHH_PitchL = pitch;
        }
        else if (seat == 3)
        {
            if (m_LFHH_YawR == yaw && m_LFHH_PitchR == pitch)
                return;
            m_LFHH_YawR = yaw;
            m_LFHH_PitchR = pitch;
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

    // The gun of the gunner of this client goes with his mouse. What is set here is drawn on the next
    // frame, so his view takes the angles of LFHH_GunAngles before the call. grip: 0 to 1 while his hands
    // reach the gun. Everyone else sees the angles that the server confirms, smoothed in EOnFrame.
    void LFHH_HoldGun(int seat, float yaw, float pitch, float grip, float dt)
    {
#ifdef DIAG
        string channel = "ph_yaw_l";
        if (seat == 3)
            channel = "ph_yaw_r";
        if (LFHH_IsHeld(seat) && Math.AbsFloat(GetAnimationPhase(channel) - m_LFHH_LeftAt) > 0.0003)
            m_LFHH_Strange++;
#endif
        m_LFHH_HeldSeat = seat;
        m_LFHH_HeldAt = GetGame().GetTickTime();
        m_LFHH_Recoil = m_LFHH_Recoil * Math.Clamp(1.0 - dt * 22.0, 0.0, 1.0);
        if (seat == 2)
        {
            m_LFHH_ShownYawL = Math.Lerp(m_LFHH_ShownYawL, yaw * 10.0, grip);
            m_LFHH_ShownPitchL = Math.Lerp(m_LFHH_ShownPitchL, pitch * 10.0, grip);
            SetAnimationPhaseNow("ph_yaw_l", 0.5 + m_LFHH_ShownYawL / LFHH_Mount.YAW_SPAN);
            SetAnimationPhaseNow("ph_pitch_l", 0.5 + (m_LFHH_ShownPitchL + m_LFHH_Recoil) / LFHH_Mount.PITCH_SPAN);
        }
        else
        {
            m_LFHH_ShownYawR = Math.Lerp(m_LFHH_ShownYawR, yaw * 10.0, grip);
            m_LFHH_ShownPitchR = Math.Lerp(m_LFHH_ShownPitchR, pitch * 10.0, grip);
            SetAnimationPhaseNow("ph_yaw_r", 0.5 + m_LFHH_ShownYawR / LFHH_Mount.YAW_SPAN);
            SetAnimationPhaseNow("ph_pitch_r", 0.5 + (m_LFHH_ShownPitchR + m_LFHH_Recoil) / LFHH_Mount.PITCH_SPAN);
        }
#ifdef DIAG
        m_LFHH_LeftAt = GetAnimationPhase(channel);
#endif
    }

#ifdef DIAG
    // Frames drawn since the last call, and how many times the gun was not where it had been left.
    string LFHH_TakeCounts()
    {
        string counts = " frames=" + m_LFHH_Frames.ToString() + " moved=" + m_LFHH_Strange.ToString();
        m_LFHH_Frames = 0;
        m_LFHH_Strange = 0;
        return counts;
    }
#endif

    // Degrees of a gun: on a client as it is on the screen, on the server as it was last confirmed.
    void LFHH_GunAngles(int seat, out float yaw, out float pitch)
    {
        bool server = GetGame().IsDedicatedServer();
        yaw = m_LFHH_ShownYawL;
        pitch = m_LFHH_ShownPitchL;
        if (seat == 3)
        {
            yaw = m_LFHH_ShownYawR;
            pitch = m_LFHH_ShownPitchR;
        }
        if (server && seat == 2)
        {
            yaw = m_LFHH_YawL;
            pitch = m_LFHH_PitchL;
        }
        else if (server)
        {
            yaw = m_LFHH_YawR;
            pitch = m_LFHH_PitchR;
        }
        yaw = yaw * 0.1;
        pitch = pitch * 0.1;
    }

    bool LFHH_IsHeld(int seat)
    {
        return m_LFHH_HeldSeat == seat && GetGame().GetTickTime() - m_LFHH_HeldAt < 0.25;
    }

    // Tenths of a degree, only while the gunner of this client holds the gun of that seat.
    bool LFHH_HeldAim(int seat, inout int yaw, inout int pitch)
    {
        if (!LFHH_IsHeld(seat))
            return false;
        float turn = m_LFHH_ShownYawL;
        float tilt = m_LFHH_ShownPitchL;
        if (seat == 3)
        {
            turn = m_LFHH_ShownYawR;
            tilt = m_LFHH_ShownPitchR;
        }
        yaw = Math.Clamp(Math.Round(turn), -10.0 * LFHH_Mount.SIDEWAYS, 10.0 * LFHH_Mount.SIDEWAYS);
        pitch = Math.Clamp(Math.Round(tilt), 10.0 * LFHH_Mount.LOWEST, 10.0 * LFHH_Mount.HIGHEST);
        return true;
    }

    // A shot lifts the gun 0.4 degrees in the hands, for less than a tenth of a second.
    void LFHH_Kick()
    {
        m_LFHH_Recoil = 4.0;
    }

    // The clients of everyone else do not run the seat of a player, so the helicopter gives each
    // occupant his pose and takes it back when the seat is left. It takes it back on the same frame:
    // the item comes back to the hands a moment later, and the game only puts the hold of that item
    // on a body that is free of the pose by then.
    protected void LFHH_DressCrew(float now)
    {
        if (!m_LFHH_Dressed)
            m_LFHH_Dressed = new array<PlayerBase>;
        for (int i = m_LFHH_Dressed.Count() - 1; i >= 0; i--)
        {
            PlayerBase gone = m_LFHH_Dressed[i];
            if (gone && CrewMemberIndex(gone) >= 0)
                continue;
            if (gone)
                gone.LFHH_DropRow();
            m_LFHH_Dressed.Remove(i);
        }
        if (now < m_LFHH_DressAt)
            return;
        m_LFHH_DressAt = now + 0.25;
        for (int seat = 0; seat < CrewSize(); seat++)
        {
            PlayerBase person = PlayerBase.Cast(CrewMember(seat));
            if (!person || person == GetGame().GetPlayer())
                continue;
            person.LFHH_TakeRow(this, seat);
            if (m_LFHH_Dressed.Find(person) < 0)
                m_LFHH_Dressed.Insert(person);
        }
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
#ifdef DIAG
        m_LFHH_Frames++;
#endif
        LFHH_DressCrew(GetGame().GetTickTime());
        float blend = Math.Clamp(timeSlice * 18.0, 0.0, 1.0);
        if (!LFHH_IsHeld(2))
        {
            m_LFHH_ShownYawL = LFHH_Show("ph_yaw_l", m_LFHH_ShownYawL, m_LFHH_YawL, LFHH_Mount.YAW_SPAN, blend);
            m_LFHH_ShownPitchL = LFHH_Show("ph_pitch_l", m_LFHH_ShownPitchL, m_LFHH_PitchL, LFHH_Mount.PITCH_SPAN, blend);
        }
        if (!LFHH_IsHeld(3))
        {
            m_LFHH_ShownYawR = LFHH_Show("ph_yaw_r", m_LFHH_ShownYawR, m_LFHH_YawR, LFHH_Mount.YAW_SPAN, blend);
            m_LFHH_ShownPitchR = LFHH_Show("ph_pitch_r", m_LFHH_ShownPitchR, m_LFHH_PitchR, LFHH_Mount.PITCH_SPAN, blend);
        }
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
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(LFHH_FitBoxes);
        if (m_LFHH_Dressed)
        {
            foreach (PlayerBase dressed : m_LFHH_Dressed)
            {
                if (dressed)
                    dressed.LFHH_DropRow();
            }
            m_LFHH_Dressed.Clear();
        }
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

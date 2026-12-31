// Crew of the HH-60G: the poses of the copilot and the gunner, his view along the sight and the way out.
//
// The seats of the cabin play the clips of the civilian sedan, whose passengers face ahead. Here
// most of them face out, and the clips of the game would leave them inside the hull. An animation
// instance, child of player_main.asi, changes only the lines of the way out, on for as long as the
// seat is taken. The one of the gunners also changes the idle and the look, so the hands stay on
// the grips wherever the gun points. The one of the copilot changes the idle alone: a passenger of the
// sedan holds his hands in the air, and here he has the controls of the pilot in front of him.
class LFHH_Crew
{
    static const string GAME = "dz/anims/workspaces/player/player_main/player_main.asi";
    static const string COPILOT = "LFHeli_HH60G/anims/lfhh_copilot.asi";
    static const string GUNNER = "LFHeli_HH60G/anims/lfhh_gunner.asi";
    static const string AHEAD = "LFHeli_HH60G/anims/lfhh_side_ahead.asi";
    static const string SIDE = "LFHeli_HH60G/anims/lfhh_side.asi";
    static const string REAR = "LFHeli_HH60G/anims/lfhh_rear";
    static const float BLEND = 0.5;     // s, from one instance to another
    static const float SETTLE = 0.45;   // s, from the head of the body to the line of the sight
    static const float PLAY = 0.05;     // degrees either side of the gun left to the body behind it

    // The rear row leaves through its own door, or through the other one when that is the open one.
    static string RowOf(LFHeli_HH60G_Armed air, int seat)
    {
        if (seat < 1)
            return "";
        if (seat == 1)
            return COPILOT;
        if (seat < 4)
            return GUNNER;
        if (seat < 6)
            return AHEAD;
        if (seat < 10)
            return SIDE;
        int own = 3;
        int other = 4;
        if (seat == 12)
        {
            own = 4;
            other = 3;
        }
        int door = own;
        if (!air.LFHH_Passable(own) && air.LFHH_Passable(other))
            door = other;
        return RearRow(seat - 9, door);
    }

    // place: 1 left, 2 middle, 3 right.
    static string RearRow(int place, int door)
    {
        string row = REAR + place.ToString();
        if (door == 3)
            return row + "_l.asi";
        return row + "_r.asi";
    }

    // Gun of a gunner who is already seated, or -1.
    static int Behind(PlayerBase person, out LFHeli_HH60G_Armed air)
    {
        air = null;
        if (!person || !person.IsAlive() || person.IsUnconscious())
            return -1;
        HumanCommandVehicle ride = person.GetCommand_Vehicle();
        if (!ride || ride.IsTransitioning())
            return -1;
        air = LFHeli_HH60G_Armed.Cast(ride.GetTransport());
        return LFHH_Mount.SeatOf(air, person);
    }

#ifdef DIAG
    // How far the wrists are from where they belong on the grips, in millimetres.
    static string Hands(PlayerBase person, LFHeli_HH60G_Armed air, int seat)
    {
        float yaw, pitch;
        air.LFHH_GunAngles(seat, yaw, pitch);
        vector left, right;
        if (!LFHH_Mount.Along(air, seat, yaw, pitch, "-0.108 0.022 -0.1815", left))
            return "";
        LFHH_Mount.Along(air, seat, yaw, pitch, "0.105 0.022 -0.1815", right);
        vector leftNow = air.WorldToModel(person.GetBonePositionWS(person.GetBoneIndexByName("LeftHand")));
        vector rightNow = air.WorldToModel(person.GetBonePositionWS(person.GetBoneIndexByName("RightHand")));
        int offLeft = Math.Round(1000.0 * vector.Distance(left, leftNow));
        int offRight = Math.Round(1000.0 * vector.Distance(right, rightNow));
        return " gun=" + yaw.ToString() + "," + pitch.ToString() + " left=" + offLeft.ToString() + " right=" + offRight.ToString();
    }

    // Where the game puts a gunner, in the axes of the helicopter: body, facing, eyes and hands.
    static void Report(PlayerBase person, LFHeli_HH60G_Armed air, int seat)
    {
        vector body[4];
        vector craft[4];
        vector place[4];
        person.GetTransform(body);
        air.GetTransform(craft);
        Math3D.MatrixInvMultiply4(craft, body, place);
        vector head = air.WorldToModel(person.GetBonePositionWS(person.GetBoneIndexByName("Head")));
        vector left = air.WorldToModel(person.GetBonePositionWS(person.GetBoneIndexByName("LeftHand")));
        vector right = air.WorldToModel(person.GetBonePositionWS(person.GetBoneIndexByName("RightHand")));
        Print("[LFHH] seat=" + seat.ToString() + " body=" + place[3].ToString() + " facing=" + place[2].ToString());
        Print("[LFHH] head=" + head.ToString() + " left=" + left.ToString() + " right=" + right.ToString());
    }
#endif
}

// The rear row is further from the doorways than the 2 m that the game allows between the head and
// what is under the cursor, and nobody can stand closer. Whatever else a seat asks for still counts.
class LFHH_SeatReach : CCTBase
{
    static const float REAR = 2.7;
    protected ref CCTBase m_Usual;

    void LFHH_SeatReach(CCTBase usual)
    {
        m_Usual = usual;
    }

    override bool Can(PlayerBase player, ActionTarget target)
    {
        if (!m_Usual || m_Usual.Can(player, target))
            return true;
        if (!player || !target)
            return false;
        LFHeli_HH60G_Armed air = LFHeli_HH60G_Armed.Cast(target.GetObject());
        if (!air || air.CrewPositionIndex(target.GetComponentIndex()) < 10)
            return false;
        vector head = MiscGameplayFunctions.GetPlayerHeadPosition(player);
        return vector.Distance(head, target.GetCursorHitPos()) <= REAR;
    }
}

modded class ActionGetInTransport
{
    override void CreateConditionComponents()
    {
        super.CreateConditionComponents();
        m_ConditionTarget = new LFHH_SeatReach(m_ConditionTarget);
    }
}

// The game only knows the instances that the profile of some item names. No item is called like these.
modded class ModItemRegisterCallbacks
{
    override void RegisterCustom(DayZPlayerType pType)
    {
        super.RegisterCustom(pType);
        LFHH_AddRow(pType, "LFHH_Crew_Copilot", LFHH_Crew.COPILOT);
        LFHH_AddRow(pType, "LFHH_Crew_Gunner", LFHH_Crew.GUNNER);
        LFHH_AddRow(pType, "LFHH_Crew_Ahead", LFHH_Crew.AHEAD);
        LFHH_AddRow(pType, "LFHH_Crew_Side", LFHH_Crew.SIDE);
        for (int place = 1; place <= 3; place++)
        {
            LFHH_AddRow(pType, "LFHH_Crew_RearL" + place.ToString(), LFHH_Crew.RearRow(place, 3));
            LFHH_AddRow(pType, "LFHH_Crew_RearR" + place.ToString(), LFHH_Crew.RearRow(place, 4));
        }
    }

    protected void LFHH_AddRow(DayZPlayerType pType, string label, string row)
    {
        DayzPlayerItemBehaviorCfg hands = new DayzPlayerItemBehaviorCfg;
        hands.SetEmptyHanded();
        pType.AddItemInHandsProfileIK(label, row, hands, "");
    }
}

modded class PlayerBase
{
    protected string m_LFHH_Row;        // instance of the seat taken in an HH-60G
    protected bool m_LFHH_LookHeld;

    // On every tick of the ride: whoever is inside may move to another seat.
    override void CommandHandler(float pDt, int pCurrentCommandID, bool pCurrentCommandFinished)
    {
        super.CommandHandler(pDt, pCurrentCommandID, pCurrentCommandFinished);
        if (pCurrentCommandID == DayZPlayerConstants.COMMANDID_VEHICLE && !pCurrentCommandFinished)
            LFHH_Ride();
    }

    protected void LFHH_Ride()
    {
        HumanCommandVehicle ride = GetCommand_Vehicle();
        if (!ride)
            return;
        LFHeli_HH60G_Armed air = LFHeli_HH60G_Armed.Cast(ride.GetTransport());
        if (!air)
            return;
        int seat = air.CrewMemberIndex(this);
        // A door that moves while somebody is on his way out must not change the way.
        if (!ride.IsGettingOut())
            LFHH_TakeRow(air, seat);
        if ((seat == 2 || seat == 3) && !ride.IsTransitioning())
            LFHH_HoldLook(air, seat);
        else
            LFHH_FreeLook();
    }

    // The helicopter also calls it on the clients of everyone else, who do not run this handler.
    void LFHH_TakeRow(LFHeli_HH60G_Armed air, int seat)
    {
        if (seat < 0)
            return;
        string row = LFHH_Crew.RowOf(air, seat);
        if (row == m_LFHH_Row)
            return;
        if (row == "")
        {
            LFHH_DropRow();
            return;
        }
        m_LFHH_Row = row;
        GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(false);
        SetAnimationInstanceByName(row, LFHH_Crew.BLEND);
        LFHH_FreeHands(true);
    }

    void LFHH_DropRow()
    {
        if (m_LFHH_Row == "")
            return;
        m_LFHH_Row = "";
        LFHH_FreeHands(false);
        GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(true);
        SetAnimationInstanceByName(LFHH_Crew.GAME, LFHH_Crew.BLEND);
    }

    // The graph of Survivor Animations takes the left hand to the rifle in the hands, and the others see
    // it off the grip even with the rifle put away for the ride. It follows a variable that the server
    // sends to them and that the mod writes on every tick. The seat takes away the index it writes with
    // and leaves the variable as with no item. The graph of the game has no such variable.
    protected void LFHH_FreeHands(bool free)
    {
        if (!GetGame().IsServer())
            return;
        int kind = GetAnimInterface().BindVariableInt("ItemInHandsType");
        if (kind == -1)
            return;
        int from = kind;
        int to = -1;
        if (!free)
        {
            from = -1;
            to = kind;
        }
        int index = -2;
        EnScript.GetClassVar(this, "itemInHandsType", 0, index);
        if (index != from)
            return;
        EnScript.SetClassVar(this, "itemInHandsType", 0, to);
        if (free)
            AnimSetInt(kind, 0);
    }

    // The hands go where the gun is. The game turns the body of whoever is seated with a look angle of
    // its own, which counts the mouse apart from the camera and starts from another value, so left
    // alone it takes the hands off the grips. These limits are the only way to reach it. They close
    // on the gun on every tick, because the game also puts its own back when an action starts or ends.
    protected void LFHH_HoldLook(LFHeli_HH60G_Armed air, int seat)
    {
        float yaw, pitch;
        air.LFHH_GunAngles(seat, yaw, pitch);
        m_LFHH_LookHeld = true;
        float across = LFHH_Mount.LookAcross(yaw);
        float up = LFHH_Mount.LookUp(pitch);
        SetLookLimits(up - LFHH_Crew.PLAY, up + LFHH_Crew.PLAY, across - LFHH_Crew.PLAY, across + LFHH_Crew.PLAY);
    }

    protected void LFHH_FreeLook()
    {
        if (!m_LFHH_LookHeld)
            return;
        m_LFHH_LookHeld = false;
        SetLookLimits(-85, 85, -160, 160);
    }

    override void OnCommandVehicleFinish()
    {
        LFHH_FreeLook();
        LFHH_DropRow();
        // From here the game goes on to the instance of the item in the hands.
        super.OnCommandVehicleFinish();
    }

#ifndef SERVER
    // A gunner looks along the gun. The view from outside waits until the seat is left.
    override int CameraHandler(int pCameraMode)
    {
        LFHeli_HH60G_Armed air;
        if (LFHH_Crew.Behind(this, air) >= 0)
            return DayZPlayerCameras.DAYZCAMERA_1ST_VEHICLE;
        return super.CameraHandler(pCameraMode);
    }
#endif
}

#ifndef SERVER
// The eye goes on the line of the sight. The mouse moves the gun, and the view goes with the gun as it
// is drawn, a frame behind the mouse: a view ahead of its gun would leave the sight trailing on every
// turn. The camera of the game hangs from the head of the body, which only gets near that line.
modded class DayZPlayerCamera1stPersonVehicle
{
    protected int m_LFHH_Seat = -1;     // gun that goes with this view
    protected float m_LFHH_Settled;     // 0 to 1 while the head goes behind the gun
    protected vector m_LFHH_Hull[4];    // the helicopter in the axes of the body
#ifdef DIAG
    protected bool m_LFHH_Told;
    protected int m_LFHH_Views;
    protected float m_LFHH_ToldAt;
    protected float m_LFHH_Yaw;
    protected float m_LFHH_Pitch;
    protected float m_LFHH_Peak;        // fastest frame since the last line, in degrees a second
#endif

    override void OnActivate(DayZPlayerCamera pPrevCamera, DayZPlayerCameraResult pPrevCameraResult)
    {
        super.OnActivate(pPrevCamera, pPrevCameraResult);
        m_LFHH_Seat = -1;
        m_LFHH_Settled = 0;
    }

    // The mouse swings the gun, so the view of a gunner has the travel of the gun and stays where it is
    // left. The game would bring it back to the aim of the player on foot on every frame. That aim is
    // often lower than the gun can point, and then the view climbs to its upper end and stays there.
    override float UpdateUDAngleUnlocked(out float pAngle, out float pAngleAdd, float pMin, float pMax, float pDt)
    {
        if (m_LFHH_Seat < 0)
            return super.UpdateUDAngleUnlocked(pAngle, pAngleAdd, pMin, pMax, pDt);
        vector moved = m_pInput.GetAimDelta(pDt);
#ifdef DIAG
        moved = moved + LFHH_Drill.Push(pDt);
#endif
        pAngle = Math.Clamp(pAngle + pAngleAdd + moved[1] * Math.RAD2DEG, LFHH_Mount.LOWEST, LFHH_Mount.HIGHEST);
        pAngleAdd = 0;
        return pAngle;
    }

    override float UpdateLRAngleUnlocked(out float pAngle, out float pAngleAdd, float pMin, float pMax, float pDt)
    {
        if (m_LFHH_Seat < 0)
            return super.UpdateLRAngleUnlocked(pAngle, pAngleAdd, pMin, pMax, pDt);
        vector moved = m_pInput.GetAimDelta(pDt);
#ifdef DIAG
        moved = moved + LFHH_Drill.Push(pDt);
#endif
        pAngle = Math.Clamp(pAngle + pAngleAdd + moved[0] * Math.RAD2DEG, -LFHH_Mount.SIDEWAYS, LFHH_Mount.SIDEWAYS);
        pAngleAdd = 0;
        return pAngle;
    }

    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        LFHeli_HH60G_Armed air;
        PlayerBase person = PlayerBase.Cast(m_pPlayer);
        m_LFHH_Seat = LFHH_Crew.Behind(person, air);
        super.OnUpdate(pDt, pOutResult);
        int seat = m_LFHH_Seat;
        if (seat < 0)
        {
            m_LFHH_Settled = 0;
            return;
        }
        // The body moves in ticks of a thirtieth of a second. The gun moves with the view, on every frame.
        pOutResult.m_bUpdateEveryFrame = true;
        // The body does not move in its seat. Read once: through world coordinates it would shake the
        // sight by a millimetre on every frame.
        if (m_LFHH_Settled < 1.0)
        {
            vector body[4];
            vector craft[4];
            person.GetTransform(body);
            air.GetTransform(craft);
            Math3D.MatrixInvMultiply4(body, craft, m_LFHH_Hull);
            m_LFHH_Settled = Math.Min(1.0, m_LFHH_Settled + pDt / LFHH_Crew.SETTLE);
        }
        vector look = pOutResult.m_CameraTM[2];
        look = look.InvMultiply3(m_LFHH_Hull);
        float yaw, pitch;
        LFHH_Mount.Aim(seat, look, yaw, pitch);
        float grip = m_LFHH_Settled * m_LFHH_Settled * (3.0 - 2.0 * m_LFHH_Settled);
        float drawnYaw, drawnPitch;
        air.LFHH_GunAngles(seat, drawnYaw, drawnPitch);
        drawnYaw = Math.Lerp(yaw, drawnYaw, grip);
        drawnPitch = Math.Lerp(pitch, drawnPitch, grip);
        vector eye;
        if (!LFHH_Mount.Eye(air, seat, drawnYaw, drawnPitch, eye))
            return;
        eye = eye.Multiply4(m_LFHH_Hull);
        vector aside, above, ahead;
        LFHH_Mount.Axes(seat, drawnYaw, drawnPitch, aside, above, ahead);
        if (m_LFHH_Settled < 1.0)
        {
            vector head = person.GetBonePositionMS(m_iBoneIndex) + Vector(0.0, 0.04, 0.04);
            eye = vector.Lerp(head, eye, grip);
        }
#ifdef DIAG
        if (m_LFHH_Settled < 1.0)
            m_LFHH_Told = false;
        else if (!m_LFHH_Told)
        {
            m_LFHH_Told = true;
            LFHH_Crew.Report(person, air, seat);
        }
        m_LFHH_Views++;
        float now = GetGame().GetTickTime();
        if (pDt > 0)
            m_LFHH_Peak = Math.Max(m_LFHH_Peak, Math.Max(Math.AbsFloat(yaw - m_LFHH_Yaw), Math.AbsFloat(pitch - m_LFHH_Pitch)) / pDt);
        m_LFHH_Yaw = yaw;
        m_LFHH_Pitch = pitch;
        if (now > m_LFHH_ToldAt + LFHH_Drill.Pace())
        {
            int peak = Math.Round(m_LFHH_Peak);
            int rounds = 0;
            LFHH_Client link = air.LFHH_Link(seat);
            if (link)
                rounds = link.Rounds();
            string rate = " peak=" + peak.ToString() + " views=" + m_LFHH_Views.ToString() + air.LFHH_TakeCounts() + " rounds=" + rounds.ToString();
            m_LFHH_Peak = 0;
            Print("[LFHH] hold seat=" + seat.ToString() + " view=" + drawnYaw.ToString() + "," + drawnPitch.ToString() + LFHH_Crew.Hands(person, air, seat) + rate);
            m_LFHH_ToldAt = now;
            m_LFHH_Views = 0;
        }
#endif
        pOutResult.m_CameraTM[0] = aside.Multiply3(m_LFHH_Hull);
        pOutResult.m_CameraTM[1] = above.Multiply3(m_LFHH_Hull);
        pOutResult.m_CameraTM[2] = ahead.Multiply3(m_LFHH_Hull);
        pOutResult.m_CameraTM[3] = eye;
        pOutResult.m_iDirectBone = -1;
        pOutResult.m_iDirectBoneMode = 0;
        pOutResult.m_fUseHeading = 0.0;
        air.LFHH_HoldGun(seat, yaw, pitch, grip, pDt);
    }
};
#endif

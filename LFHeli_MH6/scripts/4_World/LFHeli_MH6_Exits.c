// ============================================================================
// LFHeli MH-6 - where the crew stands after getting out.
// The game leaves whoever gets out where the clip of the seat ends, and the ones these
// seats play, those of the civilian sedan, end beside the door: between the launcher and
// the hull from the front seats, on the arm of the launcher from the rear ones. The clips
// in anims are the same with a longer way out: ahead of the launchers from the front seats
// and behind them from the rear ones.
// They come in as the surrender of the game does: an animation instance, child of
// player_main.asi, that changes only those lines, on for as long as the seat is taken.
// There is one for each row, because the copilot and the rear right passenger play the
// same line and end apart.
// ============================================================================
class LFHeliMH6Exits
{
    static const string GAME = "dz/anims/workspaces/player/player_main/player_main.asi";
    static const string FRONT = "LFHeli_MH6/anims/mh6_front.asi";
    static const string REAR = "LFHeli_MH6/anims/mh6_rear.asi";
    static const float BLEND = 0.5;     // s
}

// The game only knows the instances that the profile of some item names. No item is
// called like these.
modded class ModItemRegisterCallbacks
{
    override void RegisterCustom(DayZPlayerType pType)
    {
        super.RegisterCustom(pType);
        DayzPlayerItemBehaviorCfg hands = new DayzPlayerItemBehaviorCfg;
        hands.SetEmptyHanded();
        pType.AddItemInHandsProfileIK("LFHeli_MH6_FrontSeats", LFHeliMH6Exits.FRONT, hands, "");
        pType.AddItemInHandsProfileIK("LFHeli_MH6_RearSeats", LFHeliMH6Exits.REAR, hands, "");
    }
}

modded class PlayerBase
{
    protected string m_MH6Exit;     // instance of the seat taken in an MH-6

    // On every tick of the ride: whoever is inside may move to another seat.
    override void CommandHandler(float pDt, int pCurrentCommandID, bool pCurrentCommandFinished)
    {
        super.CommandHandler(pDt, pCurrentCommandID, pCurrentCommandFinished);
        if (pCurrentCommandID == DayZPlayerConstants.COMMANDID_VEHICLE && !pCurrentCommandFinished)
            MH6TakeExit();
    }

    protected void MH6TakeExit()
    {
        HumanCommandVehicle ride = GetCommand_Vehicle();
        if (!ride)
            return;
        LFHeli_MH6 heli = LFHeli_MH6.Cast(ride.GetTransport());
        if (!heli)
            return;
        int seat = heli.CrewMemberIndex(this);
        if (seat < 0)
            return;
        string row = LFHeliMH6Exits.FRONT;
        if (seat > 1)
            row = LFHeliMH6Exits.REAR;
        if (row == m_MH6Exit)
            return;
        m_MH6Exit = row;
        GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(false);
        SetAnimationInstanceByName(row, LFHeliMH6Exits.BLEND);
    }

    override void OnCommandVehicleFinish()
    {
        if (m_MH6Exit != "")
        {
            m_MH6Exit = "";
            GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(true);
            SetAnimationInstanceByName(LFHeliMH6Exits.GAME, LFHeliMH6Exits.BLEND);
        }
        // From here the game goes on to the instance of the item in the hands.
        super.OnCommandVehicleFinish();
    }
}

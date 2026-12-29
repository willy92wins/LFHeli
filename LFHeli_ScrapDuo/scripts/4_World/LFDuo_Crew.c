// ============================================================================
// LFHeli Scrap Duo - poses of the crew.
// The seats play the lines of the civilian sedan. Three of them do not fit this airframe: the
// passenger would hold his feet inside the mast, and both ways out end inside the kits or the
// wheels. anims\scrapduo_crew.asi is a child of player_main.asi that changes only those lines.
// It is on for as long as the seat is taken, as the surrender of the game does.
// ============================================================================
class LFDuoCrew
{
    static const string GAME = "dz/anims/workspaces/player/player_main/player_main.asi";
    static const string SEATS = "LFHeli_ScrapDuo/anims/scrapduo_crew.asi";
    static const float BLEND = 0.5;     // s
}

// The game only knows the instances that the profile of some item names. No item is called
// like the first one. The kit is carried like the power generator.
modded class ModItemRegisterCallbacks
{
    override void RegisterCustom(DayZPlayerType pType)
    {
        super.RegisterCustom(pType);
        DayzPlayerItemBehaviorCfg hands = new DayzPlayerItemBehaviorCfg;
        hands.SetEmptyHanded();
        pType.AddItemInHandsProfileIK("LFHeli_ScrapDuo_Seats", LFDuoCrew.SEATS, hands, "");
    }

    override void RegisterHeavy(DayZPlayerType pType, DayzPlayerItemBehaviorCfg pBehavior)
    {
        super.RegisterHeavy(pType, pBehavior);
        pType.AddItemInHandsProfileIK("LFScrap_DuoKit", "dz/anims/workspaces/player/player_main/props/player_main_heavy_generator.asi", pBehavior, "dz/anims/anm/player/ik/heavy/generator.anm");
    }
}

modded class PlayerBase
{
    protected bool m_LFDuoSeated;

    override void CommandHandler(float pDt, int pCurrentCommandID, bool pCurrentCommandFinished)
    {
        super.CommandHandler(pDt, pCurrentCommandID, pCurrentCommandFinished);
        if (!m_LFDuoSeated && pCurrentCommandID == DayZPlayerConstants.COMMANDID_VEHICLE && !pCurrentCommandFinished)
            LFDuoTakeSeat();
    }

    protected void LFDuoTakeSeat()
    {
        HumanCommandVehicle ride = GetCommand_Vehicle();
        if (!ride || !LFHeli_ScrapDuo.Cast(ride.GetTransport()))
            return;
        m_LFDuoSeated = true;
        GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(false);
        SetAnimationInstanceByName(LFDuoCrew.SEATS, LFDuoCrew.BLEND);
    }

    override void OnCommandVehicleFinish()
    {
        if (m_LFDuoSeated)
        {
            m_LFDuoSeated = false;
            GetItemAccessor().EnableAutoAnimInstUpdateOnHandsChange(true);
            SetAnimationInstanceByName(LFDuoCrew.GAME, LFDuoCrew.BLEND);
        }
        // From here the game goes on to the instance of the item in the hands.
        super.OnCommandVehicleFinish();
    }
}

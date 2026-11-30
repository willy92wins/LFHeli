// ============================================================================
// OH-1 FLIR F0: hold-interact action for the CoDriver seat.
// Entry is requested only from OnFinishProgressClient so the spectator switch
// cannot run inside the ActionManager tick.
// ============================================================================

class ActionLFHeliEnterFLIRCB : ActionContinuousBaseCB
{
    override void CreateActionComponent()
    {
        m_ActionData.m_ActionComponent = new CAContinuousTime(UATimeSpent.START_ENGINE);
    }
};

class ActionLFHeliEnterFLIR : ActionContinuousBase
{
    void ActionLFHeliEnterFLIR()
    {
        m_CallbackClass = ActionLFHeliEnterFLIRCB;
        // Seat-compatible action mod: the continuous progress is driven by the
        // command callback, and OPENDOORFW (on-foot door gesture) never completes
        // while seated - the action animates but OnFinishProgress never fires.
        // STARTENGINE is the one vanilla seated continuous mod (actionstartengine.c:14)
        // and its key-turn hand gesture reads as operating the console.
        m_CommandUID = DayZPlayerConstants.CMD_ACTIONMOD_STARTENGINE;
        m_StanceMask = DayZPlayerConstants.STANCEMASK_ALL;
        m_LockTargetOnUse = false;
        m_Text = "#STR_LFHELI_ENTER_FLIR";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTNone;
    }

    override typename GetInputType()
    {
        return ContinuousInteractActionInput;
    }

    override bool CanBeUsedInVehicle()
    {
        return true;
    }

    override bool HasTarget()
    {
        return false;
    }

    override bool UseMainItem()
    {
        return false;
    }

    override bool HasProgress()
    {
        return true;
    }

    protected LFHeli_Base GetSeatedHeli(PlayerBase player)
    {
        HumanCommandVehicle vehicleCommand;
        LFHeli_Base heli;

        if (!player)
            return null;

        vehicleCommand = player.GetCommand_Vehicle();
        if (!vehicleCommand)
            return null;

        if (!Class.CastTo(heli, vehicleCommand.GetTransport()))
            return null;

        return heli;
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        // The FLIR server session only exists on a dedicated server, so in a
        // serverless session nobody would answer the enter request and the hold
        // would end in enter_timeout.
        if (!GetGame().IsMultiplayer())
            return false;
        LFHeli_Base heli = GetSeatedHeli(player);
        if (!heli)
            return false;
        // FLIR is a per-airframe capability (lfheliHasFlir); the HH-60G and the
        // placeholder do not offer it.
        if (!heli.LFHeliHasFlir())
            return false;
        if (!player.IsAlive() || player.IsUnconscious())
            return false;
        // LF-008: EngineIsOn() is the NATIVE state, and a client that does not own the Pawn reads it
        // FALSE while the engine runs on the authority (measured: natEng=false syncEng=true), so
        // this condition - which runs on the client to OFFER the action - was never met for the
        // occupant of seat 1: the FLIR could not be opened by hand. The replicated truth is in
        // m_EngineOnSync (LFHeli_Base.c:395).
        if (!heli.IsAlive() || heli.IsRuined() || !heli.LFHeliEngineOnReplicated())
            return false;
        if (heli.CrewMember(1) != player)
            return false;

#ifdef SERVER
        if (LFHeliFLIRServerSession.HasPlayer(player))
            return false;
#else
        if (LFHeliFLIRClientSession.IsBusy())
            return false;
#endif

        return true;
    }

    override void OnFinishProgressClient(ActionData action_data)
    {
        super.OnFinishProgressClient(action_data);

#ifndef SERVER
        // Adjudication probe (2026-08-03 report: action animates, nothing happens,
        // zero FLIR log lines): confirms whether the ActionManager completes this
        // action at all before RequestEnter gates run. One line per completed hold.
        if (LFHeliHUD.FlightProbesEnabled())
            Print("[LFHELI-FLIR-F0] action finish client");
        LFHeli_Base heli = GetSeatedHeli(action_data.m_Player);
        if (!heli)
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-FLIR-F0] action finish: no seated heli");
            return;
        }

        LFHeliFLIRClientSession.RequestEnter(action_data.m_Player, heli);
#endif
    }
};

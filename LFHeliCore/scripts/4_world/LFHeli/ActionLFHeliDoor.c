// ============================================================================
// Separate idempotent world actions for LFHeli doors.
// ============================================================================

class ActionLFHeliOpenDoor : ActionInteractBase
{
    void ActionLFHeliOpenDoor()
    {
        m_Text = "#STR_LFHELI_OPEN_DOOR";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTCursorNoRuinCheck(UAMaxDistances.DEFAULT);
    }

    override bool HasTarget()
    {
        return true;
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!player || !target)
            return false;
        LFHeli_Base heli;
        if (!Class.CastTo(heli, target.GetObject()))
            return false;
        int idx = heli.GetNearestDoorIndex(player);
        return idx != -1 && heli.IsDoorMounted(idx) && heli.IsPlayerNearToggleableDoor(player) && !heli.IsDoorOpen(idx);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFHeli_Base heli;
        if (!Class.CastTo(heli, action_data.m_Target.GetObject()))
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=open idx=-1");
            return;
        }
        int idx = heli.GetNearestDoorIndex(action_data.m_Player);
        if (idx == -1)
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=open idx=-1");
            return;
        }
        heli.ProbeDoorPhaseServer(idx);
        if (heli.IsDoorOpen(idx))
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=open idx=" + idx.ToString());
            return;
        }
        heli.SetDoorOpen(idx, true);
    }
};

class ActionLFHeliCloseDoor : ActionInteractBase
{
    void ActionLFHeliCloseDoor()
    {
        m_Text = "#STR_LFHELI_CLOSE_DOOR";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTCursorNoRuinCheck(UAMaxDistances.DEFAULT);
    }

    override bool HasTarget()
    {
        return true;
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!player || !target)
            return false;
        LFHeli_Base heli;
        if (!Class.CastTo(heli, target.GetObject()))
            return false;
        int idx = heli.GetNearestDoorIndex(player);
        return idx != -1 && heli.IsDoorMounted(idx) && heli.IsPlayerNearToggleableDoor(player) && heli.IsDoorOpen(idx);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFHeli_Base heli;
        if (!Class.CastTo(heli, action_data.m_Target.GetObject()))
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=close idx=-1");
            return;
        }
        int idx = heli.GetNearestDoorIndex(action_data.m_Player);
        if (idx == -1)
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=close idx=-1");
            return;
        }
        heli.ProbeDoorPhaseServer(idx);
        if (!heli.IsDoorOpen(idx))
        {
            if (LFHeliHUD.FlightProbesEnabled())
                Print("[LFHELI-DOORPH] noop side=S action=close idx=" + idx.ToString());
            return;
        }
        heli.SetDoorOpen(idx, false);
    }
};

// ============================================================================
// Door actions offered to a SEATED occupant. A separate class family is needed:
// ActionBase.InitConditionMask only sets ACM_IN_VEHICLE when CanBeUsedInVehicle()
// returns true (actionbase.c:113) and the base returns false (actionbase.c:335),
// so the two world actions above are masked out entirely while the player is in a
// vehicle. Vanilla splits the same way: ActionCloseCarDoors (inside) alongside
// ActionCloseCarDoorsOutside. The target contract mirrors actioncardoors.c:20-27
// - CCTNone plus HasTarget() false, because a seated player has no cursor target
// on the vehicle carrying them.
//
// Door state is the airframe's own m_DoorNOpen, not the vanilla CarDoorState
// machinery, so the condition reads IsDoorOpen rather than GetCarDoorsState.
// ============================================================================

class ActionLFHeliDoorFromSeat : ActionInteractBase
{
    protected bool m_IsOpening = true;

    void ActionLFHeliDoorFromSeat()
    {
        m_CommandUID = DayZPlayerConstants.CMD_ACTIONMOD_OPENDOORFW;
        m_StanceMask = DayZPlayerConstants.STANCEMASK_ALL;
        m_LockTargetOnUse = false;
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTNone;
    }

    override bool CanBeUsedInVehicle()
    {
        return true;
    }

    override bool HasTarget()
    {
        return false;
    }

    // The airframe the player is riding, or null when not seated in one.
    protected LFHeli_Base SeatedHeli(PlayerBase player)
    {
        if (!player)
            return null;
        if (!player.GetCommand_Vehicle())
            return null;
        LFHeli_Base heli;
        if (!Class.CastTo(heli, player.GetCommand_Vehicle().GetTransport()))
            return null;
        return heli;
    }

    // 1..4 for a seat with a managed door, 0 otherwise (LFHeli_Base.c:617-624).
    protected int SeatedDoorIndex(LFHeli_Base heli, PlayerBase player)
    {
        int crewIdx = heli.CrewMemberIndex(player);   // carscript.c, via actioncardoors.c:34
        if (crewIdx < 0 || crewIdx >= heli.CrewSize())
            return 0;
        return heli.GetSeatDoorIndex(crewIdx);
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFHeli_Base heli = SeatedHeli(player);
        if (!heli)
            return false;
        int idx = SeatedDoorIndex(heli, player);
        if (idx <= 0)
            return false;
        return heli.IsDoorMounted(idx) && heli.IsDoorOpen(idx) != m_IsOpening;
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFHeli_Base heli = SeatedHeli(action_data.m_Player);
        if (!heli)
            return;
        int idx = SeatedDoorIndex(heli, action_data.m_Player);
        if (idx <= 0)
            return;
        heli.ProbeDoorPhaseServer(idx);
        if (heli.IsDoorOpen(idx) == m_IsOpening)
            return;
        heli.SetDoorOpen(idx, m_IsOpening);
    }
};

class ActionLFHeliCloseDoorFromSeat : ActionLFHeliDoorFromSeat
{
    void ActionLFHeliCloseDoorFromSeat()
    {
        m_IsOpening = false;
        m_Text = "#STR_LFHELI_CLOSE_DOOR";
    }
};

// Without the opening half a seated player who closes the door is trapped: entry
// and exit are gated on the door being open (LFHeli_Base.c:608-613).
class ActionLFHeliOpenDoorFromSeat : ActionLFHeliDoorFromSeat
{
    void ActionLFHeliOpenDoorFromSeat()
    {
        m_IsOpening = true;
        m_Text = "#STR_LFHELI_OPEN_DOOR";
    }
};

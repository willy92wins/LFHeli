// Doors of the HH-60G from outside: the one that the player looks at.
//
// The framework takes the door whose reference point is nearest to the player. Next to the window of a
// gun that is the cockpit door, while the way to the gun is the slide behind it. The point under the
// cursor travels with the action, so both sides read the same door, and the server checks the reach
// with the position of the player that it has.
class LFHH_Doors
{
    static const float POST = 2.5;      // m ahead of the origin, behind the cockpit doors
    static const float SILL = 1.6;      // m from the centre line
    static const float REACH = 2.0;

    // The helicopter under the cursor, also through one of its doors. Null for any other vehicle.
    static LFHeli_HH60G_Armed Craft(ActionTarget target)
    {
        if (!target)
            return null;
        LFHeli_HH60G_Armed air = LFHeli_HH60G_Armed.Cast(target.GetObject());
        if (!air && CarDoor.Cast(target.GetObject()))
            air = LFHeli_HH60G_Armed.Cast(target.GetParent());
        return air;
    }

    // 1 and 2 for the cockpit, 3 and 4 for the slides, the left one first. 0 when what is under the
    // cursor is not at a doorway, when the door is missing or when the player is too far from it.
    static int Sought(LFHeli_HH60G_Armed air, PlayerBase player, ActionTarget target)
    {
        if (!air || !player || !target)
            return 0;
        vector stand = air.WorldToModel(player.GetPosition());
        int door = 0;
        if (target.GetObject() == air)
        {
            vector spot = air.WorldToModel(target.GetCursorHitPos());
            if (spot[2] < -1.6 || spot[2] > 4.6)
                return 0;
            door = 1;
            if (spot[2] < POST)
                door = 3;
            if (stand[0] > 0)
                door++;
        }
        else
        {
            for (int i = 1; i <= 4; i++)
            {
                if (air.FindAttachmentBySlotName("LFHH_Door_" + i.ToString()) == target.GetObject())
                    door = i;
            }
        }
        if (door == 0 || !air.IsDoorMounted(door))
            return 0;
        float side = -SILL;
        if (door == 2 || door == 4)
            side = SILL;
        // A slide runs aft along the hull when it opens.
        float aft = -2.7;
        float fore = POST;
        if (door <= 2)
        {
            aft = POST;
            fore = 3.7;
        }
        float across = stand[0] - side;
        float along = stand[2] - Math.Clamp(stand[2], aft, fore);
        if (across * across + along * along > REACH * REACH)
            return 0;
        return door;
    }
}

// A leaf under the cursor is an item of its own. For something of its size the server allows a reach that
// can fall short of the cockpit doors, if the position of an attached item is the one of the helicopter.
// Sought has the reach to the doorway.
class LFHH_DoorReach extends CCTCursorNoRuinCheck
{
    void LFHH_DoorReach(float maximal_target_distance = UAMaxDistances.DEFAULT)
    {
        m_MaximalActionDistance = maximal_target_distance;
        m_MaximalActionDistanceSq = maximal_target_distance * maximal_target_distance;
    }

    override bool Can(PlayerBase player, ActionTarget target)
    {
        if (player && player.GetInstanceType() == DayZPlayerInstanceType.INSTANCETYPE_SERVER && LFHH_Doors.Craft(target))
            return true;
        return super.Can(player, target);
    }
}

// The key that takes a seat would also take an open leaf off its hinges. The doors come off from the
// inventory, as before.
class LFHH_Door extends CarDoor
{
    override void SetActions()
    {
        super.SetActions();
        RemoveAction(ActionDetach);
    }
}

class LFHH_Door_1 extends LFHH_Door {};
class LFHH_Door_2 extends LFHH_Door {};
class LFHH_Door_3 extends LFHH_Door {};
class LFHH_Door_4 extends LFHH_Door {};

modded class ActionLFHeliOpenDoor
{
    override void CreateConditionComponents()
    {
        super.CreateConditionComponents();
        m_ConditionTarget = new LFHH_DoorReach(UAMaxDistances.DEFAULT);
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFHeli_HH60G_Armed air = LFHH_Doors.Craft(target);
        if (!air)
            return super.ActionCondition(player, target, item);
        int door = LFHH_Doors.Sought(air, player, target);
        return door > 0 && !air.IsDoorOpen(door);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFHeli_HH60G_Armed air = LFHH_Doors.Craft(action_data.m_Target);
        if (!air)
        {
            super.OnExecuteServer(action_data);
            return;
        }
        int door = LFHH_Doors.Sought(air, action_data.m_Player, action_data.m_Target);
        if (door > 0 && !air.IsDoorOpen(door))
            air.SetDoorOpen(door, true);
    }
}

modded class ActionLFHeliCloseDoor
{
    override void CreateConditionComponents()
    {
        super.CreateConditionComponents();
        m_ConditionTarget = new LFHH_DoorReach(UAMaxDistances.DEFAULT);
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFHeli_HH60G_Armed air = LFHH_Doors.Craft(target);
        if (!air)
            return super.ActionCondition(player, target, item);
        int door = LFHH_Doors.Sought(air, player, target);
        return door > 0 && air.IsDoorOpen(door);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFHeli_HH60G_Armed air = LFHH_Doors.Craft(action_data.m_Target);
        if (!air)
        {
            super.OnExecuteServer(action_data);
            return;
        }
        int door = LFHH_Doors.Sought(air, action_data.m_Player, action_data.m_Target);
        if (door > 0 && air.IsDoorOpen(door))
            air.SetDoorOpen(door, false);
    }
}

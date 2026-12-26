// The HH-60G with six barrels in the place of the rear row of seats. Each barrel stands on a spot of
// its own, which is also the zone to look at, through a sliding door, to put it in or take it out.
class LFHeli_HH60G_Cargo extends LFHeli_HH60G_Armed
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFHH_TakeBarrel);
    }
}

// The action of the M3S for the six zones: truck_01_barrel1 to 4, lfhh_barrel5 and lfhh_barrel6.
class ActionLFHH_TakeBarrel extends ActionDetachFromTarget_SpecificSlotsCategory
{
    void ActionLFHH_TakeBarrel()
    {
        m_slotsToDetach = "_barrel";
    }
}

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFHH_TakeBarrel);
    }
}

// The game opens a barrel when it is attached, and an open one leans its lid against the ground, where
// the next barrel stands. On board it is drawn closed. Its cargo works as in the M3S.
modded class Barrel_ColorBase
{
    override protected void UpdateVisualState()
    {
        super.UpdateVisualState();
        if (LFHeli_HH60G_Cargo.Cast(GetHierarchyParent()))
        {
            SetAnimationPhase("Lid", 0);
            SetAnimationPhase("Lid2", 1);
        }
    }
}

modded class BarrelHoles_ColorBase
{
    override protected void UpdateVisualState()
    {
        super.UpdateVisualState();
        if (LFHeli_HH60G_Cargo.Cast(GetHierarchyParent()))
        {
            SetAnimationPhase(ANIMATION_OPENED, 1);
            SetAnimationPhase(ANIMATION_CLOSED, 0);
        }
    }
}

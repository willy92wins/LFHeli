//! The game pins the action prompt to the centre of the target's model. From most places beside a long
//! vehicle that centre is out of view, and the prompt waits at the edge of the screen, mostly cut off.
//! Vehicles and the parts mounted on them keep it beside the crosshair, as people and animals do.
modded class ActionTargetsCursor
{
    override protected void GetOnScreenPosition(out float x, out float y)
    {
        super.GetOnScreenPosition(x, y);
        if (LFHeliKeepsPromptAtCrosshair())
            m_FixedOnPosition = true;
    }

    //! The game never asks an item for a fixed prompt, so one that wants it is asked here.
    protected bool LFHeliKeepsPromptAtCrosshair()
    {
        if (!m_Target)
            return false;

        EntityAI target = EntityAI.Cast(m_Target.GetObject());
        if (!target)
            return false;

        EntityAI root = target.GetHierarchyRoot();
        if (!root)
            return false;

        if (root.IsTransport())
            return true;

        return root.HasFixedActionTargetCursorPosition();
    }
}

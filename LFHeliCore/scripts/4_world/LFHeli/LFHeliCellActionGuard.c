// ============================================================================
// LFHeliCellActionGuard - scripted cells run with no pilot at the keyboard.
// Stray Use/Action input reaching the DIAG client window still starts the
// vanilla engine actions (exit3-06: ActionStopEngine.OnExecute stopped the engine
// mid-landing through ActionManagerClient). While a cell is active the engine is
// owned by the cell watcher (server) and these two input actions are refused on
// both sides. actionstopengine.c:16, actionstartengine.c:26.
// ============================================================================
#ifdef DIAG
modded class ActionStopEngine
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (LFHeliScriptedPilot.IsActive())
            return false;
        return super.ActionCondition(player, target, item);
    }
}

modded class ActionStartEngine
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (LFHeliScriptedPilot.IsActive())
            return false;
        return super.ActionCondition(player, target, item);
    }
}
#endif

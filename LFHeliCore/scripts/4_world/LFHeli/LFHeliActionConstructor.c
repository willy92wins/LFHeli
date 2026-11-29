// ============================================================================
// LFHeliActionConstructor - global registration for LFHeli world-interact
// actions. World actions offered on a cursor target must be registered in the
// ActionManager's global constructor (actionconstructor.c:27); AddAction on the
// vehicle entity feeds the item/attachment action list, which the manager never
// consults for a vehicle under the cursor (RFFS registers its world actions the
// same way: Core ActionConstructor.RegisterActions).
// ============================================================================

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFHeliEnterFLIR);
        actions.Insert(ActionLFHeliOpenDoor);
        actions.Insert(ActionLFHeliCloseDoor);
        // Seated variants: the world actions above carry ACM_NO_EXEPTION only, so
        // the manager drops them once the player boards (actionbase.c:110-116).
        actions.Insert(ActionLFHeliOpenDoorFromSeat);
        actions.Insert(ActionLFHeliCloseDoorFromSeat);
    }
}

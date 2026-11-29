// ============================================================================
// Crew-transition hooks for LFHeli airframes.
//
// DayZ 1.30 marked CarScript.ForceUpdateLightsStart [Obsolete("1.30: no
// replacement")] (carscript.c:2802-2806), and the get-in/get-out actions stopped
// calling it, so LFHeli_Base lost its only start-of-transition server edge.
// These overrides restore it: OnStartServer runs on the authority, where the
// vehicle command and crew state are valid. No #ifdef so the file compiles on
// both the dedicated server and the client.
// ============================================================================

modded class ActionGetInTransport
{
    override void OnStartServer(ActionData action_data)
    {
        super.OnStartServer(action_data);

        if (!action_data || !action_data.m_Target)
            return;

        LFHeli_Base heli;
        if (!Class.CastTo(heli, action_data.m_Target.GetObject()))
            return;

        heli.LFHeliOnCrewTransitionStart();
    }
}

modded class ActionGetOutTransport
{
    override void OnStartServer(ActionData action_data)
    {
        super.OnStartServer(action_data);

        if (!action_data || !action_data.m_Player)
            return;

        HumanCommandVehicle vehCommand = action_data.m_Player.GetCommand_Vehicle();
        if (!vehCommand)
            return;

        Transport transport = vehCommand.GetTransport();
        if (!transport)
            return;

        LFHeli_Base heli;
        if (!Class.CastTo(heli, transport))
            return;

        heli.LFHeliOnCrewTransitionStart();
    }
}

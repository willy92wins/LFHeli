// Trigger of the door guns. Whoever sits behind a gun has it ready: there is no safety to switch and
// nothing on screen to explain it. The client sends where it aims and what the trigger does. The
// server owns the origin of the shot, the contact and the rounds.
class LFHH_Trigger
{
    protected LFHeli_HH60G_Armed m_Air;
    protected LFHH_Client m_Link;
    protected int m_Seat;
    protected float m_Next;
    protected bool m_NeedUp;
    protected bool m_Down;

    void Take(LFHeli_HH60G_Armed air, int seat)
    {
        m_Air = air;
        m_Seat = seat;
        m_Link = air.LFHH_Link(seat);
        m_Link.Forget();
        m_NeedUp = true;
        m_Down = false;
        m_Next = 0;
    }

    void Leave()
    {
        if (m_Air && m_Link)
        {
            m_Link.Command(LFHH_Mount.SAFE);
            m_Link.Forget();
        }
        m_Link = null;
        m_Air = null;
    }

    protected bool Pressed()
    {
#ifdef DIAG
        if (LFHH_Drill.Fires())
            return true;
#endif
#ifdef DAYZ_MCP_HELD_INPUT
        // A trigger that dayz-mcp holds for a test wins over the key.
        float held;
        if (MCPHeldInput.Get(GetGame().GetPlayer(), "UALFHHTrigger", held))
            return held > 0.5;
#endif
        Input input = GetGame().GetInput();
        return input.LocalValue("UALFHHTrigger") > 0.5 || input.LocalPress("UALFHHTrigger");
    }

    void Update(LFHeli_HH60G_Armed air, int seat, bool busy)
    {
        if (air != m_Air || !m_Link || seat != m_Seat)
        {
            Leave();
            Take(air, seat);
        }
        float now = GetGame().GetTickTime();
        if (m_Link.m_Epoch && now - m_Link.m_LastReply > 1.15)
        {
            m_Link.Command(LFHH_Mount.SAFE);
            m_Link.Forget();
            m_Next = 0;
        }
        int yaw, pitch;
        bool aimed = air.LFHH_HeldAim(seat, yaw, pitch);
        bool want = !busy && Pressed();
        if (!m_Link.m_Epoch || !m_Link.m_Armed)
        {
            m_Down = false;
            m_NeedUp = want;
            if (now < m_Next)
                return;
            if (!m_Link.m_Epoch)
            {
                m_Link.Command(LFHH_Mount.HELLO);
                m_Next = now + 0.75;
                return;
            }
            m_Link.Command(LFHH_Mount.ARM);
            m_Next = now + 0.30;
            return;
        }
        if (!want || !aimed || m_NeedUp || m_Link.m_State >= LFHH_Mount.EMPTY)
        {
            if (m_Down)
                m_Link.Command(LFHH_Mount.RELEASE);
            m_Down = false;
            m_NeedUp = want;
            if (now < m_Next)
                return;
            m_Link.Command(LFHH_Mount.TRACK, yaw, pitch);
            m_Next = now + 0.095;
            return;
        }
        if (m_Down && now < m_Next)
            return;
        int op = LFHH_Mount.HOLD;
        if (!m_Down)
            op = LFHH_Mount.PRESS;
        m_Down = true;
        m_Link.Command(op, yaw, pitch);
        m_Next = now + 0.11;
    }
}

modded class MissionGameplay
{
    protected ref LFHH_Trigger m_LFHH_Trigger;

    // The same button starts the actions of whatever the gunner has in his hands, such as eating.
    protected bool LFHH_ButtonTaken(PlayerBase player)
    {
        ActionManagerClient actions = ActionManagerClient.Cast(player.GetActionManager());
        if (!actions)
            return false;
        if (actions.GetRunningAction() != null || actions.GetPossibleAction(DefaultActionInput) != null)
            return true;
        return actions.GetPossibleAction(ContinuousDefaultActionInput) != null;
    }

    // A menu on screen, or another window in front, puts the gun back to safe.
    protected bool LFHH_Listens()
    {
#ifdef DIAG
        if (LFHH_Drill.Fires() || LFHH_Drill.Sweeps())
            return true;
#endif
        return GetGame().IsAppActive() && GetGame().GetInput().HasGameFocus() && !GetGame().GetUIManager().GetMenu();
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
        LFHeli_HH60G_Armed aircraft;
        int seat = LFHH_Crew.Behind(player, aircraft);
#ifdef DIAG
        bool behind = seat >= 0;
        LFHH_Drill.Frame(player, behind, timeslice);
#endif
        if (seat >= 0 && !aircraft.IsRuined() && LFHH_Listens())
        {
            if (!m_LFHH_Trigger)
                m_LFHH_Trigger = new LFHH_Trigger;
            m_LFHH_Trigger.Update(aircraft, seat, LFHH_ButtonTaken(player));
        }
        else if (m_LFHH_Trigger)
        {
            m_LFHH_Trigger.Leave();
            m_LFHH_Trigger = null;
        }
    }

#ifdef DIAG
    override void OnKeyPress(int key)
    {
        super.OnKeyPress(key);
        LFHH_Drill.Key(key);
    }
#endif

    override void OnMissionFinish()
    {
        if (m_LFHH_Trigger)
        {
            m_LFHH_Trigger.Leave();
            m_LFHH_Trigger = null;
        }
        super.OnMissionFinish();
    }
}

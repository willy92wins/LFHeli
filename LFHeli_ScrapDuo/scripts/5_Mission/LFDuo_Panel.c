// ============================================================================
// LFHeli Scrap Duo - panel of the kits for whoever handles them.
// LFK_Panel opens for seat zero. In the two-seater it stays shut for the pilot while somebody
// handles the kits from behind the mast, and that seat gets its own.
// ============================================================================
modded class LFK_Panel
{
    override void Update(LFHeli_Scrap air)
    {
        LFHeli_ScrapDuo duo = LFHeli_ScrapDuo.Cast(air);
        if (duo && GetGame().GetPlayer() != duo.LFKOperator())
        {
            if (m_UI || m_Air)
                Close();
            return;
        }
        super.Update(air);
    }
}

modded class MissionGameplay
{
    protected ref LFK_Panel m_LFDuoPanel;

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        PlayerBase second = PlayerBase.Cast(GetGame().GetPlayer());
        LFHeli_ScrapDuo duo;
        if (second && second.GetCommand_Vehicle() && second.IsAlive() && !second.IsUnconscious())
            duo = LFHeli_ScrapDuo.Cast(second.GetCommand_Vehicle().GetTransport());
        if (duo && duo.CrewMember(0) && duo.CrewMember(1) == second && !duo.IsRuined() && duo.LFHeliEngineOnReplicated() && GetGame().IsAppActive() && GetGame().GetInput().HasGameFocus() && !GetGame().GetUIManager().GetMenu())
        {
            if (!m_LFDuoPanel)
                m_LFDuoPanel = new LFK_Panel;
            m_LFDuoPanel.Update(duo);
        }
        else if (m_LFDuoPanel)
        {
            m_LFDuoPanel.Close();
            m_LFDuoPanel = null;
        }
    }

    override void OnMissionFinish()
    {
        if (m_LFDuoPanel)
        {
            m_LFDuoPanel.Close();
            m_LFDuoPanel = null;
        }
        super.OnMissionFinish();
    }
}

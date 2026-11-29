modded class CarHud
{
    override void ShowVehicleInfo(PlayerBase player)
    {
        super.ShowVehicleInfo(player);
        if (m_CurrentVehicle && m_CurrentVehicle.IsInherited(LFHeli_Base))
            HidePanel();
    }

    override void ShowPanel()
    {
        if (m_CurrentVehicle && m_CurrentVehicle.IsInherited(LFHeli_Base))
        {
            HidePanel();
            return;
        }

        super.ShowPanel();
    }

    override void RefreshVehicleHud(float timeslice)
    {
        if (m_CurrentVehicle && m_CurrentVehicle.IsInherited(LFHeli_Base))
            return;

        super.RefreshVehicleHud(timeslice);
    }
}

// The gun of the seat in the strip of the item in the hands, bottom left, as any weapon of the game:
// its name, the rounds left and the fire mode. Below the mode, only while it lasts, that it cools down.
modded class ItemActionsWidget
{
    override protected void Update()
    {
        super.Update();
        if (!m_Root || !m_Hud || m_Hud.GetHudVisibility().IsContextFlagActive(IngameHudVisibility.HUD_HIDE_FLAGS))
            return;
        if (g_Game.GetUIManager().GetMenu())
            return;
        LFHeli_HH60G_Armed air;
        int seat = LFHH_Crew.Behind(PlayerBase.Cast(g_Game.GetPlayer()), air);
        if (seat < 0)
            return;
        // Nothing in the hands and no action at hand: the game has not laid the strip out.
        if (!m_Root.IsVisible())
            BuildCursor();
        LFHH_ShowGun(air.LFHH_Link(seat));
        m_Root.Show(true);
    }

    protected void LFHH_ShowGun(LFHH_Client link)
    {
        Widget item = m_Root.FindAnyWidget("ia_item");
        if (!item)
            return;
        TextWidget title = TextWidget.Cast(item.FindAnyWidget("ia_item_desc"));
        TextWidget rounds = TextWidget.Cast(item.FindAnyWidget("ia_item_quantity_text"));
        TextWidget mode = TextWidget.Cast(item.FindAnyWidget("ia_item_subdesc_up"));
        TextWidget state = TextWidget.Cast(item.FindAnyWidget("ia_item_subdesc_down"));
        Widget bar = item.FindAnyWidget("ia_item_quantity_pb");
        Widget mark = item.FindAnyWidget("ia_item_health_mark");
        Widget below = item.FindAnyWidget("ia_item_subdesc");
        if (!title || !rounds || !mode || !state || !bar || !mark || !below)
            return;
        title.SetText("M240");
        rounds.SetText(link.Rounds().ToString());
        rounds.Show(true);
        rounds.GetParent().Show(true);
        bar.Show(false);
        mark.GetParent().Show(false);
        mode.SetText("#str_FullAuto");
        string note = "";
        if (link.m_State == LFHH_Mount.COOL)
            note = "#STR_LFHH_COOL";
        state.SetText(note);
        below.Show(true);
        item.Show(true);
    }
}

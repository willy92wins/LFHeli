// Input and feedback on the owning client only. The server confirms every mode change.
class LFK_Panel
{
    protected LFHeli_Scrap m_Air;
    protected LFK_Control m_Channel;
    protected Widget m_UI;
    protected TextWidget m_Status;
    protected TextWidget m_Info;
    protected TextWidget m_Left;
    protected TextWidget m_Right;
    protected float m_Hello;
    protected float m_KeyAt;
    protected float m_Refresh;
    protected float m_SelectAt;
    protected bool m_NeedUp;
    protected bool m_Down;

    void Open(LFHeli_Scrap air)
    {
        m_Air = air;
        m_Channel = air.LFKController();
        m_UI = GetGame().GetWorkspace().CreateWidgets("LFHeli_Scrap/gui/Equipment.layout");
        if (m_UI)
        {
            m_Status = TextWidget.Cast(m_UI.FindAnyWidget("Status"));
            m_Info = TextWidget.Cast(m_UI.FindAnyWidget("Info"));
            m_Left = TextWidget.Cast(m_UI.FindAnyWidget("Left"));
            m_Right = TextWidget.Cast(m_UI.FindAnyWidget("Right"));
        }
        m_NeedUp = true;
        m_Channel.Invalidate();
        m_Hello = 0;
    }

    void Close()
    {
        if (m_Air && m_Channel)
        {
            m_Channel.Command(5, 0);
            m_Channel.Invalidate();
        }
        if (m_UI)
            m_UI.Unlink();
        m_UI = null;
        m_Air = null;
        m_Channel = null;
        m_Down = false;
        m_NeedUp = true;
    }

    protected void Sight(TextWidget mark, string name, float range)
    {
        if (!m_Air.MemoryPointExists(name) || !m_Air.MemoryPointExists(name + "_dir"))
        {
            mark.Show(false);
            return;
        }
        vector start = m_Air.GetMemoryPointPos(name);
        vector dir = m_Air.GetMemoryPointPos(name + "_dir") - start;
        dir.Normalize();
        vector point = m_Air.ModelToWorld(start + dir * range);
        vector screen = GetGame().GetScreenPosRelative(point);
        if (vector.Dot(point - GetGame().GetCurrentCameraPosition(), GetGame().GetCurrentCameraDirection()) <= 0 || screen[0] < 0.01 || screen[0] > 0.99 || screen[1] < 0.018 || screen[1] > 0.982)
        {
            mark.Show(false);
            return;
        }
        mark.SetPos(screen[0] - 0.01, screen[1] - 0.018);
        mark.Show(true);
    }

    protected string Reason(int code)
    {
        switch (code)
        {
            case 1: return "OK";
            case 2: return "EMPTY";
            case 3: return "BROKEN";
            case 4: return "LIMIT";
            case 5: return "AXIS";
            case 6: return "NOITEM";
            case 7: return "FULL";
            case 8: return "TRANSFER";
            case 9: return "DENY";
            case 10: return "COOL";
        }
        return "READY";
    }

    protected void Draw(float now)
    {
        int mode = m_Channel.m_ClientMode;
        if (mode == 3)
        {
            Sight(m_Left, "lfk_mg_l", 50);
            Sight(m_Right, "lfk_mg_r", 50);
        }
        else
        {
            m_Right.Show(false);
            if (mode == 4)
                Sight(m_Left, "lfk_ft", 6);
            else
                m_Left.Show(false);
        }
        if (now < m_Refresh)
            return;
        m_Refresh = now + 0.08;
        string label = "SAFE";
        string info = "SELECT";
        switch (mode)
        {
            case 1: label = "MAG"; info = "INFO_M"; break;
            case 2: label = "CROP"; info = "INFO_C"; break;
            case 3: label = "MG"; info = "INFO_S"; break;
            case 4: label = "FT"; info = "INFO_F"; break;
        }
        string line = Widget.TranslateString("#STR_LFSCRAP_" + label);
        int charge = m_Channel.m_ClientCharge;
        if (mode > 1)
        {
            line += "    /    " + charge.ToString();
            if (mode != 3)
                line += " ml";
        }
        int result = m_Channel.m_ClientResult;
        float age = now - m_Channel.m_ClientStatusAt;
        if (!m_Channel.m_ClientEpoch)
            info = "LINK";
        else if (!mode && (result == 3 || result == 9) && age < 1.35)
            info = Reason(result);
        else if (mode > 0)
        {
            LFK_Module kit = LFKParts.Part(m_Air, mode);
            if (!kit || kit.IsRuined())
                info = "BROKEN";
            else if (mode > 1 && (charge <= 0 || (mode == 4 && charge < 80)))
                info = "EMPTY";
            else if (result == 10 && ((mode == 4 && age < 3) || (mode == 3 && age < 2.4) || (mode == 1 && age < 1.5)))
                info = "COOL";
            else if (result > 1 && age < 1.35)
                info = Reason(result);
            else if (mode == 1 && result == 1 && age < 1.5 && charge >= 1 && charge <= 3)
                info = "RECOVER" + charge.ToString();
            else if (m_NeedUp)
                info = "RELEASE";
            else if (result == 1 && age < 0.35)
                info = "OK";
        }
        m_Status.SetText(line);
        m_Info.SetText("#STR_LFSCRAP_" + info);
        m_Status.SetColor(0xFFB7FFD3);
        if (mode > 2)
            m_Status.SetColor(0xFFFFCF78);
    }

    protected int NextMode()
    {
        for (int i = m_Channel.m_ClientMode + 1; i <= 4; i++)
        {
            LFK_Module kit = LFKParts.Part(m_Air, i);
            if (kit && !kit.IsRuined())
                return i;
        }
        return 0;
    }

    protected void ReadControls(out bool select, out bool use, out bool tap)
    {
        Input input = GetGame().GetInput();
        select = input.LocalPress("UALFScrapSelect");
        use = input.LocalValue("UALFScrapUse") > 0.5;
        tap = input.LocalPress("UALFScrapUse");
    }

    void Update(LFHeli_Scrap air)
    {
        if (air != m_Air || !air || !m_Channel)
        {
            if (m_UI || m_Air)
                Close();
            if (!air)
                return;
            Open(air);
        }
        if (!m_Status || !m_Info || !m_Left || !m_Right)
            return;
        float now = GetGame().GetTickTime();
        bool select, use, tap;
        ReadControls(select, use, tap);
        if (!m_Channel.m_ClientEpoch)
        {
            m_NeedUp = true;
            m_Down = false;
            if (now >= m_Hello)
            {
                m_Channel.Command(0, 0);
                m_Hello = now + 1;
            }
        }
        else if (select && now >= m_SelectAt)
        {
            if (m_Down)
                m_Channel.Command(4, m_Channel.m_ClientMode);
            m_Down = false;
            m_NeedUp = true;
            m_Channel.Command(1, NextMode());
            m_SelectAt = now + 0.12;
        }
        else if (!use && !tap)
        {
            if (m_Down)
                m_Channel.Command(4, m_Channel.m_ClientMode);
            m_Down = false;
            m_NeedUp = false;
        }
        else if (!m_NeedUp && m_Channel.m_ClientMode > 0 && now >= m_SelectAt)
        {
            if (!m_Down)
            {
                m_Channel.Command(2, m_Channel.m_ClientMode);
                m_Down = true;
                m_KeyAt = now + 0.08;
            }
            else if (now >= m_KeyAt && m_Channel.m_ClientMode != 1)
            {
                m_Channel.Command(3, m_Channel.m_ClientMode);
                m_KeyAt = now + 0.08;
            }
        }
        m_UI.Show(true);
        Draw(now);
    }
}

modded class MissionGameplay
{
    protected ref LFK_Panel m_LFKPanel;

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        PlayerBase pilot = PlayerBase.Cast(GetGame().GetPlayer());
        LFHeli_Scrap air;
        if (pilot && pilot.GetCommand_Vehicle() && pilot.IsAlive() && !pilot.IsUnconscious())
            air = LFHeli_Scrap.Cast(pilot.GetCommand_Vehicle().GetTransport());
        if (air && air.CrewMember(0) == pilot && !air.IsRuined() && air.LFHeliEngineOnReplicated() && GetGame().IsAppActive() && GetGame().GetInput().HasGameFocus() && !GetGame().GetUIManager().GetMenu())
        {
            if (!m_LFKPanel)
                m_LFKPanel = new LFK_Panel;
            m_LFKPanel.Update(air);
        }
        else if (m_LFKPanel)
        {
            m_LFKPanel.Close();
            m_LFKPanel = null;
        }
    }

    override void OnMissionFinish()
    {
        if (m_LFKPanel)
        {
            m_LFKPanel.Close();
            m_LFKPanel = null;
        }
        super.OnMissionFinish();
    }
}

// Show the full boom, paired barrels and fuel bottles in the four mounted slots.
modded class SlotsIcon
{
    override void SetItemPreview()
    {
        super.SetItemPreview();
        if (LFK_Module.Cast(m_Obj) && LFHeli_Scrap.Cast(m_Obj.GetHierarchyParent()))
            m_ItemPreview.SetModelOrientation("-45 90 0");
    }
}

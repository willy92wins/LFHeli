class LFHH_Panel
{
    protected LFHeli_HH60G_Armed m_Air;
    protected LFHH_Client m_Link;
    protected Widget m_UI;
    protected TextWidget m_Header;
    protected TextWidget m_Detail;
    protected TextWidget m_Cross;
    protected float m_Next;
    protected float m_SelectAt;
    protected float m_Refresh;
    protected bool m_NeedUp;
    protected bool m_Down;
    protected int m_Seat;

    void Open(LFHeli_HH60G_Armed air, int seat)
    {
        m_Air = air;
        m_Seat = seat;
        m_Link = air.LFHH_Link(seat);
        m_Link.Forget();
        m_UI = GetGame().GetWorkspace().CreateWidgets("LFHeli_HH60G/gui/Station.layout");
        if (m_UI)
        {
            m_Header = TextWidget.Cast(m_UI.FindAnyWidget("Header"));
            m_Detail = TextWidget.Cast(m_UI.FindAnyWidget("Detail"));
            m_Cross = TextWidget.Cast(m_UI.FindAnyWidget("Cross"));
        }
        m_NeedUp = true;
        m_Down = false;
        m_Next = 0;
        m_SelectAt = 0;
        m_Refresh = 0;
    }

    void Close()
    {
        if (m_Air && m_Link)
        {
            m_Link.Command(LFHH_Mount.SAFE);
            m_Link.Forget();
        }
        if (m_UI)
            m_UI.Unlink();
        m_UI = null;
        m_Link = null;
        m_Air = null;
    }

    // Camera direction is converted to the gun's own side of the cabin. Angles
    // are the only aim input. The server owns the origin, contact and ammo.
    protected bool Look(out int yaw, out int pitch)
    {
        float side = -1;
        if (m_Seat == 3)
            side = 1;
        vector center = m_Air.ModelToWorld(vector.Zero);
        vector view = m_Air.WorldToModel(center + GetGame().GetCurrentCameraDirection() * 10.0);
        if (side * view[0] < 4.0)
            return false;
        view.Normalize();
        yaw = Math.Round(Math.Atan2(-side * view[2], side * view[0]) * Math.RAD2DEG * 10.0);
        pitch = Math.Round(Math.Asin(Math.Clamp(view[1], -1, 1)) * Math.RAD2DEG * 10.0);
        return LFHH_Mount.InArc(yaw, pitch);
    }

    protected void Draw(float now, bool onSide, int yaw, int pitch)
    {
        bool show = false;
        vector tip, axis, pivot;
        if (m_Link.m_Armed && onSide && LFHH_Mount.Solve(m_Air, m_Seat, yaw, pitch, tip, axis, pivot))
        {
            vector point = m_Air.ModelToWorld(tip + axis * 70.0);
            vector screen = GetGame().GetScreenPosRelative(point);
            if (vector.Dot(point - GetGame().GetCurrentCameraPosition(), GetGame().GetCurrentCameraDirection()) > 0 && screen[0] > 0.01 && screen[0] < 0.99 && screen[1] > 0.018 && screen[1] < 0.982)
            {
                m_Cross.SetPos(screen[0] - 0.01, screen[1] - 0.018);
                show = true;
            }
        }
        m_Cross.Show(show);
        if (now < m_Refresh)
            return;
        m_Refresh = now + 0.07;
        string sideName = "#STR_LFHH_LEFT";
        if (m_Seat == 3)
            sideName = "#STR_LFHH_RIGHT";
        string label = "#STR_LFHH_SAFE";
        string info = "#STR_LFHH_SWITCH";
        int color = 0xFFB7FFD3;
        if (!m_Link.m_Epoch)
            info = "#STR_LFHH_LINK";
        else if (m_Link.m_Armed)
        {
            color = 0xFFFFCF78;
            label = "#STR_LFHH_ARMED";
            info = "#STR_LFHH_HOLD";
            int state = m_Link.m_State;
            if (!onSide)
                info = "#STR_LFHH_ARC";
            else if (!m_Link.m_Rounds || state == LFHH_Mount.EMPTY)
                info = "#STR_LFHH_EMPTY";
            else if (state == LFHH_Mount.COOL)
                info = "#STR_LFHH_COOL";
            else if (state == LFHH_Mount.BLOCKED || state == LFHH_Mount.FAULT)
                info = "#STR_LFHH_BLOCK";
            else if (m_NeedUp)
                info = "#STR_LFHH_UP";
            else if (state == LFHH_Mount.FIRED && m_Down)
            {
                color = 0xFFFF8B64;
                info = "#STR_LFHH_BURST";
            }
        }
        string line = Widget.TranslateString(sideName) + "     " + Widget.TranslateString(label);
        m_Header.SetText(line + "     " + m_Link.m_Rounds.ToString());
        m_Header.SetColor(color);
        m_Cross.SetColor(color);
        m_Detail.SetText(info);
    }

    protected void ReadControls(out bool toggle, out bool held, out bool pressed)
    {
        Input input = GetGame().GetInput();
        toggle = input.LocalPress("UALFHHArm");
        held = input.LocalValue("UALFHHFire") > 0.5;
        pressed = input.LocalPress("UALFHHFire");
    }

    void Update(LFHeli_HH60G_Armed air, int seat)
    {
        if (air != m_Air || !m_Link || seat != m_Seat)
        {
            Close();
            Open(air, seat);
        }
        if (!m_Header || !m_Detail || !m_Cross || !m_Link)
            return;
        float now = GetGame().GetTickTime();
        bool toggle, held, pressed;
        int yaw, pitch;
        ReadControls(toggle, held, pressed);
        bool inArc = Look(yaw, pitch);
        if (!inArc)
        {
            yaw = 0;
            pitch = 0;
        }
        if (m_Link.m_Epoch && now - m_Link.m_LastReply > 1.15)
        {
            m_Link.Command(LFHH_Mount.SAFE);
            m_Link.Forget();
            m_Next = 0;
        }
        if (!m_Link.m_Epoch)
        {
            m_Down = false;
            m_NeedUp = true;
            if (now >= m_Next)
            {
                m_Link.Command(LFHH_Mount.HELLO);
                m_Next = now + 0.75;
            }
        }
        else if (toggle && now >= m_SelectAt)
        {
            if (m_Down)
                m_Link.Command(LFHH_Mount.RELEASE);
            m_Down = false;
            m_NeedUp = true;
            m_Link.Command(LFHH_Mount.TOGGLE);
            m_SelectAt = now + 0.24;
            m_Next = now + 0.09;
        }
        else
        {
            bool want = held || pressed;
            bool failed = m_Link.m_State >= LFHH_Mount.EMPTY;
            if (!want || !inArc || !m_Link.m_Armed || failed || now < m_SelectAt || m_NeedUp)
            {
                if (m_Down)
                    m_Link.Command(LFHH_Mount.RELEASE);
                m_Down = false;
                m_NeedUp = want;
                if (now >= m_Next)
                {
                    m_Link.Command(LFHH_Mount.TRACK, yaw, pitch);
                    m_Next = now + 0.38;
                    if (m_Link.m_Armed)
                        m_Next = now + 0.095;
                }
            }
            else if (!m_Down)
            {
                m_Down = true;
                m_Link.Command(LFHH_Mount.PRESS, yaw, pitch);
                m_Next = now + 0.11;
            }
            else if (now >= m_Next)
            {
                m_Link.Command(LFHH_Mount.HOLD, yaw, pitch);
                m_Next = now + 0.11;
            }
        }
        m_UI.Show(true);
        Draw(now, inArc, yaw, pitch);
    }
}

modded class MissionGameplay
{
    protected ref LFHH_Panel m_LFHH_Panel;

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
        LFHeli_HH60G_Armed aircraft;
        if (player && player.GetCommand_Vehicle() && player.IsAlive() && !player.IsUnconscious())
            aircraft = LFHeli_HH60G_Armed.Cast(player.GetCommand_Vehicle().GetTransport());
        int seat = LFHH_Mount.SeatOf(aircraft, player);
        if (seat >= 2 && aircraft && !aircraft.IsRuined() && GetGame().IsAppActive() && GetGame().GetInput().HasGameFocus() && !GetGame().GetUIManager().GetMenu())
        {
            if (!m_LFHH_Panel)
                m_LFHH_Panel = new LFHH_Panel;
            m_LFHH_Panel.Update(aircraft, seat);
        }
        else if (m_LFHH_Panel)
        {
            m_LFHH_Panel.Close();
            m_LFHH_Panel = null;
        }
    }

    override void OnMissionFinish()
    {
        if (m_LFHH_Panel)
        {
            m_LFHH_Panel.Close();
            m_LFHH_Panel = null;
        }
        super.OnMissionFinish();
    }
}

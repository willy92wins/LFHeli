// Equipment has no simulation callback. Each paid pulse needs a fresh, accepted pilot input.
class LFK_Control
{
    static const int REQUEST = 0x4C4B1801;
    static const int REPLY = 0x4C4B1802;
    static const int EFFECT = 0x4C4B1803;
    protected LFHeli_Scrap m_Heli;
    protected PlayerBase m_Operator;
    protected int m_Epoch;
    protected int m_LastSerial;
    protected int m_Mode;
    protected bool m_Held;
    protected bool m_ReleaseRequired;
    protected float m_Next;
    protected float m_LastUse;
    protected float m_NextHello;
    protected float m_NextSelection;
    protected int m_Event;
    protected bool m_Stream;
    protected ref LFK_Work m_Work;
    protected ref ScriptRPC m_Reply = new ScriptRPC;
    protected ref ScriptRPC m_Effect = new ScriptRPC;
    int m_ClientEpoch;
    int m_ClientSerial;
    int m_ClientMode;
    int m_ClientResult;
    int m_ClientCharge;
    float m_ClientStatusAt;

    void LFK_Control(LFHeli_Scrap heli)
    {
        m_Heli = heli;
    }

    protected void StopStream()
    {
        if (!m_Stream || !m_Heli)
            return;
        m_Stream = false;
        m_Effect.Reset();
        m_Event++;
        m_Effect.Write(m_Event);
        m_Effect.Write(0);
        m_Effect.Write(0);
        m_Effect.Write(0.0);
        m_Effect.Send(m_Heli, EFFECT, true, null);
    }

    // A held action cannot survive the loss of the owner or the final release.
    protected void ExpireUse()
    {
        if (!m_Held || !GetGame() || !m_Heli)
            return;
        float now = GetGame().GetTickTime();
        float left = 0.45 - (now - m_LastUse);
        if (left > 0)
        {
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ExpireUse, Math.Ceil(1000 * left), false);
            return;
        }
        m_Held = false;
        m_ReleaseRequired = true;
        m_Mode = 0;
        StopStream();
        if (m_Operator && m_Heli.CrewMember(0) == m_Operator && m_Operator.GetIdentity())
            Reply(m_Operator.GetIdentity(), 9, now);
    }

    void Invalidate()
    {
        if (GetGame())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ExpireUse);
        StopStream();
        m_Operator = null;
        m_Epoch = 0;
        m_Mode = 0;
        m_Held = false;
        m_ReleaseRequired = false;

        m_ClientEpoch = 0;
        m_ClientMode = 0;
        m_ClientResult = 0;
        m_ClientSerial = 0;
    }

    protected void Reply(PlayerIdentity recipient, int result, float now)
    {
        LFK_Module kit = LFKParts.Part(m_Heli, m_Mode);
        int quantity;
        if (kit && m_Mode > 1)
            quantity = Math.Floor(kit.GetQuantity());
        // In magnet mode this field names the recovered class. It has no tank.
        if (m_Mode == 1 && result == 1 && m_Work)
            quantity = m_Work.m_Recovered;
        m_Reply.Reset();
        m_Reply.Write(m_Epoch);
        m_Reply.Write(m_LastSerial);
        m_Reply.Write(m_Mode);
        m_Reply.Write(result);
        m_Reply.Write(quantity);
        m_Reply.Send(m_Heli, REPLY, true, recipient);
    }

    // op 0 requests an operator session, 1 selects, 2 presses, 3 sustains,
    // 4 releases, 5 returns to Safe. No target, amount or sensor comes from the client.
    void ServerInput(PlayerIdentity sender, ParamsReadContext ctx)
    {
        if (!GetGame().IsDedicatedServer() || !sender || !m_Heli)
            return;
        PlayerBase pilot = PlayerBase.Cast(m_Heli.CrewMember(0));
        if (!pilot || !pilot.GetIdentity() || pilot.GetIdentity().GetId() != sender.GetId())
            return;
        if (!pilot.IsAlive() || pilot.IsUnconscious() || m_Heli.IsRuined() || !m_Heli.EngineIsOn())
        {
            Invalidate();
            return;
        }
        int epoch, serial, op, mode;
        if (!ctx.Read(epoch))
            return;
        if (!ctx.Read(serial))
            return;
        if (!ctx.Read(op))
            return;
        if (!ctx.Read(mode))
            return;
        float now = GetGame().GetTickTime();
        if (op == 0)
        {
            if (now < m_NextHello || epoch != 0 || mode != 0 || serial != 1)
                return;
            m_NextHello = now + 0.5;
            Invalidate();
            m_Operator = pilot;
            m_LastSerial = 1;
            m_Epoch = Math.RandomInt(1, 2000000000);
            Reply(sender, 0, now);
            return;
        }
        if (m_Operator != pilot || epoch == 0 || epoch != m_Epoch || serial <= m_LastSerial || serial - m_LastSerial > 64)
            return;
        if (mode < 0 || mode > 4 || op < 1 || op > 5)
            return;
        m_LastSerial = serial;
        if (op == 5 || op == 4)
        {
            StopStream();
            m_Held = false;
            m_ReleaseRequired = false;
            if (op == 5 && m_Mode != 0)
            {
                m_Mode = 0;
                Reply(sender, 0, now);
            }
            return;
        }
        // Shock can cross the vanilla threshold before the unconscious command starts.
        // Keep the session usable if shock recovers before the next modifier tick.
        if (pilot.GetHealth("", "Shock") <= PlayerConstants.UNCONSCIOUS_THRESHOLD)
        {
            if (m_Mode != 0 || op == 1)
            {
                StopStream();
                m_Mode = 0;
                m_Held = false;
                m_ReleaseRequired = false;
                Reply(sender, 9, now);
            }
            return;
        }
        LFK_Module kit = LFKParts.Part(m_Heli, mode);
        if (op == 1)
        {
            if (now < m_NextSelection)
                return;
            StopStream();
            m_NextSelection = now + 0.06;
            if (m_Held)
                m_ReleaseRequired = true;
            m_Held = false;
            if (mode == 0)
                m_ReleaseRequired = false;

            m_Mode = 0;
            if (kit && !kit.IsRuined())
                m_Mode = mode;
            Reply(sender, 0, now);
            return;
        }
        if (mode == 0 || mode != m_Mode || m_ReleaseRequired)
            return;
        if (op == 2)
        {
            if (m_Held)
                return;
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ExpireUse);
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(ExpireUse, 450, false);
        }
        if (op == 3 && (!m_Held || now - m_LastUse > 0.45))
        {
            StopStream();
            m_Held = false;
            m_ReleaseRequired = true;
            m_Mode = 0;
            Reply(sender, 9, now);
            return;
        }
        m_Held = true;
        m_LastUse = now;
        if (now < m_Next)
            return;
        m_Next = now + 0.10;
        if (mode == 2)
            m_Next = now + 0.23;
        if (mode == 4)
            m_Next = now + 0.15;
        if (!m_Work)
            m_Work = new LFK_Work(m_Heli);
        int result = m_Work.Pulse(pilot, mode, now);
        if (result == 1)
        {
            m_Stream = mode == 2 || mode == 4;
            m_Effect.Reset();
            m_Event++;
            m_Effect.Write(m_Event);
            m_Effect.Write(mode);
            m_Effect.Write(m_Work.m_Port);
            m_Effect.Write(m_Work.m_Length);
            // The final discharge and its stop must use the same delivery channel.
            m_Effect.Send(m_Heli, EFFECT, true, null);
            if (kit && (mode == 3 || mode == 4))
            {
                kit.LFKHeat(mode, now);
                if (kit.m_LFKReadyAt > now)
                    result = 10;
            }
        }
        if (result != 1 && result != 10)
            StopStream();
        if (result == 3 || result == 9)
            m_Mode = 0;
        if (result != 1 || mode == 1)
        {
            m_Held = false;
            m_ReleaseRequired = true;
        }
        Reply(sender, result, now);
    }

    void Command(int op, int mode)
    {
        if (GetGame().IsDedicatedServer() || !m_Heli || !GetGame().GetPlayer() || m_Heli.CrewMember(0) != GetGame().GetPlayer())
            return;
        if (!m_ClientEpoch && op != 0)
            return;
        if (op == 5)
            m_ClientMode = 0;
        if (op == 0)
        {
            m_ClientEpoch = 0;
            m_ClientSerial = 0;
        }
        m_ClientSerial++;
        m_Reply.Reset();
        m_Reply.Write(m_ClientEpoch);
        m_Reply.Write(m_ClientSerial);
        m_Reply.Write(op);
        m_Reply.Write(mode);
        m_Reply.Send(m_Heli, REQUEST, true, null);
    }

    void Receive(ParamsReadContext ctx)
    {
        int epoch, serial, mode, code, charge;
        if (GetGame().IsDedicatedServer() || m_Heli.CrewMember(0) != GetGame().GetPlayer())
            return;
        if (!ctx.Read(epoch))
            return;
        if (!ctx.Read(serial))
            return;
        if (!ctx.Read(mode))
            return;
        if (!ctx.Read(code))
            return;
        if (!ctx.Read(charge))
            return;
        if (!epoch || (m_ClientEpoch != 0 && epoch != m_ClientEpoch) || serial > m_ClientSerial)
            return;
        m_ClientEpoch = epoch;
        m_ClientMode = mode;
        m_ClientCharge = charge;
        m_ClientResult = code;
        m_ClientStatusAt = GetGame().GetTickTime();
    }
}

// Chain the original remote-view cleanup without modifying its code.
modded class LFHeli_Scrap
{
    override void EEDelete(EntityAI parent)
    {
        LFKOff();
        super.EEDelete(parent);
    }
}

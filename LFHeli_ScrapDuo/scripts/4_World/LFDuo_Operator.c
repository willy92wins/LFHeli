// ============================================================================
// LFHeli Scrap Duo - the kits in the hands of the second seat.
// LFK_Control and LFK_Work know the operator as the occupant of seat zero. These two are the
// same rules with the operator of the airframe in that place: LFHeli_ScrapDuo.LFKOperator().
// Messages, limits, cadence, charge and heat are the ones of the Scrap.
// ============================================================================
class LFDuo_Work extends LFK_Work
{
    void LFDuo_Work(LFHeli_Scrap heli)
    {
    }

    override int Pulse(PlayerBase pilot, int mode, float now)
    {
        m_Length = 0;
        m_Port = 0;
        m_Count = 0;
        m_Billed = 0;
        m_Recovered = 0;
        m_Affected.Clear();
        LFHeli_ScrapDuo duo = LFHeli_ScrapDuo.Cast(m_Airframe);
        if (!GetGame().IsDedicatedServer() || !duo || !pilot || !pilot.IsAlive() || pilot.IsUnconscious())
            return 9;
        if (duo.LFKOperator() != pilot || !duo.CrewMember(0) || !duo.LFKFlying())
            return 4;
        LFK_Module kit = LFKParts.Part(duo, mode);
        if (!kit || kit.IsRuined() || kit.GetHierarchyParent() != duo)
            return 3;
        if (now < kit.m_LFKReadyAt)
            return 10;
        if (!duo.LFKAllows(pilot, duo, duo.GetPosition(), mode))
            return 9;
        switch (mode)
        {
            case 1: return Recover(kit, pilot, now);
            case 2: return Water(kit, pilot, now);
            case 3: return Side(kit, pilot);
            case 4: return Flame(kit, pilot);
        }
        return 9;
    }
}

class LFDuo_Control extends LFK_Control
{
    void LFDuo_Control(LFHeli_Scrap heli)
    {
    }

    protected PlayerBase Operator()
    {
        LFHeli_ScrapDuo duo = LFHeli_ScrapDuo.Cast(m_Heli);
        if (!duo)
            return null;
        return duo.LFKOperator();
    }

    // The base class removes its own ExpireUse from the queue, not this one.
    override void Invalidate()
    {
        if (GetGame())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(ExpireUse);
        super.Invalidate();
    }

    override protected void ExpireUse()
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
        if (m_Operator && Operator() == m_Operator && m_Operator.GetIdentity())
            Reply(m_Operator.GetIdentity(), 9, now);
    }

    override void ServerInput(PlayerIdentity sender, ParamsReadContext ctx)
    {
        if (!GetGame().IsDedicatedServer() || !sender || !m_Heli)
            return;
        PlayerBase pilot = Operator();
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
            m_Work = new LFDuo_Work(m_Heli);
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

    override void Command(int op, int mode)
    {
        if (GetGame().IsDedicatedServer() || !m_Heli || !GetGame().GetPlayer() || GetGame().GetPlayer() != Operator())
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

    override void Receive(ParamsReadContext ctx)
    {
        int epoch, serial, mode, code, charge;
        if (GetGame().IsDedicatedServer() || !m_Heli || GetGame().GetPlayer() != Operator())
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

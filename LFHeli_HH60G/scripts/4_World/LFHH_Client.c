class LFHH_Client
{
    protected LFHeli_HH60G_Armed m_Air;
    protected int m_Serial;
    protected int m_Confirmed;
    protected ref ScriptRPC m_Command = new ScriptRPC;
    int m_Seat;
    int m_Epoch;
    int m_State;
    int m_Rounds;
    float m_LastReply;
    bool m_Armed;

    void LFHH_Client(LFHeli_HH60G_Armed air, int seat)
    {
        m_Air = air;
        m_Seat = seat;
    }

    void Forget()
    {
        m_Epoch = 0;
        m_Serial = 0;
        m_Confirmed = 0;
        m_LastReply = 0;
        m_Armed = false;
        m_Rounds = 0;
        m_State = 0;
    }

    void Command(int op, int yaw = 0, int pitch = 0)
    {
        if (!m_Air || GetGame().IsDedicatedServer() || !GetGame().GetPlayer() || m_Air.CrewMember(m_Seat) != GetGame().GetPlayer())
            return;
        if (op == LFHH_Mount.HELLO)
            Forget();
        else if (!m_Epoch)
            return;
        m_Serial++;
        m_Command.Reset();
        m_Command.Write(m_Seat);
        m_Command.Write(m_Epoch);
        m_Command.Write(m_Serial);
        m_Command.Write(op);
        m_Command.Write(yaw);
        m_Command.Write(pitch);
        m_Command.Send(m_Air, LFHH_Mount.INPUT, true, null);
    }

    void Receive(ParamsReadContext ctx)
    {
        if (!m_Air || !GetGame().GetPlayer() || m_Air.CrewMember(m_Seat) != GetGame().GetPlayer())
            return;
        int seat, epoch, serial, code, rounds;
        bool armed;
        if (!ctx.Read(seat))
            return;
        if (!ctx.Read(epoch))
            return;
        if (!ctx.Read(serial))
            return;
        if (!ctx.Read(armed))
            return;
        if (!ctx.Read(code))
            return;
        if (!ctx.Read(rounds))
            return;
        if (seat != m_Seat || epoch <= 0 || serial > m_Serial || serial <= m_Confirmed || rounds < 0 || code < LFHH_Mount.READY || code > LFHH_Mount.FAULT)
            return;
        if ((!m_Epoch && (serial != 1 || armed)) || (m_Epoch && epoch != m_Epoch))
            return;
        m_Epoch = epoch;
        m_Confirmed = serial;
        m_LastReply = GetGame().GetTickTime();
        m_State = code;
        m_Rounds = rounds;
        m_Armed = armed;
    }
}

class LFHH_Effects
{
    protected LFHeli_HH60G_Armed m_Air;
    protected ref array<ref EffectSound> m_Reports = new array<ref EffectSound>;
    protected ref array<ParticleSource> m_Flashes = new array<ParticleSource>;

    void LFHH_Effects(LFHeli_HH60G_Armed air)
    {
        m_Air = air;
    }

    void Clear()
    {
        if (GetGame())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(Clear);
        foreach (ParticleSource flash : m_Flashes)
        {
            if (flash)
                flash.StopParticle(StopParticleFlags.IMMEDIATE);
        }
        m_Flashes.Clear();
        m_Reports.Clear();
    }

    void Show(ParamsReadContext ctx)
    {
        int seat, yaw, pitch;
        if (!ctx.Read(seat))
            return;
        if (!ctx.Read(yaw))
            return;
        if (!ctx.Read(pitch))
            return;
        vector tip, axis, pivot;
        if (!LFHH_Mount.Solve(m_Air, seat, yaw, pitch, tip, axis, pivot))
            return;
        ParticleManager pool = ParticleManager.GetInstance();
        if (pool)
        {
            vector angles = axis.VectorToAngles();
            angles[1] = -Math.Acos(Math.Clamp(axis[1], -1, 1)) * Math.RAD2DEG;
            ParticleSource flash = pool.PlayOnObject(ParticleList.GUN_SOLO_MUZZLE_FLASH, m_Air, tip, angles);
            if (flash)
            {
                if (m_Flashes.Count() >= 32)
                    m_Flashes.RemoveOrdered(0);
                m_Flashes.Insert(flash);
            }
        }
        EffectSound report = new EffectSound();
        report.SetSoundSet("LFHH_DoorGun_Set");
        report.SetPosition(m_Air.ModelToWorld(tip));
        report.SetSoundAutodestroy(true);
        if (report.SoundPlay())
        {
            if (m_Reports.Count() >= 32)
                m_Reports.RemoveOrdered(0);
            m_Reports.Insert(report);
        }
        ScriptCallQueue queue = GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM);
        queue.Remove(Clear);
        queue.CallLater(Clear, 1800, false);
    }
}

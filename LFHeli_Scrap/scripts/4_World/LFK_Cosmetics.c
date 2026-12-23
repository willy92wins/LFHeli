// Short, server-confirmed effects. Nothing here changes an object in the world.
class LFK_Cosmetics
{
    protected LFHeli_Scrap m_Heli;
    protected int m_Event;
    protected int m_Active;
    protected float m_Reach;
    protected ref array<ParticleSource> m_Sources = new array<ParticleSource>;
    protected EffectSound m_Loop;
    protected ref array<ref EffectSound> m_Shots = new array<ref EffectSound>;

    void LFK_Cosmetics(LFHeli_Scrap heli)
    {
        m_Heli = heli;
    }

    protected void ClearSources()
    {
        foreach (ParticleSource emitter : m_Sources)
        {
            if (emitter)
                emitter.StopParticle(StopParticleFlags.IMMEDIATE);
        }
        m_Sources.Clear();
    }

    void Stop()
    {
        if (GetGame())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(Stop);
        ClearSources();
        if (m_Loop)
        {
            m_Loop.SoundStop();
            m_Loop = null;
        }
        m_Active = 0;
    }

    protected void Emit(int kind, vector at, float factor, vector angles = "0 0 0", float travel = 1.0)
    {
        ParticleManager pool = ParticleManager.GetInstance();
        if (!pool)
            return;
        ParticleSource fx = pool.PlayOnObject(kind, m_Heli, at, angles);
        if (!fx)
            return;
        fx.ScaleParticleParamFromOriginal(EmitorParam.SIZE, factor);
        if (travel != 1.0)
        {
            fx.ScaleParticleParamFromOriginal(EmitorParam.VELOCITY, travel);
            fx.ScaleParticleParamFromOriginal(EmitorParam.VELOCITY_RND, travel);
        }
        m_Sources.Insert(fx);
    }

    // Emitters point up in particle space. Aim them along the model's two-point axis.
    protected vector NozzleAngles(string name, vector basePoint)
    {
        vector axis = m_Heli.GetMemoryPointPos(name + "_dir") - basePoint;
        // The vertical down vector can report +90 pitch. Project the emitter's local +Y instead.
        axis.Normalize();
        vector angles = axis.VectorToAngles();
        angles[1] = -Math.Acos(Math.Clamp(axis[1], -1.0, 1.0)) * Math.RAD2DEG;
        return angles;
    }

    // After reconnect an effect ID can already belong to a different effect.
    // Own the short, overlapping sounds here. A full volley has at most 12.
    protected void SideShot(vector at)
    {
        EffectSound shot = new EffectSound();
        shot.SetSoundSet("LFK_Sides_SoundSet");
        shot.SetPosition(m_Heli.ModelToWorld(at));
        shot.SetSoundAutodestroy(true);
        if (!shot.SoundPlay())
            return;

        if (m_Shots.Count() >= 12)
            m_Shots.RemoveOrdered(0);
        m_Shots.Insert(shot);
        ScriptCallQueue queue = GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM);
        queue.Remove(ClearShots);
        queue.CallLater(ClearShots, 2500, false);
    }

    // Normally the end event frees each sound. Bound retention if it never arrives.
    protected void ClearShots()
    {
        m_Shots.Clear();
    }

    protected void Audio(string preset, vector localPoint, bool sustain)
    {
        EffectSound sound;
        if (sustain)
        {
            sound = SEffectManager.PlaySoundOnObject(preset, m_Heli, 0, 0.05, true);
            m_Loop = sound;
        }
        else
            sound = SEffectManager.PlaySound(preset, m_Heli.ModelToWorld(localPoint));
        if (sound)
            sound.SetSoundAutodestroy(true);
    }

    void Receive(ParamsReadContext ctx)
    {
        int eventId, mode, port;
        float reach;
        if (!ctx.Read(eventId))
            return;
        if (!ctx.Read(mode))
            return;
        if (!ctx.Read(port))
            return;
        if (!ctx.Read(reach))
            return;
        if (eventId <= m_Event || mode < 0 || mode > 4 || reach < 0 || reach > 112)
            return;
        m_Event = eventId;
        if (!m_Heli || !mode || !m_Heli.LFHeliEngineOnReplicated() || !LFKParts.Part(m_Heli, mode))
        {
            Stop();
            return;
        }
        float dist = vector.DistanceSq(m_Heli.GetPosition(), GetGame().GetCurrentCameraPosition());
        if (dist > 40000)
        {
            Stop();
            return;
        }
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(Stop);
        // A closer obstacle must truncate a running jet on the next confirmed pulse.
        bool clipped = mode == 4 && (reach < m_Reach || reach - m_Reach > 0.08);
        if (mode != m_Active || mode == 1 || mode == 3 || clipped)
        {
            if (clipped && mode == m_Active)
                ClearSources();
            else
                Stop();
            m_Active = mode;
            m_Reach = reach;
            int samples = 7;
            if (dist > 3600)
                samples = 3;
            vector pos, dir;
            int i;
            if (mode == 1)
            {
                pos = m_Heli.GetMemoryPointPos("lfk_mag");
                Emit(ParticleList.LEVER_SPARKS, pos, 0.8);
                Audio("AutoBattery_Spark_SoundSet", pos, false);
            }
            if (mode == 2)
            {
                pos = m_Heli.GetMemoryPointPos("lfk_crop_l");
                dir = m_Heli.GetMemoryPointPos("lfk_crop_r") - pos;
                vector down = NozzleAngles("lfk_crop_l", pos);
                float drop = Math.Min(1.0, reach / 3.8);
                for (i = 0; i < samples; i++)
                    Emit(ParticleList.LFK_SCRAP_MIST, pos + dir * (i / (samples - 1.0)), 1.0, down, drop);
                Audio("pour_Water_Canteen_SoundSet", pos, true);
            }
            if (mode == 3)
            {
                string nozzle = "lfk_mg_l";
                if (port == 1)
                    nozzle = "lfk_mg_r";
                pos = m_Heli.GetMemoryPointPos(nozzle);
                dir = m_Heli.GetMemoryPointPos(nozzle + "_dir") - pos;
                dir.Normalize();
                Emit(ParticleList.GUN_SOLO_MUZZLE_FLASH, pos, 1.1);
                for (i = 1; i < 4 && reach > i * 0.55; i++)
                    Emit(ParticleList.GUN_SOLO_MUZZLE_FLASH, pos + dir * (i * 0.55), 0.15);
                SideShot(pos);
            }
            if (mode == 4)
            {
                pos = m_Heli.GetMemoryPointPos("lfk_ft");
                float span = Math.Min(6.0, reach);
                if (span > 0.05)
                    Emit(ParticleList.LFK_SCRAP_JET, pos, Math.Min(1.0, span / 3.0), NozzleAngles("lfk_ft", pos), span / 6.0);
                if (!m_Loop)
                    Audio("BlowTorch_Loop_SoundSet", pos, true);
            }
        }
        int lifetime = 350;
        if (mode == 3)
            lifetime = 85;
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Stop, lifetime, false);
    }
}

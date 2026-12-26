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
        m_State = 0;
    }

    // Until the server answers, what this client sees in the box of the gun.
    int Rounds()
    {
        if (m_Epoch)
            return m_Rounds;
        Ammunition_Base pile;
        return LFHH_Feed.Available(m_Air, m_Seat, pile);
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

// What a shot shows on every client: the flash on the muzzle, its light, the report and the place
// where the round lands. The server only sends which gun fired and where it pointed.
class LFHH_Effects
{
    static const string ROUND = "Bullet_308Win";
    static const float SPEED = 700.0;       // m/s, of the round where it lands
    static const float SEEN = 600.0;        // m, further than this only the report is worth its cost
    static const float LIT = 150.0;         // m, the same for the light of the flash
    protected LFHeli_HH60G_Armed m_Air;
    protected ref RaycastRVParams m_Line;
    protected ref array<ref RaycastRVResult> m_Struck = new array<ref RaycastRVResult>;
    protected ref SurfaceDetectionParameters m_Ground = new SurfaceDetectionParameters;
    protected ref SurfaceDetectionResult m_Found = new SurfaceDetectionResult;
    protected ref array<ref EffectSound> m_Reports = new array<ref EffectSound>;
    protected ref array<ParticleSource> m_Flashes = new array<ParticleSource>;

    void LFHH_Effects(LFHeli_HH60G_Armed air)
    {
        m_Air = air;
        m_Line = new RaycastRVParams(vector.Zero, vector.Zero, air);
        m_Line.sorted = true;
        m_Line.type = ObjIntersectFire;
        m_Line.flags = CollisionFlags.NEARESTCONTACT;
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
        // The gunner sees his gun ahead of the server. The flash goes on the muzzle that he sees.
        if (m_Air.LFHH_HeldAim(seat, yaw, pitch))
            m_Air.LFHH_Kick();
        vector tip, axis, pivot;
        if (!LFHH_Mount.Solve(m_Air, seat, yaw, pitch, tip, axis, pivot))
            return;
        vector muzzle = m_Air.ModelToWorld(tip);
        vector course = m_Air.ModelToWorld(tip + axis) - muzzle;
        float away = vector.Distance(GetGame().GetCurrentCameraPosition(), muzzle);
        if (away < SEEN)
        {
            Flash(ParticleList.GUN_AK74, tip, axis);
            Flash(ParticleList.GUN_SOLO_MUZZLE_FLASH, tip, axis);
            Land(muzzle, course);
        }
        if (away < LIT)
            ScriptedLightBase.CreateLight(MuzzleFlashLight, muzzle + course * 0.2);
        EffectSound report = new EffectSound();
        report.SetSoundSet("LFHH_DoorGun_Set");
        report.SetPosition(muzzle);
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

    // The flashes of the game run along -X of their own axes. These angles lay that axis on the barrel.
    protected void Flash(int kind, vector tip, vector axis)
    {
        ParticleManager pool = ParticleManager.GetInstance();
        if (!pool)
            return;
        vector angles = axis.VectorToAngles();
        angles[0] = angles[0] + 90.0;
        angles[1] = 0;
        angles[2] = Math.Asin(Math.Clamp(axis[1], -1.0, 1.0)) * Math.RAD2DEG;
        ParticleSource flash = pool.PlayOnObject(kind, m_Air, tip, angles);
        if (!flash)
            return;
        if (m_Flashes.Count() >= 48)
            m_Flashes.RemoveOrdered(0);
        m_Flashes.Insert(flash);
    }

    // The round ends on the first thing along the barrel, as on the server, with the dust, sparks or
    // blood that the game gives to that material.
    protected void Land(vector muzzle, vector course)
    {
        vector stop = muzzle + course * LFHH_Mount.REACH;
        m_Line.begPos = muzzle;
        m_Line.endPos = stop;
        m_Struck.Clear();
        RaycastRVResult first;
        if (DayZPhysics.RaycastRVProxy(m_Line, m_Struck) && m_Struck.Count() > 0)
            first = m_Struck[0];
        if (first)
            stop = first.pos;
        // Water stops no ray. The splash goes where the line crosses it.
        float depth = GetGame().GetWaterDepth(stop);
        if (depth > 0.05 && course[1] < -0.02)
        {
            stop = stop + course * (depth / course[1]);
            Splash(null, -1, "Hit_Water", stop, vector.Up, course, true);
            return;
        }
        if (!first)
            return;
        string mark = "";
        if (first.surface)
            mark = first.surface.GetImpact();
        if (mark == "" && !first.obj)
            mark = GroundMark(stop);
        if (mark.IndexOf("Hit_") != 0)
            mark = "Hit_Concrete";
        Splash(first.obj, first.component, mark, stop, Facing(muzzle, course, first), course, false);
    }

    protected string GroundMark(vector place)
    {
        m_Ground.type = SurfaceDetectionType.Roadway;
        m_Ground.position = place;
        m_Ground.syncMode = UseObjectsMode.NoWait;
        m_Found.surface = null;
        if (GetGame().GetSurface(m_Ground, m_Found) && m_Found.surface)
            return m_Found.surface.GetImpact();
        return "Hit_Dirt";
    }

    // Which way the thing that was hit faces. The ray that finds the material does not tell.
    protected vector Facing(vector muzzle, vector course, RaycastRVResult first)
    {
        if (!first.obj)
            return GetGame().SurfaceGetNormal(first.pos[0], first.pos[2]);
        PhxInteractionLayers solid = PhxInteractionLayers.BUILDING | PhxInteractionLayers.DOOR | PhxInteractionLayers.VEHICLE | PhxInteractionLayers.ROADWAY | PhxInteractionLayers.FENCE | PhxInteractionLayers.ITEM_LARGE;
        Object body;
        vector place, facing;
        float share;
        if (DayZPhysics.RayCastBullet(muzzle, first.pos + course, solid, m_Air, body, place, facing, share) && vector.DistanceSq(place, first.pos) < 0.25)
            return facing;
        return course * -1.0;
    }

    protected void Splash(Object body, int part, string mark, vector place, vector facing, vector course, bool water)
    {
        ImpactMaterials.EvaluateImpactEffect(body, part, mark, place, ImpactTypes.UNKNOWN, facing, vector.Zero, course * SPEED, vector.Zero, false, ROUND, water);
    }
}

// ============================================================================
// Rockets of the MH-6 in the air.
//
// The server flies the one that counts and makes it explode like a hand grenade.
// Every client flies its own picture of it: same start, same formula, so both draw
// the same line without sending a single position.
// ============================================================================
class MH6Rocket
{
    static const float LAUNCH_SPEED = 45.0;   // on leaving the tube, m/s
    static const float THRUST = 320.0;        // while the motor burns, m/s2
    static const float BURN_TIME = 1.1;       // s: by then it is about 245 m away
    static const float FALL = 9.81;           // once the motor is out, m/s2
    static const float LIFE = 6.0;            // s

    protected EntityAI m_Shooter;    // the helicopter
    protected vector m_Start;
    protected vector m_Ahead;
    protected float m_Speed;
    protected float m_Age;
    protected vector m_At;

    void MH6Rocket(EntityAI shooter, vector start, vector ahead, float speed)
    {
        m_Shooter = shooter;
        m_Start = start;
        m_Ahead = ahead;
        m_Speed = speed;
        m_At = start;
    }

    // Tip of the rocket after some seconds. Straight while it burns, so up to some 300 m
    // it goes where the crosshair was; then it falls like anything else.
    vector PlaceAfter(float age)
    {
        float burnt = Math.Min(age, BURN_TIME);
        vector place = m_Start + m_Ahead * (m_Speed * age + THRUST * burnt * (age - burnt * 0.5));
        float falling = age - burnt;
        place[1] = place[1] - 0.5 * FALL * falling * falling;
        return place;
    }

    // Moves on. False when it is over: it met something or its time is up.
    bool Fly(float dt)
    {
        vector contact;
        m_Age = m_Age + dt;
        bool hit = LFHeli_Base.LFHeliTrace(m_At, PlaceAfter(m_Age), m_Shooter, contact);
        m_At = contact;
        if (hit)
        {
            Hit();
            return false;
        }
        return m_Age < LIFE;
    }

    protected void Hit()
    {
    }
}

// Server.
class MH6RocketCharge extends MH6Rocket
{
    static const string AMMO = "M67Grenade_Ammo";

    protected EntityAI m_Pilot;

    void SetPilot(EntityAI pilot)
    {
        m_Pilot = pilot;
    }

    // A little before the contact: right on the surface, the ground or the wall itself
    // would stand between the blast and whoever is next to it.
    override protected void Hit()
    {
        EntityAI source = m_Shooter;
        if (!source)
            source = m_Pilot;
        DamageSystem.ExplosionDamage(source, NULL, AMMO, m_At - m_Ahead * 0.2, DamageType.EXPLOSION);
    }
}

// The motor lights up. Only seen in the dark, like the flash of a grenade.
class MH6RocketFlash extends PointLightBase
{
    void MH6RocketFlash()
    {
        SetVisibleDuringDaylight(false);
        SetRadiusTo(14.0);
        SetBrightnessTo(4.0);
        SetFlareVisible(false);
        SetAmbientColor(1.0, 0.75, 0.4);
        SetDiffuseColor(1.0, 0.75, 0.4);
        SetLifetime(0.2);
        SetDisableShadowsWithinRadius(-1);
    }
}

// Client: body, fire and smoke.
class MH6RocketPicture extends MH6Rocket
{
    static const string BODY = "LFHeli_MH6_Rocket";
    static const float LENGTH = 1.55;         // tip to nozzle, m
    static const float SMOKE_STRETCH = 60.0;  // m of trail each particle source lays
    static const float DRIFT_TIME = 0.15;     // s

    protected vector m_Aside;       // from the true line to the pod this client sees
    protected Object m_Body;
    protected ParticleSource m_Fire;    // of the motor: a single source, it goes with the rocket
    protected ParticleSource m_Smoke;
    protected vector m_SmokeFrom;

    void ~MH6RocketPicture()
    {
        StopFire();
        StopSmoke();
        if (m_Body && GetGame())
            GetGame().ObjectDelete(m_Body);
    }

    // The helicopter of another player is drawn a little late: the rocket leaves the pod
    // this client sees and slides to the true line in a moment.
    void Show(vector seenAt)
    {
        m_Aside = seenAt - m_Start;
        m_Body = GetGame().CreateObjectEx(BODY, seenAt, ECE_LOCAL);
        Draw();
    }

    override bool Fly(float dt)
    {
        bool flies = super.Fly(dt);
        if (flies)
            Draw();
        return flies;
    }

    protected void Draw()
    {
        vector nose = m_At + m_Aside * Math.Pow(Math.EULER, -m_Age / DRIFT_TIME);
        vector pose[4];
        vector ahead = m_Ahead * (m_Speed + THRUST * Math.Min(m_Age, BURN_TIME));
        ahead[1] = ahead[1] - FALL * Math.Max(m_Age - BURN_TIME, 0);
        ahead.Normalize();
        Math3D.DirectionAndUpMatrix(ahead, "0 1 0", pose);
        pose[3] = nose;
        if (m_Body)
            m_Body.SetTransform(pose);
        if (m_Age >= BURN_TIME)
        {
            StopFire();
            StopSmoke();
            return;
        }

        vector nozzle = nose - ahead * LENGTH;
        if (!m_Fire && ParticleManager.GetInstance())
            m_Fire = ParticleManager.GetInstance().PlayInWorld(ParticleList.LFHELI_MH6_ROCKET_FLAME, nozzle);
        if (m_Fire)
            Place(m_Fire, nozzle, ahead * -1.0);

        // Particles stop being drawn when their source is far away. Each source lays a
        // stretch of the smoke and stays there with it, so the near part never vanishes.
        if (m_Smoke && vector.Distance(m_SmokeFrom, nozzle) > SMOKE_STRETCH)
            StopSmoke();
        if (!m_Smoke && ParticleManager.GetInstance())
        {
            m_Smoke = ParticleManager.GetInstance().PlayInWorld(ParticleList.LFHELI_MH6_ROCKET_TRAIL, nozzle);
            m_SmokeFrom = nozzle;
        }
        if (m_Smoke)
            Place(m_Smoke, nozzle, ahead * -1.0);
    }

    // At once. The normal stop fades: the source goes on for a while where it was left, and
    // its flame was seen hanging in the air. The smoke does fade, and it is born clear.
    protected void StopFire()
    {
        if (m_Fire)
            m_Fire.StopParticle(StopParticleFlags.IMMEDIATE);
        m_Fire = null;
    }

    protected void StopSmoke()
    {
        if (m_Smoke)
            m_Smoke.StopParticle();
        m_Smoke = null;
    }

    // Particles leave their source upwards: turn its vertical axis to where they go.
    static void Place(ParticleSource source, vector position, vector towards)
    {
        vector pose[4];
        vector level = towards * "0 1 0";
        if (level.Length() < 0.01)
            level = "1 0 0";
        Math3D.DirectionAndUpMatrix(level.Normalized(), towards, pose);
        pose[3] = position;
        source.SetTransform(pose);
    }

    // Flash, backblast and bang, at the pod.
    static void Launch(vector nose, vector ahead)
    {
        ParticleSource blast;
        if (ParticleManager.GetInstance())
            blast = ParticleManager.GetInstance().PlayInWorld(ParticleList.LFHELI_MH6_ROCKET_LAUNCH, nose - ahead * LENGTH);
        if (blast)
            Place(blast, nose - ahead * LENGTH, ahead * -1.0);
        ScriptedLightBase.CreateLight(MH6RocketFlash, nose);
        EffectSound bang = SEffectManager.PlaySoundEnviroment("LFHeli_MH6_RocketLaunch_SoundSet", nose);
        if (bang)
            bang.SetAutodestroy(true);
    }
}

// Keeps the rockets of this machine flying.
class MH6RocketsInFlight
{
    protected static ref MH6RocketsInFlight s_Instance;
    protected ref array<ref MH6Rocket> m_Rockets = new array<ref MH6Rocket>();

    static void Add(MH6Rocket rocket)
    {
        if (!s_Instance)
        {
            s_Instance = new MH6RocketsInFlight();
            GetGame().GetUpdateQueue(CALL_CATEGORY_GAMEPLAY).Insert(s_Instance.Tick);
        }
        s_Instance.m_Rockets.Insert(rocket);
    }

    void Tick(float timeslice)
    {
        int i;
        for (i = m_Rockets.Count() - 1; i >= 0; i--)
        {
            if (!m_Rockets.Get(i).Fly(timeslice))
                m_Rockets.Remove(i);
        }
    }
}

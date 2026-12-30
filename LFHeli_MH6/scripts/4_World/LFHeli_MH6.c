// ============================================================================
// LFHeli | MH-6 Little Bird
//
// Flight, inputs, HUD and network belong to LFHeliCore. This class only holds
// what is particular to this airframe: the flight profile of a first start, the
// moving controls and screens of the cockpit, the sight of the copilot, the rest
// on the ground, the exit of the pilot and the fourteen rockets.
// ============================================================================
class LFHeli_MH6 extends LFHeli_Placeholder
{
    static const int MH6_ROCKETS = 14;
    static const int MH6_SCREENS = 9;   // index of "screens" in hiddenSelections[]
    static const float MH6_SIGHT_REACH = 0.165;   // from the centre of the ball to its eye, metres
    static const float MH6_SIGHT_UP = 45.0;       // degrees over the horizon: higher it only sees its mount
    static const float MH6_SIGHT_DOWN = 90.0;     // degrees under it: straight down
    static const float MH6_STILL_SPEED = 1.0;     // slower than this on the ground is standing, m/s
    static const float MH6_LEFT_TIME = 0.25;      // the pose of now takes less than this to arrive, s
    static const int MH6_RPC_FIRE = 0x4C48A110;      // pilot to server: rocket, point aimed at
    static const int MH6_RPC_LAUNCHED = 0x4C48A111;  // server to clients: rocket, start, direction, speed
    static const int MH6_RPC_REFUSED = 0x4C48A112;   // server to the pilot: rocket
    static const float MH6_AIM_FAR = 300.0;       // reach of the crosshair, m
    static const float MH6_AIM_NEAR = 60.0;       // the pods are 1.5 m to the sides: closer they would squint
    static const float MH6_AIM_COS = 0.97;        // the pilot may see the hull 14 degrees away from the server
    static const float MH6_FIRE_RATE = 4.5;       // rockets per second, a little over what LFHeliTrigger allows
    static const float MH6_FIRE_BURST = 3.0;      // of them that may arrive together
    static const float MH6_ANSWER_TIME = 1.5;     // s

    protected float m_MH6Pitch;
    protected float m_MH6Roll;
    protected float m_MH6Yaw;
    protected float m_MH6Lever;
    protected bool  m_MH6ScreensOn;
    protected float m_MH6ScreensNext;
    protected string m_MH6ScreensLook;  // their material as the game names it
    protected int   m_MH6Replayed;
    protected vector m_MH6Left[4];
    protected float m_MH6LeftUntil;
    protected int   m_MH6Shot;          // client of the pilot: rockets shot, one bit each
    protected float m_MH6ShotUntil;
    protected float m_MH6FireCredit = MH6_FIRE_BURST;
    protected float m_MH6FireTime;

    override void EEInit()
    {
        if (GetGame().IsServer())
            MH6WriteFirstProfile();
        super.EEInit();
    }

    // The core fills a missing $profile:LFHeli\<class>.json with its old kinematic
    // defaults. The fleet flies with forces, and this light airframe answers its
    // controls quicker than the rest: write that profile before the core looks for
    // the file. An existing file is never touched.
    protected void MH6WriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.TouchdownAglM = 0.06;
        data.CyclicRateMaxDegS = 44.0;
        data.TauAngularAttackS = 0.42;
        data.TauAngularReleaseS = 0.34;
        data.YawRateMaxDegS = 32.0;
        data.StabSoftDeg = 27.0;
        data.StabHardDeg = 43.5;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LFHELI-MH6] flight profile not written: " + err);
    }

    // No radiator slot: a vital radiator would damage the engine periodically.
    override bool IsVitalRadiator()
    {
        return false;
    }

    // Flies without doors.
    override bool IsDoorMounted(int idx)
    {
        return false;
    }

    override float GetTransportCameraDistance()
    {
        return 11.0;
    }

    override vector GetTransportCameraOffset()
    {
        return "0 0.9 0";
    }

    // Client, every frame. The core turns the rotors; the controls follow the
    // pilot. Only the pilot's client knows the stick: for everybody else it stays
    // centred, and the lever follows the collective the core replicates.
    override protected void DriveRotorVisual(float timeSlice)
    {
        super.DriveRotorVisual(timeSlice);
        if (timeSlice != timeSlice || timeSlice <= 0)
            return;
        MH6KeepShot();

        bool engine = LFHeliEngineOnReplicated();
        float pitch = 0;
        float roll = 0;
        float yaw = 0;
        float lever = 0;
        if (engine)
            lever = Math.Clamp((m_CollectiveNet + 1.0) * 0.5, 0.0, 1.0);
        if (IsOwner() && CrewMember(0))
        {
            pitch = m_Inputs.m_CyclicPitch;
            roll = m_Inputs.m_CyclicRoll;
            yaw = m_Inputs.m_Yaw;
        }

        float k = Math.Min(timeSlice * 12.0, 1.0);
        m_MH6Pitch = m_MH6Pitch + (pitch - m_MH6Pitch) * k;
        m_MH6Roll = m_MH6Roll + (roll - m_MH6Roll) * k;
        m_MH6Yaw = m_MH6Yaw + (yaw - m_MH6Yaw) * k;
        m_MH6Lever = m_MH6Lever + (lever - m_MH6Lever) * k;
        MH6Move("cyclic_pitch", 0.5 - 0.5 * m_MH6Pitch);
        MH6Move("cyclic_roll", 0.5 + 0.5 * m_MH6Roll);
        MH6Move("pedals", 0.5 + 0.5 * m_MH6Yaw);
        MH6Move("collective_lever", m_MH6Lever);

        // The engine puts back the config look after every launch and when somebody gets in or
        // out. Undo it in the same frame, or the screens would blink; and once a second anyway.
        m_MH6ScreensNext = m_MH6ScreensNext - timeSlice;
        if (engine != m_MH6ScreensOn || m_MH6ScreensNext <= 0 || GetObjectMaterial(MH6_SCREENS) != m_MH6ScreensLook)
        {
            m_MH6ScreensOn = engine;
            m_MH6ScreensNext = 1.0;
            string material = "LFHeli_MH6\\data\\mh6_screens_off.rvmat";
            string texture = "LFHeli_MH6\\data\\mh6_panel_co.paa";
            if (engine)
            {
                material = "LFHeli_MH6\\data\\mh6_screens_on.rvmat";
                texture = "LFHeli_MH6\\data\\mh6_panel_em_co.paa";
            }
            SetObjectMaterial(MH6_SCREENS, material);
            SetObjectTexture(MH6_SCREENS, texture);
            m_MH6ScreensLook = GetObjectMaterial(MH6_SCREENS);
        }
    }

    protected void MH6Move(string source, float phase)
    {
        if (Math.AbsFloat(GetAnimationPhase(source) - phase) > 0.002)
            SetAnimationPhase(source, phase);
    }

    // ---- Rest on the ground ----
    // Now and then the server corrects the pilot's client, and the game repeats the
    // last moves from the corrected pose. Those repeated steps do not feel the
    // ground: the helicopter fell up to 20 cm in one frame and bounced back. While
    // it stands on the ground they hold the pose the server sent instead.
    // The base class asks this once per step of the pilot's client. It hangs from
    // here because overriding EOnSimulate as well makes the game run the step of the
    // base class twice, and then the rotor lifts twice as much.
    protected override bool OwnerForceCommitEligible(out string reason)
    {
        bool flies = super.OwnerForceCommitEligible(reason);
        bool repeated = m_PawnReplayed != m_MH6Replayed;
        m_MH6Replayed = m_PawnReplayed;
        if (repeated && !flies)
            MH6HoldStill();
        return flies;
    }

    protected void MH6HoldStill()
    {
        bool standing = m_State == LFHeliState.PARKED || m_State == LFHeliState.SPOOLING || m_State == LFHeliState.GROUND_READY;
        if (!standing || !m_Snap || GetVelocity(this).Length() > MH6_STILL_SPEED)
            return;
        vector still = "0 0 0";
        still[1] = LFHeliFlightModel.GRAVITY * m_Snap.m_Dt;   // the engine takes it back within this step
        SetVelocity(this, still);
        dBodySetAngularVelocity(this, vector.Zero);
    }

    // ---- Rockets ----
    // 0-6 left pod, 7-13 right pod; in each pod, 1 to 6 clockwise from the upper
    // left tube seen from the cabin, and 7 in the centre. Every rocket is its own
    // hiddenSelection (config order) and its own animation, both called rocket_l_1
    // to rocket_r_7. These calls use the animation because the game replicates it,
    // also to players who join later, and saves it with the vehicle.

    static string MH6RocketName(int rocket)
    {
        if (rocket < 7)
            return "rocket_l_" + (rocket + 1).ToString();
        return "rocket_r_" + (rocket - 6).ToString();
    }

    // For the client of the pilot a rocket just shot is gone at once. What the server sends
    // meanwhile still shows it in its tube, and the count of the HUD went up and down.
    bool MH6HasRocket(int rocket)
    {
        return (m_MH6Shot & (1 << rocket)) == 0 && MH6InTube(rocket);
    }

    // As the game replicates it.
    protected bool MH6InTube(int rocket)
    {
        return GetAnimationPhase(MH6RocketName(rocket)) < 0.5;
    }

    // Server only.
    void MH6SetRocket(int rocket, bool present)
    {
        if (!GetGame().IsServer() || !MH6Armed() || rocket < 0 || rocket >= MH6_ROCKETS)
            return;
        float hidden = 1.0;
        if (present)
            hidden = 0.0;
        SetAnimationPhase(MH6RocketName(rocket), hidden);
    }

    // World position of the tip of a rocket and the direction it points to.
    void MH6RocketMuzzle(int rocket, out vector position, out vector direction)
    {
        string name = MH6RocketName(rocket);
        position = ModelToWorld(GetMemoryPointPos(name + "_pos"));
        direction = ModelToWorld(GetMemoryPointPos(name + "_dir")) - position;
        direction.Normalize();
    }

    // ---- Firing ----
    // The client of the pilot picks the rocket, shows it leaving at once and asks the
    // server, which decides, flies the one that counts and tells everybody else.

    // LFHeli_MH6_Transport has no pods.
    bool MH6Armed()
    {
        return true;
    }

    // Left and right take turns, tubes 1 to 7 in each pod. -1 when none is left.
    int MH6NextRocket()
    {
        int i;
        int rocket;
        if (!MH6Armed())
            return -1;
        for (i = 0; i < MH6_ROCKETS; i++)
        {
            rocket = i / 2 + (i % 2) * 7;
            if (MH6HasRocket(rocket))
                return rocket;
        }
        return -1;
    }

    override bool LFHeliHudAmmo(out int left, out int right, out int perSide)
    {
        int i;
        left = 0;
        right = 0;
        perSide = MH6_ROCKETS / 2;
        if (!MH6Armed())
            return false;
        for (i = 0; i < perSide; i++)
        {
            if (MH6HasRocket(i))
                left++;
            if (MH6HasRocket(i + perSide))
                right++;
        }
        return true;
    }

    // Where the crosshair is: first thing ahead of the nose, up to its reach.
    protected vector MH6AimPoint()
    {
        vector origin;
        vector ahead;
        vector contact;
        LFHeliBoresight(origin, ahead);
        LFHeliTrace(origin, origin + ahead * MH6_AIM_FAR, this, contact);
        return origin + ahead * Math.Max(vector.Distance(origin, contact), MH6_AIM_NEAR);
    }

    protected float MH6LaunchSpeed(vector ahead)
    {
        return MH6Rocket.LAUNCH_SPEED + Math.Max(vector.Dot(GetVelocity(this), ahead), 0);
    }

    override bool LFHeliShoot()
    {
        int rocket = MH6NextRocket();
        if (rocket < 0 || !LFHeliEngineOnReplicated())
            return false;

        vector position;
        vector ahead;
        vector aim = MH6AimPoint();
        MH6RocketMuzzle(rocket, position, ahead);
        ahead = (aim - position).Normalized();
        MH6ShowLaunch(rocket, position, ahead, MH6LaunchSpeed(ahead));
        m_MH6Shot = m_MH6Shot | (1 << rocket);
        m_MH6ShotUntil = GetGame().GetTickTime() + MH6_ANSWER_TIME;

        ScriptRPC rpc = new ScriptRPC();
        rpc.Write(rocket);
        rpc.Write(aim);
        rpc.Send(this, MH6_RPC_FIRE, true, NULL);
        return true;
    }

    // Until the server answers, whatever it sends about these rockets is still old.
    protected void MH6KeepShot()
    {
        int i;
        if (m_MH6Shot == 0)
            return;
        if (GetGame().GetTickTime() > m_MH6ShotUntil)
        {
            m_MH6Shot = 0;
            return;
        }
        for (i = 0; i < MH6_ROCKETS; i++)
        {
            if ((m_MH6Shot & (1 << i)) != 0 && MH6InTube(i))
                SetAnimationPhaseNow(MH6RocketName(i), 1.0);
        }
    }

    protected void MH6ShowLaunch(int rocket, vector start, vector ahead, float speed)
    {
        vector seenAt;
        vector tube;
        MH6RocketMuzzle(rocket, seenAt, tube);
        SetAnimationPhase(MH6RocketName(rocket), 1.0);
        MH6RocketPicture picture = new MH6RocketPicture(this, start, ahead, speed);
        picture.Show(seenAt);
        MH6RocketsInFlight.Add(picture);
        MH6RocketPicture.Launch(seenAt, tube);
    }

    override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
    {
        super.OnRPC(sender, rpc_type, ctx);
        if (rpc_type == MH6_RPC_FIRE)
            MH6OnFire(sender, ctx);
        else if (rpc_type == MH6_RPC_LAUNCHED)
            MH6OnLaunched(ctx);
        else if (rpc_type == MH6_RPC_REFUSED)
            MH6OnRefused(ctx);
    }

    // Server. Only whoever flies this helicopter, alive and awake, may ask.
    protected void MH6OnFire(PlayerIdentity sender, ParamsReadContext ctx)
    {
        int rocket;
        vector aim;
        if (!GetGame().IsServer() || !sender)
            return;
        if (!ctx.Read(rocket))
            return;
        if (!ctx.Read(aim))
            return;
        PlayerBase pilot = PlayerBase.Cast(CrewMember(0));
        if (!pilot || !pilot.IsAlive() || pilot.IsUnconscious() || !pilot.GetIdentity())
            return;
        if (pilot.GetIdentity().GetId() != sender.GetId())
            return;
        if (MH6Launch(rocket, aim, pilot))
            return;
        ScriptRPC refusal = new ScriptRPC();
        refusal.Write(rocket);
        refusal.Send(this, MH6_RPC_REFUSED, true, sender);
    }

    // Server. The rocket leaves the pod as the server has it, towards the point the pilot
    // aimed at if that is about where the nose points; if not, where the nose points.
    bool MH6Launch(int rocket, vector aim, EntityAI pilot)
    {
        if (!GetGame().IsServer() || !MH6Armed() || rocket < 0 || rocket >= MH6_ROCKETS)
            return false;
        if (!MH6InTube(rocket) || !EngineIsOn() || m_State == LFHeliState.CRASHED)
            return false;

        float now = GetGame().GetTickTime();
        m_MH6FireCredit = Math.Min(m_MH6FireCredit + (now - m_MH6FireTime) * MH6_FIRE_RATE, MH6_FIRE_BURST);
        m_MH6FireTime = now;
        if (m_MH6FireCredit < 1.0)
            return false;
        m_MH6FireCredit = m_MH6FireCredit - 1.0;

        vector position;
        vector ahead;
        vector nose;
        vector boresight;
        MH6RocketMuzzle(rocket, position, ahead);
        LFHeliBoresight(nose, boresight);
        vector line = aim - position;
        float reach = line.Length();
        bool sane = reach > 1.0 && reach < MH6_AIM_FAR + 100.0;   // false as well for a number that is not one
        if (!sane || vector.Dot(line.Normalized(), boresight) < MH6_AIM_COS)
            line = MH6AimPoint() - position;
        ahead = line.Normalized();
        float speed = MH6LaunchSpeed(ahead);

        MH6SetRocket(rocket, false);
        MH6RocketCharge charge = new MH6RocketCharge(this, position, ahead, speed);
        charge.SetPilot(pilot);
        MH6RocketsInFlight.Add(charge);

        ScriptRPC rpc = new ScriptRPC();
        rpc.Write(rocket);
        rpc.Write(position);
        rpc.Write(ahead);
        rpc.Write(speed);
        rpc.Send(this, MH6_RPC_LAUNCHED, true, NULL);
        return true;
    }

    // Clients. The pilot who shot it has been watching it for a while already.
    protected void MH6OnLaunched(ParamsReadContext ctx)
    {
        int rocket;
        vector start;
        vector ahead;
        float speed;
        if (GetGame().IsDedicatedServer())
            return;
        if (!ctx.Read(rocket))
            return;
        if (!ctx.Read(start))
            return;
        if (!ctx.Read(ahead))
            return;
        if (!ctx.Read(speed))
            return;
        if (rocket < 0 || rocket >= MH6_ROCKETS || (m_MH6Shot & (1 << rocket)) != 0)
            return;
        MH6ShowLaunch(rocket, start, ahead, speed);
    }

    // Client of the pilot: that one never left, put it back in its tube.
    protected void MH6OnRefused(ParamsReadContext ctx)
    {
        int rocket;
        if (GetGame().IsDedicatedServer())
            return;
        if (!ctx.Read(rocket))
            return;
        if (rocket < 0 || rocket >= MH6_ROCKETS)
            return;
        m_MH6Shot = m_MH6Shot & ~(1 << rocket);
        SetAnimationPhase(MH6RocketName(rocket), 0.0);
    }

    // The game draws the blast of a grenade by itself, except for its flash of light,
    // which the grenade adds.
    override void OnExplosionEffects(Object source, Object directHit, int componentIndex, string surface, vector pos, vector surfNormal, float energyFactor, float explosionFactor, bool isWater, string ammoType)
    {
        super.OnExplosionEffects(source, directHit, componentIndex, surface, pos, surfNormal, energyFactor, explosionFactor, isWater, ammoType);
        if (ammoType == MH6RocketCharge.AMMO)
            ScriptedLightBase.CreateLight(ExplosiveLight, pos);
    }

    // ---- Copilot sight ----
    // Pose of the eye in the space of the model, for degrees to the right and up: just
    // ahead of the lenses of the ball under the nose, on the side it looks to. Looking
    // down it goes under the ball; looking up it stays level, below the mount.
    // The three axes are written out: straight down, a direction and an up vector are
    // the same line and give no picture.
    void MH6SightView(float yaw, float pitch, out vector view[4])
    {
        float s = Math.Sin(yaw * Math.DEG2RAD);
        float c = Math.Cos(yaw * Math.DEG2RAD);
        float rise = Math.Sin(pitch * Math.DEG2RAD);
        float level = Math.Cos(pitch * Math.DEG2RAD);
        view[0] = Vector(c, 0, -s);
        view[1] = Vector(-s * rise, level, -c * rise);
        view[2] = Vector(s * level, rise, c * level);
        vector lens = Vector(s, 0, c);
        if (pitch < 0)
            lens = view[2];
        view[3] = GetMemoryPointPos("flir_center") + lens * MH6_SIGHT_REACH;
    }

    // Turns the ball: degrees to the right and up, zero looks ahead. The phases go from
    // half a turn to each side and a quarter up and down: flir_turn and flir_tilt, model.cfg.
    void MH6TurnSight(float yaw, float pitch)
    {
        SetAnimationPhaseNow("flir_yaw", Math.Clamp(0.5 + yaw / 360.0, 0.0, 1.0));
        SetAnimationPhaseNow("flir_pitch", Math.Clamp(0.5 + pitch / 180.0, 0.0, 1.0));
    }

    // ---- Pilot exit ----
#ifdef SERVER
    // The core rebuilds the hull for the clients 200 ms after the pilot leaves, so that
    // none of them keeps it at an old place. If it stands still they all have it in
    // place already, and the new copy would show the last second of the landing again:
    // rebuild it only when the pilot leaves it on the move.
    override protected void ExitRemoteResync()
    {
        if (GetVelocity(this).Length() > MH6_STILL_SPEED)
            super.ExitRemoteResync();
    }
#else
    // When the client of the pilot hands the helicopter back, the game draws it for a
    // frame or two at an old pose of the server, up to half a metre away. If it was
    // standing still, keep it where the pilot left it until the pose of now arrives.
    // The game calls this event once for every class that has it: the one of the core
    // runs as well, so this one does not call super.
    // The engine gets a local matrix: handed the one kept in the class, GetTransform fills
    // it but logs an error, every frame while the pilot sits on the ground.
    override void EOnPostFrame(IEntity other, int extra)
    {
        MH6KeepPlace();
    }

    protected void MH6KeepPlace()
    {
        float now = GetGame().GetTickTime();
        vector pose[4];
        int i;
        if (IsOwner())
        {
            m_MH6LeftUntil = 0;
            if (GetVelocity(this).Length() <= MH6_STILL_SPEED)
            {
                GetTransform(pose);
                for (i = 0; i < 4; i++)
                    m_MH6Left[i] = pose[i];
                m_MH6LeftUntil = now + MH6_LEFT_TIME;
            }
            return;
        }
        if (now > m_MH6LeftUntil)
            return;
        GetTransform(pose);
        float off = vector.DistanceSq(pose[1], m_MH6Left[1]) + vector.DistanceSq(pose[2], m_MH6Left[2]) + vector.DistanceSq(pose[3], m_MH6Left[3]);
        if (off < 0.000001)   // moving it raises this event again
            return;
        for (i = 0; i < 4; i++)
            pose[i] = m_MH6Left[i];
        SetTransform(pose);
        SetVelocity(this, vector.Zero);
        dBodySetAngularVelocity(this, vector.Zero);
    }
#endif
}

#ifndef SERVER
// ============================================================================
// Copilot sight. The core does everything, as on the OH-1: opening it, panning,
// zoom, night and thermal vision, and leaving. Its eye and its stops are those of the
// roof sight of the OH-1: on this airframe the sight is a ball under the nose, which
// turns round and round and looks straight down.
// ============================================================================
modded class LFHeliFLIRClientSession
{
    // Wide enough for the core never to stop it: UpdatePanInput below sets the real ones.
    override protected void CapturePanLimits()
    {
        super.CapturePanLimits();
        if (!LFHeli_MH6.Cast(m_HeliRef))
            return;
        m_PanYawLimitDeg = 3600.0;
        m_PanPitchLimitDeg = LFHeli_MH6.MH6_SIGHT_DOWN;
    }

    override protected void UpdatePanInput(float timeSlice)
    {
        super.UpdatePanInput(timeSlice);
        if (!LFHeli_MH6.Cast(m_HeliRef))
            return;
        while (m_FlirYaw > 180.0)
            m_FlirYaw = m_FlirYaw - 360.0;
        while (m_FlirYaw <= -180.0)
            m_FlirYaw = m_FlirYaw + 360.0;
        m_FlirPitch = Math.Min(m_FlirPitch, LFHeli_MH6.MH6_SIGHT_UP);
    }

    // The thermal view looks for a clear line from the eye of the core. From the roof, the
    // lines to the sides, back and down would cross the cabin and stop at the crew.
    override protected void UpdateCameraTransform()
    {
        vector view[4];
        super.UpdateCameraTransform();
        LFHeli_MH6 heli = LFHeli_MH6.Cast(m_HeliRef);
        if (!heli)
            return;
        heli.MH6TurnSight(m_FlirYaw, m_FlirPitch);
        heli.MH6SightView(m_FlirYaw, m_FlirPitch, view);
        s_ViewEyeMS = view[3];
        s_ViewAimMS = view[3] + view[2] * LFHELI_FLIR_AIM_LEVER_M;
    }

    override protected void ForceCleanupLocal(string reason)
    {
        LFHeli_MH6 heli = LFHeli_MH6.Cast(m_HeliRef);
        super.ForceCleanupLocal(reason);
        if (heli)
            heli.MH6TurnSight(0, 0);
    }
}

// The core takes the world pose of the eye once per mission tick. When the camera is
// placed the helicopter has already moved on, and in flight the eye would fall back
// into the nose. Here it comes from the hull of this very moment and stays in the ball.
modded class DayZPlayerCamera1stPersonVehicle
{
    override void OnUpdate(float pDt, out DayZPlayerCameraResult pOutResult)
    {
        super.OnUpdate(pDt, pOutResult);

        int mode;
        int zoom;
        float yaw;
        float pitch;
        if (!LFHeliFLIRClientSession.LFHeliFLIRViewHud(mode, zoom, yaw, pitch))
            return;
        HumanCommandVehicle seated = m_pPlayer.GetCommand_Vehicle();
        if (!seated)
            return;
        LFHeli_MH6 heli = LFHeli_MH6.Cast(seated.GetTransport());
        if (!heli)
            return;

        vector view[4];
        vector hull[4];
        vector world[4];
        vector seat[4];
        vector camera[4];
        heli.MH6SightView(yaw, pitch, view);
        heli.GetTransform(hull);
        Math3D.MatrixMultiply4(hull, view, world);
        m_pPlayer.GetTransform(seat);
        Math3D.MatrixInvMultiply4(seat, world, camera);
        pOutResult.m_CameraTM[0] = camera[0];
        pOutResult.m_CameraTM[1] = camera[1];
        pOutResult.m_CameraTM[2] = camera[2];
        pOutResult.m_CameraTM[3] = camera[3];
    }
}
#endif

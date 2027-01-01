class LFHeli_V22 extends LFHeli_Placeholder
{
    override void EEInit()
    {
        if (GetGame().IsServer())
            V22WriteFirstProfile();
        super.EEInit();
        V22FillContact();
    }

    // The core fills a missing $profile:LFHeli\<class>.json with its old kinematic
    // defaults. Write the profile this airframe flies with before the core looks for
    // the file. An existing file is never touched.
    protected void V22WriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.CyclicRateMaxDegS = 22.0;
        data.TauAngularAttackS = 0.95;
        data.TauAngularReleaseS = 0.75;
        data.YawRateMaxDegS = 16.0;
        data.TouchdownAglM = 0.06;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LFHELI-V22] flight profile not written: " + err);
    }

    // The inherited orbit is sized and centred for the OH-1.
    override float GetTransportCameraDistance()
    {
        return 24.0;
    }

    override vector GetTransportCameraOffset()
    {
        return "0 1.5 0";
    }

    // The model has no radiator to aim at, so nobody could refill the coolant. CarScript damages
    // the engine every second below half of the coolant while the car radiator stays vital.
    override bool IsVitalRadiator()
    {
        return false;
    }

    // CarScript turns the impulse of a contact into damage with a coefficient sized for a car. The
    // wheels of this model are solid and it weighs 15100 kg, so coming to rest at 1.2 m/s was enough
    // to break the engine. Scaled by mass, the damage starts at the same speed as in a car. The crew
    // keeps the coefficient of CarScript, which is already divided by the mass.
    override protected float GetContactDamageCoef()
    {
        return 0.0055;
    }

    protected float m_V22Tilt;

    // Real LFQuad, no copy, inventory transfer or dependency on the LFQuad script type.
    // A nonzero pair names exactly one vehicle. Only the server writes the pair.
    protected int m_V22CargoLo;
    protected int m_V22CargoHi;
    protected CarScript m_V22Parcel;
    protected SimulationState m_V22FreeState;
    protected bool m_V22ShowTies;
    protected bool m_V22WarnedMount;
    protected bool m_V22SyncPending;
    protected float m_V22SearchAfter;
    protected CarScript m_V22SearchResult;

    void LFHeli_V22()
    {
        RegisterNetSyncVariableInt("m_V22CargoLo");
        RegisterNetSyncVariableInt("m_V22CargoHi");
    }

    bool V22HasLoad()
    {
        return m_V22CargoLo != 0 || m_V22CargoHi != 0;
    }

    // Test the footprint in aircraft coordinates. The hull origin of LFQuad
    // is 449 mm forward of its wheelbase centre (not the parking target).
    protected bool V22InHatch(CarScript q)
    {
        vector p = WorldToModel(q.GetPosition());
        return Math.AbsFloat(p[0]) < 1.36 && p[1] > -1.94 && p[1] < -0.15 && p[2] > -6.73 && p[2] < 4.18;
    }

    protected bool V22OnPad(CarScript q)
    {
        if (!q || q.ToDelete() || !q.IsKindOf("LFQuad_base") || q.GetParent() || q.GetHierarchyParent())
            return false;
        if (q.IsDamageDestroyed() || q.HasCrew() || !q.GetPhysics())
            return false;
        vector p = WorldToModel(q.GetPosition());
        if (Math.AbsFloat(p[0]) > 0.21 || Math.AbsFloat(p[1] + 0.887) > 0.095 || Math.AbsFloat(p[2] + 0.20) > 0.36)
            return false;
        if (vector.Dot(GetDirection(),q.GetDirection()) < 0.988 || vector.Dot(GetTransformAxis(1),q.GetTransformAxis(1)) < 0.992)
            return false;
        if (!GetGame().IsServer())
            return true;
        if (GetVelocity(q).Length() > 0.12 || q.GetPhysics().GetAngularVelocity().Length() > 0.12 || q.WheelCountPresent() != 4)
            return false;
        return q.GetPhysics().GetSimulationState() == SimulationState.SIMULATION;
    }

    // Only at ignition and before a latch operation. A second loose quad
    // on the ramp also blocks departure, even if the berth is already used.
    protected CarScript V22LooseQuad()
    {
        array<Object> nearby = new array<Object>;
        array<CargoBase> cargo = new array<CargoBase>;
        GetGame().GetObjectsAtPosition3D(ModelToWorld("0 -1.0 -1.25"),6.05,nearby,cargo);
        foreach (Object entity : nearby)
        {
            CarScript q = CarScript.Cast(entity);
            if (q && q != m_V22Parcel && q.IsKindOf("LFQuad_base") && !q.ToDelete() && V22InHatch(q))
                return q;
        }
        return null;
    }

    protected CarScript V22PadQuad(bool force)
    {
        if (!force && !GetGame().IsServer() && GetGame().GetTickTime() < m_V22SearchAfter)
            return m_V22SearchResult;
        m_V22SearchAfter = GetGame().GetTickTime() + 0.28;
        m_V22SearchResult = null;
        array<Object> nearby = new array<Object>;
        array<CargoBase> cargo = new array<CargoBase>;
        GetGame().GetObjectsAtPosition3D(ModelToWorld("0 -0.887 -0.2"),2.6,nearby,cargo);
        foreach (Object entity : nearby)
        {
            CarScript q = CarScript.Cast(entity);
            if (!q || !q.IsKindOf("LFQuad_base") || !V22InHatch(q))
                continue;
            if (m_V22SearchResult || !V22OnPad(q))
            {
                m_V22SearchResult = null;
                return null;
            }
            m_V22SearchResult = q;
        }
        return m_V22SearchResult;
    }

    protected bool V22CargoParked()
    {
        if (ToDelete() || IsDamageDestroyed() || !IsDoorOpen(1) || LFHeliEngineOnReplicated() || HasCrew())
            return false;
        if (!GetGame().IsServer())
            return true;
        return m_State == LFHeliState.PARKED && m_V22Chocked && V22GearResting() && GetVelocity(this).Length() < 0.12;
    }

    bool V22AtBerth(PlayerBase player)
    {
        if (!player || !player.IsAlive() || player.GetCommand_Vehicle())
            return false;
        vector here = WorldToModel(player.GetPosition());
        return Math.AbsFloat(here[0]) < 1.19 && here[1] >= -1.02 && here[1] < -0.56 && here[2] >= -2.57 && here[2] <= 0.98;
    }

    protected bool V22ClearOfPeople()
    {
        array<Man> people = new array<Man>;
        GetGame().GetPlayers(people);
        foreach (Man person : people)
        {
            if (!person)
                continue;
            vector p = WorldToModel(person.GetPosition());
            if (Math.AbsFloat(p[0]) < 0.80 && p[1] > -1.10 && p[1] < 0.90 && p[2] > -1.85 && p[2] < 0.56)
                return false;
        }
        return true;
    }

    bool V22MayChangeCargo(PlayerBase player, Object hit, bool fastening)
    {
        if (V22HasLoad() == fastening || !V22AtBerth(player) || !V22CargoParked())
            return false;
        // The hull is always targetable while a replica is streaming in.
        // On the server the actual load and the free space are compulsory.
        if (!fastening && !GetGame().IsServer() && hit == this)
            return true;
        CarScript q = m_V22Parcel;
        if (fastening)
            q = V22PadQuad(false);
        return q && (hit == this || hit == q);
    }

    protected void V22Straps(bool show)
    {
        if (m_V22ShowTies == show)
            return;
        m_V22ShowTies = show;
        float hide = 1.0;
        if (show)
            hide = 0.0;
        SetAnimationPhase("cargo_hide",hide);
    }

    protected void V22ReturnBody(CarScript q)
    {
        Physics body = q.GetPhysics();
        if (!body)
            return;
        if (body.GetSimulationState() != m_V22FreeState)
            body.ChangeSimulationState(m_V22FreeState);
        if (m_V22FreeState == SimulationState.SIMULATION)
            body.SetActive(ActiveState.ACTIVE);
    }

    protected bool V22Stow(CarScript q)
    {
        if (!q || q.ToDelete() || ToDelete() || m_V22Parcel || q.HasCrew())
            return false;
        if (q.GetParent() && q.GetParent() != this)
            return false;
        Physics body = q.GetPhysics();
        if (!body)
            return false;

        vector previous[4];
        q.GetTransform(previous);
        m_V22FreeState = body.GetSimulationState();
        body.ChangeSimulationState(SimulationState.NONE);
        if (body.GetSimulationState() != SimulationState.NONE)
        {
            V22ReturnBody(q);
            return false;
        }

        // AddChild consumes a local transform. Apply it in the same event
        // with simulation absent, before any network or physics step.
        vector dock[4];
        Math3D.MatrixIdentity4(dock);
        dock[3] = "0 -0.918 -0.200";
        if (!q.GetParent())
        {
            q.SetTransform(dock);
            if (!AddChild(q,-1))
            {
                q.SetTransform(previous);
                V22ReturnBody(q);
                return false;
            }
        }
        Update();
        if (q.GetParent() != this || vector.Distance(ModelToWorld(dock[3]),q.GetPosition()) > 0.021)
        {
            if (q.GetParent() == this)
                RemoveChild(q,true);
            if (!q.GetParent())
            {
                q.SetTransform(previous);
                V22ReturnBody(q);
            }
            return false;
        }
        m_V22Parcel = q;
        V22Straps(true);
        return true;
    }

    protected bool V22Unstow(bool onPad)
    {
        CarScript q = m_V22Parcel;
        if (q && !q.ToDelete())
        {
            if (q.GetParent() == this && !RemoveChild(q,true))
                return false;
            if (!q.GetParent())
            {
                if (onPad)
                {
                    // Return the sprung wheels to their measured parked
                    // height before the car's dynamic body touches the deck.
                    vector freePose[4];
                    GetTransform(freePose);
                    freePose[3] = ModelToWorld("0 -0.887 -0.200");
                    q.SetTransform(freePose);
                    q.Update();
                }
                V22ReturnBody(q);
            }
        }
        m_V22Parcel = null;
        m_V22SearchResult = null;
        m_V22SearchAfter = 0;
        V22Straps(false);
        return true;
    }

    // These are server commits. The action and the instrumented rig share
    // the same tests and rollback. No caller sends a transform or network id.
    protected bool V22SecureLoad(CarScript q)
    {
        if (!GetGame().IsServer() || V22HasLoad() || !V22CargoParked() || !V22OnPad(q))
            return false;
        if (q != V22PadQuad(true) || !V22ClearOfPeople())
            return false;
        int lo;
        int hi;
        q.GetNetworkID(lo,hi);
        if ((lo == 0 && hi == 0) || GetGame().GetObjectByNetworkId(lo,hi) != q)
            return false;
        if (q.EngineIsOn())
            q.EngineStop();
        if (!V22Stow(q))
            return false;

        m_V22CargoLo = lo;
        m_V22CargoHi = hi;
        SetSynchDirty();
        return true;
    }

    protected void V22ClearLoad()
    {
        m_V22CargoLo = 0;
        m_V22CargoHi = 0;
        m_V22WarnedMount = false;
        SetSynchDirty();
    }

    protected bool V22ReleaseLoad()
    {
        if (!GetGame().IsServer() || !V22HasLoad() || !V22CargoParked() || !V22ClearOfPeople())
            return false;
        if (!m_V22Parcel || m_V22Parcel.GetParent() != this || m_V22Parcel.HasCrew())
            return false;
        CarScript freed = m_V22Parcel;
        if (!V22Unstow(true))
            return false;
        V22ClearLoad();

        // The parked car has no driver to receive a Pawn owner correction.
        // Re-register its remote tree only, with the restored world transform.
        // The authoritative car, its items and their persistent IDs stay put.
        if (GetGame().IsMultiplayer() && !freed.ToDelete() && !freed.GetParent() && !freed.HasCrew())
        {
            array<Man> observers = new array<Man>;
            GetGame().GetPlayers(observers);
            if (observers.Count() > 0)
            {
                GetGame().RemoteObjectTreeDelete(freed);
                GetGame().RemoteObjectTreeCreate(freed);
            }
        }
        return true;
    }

    void V22ChangeCargo(PlayerBase player, Object hit, bool fastening)
    {
        if (!GetGame().IsServer() || !V22MayChangeCargo(player,hit,fastening))
            return;
        bool changed;
        if (fastening)
            changed = V22SecureLoad(V22PadQuad(true));
        else
            changed = V22ReleaseLoad();
        if (!changed)
            player.MessageStatus("Despeja las ruedas y usa el pasillo lateral o la parte trasera del quad.");
    }

    protected void V22RefreshCargo()
    {
        if (ToDelete())
            return;
        if (!V22HasLoad())
        {
            if (m_V22Parcel || m_V22ShowTies)
                V22Unstow(true);
            return;
        }
        if (m_V22Parcel && !m_V22Parcel.ToDelete() && m_V22Parcel.GetParent() == this)
        {
            int low;
            int high;
            m_V22Parcel.GetNetworkID(low,high);
            if (low == m_V22CargoLo && high == m_V22CargoHi)
                return;
        }
        if (m_V22Parcel && !V22Unstow(false))
            return;
        V22Straps(false);
        if (GetGame().IsServer())
        {
            // An external deletion must not leave the bay permanently full.
            V22ClearLoad();
            return;
        }
        // Streaming can deliver the airframe before its cargo.
        CarScript incoming = CarScript.Cast(GetGame().GetObjectByNetworkId(m_V22CargoLo,m_V22CargoHi));
        if (incoming && incoming.IsKindOf("LFQuad_base"))
        {
            if (!V22Stow(incoming) && !m_V22WarnedMount)
            {
                m_V22WarnedMount = true;
                Print("[LFHeli_V22] Waiting for cargo physics on client.");
            }
        }
    }

    // A parked remote car may be asleep. Resolve streaming order even when
    // neither vehicle is receiving a simulation update and nobody is seated.
    protected void V22SyncClientCargo()
    {
        if (GetGame().IsServer() || ToDelete())
            return;
        V22RefreshCargo();
        if (!m_V22SyncPending && (V22HasLoad() || m_V22Parcel || m_V22ShowTies))
        {
            int delay = 160;
            if (m_V22Parcel && m_V22Parcel.GetParent() == this)
                delay = 720;
            m_V22SyncPending = true;
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(V22RetryCargo,delay,false);
        }
    }

    protected void V22RetryCargo()
    {
        m_V22SyncPending = false;
        V22SyncClientCargo();
    }

    override void OnVariablesSynchronized()
    {
        super.OnVariablesSynchronized();
        V22SyncClientCargo();
    }

    override void EEDelete(EntityAI parent)
    {
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(V22StopLooseStart);
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(V22RetryCargo);
        if (m_V22Parcel)
            V22Unstow(false);
        super.EEDelete(parent);
    }

    // The cockpit is an interior exit. Keep the floor and the camera's
    // transport alive during a parked transfer, including an empty bay.
    override protected void ExitRemoteResync()
    {
        if (!GetGame().IsServer() || ToDelete() || V22HasLoad())
            return;
        array<Man> people = new array<Man>;
        GetGame().GetPlayers(people);
        foreach (Man person : people)
        {
            if (!person)
                continue;
            vector here = WorldToModel(person.GetPosition());
            if (Math.AbsFloat(here[0]) < 1.60 && here[1] > -1.84 && here[1] < 1.48 && here[2] > -6.79 && here[2] < 6.84)
                return;
        }
        super.ExitRemoteResync();
    }

    protected bool V22UnsafeStart()
    {
        if (V22HasLoad() && (!m_V22Parcel || m_V22Parcel.GetParent() != this))
            return true;
        return V22LooseQuad() != null;
    }

    override bool OnBeforeEngineStart()
    {
        if (GetGame().IsServer() && V22UnsafeStart())
        {
            SetCarEngineSoundState(CarEngineSoundState.NONE);
            PlayerBase pilot = PlayerBase.Cast(CrewMember(0));
            if (pilot)
                pilot.MessageStatus("Asegura el quad o descarga la bodega antes del despegue.");
            return false;
        }
        return super.OnBeforeEngineStart();
    }

    protected void V22StopLooseStart()
    {
        if (GetGame().IsServer() && EngineIsOn() && !IsFlightActiveState() && V22UnsafeStart())
            EngineStop();
    }

    // The animation updates RV, Roadway and the visible door. The car's
    // compound physics body keeps its original convex hull on dedicated.
    // Use the synchronized latch as authority (a dedicated animation phase
    // can stay at zero). Never touch other vehicle or suspension shapes.
    protected int m_V22DeckShape = -1;
    protected int m_V22DoorLayer = -1;
    protected float m_V22CheckIn;
    protected bool m_V22ContactWarned;

    protected void V22RampContact()
    {
        Physics body = GetPhysics();
        if (!body)
            return;
        int original = body.GetGeom("door_1");
        if (original < 0)
            return;

        int layer = body.GetGeomInteractionLayer(original);
        if (layer != PhxInteractionLayers.NOCOLLISION)
            m_V22DoorLayer = layer;
        if (m_V22DoorLayer < 0)
            m_V22DoorLayer = PhxInteractionLayers.VEHICLE;

        int ramp = m_V22DeckShape;
        if (ramp >= body.GetNumGeoms())
            ramp = -1;
        if (ramp >= 0 && body.GetGeomName(ramp) != "v22_load")
            ramp = -1;
        if (ramp < 0)
            ramp = body.GetGeom("v22_load");

        if (!IsDoorOpen(1))
        {
            if (ramp >= 0 && body.GetGeomInteractionLayer(ramp) != PhxInteractionLayers.NOCOLLISION)
                body.SetGeomInteractionLayer(ramp,PhxInteractionLayers.NOCOLLISION);
            if (layer != m_V22DoorLayer)
                body.SetGeomInteractionLayer(original,m_V22DoorLayer);
            m_V22DeckShape = ramp;
            return;
        }

        if (ramp < 0)
        {
            // The parked hull rides 40 mm above the pad. Continue the
            // same slope to the measured pad contact at -1.840 in model
            // space. Ending at the mesh tip left a 54 mm step for tyres.
            PhysicsGeom plate = PhysicsGeom.CreateBox("2.626 0.032 4.4784442");
            if (plate)
            {
                vector frame[4];
                frame[0] = "1 0 0";
                frame[1] = "0 0.97772408 -0.20989432";
                frame[2] = "0 0.20989432 0.97772408";
                vector sill = Vector(0, -0.900, -2.580);
                frame[3] = sill - frame[2] * 2.2392221 - frame[1] * 0.016 - body.GetCenterOfMass();
                ramp = body.AddGeom("v22_load",plate,frame,"material/default",m_V22DoorLayer);
                if (ramp < 0)
                    plate.Destroy();
            }
        }
        if (ramp < 0)
        {
            if (!m_V22ContactWarned)
                Print("[LFHeli_V22] Missing ramp contact. Retaining closed geometry.");
            m_V22ContactWarned = true;
            return;
        }
        m_V22DeckShape = ramp;
        if (body.GetGeomInteractionLayer(ramp) != m_V22DoorLayer)
            body.SetGeomInteractionLayer(ramp,m_V22DoorLayer);
        if (layer != PhxInteractionLayers.NOCOLLISION)
            body.SetGeomInteractionLayer(original,PhxInteractionLayers.NOCOLLISION);
    }

    // The selections hold_fill1, hold_fill2... of the Geometry level fill the hold. They are there for
    // the ground that the engine draws for the infected and the AI, which reads that level: with
    // the hold empty it finds floor inside, and whoever stands by the hull is set down on it with
    // the ramp shut. They are not obstacles, so nothing may touch them on either side.
    protected void V22FillContact()
    {
        Physics body = GetPhysics();
        if (!body)
            return;
        int part = 1;
        int shape = body.GetGeom("hold_fill1");
        while (shape >= 0 && body.GetGeomInteractionLayer(shape) != PhxInteractionLayers.NOCOLLISION)
        {
            body.SetGeomInteractionLayer(shape,PhxInteractionLayers.NOCOLLISION);
            part++;
            shape = body.GetGeom("hold_fill" + part.ToString());
        }
    }

    override protected void ApplyDoorAnim()
    {
        super.ApplyDoorAnim();
        if (!IsDoorOpen(1))
            V22Release();
        V22RampContact();
    }

    override void OnUpdate(float dt)
    {
        super.OnUpdate(dt);
        m_V22CheckIn -= dt;
        if (m_V22CheckIn > 0.0)
            return;
        m_V22CheckIn = 0.40;
        if (GetGame().IsServer() && (V22HasLoad() || m_V22Parcel || m_V22ShowTies))
            V22RefreshCargo();
        if (IsDoorOpen(1) || m_V22DeckShape >= 0)
            V22RampContact();
        V22FillContact();
    }

    // Cargo support is a temporary server-side parking constraint, never a
    // change to damage coefficients, health, engine or pilot controls.
    protected bool m_V22Chocked;
    protected float m_V22Settle;

    protected void V22Release()
    {
        m_V22Settle = 0.0;
        if (!m_V22Chocked)
            return;
        Physics body = GetPhysics();
        if (body)
        {
            if (body.GetSimulationState() != SimulationState.SIMULATION)
                body.ChangeSimulationState(SimulationState.SIMULATION);
            dBodyActive(this,ActiveState.ACTIVE);
        }
        m_V22Chocked = false;
#ifdef DIAG
        PrintFormat("[V22BAY] release t=%1 pos=%2",GetGame().GetTickTime(),GetPosition());
#endif
    }

    // The shared flight profile uses one central AGL probe. After a tilted
    // landing the three tyre stations can rest on the runway while the
    // central probe sits just above its sleep threshold. Chocks only.
    protected bool V22FootOnSurface(vector foot)
    {
        vector world = ModelToWorld(foot);
        float gap = world[1] - GetGame().SurfaceY(world[0],world[2]);
        return gap > -0.045 && gap < 0.122;
    }

    protected bool V22GearResting()
    {
        if (IsGroundedForSleep())
            return true;
        if (!m_Tuning || !m_Snap || !GetPhysics() || GetGame().GetTickTime() < m_SleepWarmupUntil)
            return false;
        if (GetVelocity(this).Length() > 0.05 || GetPhysics().GetAngularVelocity().Length() > 0.026)
            return false;
        float agl = m_Snap.ComputeAGL(GetPosition());
        if (agl < 0.0 || agl > 0.10)
            return false;
        return V22FootOnSurface("0 -1.8 6.426") && V22FootOnSurface("-1.526 -1.8 -1.473") && V22FootOnSurface("1.526 -1.8 -1.473");
    }

    protected void V22Chocks(float dt)
    {
        // The core handles authority during entry, ignition and flight. Do
        // not freeze a restored airborne aircraft or change a remote proxy.
        if (!IsDoorOpen(1) || m_State != LFHeliState.PARKED || EngineIsOn() || IsDamageDestroyed() || !GetPhysics() || m_V22DeckShape < 0)
        {
            V22Release();
            return;
        }
        if (IsBodyInteractionActive() || !V22GearResting())
        {
            V22Release();
            return;
        }
        Physics body = GetPhysics();
        // Never catch the hull half way through a turn: grounded only looks at the linear speed.
        if (!m_V22Chocked && (!dBodyIsDynamic(this) || body.IsKinematic() || body.GetAngularVelocity().Length() > 0.026))
        {
            V22Release();
            return;
        }
        if (m_V22DeckShape >= body.GetNumGeoms() || body.GetGeomName(m_V22DeckShape) != "v22_load")
        {
            V22Release();
            return;
        }
        if (body.GetGeomInteractionLayer(m_V22DeckShape) != m_V22DoorLayer)
        {
            V22Release();
            return;
        }
        if (m_V22Chocked)
            return;
        m_V22Settle += Math.Clamp(dt,0.0,0.1);
        if (m_V22Settle < 0.55)
            return;

        // Only this parked hull. It keeps its collision and leaves the simulation. A zero linear
        // factor held the place but not the rotation: a quad leaving the bay turned the hull
        // about its centre of mass and the ground could not push it back out.
        body.ChangeSimulationState(SimulationState.COLLISION);
        if (body.GetSimulationState() != SimulationState.COLLISION)
            return;
        m_V22Chocked = true;
        m_V22Settle = 0.0;
#ifdef DIAG
        PrintFormat("[V22BAY] chocks t=%1 hold=%2 pos=%3 health=%4",GetGame().GetTickTime(),m_V22Chocked,GetPosition(),GetHealth01("","Health"));
#endif
    }

    override void EOnFrame(IEntity other, float timeSlice)
    {
        if (GetGame().IsServer() && (m_V22Chocked || m_V22Settle > 0.0 || IsDoorOpen(1)))
            V22Chocks(timeSlice);
        if (!GetGame().IsServer())
            V22FreeLostRider(timeSlice);
        // EntityEvent.FRAME dispatches the inherited handler separately.
        // On the dedicated build a manual parent call ran LFHeli_Base
        // twice per frame. Leave its sleep and rotor update to the engine.
    }

    // Client of the rider. A teleport out of the running aircraft (an admin tool, a script)
    // moves the player on the server, but the character stays tied to the deck on the machine
    // of that player: it falls under the terrain at hundreds of metres per second, against
    // every correction, until it connects again. Nobody stands on the deck this far from it.
    protected static const float LOST_RIDER_M = 30.0;
    protected static const float LOST_RIDER_STEP_S = 0.3;
    protected static const int LOST_RIDER_STEPS = 12;
    protected float m_V22LostS;
    protected int m_V22LostStep;
    protected bool m_V22LostParented;
    protected bool m_V22LostFrozen;

    protected void V22FreeLostRider(float dt)
    {
        PlayerBase rider = PlayerBase.Cast(GetGame().GetPlayer());
        vector hull[4];
        vector body[4];
        vector place[4];
        vector here;

        if (!rider)
            return;
        if (m_V22LostParented)
        {
            m_V22LostParented = false;
            rider.UnlinkFromLocalSpace();
            SetVelocity(rider, vector.Zero);
            return;
        }
        if (m_V22LostFrozen)
        {
            m_V22LostFrozen = false;
            rider.DisableSimulation(false);
            return;
        }
        here = rider.GetPosition();
        if (rider.PhysicsGetLinkedEntity() != this || vector.Distance(here, GetPosition()) < LOST_RIDER_M)
        {
            if (m_V22LostStep > 0)
                Print("[LFHELI-V22] lost rider free after step " + m_V22LostStep.ToString());
            m_V22LostStep = 0;
            m_V22LostS = 0.0;
            return;
        }

        m_V22LostS = m_V22LostS + dt;
        if (m_V22LostS < LOST_RIDER_STEP_S || m_V22LostStep >= LOST_RIDER_STEPS)
            return;
        m_V22LostS = 0.0;
        Print("[LFHELI-V22] lost rider, step " + m_V22LostStep.ToString() + " y=" + here[1].ToString());
        switch (m_V22LostStep % 4)
        {
        case 0:
            rider.UnlinkFromLocalSpace();
            SetVelocity(rider, vector.Zero);
            break;
        case 1:
            rider.StartCommand_Move();
            break;
        case 2:
            // Through the hierarchy: tied to the aircraft as a child, and released next frame.
            GetTransform(hull);
            rider.GetTransform(body);
            Math3D.MatrixInvMultiply4(hull, body, place);
            rider.LinkToLocalSpaceOf(this, place);
            m_V22LostParented = true;
            break;
        case 3:
            rider.DisableSimulation(true);
            m_V22LostFrozen = true;
            break;
        }
        m_V22LostStep = m_V22LostStep + 1;
    }

    override void OnEngineStart()
    {
        V22Release();
        super.OnEngineStart();
        if (GetGame().IsServer() && !IsFlightActiveState() && V22UnsafeStart())
            GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(V22StopLooseStart,0,false);
    }

    override void EEKilled(Object killer)
    {
        V22Release();
        if (GetGame().IsServer() && V22HasLoad() && V22Unstow(false))
            V22ClearLoad();
        super.EEKilled(killer);
    }


    override bool IsDoorMounted(int idx)
    {
        return idx == 1;
    }

    override int GetSeatDoorIndex(int posIdx)
    {
        if (posIdx >= 0 && posIdx < 10)
            return 1;
        return 0;
    }

    // Visual conversion only. The core retains flight authority and ramp sync.
    override protected void DriveRotorVisual(float timeSlice)
    {
        super.DriveRotorVisual(timeSlice);
        if (timeSlice != timeSlice || timeSlice <= 0.0)
            return;

        float agl = LFHeliHudAGL();
        float speed = LFHeliHudGroundSpeedKmh();
        float demand = 0.0;
        if (agl > 6.0 && speed > 40.0 && m_RotorVisSpin > 0.55)
            demand = Math.Clamp((speed - 40.0) / 110.0, 0.0, 1.0);

        float stepSize = Math.Min(timeSlice, 0.1) * 0.20;
        m_V22Tilt = m_V22Tilt + Math.Clamp(demand - m_V22Tilt, -stepSize, stepSize);
        float clearance = 0.0;
        if (agl > 4.0)
            clearance = Math.Clamp((agl - 4.0) / 12.0, 0.0, 1.0);
        m_V22Tilt = Math.Min(m_V22Tilt, clearance);
        SetAnimationPhase("nacelle_tilt", m_V22Tilt);
    }
    // A shut ramp only parts the cabin from the ground: whoever stands inside reaches every
    // free seat, and the two front seats are also reached from the ground beside their window.
    // CanReachSeatFromDoors decides by the place of the feet, so a free seat passes here.
    // Nobody leaves a troop seat through a shut ramp, and pulling a body out keeps asking for
    // the rear door.
    override bool CrewCanGetThrough(int posIdx)
    {
        if (super.CrewCanGetThrough(posIdx))
            return true;
        Human occupant = CrewMember(posIdx);
        if (!occupant)
            return true;
        return (posIdx == 0 || posIdx == 1) && occupant.IsAlive();
    }

    override bool CanReachSeatFromDoors(string pSeatSelection, vector pFromPos, float pDistance = 1.0)
    {
        if (!IsDoorOpen(1) && !V22OnDeck(pFromPos))
        {
            string access = GetDoorConditionPointFromSelection(pSeatSelection);
            if (access != "lfheli_con_driver" && access != "lfheli_con_codriver")
                return false;
        }
        return super.CanReachSeatFromDoors(pSeatSelection,pFromPos,pDistance);
    }

    // CarScript only checks a horizontal distance. Feet on the deck, between both side walls,
    // from the first troop seat to the instrument panel.
    protected bool V22OnDeck(vector worldPos)
    {
        vector feet = WorldToModel(worldPos);
        return Math.AbsFloat(feet[0]) <= 1.01 && feet[1] >= -1.02 && feet[1] <= -0.56 && feet[2] >= 0.40 && feet[2] <= 6.09;
    }

    // The front seats open into the aircraft. Keep the vehicle alive while
    // the HumanCommandVehicle is handing the occupant to its moving floor.
    bool V22InternalDeckTransfer()
    {
        if (IsRuined() || !EngineIsOn())
            return false;
        if (IsFlightActiveState())
            return true;
        return m_Tuning && LFHeliHudAGL() > m_Tuning.UncrewedRecoveryAglM;
    }

    override void OnDriverExit(Human player)
    {
        if (!V22InternalDeckTransfer())
        {
            super.OnDriverExit(player);
            return;
        }

        // Match LFHeli_Base.OnDriverExit for drivetrain and ownership.
        // Leave momentum to the shared recovery controller. A client hull
        // rebuild here would remove the floor under an unseated occupant.
        m_MirrorRestoreTime = -1000.0;
        ShiftTo(GetNeutralGear());
        if (ForceCommitEnabled())
            dBodyActive(this, ActiveState.ACTIVE);
        if (GetGame().IsServer())
        {
            InvalidateAuthChannel();
            SetSynchDirty();
            if (ForceCommitEnabled())
                ForceCorrection();
        }
    }
}

modded class ActionGetOutTransport
{
    override void ProcessGetOutTransportActionData(Transport veh, GetOutTransportActionData got_action_data)
    {
        super.ProcessGetOutTransportActionData(veh, got_action_data);
        LFHeli_V22 aircraft = LFHeli_V22.Cast(veh);
        if (!aircraft || !got_action_data || !got_action_data.m_Player || !aircraft.V22InternalDeckTransfer())
            return;
        int seat = aircraft.CrewMemberIndex(got_action_data.m_Player);
        if (seat != 0 && seat != 1)
            return;

        // Both peers use the aisle transfer, including above the car jump
        // threshold. The server verifies seat and flight state independently.
        got_action_data.m_WasJumpingOut = false;
        got_action_data.m_WasJumpingOutAnim = false;
    }
}

class ActionLFV22Secure : ActionInteractBase
{
    void ActionLFV22Secure()
    {
        m_Text = "Asegurar quad";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTCursorNoRuinCheck(UAMaxDistances.DEFAULT);
    }

    override bool HasTarget()
    {
        return true;
    }

    bool V22Fastening()
    {
        return true;
    }

    // Either point at the quad or use the floor of its berth. The latter
    // stays targetable even while the quad has no collision world entry.
    protected LFHeli_V22 V22Target(PlayerBase player, ActionTarget target)
    {
        if (!player || !target || player.GetCommand_Vehicle())
            return null;
        Object hit = target.GetObject();
        if (!hit)
            return null;
        LFHeli_V22 heli = LFHeli_V22.Cast(hit);
        if (heli)
            return heli;
        if (!hit.IsKindOf("LFQuad_base"))
            return null;
        heli = LFHeli_V22.Cast(hit.GetParent());
        if (heli || !V22Fastening())
            return heli;
        heli = LFHeli_V22.Cast(player.PhysicsGetFloorEntity());
        if (heli)
            return heli;
        return LFHeli_V22.Cast(player.PhysicsGetLinkedEntity());
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFHeli_V22 heli = V22Target(player,target);
        return heli && heli.V22MayChangeCargo(player,target.GetObject(),V22Fastening());
    }

    override void OnExecuteServer(ActionData action_data)
    {
        if (!action_data || !GetGame().IsServer())
            return;
        LFHeli_V22 heli = V22Target(action_data.m_Player,action_data.m_Target);
        if (heli)
            heli.V22ChangeCargo(action_data.m_Player,action_data.m_Target.GetObject(),V22Fastening());
    }
}

class ActionLFV22Release : ActionLFV22Secure
{
    void ActionLFV22Release()
    {
        m_Text = "Soltar quad";
    }

    override bool V22Fastening()
    {
        return false;
    }
}

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFV22Secure);
        actions.Insert(ActionLFV22Release);
    }
}

modded class PlayerBase
{
    override void SetActions(out TInputActionMap InputActionMap)
    {
        super.SetActions(InputActionMap);
        AddAction(ActionLFV22Secure,InputActionMap);
        AddAction(ActionLFV22Release,InputActionMap);
    }
}

modded class ActionGetInTransport
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (target && target.GetObject() && LFHeli_V22.Cast(target.GetObject().GetParent()) && target.GetObject().IsKindOf("LFQuad_base"))
            return false;
        return super.ActionCondition(player,target,item);
    }
}

modded class ActionPushCar
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (target && target.GetObject() && LFHeli_V22.Cast(target.GetObject().GetParent()) && target.GetObject().IsKindOf("LFQuad_base"))
            return false;
        return super.ActionCondition(player,target,item);
    }
}

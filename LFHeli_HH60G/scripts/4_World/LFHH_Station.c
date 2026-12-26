// A station lives on the aircraft. Reconnecting cannot reset its heat or cadence.
// Only the current seat holder can create an active session. One accepted command
// can consume at most one round. The server never schedules a future shot.
class LFHH_Station
{
    protected LFHeli_HH60G_Armed m_Air;
    protected int m_Seat;
    protected PlayerBase m_Operator;
    protected int m_Epoch;
    protected int m_Last;
    protected float m_NextHello;
    protected float m_NextAction;
    protected float m_NextShot;
    protected float m_NextTrigger;
    protected float m_Seen;
    protected float m_LastShot;
    protected float m_CoolUntil;
    protected int m_Burst;
    protected bool m_Armed;
    protected bool m_Held;
    protected bool m_MustLift;
    protected int m_Yaw;
    protected int m_Pitch;
    protected ref ScriptRPC m_Reply = new ScriptRPC;
    protected ref ScriptRPC m_Flash = new ScriptRPC;
    protected ref RaycastRVParams m_Param;
    protected ref array<ref RaycastRVResult> m_Hits = new array<ref RaycastRVResult>;

    void LFHH_Station(LFHeli_HH60G_Armed air, int seat)
    {
        m_Air = air;
        m_Seat = seat;
        m_Param = new RaycastRVParams(vector.Zero, vector.Zero, air);
        m_Param.sorted = true;
        m_Param.type = ObjIntersectFire;
        m_Param.flags = CollisionFlags.NEARESTCONTACT;
    }

    protected bool Valid(PlayerBase gunner)
    {
        if (!m_Air || m_Air.IsRuined() || !gunner || !gunner.IsAlive() || gunner.IsUnconscious())
            return false;
        if (!gunner.GetIdentity() || LFHH_Mount.SeatOf(m_Air, gunner) != m_Seat)
            return false;
        return gunner.GetHealth("", "Shock") > PlayerConstants.UNCONSCIOUS_THRESHOLD;
    }

    protected void Disarm()
    {
        m_Armed = false;
        m_Held = false;
        m_MustLift = false;
    }

    // The gun stays where the gunner points it, also with a menu open, until the seat is empty.
    protected void Rest()
    {
        if ((!m_Yaw && !m_Pitch) || !m_Air || m_Air.CrewMember(m_Seat))
            return;
        m_Yaw = 0;
        m_Pitch = 0;
        m_Air.LFHH_SetAim(m_Seat, 0, 0);
    }

    void Clear()
    {
        Disarm();
        m_Last = 0;
        m_Epoch = 0;
        m_Operator = null;
    }

    void Check(float now)
    {
        if (m_Epoch && (now > m_Seen + 1.65 || !Valid(m_Operator)))
            Clear();
        if (!m_Epoch)
            Rest();
        if (m_Held && now > m_Seen + 0.35)
        {
            m_Held = false;
            m_MustLift = true;
        }
    }

    protected void Reply(PlayerIdentity receiver, int state)
    {
        Ammunition_Base pile;
        int available = LFHH_Feed.Available(m_Air, m_Seat, pile);
        m_Reply.Reset();
        m_Reply.Write(m_Seat);
        m_Reply.Write(m_Epoch);
        m_Reply.Write(m_Last);
        m_Reply.Write(m_Armed);
        m_Reply.Write(state);
        m_Reply.Write(available);
        m_Reply.Send(m_Air, LFHH_Mount.STATUS, true, receiver);
    }

    protected RaycastRVResult First(vector origin, vector dest)
    {
        m_Hits.Clear();
        m_Param.begPos = origin;
        m_Param.endPos = dest;
        if (!DayZPhysics.RaycastRVProxy(m_Param, m_Hits) || m_Hits.Count() == 0)
            return null;
        return m_Hits[0];
    }

    protected bool Eligible(PlayerBase gunner, RaycastRVResult contact)
    {
        if (!contact || !contact.obj || contact.obj == m_Air || contact.obj == gunner || contact.parent == m_Air || contact.parent == gunner)
            return false;
        Object target = contact.obj;
        if (!target.IsAlive() || !target.GetAllowDamage())
            return false;
        PlayerBase other = PlayerBase.Cast(target);
        if (other)
        {
            if (m_Air.CrewMemberIndex(other) >= 0)
                return false;
        }
        else if (!ZombieBase.Cast(target) && !Transport.Cast(target))
        {
            if (!CarDoor.Cast(target) && !CarWheel.Cast(target))
                return false;
            EntityAI part = EntityAI.Cast(target);
            Transport vehicle = Transport.Cast(part.GetHierarchyParent());
            if (!vehicle || vehicle == m_Air || !vehicle.IsAlive() || !vehicle.GetAllowDamage())
                return false;
            if (!m_Air.LFHH_Allows(gunner, vehicle, contact.pos))
                return false;
        }
        return m_Air.LFHH_Allows(gunner, target, contact.pos);
    }

    protected int Fire(PlayerBase gunner, float now)
    {
        if (now < m_CoolUntil)
            return LFHH_Mount.COOL;
        if (now < m_NextShot)
            return LFHH_Mount.READY;
        vector tip, axis, pivot;
        if (!LFHH_Mount.Solve(m_Air, m_Seat, m_Yaw, m_Pitch, tip, axis, pivot))
            return LFHH_Mount.FAULT;
        vector origin = m_Air.ModelToWorld(tip);
        if (!m_Air.LFHH_Allows(gunner, m_Air, origin))
            return LFHH_Mount.BLOCKED;
        // A wall between the pintle and muzzle must not let a long barrel fire through it.
        if (First(m_Air.ModelToWorld(pivot), origin))
            return LFHH_Mount.BLOCKED;
        if (!LFHH_Feed.TakeOne(m_Air, m_Seat))
            return LFHH_Mount.EMPTY;
        m_NextShot = now + 0.09;
        if (now - m_LastShot > 0.65)
            m_Burst = 0;
        m_LastShot = now;
        m_Burst++;
        if (m_Burst >= 15)
        {
            m_CoolUntil = now + 2.4;
            m_MustLift = true;
            m_Held = false;
        }
        RaycastRVResult hit = First(origin, m_Air.ModelToWorld(tip + axis * LFHH_Mount.REACH));
        if (Eligible(gunner, hit))
        {
            string zone;
            if (hit.component >= 0)
                zone = hit.obj.GetDamageZoneNameByComponentIndex(hit.component);
            vector impactPos = hit.obj.WorldToModel(hit.pos);
            hit.obj.ProcessDirectDamage(DamageType.FIRE_ARM, gunner, zone, "Bullet_308Win", impactPos, 1.0);
        }
        m_Flash.Reset();
        m_Flash.Write(m_Seat);
        m_Flash.Write(m_Yaw);
        m_Flash.Write(m_Pitch);
        m_Flash.Send(m_Air, LFHH_Mount.SHOT, false, null);
        if (now < m_CoolUntil)
            return LFHH_Mount.COOL;
        return LFHH_Mount.FIRED;
    }

    void Receive(PlayerIdentity sender, PlayerBase gunner, ParamsReadContext ctx)
    {
        if (!GetGame().IsDedicatedServer() || !sender || !Valid(gunner))
            return;
        if (gunner.GetIdentity().GetId() != sender.GetId())
            return;
        int epoch, serial, op, yaw, pitch;
        if (!ctx.Read(epoch))
            return;
        if (!ctx.Read(serial))
            return;
        if (!ctx.Read(op))
            return;
        if (!ctx.Read(yaw))
            return;
        if (!ctx.Read(pitch))
            return;
        if (op < LFHH_Mount.HELLO || op > LFHH_Mount.SAFE || !LFHH_Mount.InArc(m_Seat, yaw, pitch))
            return;
        float now = GetGame().GetTickTime();
        Check(now);
        if (op == LFHH_Mount.HELLO)
        {
            if (epoch != 0 || serial != 1 || yaw != 0 || pitch != 0 || now < m_NextHello)
                return;
            m_NextHello = now + 0.5;
            Clear();
            m_Epoch = Math.RandomInt(1, 2000000000);
            m_Operator = gunner;
            m_Last = serial;
            m_Seen = now;
            Reply(sender, LFHH_Mount.READY);
            return;
        }
        if (!m_Epoch || m_Epoch != epoch || m_Operator != gunner || serial <= m_Last || serial - m_Last > 64)
            return;
        m_Last = serial;
        if (op == LFHH_Mount.SAFE)
        {
            Clear();
            return;
        }
        if (op == LFHH_Mount.RELEASE)
        {
            m_Held = false;
            m_MustLift = false;
            return;
        }
        // The client repeats it until the answer comes, so it never switches the gun off.
        if (op == LFHH_Mount.ARM)
        {
            m_Seen = now;
            m_Armed = true;
            Reply(sender, LFHH_Mount.READY);
            return;
        }
        if (op == LFHH_Mount.TRACK)
        {
            if (now < m_NextAction)
                return;
            m_NextAction = now + 0.05;
            m_Seen = now;
            if (m_Held)
            {
                m_Held = false;
                m_MustLift = true;
            }
            if (m_Armed)
            {
                m_Yaw = yaw;
                m_Pitch = pitch;
                m_Air.LFHH_SetAim(m_Seat, yaw, pitch);
            }
            int state = LFHH_Mount.READY;
            if (now < m_CoolUntil)
                state = LFHH_Mount.COOL;
            Reply(sender, state);
            return;
        }
        if (!m_Armed || m_MustLift || (op == LFHH_Mount.HOLD && !m_Held) || (op == LFHH_Mount.PRESS && m_Held))
            return;
        if (now < m_NextTrigger || (now < m_NextShot && op == LFHH_Mount.HOLD))
            return;
        m_NextTrigger = now + 0.045;
        m_Seen = now;
        m_Held = true;
        m_Yaw = yaw;
        m_Pitch = pitch;
        m_Air.LFHH_SetAim(m_Seat, yaw, pitch);
        int result = Fire(gunner, now);
        if (result != LFHH_Mount.FIRED && result != LFHH_Mount.READY)
        {
            m_MustLift = true;
            m_Held = false;
        }
        Reply(sender, result);
    }
}

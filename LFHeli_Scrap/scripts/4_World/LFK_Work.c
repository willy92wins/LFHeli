// Server-only world queries. Never trust a client hit, direction, or inventory address.
class LFK_Work
{
    LFHeli_Scrap m_Airframe;
    protected ref RaycastRVParams m_Trace;
    protected ref array<ref RaycastRVResult> m_Hits = new array<ref RaycastRVResult>;
    protected ref array<Object> m_Local = new array<Object>;
    protected ref array<CargoBase> m_Proxies = new array<CargoBase>;
    protected ref InventoryLocation m_Loc = new InventoryLocation;
    protected ref array<Object> m_Affected = new array<Object>;
    protected ref array<Slot> m_Watered = new array<Slot>;
    protected vector m_PassAt;
    protected float m_PassTime;
    protected bool m_Right;
    float m_Length;
    int m_Port;
    int m_Count;
    int m_Billed;
    int m_Recovered;

    void LFK_Work(LFHeli_Scrap heli)
    {
        m_Airframe = heli;
        m_Trace = new RaycastRVParams(vector.Zero, vector.Zero, heli);
        m_Trace.sorted = true;
        m_Trace.type = ObjIntersectFire;
        m_Trace.flags = CollisionFlags.NEARESTCONTACT;
    }

    protected bool Axis(string pointName, out vector start, out vector direction)
    {
        if (!m_Airframe.MemoryPointExists(pointName) || !m_Airframe.MemoryPointExists(pointName + "_dir"))
            return false;
        start = m_Airframe.ModelToWorld(m_Airframe.GetMemoryPointPos(pointName));
        direction = m_Airframe.ModelToWorld(m_Airframe.GetMemoryPointPos(pointName + "_dir")) - start;
        if (direction.Length() < 0.1 || direction.Length() > 0.25)
            return false;
        direction.Normalize();
        return true;
    }

    protected RaycastRVResult First(vector origin, vector dest)
    {
        m_Hits.Clear();
        m_Trace.begPos = origin;
        m_Trace.endPos = dest;
        if (!DayZPhysics.RaycastRVProxy(m_Trace, m_Hits) || m_Hits.Count() == 0)
            return null;
        return m_Hits[0];
    }

    protected bool Visible(vector origin, vector targetPos, Object expected)
    {
        RaycastRVResult hit = First(origin, targetPos);
        if (!hit)
            return true;
        if (hit.obj == expected || hit.parent == expected)
            return true;
        return !hit.obj && vector.DistanceSq(hit.pos, targetPos) < 0.0025;
    }

    protected void Near(vector p, float radius)
    {
        m_Local.Clear();
        m_Proxies.Clear();
        GetGame().GetObjectsAtPosition3D(p, radius, m_Local, m_Proxies);
    }

    protected bool Loose(ItemBase obj)
    {
        if (!obj || obj.IsRuined() || obj.IsHologram() || obj.IsBeingPlaced() || !obj.IsTakeable() || obj.GetHierarchyParent())
            return false;
        string typeNameExact = obj.GetType();
        if (typeNameExact != "MetalWire" && typeNameExact != "Nail" && typeNameExact != "Pliers")
            return false;
        if (!obj.GetInventory().GetCurrentInventoryLocation(m_Loc) || m_Loc.GetType() != InventoryLocationType.GROUND)
            return false;
        return !obj.GetInventory().IsInventoryLocked() && GameInventory.LocationCanRemoveEntity(m_Loc);
    }

    protected int Recover(LFK_Module kit, PlayerBase pilot, float now)
    {
        vector disk, axis;
        if (!Axis("lfk_mag", disk, axis) || axis[1] > -0.75)
            return 5;
        float gap = disk[1] - GetGame().SurfaceY(disk[0], disk[2]);
        if (gap < 0.20 || gap > 3.0 || GetVelocity(m_Airframe).Length() > 2.0)
            return 4;
        kit.m_LFKReadyAt = now + 1.5;
        Near(disk + axis * 1.5, 2.4);
        ItemBase chosen;
        float best = 1.00001;
        int closestId;
        int limit = Math.Min(96, m_Local.Count());
        for (int i = 0; i < limit; i++)
        {
            ItemBase candidate = ItemBase.Cast(m_Local[i]);
            if (!Loose(candidate))
                continue;
            vector delta = candidate.GetPosition() - disk;
            float along = vector.Dot(delta, axis);
            float offset = vector.DistanceSq(delta, axis * along);
            if (along < 0.05 || along > 3.0 || offset > 1 || offset > best)
                continue;
            if (chosen && offset == best && candidate.GetID() >= closestId)
                continue;
            if (!m_Airframe.LFKAllows(pilot, candidate, candidate.GetPosition(), 1))
                continue;
            chosen = candidate;
            best = offset;
            closestId = candidate.GetID();
        }
        if (!chosen || !Loose(chosen) || !Visible(disk, chosen.GetPosition(), chosen))
            return 6;
        if (!m_Airframe.ServerTakeEntityToTargetCargo(m_Airframe, chosen))
            return 7;
        if (!chosen || chosen.GetHierarchyParent() != m_Airframe)
            return 8;
        if (chosen.GetType() == "Pliers")
            m_Recovered = 1;
        else if (chosen.GetType() == "MetalWire")
            m_Recovered = 2;
        else if (chosen.GetType() == "Nail")
            m_Recovered = 3;
        m_Count = 1;
        return 1;
    }

    protected int Water(LFK_Module kit, PlayerBase pilot, float now)
    {
        vector l, r, downL, downR;
        if (!Axis("lfk_crop_l", l, downL) || !Axis("lfk_crop_r", r, downR))
            return 5;
        vector mid = (l + r) * 0.5;
        float height = mid[1] - GetGame().SurfaceY(mid[0], mid[2]);
        if (height < 0.20 || height > 7 || downL[1] > -0.75 || GetVelocity(m_Airframe).Length() > 10)
            return 4;
        int dose = Math.Min(600, Math.Floor(kit.GetQuantity()));
        if (!kit.LFKDebit(dose))
            return 2;
        m_Billed = dose;
        m_Length = height;
        vector across = r - l;
        float width = across.Length();
        across.Normalize();
        vector ground = mid + downL * height;
        if (m_Watered.Count() == 0 || (vector.DistanceSq(ground, m_PassAt) > 36 && now - m_PassTime > 1.0))
        {
            m_Watered.Clear();
            m_PassAt = ground;
            m_PassTime = now;
        }
        Near(ground, 6);
        int limit = Math.Min(m_Local.Count(), 96);
        int looked;
        for (int i = 0; i < limit && dose > 0 && looked < 48; i++)
        {
            GardenBase plot = GardenBase.Cast(m_Local[i]);
            if (!plot || plot.GetType() != "GardenPlot" || plot.IsHologram() || plot.GetHierarchyParent())
                continue;
            int nSlots = plot.GetSlots().Count();
            for (int j = 0; j < nSlots && dose > 0 && looked < 48; j++)
            {
                looked++;
                Slot slot = plot.GetSlotByIndex(j);
                if (!slot || !slot.NeedsWater() || m_Watered.Find(slot) >= 0)
                    continue;
                vector position = plot.GetSlotPosition(j);
                float span = vector.Dot(position - l, across);
                if (span < 0 || span > width)
                    continue;
                vector nozzle = l + across * span;
                float depth = vector.Dot(position - nozzle, downL);
                if (depth <= 0.1 || depth > 7.25 || vector.DistanceSq(nozzle + downL * depth, position) > 1.44)
                    continue;
                if (!Visible(nozzle, position, plot) || !m_Airframe.LFKAllows(pilot, plot, position, 2))
                    continue;
                int give = Math.Min(dose, slot.GetWaterUsage() - slot.GetWater());
                if (give <= 0 || m_Watered.Count() >= 48)
                    continue;
                slot.GiveWater(give);
                dose -= give;
                m_Watered.Insert(slot);
                m_Count++;
            }
        }
        return 1;
    }

    // Keep an attached door or wheel as the point of damage. Multiple rays hitting
    // separate parts of the same vehicle still account for only one hit per pulse.
    protected Object HitOwner(PlayerBase pilot, RaycastRVResult contact)
    {
        if (!contact || !contact.obj || contact.parent == m_Airframe || contact.parent == pilot)
            return null;
        Object target = contact.obj;
        if (target == m_Airframe || target == pilot)
            return null;
        PlayerBase survivor = PlayerBase.Cast(target);
        if (survivor)
        {
            if (m_Airframe.CrewMemberIndex(survivor) >= 0)
                return null;
            return survivor;
        }
        if (ZombieBase.Cast(target) || Transport.Cast(target))
            return target;
        if (!CarDoor.Cast(target) && !CarWheel.Cast(target))
            return null;
        EntityAI part = EntityAI.Cast(target);
        Transport vehicle = Transport.Cast(part.GetHierarchyParent());
        if (!vehicle || vehicle == m_Airframe || !vehicle.IsAlive() || !vehicle.GetAllowDamage())
            return null;
        return vehicle;
    }

    protected void ApplyHit(PlayerBase pilot, RaycastRVResult contact, int mode)
    {
        if (!pilot || !m_Airframe || (mode != 3 && mode != 4))
            return;
        Object owner = HitOwner(pilot, contact);
        if (!owner || m_Affected.Find(owner) >= 0)
            return;
        if (!contact.obj.IsAlive() || !contact.obj.GetAllowDamage() || !m_Airframe.LFKAllows(pilot, owner, contact.pos, mode))
            return;
        Object target = contact.obj;
        if (target != owner && !m_Airframe.LFKAllows(pilot, target, contact.pos, mode))
            return;
        m_Affected.Insert(owner);
        string zone;
        if (contact.component >= 0)
            zone = target.GetDamageZoneNameByComponentIndex(contact.component);
        vector where = target.WorldToModel(contact.pos);
        if (mode == 3)
            target.ProcessDirectDamage(DamageType.FIRE_ARM, pilot, zone, "Bullet_556x45", where, 1.0);
        else
            target.ProcessDirectDamage(DamageType.CUSTOM, pilot, "", "FireDamage", where, 2.0);
        m_Count++;
    }

    protected int Side(LFK_Module kit, PlayerBase pilot)
    {
        string point = "lfk_mg_l";
        if (m_Right)
            point = "lfk_mg_r";
        vector muzzle, axis;
        if (!Axis(point, muzzle, axis))
            return 5;
        if (!kit.LFKDebit(1))
            return 2;
        m_Billed = 1;
        if (m_Right)
            m_Port = 1;
        m_Right = !m_Right;
        m_Length = 110;
        RaycastRVResult impact = First(muzzle, muzzle + axis * m_Length);
        if (impact)
        {
            m_Length = vector.Distance(muzzle, impact.pos);
            ApplyHit(pilot, impact, 3);
        }
        return 1;
    }

    protected int Flame(LFK_Module kit, PlayerBase pilot)
    {
        vector tip, axis;
        if (!Axis("lfk_ft", tip, axis))
            return 5;
        if (!kit.LFKDebit(80))
            return 2;
        m_Billed = 80;
        // The middle obstruction also caps the lateral fan. A single target may span several rays.
        m_Length = 6;
        RaycastRVResult contact = First(tip, tip + axis * m_Length);
        if (contact)
        {
            m_Length = vector.Distance(tip, contact.pos);
            ApplyHit(pilot, contact, 4);
        }
        vector across = m_Airframe.ModelToWorld("1 0 0") - m_Airframe.ModelToWorld(vector.Zero);
        vector up = m_Airframe.ModelToWorld("0 1 0") - m_Airframe.ModelToWorld(vector.Zero);
        for (int i = 0; i < 6; i++)
        {
            vector spread;
            switch (i)
            {
                case 0: spread = across * 0.13; break;
                case 1: spread = across * -0.13; break;
                case 2: spread = up * 0.10; break;
                case 3: spread = up * -0.10; break;
                case 4: spread = across * 0.07 - up * 0.06; break;
                case 5: spread = across * -0.07 - up * 0.06; break;
            }
            vector ray = axis + spread;
            ray.Normalize();
            contact = First(tip, tip + ray * m_Length);
            ApplyHit(pilot, contact, 4);
        }
        return 1;
    }

    int Pulse(PlayerBase pilot, int mode, float now)
    {
        m_Length = 0;
        m_Port = 0;
        m_Count = 0;
        m_Billed = 0;
        m_Recovered = 0;
        m_Affected.Clear();
        if (!GetGame().IsDedicatedServer() || !m_Airframe || !pilot || !pilot.IsAlive() || pilot.IsUnconscious())
            return 9;
        if (m_Airframe.CrewMember(0) != pilot || !m_Airframe.LFKFlying())
            return 4;
        LFK_Module kit = LFKParts.Part(m_Airframe, mode);
        if (!kit || kit.IsRuined() || kit.GetHierarchyParent() != m_Airframe)
            return 3;
        if (now < kit.m_LFKReadyAt)
            return 10;
        if (!m_Airframe.LFKAllows(pilot, m_Airframe, m_Airframe.GetPosition(), mode))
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

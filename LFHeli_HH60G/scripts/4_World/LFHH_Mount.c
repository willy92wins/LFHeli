// HH-60G door station. All coordinates here are DayZ model space, in metres.
// The shell carries three unanimated sockets per side and two moving witnesses.
class LFHH_Mount
{
    static const int INPUT = 0x4C481901;
    static const int STATUS = 0x4C481902;
    static const int SHOT = 0x4C481903;
    static const int HELLO = 0;
    static const int TOGGLE = 1;
    static const int TRACK = 2;
    static const int PRESS = 3;
    static const int HOLD = 4;
    static const int RELEASE = 5;
    static const int SAFE = 6;
    static const int READY = 0;
    static const int FIRED = 1;
    static const int EMPTY = 2;
    static const int COOL = 3;
    static const int BLOCKED = 4;
    static const int FAULT = 5;

    static bool InArc(int yaw, int pitch)
    {
        return yaw >= -360 && yaw <= 360 && pitch >= -300 && pitch <= 120;
    }

    // Packed angles are tenths of a degree. Left and right have opposite
    // elevations in model.cfg. The yaw axis carries the entire pitch pivot.
    static bool Solve(LFHeli_HH60G_Armed air, int seat, int yaw, int pitch, out vector localTip, out vector localDir, out vector localPivot)
    {
        if (!air || (seat != 2 && seat != 3) || !InArc(yaw, pitch))
            return false;
        string stem = "ph_l_";
        float side = -1;
        if (seat == 3)
        {
            stem = "ph_r_";
            side = 1;
        }
        if (!air.MemoryPointExists(stem + "base") || !air.MemoryPointExists(stem + "pivot") || !air.MemoryPointExists(stem + "tip"))
            return false;
        vector basePos = air.GetMemoryPointPos(stem + "base");
        vector pivot = air.GetMemoryPointPos(stem + "pivot");
        vector tip = air.GetMemoryPointPos(stem + "tip");
        vector offset = tip - pivot;
        if (side * pivot[0] < 1.6 || side * offset[0] < 0.9 || offset.Length() > 1.2)
            return false;
        float heading = yaw * 0.1 * Math.DEG2RAD;
        float elevation = pitch * 0.1 * Math.DEG2RAD;
        float c = Math.Cos(heading);
        float s = Math.Sin(heading);
        float ce = Math.Cos(elevation);
        float se = Math.Sin(elevation);
        vector around = pivot - basePos;
        localPivot = basePos + Vector(c * around[0] + s * around[2], around[1], c * around[2] - s * around[0]);
        float x = ce * offset[0] - side * se * offset[1];
        float y = side * se * offset[0] + ce * offset[1];
        localTip = localPivot + Vector(c * x + s * offset[2], y, c * offset[2] - s * x);
        localDir = Vector(side * ce * c, se, -side * ce * s);
        return localTip[0] * side > 2.2;
    }

    static int SeatOf(LFHeli_HH60G_Armed air, PlayerBase person)
    {
        if (!air || !person || air.CrewSize() < 4)
            return -1;
        if (air.CrewMember(2) == person)
            return 2;
        if (air.CrewMember(3) == person)
            return 3;
        return -1;
    }
}

class LFHH_Feed
{
    // Only loose rounds placed directly in the helicopter's cargo are shared.
    // Magazine state uses ordinary inventory persistence. Protected containers,
    // a gunner's pockets and boxes inside cargo are never descended into.
    static int Available(LFHeli_HH60G_Armed air, out Ammo_308Win first)
    {
        first = null;
        if (!air || !air.GetInventory() || air.GetInventory().IsInventoryLocked())
            return 0;
        CargoBase cargo = air.GetInventory().GetCargo();
        if (!cargo)
            return 0;
        int count = 0;
        for (int i = 0; i < cargo.GetItemCount(); i++)
        {
            Ammo_308Win pile = Ammo_308Win.Cast(cargo.GetItem(i));
            if (!pile || pile.IsRuined() || pile.GetHierarchyParent() != air || pile.GetAmmoCount() <= 0)
                continue;
            if (pile.GetInventory().IsInventoryLocked() || GameInventory.HasInventoryReservation(pile, null))
                continue;
            if (!first)
                first = pile;
            count += pile.GetAmmoCount();
        }
        return count;
    }

    static bool TakeOne(LFHeli_HH60G_Armed air)
    {
        if (!GetGame().IsDedicatedServer())
            return false;
        Ammo_308Win pile;
        if (Available(air, pile) < 1 || !pile)
            return false;
        int before = pile.GetAmmoCount();
        if (before < 1 || pile.GetHierarchyParent() != air)
            return false;
        pile.ServerSetAmmoCount(before - 1);
        if (pile.GetAmmoCount() != before - 1)
        {
            pile.ServerSetAmmoCount(before);
            return false;
        }
        if (before == 1)
            GetGame().ObjectDelete(pile);
        return true;
    }
}

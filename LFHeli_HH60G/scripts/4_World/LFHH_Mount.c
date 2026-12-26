// HH-60G door station. All coordinates here are DayZ model space, in metres.
// Each gun turns, whole, about one point over the sill of its window: the pivot. The shell carries
// three sockets a side: one below the pivot, the pivot itself and the muzzle of the gun at rest.
class LFHH_Mount
{
    static const int INPUT = 0x4C481901;
    static const int STATUS = 0x4C481902;
    static const int SHOT = 0x4C481903;
    static const int HELLO = 0;
    static const int ARM = 1;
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

    // Travel in degrees, the same for both guns.
    static const float SIDEWAYS = 57.0;
    static const float LOWEST = -60.0;
    static const float HIGHEST = 28.0;

    // Tenths of a degree from one end to the other of the animations of model.cfg.
    static const float YAW_SPAN = 1200.0;
    static const float PITCH_SPAN = 1300.0;

    // Look of the body, in degrees, at the ends of the travel: the frames of lfhh_gunner_look.anm.
    static const float LOOK_ACROSS = 90.0;
    static const float LOOK_UP = 85.0;

    static const float REACH = 240.0;       // m, where a round stops counting
    static const float EYE_ABOVE = 0.215;   // m, line of the sight over the pivot
    static const float EYE_BEHIND = 0.5435; // m, eye of the gunner behind the pivot

    static string Stem(int seat)
    {
        if (seat == 2)
            return "ph_l_";
        return "ph_r_";
    }

    // Side of the hull: 1 right, -1 left.
    static float Side(int seat)
    {
        if (seat == 2)
            return -1;
        return 1;
    }

    // Angles in tenths of a degree.
    static bool InArc(int seat, int yaw, int pitch)
    {
        if (Math.AbsInt(yaw) > 10.0 * SIDEWAYS)
            return false;
        return pitch >= 10.0 * LOWEST && pitch <= 10.0 * HIGHEST;
    }

    // Axes of a gun in model space, angles in degrees. With both at zero it points straight out.
    static void Axes(int seat, float yaw, float pitch, out vector aside, out vector above, out vector ahead)
    {
        float side = Side(seat);
        float c = Math.Cos(yaw * Math.DEG2RAD);
        float s = Math.Sin(yaw * Math.DEG2RAD);
        float ce = Math.Cos(pitch * Math.DEG2RAD);
        float se = Math.Sin(pitch * Math.DEG2RAD);
        ahead = Vector(side * ce * c, se, -side * ce * s);
        above = Vector(-side * se * c, ce, side * se * s);
        aside = Vector(-side * s, 0, -side * c);
    }

    // Muzzle, direction and pivot of a gun. Packed angles are tenths of a degree.
    static bool Solve(LFHeli_HH60G_Armed air, int seat, int yaw, int pitch, out vector localTip, out vector localDir, out vector localPivot)
    {
        if (!air || (seat != 2 && seat != 3) || !InArc(seat, yaw, pitch))
            return false;
        string stem = Stem(seat);
        float side = Side(seat);
        if (!air.MemoryPointExists(stem + "pivot") || !air.MemoryPointExists(stem + "tip"))
            return false;
        localPivot = air.GetMemoryPointPos(stem + "pivot");
        vector offset = air.GetMemoryPointPos(stem + "tip") - localPivot;
        if (side * localPivot[0] < 1.1 || side * offset[0] < 0.7 || offset.Length() > 1.2)
            return false;
        vector aside, above;
        Axes(seat, yaw * 0.1, pitch * 0.1, aside, above, localDir);
        localTip = localPivot + localDir * (side * offset[0]) + above * offset[1] - aside * (side * offset[2]);
        return localTip[0] * side > 1.3;
    }

    // Angles in degrees that point the gun of a seat along a direction of the model.
    static void Aim(int seat, vector look, out float yaw, out float pitch)
    {
        float side = Side(seat);
        yaw = Math.Clamp(Math.Atan2(-side * look[2], side * look[0]) * Math.RAD2DEG, -SIDEWAYS, SIDEWAYS);
        pitch = Math.Clamp(Math.Asin(Math.Clamp(look[1], -1.0, 1.0)) * Math.RAD2DEG, LOWEST, HIGHEST);
    }

    // Look of the body that puts the hands on a gun turned to these angles.
    static float LookAcross(float yaw)
    {
        return LOOK_ACROSS * yaw / SIDEWAYS;
    }

    static float LookUp(float pitch)
    {
        if (pitch < 0)
            return -LOOK_UP * pitch / LOWEST;
        return LOOK_UP * pitch / HIGHEST;
    }

    // Model space of a place that goes with a gun. The place is in metres from the pivot: to the right
    // of the barrel, over it and ahead along it.
    static bool Along(LFHeli_HH60G_Armed air, int seat, float yaw, float pitch, vector place, out vector point)
    {
        string name = Stem(seat) + "pivot";
        if (!air || !air.MemoryPointExists(name))
            return false;
        vector aside, above, ahead;
        Axes(seat, yaw, pitch, aside, above, ahead);
        point = air.GetMemoryPointPos(name) + aside * place[0] + above * place[1] + ahead * place[2];
        return true;
    }

    // Eye of the gunner, always at the same place behind the sight.
    static bool Eye(LFHeli_HH60G_Armed air, int seat, float yaw, float pitch, out vector eye)
    {
        return Along(air, seat, yaw, pitch, Vector(0, EYE_ABOVE, -EYE_BEHIND), eye);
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

#ifdef DIAG
// Exercise of a door gun without a hand on the mouse, for the diagnostic executable only. It sweeps
// the view of the gunner over the travel of the gun and holds the trigger, and the camera writes ten
// lines a second meanwhile. Keys 166 (aim of the game), 167 (view alone) and 168 (trigger).
class LFHH_Drill
{
    static const float LENGTH = 27.0;       // s, a whole sweep
    static const float BURST = 4.0;         // s, the trigger down
    static const float TICK = 30.0;         // simulation steps of the body in a second
    protected static float s_Left;
    protected static float s_Fire;
    protected static bool s_Alone;
    protected static float s_Across;        // degrees a second
    protected static float s_Up;

    static bool Sweeps()
    {
        return s_Left > 0;
    }

    static bool Fires()
    {
        return s_Fire > 0;
    }

    // Seconds between two lines of the camera.
    static float Pace()
    {
        if (s_Left > 0 || s_Fire > 0)
            return 0.1;
        return 2.0;
    }

    // Radians that this frame adds to the view, when the aim of the game takes no part.
    static vector Push(float dt)
    {
        if (s_Left <= 0 || !s_Alone)
            return vector.Zero;
        return Vector(s_Across * Math.DEG2RAD * dt, s_Up * Math.DEG2RAD * dt, 0);
    }

    static bool Key(int code)
    {
        if (code == 168)
        {
            s_Fire = BURST;
            Print("[LFHH] drill trigger");
            return true;
        }
        if (code != 166 && code != 167)
            return false;
        s_Alone = code == 167;
        s_Left = LENGTH;
        Print("[LFHH] drill sweep alone=" + s_Alone.ToString());
        return true;
    }

    static void Frame(PlayerBase person, bool behind, float dt)
    {
        if (s_Fire > 0)
            s_Fire = s_Fire - dt;
        if (s_Left <= 0)
            return;
        s_Left = s_Left - dt;
        if (!behind)
            s_Left = 0;
        s_Across = 0;
        s_Up = 0;
        if (s_Left > 0)
            Rates(LENGTH - s_Left);
        if (s_Alone || !person || !person.GetInputController())
            return;
        HumanInputController hands = person.GetInputController();
        HumanInputControllerOverrideType way = HumanInputControllerOverrideType.ENABLED;
        if (s_Left <= 0)
            way = HumanInputControllerOverrideType.DISABLED;
        hands.OverrideAimChangeX(way, s_Across * Math.DEG2RAD / TICK);
        hands.OverrideAimChangeY(way, s_Up * Math.DEG2RAD / TICK);
        if (s_Left <= 0)
            Print("[LFHH] drill over");
    }

    // Down and up at a slow pace, side to side, two fast swings and a circle.
    protected static void Rates(float t)
    {
        if (t < 4.0)
            s_Up = -15.5;
        else if (t < 8.0)
            s_Up = 22.0;
        else if (t < 9.0)
            s_Up = -28.0;
        else if (t < 11.5)
            s_Across = 23.0;
        else if (t < 16.0)
            s_Across = -25.5;
        else if (t < 18.0)
            s_Across = 28.5;
        else if (t < 21.0)
            s_Across = 80.0 * Math.Cos((t - 18.0) * Math.PI2 / 1.5);
        else if (t < 25.0)
        {
            s_Across = 40.0 * Math.Cos((t - 21.0) * Math.PI);
            s_Up = -30.0 * Math.Sin((t - 21.0) * Math.PI);
        }
    }
}
#endif

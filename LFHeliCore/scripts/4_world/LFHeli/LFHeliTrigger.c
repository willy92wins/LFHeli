// ============================================================================
// LFHeliTrigger - fire control of the pilot, client only.
//
// Turns the button into single shots: one for every click and, while it is held
// down, one per second. What a shot is belongs to the airframe: LFHeliShoot().
// ============================================================================
class LFHeliTrigger
{
    static const float HOLD_PERIOD_S = 1.0;
    static const float CLICK_GAP_S = 0.25;   // the server refuses anything much faster

    protected static bool s_Down = true;
    protected static bool s_Held;
    protected static bool s_Wanted;
    protected static float s_SinceShot = 1.0;

    // Nobody at the controls, or the button belongs to a menu. It counts as pressed, so
    // the click that closes the menu does not shoot.
    static void Rest(float dt)
    {
        s_SinceShot = s_SinceShot + dt;
        s_Down = true;
        s_Held = false;
        s_Wanted = false;
    }

    static void Tick(Human pilot, LFHeli_Base heli, float dt)
    {
        s_SinceShot = s_SinceShot + dt;
        bool down = LFHeliInputs.ClientFirePressed(pilot);
        if (!down)
            s_Held = false;
        else if (!s_Down)
        {
            s_Held = true;
            s_Wanted = true;
        }
        s_Down = down;
        if (s_Held && s_SinceShot >= HOLD_PERIOD_S)
            s_Wanted = true;
        if (!s_Wanted || s_SinceShot < CLICK_GAP_S)
            return;
        s_Wanted = false;
        // A refused shot spends the press: holding the button while the engine starts, or with
        // the tubes empty, shoots nothing until it is let go and pressed again.
        if (heli.LFHeliShoot())
            s_SinceShot = 0;
        else
            s_Held = false;
    }
}

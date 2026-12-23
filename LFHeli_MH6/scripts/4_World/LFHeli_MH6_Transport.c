// ============================================================================
// The same aircraft without the launchers: two seats where the ammunition was,
// nothing to fire and no ammunition count in the HUD.
// ============================================================================
class LFHeli_MH6_Transport extends LFHeli_MH6
{
    override bool MH6Armed()
    {
        return false;
    }
}

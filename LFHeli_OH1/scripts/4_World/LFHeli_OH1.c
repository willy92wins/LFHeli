class LFHeli_OH1 extends LFHeli_Placeholder
{
    // The model has no radiator to aim at, so nobody could refill the coolant. CarScript damages
    // the engine every second below half of the coolant while the car radiator stays vital.
    override bool IsVitalRadiator()
    {
        return false;
    }
}

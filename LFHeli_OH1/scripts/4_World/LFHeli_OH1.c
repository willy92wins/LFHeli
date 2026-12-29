class LFHeli_OH1 extends LFHeli_Placeholder
{
    override void EEInit()
    {
        if (GetGame().IsServer())
            OH1WriteFirstProfile();
        super.EEInit();
    }

    // The core fills a missing $profile:LFHeli\<class>.json with its old kinematic
    // defaults. Write the profile this airframe flies with before the core looks for
    // the file. An existing file is never touched.
    protected void OH1WriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.CyclicRateMaxDegS = 35.0;
        data.TauAngularAttackS = 0.6;
        data.TauAngularReleaseS = 0.48;
        data.YawRateMaxDegS = 25.0;
        data.StabSoftDeg = 32.0;
        data.StabHardDeg = 55.0;
        data.CollectiveReleaseTargetLevel = 7.6;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LFHELI-OH1] flight profile not written: " + err);
    }

    // The model has no radiator to aim at, so nobody could refill the coolant. CarScript damages
    // the engine every second below half of the coolant while the car radiator stays vital.
    override bool IsVitalRadiator()
    {
        return false;
    }

    // The model has no headlight points, so a bulb lights nothing.
    override protected void LFHeliFitPart(string slotName, string itemType)
    {
        if (itemType == "HeadlightH7")
            return;
        super.LFHeliFitPart(slotName, itemType);
    }
}

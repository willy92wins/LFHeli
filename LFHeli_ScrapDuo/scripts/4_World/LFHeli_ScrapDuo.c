// ============================================================================
// LFHeli Scrap Duo - the Scrap with one seat ahead of the mast and another behind it.
// Flight, kits, sounds and camera come from LFHeli_Scrap. What is declared here is what a
// second seat changes: who handles the kits, the first flight profile, the weight in a hard
// contact and what the passenger sees.
// ============================================================================
class LFHeli_ScrapDuo extends LFHeli_Scrap
{
    override void EEInit()
    {
        if (GetGame().IsServer())
            LFDuoWriteFirstProfile();
        super.EEInit();
    }

    // The flight tested on the single-seat airframe, a little slower to answer: forces instead of
    // written velocities, so the pilot predicts the flight, and a touchdown decided by contact.
    // By default the core has the forces off and closes the touchdown at 0.4 m. Written before the
    // core looks for the file. An existing file is never touched.
    protected void LFDuoWriteFirstProfile()
    {
        string path = LFHeliTuningData.PROFILE_DIR + "\\" + GetType() + ".json";
        if (FileExist(path))
            return;
        if (!FileExist(LFHeliTuningData.PROFILE_DIR))
            MakeDirectory(LFHeliTuningData.PROFILE_DIR);
        LFHeliTuningData data = new LFHeliTuningData();
        data.VerticalForceMode = 1;
        data.AttitudeForceMode = 1;
        data.TouchdownAglM = 0.06;
        data.CyclicRateMaxDegS = 34.0;
        data.TauAngularAttackS = 0.65;
        data.TauAngularReleaseS = 0.52;
        data.YawRateMaxDegS = 19.0;
        string err;
        if (!JsonFileLoader<LFHeliTuningData>.SaveFile(path, data, err))
            Print("[LF-SCRAPDUO] flight profile not written: " + err);
    }

    // CarScript turns the impulse of a contact into damage. This airframe weighs 477 kg and the
    // single-seat one 385, so the coefficient of CarScript goes down in the same proportion and
    // both break at the same speed. The crew keeps the value of CarScript.
    override protected float GetContactDamageCoef()
    {
        return 0.0468;
    }

    // Both tanks take fuel and the filler cap is on the rear one. The game measures from the cap
    // to the feet of the player, so the reach has to cover whoever stands by the front tank.
    override float GetActionDistanceFuel()
    {
        return 2.9;
    }

    // Whoever sits behind the mast handles the kits. With that seat empty, or its occupant
    // unconscious, the pilot does, as in the single-seat airframe.
    PlayerBase LFKOperator()
    {
        PlayerBase second = PlayerBase.Cast(CrewMember(1));
        if (second && second.IsAlive() && !second.IsUnconscious())
            return second;
        return PlayerBase.Cast(CrewMember(0));
    }

    override LFK_Control LFKController()
    {
        if (!m_LFK)
            m_LFK = new LFDuo_Control(this);
        return m_LFK;
    }

    // The rule of the Scrap asks for the pilot. It still runs, with the pilot, so a server that
    // narrows it for protected areas narrows both airframes.
    override bool LFKAllows(PlayerBase pilot, Object target, vector point, int mode)
    {
        if (!pilot || pilot != LFKOperator() || !pilot.IsAlive() || pilot.IsUnconscious())
            return false;
        return super.LFKAllows(PlayerBase.Cast(CrewMember(0)), target, point, mode);
    }

#ifndef SERVER
    // The view of the Scrap smooths the airframe for whoever watches it from outside. The
    // passenger rides on it and keeps the native pose, as in the rest of the fleet.
    override protected void ScrapUpdateRemotePosition(float dt)
    {
        Human rider = Human.Cast(GetGame().GetPlayer());
        if (rider && CrewMemberIndex(rider) >= 0)
        {
            m_ScrapViewReady = false;
            return;
        }
        super.ScrapUpdateRemotePosition(dt);
    }
#endif
}

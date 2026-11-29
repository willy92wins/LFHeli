// ============================================================================
// LFHeliStabilizer - envelope protection and recovery for LFHeli (W3).
//
// Mathematical reference: LFHeli_dev/tools/flight_sim_ref.py:220-243,352-357,
// 389-391,415-423. The gain schedule is plan 4-W3 verbatim: exactly zero
// inside the soft envelope, quadratic through the margin, and full authority
// for pilot recovery input. Apply() nudges an attitude target; it never applies
// torque or calls an engine API.
// ============================================================================

class LFHeliStabilizer
{
    // excess -> proximity -> gain=proximity^2 (flight_sim_ref.py:226-230).
    static float Gain(float angleDeg, float softDeg, float invMargin)
    {
        float absAngle;
        float excess;
        float proximity;

        absAngle = angleDeg;
        if (absAngle < 0)
            absAngle = -absAngle;
        excess = absAngle - softDeg;
        proximity = Math.Clamp(excess * invMargin, 0.0, 1.0);
        return proximity * proximity;
    }

    // authorityScale is attenuated only while the command pushes deeper.
    static float AuthorityScale(float angleDeg, float cmdRate, float gain, float attenMax, bool recover)
    {
        bool pushingDeeper;

        if (recover)
            return 1.0;
        pushingDeeper = cmdRate * angleDeg > 0.0;
        if (pushingDeeper)
            return 1.0 - gain * attenMax;
        return 1.0;
    }

    // Shared by Solve's lift-orientation preview and Apply's target commit. This
    // preserves the twin's same-tick stabilized lift while retaining plan 3.3's
    // Solve -> Stabilizer.Apply -> ApplyActuation seam.
    static float NudgeLevel(float angleDeg, float gain, float rateDegS, float dt)
    {
        float step;

        if (gain <= 0)
            return angleDeg;
        step = rateDegS * gain * dt;
        if (angleDeg > 0)
        {
            if (step < angleDeg)
                return angleDeg - step;
            return 0;
        }
        if (angleDeg < 0)
        {
            if (step < -angleDeg)
                return angleDeg + step;
            return 0;
        }
        return angleDeg;
    }

    // Exact sampled-data pole placement for recover only. CommitFlightPhysics
    // implements v'=K*(omegaCmd-v); this chooses omegaCmd so the ZOH closed-loop
    // poles equal the requested critical/overdamped zero-level poles for any dt.
    // Measured omega is projected into the monotone cone and the target itself is
    // clamped between the current side and the named pitch=0 / roll=0 equilibrium.
    protected static bool TrackRecoverLevelZero(float angleDeg, float omegaDegS, float zeta, float omegaNRadS, float rateLoopKPerS, float dt, out float nextAngleDeg)
    {
        float rootSquared;
        float root;
        float slowPole;
        float fastPole;
        float velocity;
        float inwardLimit;
        float plantDecay;
        float plantVelocityInput;
        float plantAngleFromVelocity;
        float plantAngleFromCommand;
        float desiredSlowDecay;
        float desiredFastDecay;
        float desiredTrace;
        float desiredDeterminant;
        float traceDelta;
        float determinantDelta;
        float feedbackCross;
        float feedbackDenominator;
        float angleFeedback;
        float omegaFeedback;
        float commandRate;

        nextAngleDeg = angleDeg;
        if (!IsFiniteScalar(angleDeg) || !IsFiniteScalar(omegaDegS))
            return false;
        if (!IsFiniteScalar(zeta) || !IsFiniteScalar(omegaNRadS) || !IsFiniteScalar(rateLoopKPerS) || !IsFiniteScalar(dt))
            return false;
        if (zeta < 1.0 || omegaNRadS <= 0.0 || rateLoopKPerS <= 0.0 || dt <= 0.0)
            return false;
        if (angleDeg == 0.0)
        {
            nextAngleDeg = 0.0;
            return true;
        }

        rootSquared = zeta * zeta - 1.0;
        if (rootSquared < 0.0)
            return false;
        root = Math.Sqrt(rootSquared);
        slowPole = -omegaNRadS * (zeta - root);
        fastPole = -omegaNRadS * (zeta + root);
        velocity = omegaDegS;
        inwardLimit = fastPole * angleDeg;

        if (angleDeg > 0.0)
        {
            if (velocity > 0.0)
                velocity = 0.0;
            if (velocity < inwardLimit)
                velocity = inwardLimit;
        }
        else
        {
            if (velocity < 0.0)
                velocity = 0.0;
            if (velocity > inwardLimit)
                velocity = inwardLimit;
        }

        // Exact ZOH discretization of x'=v, v'=K*(omegaCmd-v).
        plantDecay = Math.Pow(Math.EULER, -rateLoopKPerS * dt);
        plantVelocityInput = 1.0 - plantDecay;
        if (plantVelocityInput <= 0.0000001)
            return false;
        plantAngleFromVelocity = plantVelocityInput / rateLoopKPerS;
        plantAngleFromCommand = dt - plantAngleFromVelocity;

        desiredSlowDecay = Math.Pow(Math.EULER, slowPole * dt);
        desiredFastDecay = Math.Pow(Math.EULER, fastPole * dt);
        desiredTrace = desiredSlowDecay + desiredFastDecay;
        desiredDeterminant = desiredSlowDecay * desiredFastDecay;

        // State feedback omegaCmd=fx*x+fv*v. Trace and determinant place both
        // discrete poles exactly; no per-call constant from RFFS is copied.
        traceDelta = desiredTrace - 1.0 - plantDecay;
        determinantDelta = desiredDeterminant - plantDecay;
        feedbackCross = plantDecay * plantAngleFromCommand - plantAngleFromVelocity * plantVelocityInput;
        feedbackDenominator = plantAngleFromCommand - feedbackCross;
        if (feedbackDenominator > -0.000000001 && feedbackDenominator < 0.000000001)
            return false;
        angleFeedback = (traceDelta - determinantDelta) / feedbackDenominator;
        omegaFeedback = (traceDelta - plantAngleFromCommand * angleFeedback) / plantVelocityInput;
        commandRate = angleFeedback * angleDeg + omegaFeedback * velocity;
        nextAngleDeg = angleDeg + commandRate * dt;

        if (!IsFiniteScalar(angleFeedback) || !IsFiniteScalar(omegaFeedback) || !IsFiniteScalar(commandRate) || !IsFiniteScalar(nextAngleDeg))
            return false;
        if (angleDeg > 0.0)
        {
            if (nextAngleDeg < 0.0)
                nextAngleDeg = 0.0;
            else if (nextAngleDeg > angleDeg)
                nextAngleDeg = angleDeg;
        }
        else
        {
            if (nextAngleDeg > 0.0)
                nextAngleDeg = 0.0;
            else if (nextAngleDeg < angleDeg)
                nextAngleDeg = angleDeg;
        }
        return true;
    }

    // Add the W3 correction. applyRecoverArrest preserves the twin's +climb arrest;
    // Enforce-only autoPark disables it before its single park-descent filter.
    static bool Apply(LFHeliSnapshot snap, LFHeliInputs inputs, LFHeliTuningData tuning, float dt, LFHeliTargets targets, bool applyRecoverArrest, vector attitudeOmegaDegS)
    {
        vector orient;
        vector velocity;
        float newVy;
        float decay;
        float recoverPitch;
        float recoverRoll;

        orient = targets.m_Orient;
        if (inputs.m_Recover)
        {
            if (!TrackRecoverLevelZero(snap.m_Orient[1], attitudeOmegaDegS[1], tuning.RecoverTrackZeta, tuning.RecoverTrackOmegaNRadS, tuning.AttitudeDGainPerS, dt, recoverPitch))
                return false;
            if (!TrackRecoverLevelZero(snap.m_Orient[2], attitudeOmegaDegS[2], tuning.RecoverTrackZeta, tuning.RecoverTrackOmegaNRadS, tuning.AttitudeDGainPerS, dt, recoverRoll))
                return false;
            orient[1] = recoverPitch;
            orient[2] = recoverRoll;
        }
        else
        {
            orient[1] = NudgeLevel(orient[1], inputs.m_StabGainPitch, tuning.StabRateMaxDegS, dt);
            orient[2] = NudgeLevel(orient[2], inputs.m_StabGainRoll, tuning.StabRateMaxDegS, dt);
        }
        velocity = targets.m_Velocity;

        if (inputs.m_Recover && applyRecoverArrest)
        {
            decay = Math.Pow(tuning.m_RecoverVelKPerSec, dt);
            newVy = tuning.RecoverClimbMps + (velocity[1] - tuning.RecoverClimbMps) * decay;
            if (!IsFiniteScalar(newVy))
                return false;
            velocity[1] = newVy;
        }

        targets.m_Orient = orient;
        targets.m_Velocity = velocity;
        return true;
    }

    protected static bool IsFiniteScalar(float value)
    {
        return value == value && value < float.MAX && value > float.LOWEST;
    }
}

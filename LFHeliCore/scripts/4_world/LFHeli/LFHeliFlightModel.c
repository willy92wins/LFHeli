// ============================================================================
// LFHeliFlightModel - direct kinematic solver for LFHeli (rework v2, Fase B).
//
// Thrust is a vector along the airframe's REAL up-axis (perpendicular to the
// rotor disc), so tilting the airframe redirects thrust into horizontal
// translation - the physically-correct helicopter behaviour the pilot expects.
// No arcade assists (no ETL, no ground effect, no weathervane, no governor):
// those muddied the thrust vectoring and caused the "climbs out of trim /
// spins on its own axis" drift (B2). The response stays first-order and
// dt-invariant via DecayToward (v = vSteady + (v0-vSteady)*Pow(K_PER_SEC,dt));
// magnitudes are per-second, NOT the per-tick accumulation of RFFS (would tie
// climb-rate to the server tick-rate).
//
// Gravity: accelY carries the aerodynamic -GRAVITY term (the model's own
// gravity). The engine's dynamic body ALSO subtracts g*dt after SetVelocity, so
// LFHeli_Base's FLIGHT branch adds counter-gravity (+g*dt) to cancel exactly the
// engine term - both are kept on the kinematic path. With VerticalForceMode=1
// the force commit omits both counter-gravity and the -GRAVITY term from the
// applied force (the engine supplies g on the dynamic body).
//
// Drag isotropy is a tuning choice (DragTauHorizS == DragTauVertS) so the
// redirected thrust responds the same horizontally and vertically.
//
// AutoHover (intention layer): schema v12 makes released-axis pitch velocity
// braking opt-in through AutoHoverPitchAxis while roll braking remains enabled,
// yaw stays excluded, and P4 remains on top of the roll core.
//
// Bank hold (snap.m_RollHold, opt-in per airframe): the released roll axis works like
// the pitch axis. It stops, keeps the bank and goes on turning with it; no levelling
// and no braking tilt. Recover levels as always.
//
// Cruise drag (snap.m_CruiseDrag, opt-in per airframe): DragTauHorizS is a hover assist,
// linear in speed, so on its own it holds every airframe to the same low top speed. With
// the trait it rules up to CRUISE_FROM_MPS and a square law takes over from there.
//
// Auto-hover (recover with a pilot and the engine on): the stabilizer levels the airframe and
// HoverBrakeRate takes the speed off. Level, the drag alone needs some ten seconds for it.
// Near level it also carries the whole weight: the neutral lever is a hair short of it.
// ============================================================================

class LFHeliFlightModel
{
    static const float GRAVITY = 9.81;
    static const float MIN_DENOM = 0.000001;

    // P4 yaw-to-roll pendulum. These four constants are deliberately local and
    // named so the user can tune feel after the first in-game judgement.
    static const float PENDULUM_YAW_TO_ROLL_GAIN = 0.10;       // roll deg per yaw deg/s
    static const float PENDULUM_NATURAL_FREQ_RAD_S = 3.2;      // response frequency
    static const float PENDULUM_DAMPING_RATIO = 0.45;          // underdamped: one visible return swing
    static const float PENDULUM_MAX_ROLL_DEG = 6.0;            // bounded cosmetic/feel coupling
    // Fourth feel pass: match Q/E and A/D to the shared W/S attack/release
    // envelope. Exact first-order integration remains continuous and dt-invariant.
    static const float ROLL_RESPONSE_TAU_SCALE = 1.00;

    // Bank hold.
    static const float ROLL_HOLD_STOP_TAU_S = 0.10;    // the roll rate dies this fast on release
    static const float ROLL_HOLD_LEVEL_DEG = 2.0;      // what is left of levelling by hand...
    static const float ROLL_HOLD_LEVEL_TAU_S = 1.0;    // ...fades away this slowly
    static const float HELD_TURN_FROM_MPS = 3.0;       // a held bank turns the nose from this forward speed,
    static const float HELD_TURN_FULL_MPS = 12.0;      // and as much as a commanded one from here on

    // Cruise drag.
    static const float CRUISE_FROM_MPS = 10.0;         // up to this speed every airframe keeps the hover drag

    // Auto-hover.
    static const float HOVER_BRAKE_MAX_MPS2 = 8.0;     // strongest braking, the drag included
    static const float HOVER_BRAKE_FROM_DEG = 12.0;    // none while the airframe is banked more than this,
    static const float HOVER_BRAKE_FULL_DEG = 4.0;     // and whole from here to level
    // Yaw tau scale moved to tuning.YawResponseTauScale (D3 F1, default 1.4).

    static bool Solve(LFHeliSnapshot snap, LFHeliInputs inputs, bool pitchActive, bool rollActive, bool yawActive, LFHeliTuningData tuning, float dt, LFHeliTargets targets)
    {
        float rateMax;
        float cmdPitchRate;
        float cmdRollRate;
        float cmdYawRate;
        float tauPitch;
        float tauRoll;
        float tauYaw;
        float kPitchPerSec;
        float kRollPerSec;
        float kYawPerSec;
        float kdtPitch;
        float kdtRoll;
        float kdtYaw;
        float oneMinusKdtPitch;
        float oneMinusKdtRoll;
        float oneMinusKdtYaw;
        float ratePitch0;
        float rateRoll0;
        float rateYaw0;
        float dPitch;
        float dRoll;
        float dYaw;
        float newPitch;
        float newRoll;
        float newYaw;
        float yawRate;
        float liftMagnitude;
        float yawRad;
        float pitchRad;
        float rollRad;
        float sinYaw;
        float cosYaw;
        float sinPitch;
        float cosPitch;
        float sinRoll;
        float cosRoll;
        float upX;
        float upY;
        float upZ;
        float accelX;
        float accelY;
        float accelZ;
        float steadyX;
        float steadyY;
        float steadyZ;
        float newVelocityX;
        float newVelocityY;
        float newVelocityZ;
        float pendulumRoll0;
        float pendulumRollRate0;
        float pendulumTargetRoll;
        float pendulumRollRate;
        float pendulumRoll;
        float pendulumDeltaRoll;
        float yawTauScale;
        vector orientationBasis[3];
        vector fwdFlat;
        vector rightFlat;
        float fwdLen;
        float rightLen;
        float vFwd;
        float vRight;
        float pitchTargetDeg;
        float rollTargetDeg;
        float currentRollCore;
        float heldTurn;
        float dragTauH;
        float dragKHorizPerSec;
        float turnScale;

        // First-order angular-rate response (exact integral, dt-invariant).
        rateMax = tuning.CyclicRateMaxDegS;
        cmdPitchRate = -inputs.m_CyclicPitch * rateMax;
        cmdRollRate = inputs.m_CyclicRoll * rateMax;   // roll sign flipped: D banks right
        // Raw Move activity selects attack/release before authority scaling can
        // attenuate a non-neutral cyclic axis to zero.
        tauPitch = tuning.TauAngularReleaseS;
        tauRoll = tuning.TauAngularReleaseS;
        kPitchPerSec = tuning.m_AngularReleaseKPerSec;
        kRollPerSec = tuning.m_AngularReleaseKPerSec;
        if (pitchActive)
        {
            tauPitch = tuning.TauAngularAttackS;
            kPitchPerSec = tuning.m_AngularAttackKPerSec;
        }
        if (rollActive)
        {
            tauRoll = tuning.TauAngularAttackS;
            kRollPerSec = tuning.m_AngularAttackKPerSec;
        }
        tauRoll = tauRoll * ROLL_RESPONSE_TAU_SCALE;
        kRollPerSec = Math.Pow(kRollPerSec, 1.0 / ROLL_RESPONSE_TAU_SCALE);

        heldTurn = 0;

        // The solver maps cmdPitchRate=-input*rateMax and cmdRollRate=+input*rateMax;
        // DayZ rollDeg>0 banks right and redirects thrust +X. Thus +vFwd gets a
        // positive pitch target and +vRight gets -KTilt*vRight to brake the drift.
        if (tuning.AutoHoverMode >= 1)
        {
            // Matrix [2] is the heli forward axis and [0] is the heli right axis.
            Math3D.YawPitchRollMatrix(snap.m_Orient, orientationBasis);
            fwdFlat = Vector(orientationBasis[2][0], 0, orientationBasis[2][2]);
            rightFlat = Vector(orientationBasis[0][0], 0, orientationBasis[0][2]);
            fwdLen = Math.Sqrt(fwdFlat[0] * fwdFlat[0] + fwdFlat[2] * fwdFlat[2]);
            rightLen = Math.Sqrt(rightFlat[0] * rightFlat[0] + rightFlat[2] * rightFlat[2]);
            if (!pitchActive)
            {
                cmdPitchRate = 0;
                if (tuning.AutoHoverPitchAxis >= 1)
                {
                    if (fwdLen >= 0.001)
                    {
                        fwdFlat = fwdFlat * (1.0 / fwdLen);
                        vFwd = snap.m_Velocity[0] * fwdFlat[0] + snap.m_Velocity[2] * fwdFlat[2];
                        if (Math.AbsFloat(vFwd) >= tuning.AutoHoverVelDeadbandMps)
                        {
                            pitchTargetDeg = Math.Clamp(tuning.KTiltDegPerMps * vFwd, -tuning.AutoHoverMaxTiltDeg, tuning.AutoHoverMaxTiltDeg);
                            cmdPitchRate = Math.Clamp((pitchTargetDeg - snap.m_Orient[1]) / tuning.TauAngularReleaseS, -rateMax, rateMax);
                        }
                    }
                }
            }
            if (!rollActive)
            {
                cmdRollRate = 0;
                if (snap.m_RollHold && !inputs.m_Recover)
                {
                    tauRoll = ROLL_HOLD_STOP_TAU_S;
                    kRollPerSec = Math.Pow(Math.EULER, -1.0 / ROLL_HOLD_STOP_TAU_S);
                    currentRollCore = snap.m_Orient[2] - targets.m_PendulumRoll;
                    if (Math.AbsFloat(currentRollCore) < ROLL_HOLD_LEVEL_DEG)
                        cmdRollRate = -currentRollCore / ROLL_HOLD_LEVEL_TAU_S;
                    // Under way a banked helicopter turns. In a hover it only slides.
                    vFwd = snap.m_Velocity[0] * orientationBasis[2][0] + snap.m_Velocity[2] * orientationBasis[2][2];
                    heldTurn = Math.Clamp((vFwd - HELD_TURN_FROM_MPS) / (HELD_TURN_FULL_MPS - HELD_TURN_FROM_MPS), 0.0, 1.0);
                }
                else if (!inputs.m_Recover)
                {
                    rollTargetDeg = 0;
                    currentRollCore = snap.m_Orient[2] - targets.m_PendulumRoll;
                    if (rightLen >= 0.001)
                    {
                        rightFlat = rightFlat * (1.0 / rightLen);
                        vRight = snap.m_Velocity[0] * rightFlat[0] + snap.m_Velocity[2] * rightFlat[2];
                        if (Math.AbsFloat(vRight) >= tuning.AutoHoverVelDeadbandMps)
                            rollTargetDeg = Math.Clamp(-tuning.KTiltDegPerMps * vRight, -tuning.AutoHoverMaxTiltDeg, tuning.AutoHoverMaxTiltDeg);
                    }
                    if (!TrackNormalRollTarget(currentRollCore, targets.m_RollRate, rollTargetDeg, tuning.NormalRollTrackZeta, tuning.NormalRollTrackOmegaNRadS, 1.0 / tauRoll, rateMax, dt, cmdRollRate))
                    {
                        // Legal CyclicRateMaxDegS=0 cannot kill the tick; degrade to the old release law.
                        if (rightLen >= 0.001)
                        {
                            if (Math.AbsFloat(vRight) >= tuning.AutoHoverVelDeadbandMps)
                            {
                                rollTargetDeg = Math.Clamp(-tuning.KTiltDegPerMps * vRight, -tuning.AutoHoverMaxTiltDeg, tuning.AutoHoverMaxTiltDeg);
                                currentRollCore = snap.m_Orient[2] - targets.m_PendulumRoll;
                                cmdRollRate = Math.Clamp((rollTargetDeg - currentRollCore) / tuning.TauAngularReleaseS, -rateMax, rateMax);
                            }
                        }
                    }
                }
                else if (rightLen >= 0.001)
                {
                    rightFlat = rightFlat * (1.0 / rightLen);
                    vRight = snap.m_Velocity[0] * rightFlat[0] + snap.m_Velocity[2] * rightFlat[2];
                    if (Math.AbsFloat(vRight) >= tuning.AutoHoverVelDeadbandMps)
                    {
                        rollTargetDeg = Math.Clamp(-tuning.KTiltDegPerMps * vRight, -tuning.AutoHoverMaxTiltDeg, tuning.AutoHoverMaxTiltDeg);
                        currentRollCore = snap.m_Orient[2] - targets.m_PendulumRoll;
                        cmdRollRate = Math.Clamp((rollTargetDeg - currentRollCore) / tuning.TauAngularReleaseS, -rateMax, rateMax);
                    }
                }
            }
        }

        kdtPitch = Math.Pow(kPitchPerSec, dt);
        kdtRoll = Math.Pow(kRollPerSec, dt);
        oneMinusKdtPitch = 1.0 - kdtPitch;
        oneMinusKdtRoll = 1.0 - kdtRoll;
        ratePitch0 = targets.m_PitchRate;
        rateRoll0 = targets.m_RollRate;
        dPitch = cmdPitchRate * dt + (ratePitch0 - cmdPitchRate) * tauPitch * oneMinusKdtPitch;
        dRoll = cmdRollRate * dt + (rateRoll0 - cmdRollRate) * tauRoll * oneMinusKdtRoll;

        newPitch = snap.m_Orient[1] + dPitch;
        newRoll = snap.m_Orient[2] + dRoll;

        // Pedal anti-torque. Apply the same exact first-order integral as cyclic,
        // so Q/E attack, reversal and release are continuous and dt-invariant.
        // RAW Q/E activity selects the response path because a filtered command
        // decays asymptotically and would keep release on the attack constant.
        // TorqueCoupling stays 0 (no collective->yaw drift, #5).
        // No weathervane: it yawed the nose toward the velocity vector and produced
        // the "spins on its own axis" spin on a collective-only climb (B2).
        // YawResponseTauScale (default 1.4) softens Q/E attack/release vs cyclic.
        dragTauH = HorizontalDragTau(snap.m_Velocity, snap.m_CruiseDrag, tuning.DragTauHorizS);
        dragKHorizPerSec = tuning.m_DragHorizKPerSec;
        turnScale = 1.0;
        if (dragTauH != tuning.DragTauHorizS)
        {
            dragKHorizPerSec = Math.Pow(Math.EULER, -1.0 / dragTauH);
            // The path bends more slowly in cruise, so a bank turns the nose more slowly too.
            turnScale = tuning.DragTauHorizS / dragTauH;
        }
        cmdYawRate = inputs.m_Yaw * tuning.YawRateMaxDegS + tuning.TorqueCouplingDegS * inputs.m_Collective;
        if (rollActive && tuning.TurnCoordMode >= 1)
            cmdYawRate = cmdYawRate + turnScale * tuning.TurnCoordGain * (snap.m_Orient[2] - targets.m_PendulumRoll);
        else if (heldTurn > 0 && tuning.TurnCoordMode >= 1)
            cmdYawRate = cmdYawRate + turnScale * heldTurn * tuning.TurnCoordGain * (snap.m_Orient[2] - targets.m_PendulumRoll);
        cmdYawRate = Math.Clamp(cmdYawRate, -tuning.YawRateMaxDegS, tuning.YawRateMaxDegS);
        tauYaw = tuning.TauAngularReleaseS;
        kYawPerSec = tuning.m_AngularReleaseKPerSec;
        if (yawActive)
        {
            tauYaw = tuning.TauAngularAttackS;
            kYawPerSec = tuning.m_AngularAttackKPerSec;
        }
        yawTauScale = tuning.YawResponseTauScale;
        if (yawTauScale < MIN_DENOM)
            yawTauScale = 1.0;
        tauYaw = tauYaw * yawTauScale;
        kYawPerSec = Math.Pow(kYawPerSec, 1.0 / yawTauScale);
        kdtYaw = Math.Pow(kYawPerSec, dt);
        oneMinusKdtYaw = 1.0 - kdtYaw;
        rateYaw0 = targets.m_YawRate;
        dYaw = cmdYawRate * dt + (rateYaw0 - cmdYawRate) * tauYaw * oneMinusKdtYaw;
        yawRate = cmdYawRate + (rateYaw0 - cmdYawRate) * kdtYaw;
        newYaw = snap.m_Orient[0] + dYaw;

        pendulumRoll0 = targets.m_PendulumRoll;

        // P4 pendulum: bounded underdamped roll offset follows yaw rate.
        // FIX-M4: exact underdamped step (constant target over the tick) so owner
        // and server dt differences do not diverge the thrust-vectoring roll.
        // Only the DELTA is added to airframe roll (absolute add would accumulate).
        pendulumRollRate0 = targets.m_PendulumRollRate;
        pendulumTargetRoll = Math.Clamp(yawRate * PENDULUM_YAW_TO_ROLL_GAIN, -PENDULUM_MAX_ROLL_DEG, PENDULUM_MAX_ROLL_DEG);
        IntegratePendulumStep(pendulumRoll0, pendulumRollRate0, pendulumTargetRoll, dt, pendulumRoll, pendulumRollRate);
        if (pendulumRoll > PENDULUM_MAX_ROLL_DEG)
        {
            pendulumRoll = PENDULUM_MAX_ROLL_DEG;
            if (pendulumRollRate > 0)
                pendulumRollRate = 0;
        }
        else if (pendulumRoll < -PENDULUM_MAX_ROLL_DEG)
        {
            pendulumRoll = -PENDULUM_MAX_ROLL_DEG;
            if (pendulumRollRate < 0)
                pendulumRollRate = 0;
        }
        pendulumDeltaRoll = pendulumRoll - pendulumRoll0;
        newRoll = newRoll + pendulumDeltaRoll;

        // Weight-lift magnitude: HoverLiftBase nearly balances GRAVITY at neutral
        // collective level 10. No ETL / ground-effect multiplier.
        liftMagnitude = tuning.HoverLiftBase + inputs.m_Collective * tuning.CollectiveAuthority;
        if (liftMagnitude < 0)
            liftMagnitude = 0;

        // Thrust along the REAL airframe up-axis (newPitch/newRoll, NOT the
        // stabilizer-levelled attitude), so tilting redirects thrust into
        // translation. Rotation mapped to DayZ world axes (vx, vz, vy).
        // Roll term negated vs the textbook yaw-pitch-roll basis: DayZ's roll sign
        // is opposite, so a right bank (rollDeg > 0, visually correct) must push +X
        // (right). Verified in-game 2026-07-16: pre-fix rollDeg > 0 pushed -X (the
        // mirrored feel). Pitch/yaw terms unchanged - pitch was confirmed correct in
        // the same test, so only the sinRoll sign in upX/upZ flips.
        yawRad = newYaw * Math.DEG2RAD;
        pitchRad = newPitch * Math.DEG2RAD;
        rollRad = newRoll * Math.DEG2RAD;
        sinYaw = Math.Sin(yawRad);
        cosYaw = Math.Cos(yawRad);
        sinPitch = Math.Sin(pitchRad);
        cosPitch = Math.Cos(pitchRad);
        sinRoll = Math.Sin(rollRad);
        cosRoll = Math.Cos(rollRad);
        upX = sinRoll * cosYaw - cosRoll * sinPitch * sinYaw;
        upZ = -sinRoll * sinYaw - cosRoll * sinPitch * cosYaw;
        upY = cosRoll * cosPitch;

        // accelY carries the model's own -GRAVITY (aerodynamic); the engine body's
        // gravity is cancelled by LFHeli_Base counter-gravity on the kinematic
        // path, so this is the net commanded climb. Force-commit paths ignore
        // kinematic velocity and re-derive F from lift*up - v/tau (no -g term).
        accelX = liftMagnitude * upX;
        accelY = liftMagnitude * upY - GRAVITY;
        accelZ = liftMagnitude * upZ;
        if (!IsFiniteScalar(accelX) || !IsFiniteScalar(accelY) || !IsFiniteScalar(accelZ))
            return false;

        // First-order velocity response per axis, dt-invariant. Drag is isotropic
        // when DragTauHorizS == DragTauVertS (tuning), so the redirected thrust
        // responds the same in H and V.
        steadyX = accelX * dragTauH;
        steadyY = accelY * tuning.DragTauVertS;
        steadyZ = accelZ * dragTauH;
        newVelocityX = DecayToward(snap.m_Velocity[0], steadyX, dragKHorizPerSec, dt);
        newVelocityY = DecayToward(snap.m_Velocity[1], steadyY, tuning.m_DragVertKPerSec, dt);
        newVelocityZ = DecayToward(snap.m_Velocity[2], steadyZ, dragKHorizPerSec, dt);

        if (!IsFiniteScalar(newYaw) || !IsFiniteScalar(newPitch) || !IsFiniteScalar(newRoll))
            return false;
        if (!IsFiniteScalar(newVelocityX) || !IsFiniteScalar(newVelocityY) || !IsFiniteScalar(newVelocityZ))
            return false;
        if (!IsFiniteScalar(pendulumRoll) || !IsFiniteScalar(pendulumRollRate))
            return false;

        // Commit rate/pendulum accumulators only after every finite-state guard passed.
        targets.m_PitchRate = cmdPitchRate + (ratePitch0 - cmdPitchRate) * kdtPitch;
        targets.m_RollRate = cmdRollRate + (rateRoll0 - cmdRollRate) * kdtRoll;
        targets.m_YawRate = yawRate;
        targets.m_PendulumRoll = pendulumRoll;
        targets.m_PendulumRollRate = pendulumRollRate;
        targets.m_Orient = Vector(newYaw, newPitch, newRoll);
        targets.m_Velocity = Vector(newVelocityX, newVelocityY, newVelocityZ);
        // Force-commit consumers (D3-2/D3-3) read lift and the real up-axis.
        targets.m_LiftMagnitude = liftMagnitude;
        targets.m_Up = Vector(upX, upY, upZ);
        return true;
    }

    // Time constant of the horizontal drag at this speed. Without lfheliCruiseDrag it is the
    // tuned one. With it the drag keeps its CRUISE_FROM_MPS value and grows with the square
    // of the speed in excess: it always rises, so every attitude still has one cruise speed.
    static float HorizontalDragTau(vector velocity, float cruiseDrag, float hoverTau)
    {
        float speed;
        float excess;

        if (cruiseDrag <= 0)
            return hoverTau;
        speed = Math.Sqrt(velocity[0] * velocity[0] + velocity[2] * velocity[2]);
        excess = speed - CRUISE_FROM_MPS;
        if (excess <= 0)
            return hoverTau;
        return speed / (CRUISE_FROM_MPS / hoverTau + cruiseDrag * excess * excess);
    }

    // Damping, in 1/s, that the auto-hover adds to the drag of one axis. The speed ends in an
    // exponential of brakeTauS; above HOVER_BRAKE_MAX_MPS2 the braking is constant instead.
    // It depends on nothing but the state of the step, so owner, authority and replays agree.
    static float HoverBrakeRate(float speed, float tiltDeg, float dragTauS, float brakeTauS)
    {
        float rate;

        if (dragTauS < MIN_DENOM || brakeTauS < MIN_DENOM)
            return 0;
        rate = 1.0 / brakeTauS;
        if (speed * rate > HOVER_BRAKE_MAX_MPS2)
            rate = HOVER_BRAKE_MAX_MPS2 / speed;
        rate = rate - 1.0 / dragTauS;
        if (rate <= 0)
            return 0;
        return rate * HoverShare(tiltDeg);
    }

    // Part of the auto-hover that applies with a given tilt: none, a share or the whole of it.
    static float HoverShare(float tiltDeg)
    {
        return Math.Clamp((HOVER_BRAKE_FROM_DEG - tiltDeg) / (HOVER_BRAKE_FROM_DEG - HOVER_BRAKE_FULL_DEG), 0.0, 1.0);
    }

    // How far from level an attitude (yaw, pitch, roll deg) is: the larger of pitch and roll.
    static float TiltDeg(vector orient)
    {
        return Math.Max(Math.AbsFloat(orient[1]), Math.AbsFloat(orient[2]));
    }

    // Rebuild the real airframe up-axis from a commanded Euler orientation
    // (yaw, pitch, roll deg). Used after the stabilizer / liftoff-level assist
    // mutates m_Orient so the force commit tracks the final attitude.
    static void RefreshUpAxis(LFHeliTargets targets)
    {
        float yawRad;
        float pitchRad;
        float rollRad;
        float sinYaw;
        float cosYaw;
        float sinPitch;
        float cosPitch;
        float sinRoll;
        float cosRoll;
        float upX;
        float upY;
        float upZ;

        yawRad = targets.m_Orient[0] * Math.DEG2RAD;
        pitchRad = targets.m_Orient[1] * Math.DEG2RAD;
        rollRad = targets.m_Orient[2] * Math.DEG2RAD;
        sinYaw = Math.Sin(yawRad);
        cosYaw = Math.Cos(yawRad);
        sinPitch = Math.Sin(pitchRad);
        cosPitch = Math.Cos(pitchRad);
        sinRoll = Math.Sin(rollRad);
        cosRoll = Math.Cos(rollRad);
        upX = sinRoll * cosYaw - cosRoll * sinPitch * sinYaw;
        upZ = -sinRoll * sinYaw - cosRoll * sinPitch * cosYaw;
        upY = cosRoll * cosPitch;
        targets.m_Up = Vector(upX, upY, upZ);
    }

    // Exact sampled-data pole placement for released AutoHover roll. The real
    // generator plant is x'=r, r'=K*(command-r); this returns the held command
    // whose discrete closed-loop poles equal the requested overdamped pair.
    protected static bool TrackNormalRollTarget(float rollDeg, float rollRateDegS, float targetDeg, float zeta, float omegaNRadS, float rateLoopKPerS, float rateMaxDegS, float dt, out float commandRateDegS)
    {
        float rootSquared;
        float root;
        float slowPole;
        float fastPole;
        float plantDecay;
        float plantVelocityInput;
        float plantAngleFromVelocity;
        float plantAngleFromCommand;
        float desiredSlowDecay;
        float desiredFastDecay;
        float traceDelta;
        float determinantDelta;
        float feedbackCross;
        float feedbackDenominator;
        float angleFeedback;
        float rateFeedback;

        commandRateDegS = 0;
        if (!IsFiniteScalar(rollDeg) || !IsFiniteScalar(rollRateDegS) || !IsFiniteScalar(targetDeg))
            return false;
        if (!IsFiniteScalar(zeta) || !IsFiniteScalar(omegaNRadS) || !IsFiniteScalar(rateLoopKPerS) || !IsFiniteScalar(rateMaxDegS) || !IsFiniteScalar(dt))
            return false;
        if (zeta < 1.0 || omegaNRadS <= 0.0 || rateLoopKPerS <= 0.0 || rateMaxDegS <= 0.0 || dt <= 0.0)
            return false;

        rootSquared = zeta * zeta - 1.0;
        if (rootSquared < 0.0)
            return false;
        root = Math.Sqrt(rootSquared);
        slowPole = -omegaNRadS * (zeta - root);
        fastPole = -omegaNRadS * (zeta + root);

        plantDecay = Math.Pow(Math.EULER, -rateLoopKPerS * dt);
        plantVelocityInput = 1.0 - plantDecay;
        if (plantVelocityInput <= 0.0000001)
            return false;
        plantAngleFromVelocity = plantVelocityInput / rateLoopKPerS;
        plantAngleFromCommand = dt - plantAngleFromVelocity;

        desiredSlowDecay = Math.Pow(Math.EULER, slowPole * dt);
        desiredFastDecay = Math.Pow(Math.EULER, fastPole * dt);
        traceDelta = desiredSlowDecay + desiredFastDecay - 1.0 - plantDecay;
        determinantDelta = desiredSlowDecay * desiredFastDecay - plantDecay;
        feedbackCross = plantDecay * plantAngleFromCommand - plantAngleFromVelocity * plantVelocityInput;
        feedbackDenominator = plantAngleFromCommand - feedbackCross;
        if (feedbackDenominator > -0.000000001 && feedbackDenominator < 0.000000001)
            return false;
        angleFeedback = (traceDelta - determinantDelta) / feedbackDenominator;
        rateFeedback = (traceDelta - plantAngleFromCommand * angleFeedback) / plantVelocityInput;
        commandRateDegS = angleFeedback * (rollDeg - targetDeg) + rateFeedback * rollRateDegS;
        commandRateDegS = Math.Clamp(commandRateDegS, -rateMaxDegS, rateMaxDegS);
        return IsFiniteScalar(angleFeedback) && IsFiniteScalar(rateFeedback) && IsFiniteScalar(commandRateDegS);
    }

    // Exact one-step advance of x'' + 2 z w x' + w^2 (x - target) = 0 with
    // constant target (underdamped, z < 1). Closed form keeps owner/server
    // independent of dt (FIX-M4).
    protected static void IntegratePendulumStep(float x0, float v0, float target, float dt, out float x1, out float v1)
    {
        float w;
        float z;
        float wd;
        float ex0;
        float damp;
        float c;
        float s;
        float A;
        float B;
        float ex;
        float ev;

        w = PENDULUM_NATURAL_FREQ_RAD_S;
        z = PENDULUM_DAMPING_RATIO;
        if (dt <= 0 || w <= 0 || z >= 1.0)
        {
            x1 = x0;
            v1 = v0;
            return;
        }
        wd = w * Math.Sqrt(1.0 - z * z);
        if (wd < MIN_DENOM)
        {
            x1 = x0;
            v1 = v0;
            return;
        }
        ex0 = x0 - target;
        damp = Math.Pow(Math.EULER, -z * w * dt);
        c = Math.Cos(wd * dt);
        s = Math.Sin(wd * dt);
        A = ex0;
        B = (v0 + z * w * ex0) / wd;
        ex = damp * (A * c + B * s);
        ev = damp * ((-z * w) * (A * c + B * s) + (-A * wd * s + B * wd * c));
        x1 = target + ex;
        v1 = ev;
    }

    protected static float DecayToward(float value, float target, float kPerSec, float dt)
    {
        return target + (value - target) * Math.Pow(kPerSec, dt);
    }

    protected static bool IsFiniteScalar(float value)
    {
        return value == value && value < float.MAX && value > float.LOWEST;
    }
}

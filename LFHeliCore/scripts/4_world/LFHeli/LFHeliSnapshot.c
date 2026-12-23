// ============================================================================
// LFHeliSnapshot - preallocated per-tick state sample for LFHeli.
//
// One instance is owned by LFHeli_Base and refilled once per EOnSimulate tick
// (SC-013: a single state read reused by every downstream consumer; no repeated
// GetPosition / GetVelocity / AGL reads, avoiding the RFFS double-GetAGL bug).
// Allocated once in the ctor; Fill() never allocates (ENF-R8).
//
// AGL is derived without a raycast (SC-013) from SurfaceY + GetWaterDepth.
// The water surface is only used as the ground reference while the sample
// point is already submerged; in flight over water the AGL is measured against
// the seabed. That is a known limitation (audit K-31): changing it waits for an
// in-game measurement of what SurfaceY returns over the sea and over rivers.
// ============================================================================

class LFHeliSnapshot
{
    vector m_Pos;       // world position
    vector m_Orient;    // yaw/pitch/roll degrees (SetOrientation convention, object.c:314)
    vector m_Velocity;  // world linear velocity (m/s)
    float  m_AGL;       // height above ground/water (m)
    float  m_Dt;        // tick delta time (s)

    // Fill from the owning entity once per tick. No allocation, no raycast.
    // owner is the LFHeli itself (Object is an IEntity, so GetVelocity accepts it).
    void Fill(notnull Object owner, float dt)
    {
        m_Dt       = dt;
        m_Pos      = owner.GetPosition();       // object.c:293
        m_Orient   = owner.GetOrientation();    // object.c:311
        m_Velocity = GetVelocity(owner);        // enphysics.c:104
        m_AGL      = ComputeAGL(m_Pos);
    }

    // The same fields from a pose that the caller has already read (LFHeliOwnerSync.ReadPose).
    void FillPose(vector pos, vector orient, vector velocity, float dt)
    {
        m_Dt       = dt;
        m_Pos      = pos;
        m_Orient   = orient;
        m_Velocity = velocity;
        m_AGL      = ComputeAGL(pos);
    }

    // Recenter 2026-08-12: the model origin moved UP to the #Mass# CM (delta motor
    // Y = +1.295445), so GetPosition()-based AGL now reads ~1.3 m higher than every
    // threshold in the state machine was calibrated for (measured: ground-contact
    // AGL 0.203 pre vs 1.417 post; liftoff/touchdown/sleep gates all broke - the
    // heli believed itself airborne while parked). Subtract the shift so AGL keeps
    // meaning "height of the OLD origin (skid-level datum)" and every existing
    // gate (SLEEP 0.4 / LiftoffAglM / TouchdownAglM / FSPIKE 8.0) stays calibrated.
    static const float AGL_ORIGIN_SHIFT_DEFAULT_M = 1.295445;

    // Per-airframe origin shift, filled from lfheliAglOriginShiftM in EEInit
    // (LFHeli_Base). Airframes without the entry keep the default above, so the
    // OH-1 calibration is preserved and other models can declare their own.
    float m_AglOriginShiftM = AGL_ORIGIN_SHIFT_DEFAULT_M;

    // Per-airframe trait too, from lfheliRollHold: released, the bank stays where the
    // pilot left it instead of going back to level. The solver and the envelope read it.
    bool m_RollHold;

    // Per-airframe trait too, from lfheliCruiseDrag (1/m, 0 = off): square-law drag from
    // LFHeliFlightModel.CRUISE_FROM_MPS on. See LFHeliFlightModel.HorizontalDragTau.
    float m_CruiseDrag;

    // AGL without a raycast (SC-013). Terrain height from SurfaceY(x,z)
    // (game.c:1176). GetWaterDepth(pos) (game.c:1198) is positive only when the
    // point is already below the surface, so the water surface (pos.y + depth)
    // replaces the seabed as the ground reference only while submerged; in
    // flight over water the AGL is measured against the seabed. That is a known
    // limitation (audit K-31): changing it waits for an in-game measurement of
    // what SurfaceY returns over the sea and over rivers.
    float ComputeAGL(vector pos)
    {
        float surfaceY = GetGame().SurfaceY(pos[0], pos[2]);
        float waterDepth = GetGame().GetWaterDepth(pos);
        if (waterDepth > 0)
            surfaceY = pos[1] + waterDepth;
        return pos[1] - surfaceY - m_AglOriginShiftM;
    }
}

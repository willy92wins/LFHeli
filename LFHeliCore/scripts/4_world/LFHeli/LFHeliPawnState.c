// ============================================================================
// LFHeliPawnState - Pawn network-reconciliation types for LFHeli (D3-1 / D3-2).
//
// NetworkMoveStrategy.PHYSICS with own=true is the measured runtime strategy
// (client log 2026-08-06), so the engine already re-simulates physics on the
// owner and reconciles it against the authority. These types carry the LFHeli
// input (PawnMove) and predictive solver state (PawnOwnerState) through that
// native channel. Contract: pawn.c:83-132 (PawnMove/PawnOwnerState events),
// carscript.c:135-152 (CarScriptOwnerState serializes m_fTime; CarScriptMove is
// empty), transport.c:11-50 (TransportOwnerState/TransportMove carry transform,
// linear and angular velocity NATIVELY - never duplicated here).
//
// Hard rules (Expansion pattern, ExpansionVehicleHelicopter.c:3-113):
//   - super FIRST in Write/Read/EstimateMaximumSize. CarScriptOwnerState carries
//     m_fTime (carscript.c:139-147); skipping super drops it from the stream.
//   - NEVER serialize 'vector' - expand to floats where needed.
//   - The Move carries the RAW composed pilot axes ([-1,1], sanitized +
//     deadzoned) BEFORE authority scale: attenuation and the FSM recover-force
//     are recomputed each solve tick, so baking them in would make the replay
//     non-deterministic. The collective LATCH does not travel in the Move
//     either; it is server state carried back in the OwnerState.
//
// OwnerState field count is 21: solver accumulators, collective latch+repeat,
// contact witnesses, and the force-clamp abort latch (authority-owned).
// ============================================================================

// Owner input for one move. recover is the momentary button state; the
// RECOVERY latch lives in the LFHeli_Base FSM.
class LFHeliMove : CarScriptMove
{
    float m_CollectiveRaw;   // [-1,1] climb (+) / descend (-)
    float m_CyclicPitchRaw;  // [-1,1] fore (+) / aft (-)
    float m_CyclicRollRaw;   // [-1,1] right (+) / left (-)
    float m_YawRaw;          // [-1,1] pedals, right (+)
    bool  m_RecoverRaw;      // auto-level button state this move

    protected override event void Write(PawnMoveWriter ctx, PawnMove prev)
    {
        super.Write(ctx, prev);
        ctx.Write(m_CollectiveRaw);
        ctx.Write(m_CyclicPitchRaw);
        ctx.Write(m_CyclicRollRaw);
        ctx.Write(m_YawRaw);
        ctx.Write(m_RecoverRaw);
    }

    protected override event void Read(PawnMoveReader ctx, PawnMove prev)
    {
        super.Read(ctx, prev);
        ctx.Read(m_CollectiveRaw);
        ctx.Read(m_CyclicPitchRaw);
        ctx.Read(m_CyclicRollRaw);
        ctx.Read(m_YawRaw);
        ctx.Read(m_RecoverRaw);
    }

    // Additional bytes on top of the native size: 5 vars * 4 (bool counted as
    // 4, conservative).
    protected override event int EstimateMaximumSize()
    {
        int size = super.EstimateMaximumSize();
        size += 5 * 4;
        return size;
    }
};

// Predictive state the owner will rewind to before replaying unacknowledged
// moves. Transform and velocities are NOT here - TransportOwnerState carries
// them natively (transport.c:11-31).
class LFHeliOwnerState : CarScriptOwnerState
{
    int   m_StatePred;
    float m_RotorSpinPred;
    float m_PitchRatePred;
    float m_RollRatePred;
    float m_YawRatePred;
    bool  m_EngineOnPred;              // authority engine snapshot for owner autoPark (not presentation)
    bool  m_FlightAirbornePred;
    int   m_LiftoffTicksPred;
    int   m_TouchdownTicksPred;
    int   m_InvalidDtStreakPred;
    int   m_CollectiveLevelPred;
    float m_CyclicPitchCmdPred;
    float m_CyclicRollCmdPred;
    float m_PendulumRollPred;
    float m_PendulumRollRatePred;
    float m_CollectiveLevelFPred;
    int   m_ContactTouchdownTicksPred;
    float m_LastContactAgePred;
    int   m_CollectiveRepeatDirPred;   // held-key step direction (FIX-B2)
    float m_CollectiveRepeatAccumPred; // held-key time bank (FIX-B2)
    bool  m_ForceClampAbortedPred;     // authority force fail-safe latch (FIX-B3)

    protected override event void Write(PawnStateWriter ctx)
    {
        super.Write(ctx);
        ctx.Write(m_StatePred);
        ctx.Write(m_RotorSpinPred);
        ctx.Write(m_PitchRatePred);
        ctx.Write(m_RollRatePred);
        ctx.Write(m_YawRatePred);
        ctx.Write(m_EngineOnPred);
        ctx.Write(m_FlightAirbornePred);
        ctx.Write(m_LiftoffTicksPred);
        ctx.Write(m_TouchdownTicksPred);
        ctx.Write(m_InvalidDtStreakPred);
        ctx.Write(m_CollectiveLevelPred);
        ctx.Write(m_CyclicPitchCmdPred);
        ctx.Write(m_CyclicRollCmdPred);
        ctx.Write(m_PendulumRollPred);
        ctx.Write(m_PendulumRollRatePred);
        ctx.Write(m_CollectiveLevelFPred);
        ctx.Write(m_ContactTouchdownTicksPred);
        ctx.Write(m_LastContactAgePred);
        ctx.Write(m_CollectiveRepeatDirPred);
        ctx.Write(m_CollectiveRepeatAccumPred);
        ctx.Write(m_ForceClampAbortedPred);
    }

    protected override event void Read(PawnStateReader ctx)
    {
        super.Read(ctx);
        ctx.Read(m_StatePred);
        ctx.Read(m_RotorSpinPred);
        ctx.Read(m_PitchRatePred);
        ctx.Read(m_RollRatePred);
        ctx.Read(m_YawRatePred);
        ctx.Read(m_EngineOnPred);
        ctx.Read(m_FlightAirbornePred);
        ctx.Read(m_LiftoffTicksPred);
        ctx.Read(m_TouchdownTicksPred);
        ctx.Read(m_InvalidDtStreakPred);
        ctx.Read(m_CollectiveLevelPred);
        ctx.Read(m_CyclicPitchCmdPred);
        ctx.Read(m_CyclicRollCmdPred);
        ctx.Read(m_PendulumRollPred);
        ctx.Read(m_PendulumRollRatePred);
        ctx.Read(m_CollectiveLevelFPred);
        ctx.Read(m_ContactTouchdownTicksPred);
        ctx.Read(m_LastContactAgePred);
        ctx.Read(m_CollectiveRepeatDirPred);
        ctx.Read(m_CollectiveRepeatAccumPred);
        ctx.Read(m_ForceClampAbortedPred);
    }

    // 21 vars * 4 (bools counted as 4, conservative).
    protected override event int EstimateMaximumSize()
    {
        int size = super.EstimateMaximumSize();
        size += 21 * 4;
        return size;
    }
};

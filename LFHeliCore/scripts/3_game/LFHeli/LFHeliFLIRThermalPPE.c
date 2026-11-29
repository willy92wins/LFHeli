// ============================================================================
// LFHeliFLIRThermalPPE - post-process requester for the FLIR thermal mode.
//
// Lives in 3_game because `modded class` must be declared in the same script
// module as the class it extends: PPERequesterBank is 3_game
// (P:\scripts\3_game\ppemanager\pperequesterbank.c:4), so declaring the modded
// class from 4_world fails both modules with "Unknown type 'PPERequesterBank'".
//
// The requester owns its own Glow layer above the bloodloss one
// (PPEGlow.L_22_BLOODLOSS = 100), so driving saturation here does not fight the
// legitimate PPERequester_BloodLoss and does not need the deprecated
// PPEffects.SetBloodSaturation static, which writes the same material raw
// (P:\scripts\3_game\ppeffects.c:640-644). Pattern copied from
// PPERequester_BloodLoss (P:\scripts\3_game\ppemanager\requesters\pperbloodloss.c:1-6).
// ============================================================================

class PPERequester_LFHeliFLIRThermal extends PPERequester_GameplayBase
{
    static const int L_22_FLIR_THERMAL = 200;

    override protected void OnStart(Param par = null)
    {
        super.OnStart(par);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_SATURATION, true, 0.0, L_22_FLIR_THERMAL, PPOperators.SET);
    }
};

modded class PPERequesterBank
{
    static const int REQ_LFHELI_FLIR_THERMAL = RegisterRequester(PPERequester_LFHeliFLIRThermal);
};

////////////////////////////////////////////////////////////////////
// config.cpp - LFHeli_HH60G (content pack)
//
// HH-60G Pave Hawk (GTA import) as a CONTENT PACK on top of LFHeliCore.
// requiredAddons LFHeliCore for the flight logic + the LFHeli_Placeholder base
// class + its script binding. This PBO only adds the concrete CfgVehicles class
// plus the HH-60G model/textures/proxies. No scripts, no CfgMods (those live in
// LFHeliCore).
//
// Internal PBO prefix is LFHeli_HH60G (UNIQUE — migration rule #2): the .p3d embed
// proxy/material paths against \LFHeli_HH60G\... so they resolve under this prefix
// and never collide with @LFHeli_OH1 (prefix LFHeli) if both packs co-load.
// Test model = throwaway technical decimation; the durable contract is the 10-seat
// crew (real positions), rotor/door memory axes and the causa-4 crew bones.
////////////////////////////////////////////////////////////////////

class CfgPatches
{
    class LFHeli_HH60G_Pack
    {
        units[] = {"LFHeli_HH60G"};
        weapons[] = {};
        requiredVersion = 0.1;
        // LFHeliCore provides LFHeli_Placeholder (config base + script binding)
        // and pulls in the DZ_* wheeled-vehicle addons transitively.
        requiredAddons[] = {"LFHeliCore"};
        author = "LF";
        version = "0.1.0";
    };
};

class CfgVehicles
{
    class LFHeli_Placeholder;   // external base (LFHeliCore)
    class Crew;                 // nested Crew override base (same config scope)

    // HH-60G body. Inherits the framework base LFHeli_Placeholder -> LFHeli_Base
    // (script binding via config parent chain). Crew = 1 seat per asset seat
    // (user decision 2026-07-18): pilot, copilot, 2 door gunners, 6 cargo. Gunner
    // weapons don't fire until M-C; the M240 geometry is static. [R-5] RFFS proves
    // the seat_cargoN pattern to Cargo4 (6 seats); Cargo5-8 are the verify target.
    class LFHeli_HH60G : LFHeli_Placeholder
    {
        scope = 2;
        displayName = "HH-60G Pave Hawk";
        descriptionShort = "LFHeli HH-60G (GTA import; test body, artist decimation pending).";
        model = "\LFHeli_HH60G\models\LFHeli_HH60G.p3d";
        // Opt-in cosmetic static/blur rotor swap (LFHeliCore reads this; OH-1/placeholder omit it).
        lfheliRotorBlurSwap = 1;
        lfheliCrewSeatCount = 10;
        // Not measured for this model; reuses the OH-1 value until the HH-60G
        // model origin is measured (CL-10).
        lfheliAglOriginShiftM = 1.295445;
        class Crew : Crew
        {
            class Driver   { actionSel = "seat_driver";   proxyPos = "crewDriver";   getInPos = "pos_driver";   getInDir = "pos_driver_dir";   isDriver = 1; };
            class CoDriver { actionSel = "seat_coDriver"; proxyPos = "crewCoDriver"; getInPos = "pos_coDriver"; getInDir = "pos_coDriver_dir"; isDriver = 0; };
            class Cargo1 { actionSel = "seat_gunnerL"; proxyPos = "crewGunnerL"; getInPos = "pos_gunner_l"; getInDir = "pos_gunner_l_dir"; isDriver = 0; };
            class Cargo2 { actionSel = "seat_gunnerR"; proxyPos = "crewGunnerR"; getInPos = "pos_gunner_r"; getInDir = "pos_gunner_r_dir"; isDriver = 0; };
            class Cargo3 { actionSel = "seat_cargo1"; proxyPos = "crewCargo1"; getInPos = "pos_cargo1"; getInDir = "pos_cargo1_dir"; isDriver = 0; };
            class Cargo4 { actionSel = "seat_cargo2"; proxyPos = "crewCargo2"; getInPos = "pos_cargo2"; getInDir = "pos_cargo2_dir"; isDriver = 0; };
            class Cargo5 { actionSel = "seat_cargo3"; proxyPos = "crewCargo3"; getInPos = "pos_cargo3"; getInDir = "pos_cargo3_dir"; isDriver = 0; };
            class Cargo6 { actionSel = "seat_cargo4"; proxyPos = "crewCargo4"; getInPos = "pos_cargo4"; getInDir = "pos_cargo4_dir"; isDriver = 0; };
            class Cargo7 { actionSel = "seat_cargo5"; proxyPos = "crewCargo5"; getInPos = "pos_cargo5"; getInDir = "pos_cargo5_dir"; isDriver = 0; };
            class Cargo8 { actionSel = "seat_cargo6"; proxyPos = "crewCargo6"; getInPos = "pos_cargo6"; getInDir = "pos_cargo6_dir"; isDriver = 0; };
        };
        class AnimationSources
        {
            class main_rotor_spin { source = "user"; animPeriod = 0.001; initPhase = 0; };
            class tail_rotor_spin : main_rotor_spin {};
            class door_1_open { source = "user"; animPeriod = 1.0; initPhase = 0; };
            class door_2_open : door_1_open {};
            class door_3_open : door_1_open {};
            class door_4_open : door_1_open {};
            // Rotor static/blur hide swap (W3). Core writes these from m_RotorVisSpin.
            // Static shown at spawn (initPhase 0), blur hidden at spawn (initPhase 1).
            class rotor_static_hide { source = "user"; animPeriod = 0.001; initPhase = 0; };
            class rotor_blur_hide : rotor_static_hide { initPhase = 1; };
        };
    };



    // v18: the COMPLETE MODEL -- 49 parts at the highest source LOD, 277,889 tris,
    // split into 15 sub-.p3d files instanced by proxy from a shell whose visual LOD
    // is just the fifteen proxy triangles. binarize 16/16 PASS.
    // LFHeli_HH60G remains the BYTE-FROZEN copy of V9 (see above): the new model
    // is NEVER attached to that classname.
    class LFHeli_HH60G_V18 : LFHeli_HH60G
    {
        displayName = "HH-60G [V18] 49 piezas, 15 sub-p3d, 277.889 tris";
        model = "\LFHeli_HH60G\models\V_V18.p3d";
    };
};

////////////////////////////////////////////////////////////////////
// config.cpp - LFHeliCore (framework mod)
//
// Generalized helicopter LOGIC as a standalone script mod. Holds the entire
// flight tick (LFHeli_Base : CarScript), the rotor/door drivers, the pilot
// input/stabilizer/snapshot helpers and the generic flyable base class
// LFHeli_Placeholder. Concrete airframes (OH-1, HH-60G, ...) ship as separate
// CONTENT PACKS that requiredAddons this mod and extend LFHeli_Placeholder.
// No concrete-heli classes and no models live here.
//
// Restructured from the mixed LFHeli mod into framework + content-pack
// (user decision 2026-07-18). Scripts are a verbatim copy of the green
// LFHeli flight code; only the mod/prefix names changed (LFHeliCore).
////////////////////////////////////////////////////////////////////

class CfgPatches
{
    class LFHeliCore
    {
        units[] = {"LFHeli_Placeholder"};
        weapons[] = {};
        requiredVersion = 0.1;
        // OffroadHatchback is defined in DZ_Vehicles_Wheeled. CarScript + native
        // APIs come from DZ_Scripts, base data from DZ_Data, wheel/battery/plug
        // part classes the parent references from DZ_Vehicles_Parts.
        requiredAddons[] = {"DZ_Data", "DZ_Scripts", "DZ_Vehicles_Wheeled", "DZ_Vehicles_Parts"};
        author = "LF";
        version = "0.1.0";
    };
};

class CfgMods
{
    class LFHeliCore
    {
        dir = "LFHeliCore";
        name = "LFHeliCore";
        credits = "LF";
        author = "LF";
        authorID = "0";
        version = "0.1.0";
        extra = 0;
        type = "mod";
        inputs = "LFHeliCore/inputs.xml";
        // FLIR F0 uses MissionGameplay only as a safe per-frame camera bridge.
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class gameScriptModule
            {
                value = "";
                files[] = {"LFHeliCore/scripts/3_game"};
            };
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeliCore/scripts/4_world"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"LFHeliCore/scripts/5_Mission"};
            };
        };
    };
};

class CfgVehicles
{
    class OffroadHatchback;   // external base (DZ_Vehicles_Wheeled)
    class Crew;               // nested Crew override base (same config scope)

    // Generic flyable base body. Inherits OffroadHatchback's .p3d, wheels,
    // SimulationModule, crew/get-in and DamageSystem (so E31 GlobalHealth is
    // satisfied by inheritance, not redeclared). Script behaviour is bound to
    // the LFHeli_Placeholder script class (extends LFHeli_Base : CarScript);
    // the OffroadHatchback *script* class is not on that chain, so the flight
    // tick fully replaces the car behaviour. Content packs extend THIS class
    // and override model + Crew + AnimationSources for their airframe.
    class LFHeli_Placeholder : OffroadHatchback
    {
        scope = 2;
        displayName = "LFHeli Placeholder";
        descriptionShort = "LFHeli generic flyable base (framework). Airframes ship as content packs.";
    };
};

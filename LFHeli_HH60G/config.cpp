////////////////////////////////////////////////////////////////////
// config.cpp - LFHeli_HH60G (content pack)
//
// HH-60G Pave Hawk (GTA import) as a CONTENT PACK on top of LFHeliCore.
// requiredAddons LFHeliCore for the flight logic + the LFHeli_Placeholder base
// class + its script binding. The two prototype classes keep their original wiring.
// Only the Armed class adds the side gunners.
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
        units[] = {"LFHeli_HH60G","LFHeli_HH60G_V18","LFHeli_HH60G_Armed", "LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4"};
        weapons[] = {};
        requiredVersion = 0.1;
        // LFHeliCore provides LFHeli_Placeholder (config base + script binding)
        // and pulls in the DZ_* wheeled-vehicle addons transitively.
        requiredAddons[] = {"LFHeliCore","DZ_Weapons_Ammunition","DZ_Weapons_Projectiles"};
        author = "LF";
        version = "0.2.0";
    };
};

class CfgMods
{
    class LFHeli_HH60G
    {
        dir = "LFHeli_HH60G";
        name = "LFHeli | HH-60G Pave Hawk";
        type = "mod";
        inputs = "LFHeli_HH60G/inputs.xml";
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli_HH60G/scripts/4_World"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"LFHeli_HH60G/scripts/5_Mission"};
            };
        };
    };
};

class CfgSoundShaders
{
    class LFHH_DoorGun_Shader
    {
        samples[] =
        {
            {"DZ\sounds\weapons\firearms\fn_fal\fnfal_close_shot_01",1},
            {"DZ\sounds\weapons\firearms\fn_fal\fnfal_close_shot_02",1},
            {"DZ\sounds\weapons\firearms\fn_fal\fnfal_close_shot_03",1}
        };
        volume = 0.62;
        range = 285;
        rangeCurve[] = {{0,1},{16,0.82},{70,0.35},{180,0.12},{285,0}};
    };
};
class CfgSoundSets
{
    class LFHH_DoorGun_Set
    {
        soundShaders[] = {"LFHH_DoorGun_Shader"};
        spatial = 1;
        loop = 0;
        doppler = 0;
    };
};

class CfgSlots
{
    class Slot_LFHH_Door_1
    {
        name = "LFHH_Door_1";
        displayName = "$STR_LFHH_LEFTFRONT";
        selection = "door_1";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
    class Slot_LFHH_Door_2
    {
        name = "LFHH_Door_2";
        displayName = "$STR_LFHH_RIGHTFRONT";
        selection = "door_2";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
    class Slot_LFHH_Door_3
    {
        name = "LFHH_Door_3";
        displayName = "$STR_LFHH_LEFTSLIDE";
        selection = "door_3";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
    class Slot_LFHH_Door_4
    {
        name = "LFHH_Door_4";
        displayName = "$STR_LFHH_RIGHTSLIDE";
        selection = "door_4";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
};

class CfgNonAIVehicles
{
    class ProxyVehiclePart;
    class ProxyPH_door_1 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\models\PH_door_1.p3d";
        inventorySlot = "LFHH_Door_1";
    };
    class ProxyPH_door_2 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\models\PH_door_2.p3d";
        inventorySlot = "LFHH_Door_2";
    };
    class ProxyPH_door_3 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\models\PH_door_3.p3d";
        inventorySlot = "LFHH_Door_3";
    };
    class ProxyPH_door_4 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\models\PH_door_4.p3d";
        inventorySlot = "LFHH_Door_4";
    };
};

class CfgVehicles
{
    class CarDoor;
    class LFHH_Door_1 : CarDoor
    {
        scope = 2;
        displayName = "$STR_LFHH_LEFTFRONT";
        descriptionShort = "$STR_LFHH_REPLACE";
        model = "\LFHeli_HH60G\models\PH_door_1.p3d";
        inventorySlot[] = {"LFHH_Door_1"};
        weight = 15000;
        rotationFlags = 8;
    };
    class LFHH_Door_2 : CarDoor
    {
        scope = 2;
        displayName = "$STR_LFHH_RIGHTFRONT";
        descriptionShort = "$STR_LFHH_REPLACE";
        model = "\LFHeli_HH60G\models\PH_door_2.p3d";
        inventorySlot[] = {"LFHH_Door_2"};
        weight = 15000;
        rotationFlags = 8;
    };
    class LFHH_Door_3 : CarDoor
    {
        scope = 2;
        displayName = "$STR_LFHH_LEFTSLIDE";
        descriptionShort = "$STR_LFHH_REPLACE";
        model = "\LFHeli_HH60G\models\PH_door_3.p3d";
        inventorySlot[] = {"LFHH_Door_3"};
        weight = 15000;
        rotationFlags = 8;
    };
    class LFHH_Door_4 : CarDoor
    {
        scope = 2;
        displayName = "$STR_LFHH_RIGHTSLIDE";
        descriptionShort = "$STR_LFHH_REPLACE";
        model = "\LFHeli_HH60G\models\PH_door_4.p3d";
        inventorySlot[] = {"LFHH_Door_4"};
        weight = 15000;
        rotationFlags = 8;
    };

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

    class SimulationModule;
    class LFHeli_HH60G_Armed : LFHeli_HH60G
    {
        scope = 2;
        displayName = "HH-60G Pave Hawk | M240";
        descriptionShort = "$STR_LFHH_DESC";
        model = "\LFHeli_HH60G\models\PaveHawk.p3d";
        lfheliAglOriginShiftM = 0;
        lfheliHasFlir = 0;
        // A released bank stays, cruise drag for a 180 km/h top speed, one flight hour per tank.
        lfheliRollHold = 1;
        lfheliCruiseDrag = 0.0024;
        lfheliPredictCollective = 1;
        lfheliFuelHours = 1;
        fuelCapacity = 150;
        attachments[] = {"CarBattery", "SparkPlug", "Reflector_1_1", "Reflector_2_1", "LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4"};
        hiddenSelections[] = {};
        hiddenSelectionsTextures[] = {};
        hiddenSelectionsMaterials[] = {};
        class Cargo
        {
            itemsCargoSize[] = {10,6};
            allowOwnedCargoManipulation = 1;
        };
        class GUIInventoryAttachmentsProps
        {
            class Engine
            {
                name = "$STR_attachment_Engine0";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_engine";
                attachmentSlots[] = {"CarBattery", "SparkPlug"};
            };
            class Body
            {
                name = "$STR_LFHH_LIGHT";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_body";
                attachmentSlots[] = {"Reflector_1_1", "Reflector_2_1"};
            };
            class Doors
            {
                name = "$STR_LFHH_DOORS";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_body";
                attachmentSlots[] = {"LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4"};
            };
        };
        // Preserve the names consumed by CarScript while replacing the inherited
        // road-car zones and paint. The exposed rotor targets are the actual hubs.
        class DamageSystem
        {
            class GlobalHealth
            {
                class Health
                {
                    hitpoints = 1000;
                    healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                };
            };
            class DamageZones
            {
                class Chassis
                {
                    displayName = "$STR_LFHH_FUSELAGE";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_chassis"};
                    memoryPoints[] = {"dmgZone_chassis"};
                    class Health
                    {
                        hitpoints = 1500;
                        transferToGlobalCoef = 0.8;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class Engine
                {
                    displayName = "$STR_LFHH_ENGINE";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_engine"};
                    memoryPoints[] = {"dmgZone_engine"};
                    class Health
                    {
                        hitpoints = 1000;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class FuelTank
                {
                    displayName = "$STR_LFHH_FUEL";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_fuelTank"};
                    memoryPoints[] = {"dmgZone_fuelTank"};
                    class Health
                    {
                        hitpoints = 500;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class MainRotor
                {
                    displayName = "$STR_LFHH_MAINROTOR";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_mainRotor"};
                    memoryPoints[] = {"dmgZone_mainRotor"};
                    class Health
                    {
                        hitpoints = 700;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class TailRotor
                {
                    displayName = "$STR_LFHH_TAILROTOR";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_tailRotor"};
                    memoryPoints[] = {"dmgZone_tailRotor"};
                    class Health
                    {
                        hitpoints = 350;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class WindowFront
                {
                    displayName = "$STR_LFHH_GLASS";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_windowFront"};
                    memoryPoints[] = {"dmgZone_windowFront"};
                    class Health
                    {
                        hitpoints = 120;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {};
                    inventorySlotsCoefs[] = {};
                };
                class Reflector_1_1
                {
                    displayName = "$STR_LFHH_LEFTLAMP";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_lights_1_1"};
                    memoryPoints[] = {"dmgZone_lights_1_1"};
                    class Health
                    {
                        hitpoints = 10;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {"Reflector_1_1"};
                    inventorySlotsCoefs[] = {1};
                };
                class Reflector_2_1
                {
                    displayName = "$STR_LFHH_RIGHTLAMP";
                    fatalInjuryCoef = -1;
                    componentNames[] = {"dmgZone_lights_2_1"};
                    memoryPoints[] = {"dmgZone_lights_2_1"};
                    class Health
                    {
                        hitpoints = 10;
                        transferToGlobalCoef = 0;
                        healthLevels[] = {{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
                    };
                    inventorySlots[] = {"Reflector_2_1"};
                    inventorySlotsCoefs[] = {1};
                };
            };
        };
        class SimulationModule : SimulationModule
        {
            class Gearbox
            {
                type = "GEARBOX_AUTOMATIC";
                reverse = 1;
                ratios[] = {1};
            };
        };
        class AnimationSources : AnimationSources
        {
            class ph_yaw_l { source = "user"; animPeriod = 0.001; initPhase = 0.5; };
            class ph_pitch_l : ph_yaw_l {};
            class ph_yaw_r : ph_yaw_l {};
            class ph_pitch_r : ph_yaw_l {};
        };
    };
};

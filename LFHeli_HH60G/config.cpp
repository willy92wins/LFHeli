////////////////////////////////////////////////////////////////////
// config.cpp - LFHeli_HH60G (content pack)
//
// HH-60G Pave Hawk (GTA import) as a CONTENT PACK on top of LFHeliCore.
// requiredAddons LFHeliCore for the flight logic + the LFHeli_Placeholder base
// class + its script binding. The two prototype classes keep their original wiring.
// Only the Armed class adds the side gunners, and the Cargo class, on top of it, trades the
// rear row of seats for six barrel slots.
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
        units[] = {"LFHeli_HH60G","LFHeli_HH60G_V18","LFHeli_HH60G_Armed", "LFHeli_HH60G_Cargo", "LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4", "LFHH_FeedBox"};
        weapons[] = {};
        requiredVersion = 0.1;
        // LFHeliCore provides LFHeli_Placeholder (config base + script binding)
        // and pulls in the DZ_* wheeled-vehicle addons transitively.
        requiredAddons[] = {"LFHeliCore","DZ_Weapons_Ammunition","DZ_Weapons_Projectiles","DZ_Gear_Containers","DZ_Gear_Cooking"};
        author = "LF";
        version = "0.3.0";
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
    class Slot_LFHH_FeedL
    {
        name = "LFHH_FeedL";
        displayName = "$STR_LFHH_FEEDL";
        ghostIcon = "set:dayz_inventory image:bullets";
    };
    class Slot_LFHH_FeedR
    {
        name = "LFHH_FeedR";
        displayName = "$STR_LFHH_FEEDR";
        ghostIcon = "set:dayz_inventory image:bullets";
    };
    // The first four barrels use the slots of the M3S, which every barrel of the game fits.
    class Slot_LFHH_Barrel5
    {
        name = "LFHH_Barrel5";
        displayName = "#STR_CfgBarrel0";
        ghostIcon = "set:dayz_inventory image:barrel";
    };
    class Slot_LFHH_Barrel6
    {
        name = "LFHH_Barrel6";
        displayName = "#STR_CfgBarrel0";
        ghostIcon = "set:dayz_inventory image:barrel";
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
    class Proxylfhh_barrel_1 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_1.p3d";
        inventorySlot = "Truck_01_Barrel1";
    };
    class Proxylfhh_barrel_2 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_2.p3d";
        inventorySlot = "Truck_01_Barrel2";
    };
    class Proxylfhh_barrel_3 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_3.p3d";
        inventorySlot = "Truck_01_Barrel3";
    };
    class Proxylfhh_barrel_4 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_4.p3d";
        inventorySlot = "Truck_01_Barrel4";
    };
    class Proxylfhh_barrel_5 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_5.p3d";
        inventorySlot = "LFHH_Barrel5";
    };
    class Proxylfhh_barrel_6 : ProxyVehiclePart
    {
        scope = 2;
        model = "\LFHeli_HH60G\proxies\lfhh_barrel_6.p3d";
        inventorySlot = "LFHH_Barrel6";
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

    // Ammunition of a door gun: a box per gun, fixed to the helicopter, with its own grid.
    class Container_Base;
    class LFHH_FeedBox : Container_Base
    {
        scope = 2;
        displayName = "$STR_LFHH_BOX";
        descriptionShort = "$STR_LFHH_BOX_DESC";
        model = "\LFHeli_HH60G\models\LFHH_FeedBox.p3d";
        inventorySlot[] = {"LFHH_FeedL", "LFHH_FeedR"};
        weight = 6000;
        itemSize[] = {5,4};
        canBeDigged = 0;
        soundImpactType = "metal";
        class Cargo
        {
            itemsCargoSize[] = {5,4};
            openable = 0;
            allowOwnedCargoManipulation = 1;
        };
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
        };
    };

    // The two barrel slots of the Cargo class that the M3S does not have.
    class Barrel_ColorBase : Container_Base
    {
        inventorySlot[] += {"LFHH_Barrel5", "LFHH_Barrel6"};
    };
    class FireplaceBase;
    class BarrelHoles_ColorBase : FireplaceBase
    {
        inventorySlot[] += {"LFHH_Barrel5", "LFHH_Barrel6"};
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
        lfheliCrewSeatCount = 13;
        lfheliAglOriginShiftM = 0;
        // The copilot has the sight of the ball under the nose: lfhh_sight.c.
        lfheliHasFlir = 1;
        // The blades stay solid at speed instead of swapping to the motion blur meshes.
        lfheliRotorBlurSwap = 0;
        // A released bank stays, cruise drag for a 180 km/h top speed, one flight hour per tank.
        lfheliRollHold = 1;
        lfheliCruiseDrag = 0.0024;
        lfheliPredictCollective = 1;
        lfheliFuelHours = 1;
        fuelCapacity = 150;
        attachments[] = {"CarBattery", "SparkPlug", "Reflector_1_1", "Reflector_2_1", "LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4", "LFHH_FeedL", "LFHH_FeedR"};
        hiddenSelections[] = {};
        hiddenSelectionsTextures[] = {};
        hiddenSelectionsMaterials[] = {};
        // Every seat is listed: a class that inherits this one and lists fewer has fewer seats.
        class Crew
        {
            class Driver   { actionSel = "seat_driver"; proxyPos = "crewDriver"; getInPos = "pos_driver"; getInDir = "pos_driver_dir"; isDriver = 1; };
            class CoDriver { actionSel = "seat_coDriver"; proxyPos = "crewCoDriver"; getInPos = "pos_coDriver"; getInDir = "pos_coDriver_dir"; isDriver = 0; };
            class Cargo1   { actionSel = "seat_gunnerL"; proxyPos = "crewGunnerL"; getInPos = "pos_gunner_l"; getInDir = "pos_gunner_l_dir"; isDriver = 0; };
            class Cargo2   { actionSel = "seat_gunnerR"; proxyPos = "crewGunnerR"; getInPos = "pos_gunner_r"; getInDir = "pos_gunner_r_dir"; isDriver = 0; };
            class Cargo3   { actionSel = "seat_cargo1"; proxyPos = "crewCargo1"; getInPos = "pos_cargo1"; getInDir = "pos_cargo1_dir"; isDriver = 0; };
            class Cargo4   { actionSel = "seat_cargo2"; proxyPos = "crewCargo2"; getInPos = "pos_cargo2"; getInDir = "pos_cargo2_dir"; isDriver = 0; };
            class Cargo5   { actionSel = "seat_cargo3"; proxyPos = "crewCargo3"; getInPos = "pos_cargo3"; getInDir = "pos_cargo3_dir"; isDriver = 0; };
            class Cargo6   { actionSel = "seat_cargo4"; proxyPos = "crewCargo4"; getInPos = "pos_cargo4"; getInDir = "pos_cargo4_dir"; isDriver = 0; };
            class Cargo7   { actionSel = "seat_cargo5"; proxyPos = "crewCargo5"; getInPos = "pos_cargo5"; getInDir = "pos_cargo5_dir"; isDriver = 0; };
            class Cargo8   { actionSel = "seat_cargo6"; proxyPos = "crewCargo6"; getInPos = "pos_cargo6"; getInDir = "pos_cargo6_dir"; isDriver = 0; };
            class Cargo9   { actionSel = "seat_cargo7"; proxyPos = "crewCargo7"; getInPos = "pos_cargo7"; getInDir = "pos_cargo7_dir"; isDriver = 0; };
            class Cargo10  { actionSel = "seat_cargo8"; proxyPos = "crewCargo8"; getInPos = "pos_cargo8"; getInDir = "pos_cargo8_dir"; isDriver = 0; };
            class Cargo11  { actionSel = "seat_cargo9"; proxyPos = "crewCargo9"; getInPos = "pos_cargo9"; getInDir = "pos_cargo9_dir"; isDriver = 0; };
        };
        class Cargo
        {
            itemsCargoSize[] = {10,30};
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
            class Guns
            {
                name = "$STR_LFHH_GUNS";
                description = "";
                icon = "set:dayz_inventory image:bullets";
                attachmentSlots[] = {"LFHH_FeedL", "LFHH_FeedR"};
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
            // The core tilts a ball with its sight. The one of this model is fixed.
            class flir_pitch : ph_yaw_l {};
        };
    };

    // The same helicopter without the rear row of seats, with room for six barrels in its place.
    class LFHeli_HH60G_Cargo : LFHeli_HH60G_Armed
    {
        scope = 2;
        displayName = "$STR_LFHH_NAME_DRUMS";
        descriptionShort = "$STR_LFHH_DESC_DRUMS";
        model = "\LFHeli_HH60G\models\PaveHawk_C.p3d";
        lfheliCrewSeatCount = 10;
        attachments[] = {"CarBattery", "SparkPlug", "Reflector_1_1", "Reflector_2_1", "LFHH_Door_1", "LFHH_Door_2", "LFHH_Door_3", "LFHH_Door_4", "LFHH_FeedL", "LFHH_FeedR", "Truck_01_Barrel1", "Truck_01_Barrel2", "Truck_01_Barrel3", "Truck_01_Barrel4", "LFHH_Barrel5", "LFHH_Barrel6"};
        class Crew
        {
            class Driver   { actionSel = "seat_driver"; proxyPos = "crewDriver"; getInPos = "pos_driver"; getInDir = "pos_driver_dir"; isDriver = 1; };
            class CoDriver { actionSel = "seat_coDriver"; proxyPos = "crewCoDriver"; getInPos = "pos_coDriver"; getInDir = "pos_coDriver_dir"; isDriver = 0; };
            class Cargo1   { actionSel = "seat_gunnerL"; proxyPos = "crewGunnerL"; getInPos = "pos_gunner_l"; getInDir = "pos_gunner_l_dir"; isDriver = 0; };
            class Cargo2   { actionSel = "seat_gunnerR"; proxyPos = "crewGunnerR"; getInPos = "pos_gunner_r"; getInDir = "pos_gunner_r_dir"; isDriver = 0; };
            class Cargo3   { actionSel = "seat_cargo1"; proxyPos = "crewCargo1"; getInPos = "pos_cargo1"; getInDir = "pos_cargo1_dir"; isDriver = 0; };
            class Cargo4   { actionSel = "seat_cargo2"; proxyPos = "crewCargo2"; getInPos = "pos_cargo2"; getInDir = "pos_cargo2_dir"; isDriver = 0; };
            class Cargo5   { actionSel = "seat_cargo3"; proxyPos = "crewCargo3"; getInPos = "pos_cargo3"; getInDir = "pos_cargo3_dir"; isDriver = 0; };
            class Cargo6   { actionSel = "seat_cargo4"; proxyPos = "crewCargo4"; getInPos = "pos_cargo4"; getInDir = "pos_cargo4_dir"; isDriver = 0; };
            class Cargo7   { actionSel = "seat_cargo5"; proxyPos = "crewCargo5"; getInPos = "pos_cargo5"; getInDir = "pos_cargo5_dir"; isDriver = 0; };
            class Cargo8   { actionSel = "seat_cargo6"; proxyPos = "crewCargo6"; getInPos = "pos_cargo6"; getInDir = "pos_cargo6_dir"; isDriver = 0; };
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
            class Guns
            {
                name = "$STR_LFHH_GUNS";
                description = "";
                icon = "set:dayz_inventory image:bullets";
                attachmentSlots[] = {"LFHH_FeedL", "LFHH_FeedR"};
            };
            class Barrels
            {
                name = "$STR_attachment_containers0";
                description = "";
                icon = "set:dayz_inventory image:cat_common_cargo";
                attachmentSlots[] = {"Truck_01_Barrel1", "Truck_01_Barrel2", "Truck_01_Barrel3", "Truck_01_Barrel4", "LFHH_Barrel5", "LFHH_Barrel6"};
            };
        };
    };
};

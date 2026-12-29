class CfgPatches
{
    class LFHeli_V22
    {
        units[] = {"LFHeli_V22"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"LFHeliCore","DZ_Data","DZ_Vehicles_Parts","DZ_Vehicles_Wheeled"};
    };
};
class CfgMods
{
    class LFHeli_V22
    {
        dir = "LFHeli_V22";
        name = "LFHeli | V-22 Osprey";
        type = "mod";
        dependencies[] = {"World"};
        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli_V22/scripts/4_World"};
            };
        };
    };
};
class CfgVehicles
{
    class LFHeli_Placeholder;
    class Crew;
    class SimulationModule;
    class LFHeli_V22: LFHeli_Placeholder
    {
        scope = 2;
        displayName = "V-22 Osprey";
        descriptionShort = "Transporte de rotores basculantes. Bodega para quad y rampa trasera.";
        model = "\LFHeli_V22\LFHeli_V22.p3d";
        lfheliAglOriginShiftM = 1.8;
        // A released bank stays, cruise drag for a 200 km/h top speed, one flight hour per tank.
        lfheliRollHold = 1;
        lfheliCruiseDrag = 0.0017;
        lfheliPredictCollective = 1;
        lfheliFuelHours = 1;
        fuelCapacity = 240;
        animPhysDetachSpeed = 100;
        lfheliHasFlir = 0;
        lfheliCrewSeatCount = 10;
        lfheliRotorBlurSwap = 0;
        attachments[] = {"CarBattery","CarRadiator","SparkPlug","Reflector_1_1","Reflector_2_1"};
        hiddenSelections[] = {"airframe"};
        hiddenSelectionsTextures[] = {"LFHeli_V22\data\airframe_co.paa"};
        hiddenSelectionsMaterials[] = {"LFHeli_V22\data\airframe.rvmat"};
        frontReflectorMatOff = "LFHeli_V22\data\airframe.rvmat";
        frontReflectorMatOn = "LFHeli_V22\data\airframe.rvmat";
        // Only this airframe's own slots. Without it the panel is the Niva's, with its hood, doors
        // and wheels. CarRadiator stays in attachments[] for airframes saved with one.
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
                name = "$STR_attachment_Body0";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_body";
                attachmentSlots[] = {"Reflector_1_1", "Reflector_2_1"};
            };
        };
        class Crew: Crew
        {
            class Driver
            {
                actionSel = "seat_driver";
                proxyPos = "crewDriver";
                getInPos = "pos_driver";
                getInDir = "pos_driver_dir";
                isDriver = 1;
            };
            class CoDriver
            {
                actionSel = "seat_coDriver";
                proxyPos = "crewCoDriver";
                getInPos = "pos_coDriver";
                getInDir = "pos_coDriver_dir";
                isDriver = 0;
            };
            class Cargo1
            {
                actionSel = "seat_gunnerL";
                proxyPos = "crewGunnerL";
                getInPos = "pos_gunner_l";
                getInDir = "pos_gunner_l_dir";
                isDriver = 0;
            };
            class Cargo2
            {
                actionSel = "seat_gunnerR";
                proxyPos = "crewGunnerR";
                getInPos = "pos_gunner_r";
                getInDir = "pos_gunner_r_dir";
                isDriver = 0;
            };
            class Cargo3
            {
                actionSel = "seat_cargo1";
                proxyPos = "crewCargo1";
                getInPos = "pos_cargo1";
                getInDir = "pos_cargo1_dir";
                isDriver = 0;
            };
            class Cargo4
            {
                actionSel = "seat_cargo2";
                proxyPos = "crewCargo2";
                getInPos = "pos_cargo2";
                getInDir = "pos_cargo2_dir";
                isDriver = 0;
            };
            class Cargo5
            {
                actionSel = "seat_cargo3";
                proxyPos = "crewCargo3";
                getInPos = "pos_cargo3";
                getInDir = "pos_cargo3_dir";
                isDriver = 0;
            };
            class Cargo6
            {
                actionSel = "seat_cargo4";
                proxyPos = "crewCargo4";
                getInPos = "pos_cargo4";
                getInDir = "pos_cargo4_dir";
                isDriver = 0;
            };
            class Cargo7
            {
                actionSel = "seat_cargo5";
                proxyPos = "crewCargo5";
                getInPos = "pos_cargo5";
                getInDir = "pos_cargo5_dir";
                isDriver = 0;
            };
            class Cargo8
            {
                actionSel = "seat_cargo6";
                proxyPos = "crewCargo6";
                getInPos = "pos_cargo6";
                getInDir = "pos_cargo6_dir";
                isDriver = 0;
            };
        };
        class SimulationModule: SimulationModule
        {
            class Gearbox
            {
                type = "GEARBOX_AUTOMATIC";
                reverse = 1;
                ratios[] = {1};
            };
        };
        class AnimationSources
        {
            class main_rotor_spin { source = "user"; animPeriod = 0.001; initPhase = 0; };
            class tail_rotor_spin: main_rotor_spin {};
            class nacelle_tilt: main_rotor_spin {};
            class cargo_hide { source = "user"; animPeriod = 0.001; initPhase = 1; };
            class door_1_open { source = "user"; animPeriod = 2.4; initPhase = 0; };
            class door_2_open: door_1_open {};
        };
    };
};

class CfgPatches
{
    class LFHeli_Gaviota
    {
        units[] = {"LFHeli_Gaviota"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"LFHeliCore","DZ_Gear_Camping","DZ_Vehicles_Parts","DZ_Gear_Containers","DZ_Gear_Tools","DZ_Structures","DZ_Vehicles_Wheeled"};
    };
};
class CfgMods
{
    class LFHeli_Gaviota
    {
        dir = "LFHeli_Gaviota";
        name = "LFHeli | Gaviota B-07";
        type = "mod";
        dependencies[] = {"World"};
        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli_Gaviota/scripts/4_World"};
            };
        };
    };
};
class CfgSlots
{
    class Slot_LFGaviotaDrive
    {
        name = "LFGaviotaDrive";
        displayName = "$STR_CfgVehicles_PowerGenerator0";
        selection = "lf_generator";
        ghostIcon = "set:dayz_inventory image:cat_vehicle_engine";
    };
};
class CfgNonAIVehicles
{
    class ProxyPart;
    class ProxyPower_generator: ProxyPart
    {
        model = "\DZ\gear\camping\power_generator.p3d";
        inventorySlot = "LFGaviotaDrive";
        reversed = 0;
    };
};
class CfgVehicles
{
    class Inventory_Base;
    class PowerGenerator: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaDrive"};
    };
    class LFHeli_Placeholder;
    class Crew;
    class SimulationModule;
    class LFHeli_Gaviota: LFHeli_Placeholder
    {
        scope = 2;
        displayName = "Gaviota B-07";
        descriptionShort = "Helicoptero artesanal monoplaza. Monta la bujia en el generador y coloca una bateria de coche. Reposta en el bidon verde.";
        model = "\LFHeli_Gaviota\LFHeli_Gaviota.p3d";
        lfheliAglOriginShiftM = 0.96;
        lfheliHasFlir = 0;
        lfheliCrewSeatCount = 1;
        lfheliRotorBlurSwap = 0;
        // The pilot flies the same step as the server, lever included, and the corrections are
        // spread out (LFHeliOwnerSync).
        lfheliPredictCollective = 1;
        fuelCapacity = 18;
        attachments[] = {"CarBattery","LFGaviotaDrive"};
        hiddenSelections[] = {"airframe"};
        hiddenSelectionsTextures[] = {"LFHeli_Gaviota\data\airframe_co.paa"};
        hiddenSelectionsMaterials[] = {"LFHeli_Gaviota\data\airframe.rvmat"};
        // CarScript writes the front left lamp material to slot zero.
        frontReflectorMatOff = "LFHeli_Gaviota\data\airframe.rvmat";
        frontReflectorMatOn = "LFHeli_Gaviota\data\airframe.rvmat";
        class Cargo
        {
            itemsCargoSize[] = {4,3};
            allowOwnedCargoManipulation = 1;
        };
        class GUIInventoryAttachmentsProps
        {
            class Engine
            {
                name = "$STR_attachment_Engine0";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_engine";
                attachmentSlots[] = {"LFGaviotaDrive","CarBattery"};
            };
            class Body { attachmentSlots[] = {}; };
            class Chassis { attachmentSlots[] = {}; };
        };
        class Crew: Crew
        {
            delete CoDriver;
            delete Cargo1;
            delete Cargo2;

            class Driver
            {
                actionSel = "seat_driver";
                proxyPos = "crewDriver";
                getInPos = "pos_driver";
                getInDir = "pos_driver_dir";
                isDriver = 1;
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
            class main_rotor_spin
            {
                source = "user";
                animPeriod = 0.001;
                initPhase = 0;
            };
            class tail_rotor_spin: main_rotor_spin {};
            class dial_spd: main_rotor_spin {};
            class dial_agl: main_rotor_spin {};
            class dial_rpm: main_rotor_spin {};
            class dial_gas: main_rotor_spin {};
            class stick_roll: main_rotor_spin { initPhase = 0.5; };
            class stick_pitch: stick_roll {};
            class pedals: stick_roll {};
            class collective: main_rotor_spin {};
        };
    };
};

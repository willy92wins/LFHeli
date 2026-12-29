class CfgPatches
{
    class LFHeli_ScrapDuo
    {
        units[] = {"LFHeli_ScrapDuo", "LFScrap_DuoKit"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"LFHeliCore", "LFHeli_Scrap", "DZ_Data", "DZ_Scripts", "DZ_Vehicles_Parts", "DZ_Vehicles_Wheeled"};
    };
};
class CfgMods
{
    class LFHeli_ScrapDuo
    {
        dir = "LFHeli_ScrapDuo";
        name = "LFHeli | Scrap Heli Duo";
        type = "mod";
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli_ScrapDuo/scripts/4_World"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"LFHeli_ScrapDuo/scripts/5_Mission"};
            };
        };
    };
};
class CfgVehicles
{
    class Inventory_Base;
    class LFScrap_DuoKit: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFSCRAPDUO_KIT";
        descriptionShort = "$STR_LFSCRAPDUO_KIT_DESC";
        model = "\LFHeli_ScrapDuo\LFScrap_DuoKit.p3d";
        weight = 32000;
        itemSize[] = {10, 8};
        itemBehaviour = 0;
        rotationFlags = 2;
        physLayer = "item_large";
    };
    class LFHeli_Placeholder;
    class Crew;
    class SimulationModule;
    // The slots, the kits and the textures are the ones of LFHeli_Scrap.
    class LFHeli_ScrapDuo: LFHeli_Placeholder
    {
        scope = 2;
        displayName = "$STR_LFSCRAPDUO_NAME";
        descriptionShort = "$STR_LFSCRAPDUO_DESC";
        model = "\LFHeli_ScrapDuo\LFHeli_ScrapDuo.p3d";
        lfheliAglOriginShiftM = 0.90;
        lfheliHasFlir = 0;
        lfheliCrewSeatCount = 2;
        lfheliRotorBlurSwap = 0;
        // Pilot and server fly the same step and the corrections are spread out (LFHeliOwnerSync).
        lfheliOwnerExact = 1;
        lfheliFuelHours = 1;
        fuelCapacity = 36;
        attachments[] = {"CarBattery", "SparkPlug", "LFScrap_MagnetSlot", "LFScrap_CropSlot", "LFScrap_SidesSlot", "LFScrap_FTSlot"};
        hiddenSelections[] = {"airframe"};
        hiddenSelectionsTextures[] = {"LFHeli_Scrap\data\body_co.paa"};
        hiddenSelectionsMaterials[] = {"LFHeli_Scrap\data\body.rvmat"};
        // CarScript writes the front left lamp material to slot zero.
        frontReflectorMatOff = "LFHeli_Scrap\data\body.rvmat";
        frontReflectorMatOn = "LFHeli_Scrap\data\body.rvmat";
        class Cargo
        {
            itemsCargoSize[] = {4,6};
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
                name = "Scrap kits";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_body";
                attachmentSlots[] = {"LFScrap_MagnetSlot", "LFScrap_CropSlot", "LFScrap_SidesSlot", "LFScrap_FTSlot"};
            };
        };
        class Crew: Crew
        {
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
            class CoDriver
            {
                actionSel = "seat_codriver";
                proxyPos = "crewCoDriver";
                getInPos = "pos_codriver";
                getInDir = "pos_codriver_dir";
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
            class main_rotor_spin
            {
                source = "user";
                animPeriod = 0.001;
                initPhase = 0;
            };
            class tail_rotor_spin: main_rotor_spin {};
            class pedals: main_rotor_spin { initPhase = 0.5; };
            class collective: main_rotor_spin {};
        };
    };
};

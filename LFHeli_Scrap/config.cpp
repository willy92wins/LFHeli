class CfgPatches
{
    class LFHeli_Scrap
    {
        units[] = {"LFHeli_Scrap", "LFScrap_Crop", "LFScrap_Magnet", "LFScrap_FT", "LFScrap_Sides"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"LFHeliCore", "DZ_Data", "DZ_Scripts", "DZ_Vehicles_Parts", "DZ_Vehicles_Wheeled"};
    };
};
class CfgMods
{
    class LFHeli_Scrap
    {
        dir = "LFHeli_Scrap";
        name = "LFHeli | Scrap Heli";
        type = "mod";
        inputs = "LFHeli_Scrap/inputs.xml";
        dependencies[] = {"Game", "World", "Mission"};
        class defs
        {
            class gameScriptModule
            {
                value = "";
                files[] = {"LFHeli_Scrap/scripts/3_Game"};
            };
            class missionScriptModule
            {
                value = "";
                files[] = {"LFHeli_Scrap/scripts/5_Mission"};
            };
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli_Scrap/scripts/4_World"};
            };
        };
    };
};
// Script-driven positional audio. Use the installed samples without weapon-only controllers.
class CfgSoundShaders
{
    class LFK_Sides_SoundShader
    {
        samples[] =
        {
            {"DZ\sounds\weapons\firearms\M4A1\Wpn_M4A1_Shot_Close_01",1},
            {"DZ\sounds\weapons\firearms\M4A1\Wpn_M4A1_Shot_Close_02",1},
            {"DZ\sounds\weapons\firearms\M4A1\Wpn_M4A1_Shot_Close_03",1},
            {"DZ\sounds\weapons\firearms\M4A1\Wpn_M4A1_Shot_Close_04",1}
        };
        volume = 0.6;
        range = 200;
        rangeCurve[] = {{0,1},{12,0.82},{55,0.38},{140,0.1},{200,0}};
    };
};
class CfgSoundSets
{
    class LFK_Sides_SoundSet
    {
        soundShaders[] = {"LFK_Sides_SoundShader"};
        spatial = 1;
        loop = 0;
        doppler = 0;
    };
};
class CfgSlots
{
    class Slot_LFScrap_MagnetSlot
    {
        name = "LFScrap_MagnetSlot";
        displayName = "$STR_LFSCRAP_MAG";
        selection = "ls_magnet";
        ghostIcon = "set:dayz_inventory image:hook";
    };
    class Slot_LFScrap_CropSlot
    {
        name = "LFScrap_CropSlot";
        displayName = "$STR_LFSCRAP_CROP";
        selection = "ls_crop";
        ghostIcon = "set:dayz_inventory image:canteen";
    };
    class Slot_LFScrap_SidesSlot
    {
        name = "LFScrap_SidesSlot";
        displayName = "$STR_LFSCRAP_MG";
        selection = "ls_sides";
        ghostIcon = "set:dayz_inventory image:magazine";
    };
    class Slot_LFScrap_FTSlot
    {
        name = "LFScrap_FTSlot";
        displayName = "$STR_LFSCRAP_FT";
        selection = "ls_ft";
        ghostIcon = "set:dayz_inventory image:cat_fp_fuel";
    };
};
class CfgNonAIVehicles
{
    class ProxyPart;
    class ProxyLFScrap_Magnet: ProxyPart
    {
        model = "\LFHeli_Scrap\LFScrap_Magnet.p3d";
        inventorySlot = "LFScrap_MagnetSlot";
        autocenter = 0;
        reversed = 0;
    };
    class ProxyLFScrap_Crop: ProxyPart
    {
        model = "\LFHeli_Scrap\LFScrap_Crop.p3d";
        inventorySlot = "LFScrap_CropSlot";
        autocenter = 0;
        reversed = 0;
    };
    class ProxyLFScrap_Sides: ProxyPart
    {
        model = "\LFHeli_Scrap\LFScrap_Sides.p3d";
        inventorySlot = "LFScrap_SidesSlot";
        autocenter = 0;
        reversed = 0;
    };
    class ProxyLFScrap_FT: ProxyPart
    {
        model = "\LFHeli_Scrap\LFScrap_FT.p3d";
        inventorySlot = "LFScrap_FTSlot";
        autocenter = 0;
        reversed = 0;
    };
};
class CfgVehicles
{
    class Inventory_Base;
    class LFScrap_Magnet: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFSCRAP_MAG";
        descriptionShort = "$STR_LFSCRAP_DESC_MAG";
        model = "\LFHeli_Scrap\LFScrap_Magnet.p3d";
        inventorySlot[] = {"LFScrap_MagnetSlot"};
        weight = 20000;
        itemSize[] = {10, 7};
        itemBehaviour = 0;
        rotationFlags = 8;
        physLayer = "item_large";
    };
    class LFScrap_Crop: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFSCRAP_CROP";
        descriptionShort = "$STR_LFSCRAP_DESC_CROP";
        model = "\LFHeli_Scrap\LFScrap_Crop.p3d";
        inventorySlot[] = {"LFScrap_CropSlot"};
        varQuantityInit = 0;
        varQuantityMin = 0;
        varQuantityMax = 12000;
        varQuantityDestroyOnMin = 0;
        destroyOnEmpty = 0;
        weightPerQuantityUnit = 0;
        canBeSplit = 0;
        quantityShow = 1;
        quantityBar = 1;
        weight = 18000;
        itemSize[] = {10, 8};
        itemBehaviour = 0;
        rotationFlags = 2;
        physLayer = "item_large";
    };
    class LFScrap_Sides: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFSCRAP_MG";
        descriptionShort = "$STR_LFSCRAP_DESC_MG";
        model = "\LFHeli_Scrap\LFScrap_Sides.p3d";
        inventorySlot[] = {"LFScrap_SidesSlot"};
        varQuantityInit = 0;
        varQuantityMin = 0;
        varQuantityMax = 120;
        varQuantityDestroyOnMin = 0;
        destroyOnEmpty = 0;
        weightPerQuantityUnit = 0;
        canBeSplit = 0;
        quantityShow = 1;
        quantityBar = 1;
        weight = 22000;
        itemSize[] = {10, 8};
        itemBehaviour = 0;
        rotationFlags = 8;
        physLayer = "item_large";
    };
    class LFScrap_FT: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFSCRAP_FT";
        descriptionShort = "$STR_LFSCRAP_DESC_FT";
        model = "\LFHeli_Scrap\LFScrap_FT.p3d";
        inventorySlot[] = {"LFScrap_FTSlot"};
        varQuantityInit = 0;
        varQuantityMin = 0;
        varQuantityMax = 4000;
        varQuantityDestroyOnMin = 0;
        destroyOnEmpty = 0;
        weightPerQuantityUnit = 0;
        canBeSplit = 0;
        quantityShow = 1;
        quantityBar = 1;
        weight = 15000;
        itemSize[] = {10, 7};
        itemBehaviour = 0;
        rotationFlags = 8;
        physLayer = "item_large";
    };
    class LFHeli_Placeholder;
    class Crew;
    class SimulationModule;
    class LFHeli_Scrap: LFHeli_Placeholder
    {
        scope = 2;
        displayName = "LF Scrap Heli";
        descriptionShort = "Open single-seat helicopter. Requires fuel, a car battery and a spark plug.";
        model = "\LFHeli_Scrap\LFHeli_Scrap.p3d";
        lfheliAglOriginShiftM = 0.90;
        lfheliHasFlir = 0;
        lfheliCrewSeatCount = 1;
        lfheliRotorBlurSwap = 0;
        // Pilot and server fly the same step and the corrections are spread out (LFHeliOwnerSync).
        lfheliOwnerExact = 1;
        fuelCapacity = 18;
        attachments[] = {"CarBattery", "SparkPlug", "LFScrap_MagnetSlot", "LFScrap_CropSlot", "LFScrap_SidesSlot", "LFScrap_FTSlot"};
        hiddenSelections[] = {"airframe"};
        hiddenSelectionsTextures[] = {"LFHeli_Scrap\data\body_co.paa"};
        hiddenSelectionsMaterials[] = {"LFHeli_Scrap\data\body.rvmat"};
        // CarScript writes the front left lamp material to slot zero.
        frontReflectorMatOff = "LFHeli_Scrap\data\body.rvmat";
        frontReflectorMatOn = "LFHeli_Scrap\data\body.rvmat";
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
            class pedals: main_rotor_spin { initPhase = 0.5; };
            class collective: main_rotor_spin {};
        };
    };
};

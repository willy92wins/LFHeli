class CfgPatches
{
    class LFHeli_Gaviota
    {
        units[] = {"LFHeli_Gaviota","LFGaviota_Frame"};
        weapons[] = {};
        requiredVersion = 0.1;
        requiredAddons[] = {"LFHeliCore","DZ_Gear_Camping","DZ_Vehicles_Parts","DZ_Gear_Containers","DZ_Gear_Tools","DZ_Gear_Consumables","DZ_Gear_Crafting","DZ_Structures","DZ_Vehicles_Wheeled"};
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
    // Materials of the bare airframe. The generator uses the slot of the finished helicopter.
    class Slot_LFGaviotaPlates
    {
        name = "LFGaviotaPlates";
        displayName = "$STR_CfgVehicles_MetalPlate0";
        ghostIcon = "set:dayz_inventory image:plates";
        stackMax = 5;
    };
    class Slot_LFGaviotaPipe1
    {
        name = "LFGaviotaPipe1";
        displayName = "$STR_CfgVehicles_Pipe0";
        ghostIcon = "set:dayz_inventory image:exhaust";
    };
    class Slot_LFGaviotaPipe2
    {
        name = "LFGaviotaPipe2";
        displayName = "$STR_CfgVehicles_Pipe0";
        ghostIcon = "set:dayz_inventory image:exhaust";
    };
    class Slot_LFGaviotaWire1
    {
        name = "LFGaviotaWire1";
        displayName = "$STR_CfgVehicles_MetalWire0";
        ghostIcon = "set:dayz_inventory image:metalwire";
    };
    class Slot_LFGaviotaWire2
    {
        name = "LFGaviotaWire2";
        displayName = "$STR_CfgVehicles_MetalWire0";
        ghostIcon = "set:dayz_inventory image:metalwire";
    };
    class Slot_LFGaviotaKit
    {
        name = "LFGaviotaKit";
        displayName = "$STR_CfgVehicles_ElectronicRepairKit0";
        ghostIcon = "set:dayz_inventory image:electricity";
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
    class ProxyAttachment;
    class Proxylfgav_plates: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_plates.p3d";
        inventorySlot = "LFGaviotaPlates";
    };
    class Proxylfgav_pipe_1: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_pipe_1.p3d";
        inventorySlot = "LFGaviotaPipe1";
    };
    class Proxylfgav_pipe_2: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_pipe_2.p3d";
        inventorySlot = "LFGaviotaPipe2";
    };
    class Proxylfgav_wire_1: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_wire_1.p3d";
        inventorySlot = "LFGaviotaWire1";
    };
    class Proxylfgav_wire_2: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_wire_2.p3d";
        inventorySlot = "LFGaviotaWire2";
    };
    class Proxylfgav_kit: ProxyAttachment
    {
        scope = 2;
        model = "\LFHeli_Gaviota\proxies\lfgav_kit.p3d";
        inventorySlot = "LFGaviotaKit";
    };
};
class CfgVehicles
{
    class Inventory_Base;
    class PowerGenerator: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaDrive"};
    };
    class MetalPlate: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaPlates"};
    };
    class Pipe: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaPipe1","LFGaviotaPipe2"};
    };
    class MetalWire: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaWire1","LFGaviotaWire2"};
    };
    class ElectronicRepairKit: Inventory_Base
    {
        inventorySlot[] += {"LFGaviotaKit"};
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
    // The bare airframe, welded out of a blue barrel. Its numbers are those of the barrel.
    class LFGaviota_Frame: Inventory_Base
    {
        scope = 2;
        displayName = "$STR_LFGAVIOTA_FRAME0";
        descriptionShort = "$STR_LFGAVIOTA_FRAME1";
        model = "\LFHeli_Gaviota\LFGaviota_Frame.p3d";
        overrideDrawArea = "8.0";
        forceFarBubble = "true";
        physLayer = "item_large";
        carveNavmesh = 1;
        canBeDigged = 0;
        heavyItem = 1;
        weight = 60000;
        itemSize[] = {10,50};
        itemBehaviour = 0;
        absorbency = 0;
        soundImpactType = "metal";
        attachments[] = {"LFGaviotaPlates","LFGaviotaPipe1","LFGaviotaPipe2","LFGaviotaDrive","LFGaviotaWire1","LFGaviotaWire2","LFGaviotaKit"};
        hiddenSelections[] = {"camo"};
        hiddenSelectionsTextures[] = {"dz\gear\containers\data\barrel_blue_co.paa"};
        class GUIInventoryAttachmentsProps
        {
            class Materials
            {
                name = "$STR_LFGAVIOTA_PARTS";
                description = "";
                icon = "set:dayz_inventory image:cat_bb_material";
                attachmentSlots[] = {"LFGaviotaPlates","LFGaviotaPipe1","LFGaviotaPipe2","LFGaviotaDrive","LFGaviotaWire1","LFGaviotaWire2","LFGaviotaKit"};
            };
        };
        class DamageSystem
        {
            class GlobalHealth
            {
                class Health
                {
                    hitpoints = 1300;
                    RefTexsMats[] = {"dz\gear\containers\data\barrel_blue.rvmat"};
                    healthLevels[] =
                    {
                        {1.0,{"dz\gear\containers\data\barrel_blue.rvmat"}},
                        {0.7,{"dz\gear\containers\data\barrel_blue.rvmat"}},
                        {0.5,{"dz\gear\containers\data\barrel_blue_damage.rvmat"}},
                        {0.3,{"dz\gear\containers\data\barrel_blue_damage.rvmat"}},
                        {0.0,{"dz\gear\containers\data\barrel_blue_destruct.rvmat"}}
                    };
                };
            };
            class GlobalArmor
            {
                class FragGrenade
                {
                    class Health { damage = 8; };
                    class Blood { damage = 8; };
                    class Shock { damage = 8; };
                };
            };
        };
        class AnimationSources
        {
            // Sheets two to five of the pile. The slot draws the first one.
            class plate2
            {
                source = "user";
                animPeriod = 0.01;
                initPhase = 1;
            };
            class plate3: plate2 {};
            class plate4: plate2 {};
            class plate5: plate2 {};
        };
    };
};

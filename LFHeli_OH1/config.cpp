////////////////////////////////////////////////////////////////////
// config.cpp - LFHeli_OH1 (content pack)
//
// OH-1 airframe (phase-2 model v1) as a CONTENT PACK on top of LFHeliCore.
// requiredAddons LFHeliCore for the flight logic + the LFHeli_Placeholder base
// class. This PBO adds the concrete CfgVehicles class, the OH-1
// model/textures/proxies and a script class that only turns off the radiator
// rule of the cars. The flight lives in LFHeliCore.
//
// Internal PBO prefix is LFHeli (NOT LFHeli_OH1): the OH-1 .p3d embed proxy
// paths (\LFHeli\models\..., \LFHeli\proxies\...) and face texture/material
// paths (LFHeli\models\data\...) authored against that namespace. Keeping the
// prefix = LFHeli lets the green model ship byte-identical (no p3d surgery).
// Safe because @LFHeli_OH1 and the legacy @LFHeli are never co-loaded, and
// @LFHeliCore uses a distinct prefix (LFHeliCore). The script class LFHeli_OH1
// extends LFHeli_Placeholder, which extends LFHeli_Base.
////////////////////////////////////////////////////////////////////

class CfgPatches
{
    class LFHeli_OH1_Pack
    {
        units[] = {"LFHeli_OH1"};
        weapons[] = {};
        requiredVersion = 0.1;
        // LFHeliCore provides LFHeli_Placeholder (config base + script binding)
        // and pulls in the DZ_* wheeled-vehicle addons transitively.
        requiredAddons[] = {"LFHeliCore"};
        author = "LF";
        version = "0.1.0";
    };
};

class CfgMods
{
    class LFHeli_OH1
    {
        dir = "LFHeli";
        name = "LFHeli | OH-1";
        type = "mod";
        dependencies[] = {"World"};
        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] = {"LFHeli/scripts/4_World"};
            };
        };
    };
};

// Layer 1 - attachment slots. `selection` must name the ANIMATION BONE selection
// the proxy points belong to; that is what ties "part mounted" to "proxy drawn".
// Pattern measured on a working control: Tyson89-Landrover\scripts\config.cpp:65-77.
class CfgSlots
{
    class Slot_LFHeli_door_1
    {
        name = "LFHeli_door_1";
        displayName = "OH-1 Door (front)";
        selection = "door_1";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
    class Slot_LFHeli_door_2
    {
        name = "LFHeli_door_2";
        displayName = "OH-1 Door (rear)";
        selection = "door_2";
        ghostIcon = "set:dayz_inventory image:doorfront";
    };
};

// Layer 2 - the proxy class the engine resolves the host's proxy:\... path
// against. Without it the proxy is not attachment-aware. `autocenter = 0` is
// declared here as well as on the sub-model LODs; vanilla carries it in both
// places (Tyson89-Landrover\scripts\config.cpp:80-100).
class CfgNonAIVehicles
{
    class ProxyAttachment;
    class ProxyVehiclePart: ProxyAttachment
    {
        scope = 2;
        simulation = "ProxyInventory";
        autocenter = 0;
        animated = 0;
        shadow = 1;
        reversed = 0;
    };
    class ProxyLFHeli_door_1: ProxyVehiclePart
    {
        model = "\LFHeli\models\LFHeli_door_1.p3d";
        inventorySlot = "LFHeli_door_1";
    };
    class ProxyLFHeli_door_2: ProxyVehiclePart
    {
        model = "\LFHeli\models\LFHeli_door_2.p3d";
        inventorySlot = "LFHeli_door_2";
    };
};

class CfgVehicles
{
    class LFHeli_Placeholder;   // external base (LFHeliCore)
    class CarDoor;              // vanilla base for detachable vehicle doors
    class Crew;                 // nested Crew override base (same config scope)
    class SimulationModule;      // external vehicle simulation base

    // Real helicopter body (OH-1), phase-2 model v1. Inherits the framework base
    // LFHeli_Placeholder -> LFHeli_Base (script binding via config parent chain).
    // Model v2 carries two tandem crew seats/proxies (pilot front, passenger
    // rear). The inherited wheeled SimulationModule supplies engine/vitals; the
    // OH-1 narrows its gearbox to one direct ratio below.
    class LFHeli_OH1 : LFHeli_Placeholder
    {
        scope = 2;
        displayName = "LFHeli OH-1";
        descriptionShort = "Two-seat light scout helicopter. The rear seat operates the thermal sight.";
        model = "\LFHeli\models\LFHeli_OH1.p3d";
        // Per-airframe AGL datum and FLIR capability; LFHeliCore reads both once
        // in EEInit. The shift is the model-origin offset measured after the
        // 2026-08-12 recentre (LFHeliSnapshot.c).
        lfheliAglOriginShiftM = 1.295445;
        lfheliHasFlir = 1;
        // A released bank stays, cruise drag for a 140 km/h top speed, one flight hour per tank.
        lfheliRollHold = 1;
        lfheliCruiseDrag = 0.0082;
        lfheliPredictCollective = 1;
        lfheliFuelHours = 1;
        fuelCapacity = 90;
        // Model-space nose and tail points that define the pipper boresight line.
        lfheliPipperNoseMS[] = {0.000000, 0.382961, 5.826049};
        lfheliPipperTailMS[] = {0.000000, 0.467961, -2.248951};
        // Layer 4 - every attachment slot the airframe owns, enumerated. The
        // working control does exactly this: Tyson89-Landrover\config.cpp:727-743
        // lists its 14 slots with `=`, vitals included, instead of leaning on the
        // parent array. `+=` was measured NOT to preserve the inherited slots here:
        // the ground cycle of 2026-07-28 reported attachment_count=2 with
        // CarBattery/SparkPlug/CarRadiator sitting in cargo, so the engine had no
        // slot to mount them in and could never ignite (carscript.c:1995-2013
        // gates on GetBattery() and FindAttachmentBySlotName("SparkPlug")).
        //
        // Only what the airframe has. The Niva hood/trunk/doors and the five
        // NivaWheel_* slots inherited from OffroadHatchback
        // (DZ/vehicles/wheeled/config.cpp:1248-1262) are dropped: a helicopter
        // has none of them, and OnDebugSpawn deliberately never creates wheels
        // because the Niva suspension re-anchors the vertical velocity and blocks
        // liftoff (LFHeli_Base.c:676-679).
        attachments[] =
        {
            "CarBattery",
            "Reflector_1_1",
            "Reflector_2_1",
            "CarRadiator",
            "SparkPlug",
            "LFHeli_door_1",
            "LFHeli_door_2"
        };

        // Helicopter presentation: automatic N/D with one forward/direct ratio.
        // LFHeli_Base.OnInput neutralizes native throttle/steering and pins the
        // mode, so overlapping flight keys cannot over-rev or steer the Niva rig.
        class SimulationModule: SimulationModule
        {
            class Gearbox
            {
                type = "GEARBOX_AUTOMATIC";
                reverse = 1;
                ratios[] = {1};
            };
        };

        // Override OffroadHatchback's UI categories. Logical attachments[] above
        // still includes the hidden radiator, for the airframes saved with one,
        // but no Niva hood/trunk/wheel slots leak into the helicopter inventory
        // panel.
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
                attachmentSlots[] =
                {
                    "Reflector_1_1",
                    "Reflector_2_1",
                    "LFHeli_door_1",
                    "LFHeli_door_2"
                };
            };
            class Chassis
            {
                name = "$STR_attachment_Chassis0";
                description = "";
                icon = "set:dayz_inventory image:cat_vehicle_chassis";
                attachmentSlots[] = {};
            };
        };

        class Crew: Crew
        {
            class Driver
            {
                actionSel = "seat_driver";
                proxyPos = "CrewDriver";
                getInPos = "pos_driver";
                getInDir = "pos_driver_dir";
                isDriver = 1;
            };
            class CoDriver
            {
                actionSel = "seat_coDriver";
                proxyPos = "CrewCoDriver";
                getInPos = "pos_codriver";
                getInDir = "pos_codriver_dir";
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
            class tail_rotor_spin : main_rotor_spin {};
            class door_1_open
            {
                source = "user";
                animPeriod = 1.0;
                initPhase = 0;
            };
            class door_2_open : door_1_open {};
            // animPeriod matches the rotors (0.001), not the doors (1.0): a one
            // second ramp would leave the ball trailing a second behind the sight.
            // Phase 0.5 is the zero-angle rest pose for a -45..45 sweep.
            class flir_pitch
            {
                source = "user";
                animPeriod = 0.001;
                initPhase = 0.5;
            };
        };
    };

    // Layer 3 - the doors as items. Each one is its own model, droppable on the
    // ground, so its .p3d carries real Geometry/ViewGeometry/FireGeometry LODs.
    // DamageSystem is inherited from CarDoor: nothing here needs a per-zone
    // override yet.
    class LFHeli_door_1: CarDoor
    {
        scope = 2;
        displayName = "OH-1 Door (front)";
        descriptionShort = "Front door of the OH-1 airframe.";
        model = "\LFHeli\models\LFHeli_door_1.p3d";
        inventorySlot[] = {"LFHeli_door_1"};
        weight = 15000;
        itemSize[] = {10, 10};
        itemBehaviour = 0;
        rotationFlags = 8;
        physLayer = "item_large";
    };
    class LFHeli_door_2: CarDoor
    {
        scope = 2;
        displayName = "OH-1 Door (rear)";
        descriptionShort = "Rear door of the OH-1 airframe.";
        model = "\LFHeli\models\LFHeli_door_2.p3d";
        inventorySlot[] = {"LFHeli_door_2"};
        weight = 15000;
        itemSize[] = {10, 10};
        itemBehaviour = 0;
        rotationFlags = 8;
        physLayer = "item_large";
    };
};

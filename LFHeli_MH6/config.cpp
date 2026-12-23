// LFHeli | MH-6 Little Bird. Airframe on top of LFHeliCore: flight, controls and network belong to the core.
class CfgPatches
{
	class LFHeli_MH6
	{
		units[]={"LFHeli_MH6","LFHeli_MH6_Transport"};
		weapons[]={};
		requiredVersion=0.1;
		requiredAddons[]={"LFHeliCore","DZ_Data","DZ_Vehicles_Parts","DZ_Vehicles_Wheeled"};
	};
};
class CfgMods
{
	class LFHeli_MH6
	{
		dir="LFHeli_MH6";
		name="LFHeli | MH-6 Little Bird";
		credits="LF";
		author="LF";
		version="1.1";
		type="mod";
		dependencies[]={"Game","World"};
		class defs
		{
			class gameScriptModule
			{
				value="";
				files[]={"LFHeli_MH6/scripts/3_Game"};
			};
			class worldScriptModule
			{
				value="";
				files[]={"LFHeli_MH6/scripts/4_World"};
			};
		};
	};
};
// Launch of a rocket: near the pod the crack of the motor, farther away only its roar.
class CfgSoundShaders
{
	class LFHeli_MH6_RocketLaunch_Near_SoundShader
	{
		samples[]={{"LFHeli_MH6\data\sounds\mh6_rocket_near_1",1},{"LFHeli_MH6\data\sounds\mh6_rocket_near_2",1},{"LFHeli_MH6\data\sounds\mh6_rocket_near_3",1}};
		volume=1.4;
		range=150;
		rangeCurve[]={{0,1},{40,0.8},{150,0}};
	};
	class LFHeli_MH6_RocketLaunch_Far_SoundShader
	{
		samples[]={{"LFHeli_MH6\data\sounds\mh6_rocket_far_1",1},{"LFHeli_MH6\data\sounds\mh6_rocket_far_2",1},{"LFHeli_MH6\data\sounds\mh6_rocket_far_3",1}};
		volume=1.2;
		range=1400;
		rangeCurve[]={{0,0},{40,0.3},{150,1},{600,0.5},{1400,0}};
	};
};
class CfgSoundSets
{
	class LFHeli_MH6_RocketLaunch_SoundSet
	{
		soundShaders[]={"LFHeli_MH6_RocketLaunch_Near_SoundShader","LFHeli_MH6_RocketLaunch_Far_SoundShader"};
		volumeFactor=1;
		volumeCurve="LogReverse1Curve";
		sound3DProcessingType="WeaponMediumShot3DProcessingType";
		distanceFilter="weaponShotDistanceFreqAttenuationFilter";
		occlusionFactor=0.6;
		obstructionFactor=0.6;
		spatial=1;
		doppler=0;
		loop=0;
	};
};
class CfgVehicles
{
	// Only a picture: each client flies its own.
	class HouseNoDestruct;
	class LFHeli_MH6_Rocket: HouseNoDestruct
	{
		scope=1;
		model="\LFHeli_MH6\LFHeli_MH6_Rocket.p3d";
	};
	class LFHeli_Placeholder;
	class Crew;
	class SimulationModule;
	class LFHeli_MH6: LFHeli_Placeholder
	{
		scope=2;
		displayName="$STR_LFHELI_MH6_NAME";
		descriptionShort="$STR_LFHELI_MH6_DESC";
		model="\LFHeli_MH6\LFHeli_MH6.p3d";
		lfheliAglOriginShiftM=1.23;
		lfheliRotorBlurSwap=1;
		lfheliCrewSeatCount=4;
		lfheliHasFlir=1;
		lfheliRollHold=1;
		lfheliCruiseDrag=0.0049;
		lfheliPredictCollective=1;
		lfheliFuelHours=1;
		fuelCapacity=60;
		lfheliPipperNoseMS[]={0,-0.507,2.2};
		lfheliPipperTailMS[]={0,-0.507,-2.2};
		animPhysDetachSpeed=0;
		attachments[]={"CarBattery","SparkPlug","Reflector_1_1"};
		// 0-8: indices the game keeps for the lights. Rockets: 17-23 left pod, 24-30 right pod.
		hiddenSelections[]=
		{
			"light_landing",
			"light_unused_1",
			"light_unused_2",
			"light_unused_3",
			"light_unused_4",
			"light_unused_5",
			"light_beacon",
			"light_unused_7",
			"camo_panel",
			"screens",
			"light_ir",
			"camo_body",
			"camo_parts",
			"camo_pods",
			"camo_interior",
			"camo_glass",
			"camo_blur",
			"rocket_l_1",
			"rocket_l_2",
			"rocket_l_3",
			"rocket_l_4",
			"rocket_l_5",
			"rocket_l_6",
			"rocket_l_7",
			"rocket_r_1",
			"rocket_r_2",
			"rocket_r_3",
			"rocket_r_4",
			"rocket_r_5",
			"rocket_r_6",
			"rocket_r_7"
		};
		hiddenSelectionsTextures[]=
		{
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_panel_co.paa",
			"lfheli_mh6\data\mh6_panel_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_body_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_interior_co.paa",
			"lfheli_mh6\data\mh6_glass_ca.paa",
			"lfheli_mh6\data\mh6_blur_ca.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa",
			"lfheli_mh6\data\mh6_rocket_co.paa"
		};
		hiddenSelectionsMaterials[]=
		{
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_panel.rvmat",
			"lfheli_mh6\data\mh6_screens_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_body.rvmat",
			"lfheli_mh6\data\mh6_parts.rvmat",
			"lfheli_mh6\data\mh6_parts.rvmat",
			"lfheli_mh6\data\mh6_interior.rvmat",
			"lfheli_mh6\data\mh6_glass.rvmat",
			"lfheli_mh6\data\mh6_blur.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat",
			"lfheli_mh6\data\mh6_rocket.rvmat"
		};
		frontReflectorMatOn="lfheli_mh6\data\mh6_light_on.rvmat";
		frontReflectorMatOff="lfheli_mh6\data\mh6_light_off.rvmat";
		brakeReflectorMatOn="lfheli_mh6\data\mh6_light_off.rvmat";
		brakeReflectorMatOff="lfheli_mh6\data\mh6_light_off.rvmat";
		ReverseReflectorMatOn="lfheli_mh6\data\mh6_light_off.rvmat";
		ReverseReflectorMatOff="lfheli_mh6\data\mh6_light_off.rvmat";
		TailReflectorMatOn="lfheli_mh6\data\mh6_beacon_on.rvmat";
		TailReflectorMatOff="lfheli_mh6\data\mh6_light_off.rvmat";
		dashboardMatOn="lfheli_mh6\data\mh6_panel_on.rvmat";
		dashboardMatOff="lfheli_mh6\data\mh6_panel.rvmat";
		class Cargo
		{
			itemsCargoSize[]={10,4};
			allowOwnedCargoManipulation=1;
			openable=0;
		};
		class GUIInventoryAttachmentsProps
		{
			class Engine
			{
				name="$STR_attachment_Engine0";
				description="";
				icon="set:dayz_inventory image:cat_vehicle_engine";
				attachmentSlots[]={"CarBattery","SparkPlug"};
			};
			class Body
			{
				name="$STR_attachment_Body0";
				description="";
				icon="set:dayz_inventory image:cat_vehicle_body";
				attachmentSlots[]={"Reflector_1_1"};
			};
			class Chassis
			{
				name="";
				description="";
				icon="";
				attachmentSlots[]={};
			};
		};
		class Crew: Crew
		{
			class Driver
			{
				actionSel="seat_driver";
				proxyPos="crewdriver";
				getInPos="pos_driver";
				getInDir="pos_driver_dir";
				isDriver=1;
			};
			class CoDriver
			{
				actionSel="seat_codriver";
				proxyPos="crewcodriver";
				getInPos="pos_codriver";
				getInDir="pos_codriver_dir";
				isDriver=0;
			};
			class Cargo1
			{
				actionSel="seat_cargo1";
				proxyPos="crewcargo1";
				getInPos="pos_cargo1";
				getInDir="pos_cargo1_dir";
				isDriver=0;
			};
			class Cargo2
			{
				actionSel="seat_cargo2";
				proxyPos="crewcargo2";
				getInPos="pos_cargo2";
				getInDir="pos_cargo2_dir";
				isDriver=0;
			};
		};
		class SimulationModule: SimulationModule
		{
			class Gearbox
			{
				type="GEARBOX_AUTOMATIC";
				reverse=1;
				ratios[]={1};
			};
		};
		class AnimationSources
		{
			class main_rotor_spin { source="user"; animPeriod=0.001; initPhase=0; };
			class tail_rotor_spin { source="user"; animPeriod=0.001; initPhase=0; };
			class rotor_static_hide { source="user"; animPeriod=0.001; initPhase=0; };
			class rotor_blur_hide { source="user"; animPeriod=0.001; initPhase=1; };
			class flir_yaw { source="user"; animPeriod=0.001; initPhase=0.5; };
			class flir_pitch { source="user"; animPeriod=0.001; initPhase=0.5; };
			class cyclic_pitch { source="user"; animPeriod=0.001; initPhase=0.5; };
			class cyclic_roll { source="user"; animPeriod=0.001; initPhase=0.5; };
			class collective_lever { source="user"; animPeriod=0.001; initPhase=0; };
			class pedals { source="user"; animPeriod=0.001; initPhase=0.5; };
			class bench_hide { source="user"; animPeriod=0.001; initPhase=0; };
			class rack_l { source="user"; animPeriod=0.001; initPhase=0; };
			class rack_r { source="user"; animPeriod=0.001; initPhase=0; };
			class pod_l { source="user"; animPeriod=0.001; initPhase=0; };
			class pod_r { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_1 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_2 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_3 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_4 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_5 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_6 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_l_7 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_1 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_2 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_3 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_4 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_5 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_6 { source="user"; animPeriod=0.001; initPhase=0; };
			class rocket_r_7 { source="user"; animPeriod=0.001; initPhase=0; };
		};
		class DamageSystem
		{
			class GlobalHealth
			{
				class Health
				{
					hitpoints=1000;
					healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
				};
			};
			class DamageZones
			{
				class Chassis
				{
					displayName="$STR_LFHELI_MH6_HULL";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_chassis"};
					memoryPoints[]={"dmgzone_chassis"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=1500;
						transferToGlobalCoef=0.7;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat","lfheli_mh6\data\mh6_interior_damage.rvmat","lfheli_mh6\data\mh6_panel_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat","lfheli_mh6\data\mh6_interior_damage.rvmat","lfheli_mh6\data\mh6_panel_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat","lfheli_mh6\data\mh6_interior_destruct.rvmat","lfheli_mh6\data\mh6_panel_destruct.rvmat"}}};
					};
				};
				class Front
				{
					displayName="$STR_LFHELI_MH6_NOSE";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_front"};
					memoryPoints[]={"dmgzone_front"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class Back
				{
					displayName="$STR_LFHELI_MH6_TAIL";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_back"};
					memoryPoints[]={"dmgzone_back"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class Engine
				{
					displayName="$STR_CfgVehicleDmg_Engine0";
					fatalInjuryCoef=0.001;
					componentNames[]={"dmgzone_engine"};
					memoryPoints[]={"dmgzone_engine"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=1000;
						transferToGlobalCoef=1;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class FuelTank
				{
					displayName="$STR_CfgVehicleDmg_FuelTank0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_fueltank"};
					memoryPoints[]={"dmgzone_fueltank"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=400;
						transferToGlobalCoef=0;
						healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
					};
				};
				class MainRotor
				{
					displayName="$STR_LFHELI_MH6_MAINROTOR";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_mainrotor"};
					memoryPoints[]={"dmgzone_mainrotor"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class TailRotor
				{
					displayName="$STR_LFHELI_MH6_TAILROTOR";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_tailrotor"};
					memoryPoints[]={"dmgzone_tailrotor"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=300;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class PodLeft
				{
					displayName="$STR_LFHELI_MH6_PODLEFT";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_pod_l"};
					memoryPoints[]={"dmgzone_pod_l"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=300;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class PodRight
				{
					displayName="$STR_LFHELI_MH6_PODRIGHT";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_pod_r"};
					memoryPoints[]={"dmgzone_pod_r"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=300;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class WindowLeft
				{
					displayName="$STR_CfgVehicleDmg_Window0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_windowleft"};
					memoryPoints[]={"dmgzone_windowleft"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=100;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_glass.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0,"hidden"}};
					};
				};
				class WindowRight
				{
					displayName="$STR_CfgVehicleDmg_Window0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_windowright"};
					memoryPoints[]={"dmgzone_windowright"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=100;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_glass.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0,"hidden"}};
					};
				};
				class Reflector_1_1
				{
					displayName="$STR_CfgVehicleDmg_Reflector0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_lights_1_1"};
					memoryPoints[]={"dmgzone_lights_1_1"};
					inventorySlots[]={"Reflector_1_1"};
					inventorySlotsCoefs[]={1};
					class Health
					{
						hitpoints=10;
						transferToGlobalCoef=0;
						healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
					};
				};
			};
		};
	};
	// No pods, no racks and no ammunition: two seats in their place.
	class LFHeli_MH6_Transport: LFHeli_MH6
	{
		scope=2;
		displayName="$STR_LFHELI_MH6_TRANSPORT_NAME";
		descriptionShort="$STR_LFHELI_MH6_TRANSPORT_DESC";
		model="\LFHeli_MH6\LFHeli_MH6_Transport.p3d";
		// The same first indices: the script finds the screens by their number.
		hiddenSelections[]=
		{
			"light_landing",
			"light_unused_1",
			"light_unused_2",
			"light_unused_3",
			"light_unused_4",
			"light_unused_5",
			"light_beacon",
			"light_unused_7",
			"camo_panel",
			"screens",
			"light_ir",
			"camo_body",
			"camo_parts",
			"camo_pods",
			"camo_interior",
			"camo_glass",
			"camo_blur"
		};
		hiddenSelectionsTextures[]=
		{
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_panel_co.paa",
			"lfheli_mh6\data\mh6_panel_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_body_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_parts_co.paa",
			"lfheli_mh6\data\mh6_interior_co.paa",
			"lfheli_mh6\data\mh6_glass_ca.paa",
			"lfheli_mh6\data\mh6_blur_ca.paa"
		};
		hiddenSelectionsMaterials[]=
		{
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_panel.rvmat",
			"lfheli_mh6\data\mh6_screens_off.rvmat",
			"lfheli_mh6\data\mh6_light_off.rvmat",
			"lfheli_mh6\data\mh6_body.rvmat",
			"lfheli_mh6\data\mh6_parts.rvmat",
			"lfheli_mh6\data\mh6_parts.rvmat",
			"lfheli_mh6\data\mh6_interior.rvmat",
			"lfheli_mh6\data\mh6_glass.rvmat",
			"lfheli_mh6\data\mh6_blur.rvmat"
		};
		class AnimationSources
		{
			class main_rotor_spin { source="user"; animPeriod=0.001; initPhase=0; };
			class tail_rotor_spin { source="user"; animPeriod=0.001; initPhase=0; };
			class rotor_static_hide { source="user"; animPeriod=0.001; initPhase=0; };
			class rotor_blur_hide { source="user"; animPeriod=0.001; initPhase=1; };
			class flir_yaw { source="user"; animPeriod=0.001; initPhase=0.5; };
			class flir_pitch { source="user"; animPeriod=0.001; initPhase=0.5; };
			class cyclic_pitch { source="user"; animPeriod=0.001; initPhase=0.5; };
			class cyclic_roll { source="user"; animPeriod=0.001; initPhase=0.5; };
			class collective_lever { source="user"; animPeriod=0.001; initPhase=0; };
			class pedals { source="user"; animPeriod=0.001; initPhase=0.5; };
		};
		class DamageSystem
		{
			class GlobalHealth
			{
				class Health
				{
					hitpoints=1000;
					healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
				};
			};
			class DamageZones
			{
				class Chassis
				{
					displayName="$STR_LFHELI_MH6_HULL";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_chassis"};
					memoryPoints[]={"dmgzone_chassis"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=1500;
						transferToGlobalCoef=0.7;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat","lfheli_mh6\data\mh6_interior.rvmat","lfheli_mh6\data\mh6_panel.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat","lfheli_mh6\data\mh6_interior_damage.rvmat","lfheli_mh6\data\mh6_panel_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat","lfheli_mh6\data\mh6_interior_damage.rvmat","lfheli_mh6\data\mh6_panel_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat","lfheli_mh6\data\mh6_interior_destruct.rvmat","lfheli_mh6\data\mh6_panel_destruct.rvmat"}}};
					};
				};
				class Front
				{
					displayName="$STR_LFHELI_MH6_NOSE";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_front"};
					memoryPoints[]={"dmgzone_front"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class Back
				{
					displayName="$STR_LFHELI_MH6_TAIL";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_back"};
					memoryPoints[]={"dmgzone_back"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class Engine
				{
					displayName="$STR_CfgVehicleDmg_Engine0";
					fatalInjuryCoef=0.001;
					componentNames[]={"dmgzone_engine"};
					memoryPoints[]={"dmgzone_engine"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=1000;
						transferToGlobalCoef=1;
						RefTexsMats[]={"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_body.rvmat","lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_body_damage.rvmat","lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_body_destruct.rvmat","lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class FuelTank
				{
					displayName="$STR_CfgVehicleDmg_FuelTank0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_fueltank"};
					memoryPoints[]={"dmgzone_fueltank"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=400;
						transferToGlobalCoef=0;
						healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
					};
				};
				class MainRotor
				{
					displayName="$STR_LFHELI_MH6_MAINROTOR";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_mainrotor"};
					memoryPoints[]={"dmgzone_mainrotor"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=600;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class TailRotor
				{
					displayName="$STR_LFHELI_MH6_TAILROTOR";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_tailrotor"};
					memoryPoints[]={"dmgzone_tailrotor"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=300;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_parts.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_parts.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_parts_damage.rvmat"}},{0,{"lfheli_mh6\data\mh6_parts_destruct.rvmat"}}};
					};
				};
				class WindowLeft
				{
					displayName="$STR_CfgVehicleDmg_Window0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_windowleft"};
					memoryPoints[]={"dmgzone_windowleft"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=100;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_glass.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0,"hidden"}};
					};
				};
				class WindowRight
				{
					displayName="$STR_CfgVehicleDmg_Window0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_windowright"};
					memoryPoints[]={"dmgzone_windowright"};
					inventorySlots[]={};
					inventorySlotsCoefs[]={};
					class Health
					{
						hitpoints=100;
						transferToGlobalCoef=0;
						RefTexsMats[]={"lfheli_mh6\data\mh6_glass.rvmat"};
						healthLevels[]={{1,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.7,{"lfheli_mh6\data\mh6_glass.rvmat"}},{0.5,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0.3,{"lfheli_mh6\data\mh6_glass_damage.rvmat"}},{0,"hidden"}};
					};
				};
				class Reflector_1_1
				{
					displayName="$STR_CfgVehicleDmg_Reflector0";
					fatalInjuryCoef=-1;
					componentNames[]={"dmgzone_lights_1_1"};
					memoryPoints[]={"dmgzone_lights_1_1"};
					inventorySlots[]={"Reflector_1_1"};
					inventorySlotsCoefs[]={1};
					class Health
					{
						hitpoints=10;
						transferToGlobalCoef=0;
						healthLevels[]={{1,{}},{0.7,{}},{0.5,{}},{0.3,{}},{0,{}}};
					};
				};
			};
		};
	};
};

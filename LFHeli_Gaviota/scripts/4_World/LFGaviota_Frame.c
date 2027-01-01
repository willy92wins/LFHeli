// ============================================================================
// Gaviota B-07 - the bare airframe and the two blowtorch jobs that build the helicopter.
// The first job turns an empty blue barrel on the ground into the airframe. The airframe takes
// the materials in slots of its own. With all of them in place the second job turns it into the
// finished LFHeli_Gaviota, which keeps the very generator that was fitted. Each job burns the
// gas of one small canister.
// ============================================================================
class LFGaviota_Frame extends ItemBase
{
    static const int SHEETS = 5;

    protected int m_LFSheets;       // sheets that the model shows
    protected int m_LFShownSheets = -1; // visual-only cache; -1 means model phases not yet applied

    void LFGaviota_Frame()
    {
        RegisterNetSyncVariableInt("m_LFSheets", 0, SHEETS);
    }

    // The airframe under the cursor, also behind the materials that hang from it.
    static LFGaviota_Frame Seen(ActionTarget target)
    {
        if (!target)
            return null;
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(target.GetObject());
        if (!frame)
            frame = LFGaviota_Frame.Cast(target.GetParent());
        return frame;
    }

    override void EEInit()
    {
        super.EEInit();
        if (GetGame().IsDedicatedServer())
            LFGaviotaWorks.KeepUnlisted(this);
        m_LFShownSheets = -1;
        CountSheets();
        ShowSheets();
    }

    override void AfterStoreLoad()
    {
        super.AfterStoreLoad();
        m_LFShownSheets = -1;
        CountSheets();
        ShowSheets();
    }

    override void OnVariablesSynchronized()
    {
        super.OnVariablesSynchronized();
        ShowSheets();
    }

    // ---- it stays where it was welded
    override bool IsTakeable()
    {
        return false;
    }

    override bool IsActionTargetVisible()
    {
        return true;
    }

    // The prompt stays beside the crosshair: from one end the middle of the airframe is out of view.
    override bool HasFixedActionTargetCursorPosition()
    {
        return true;
    }

    override bool CanPutInCargo(EntityAI parent)
    {
        return false;
    }

    override bool CanPutIntoHands(EntityAI parent)
    {
        return false;
    }

    override void SetActions()
    {
        super.SetActions();
        RemoveAction(ActionTakeItem);
        RemoveAction(ActionTakeItemToHands);
    }

    // ---- materials
    override bool CanReceiveAttachment(EntityAI attachment, int slotId)
    {
        if (!attachment || attachment.IsRuined() || IsRuined() || IsSetForDeletion())
            return false;
        PowerGenerator drive = PowerGenerator.Cast(attachment);
        if (drive && (!drive.HasEnergyManager() || !drive.CanManipulate() || drive.GetCompEM().IsSwitchedOn()))
            return false;
        return super.CanReceiveAttachment(attachment, slotId);
    }

    // The slot that takes the item, or the one of the pile that it adds to.
    int SlotFor(ItemBase item)
    {
        if (!item || !item.GetInventory() || !GetInventory())
            return InventorySlots.INVALID;
        for (int i = 0; i < item.GetInventory().GetSlotIdCount(); i++)
        {
            int slot = item.GetInventory().GetSlotId(i);
            if (!GetInventory().HasAttachmentSlot(slot))
                continue;
            ItemBase there = ItemBase.Cast(GetInventory().FindAttachment(slot));
            if (there && there.CanBeCombined(item))
                return slot;
            if (!there && GetInventory().CanAddAttachmentEx(item, slot))
                return slot;
        }
        return InventorySlots.INVALID;
    }

    protected int Fitted(string slot)
    {
        EntityAI part = FindAttachmentBySlotName(slot);
        if (part && !part.IsRuined())
            return 1;
        return 0;
    }

    protected int MissingSheets()
    {
        ItemBase pile = ItemBase.Cast(FindAttachmentBySlotName("LFGaviotaPlates"));
        if (!pile || pile.IsRuined())
            return SHEETS;
        return Math.Max(SHEETS - pile.GetQuantity(), 0);
    }

    protected int MissingPipes()
    {
        return 2 - Fitted("LFGaviotaPipe1") - Fitted("LFGaviotaPipe2");
    }

    protected int MissingWires()
    {
        return 2 - Fitted("LFGaviotaWire1") - Fitted("LFGaviotaWire2");
    }

    bool Complete()
    {
        if (MissingSheets() > 0 || MissingPipes() > 0 || MissingWires() > 0)
            return false;
        return Fitted("LFGaviotaDrive") == 1 && Fitted("LFGaviotaKit") == 1;
    }

    // What is still missing, with the names that the game gives to the materials.
    string MissingText()
    {
        string list = Missing("MetalPlate", MissingSheets());
        list = list + Missing("Pipe", MissingPipes());
        list = list + Missing("PowerGenerator", 1 - Fitted("LFGaviotaDrive"));
        list = list + Missing("MetalWire", MissingWires());
        list = list + Missing("ElectronicRepairKit", 1 - Fitted("LFGaviotaKit"));
        if (list.Length() > 2)
            list = list.Substring(0, list.Length() - 2);
        return Widget.TranslateString("#STR_LFGAVIOTA_LACK") + " " + list;
    }

    protected string Missing(string kind, int count)
    {
        if (count <= 0)
            return "";
        return Widget.TranslateString("#STR_CfgVehicles_" + kind + "0") + " x" + count.ToString() + ", ";
    }

    // ---- the slot draws one sheet, the model has the other four
    override void EEItemAttached(EntityAI item, string slot_name)
    {
        super.EEItemAttached(item, slot_name);
        CountSheets();
    }

    override void EEItemDetached(EntityAI item, string slot_name)
    {
        super.EEItemDetached(item, slot_name);
        CountSheets();
    }

    override void OnAttachmentQuantityChanged(ItemBase item)
    {
        super.OnAttachmentQuantityChanged(item);
        CountSheets();
    }

    protected void CountSheets()
    {
        if (!GetGame().IsServer())
            return;
        int count = 0;
        ItemBase pile = ItemBase.Cast(FindAttachmentBySlotName("LFGaviotaPlates"));
        if (pile)
            count = Math.Clamp(pile.GetQuantity(), 0, SHEETS);
        if (count == m_LFSheets)
            return;
        m_LFSheets = count;
        SetSynchDirty();
        ShowSheets();
    }

    protected void ShowSheets()
    {
        if (m_LFShownSheets == m_LFSheets)
            return;
        for (int i = 2; i <= SHEETS; i++)
        {
            float hidden = 1;
            if (i <= m_LFSheets)
                hidden = 0;
            SetAnimationPhase("plate" + i.ToString(), hidden);
        }
        m_LFShownSheets = m_LFSheets;
    }

    override void OnDebugSpawn()
    {
        ItemBase pile = ItemBase.Cast(DebugFit("MetalPlate", "LFGaviotaPlates"));
        if (pile)
            pile.SetQuantity(SHEETS);
        DebugFit("Pipe", "LFGaviotaPipe1");
        DebugFit("Pipe", "LFGaviotaPipe2");
        DebugFit("PowerGenerator", "LFGaviotaDrive");
        DebugFit("MetalWire", "LFGaviotaWire1");
        DebugFit("MetalWire", "LFGaviotaWire2");
        DebugFit("ElectronicRepairKit", "LFGaviotaKit");
    }

    protected EntityAI DebugFit(string kind, string slot)
    {
        return GetInventory().CreateAttachmentEx(kind, InventorySlots.GetSlotIdFromString(slot));
    }
}

class LFGaviotaWorks
{
    static const int NONE = 0;          // nothing to weld here
    static const int NO_GAS = 1;
    static const int NOT_EMPTY = 2;     // something inside or on the barrel
    static const int TOO_STEEP = 3;
    static const int NO_ROOM = 4;       // something or somebody where the helicopter goes
    static const int LACKING = 5;       // materials missing from the airframe
    static const int READY = 6;

    static const float GAS = 330.0;             // energy of a full small canister
    static const float WORK_TIME = 20.0;        // s
    static const float DRUM_AHEAD = 0.78;       // m, from the origin of the airframe to its front barrel
    static const float WELDER_AHEAD = 1.97;     // m, from the origin to whoever holds the torch, at least
    static const float SKID_HEIGHT = 0.98;      // m, from the ground to the origin of the helicopter
    static const float LEVEL_ENOUGH = 0.966;    // cosine of 15 degrees

    static const float UNLISTED_LIFETIME = 1800;    // s, what an economy gives to a class it does not list
    static const float LIFETIME = 3888000;          // s, 45 days, as the barrels of the game

    protected static ref array<Object> s_Near = new array<Object>;
    protected static ref array<CargoBase> s_Holds = new array<CargoBase>;
    protected static ref array<Object> s_Skip = new array<Object>;
    protected static ref array<Object> s_Hit = new array<Object>;

    // The barrel or the airframe under the cursor.
    static EntityAI Work(ActionTarget target)
    {
        LFGaviota_Frame frame = LFGaviota_Frame.Seen(target);
        if (frame || !target)
            return frame;
        return Barrel_Blue.Cast(target.GetObject());
    }

    static EntityAI Canister(EntityAI torch)
    {
        if (!torch)
            return null;
        return torch.FindAttachmentBySlotName("GasCanister");
    }

    static float Gas(EntityAI canister)
    {
        if (!canister || canister.IsRuined() || !canister.GetCompEM())
            return 0;
        return canister.GetCompEM().GetEnergy();
    }

    static void SetGas(EntityAI canister, float energy)
    {
        if (canister && canister.GetCompEM())
            canister.GetCompEM().AddEnergy(energy - canister.GetCompEM().GetEnergy());
    }

    static bool Bare(Barrel_Blue drum)
    {
        return drum.GetNumberOfItems() == 0 && drum.GetInventory().AttachmentCount() == 0 && drum.GetQuantity() <= 0;
    }

    static int Survey(EntityAI work, PlayerBase player, float gas)
    {
        if (!work || !player || work.IsRuined() || work.IsSetForDeletion() || work.GetHierarchyParent())
            return NONE;
        vector place[4];
        vector angles;
        Barrel_Blue drum = Barrel_Blue.Cast(work);
        if (drum)
        {
            if (drum.IsLocked())
                return NONE;
            if (gas < GAS - 0.5)
                return NO_GAS;
            if (!Bare(drum))
                return NOT_EMPTY;
            if (!Stand(drum, player, place, angles))
                return TOO_STEEP;
            if (Crowded(place, true) || !Clear(work, place, angles, true))
                return NO_ROOM;
            return READY;
        }
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(work);
        if (!frame)
            return NONE;
        if (!frame.Complete())
            return LACKING;
        if (gas < GAS - 0.5)
            return NO_GAS;
        frame.GetTransform(place);
        if (Crowded(place, false) || !Clear(work, place, frame.GetOrientation(), false))
            return NO_ROOM;
        return READY;
    }

    // The airframe stands with its nose towards the welder and its front barrel where the drum
    // is, laid on the ground under its rails. False on a slope where no helicopter should stand.
    protected static bool Stand(Barrel_Blue drum, PlayerBase player, out vector place[4], out vector angles)
    {
        vector at = drum.GetPosition();
        vector away = at - player.GetPosition();
        away[1] = 0;
        float reach = away.Length();
        if (reach < 0.1)
        {
            away = player.GetDirection();
            away[1] = 0;
        }
        away.Normalize();
        vector ahead = Vector(-away[0], 0, -away[2]);
        vector side = Vector(ahead[2], 0, -ahead[0]);
        vector origin = at + away * Math.Max(DRUM_AHEAD, WELDER_AHEAD - reach);

        float leftFront = Ground(origin + ahead * 0.96 - side * 0.37, at[1]);
        float rightFront = Ground(origin + ahead * 0.96 + side * 0.37, at[1]);
        float leftRear = Ground(origin - ahead * 0.99 - side * 0.37, at[1]);
        float rightRear = Ground(origin - ahead * 0.99 + side * 0.37, at[1]);
        float pitch = 0.5 * (leftFront + rightFront - leftRear - rightRear);
        float roll = 0.5 * (rightFront + rightRear - leftFront - leftRear);
        float middle = 0.25 * (leftFront + rightFront + leftRear + rightRear);

        vector along = ahead * 1.95;
        along[1] = pitch;
        vector across = side * 0.74;
        across[1] = roll;
        along.Normalize();
        across.Normalize();
        vector up = Vector(along[1] * across[2] - along[2] * across[1], along[2] * across[0] - along[0] * across[2], along[0] * across[1] - along[1] * across[0]);
        up.Normalize();
        if (up[1] < LEVEL_ENOUGH)
            return false;

        // The rails lie on the plane through the four corners. The most prominent one, or the
        // ground under the nose, carries the airframe.
        float twist = Math.AbsFloat(0.25 * (leftFront + rightRear - rightFront - leftRear));
        float nose = Ground(origin + ahead * 1.36, at[1]) - middle - pitch * 1.36 / 1.95 - 0.04;
        origin[1] = middle + Math.Max(twist, Math.Max(nose, 0)) + 0.005;

        place[0] = across;
        place[1] = up;
        place[2] = along;
        place[3] = origin;

        // The angles as the hologram of the game gets them out of a surface normal.
        vector tilt = up.VectorToAngles();
        tilt[1] = Math.Clamp(tilt[1] + 270, 0, 360);
        vector heading = vector.Zero;
        heading[0] = ahead.VectorToAngles()[0] + 360 - tilt[0];
        vector turned[3];
        vector tilted[3];
        vector both[3];
        Math3D.YawPitchRollMatrix(heading, turned);
        Math3D.YawPitchRollMatrix(tilt, tilted);
        Math3D.MatrixMultiply3(tilted, turned, both);
        angles = Math3D.MatrixToAngles(both);
        return true;
    }

    protected static float Ground(vector at, float height)
    {
        return GetGame().SurfaceRoadY3D(at[0], height + 1.0, at[2], RoadSurfaceDetection.UNDER);
    }

    protected static vector Spot(vector place[4], float aside, float above, float ahead)
    {
        return place[3] + place[0] * aside + place[1] * above + place[2] * ahead;
    }

    // Somebody where the new body goes. Of the finished helicopter only the cabin counts: the
    // rest of it is already there.
    protected static bool Crowded(vector place[4], bool fresh)
    {
        s_Near.Clear();
        s_Holds.Clear();
        GetGame().GetObjectsAtPosition3D(place[3], 5.0, s_Near, s_Holds);
        foreach (Object near : s_Near)
        {
            if (!near || !near.IsMan())
                continue;
            vector off = near.GetPosition() - place[3];
            float ahead = vector.Dot(off, place[2]);
            float aside = Math.AbsFloat(vector.Dot(off, place[0]));
            vector cabin = Vector(aside, 0, ahead - DRUM_AHEAD);
            if (cabin.Length() < 0.6)
                return true;
            if (!fresh)
                continue;
            if (aside < 0.75 && ahead > -4.3 && ahead < 1.75)
                return true;
            if (aside < 1.25 && ahead > -1.25 && ahead < 0.1)
                return true;
        }
        return false;
    }

    // Cabin, engine bay, tail and fins of the helicopter on its skids. The first job also wants
    // the disc of the rotor free.
    protected static bool Clear(EntityAI work, vector place[4], vector angles, bool fresh)
    {
        if (Blocked(work, Spot(place, 0, 1.08, 0.80), angles, "1.6 1.7 1.5"))
            return false;
        if (Blocked(work, Spot(place, 0, 0.95, -0.50), angles, "2.0 1.5 1.0"))
            return false;
        if (Blocked(work, Spot(place, 0, 1.37, -2.40), angles, "0.5 0.7 2.8"))
            return false;
        if (Blocked(work, Spot(place, 0, 1.45, -3.60), angles, "1.2 1.7 1.0"))
            return false;
        return !fresh || !Blocked(work, Spot(place, 0, 2.40, 0), angles, "4.2 0.3 4.2");
    }

    protected static bool Blocked(EntityAI work, vector center, vector angles, vector size)
    {
        s_Skip.Clear();
        s_Hit.Clear();
        s_Skip.Insert(work);
        if (!GetGame().IsBoxColliding(center, angles, size, s_Skip, s_Hit))
            return false;
        vector bounds[2];
        foreach (Object thing : s_Hit)
        {
            // People are measured apart, and the materials lie around while the work goes on.
            if (!thing || thing == work || thing.IsMan() || thing.IsBush())
                continue;
            EntityAI piece = EntityAI.Cast(thing);
            if (piece && (piece.GetHierarchyParent() || piece.IsSetForDeletion()))
                continue;
            ItemBase loose = ItemBase.Cast(thing);
            if (loose && loose.IsTakeable())
                continue;
            if (thing.GetCollisionBox(bounds))
                return true;
        }
        return false;
    }

    // One step of the server. What replaces the old piece is complete before that one goes, and
    // a failure leaves everything as it was.
    static bool Finish(EntityAI work, PlayerBase player, float gas)
    {
        int answer = Survey(work, player, gas);
        if (!GetGame().IsServer() || answer != READY)
        {
            Print("[GAVIOTA-FRAME] work stopped, answer " + answer.ToString());
            return false;
        }
        EntityAI made;
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(work);
        if (frame)
            made = MakeHelicopter(frame);
        else
            made = MakeFrame(Barrel_Blue.Cast(work), player);
        if (!made)
        {
            Print("[GAVIOTA-FRAME] work refused at " + work.GetPosition().ToString() + ", nothing changed");
            return false;
        }
        Print("[GAVIOTA-FRAME] " + work.GetType() + " turned into " + made.GetType() + " at " + made.GetPosition().ToString());
        // Somebody else may finish the same work within this step.
        work.SetPrepareToDelete();
        GetGame().ObjectDelete(work);
        return true;
    }

    protected static EntityAI MakeFrame(Barrel_Blue drum, PlayerBase player)
    {
        vector place[4];
        vector angles;
        if (!drum || !Stand(drum, player, place, angles))
            return null;
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(GetGame().CreateObjectEx("LFGaviota_Frame", place[3], ECE_OBJECT_SWAP));
        if (!frame)
            return null;
        frame.SetPosition(place[3]);
        frame.SetOrientation(angles);
        frame.SetHealth01("", "", drum.GetHealth01("", ""));
        frame.SetSynchDirty();
        return frame;
    }

    // The generator moves over with its spark plug and its fuel. The other materials end here.
    protected static EntityAI MakeHelicopter(LFGaviota_Frame frame)
    {
        EntityAI drive = frame.FindAttachmentBySlotName("LFGaviotaDrive");
        LFHeli_Gaviota heli = LFHeli_Gaviota.Cast(GetGame().CreateObjectEx("LFHeli_Gaviota", frame.ModelToWorld(Vector(0, SKID_HEIGHT, 0)), ECE_OBJECT_SWAP));
        if (!heli || !drive)
            return null;
        heli.SetOrientation(frame.GetOrientation());
        if (!heli.ServerTakeEntityToTargetAttachmentEx(heli, drive, InventorySlots.GetSlotIdFromString("LFGaviotaDrive")))
        {
            GetGame().ObjectDelete(heli);
            return null;
        }
        KeepUnlisted(heli);
        heli.SetSynchDirty();
        return heli;
    }

    // Materials and hours of work would vanish within the hour on a server whose economy does
    // not list these classes. A lifetime set in types.xml is left alone.
    static void KeepUnlisted(EntityAI thing)
    {
        if (Math.AbsFloat(thing.GetLifetimeMax() - UNLISTED_LIFETIME) > 1.0)
            return;
        thing.SetLifetimeMax(LIFETIME);
        thing.SetLifetime(LIFETIME);
    }
}

class LFGavWeldActionData : ActionData
{
    EntityAI m_Canister;        // server
    float m_GasBefore;
    float m_GasAfter;
}

class ActionLFGavWeldCB : ActionContinuousBaseCB
{
    override void CreateActionComponent()
    {
        m_ActionData.m_ActionComponent = new CAContinuousTime(LFGaviotaWorks.WORK_TIME);
    }
}

// Blowtorch in hands, looking at the barrel or at the airframe. The prompt also tells what is
// missing. Only when nothing is, the work starts.
class ActionLFGavWeld : ActionContinuousBase
{
    protected EntityAI m_Seen;          // client: last piece surveyed for the prompt
    protected float m_SeenAt;
    protected int m_Answer;
    protected string m_Prompt;

    void ActionLFGavWeld()
    {
        m_CallbackClass = ActionLFGavWeldCB;
        m_CommandUID = DayZPlayerConstants.CMD_ACTIONFB_FLAME_REPAIR;
        m_StanceMask = DayZPlayerConstants.STANCEMASK_ERECT | DayZPlayerConstants.STANCEMASK_CROUCH;
        m_SpecialtyWeight = UASoftSkillsWeight.PRECISE_LOW;
        m_FullBody = true;
        m_LockTargetOnUse = false;
        m_Text = "#STR_LFGAVIOTA_WELD";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINonRuined();
        m_ConditionTarget = new CCTCursor(UAMaxDistances.REPAIR);
    }

    override ActionData CreateActionData()
    {
        LFGavWeldActionData action_data = new LFGavWeldActionData();
        return action_data;
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        EntityAI work = LFGaviotaWorks.Work(target);
        if (!work || !player || player.GetCommand_Vehicle())
            return false;
        float gas = LFGaviotaWorks.Gas(LFGaviotaWorks.Canister(item));
        if (GetGame().IsDedicatedServer())
            return LFGaviotaWorks.Survey(work, player, gas) == LFGaviotaWorks.READY;
        float now = GetGame().GetTickTime();
        if (work != m_Seen || Math.AbsFloat(now - m_SeenAt) > 0.4)
        {
            m_Seen = work;
            m_SeenAt = now;
            m_Answer = LFGaviotaWorks.Survey(work, player, gas);
            m_Prompt = Prompt(work);
        }
        return m_Answer != LFGaviotaWorks.NONE;
    }

    protected string Prompt(EntityAI work)
    {
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(work);
        if (frame && m_Answer == LFGaviotaWorks.LACKING)
            return frame.MissingText();
        if (m_Answer != LFGaviotaWorks.READY)
            return "#STR_LFGAVIOTA_NO" + m_Answer.ToString();
        if (frame)
            return "#STR_LFGAVIOTA_FINISH";
        return "#STR_LFGAVIOTA_WELD";
    }

    override void OnActionInfoUpdate(PlayerBase player, ActionTarget target, ItemBase item)
    {
        m_Text = m_Prompt;
    }

    // Shown without its key while something is missing.
    override bool CanBeStarted()
    {
        return GetGame().IsDedicatedServer() || m_Answer == LFGaviotaWorks.READY;
    }

    // The server sets the action up before it reads the target of the client. Its own survey is in
    // ActionCondition, asked right after with that target, and in Finish when the work ends.
    override bool SetupAction(PlayerBase player, ActionTarget target, ItemBase item, out ActionData action_data, Param extra_data = NULL)
    {
        if (!GetGame().IsDedicatedServer() && LFGaviotaWorks.Survey(LFGaviotaWorks.Work(target), player, LFGaviotaWorks.Gas(LFGaviotaWorks.Canister(item))) != LFGaviotaWorks.READY)
            return false;
        return super.SetupAction(player, target, item, action_data, extra_data);
    }

    // The gas goes down meanwhile. The whole survey is repeated at the end, on the server.
    override bool ActionConditionContinue(ActionData action_data)
    {
        LFGavWeldActionData data = LFGavWeldActionData.Cast(action_data);
        if (data && data.m_Canister && data.m_Canister != LFGaviotaWorks.Canister(data.m_MainItem))
            return false;
        EntityAI work = LFGaviotaWorks.Work(action_data.m_Target);
        if (!work || work.IsRuined() || work.IsSetForDeletion())
            return false;
        LFGaviota_Frame frame = LFGaviota_Frame.Cast(work);
        if (frame)
            return frame.Complete();
        return LFGaviotaWorks.Bare(Barrel_Blue.Cast(work));
    }

    override void OnStartAnimationLoopServer(ActionData action_data)
    {
        super.OnStartAnimationLoopServer(action_data);
        LFGavWeldActionData data = LFGavWeldActionData.Cast(action_data);
        data.m_Canister = LFGaviotaWorks.Canister(data.m_MainItem);
        data.m_GasBefore = LFGaviotaWorks.Gas(data.m_Canister);
        data.m_GasAfter = data.m_GasBefore;
        data.m_MainItem.GetCompEM().SwitchOn();
    }

    override void OnFinishProgressServer(ActionData action_data)
    {
        super.OnFinishProgressServer(action_data);
        LFGavWeldActionData data = LFGavWeldActionData.Cast(action_data);
        if (!LFGaviotaWorks.Finish(LFGaviotaWorks.Work(data.m_Target), data.m_Player, data.m_GasBefore))
            return;
        data.m_GasAfter = Math.Max(data.m_GasBefore - LFGaviotaWorks.GAS, 0);
        LFGaviotaWorks.SetGas(data.m_Canister, data.m_GasAfter);
    }

    // A finished job costs one small canister however long the torch burned. A job left halfway
    // costs nothing.
    override void OnEndServer(ActionData action_data)
    {
        super.OnEndServer(action_data);
        LFGavWeldActionData data = LFGavWeldActionData.Cast(action_data);
        if (data.m_MainItem && data.m_MainItem.GetCompEM())
            data.m_MainItem.GetCompEM().SwitchOff();
        if (data.m_Canister)
            LFGaviotaWorks.SetGas(data.m_Canister, data.m_GasAfter);
    }
}

// Puts what the hands hold into the airframe. Of a bigger pile of sheets it takes what fits.
class ActionLFGavMount : ActionAttachOnSelection
{
    // As far as the torch: whoever has just welded need not step closer.
    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINonRuined();
        m_ConditionTarget = new CCTCursor(UAMaxDistances.REPAIR);
    }

    override int FindSlotIdToAttachOrCombine(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFGaviota_Frame frame = LFGaviota_Frame.Seen(target);
        if (!frame)
            return InventorySlots.INVALID;
        return frame.SlotFor(item);
    }

    override void OnExecuteClient(ActionData action_data)
    {
        ClearInventoryReservationEx(action_data);
        LFGaviota_Frame frame = LFGaviota_Frame.Seen(action_data.m_Target);
        AttachActionData data = AttachActionData.Cast(action_data);
        ItemBase item = action_data.m_MainItem;
        if (!frame || !data || !item)
            return;
        ItemBase there = ItemBase.Cast(frame.GetInventory().FindAttachment(data.m_AttSlot));
        if (there)
            there.CombineItemsClient(item);
        else if (item.IsSplitable() && item.GetQuantity() > item.GetTargetQuantityMax(data.m_AttSlot))
            item.SplitIntoStackMaxClient(frame, data.m_AttSlot);
        else
            data.m_Player.PredictiveTakeEntityToTargetAttachmentEx(frame, item, data.m_AttSlot);
    }
}

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFGavWeld);
        actions.Insert(ActionLFGavMount);
    }
}

// After the ones of the game: on a damaged barrel the repair comes first.
modded class Blowtorch
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavWeld);
    }
}

// The airframe has the action above for every material, the wire included.
modded class ActionAttach
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (LFGaviota_Frame.Seen(target))
            return false;
        return super.ActionCondition(player, target, item);
    }
}

modded class MetalWire
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavMount);
    }
}

modded class MetalPlate
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavMount);
    }
}

modded class Pipe
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavMount);
    }
}

modded class ElectronicRepairKit
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavMount);
    }
}

modded class PowerGenerator
{
    override void SetActions()
    {
        super.SetActions();
        AddAction(ActionLFGavMount);
    }
}

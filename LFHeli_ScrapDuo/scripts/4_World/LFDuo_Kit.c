// ============================================================================
// LFHeli Scrap Duo - the kit that turns a parked Scrap into the two-seater.
// The kit lies on the ground beside the airframe and the airframe has to be empty, battery and
// spark plug included. No item changes owner during the work, so none can be lost or copied.
// What does pass on is the damage, the fluids and whatever the mods of the server store in the
// vehicle: owner, lock, keys.
// ============================================================================
class LFScrap_DuoKit extends Inventory_Base
{
    bool m_LFDuoSpent;      // server: already fitted, about to leave the world
}

// Access to the protected state of the core. Nothing of the single-seat airframe changes.
modded class LFHeli_Scrap
{
    bool m_LFDuoSpent;      // server: already replaced, about to leave the world

    bool LFDuoParked()
    {
        if (m_LFDuoSpent || IsRuined() || LFHeliEngineOnReplicated() || GetVelocity(this).Length() > 0.15)
            return false;
        // The state of the airframe is not sent to the clients. They look at the rotor they draw.
        if (GetGame().IsServer() && m_State != LFHeliState.PARKED)
            return false;
        if (!GetGame().IsDedicatedServer() && m_RotorVisSpin > ROTOR_IDLE)
            return false;
        vector up = GetDirectionUp();
        if (up[1] < 0.85)
            return false;
        for (int seat = 0; seat < CrewSize(); seat++)
        {
            if (CrewMember(seat))
                return false;
        }
        return true;
    }

    bool LFDuoBare()
    {
        if (!GetInventory() || GetInventory().AttachmentCount() > 0)
            return false;
        CargoBase hold = GetInventory().GetCargo();
        return !hold || hold.GetItemCount() == 0;
    }

    // Ahead of the ones of the game: from close by its push would cover this prompt.
    override void SetActions()
    {
        AddAction(ActionLFDuoFit);
        super.SetActions();
    }
}

class LFDuoFitting
{
    static const int NONE = 0;          // no kit at hand, or not the right airframe
    static const int CARRIED = 1;       // the kit is still in the hands
    static const int BUSY = 2;          // running, tilted or with somebody aboard
    static const int LOADED = 3;        // something left inside
    static const int CRAMPED = 4;       // no room for the longer airframe
    static const int READY = 5;

    static const float WORK_TIME = 20.0;    // s
    static const float REACH = 4.5;         // m, from the airframe to the kit

    protected static ref array<Object> s_Near = new array<Object>;
    protected static ref array<CargoBase> s_Holds = new array<CargoBase>;
    protected static ref array<Object> s_Skip = new array<Object>;
    protected static ref array<Object> s_Hit = new array<Object>;

    static int Survey(LFHeli_Scrap heli, PlayerBase player, out LFScrap_DuoKit kit)
    {
        kit = null;
        if (!heli || !player || heli.GetType() != "LFHeli_Scrap" || heli.IsRuined())
            return NONE;
        ItemBase held = player.GetItemInHands();
        if (LFScrap_DuoKit.Cast(held))
            return CARRIED;
        if (held && held.IsHeavyBehaviour())
            return NONE;
        s_Near.Clear();
        s_Holds.Clear();
        GetGame().GetObjectsAtPosition3D(heli.GetPosition(), REACH, s_Near, s_Holds);
        bool crowded = false;
        foreach (Object near : s_Near)
        {
            if (!near)
                continue;
            LFScrap_DuoKit found = LFScrap_DuoKit.Cast(near);
            if (found && !kit && !found.m_LFDuoSpent && !found.IsRuined() && !found.GetHierarchyParent() && !found.IsSetForDeletion())
                kit = found;
            if (near.IsMan() && InTheWay(heli, near.GetPosition()))
                crowded = true;
        }
        if (!kit)
            return NONE;
        if (!heli.LFDuoParked())
            return BUSY;
        if (!heli.LFDuoBare())
            return LOADED;
        if (crowded || !Fits(heli, kit))
            return CRAMPED;
        return READY;
    }

    // Feet inside the longer body or its wider set back axle.
    protected static bool InTheWay(LFHeli_Scrap heli, vector where)
    {
        vector at = heli.WorldToModel(where);
        float side = Math.AbsFloat(at[0]);
        if (side < 0.62 && at[2] > -1.75 && at[2] < 2.25)
            return true;
        return side < 1.55 && at[2] > -1.75 && at[2] < -0.60;
    }

    // Second seat, axle, nose and tail of the two-seater, in model space.
    protected static bool Fits(LFHeli_Scrap heli, LFScrap_DuoKit kit)
    {
        if (Blocked(heli, kit, "0 0.2 -0.95", "0.6 1.0 0.8"))
            return false;
        if (Blocked(heli, kit, "0 -0.3 -1.16", "2.5 0.9 0.6"))
            return false;
        if (Blocked(heli, kit, "0 0 1.65", "1.1 1.1 0.5"))
            return false;
        return !Blocked(heli, kit, "-0.15 1.4 -4.0", "0.7 1.0 1.0");
    }

    protected static bool Blocked(LFHeli_Scrap heli, LFScrap_DuoKit kit, vector center, vector size)
    {
        s_Skip.Clear();
        s_Hit.Clear();
        s_Skip.Insert(heli);
        s_Skip.Insert(kit);
        if (!GetGame().IsBoxColliding(heli.ModelToWorld(center), heli.GetOrientation(), size, s_Skip, s_Hit))
            return false;
        vector bounds[2];
        foreach (Object thing : s_Hit)
        {
            // People are measured apart and loose items lie around while the airframe is emptied.
            if (!thing || thing.IsMan() || thing.IsBush() || heli.IsIgnoredObject(thing))
                continue;
            ItemBase loose = ItemBase.Cast(thing);
            if (loose && loose.IsTakeable())
                continue;
            if (thing.GetCollisionBox(bounds))
                return true;
        }
        return false;
    }

    // Same spot, raised by what the ground comes up under the wheels of the longer airframe.
    protected static vector Rest(LFHeli_Scrap heli)
    {
        vector wheels[3];
        wheels[0] = "0 -0.9 1.59";
        wheels[1] = "1.15 -0.9 -1.16";
        wheels[2] = "-1.15 -0.9 -1.16";
        float lift = 0;
        for (int i = 0; i < 3; i++)
        {
            vector at = heli.ModelToWorld(wheels[i]);
            float ground = GetGame().SurfaceRoadY3D(at[0], at[1] + 0.5, at[2], RoadSurfaceDetection.UNDER);
            lift = Math.Max(lift, ground - at[1]);
        }
        vector position = heli.GetPosition();
        position[1] = position[1] + Math.Min(lift, 0.5) + 0.02;
        return position;
    }

    // One step of the server. The new airframe is complete before the old one goes, and a
    // failure leaves the old one and the kit as they were.
    static bool Convert(LFHeli_Scrap heli, PlayerBase player)
    {
        LFScrap_DuoKit kit;
        int answer = Survey(heli, player, kit);
        if (!GetGame().IsServer() || answer != READY)
        {
            Print("[LF-SCRAPDUO] fitting stopped, answer " + answer.ToString());
            return false;
        }
        int layer = dBodyGetInteractionLayer(heli);
        dBodySetInteractionLayer(heli, PhxInteractionLayers.NOCOLLISION);
        LFHeli_ScrapDuo duo = LFHeli_ScrapDuo.Cast(GetGame().CreateObjectEx("LFHeli_ScrapDuo", Rest(heli), ECE_OBJECT_SWAP));
        bool loaded = false;
        if (duo)
        {
            duo.SetOrientation(heli.GetOrientation());
            // The way of the game with a weapon that changes class, Weapon_Base.CopyWeaponStateFrom:
            // what the old one would save, the new one loads. Both write the same classes.
            ScriptReadWriteContext store = new ScriptReadWriteContext;
            heli.OnStoreSave(store.GetWriteContext());
            loaded = duo.OnStoreLoad(store.GetReadContext(), GetGame().SaveVersion());
        }
        if (!loaded)
        {
            if (duo)
                GetGame().ObjectDelete(duo);
            dBodySetInteractionLayer(heli, layer);
            Print("[LF-SCRAPDUO] fitting refused at " + heli.GetPosition().ToString() + ", nothing changed");
            return false;
        }
        duo.AfterStoreLoad();
        MiscGameplayFunctions.TransferEntityHealth(heli, duo);
        Pour(heli, duo, CarFluid.FUEL);
        Pour(heli, duo, CarFluid.OIL);
        Pour(heli, duo, CarFluid.BRAKE);
        Pour(heli, duo, CarFluid.COOLANT);
        // A server whose economy lists only the single-seater would soon clean the new class up.
        duo.SetLifetimeMax(Math.Max(heli.GetLifetimeMax(), duo.GetLifetimeMax()));
        duo.SetLifetime(Math.Max(heli.GetLifetime(), duo.GetLifetime()));
        duo.SetSynchDirty();
        Print("[LF-SCRAPDUO] LFHeli_Scrap turned into LFHeli_ScrapDuo at " + duo.GetPosition().ToString());
        // Somebody else may finish the same work within this step.
        kit.m_LFDuoSpent = true;
        heli.m_LFDuoSpent = true;
        GetGame().ObjectDelete(kit);
        GetGame().ObjectDelete(heli);
        return true;
    }

    // In litres: the tanks of the two airframes differ.
    protected static void Pour(LFHeli_Scrap from, LFHeli_ScrapDuo to, CarFluid fluid)
    {
        float litres = from.GetFluidFraction(fluid) * from.GetFluidCapacity(fluid);
        to.LeakAll(fluid);
        to.Fill(fluid, Math.Min(litres, to.GetFluidCapacity(fluid)));
    }
}

class ActionLFDuoFitCB : ActionContinuousBaseCB
{
    override void CreateActionComponent()
    {
        m_ActionData.m_ActionComponent = new CAContinuousTime(LFDuoFitting.WORK_TIME);
    }
}

// Held on the airframe with the kit on the ground beside it. The prompt also tells what is
// missing. Only a ready airframe starts the work.
class ActionLFDuoFit : ActionContinuousBase
{
    protected LFHeli_Scrap m_Seen;      // client: last airframe surveyed for the prompt
    protected int m_Answer;
    protected float m_SeenAt;

    void ActionLFDuoFit()
    {
        m_CallbackClass = ActionLFDuoFitCB;
        m_CommandUID = DayZPlayerConstants.CMD_ACTIONFB_INTERACT;
        m_StanceMask = DayZPlayerConstants.STANCEMASK_ERECT | DayZPlayerConstants.STANCEMASK_CROUCH;
        m_SpecialtyWeight = UASoftSkillsWeight.PRECISE_LOW;
        m_FullBody = true;
        m_LockTargetOnUse = false;
        m_Text = "#STR_LFSCRAPDUO_FIT";
    }

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTCursor(UAMaxDistances.DEFAULT);
    }

    override typename GetInputType()
    {
        return ContinuousInteractActionInput;
    }

    protected LFHeli_Scrap Airframe(ActionTarget target)
    {
        if (!target)
            return null;
        LFHeli_Scrap heli = LFHeli_Scrap.Cast(target.GetObject());
        if (!heli)
            heli = LFHeli_Scrap.Cast(target.GetParent());
        return heli;
    }

    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        LFHeli_Scrap heli = Airframe(target);
        if (!heli || !player || player.GetCommand_Vehicle())
            return false;
        LFScrap_DuoKit kit;
        if (GetGame().IsDedicatedServer())
            return LFDuoFitting.Survey(heli, player, kit) == LFDuoFitting.READY;
        float now = GetGame().GetTickTime();
        if (heli != m_Seen || Math.AbsFloat(now - m_SeenAt) > 0.4)
        {
            m_Seen = heli;
            m_SeenAt = now;
            m_Answer = LFDuoFitting.Survey(heli, player, kit);
        }
        if (m_Answer == LFDuoFitting.NONE)
            return false;
        // What is missing never stands between a player and the seat.
        if (m_Answer > LFDuoFitting.CARRIED && m_Answer < LFDuoFitting.READY && target.GetObject() == heli)
            return heli.CrewPositionIndex(target.GetComponentIndex()) < 0;
        return true;
    }

    override void OnActionInfoUpdate(PlayerBase player, ActionTarget target, ItemBase item)
    {
        m_Text = "#STR_LFSCRAPDUO_FIT";
        if (m_Answer > LFDuoFitting.NONE && m_Answer < LFDuoFitting.READY)
            m_Text = "#STR_LFSCRAPDUO_FIT" + m_Answer.ToString();
    }

    // The server sets the action up before it reads the target of the client. Its own survey is in
    // ActionCondition, asked right after with that target, and in Convert when the work ends.
    override bool SetupAction(PlayerBase player, ActionTarget target, ItemBase item, out ActionData action_data, Param extra_data = NULL)
    {
        LFScrap_DuoKit kit;
        if (!GetGame().IsDedicatedServer() && LFDuoFitting.Survey(Airframe(target), player, kit) != LFDuoFitting.READY)
            return false;
        return super.SetupAction(player, target, item, action_data, extra_data);
    }

    // The whole survey is repeated at the end, on the server.
    override bool ActionConditionContinue(ActionData action_data)
    {
        LFHeli_Scrap heli = Airframe(action_data.m_Target);
        if (!heli)
            return false;
        return heli.LFDuoParked() && heli.LFDuoBare();
    }

    override void OnFinishProgressServer(ActionData action_data)
    {
        LFDuoFitting.Convert(Airframe(action_data.m_Target), action_data.m_Player);
    }
}

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFDuoFit);
    }
}

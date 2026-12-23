// Amount belongs to the kit, not to the vehicle. A zero balance is a valid item.
class LFK_Module extends Inventory_Base
{
    // Kept on the physical part during an operator change or hot swap.
    float m_LFKReadyAt;

    void LFK_Module()
    {
        if (GetGame() && GetGame().IsDedicatedServer())
            m_LFKReadyAt = GetGame().GetTickTime() + 4.0;
    }

    protected float m_LFKLastPulse;
    protected int m_LFKHeat;

    // Heat travels with the part. Short taps cannot reset a burst.
    void LFKHeat(int mode, float now)
    {
        int maxPulses = 12;
        float cooling = 2.4;
        if (mode == 4)
        {
            maxPulses = 10;
            cooling = 3.0;
        }
        if (now - m_LFKLastPulse > cooling)
            m_LFKHeat = 0;
        m_LFKLastPulse = now;
        m_LFKHeat++;
        if (m_LFKHeat >= maxPulses)
        {
            m_LFKReadyAt = now + cooling;
            m_LFKHeat = 0;
        }
    }

    bool LFKDebit(int units)
    {
        if (!GetGame().IsDedicatedServer() || IsRuined() || units < 1)
            return false;
        int available = Math.Floor(GetQuantity());
        if (available < units)
            return false;
        SetQuantity(available - units, false);
        return GetQuantity() == available - units;
    }
}

class LFKParts
{
    static const int MAGNET = 1;
    static const int CROP = 2;
    static const int SIDES = 3;
    static const int FLAME = 4;

    static LFK_Module Part(LFHeli_Scrap heli, int mode)
    {
        if (!heli)
            return null;
        switch (mode)
        {
            case 1: return LFScrap_Magnet.Cast(heli.FindAttachmentBySlotName("LFScrap_MagnetSlot"));
            case 2: return LFScrap_Crop.Cast(heli.FindAttachmentBySlotName("LFScrap_CropSlot"));
            case 3: return LFScrap_Sides.Cast(heli.FindAttachmentBySlotName("LFScrap_SidesSlot"));
            case 4: return LFScrap_FT.Cast(heli.FindAttachmentBySlotName("LFScrap_FTSlot"));
        }
        return null;
    }

    static int Supply(ItemBase source)
    {
        if (!source || source.IsRuined())
            return 0;
        Ammo_556x45 pile = Ammo_556x45.Cast(source);
        if (pile && pile.GetAmmoCount() > 0)
            return SIDES;
        if (!source.IsLiquidContainer() || source.GetQuantity() < 1 || source.GetIsFrozen())
            return 0;
        if (source.GetLiquidType() == LIQUID_WATER)
            return CROP;
        if (source.GetLiquidType() == LIQUID_GASOLINE)
            return FLAME;
        return 0;
    }

    static bool Serviceable(LFHeli_Scrap heli, PlayerBase player, int mode)
    {
        if (!heli || !player || !player.IsAlive() || player.IsUnconscious() || player.GetCommand_Vehicle())
            return false;
        if (heli.IsRuined() || heli.LFHeliEngineOnReplicated() || GetVelocity(heli).Length() > 0.15)
            return false;
        if (vector.DistanceSq(player.GetPosition(), heli.GetPosition()) > 10.24)
            return false;
        LFK_Module kit = Part(heli, mode);
        if (!kit || kit.IsRuined() || kit.GetQuantity() >= kit.GetQuantityMax())
            return false;
        return Supply(player.GetItemInHands()) == mode;
    }

    // One non-yielding server transaction. SetQuantity's result isn't a success flag.
    static bool Service(LFHeli_Scrap heli, PlayerBase player, int mode)
    {
        if (!GetGame().IsDedicatedServer() || !Serviceable(heli, player, mode))
            return false;
        LFK_Module kit = Part(heli, mode);
        ItemBase source = player.GetItemInHands();
        if (!kit || !source || source.GetHierarchyRootPlayer() != player || kit.GetHierarchyParent() != heli)
            return false;
        if (mode == CROP && source.GetAgents() != 0)
            return false;

        Ammo_556x45 pile = Ammo_556x45.Cast(source);
        int stock;
        float stored = source.GetQuantity();
        if (pile)
            stock = pile.GetAmmoCount();
        else
            stock = Math.Floor(source.GetQuantity());
        int before = Math.Floor(kit.GetQuantity());
        int delta = Math.Min(stock, kit.GetQuantityMax() - before);
        if (delta <= 0)
            return false;

        if (pile)
            pile.ServerSetAmmoCount(stock - delta);
        else
            source.SetQuantity(stored - delta, false);

        int remaining;
        if (pile)
            remaining = pile.GetAmmoCount();
        else
            remaining = Math.Floor(source.GetQuantity());
        if (remaining == stock - delta)
        {
            kit.SetQuantity(before + delta, false);
            if (kit.GetQuantity() == before + delta)
            {
                if (pile && remaining == 0)
                    GetGame().ObjectDelete(pile);
                return true;
            }
        }
        kit.SetQuantity(before, false);
        if (pile)
            pile.ServerSetAmmoCount(stock);
        else
            source.SetQuantity(stored, false);
        return false;
    }
}

class ActionLFKService : ActionInteractBase
{
    protected int m_LFKMode;

    override void CreateConditionComponents()
    {
        m_ConditionItem = new CCINone;
        m_ConditionTarget = new CCTCursor(UAMaxDistances.DEFAULT);
    }

    protected LFHeli_Scrap ResolveScrap(ActionTarget target)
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
        return LFKParts.Serviceable(ResolveScrap(target), player, m_LFKMode);
    }

    override void OnExecuteServer(ActionData action_data)
    {
        LFKParts.Service(ResolveScrap(action_data.m_Target), action_data.m_Player, m_LFKMode);
    }
}

class ActionLFKWater : ActionLFKService
{
    void ActionLFKWater()
    {
        m_LFKMode = 2;
        m_Text = "#STR_LFSCRAP_FILL_C";
    }
}
class ActionLFKLoad : ActionLFKService
{
    void ActionLFKLoad()
    {
        m_LFKMode = 3;
        m_Text = "#STR_LFSCRAP_FILL_S";
    }
}
class ActionLFKFuel : ActionLFKService
{
    void ActionLFKFuel()
    {
        m_LFKMode = 4;
        m_Text = "#STR_LFSCRAP_FILL_F";
    }
}

// The standard rear cap must follow the same parked-service rule as the kits.
// ActionBase also checks this condition while the refuel action is running.
modded class ActionFillFuel
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!super.ActionCondition(player, target, item))
            return false;
        LFHeli_Scrap heli = LFHeli_Scrap.Cast(target.GetObject());
        if (heli && (heli.LFHeliEngineOnReplicated() || GetVelocity(heli).Length() > 0.15))
            return false;
        return true;
    }
}

modded class ActionConstructor
{
    override void RegisterActions(TTypenameArray actions)
    {
        super.RegisterActions(actions);
        actions.Insert(ActionLFKWater);
        actions.Insert(ActionLFKLoad);
        actions.Insert(ActionLFKFuel);
    }
}
modded class PlayerBase
{
    override void SetActions(out TInputActionMap InputActionMap)
    {
        super.SetActions(InputActionMap);
        AddAction(ActionLFKWater, InputActionMap);
        AddAction(ActionLFKLoad, InputActionMap);
        AddAction(ActionLFKFuel, InputActionMap);
    }
}

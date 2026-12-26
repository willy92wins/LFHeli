// Ammunition of the door guns. Each gun has its own box in the helicopter, with a grid of its own,
// and fires only what is inside it. The boxes are part of the airframe: they come with it and
// nobody can take them out.
class LFHH_FeedBox extends Container_Base
{
    override bool CanReceiveItemIntoCargo(EntityAI item)
    {
        return LFHH_Feed.Fits(item) && super.CanReceiveItemIntoCargo(item);
    }

    override bool CanLoadItemIntoCargo(EntityAI item)
    {
        return LFHH_Feed.Fits(item) && super.CanLoadItemIntoCargo(item);
    }

    override bool CanSwapItemInCargo(EntityAI child_entity, EntityAI new_entity)
    {
        return LFHH_Feed.Fits(new_entity) && super.CanSwapItemInCargo(child_entity, new_entity);
    }

    override bool CanPutInCargo(EntityAI parent)
    {
        return false;
    }

    override bool CanPutIntoHands(EntityAI parent)
    {
        return false;
    }

    override bool IsTakeable()
    {
        return false;
    }
}

class LFHH_Feed
{
    static const string BOX = "LFHH_FeedBox";

    static string SlotOf(int seat)
    {
        if (seat == 3)
            return "LFHH_FeedR";
        return "LFHH_FeedL";
    }

    static bool Fits(EntityAI item)
    {
        return item && (item.IsKindOf("Ammo_308Win") || item.IsKindOf("Ammo_308WinTracer"));
    }

    // Loose rounds placed directly in the box of this gun. Ordinary inventory persistence keeps them.
    static int Available(LFHeli_HH60G_Armed air, int seat, out Ammunition_Base first)
    {
        first = null;
        if (!air || !air.GetInventory() || air.GetInventory().IsInventoryLocked())
            return 0;
        EntityAI box = air.FindAttachmentBySlotName(SlotOf(seat));
        if (!box || !box.GetInventory() || !box.GetInventory().GetCargo())
            return 0;
        CargoBase cargo = box.GetInventory().GetCargo();
        int count = 0;
        for (int i = 0; i < cargo.GetItemCount(); i++)
        {
            Ammunition_Base pile = Ammunition_Base.Cast(cargo.GetItem(i));
            if (!Fits(pile) || pile.IsRuined() || pile.GetAmmoCount() <= 0)
                continue;
            if (GameInventory.HasInventoryReservation(pile, null))
                continue;
            if (!first)
                first = pile;
            count += pile.GetAmmoCount();
        }
        return count;
    }

    static bool TakeOne(LFHeli_HH60G_Armed air, int seat)
    {
        if (!GetGame().IsDedicatedServer())
            return false;
        Ammunition_Base pile;
        if (Available(air, seat, pile) < 1 || !pile)
            return false;
        int before = pile.GetAmmoCount();
        pile.ServerSetAmmoCount(before - 1);
        if (pile.GetAmmoCount() != before - 1)
        {
            pile.ServerSetAmmoCount(before);
            return false;
        }
        if (before == 1)
            GetGame().ObjectDelete(pile);
        return true;
    }
}

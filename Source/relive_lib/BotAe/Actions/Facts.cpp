#include "Facts.hpp"

namespace BotAe {

Fact AbeIsAt(Cell cell)
{
    return {Fact::Kind::eAbeIsAt, cell, 0, 0};
}

Fact AbeStandsAt(const DirectionalStandSpot& spot)
{
    return {Fact::Kind::eAbeStandsAt, spot.mCell, spot.mFaceLeft ? 1 : 0, 0};
}

Fact AbeOnFeet()
{
    return {Fact::Kind::eAbeOnFeet, 0, 0, 0};
}

Fact AbeFaces(bool left)
{
    return {Fact::Kind::eAbeFaces, left ? 1 : 0, 0, 0};
}

Fact SwitchIs(s32 id, s32 value)
{
    return {Fact::Kind::eSwitchIs, id, value, 0};
}

Fact Carries(Item item, s32 count)
{
    return {Fact::Kind::eCarries, static_cast<s32>(item), count, 0};
}

Fact HasPower(Power power)
{
    return {Fact::Kind::eHasPower, static_cast<s32>(power), 0, 0};
}

Fact Crouched()
{
    return {Fact::Kind::eCrouched, 0, 0, 0};
}

Fact Hanging()
{
    return {Fact::Kind::eHanging, 0, 0, 0};
}

Fact AbeOffFloor(s32 y)
{
    return {Fact::Kind::eAbeOffFloor, y, 0, 0};
}

Fact AbeLeftPath(s32 path)
{
    return {Fact::Kind::eAbeLeftPath, path, 0, 0};
}

Fact Gone(u32 id)
{
    return {Fact::Kind::eGone, static_cast<s32>(id), 0, 0};
}

Fact MudIs(u32 id, MudState state)
{
    return {Fact::Kind::eMudIs, static_cast<s32>(id), static_cast<s32>(state), 0};
}

Fact MudAt(u32 id, Cell cell)
{
    return {Fact::Kind::eMudAt, static_cast<s32>(id), cell, 0};
}

Fact LiftIsAt(s32 x1, s32 x2, s32 y)
{
    return {Fact::Kind::eLiftIsAt, x1, x2, y};
}

Fact PortalOpen(u32 id)
{
    return {Fact::Kind::ePortalOpen, static_cast<s32>(id), 0, 0};
}

Fact SwitchIsOn(s32 id)
{
    return {Fact::Kind::eSwitchIsOn, id, 0, 0};
}

Fact SlogsOut(u32 stretch)
{
    return {Fact::Kind::eSlogsOut, static_cast<s32>(stretch), 0, 0};
}

} // namespace BotAe

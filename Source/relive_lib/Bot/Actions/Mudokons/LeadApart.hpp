#pragma once

#include "../Action.hpp"

// Lead a Mudokon along its own ledge to a portal on it while he goes another way: he has none on to that ledge. It is told to follow, and it comes along above (or
// below) him wherever he goes, for it looks only at how far off he is across (Mudokon::Brain_10_ListeningToAbe): it walks until it is level with him, a wall or the end
// of its floor. He goes to where his chant opens the portal from another floor (the place eChantFar) and waits until it stands by it: then Rescue from another floor.
// It stops and starts on the way, or gives up once it is there: neither matters, so nothing is kept.
// May know: the Mudokon and the portal (WorldView), the words and his own way (Line). About 70 lines (LeadApart.cpp).
namespace BotCore {

class LeadApart final : public Action
{
public:
    // stretch: the floor it is led along, where it has to be already (Lead::FloorsItIsLedOn)
    LeadApart(u32 mudId, u32 portalId, s32 stretch, s32 cost) : mMud(mudId), mPortal(portalId), mStretch(stretch), mCost(cost) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens(), StandsOn(mMud, mStretch)}; }
    Facts ExpectedResult() const override { return {StandsBy(mMud, mPortal), In(Who::Abe(), {PlaceKind::eChantFar, mPortal})}; }
    Facts Leaves(const WorldView& view) const override;
    bool Destination(Place& place) const override
    {
        place = {PlaceKind::eChantFar, mPortal};
        return true;
    }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (what is asked next needs the Mudokon where it is then)
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    s32 Cost(const Bot::NavGraph&) const override { return mCost; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers); // each Mudokon with each portal that hears him from another floor

private:
    u32 mMud;
    u32 mPortal;
    s32 mStretch;
    s32 mCost;
};

} // namespace BotCore

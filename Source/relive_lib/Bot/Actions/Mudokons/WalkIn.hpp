#pragma once

#include "../Action.hpp"

// Walk a Mudokon that walks on past him (it can not see) into a portal: hello, follow me, to a chant cell, and the chant as soon as it is in the portal's
// reach, while it still walks. Led and left to itself it walks on off the floor's end; so the lead and the rescue are one line, and the look-ahead plays
// none of it unless the whole passes. On a lift on the way it is told to wait, or it walks off the platform.
// May know: the Mudokon and the portal (WorldView), the lead's way (Lead), the words and keys (Line). About 70 lines (WalkIn.cpp).
namespace BotCore {

class WalkIn final : public Action
{
public:
    // stretch: the floor of the portal, where the Mudokon has to be (0: not known); gates: the switch facts that open what is shut on its way
    WalkIn(const Mudokon& mud, u32 portalId, s32 stretch, const Facts& gates) : mMud(mud.mId), mPortal(portalId), mSwitch(mud.mRescueSwitch), mHangs(mud.mHangs), mStretch(stretch), mGates(gates) {}
    Who WhoDoes() const override { return Who::Abe(); }
    bool Destination(Place& place) const override
    {
        place = {PlaceKind::eChant, mPortal};
        return true;
    }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where he chants from is the way's)
    Facts Keeps(const WorldView&) const override { return {BirdsAt(mPortal)}; }
    Facts Ends(const WorldView&) const override { return {Rescued(mMud)}; }
    bool IsAMatterOfWhen() const override { return true; } // (as a Rescue is: BirdPortal::VUpdate)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; }
    std::string Text() const override { return "Walk Mudokon#" + std::to_string(mMud) + " into portal#" + std::to_string(mPortal); }
    // The steps of a lead with the wait a Mudokon that walks on needs on a lift (public for the unit tests)
    static Line WithWaitsOnLifts(const Line& lead, u32 mud);
    static void Find(const WorldView& view, PossibleActions& offers); // each Mudokon that walks on, each portal

private:
    u32 mMud;
    u32 mPortal;
    s32 mSwitch;
    std::vector<u32> mHangs;
    s32 mStretch;
    Facts mGates;
};

} // namespace BotCore

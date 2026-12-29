#include "WalkIn.hpp"
#include "Lead.hpp"
#include "../../Moves/Line.hpp"
#include <set>

namespace BotCore {

Facts WalkIn::Preconditions() const
{
    Facts needs = {In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens(), BirdsAt(mPortal)};
    if (mStretch != 0)
    {
        needs.push_back(StandsOn(mMud, mStretch));
    }
    needs.insert(needs.end(), mGates.begin(), mGates.end());
    return needs;
}

// It is through, and the game sets its switch (as Rescue says it); he stands where he chanted
Facts WalkIn::ExpectedResult() const
{
    Facts changes = {Rescued(mMud), In(Who::Abe(), {PlaceKind::eChant, mPortal})};
    if (mSwitch != 0)
    {
        changes.push_back(SwitchIs(mSwitch, 1));
    }
    for (const u32 thing : mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Facts WalkIn::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eChant, mPortal}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

Line WalkIn::WithWaitsOnLifts(const Line& lead, u32 mud)
{
    Line line;
    for (const Step& step : lead)
    {
        line.push_back(step);
        if (step.mKind == Step::Kind::eUntil && step.mFact.mKey == RidesWith(mud).mKey)
        {
            line.push_back(Step::Say(Speak::eWait));
            line.push_back(Step::Until(WaitsForAWord(mud)));
        }
    }
    return line;
}

Lines WalkIn::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const Cell cell : Lead::CellsByWay(view, {PlaceKind::eChant, mPortal}))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            lines.push_back(WithWaitsOnLifts(Lead::LeadLine(view, mMud, mPortal, cell, gait, true), mMud));
            lines.back().push_back(Step::HoldUntil(Bot::Btn::eChant, Rescued(mMud)));
        }
    }
    return lines;
}

void WalkIn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const Portal& portal : view.Portals())
        {
            if (!mud.mAlive || mud.mRescuedNow || !mud.mWalksOn || mud.mCell < 0)
            {
                continue;
            }
            // (a wall may part the cells he chants from: it has to be on the floor of one of them, whichever)
            std::set<s32> stretches;
            for (const Cell cell : portal.mChantCells)
            {
                stretches.insert(view.StretchOf(cell));
            }
            for (const s32 stretch : stretches)
            {
                offers.Add<WalkIn>(mud, portal.mId, stretch, view.ShutGatesOn(mud.mCell, portal.mChantCells));
            }
        }
    }
}

} // namespace BotCore

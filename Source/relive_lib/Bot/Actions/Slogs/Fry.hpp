#pragma once

#include "../Action.hpp"

// A hunter that comes after him along his own floor runs into a wall's beam, if the beam is on by then. From the lever of a beam that is off he goes past it
// until the hunter is after him there, runs back to the lever and pulls it: what follows him is dead in the beam. How far past he goes is a line each, and when
// he sets out is the ask's start: the game says from which one the hunter follows and is too late.
// A lever that moves a lift takes a hunter away the same way: he goes over the lift's platform until it is after him, comes back to the lever, and pulls when it
// stands on the platform (the game says when). It is done when the hunter stands on the platform at the stop the lift was sent to, and the lift rests.
// May know: the hunter, the lever, the floor past its beam and the cells of its lift (WorldView).
namespace BotCore {

class Fry final : public Action
{
public:
    Fry(const Hunter& hunter, const Lever& lever, std::vector<Cell> past) : mHunter(hunter), mLever(lever), mPast(std::move(past)) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts ExpectedResult() const override { return mPast.empty() ? Facts{Changed(NumberOfGuid(mHunter.mGuid))} : Facts{Dead(mHunter.mId), Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool IsAMatterOfWhen() const override { return true; }
    Cell EndCell(const WorldView& view, std::size_t) const override { return mPast.empty() ? view.CellOf(Who::Abe()) : PullsFrom(view).mCell; }
    std::string Text() const override { return (mPast.empty() ? "Send hunter#" : "Fry hunter#") + std::to_string(mHunter.mId) + (mPast.empty() ? " off by the lift of lever#" : " in the beam of lever#") + std::to_string(mLever.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each hunter there is, with each lever that puts a beam on across its own floor or moves a lift

private:
    Lever::Stand PullsFrom(const WorldView& view) const;
    std::vector<Cell> PastItsLift(const WorldView& view, Cell here, s32& from, s32& to) const;
    Hunter mHunter;
    Lever mLever;
    std::vector<Cell> mPast; // the cells past the beam, the nearest first (none: it is a lift's lever, and the cells are those of his way to the hunter)
};

} // namespace BotCore

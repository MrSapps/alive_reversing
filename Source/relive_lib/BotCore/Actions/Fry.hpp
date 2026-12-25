#pragma once

#include "../Action.hpp"

// A hunter that comes after him along his own floor runs into a wall's beam, if the beam is on by then. From the lever of a beam that is off he goes past it
// until the hunter is after him there, runs back to the lever and pulls it: what follows him is dead in the beam. How far past he goes is a line each, and when
// he sets out is the ask's start: the game says from which one the hunter follows and is too late.
// May know: the hunter, the lever and the floor past its beam (View).
namespace BotCore {

class Fry final : public Action
{
public:
    Fry(const Hunter& hunter, const Lever& lever, std::vector<Cell> past) : mHunter(hunter), mLever(lever), mPast(std::move(past)) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts Changes() const override { return {Dead(mHunter.mId), Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool IsAMatterOfWhen() const override { return true; }
    Cell EndCell(const View& view, std::size_t) const override { return PullsFrom(view).mCell; }
    std::string Text() const override { return "Fry hunter#" + std::to_string(mHunter.mId) + " in the beam of lever#" + std::to_string(mLever.mId); }
    static void Find(const View& view, Offers& offers); // each hunter there is, with each lever that puts a beam on across its own floor

private:
    Lever::Stand PullsFrom(const View& view) const;
    Hunter mHunter;
    Lever mLever;
    std::vector<Cell> mPast; // the cells past the beam, the nearest first
};

} // namespace BotCore

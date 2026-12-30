#pragma once

#include "../Action.hpp"

// Throw what he has at a thing: a Slig, a mine, a UXB. Every way the game has him throw (up, far, down, away, and crouched), from every cell of the floor he is
// on, let go of at once or after a grenade's fuse has burnt a while in his hand. Which of them hits is the game's answer to the tries (Dead(id)): no flight,
// no fuse and no blast is reckoned here. The line ends when nothing is in the air, ticking or blowing up any more, so a miss is known at once.
// May know: the thing's place, to throw to its side (WorldView), whether what he throws burns.
namespace BotCore {

static const s32 kTimesForWhatIsOfUse = 4; // search: dearer than going there, taking a Slig over and letting it go

class Throw final : public Action
{
public:
    // last: it is the only one he has (or will have), so after it he has none and the machine gives again. ofUse: a Slig he takes over sends it on others. place: how many are nearer to him. noMore: the path gives none
    Throw(const Target& target, bool last, bool ofUse = false, s32 place = 0, bool noMore = false) : mTarget(target), mLast(last), mOfUse(ofUse), mPlace(place), mNoMore(noMore) {}
    bool SpendsTheLast() const override { return mLast && mNoMore; }
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost * (mOfUse ? kTimesForWhatIsOfUse : 1) + mPlace; }
    std::string Text() const override;
    How DoneBy() const override { return How::eThrow; }
    Tried WhatItTries() const override { return Tried::eFloor; }
    // (the Slig that hears it land and is then blown up is no loss)
    u32 TakesSlig() const override { return mTarget.mSlig ? mTarget.mId : 0; }
    bool IsHeard() const override { return !mTarget.mEats; }
    u32 TurnsAway() const override { return mTarget.mEats ? mTarget.mStopKey : 0; }
    static void Find(const WorldView& view, PossibleActions& offers);
    // The cells of the floor he is on that he walks to without leaving it, his own first, then the nearest
    static std::vector<Cell> CellsOfHisFloor(const WorldView& view, std::size_t most) { return CellsOfFloor(view, view.CellOf(Who::Abe()), most); }
    // The same of the floor of another cell
    static std::vector<Cell> CellsOfFloor(const WorldView& view, Cell here, std::size_t most, bool rolled = false);
    // The low cells of a floor he can only crouch on that he rolls to from such a cell, on the side of towardsX
    static std::vector<Cell> CrawledTo(const WorldView& view, Cell here, s32 towardsX, std::size_t most);

private:
    void AddFrom(const WorldView& view, const std::vector<Cell>& cells, Lines& lines) const;
    Target mTarget;
    bool mLast;
    bool mOfUse;
    s32 mPlace;
    bool mNoMore;
};

// Throw away all he has, where it harms nobody: a machine gives nothing to who has some, and he needs more than that. He does it where that machine is, once he has got there
class ThrowAway final : public Action
{
public:
    ThrowAway(s32 number, u32 giver) : mNumber(number), mGiver(giver) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {Thrown(Throwing::eCarries), In(Who::Abe(), {PlaceKind::eGiver, mGiver})}; }
    Facts ExpectedResult() const override { return {Thrown(Throwing::eCarries, false), Thrown(Throwing::eGiven, false), Thrown(Throwing::eMeat, false)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost * mNumber; }
    std::string Text() const override { return "Throw away what he has at giver#" + std::to_string(mGiver); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    s32 mNumber;
    u32 mGiver;
};

} // namespace BotCore

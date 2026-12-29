#pragma once

#include "../Action.hpp"

// Chant at an awake Slig from where he stands: Abe's chant takes the one the game picks (Abe::FindObjectToPossess: the first that can be taken
// over, a Slig only if it is on his screen and alive), so the offer is for that one. The chant is held until the pad is the Slig's (Holds(id)),
// which is about 70 frames after the game's take-over (Brain_Possessed's start-up, AliveLibAO/Slig.cpp:4160-4190); the key held through it is what
// keeps the Slig from being let go by the same chant (Slig::VUpdate clears mPreventDepossession only when the key is up). The actions after it are
// the Slig's (Who) until Leave. Taking it over changes what stopped him: Changed(id).
// May know: the Slig the game would take over (WorldView: which is the first of its screen). About 50 lines (TakeOver.cpp), Leave in the same file.
namespace BotCore {

class TakeOver final : public Action
{
public:
    // madeBy: the switch of a lever that lets it out of its spawner first (0: none)
    TakeOver(u32 sligId, u32 stopKey, std::vector<u32> others, s32 madeBy = 0) : mId(sligId), mStopKey(stopKey), mOthers(std::move(others)), mMadeBy(madeBy) {}
    Who WhoDoes() const override { return Who::Abe(); }
    // He stands on its screen and it is the first Slig of that screen in the game's list (the one his chant takes), alive: what the plan kills before is not taken over
    Facts Preconditions() const override
    {
        Facts needs = {In(Who::Abe(), {PlaceKind::eSligScreen, mId}), First(mId), Fact{Dead(mId).mKey, 0}};
        needs.insert(needs.end(), mMadeBy != 0 ? 1 : 0, SwitchIs(mMadeBy, 1));
        return needs;
    }
    // Another Slig, or a Glukkon, taken instead fails the try: none of the others is held
    Facts Keeps(const WorldView&) const override
    {
        Facts keeps;
        for (const u32 other : mOthers)
        {
            keeps.push_back(Fact{Holds(other).mKey, 0});
        }
        return keeps;
    }
    Facts ExpectedResult() const override { return {Holds(mId), Fact{HoldsNobody().mKey, 0}, Changed(mStopKey)}; }
    Lines InputToPerform(const WorldView&) const override; // {HoldUntil(chant, Holds(id))}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    u32 TakesSlig() const override { return mId; }
    bool IsAMatterOfWhen() const override { return true; } // (the Slig has to be on his screen, and the others off it, for as long as the chant takes)
    How DoneBy() const override { return How::eTake; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mId;
    u32 mStopKey;
    std::vector<u32> mOthers;
    s32 mMadeBy;
};

// Back in himself: the chant held at the Slig (it stands, the game's own end of a possession: Slig::Motion_37_Depossessing blows it up after 30
// frames, Slig.cpp:3380) until the pad is his again. In Oddysee it does not live: Dead(id) is a change too.
class Leave final : public Action
{
public:
    // comesAgain: what made it makes another, so it is never dead for good: then he is back when he stands there himself
    Leave(u32 sligId, u32 stopKey, std::vector<u32> behind, bool comesAgain = false) : mId(sligId), mStopKey(stopKey), mBehind(std::move(behind)), mComesAgain(comesAgain) {}
    Who WhoDoes() const override { return Who::Slig(mId); }
    Facts Preconditions() const override { return {Holds(mId)}; }
    // (with it gone the next Slig of its screen is the first)
    Facts ExpectedResult() const override
    {
        Facts changes = {Fact{Holds(mId).mKey, 0}, HoldsNobody(), Dead(mId), Changed(mStopKey)};
        for (const u32 next : mBehind)
        {
            changes.push_back(First(next));
        }
        return changes;
    }
    Facts ComesLater() const override { return mComesAgain ? Facts{Dead(mId)} : Facts(); }
    Lines InputToPerform(const WorldView&) const override; // {HoldUntil(chant, not Holds(id)), Until(Dead(id))}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    bool EndsPossession() const override { return true; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mId;
    u32 mStopKey;
    std::vector<u32> mBehind;
    bool mComesAgain;
};

} // namespace BotCore

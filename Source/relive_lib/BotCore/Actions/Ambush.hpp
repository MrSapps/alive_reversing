#pragma once

#include "../Action.hpp"

// A Slig whose beat leads over a bomb walks into it by itself when it is on. From a ledge he can hang from as long as he likes he goes up to the bomb when nobody
// is about, turns it on (Defuse's keys), goes back to a ledge and hangs there until the Slig is dead, all in one line: when to go is the ask's start. On a screen
// with no such ledge he goes up from another floor and stands on one after.
// May know: the Slig's floor, the bomb and the ledges (View).
namespace BotCore {

class Ambush final : public Action
{
public:
    Ambush(const Sligger& slig, u32 bomb) : mSlig(slig.mId), mStopKey(slig.StopperKey()), mBomb(bomb) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eHide, mBomb})}; }
    Facts Changes() const override { return {Dead(mSlig), Changed(mStopKey)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Hide until Slig#" + std::to_string(mSlig) + " walks into bomb#" + std::to_string(mBomb); }
    Cell EndCell(const View&, std::size_t) const override { return -1; }
    std::size_t GaitsPerWay() const override;
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const View& view, Offers& offers); // each Slig with a bomb on its own floor

private:
    u32 mSlig;
    u32 mStopKey;
    u32 mBomb;
};

} // namespace BotCore

#pragma once

#include "../Action.hpp"

// The held Slig empties a kennel: from just off its screen (the place eShootFrom of the kennel) it runs in, stands, faces the kennel and holds the trigger until every Slog the kennel
// can make has come and none of them lives (Dead(kennel) is the proof). Where on the screen it stops to outlive them the game says. The gun kicks it back a cell every few
// seconds: for the big ones it steps up again between two bursts.
// May know: the kennel's cell and how many it has still to make (View). About 60 lines (EmptyKennel.cpp).
namespace BotCore {

class EmptyKennel final : public Action
{
public:
    EmptyKennel(u32 sligId, const Kennel& kennel, bool byLever) : mSligId(sligId), mKennel(kennel), mByLever(byLever) {}
    Who WhoDoes() const override { return Who::Slig(mSligId); }
    Facts Needs() const override
    {
        Facts needs = {Holds(mSligId), In(Who::Slig(mSligId), {PlaceKind::eShootFrom, mKennel.mId})};
        if (mByLever)
        {
            needs.push_back(SwitchIs(mKennel.mSwitch, 1));
        }
        return needs;
    }
    Facts Changes() const override { return {Dead(mKennel.mId), Changed(NumberOfGuid(mKennel.mGuid))}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Empty kennel#" + std::to_string(mKennel.mId) + " with Slig#" + std::to_string(mSligId); }
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (the kick of the gun moves it)
    static void Find(const View& view, Offers& offers);

private:
    std::vector<Cell> StandsOn(const View& view, Cell here) const;
    u32 mSligId;
    Kennel mKennel;
    bool mByLever; // a lever sets it going, not the floor the Slig runs over: that comes first
};

} // namespace BotCore

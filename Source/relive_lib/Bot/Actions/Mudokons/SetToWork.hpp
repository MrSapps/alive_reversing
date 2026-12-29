#pragma once

#include "../../Planner/Crew.hpp"
#include "../Action.hpp"

// Set one Mudokon to one wheel, or have it pull one lever: called from where he stands it comes towards him and stops at a wheel on its way by itself (the
// game: Mudokon::StopAtWheel); or it follows and he walks on past the thing, by so much that it stands there when it stops from him. Then "work". It turns
// the wheel from then on, also when he has gone, until a hello or an "all o' ya" takes it off it; a lever it pulls once.
// May know: the Mudokon and the thing (Crew), the words (Line), a crew's way (Work). About 120 lines (SetToWork.cpp).
namespace BotCore {

class SetToWork final : public Action
{
public:
    // leads: he walks it there (it follows already); else he calls it from where he hears it. after: the wheel that is manned before this one (0: none), alone: the
    // thing sets its switch by itself, with nobody at another
    SetToWork(const Post& post, bool leads, u32 after, bool alone) : mMud(post.mMud.mId), mThing(post.mThing), mLeads(leads), mAfter(after), mAlone(alone) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Facts ComesLater() const override { return {NobodyListens()}; } // (it is at its work: but others may listen to him still)
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override { return mLeads ? 2 * kRoughCost : kRoughCost; }
    Tried WhatItTries() const override { return mLeads ? Tried::eAll : Tried::eCell; } // (called, it is a matter of the cell: the wheel has to lie between them)
    std::string Text() const override;

    static void Find(const WorldView& view, PossibleActions& offers); // the posts of each set of wheels, and what lies beyond him

private:
    std::vector<Cell> CellsPast(const WorldView& view) const;
    Fact Done() const;
    u32 mMud;
    Lever mThing;
    bool mLeads;
    u32 mAfter;
    bool mAlone;
};

} // namespace BotCore

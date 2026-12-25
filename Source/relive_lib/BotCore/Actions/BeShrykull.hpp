#pragma once

#include "../Action.hpp"

// With the power of both temples a chant makes him the Shrykull: every Slig, mine, bomb and orb of the screen he stands on is zapped, and the power is spent
// (AliveLibAO/Shrykull.cpp). What it got the world says afterwards; that the power is gone says it got something (with nobody there it is kept).
// May know: what there is on each screen (View::Targets).
namespace BotCore {

class BeShrykull final : public Action
{
public:
    // The first of the screen's things, by which the screen is named, and the numbers of all of them (what a never names them by)
    BeShrykull(u32 screenOf, const std::vector<u32>& things) : mScreenOf(screenOf), mThings(things) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {Thrown(Throwing::eShrykull), In(Who::Abe(), {PlaceKind::eScreenOf, mScreenOf})}; }
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Be the Shrykull on the screen of #" + std::to_string(mScreenOf); }
    static void Find(const View& view, Offers& offers); // each screen with something to zap, while he has the power

private:
    u32 mScreenOf;
    std::vector<u32> mThings;
};

} // namespace BotCore

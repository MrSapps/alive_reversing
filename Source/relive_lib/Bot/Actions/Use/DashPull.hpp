#pragma once

#include "Go.hpp"
#include "PullLever.hpp"

// Run to a lever of his screen and pull it, as one line: where he can not stay in front of it (a Slig has him there a moment later), and what the lever does is worth it
// or gets him off. Each cell he can pull it from is a way of its own. Whether he lives through it is asked with the whole line; to go there and to pull it, each asked
// by itself, comes first.
// May know: the lever and its stand cells (View). About 40 lines (DashPull.cpp).
namespace BotCore {

class DashPull final : public Action
{
public:
    explicit DashPull(const Lever& lever) : mPull(Who::Abe(), lever), mGo(Who::Abe(), {PlaceKind::eLeverStand, lever.mId}), mId(lever.mId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return mPull.Changes(); }
    Lines Do(const View& view) const override;
    Cell EndCell(const View& view, std::size_t variant) const override { return mGo.EndCell(view, variant * mGo.GaitsPerWay()); }
    bool IsOfHisScreen() const override { return true; } // (it begins where he stands)
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Run to lever#" + std::to_string(mId) + " and pull it"; }
    static void Find(const View& view, Offers& offers);

private:
    PullLever mPull;
    Go mGo;
    u32 mId;
};

} // namespace BotCore

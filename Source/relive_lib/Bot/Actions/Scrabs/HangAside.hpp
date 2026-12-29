#pragma once

#include "../Action.hpp"

// A Scrab or a Fleech comes for him to the end of its floor while he hangs from the ledge there: it does not reach him, goes over him and comes down on the floor
// below. Then he pulls himself up, and the floor is free. When it comes, and whether it goes over, the game says.
// May know: the hunters and the hoists of the map (View). About 60 lines (HangAside.cpp).
namespace BotCore {

class HangAside final : public Action
{
public:
    // hoist: the map's edge up on to the end of its floor, or up to the floor beside it that it comes to
    HangAside(const Hunter& hunter, s32 hoist, Cell top) : mHunter(hunter), mHoist(hoist), mTop(top) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return {Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines Do(const View& view) const override;
    Cell EndCell(const View&, std::size_t) const override { return mTop; }
    bool WaitsThere() const override { return true; }
    bool IsOfHisScreen() const override { return true; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Hang aside of hunter#" + std::to_string(mHunter.mId) + " from the ledge of cell " + std::to_string(mTop); }
    static void Find(const View& view, Offers& offers);

private:
    Hunter mHunter;
    s32 mHoist;
    Cell mTop;
};

} // namespace BotCore

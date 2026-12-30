#pragma once

#include "../Action.hpp"

// Bring one that follows him to the screen of the wheels it is wanted at, by lift or over the floors: there it hears "all o' ya" with the others (Gather).
// May know: the wheels and who can work them (WorldView), his way with a follower (Work::WayWithACrew).
namespace BotCore {

class BringUp final : public Action
{
public:
    // to: a cell by the wheels, on their screen
    BringUp(u32 mudId, Cell to, s32 screen) : mMud(mudId), mTo(to), mScreen(screen) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {Following(mMud)}; }
    Facts ExpectedResult() const override { return {BidesOn(mMud, mScreen)}; }
    Facts Leaves(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; }
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Bring Mudokon#" + std::to_string(mMud) + " to the wheels' screen"; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mMud;
    Cell mTo;
    s32 mScreen;
};

} // namespace BotCore

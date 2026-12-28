#pragma once

#include "../Action.hpp"

// Several switches are on, one after the other, and with the last of them comes the one they set between them (a syncer of levers, a door with several
// locks), or a timer that runs is to turn it on: nothing is pressed, he waits until it has come; for a door out of the path in front of it, not where he slapped the last lock. What turns each of
// them is another action's. With a hunter about he waits on another floor than its own.
// May know: the switches, the hunters and the floors near (View).
namespace BotCore {

class AllOn final : public Action
{
public:
    // exit: the way out of the path that hangs on it (-1: none)
    AllOn(const Works& works, s32 exit) : mWorks(works), mExit(exit) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override;
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    Cell EndCell(const View& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override { return 1; } // (the turning of each has its price)
    std::string Text() const override { return "All on for switch " + std::to_string(mWorks.mSwitch); }
    bool OnlyMakesRoom() const override { return mWorks.mByATimer > 0; } // (it comes without him)
    static void Find(const View& view, Offers& offers); // each set that is not all on yet

private:
    std::vector<Cell> WaitsAt(const View& view) const;
    Works mWorks;
    s32 mExit;
};

} // namespace BotCore

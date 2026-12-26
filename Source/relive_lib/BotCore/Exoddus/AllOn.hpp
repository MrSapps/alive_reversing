#pragma once

#include "../Action.hpp"

// Several switches are on, one after the other, and with the last of them comes the one they set between them (a syncer of levers, a door with several
// locks): nothing is pressed, he waits until it has come. What turns each of them is another action's.
// May know: the switches (View).
namespace BotCore {

class AllOn final : public Action
{
public:
    explicit AllOn(const Works& works) : mWorks(works) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override;
    Facts Changes() const override;
    Lines Do(const View&) const override { return {{Step::Until(SwitchIs(mWorks.mSwitch, 1))}}; }
    s32 Cost(const Bot::NavGraph&) const override { return 1; } // (the turning of each has its price)
    std::string Text() const override { return "All on for switch " + std::to_string(mWorks.mSwitch); }
    static void Find(const View& view, Offers& offers); // each set that is not all on yet

private:
    Works mWorks;
};

} // namespace BotCore

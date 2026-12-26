#pragma once

#include "../Action.hpp"

// He chants with the power a lock with a spirit gave him, and is unseen for a while: no creature minds him, and those after him lose him. For how long, and
// whether that is enough for what comes next, the game says.
// May know: the creatures of the path (View).
namespace BotCore {

class Vanish final : public Action
{
public:
    explicit Vanish(const Facts& changes) : mChanges(changes) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {CanVanish()}; }
    Facts Changes() const override { return mChanges; }
    Lines Do(const View&) const override { return {{Step::HoldUntil(Bot::Btn::eChant, Unseen()), Step::Until(ChantOver())}}; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Be unseen"; }
    static void Find(const View& view, Offers& offers); // while there is a lock that gives the power, or he has it

private:
    Facts mChanges; // what stopped him is another to him: every creature
};

} // namespace BotCore

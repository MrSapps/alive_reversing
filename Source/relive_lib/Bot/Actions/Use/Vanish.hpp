#pragma once

#include "../Action.hpp"
#include <algorithm>
#include <iterator>

// He chants with the power a lock with a spirit gave him, and is unseen for a while: no creature minds him, and those after him lose him. For how long, and
// whether that is enough for what comes next, the game says.
// May know: the creatures of the path (WorldView).
namespace BotCore {

class Vanish final : public Action
{
public:
    explicit Vanish(const Facts& changes) : mChanges(changes) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {CanVanish()}; }
    Facts ExpectedResult() const override { return mChanges; }
    // Who hunted him loses him where it stands: the chant moves none of them, so none is owed to be on another screen after it (Runner::OwedBy). It has done its work when he
    // is unseen
    Facts ComesLater() const override
    {
        Facts later;
        std::copy_if(mChanges.begin(), mChanges.end(), std::back_inserter(later), [](const Fact& fact) { return KindOf(fact) == FactKind::eChanged; });
        return later;
    }
    bool Lapses() const override { return true; }
    Lines InputToPerform(const WorldView&) const override { return {{Step::HoldUntil(Bot::Btn::eChant, Unseen()), Step::Until(ChantOver())}}; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Be unseen"; }
    static void Find(const WorldView& view, PossibleActions& offers); // while he can have the power
    // He is seen, and he has the power or a lock of the path gives it
    static bool CanHaveThePower(const WorldView& view);

private:
    Facts mChanges; // what stopped him is another to him: every creature
};

} // namespace BotCore

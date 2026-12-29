#pragma once

#include "../Action.hpp"

// He calls a Glukkon that waits for its switch: by its lever, or by a wheel turned until it is called (such a switch may be on only while the wheel turns, so
// not the switch but the Glukkon is what shows that it is done). Once it is dead its switch is off and the next pull calls it again.
// May know: the Glukkons and the levers (WorldView); the pull itself is PullLever's. About 40 lines (CallGlukkon.cpp).
namespace BotCore {

class CallGlukkon final : public Action
{
public:
    CallGlukkon(const Glukkon& glukkon, const Lever& lever) : mGlukkon(glukkon), mLever(lever) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Call Glukkon#" + std::to_string(mGlukkon.mId) + " by #" + std::to_string(mLever.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Glukkon mGlukkon;
    Lever mLever;
};

} // namespace BotCore

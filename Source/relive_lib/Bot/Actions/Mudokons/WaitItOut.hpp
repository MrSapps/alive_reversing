#pragma once

#include "../Action.hpp"

// He stands until no Mudokon is alerted: the one that listens to him gives up by itself (AliveLibAO/Mudokon.cpp, the waiting states: 150 idle frames,
// MudokonListens::kIdleFramesBeforeItGivesUp, or it is off the screen, or more than one is alerted). Nothing is pressed; the Ask watches the Mudokons
// and the game says when the fact is true. The dearest of the actions: every other way to a hello comes first.
// May know: nothing of the game (one fact). About 30 lines (WaitItOut.cpp).
namespace BotCore {

class WaitItOut final : public Action
{
public:
    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    // (a fact that is false: some Mudokon is alerted)
    Facts Preconditions() const override
    {
        return {Fact{NobodyListens().mKey, 0}};
    }
    Facts ExpectedResult() const override
    {
        return {NobodyListens()};
    }
    Facts Leaves(const WorldView& view) const override; // (who followed him has given up as well)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override
    {
        return "Wait until no Mudokon listens";
    }
    static void Find(const WorldView& view, PossibleActions& offers);
};

} // namespace BotCore

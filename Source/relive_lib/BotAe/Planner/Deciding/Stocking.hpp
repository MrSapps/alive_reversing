#pragma once

#include "Replanning.hpp"
#include "Leaving.hpp"

namespace BotAe {

// What a part of StockUpGrenadesOrRocksBeforeLeaving says: nothing (the next part looks), or the end of this goal, or of all of them
enum class StockingVerdict
{
    eSkipThisStep,   // what is left of this goal is not looked at (a `continue`)
    eStopStockingUp,   // no goal after this one is looked at (a `break`)
};

// One step of the actions that stock up (a boom machine, a sack of rocks) being looked at: what the parts find out about it, in turn.
struct Stocking final
{
    Replanning& mRe;
    Leaving* mLeaving;   // what is known of the way out
    std::size_t mI;   // the action being looked at

    const DomainStep* mSt{};   // what the action does (made by TakeTheStepOfTheStockUp)
    s32 mGives{};   // how many it gives (made by CountWhatTheStepGives)
    bool mMachine{};   // it is a boom machine (made by FindWhatKindOfSackItIs)
    bool mPlainRocks{};   // it is a plain sack of rocks (made by FindWhatKindOfSackItIs)
    bool mHopSack{};   // the step is a hop into a sack (made by NoteWhetherTheStepHopsIntoASack)
    std::vector<Goap::Fact> mWant{};   // what the stock-up is to make true (made by WorkOutWhatToStockUpFor)
    bool mThrowDown{};   // a rock in hand is thrown down first (made by WorkOutWhatToStockUpFor)
    std::vector<Goap::Action> mOnly{};   // the actions to plan with (made by LeaveOutTheActionsThatSpendARockWhenOneIsThrownDown)
    Goap::Plan mStock{};   // the plan to stock up (made by FindThePlanToStockUp)
};

} // namespace BotAe

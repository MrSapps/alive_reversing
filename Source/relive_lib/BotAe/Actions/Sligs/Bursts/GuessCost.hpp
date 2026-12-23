#pragma once

#include "../../../Planner/DomainHelpers.hpp"

namespace BotAe {

// Costs more every action a Slig adds from the one where it is armed on, for as long as the Slig is looked at (it does it as it goes: the struct of the Slig,
// which is made for each, goes out of the loop with it): what is offered for a Slig whose mates are only guessed at is a guess.
class GuessCost final
{
public:
    GuessCost() = default;
    GuessCost(const GuessCost&) = delete;
    GuessCost& operator=(const GuessCost&) = delete;
    void Arm(std::vector<Goap::Action>& actions, std::size_t from, bool on)
    {
        mActions = &actions;
        mFrom = from;
        mOn = on;
    }
    ~GuessCost()
    {
        for (std::size_t k = mFrom; mActions && mOn && k < mActions->size(); k++)
        {
            (*mActions)[k].mCost += 3100;
        }
    }

private:
    std::vector<Goap::Action>* mActions = nullptr;
    std::size_t mFrom = 0;
    bool mOn = false;
};

} // namespace BotAe

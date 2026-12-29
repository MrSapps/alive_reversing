#include "Script.hpp"
#include <algorithm>

namespace BotCore {

static bool In(const Facts& facts, const Fact& fact)
{
    return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

void Script::Set(const std::vector<Order::Wish>& wishes)
{
    mLines.clear();
    for (const Order::Wish& wish : wishes)
    {
        mLines.push_back({{wish.mGoal, wish.mHow, static_cast<s32>(mLines.size()), wish.mAfterPeople}, wish.mText});
    }
    for (auto line = mLines.rbegin(); line != mLines.rend() && KindOf(line->mGoal.mFact) != FactKind::eRescued; ++line)
    {
        line->mWayOut = true;
    }
}

// (what he has to throw may be thrown yet: then he fetches another, so that line is never done with)
bool Script::Wanted(const Line& line, const WorldView& view, const Facts& mudokons) const
{
    const Fact& fact = line.mGoal.mFact;
    if (KindOf(fact) == FactKind::eRescued)
    {
        return In(mudokons, fact);
    }
    return (line.mState == State::eOpen || KindOf(fact) == FactKind::eThrown) && !view.IsTrue(fact) && (line.mWayOut || !mudokons.empty());
}

std::vector<Goal> Script::Open(const WorldView& view, const Facts& mudokons) const
{
    std::vector<Goal> open;
    Facts named;
    for (const Line& line : mLines)
    {
        named.push_back(line.mGoal.mFact);
        if (Wanted(line, view, mudokons))
        {
            open.push_back(line.mGoal);
        }
    }
    for (const Fact& mudokon : mudokons)
    {
        if (!In(named, mudokon))
        {
            open.push_back({mudokon});
        }
    }
    return open;
}

void Script::CrossOff(const WorldView& view, const Goal* inHand, const std::function<bool(const Goal&)>& eligible)
{
    for (Line& line : mLines)
    {
        if (inHand && line.mGoal == *inHand)
        {
            return;
        }
        if (line.mState != State::eOpen)
        {
            continue;
        }
        if (view.IsTrue(line.mGoal.mFact))
        {
            line.mState = State::eByItself;
        }
        else if (eligible(line.mGoal))
        {
            return;
        }
    }
}

void Script::Reached(const Goal& goal)
{
    if (goal.mLine < 0 || mLines[static_cast<std::size_t>(goal.mLine)].mState != State::eOpen)
    {
        return;
    }
    const auto line = mLines.begin() + goal.mLine;
    const bool late = std::any_of(line, mLines.end(), [](const Line& l) { return l.mState != State::eOpen; });
    line->mState = late ? State::eLate : State::eInTurn;
}

Facts Script::StillToTake(const WorldView& view) const
{
    Facts alive;
    for (const Line& line : mLines)
    {
        const Fact dead = Dead(IdOf(line.mGoal.mFact));
        if (line.mState == State::eOpen && KindOf(line.mGoal.mFact) == FactKind::eHolds && !view.IsTrue(dead))
        {
            alive.push_back({dead.mKey, 0});
        }
    }
    return alive;
}

std::string Script::Report() const
{
    static const std::pair<State, const char*> others[] = {{State::eLate, "late"}, {State::eByItself, "true by itself"}, {State::eOpen, "NOT DONE"}};
    const auto inTurn = std::count_if(mLines.begin(), mLines.end(), [](const Line& line) { return line.mState == State::eInTurn; });
    std::string out = "script " + std::to_string(inTurn) + " of " + std::to_string(mLines.size()) + " lines in turn";
    for (const auto& other : others)
    {
        std::string names;
        for (const Line& line : mLines)
        {
            names += line.mState == other.first ? (names.empty() ? "" : ", ") + line.mText : std::string();
        }
        out += names.empty() ? "" : "; " + std::string(other.second) + ": " + names;
    }
    return out;
}

} // namespace BotCore

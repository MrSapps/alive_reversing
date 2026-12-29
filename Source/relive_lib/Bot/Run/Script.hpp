#pragma once

#include "../Planner/Order.hpp"
#include "../World/WorldView.hpp"
#include <functional>

// The lines of a path's order while it is played, and what became of each: done in its turn, done after a later one, true by itself, or not done. Each line is a
// line of its own, whether another says the same or not.
// May know: Order, WorldView (whether a fact is true).
namespace BotCore {

// What the Owner plans for: a line of the script, or a Mudokon that no line names
struct Goal final
{
    Fact mFact;
    How mHow = How::eAny;
    s32 mLine = -1; // its line (-1: none)
    bool mAfterPeople = false; // (Order::Wish)
    bool operator==(const Goal& other) const { return mFact == other.mFact && mLine == other.mLine; }
    bool operator<(const Goal& other) const { return mLine != other.mLine ? mLine < other.mLine : mFact.mKey < other.mFact.mKey; }
};

class Script final
{
public:
    void Set(const std::vector<Order::Wish>& wishes);
    // The goals to choose from, the first first: the open lines, then the Mudokons no line names. When nobody is left to rescue, only the lines after the last
    // rescue: they are for the way out
    std::vector<Goal> Open(const WorldView& view, const Facts& mudokons) const;
    // The lines whose turn has come and that are true already are crossed off. Those before them are done, or put off (not eligible now): a switch may well have
    // the value now that is only wanted later, after something else. The line in hand ends the look: what comes after it has no turn yet
    void CrossOff(const WorldView& view, const Goal* inHand, const std::function<bool(const Goal&)>& eligible);
    void Reached(const Goal& goal);
    // The Sligs a line still takes over: alive until then
    Facts StillToTake(const WorldView& view) const;
    // How many lines were done in their turn, and every other one by name
    std::string Report() const;

private:
    enum class State : u8
    {
        eOpen,
        eInTurn,
        eLate,     // a later line was done before it
        eByItself, // it was true when its turn came
    };
    struct Line final
    {
        Goal mGoal;
        std::string mText;
        State mState = State::eOpen;
        bool mWayOut = false; // after the last rescue
    };
    bool Wanted(const Line& line, const WorldView& view, const Facts& mudokons) const;
    std::vector<Line> mLines;
};

} // namespace BotCore

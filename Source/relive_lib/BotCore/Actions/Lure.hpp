#pragma once

#include "../Action.hpp"

// Draw a hunter (a Scrab, a Slog) to where it is no trouble: he goes to its screen until it is after him, runs back to a floor it does not follow him on to, and
// waits there until it has lost him or is dead. What it does then is another state of it, so a never that names it is over (Changed): a line that ran into it is
// tried again from there. Which floor is safe, and when to go, the game says.
// May know: the hunter and the floors (View). About 70 lines (Lure.cpp).
namespace BotCore {

class Lure final : public Action
{
public:
    explicit Lure(const Hunter& hunter) : mHunter(hunter) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return {Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines Do(const View& view) const override;
    Cell EndCell(const View& view, std::size_t variant) const override;
    bool WaitsThere() const override { return true; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Lure hunter#" + std::to_string(mHunter.mId); }
    static void Find(const View& view, Offers& offers); // each hunter there is

private:
    struct Way final
    {
        std::vector<Cell> mIn;
        Cell mRest;
        Bot::Gait mGait;
    };
    std::vector<Way> Ways(const View& view) const;
    std::vector<Cell> WayIn(const View& view, Bot::Gait gait) const;
    Line GoIn(const View& view, const std::vector<Cell>& way, Bot::Gait gait) const;
    std::vector<Cell> Rests(const View& view, Cell in) const;
    Hunter mHunter;
};

} // namespace BotCore

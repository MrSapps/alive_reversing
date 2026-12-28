#pragma once

#include "Runner.hpp"

// Is there a way on from a world the look-ahead has come to (a switch was turned, which is for good)? A Runner of its own looks for the first step to what is wanted
// next, in that world, as he will do it when he is there: other ways, other gaits, stops, later starts. One line that passes is enough and nothing is played; when
// the Runner gives up on every goal there is none.
// May know: what the Runner knows. About 100 lines (WayOn.cpp).
namespace BotCore {

class WayOn final
{
public:
    // (playedOn: the line that passes is kept, to be played on with the line before it; he can not stay where that one ends. over: the cell he did it in,
    // which he is over when that moment has him in the air: a ring he has jumped up to. done: what he did there: to do it over again, a lever that turns back, is no
    // way on)
    WayOn(AskPort& port, const std::vector<Runner::Wanted>& wanted, const Runner& learned, const std::vector<std::string>& done, bool playedOn = false, Cell over = -1);
    ~WayOn();
    // The next question, from the answer to the last one (null: the first). Null: there is nothing more to ask
    std::shared_ptr<Bot::Ask> Next(const Bot::Answer* answer);
    static bool AHunterIsWithHim(const View& now);
    // He or the body he drives came to harm in a try: he is in danger there, not only without a plan
    bool Harmed() const { return mHarmed; }
    // The frame, from the world it looks from, that no try of any way came past (-1: nothing was asked)
    s32 LastEnd() const { return mLastEnd; }
    const JumpedThings& Jumped() const { return mJumped; } // under the jumps of the ways on that failed
    const std::vector<Bot::LineStep>& LastLine() const { return mLine; }

private:
    class Port; // the asks of its Runner, kept for the look-ahead that is under way
    bool Begin(const View& now);
    std::unique_ptr<Port> mPort;
    std::vector<Runner::Wanted> mWanted;
    std::size_t mAt = 0;
    Cell mOver;
    std::vector<Never> mDone;
    const Runner& mLearned;
    Offers mOffers;
    std::unique_ptr<Runner> mRunner;
    bool mHarmed = false;
    s32 mLastEnd = -1;
    JumpedThings mJumped;
    std::vector<Bot::LineStep> mLine; // of the last question
    std::string mSaid; // what was looked at last, for the log
    std::string mLooked; // and all of it, with what came of it
};

} // namespace BotCore

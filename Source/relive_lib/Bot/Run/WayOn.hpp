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
    static constexpr s32 kLastLinkThatGoesOn = 3; // search: a line, the way on, what comes after that, and after that (Oracle::kChainDeep: no question comes after the third)
    // (playedOn: the line that passes is kept, to be played on with the line before it; he can not stay where that one ends. over: the cell he did it in,
    // which he is over when that moment has him in the air: a ring he has jumped up to. done: what he did there: to do it over again, a lever that turns back, is no
    // way on. link: which question of the chain its own are, the line he is asked for being 0: a step he can not stay at the end of is looked on from as far as the last)
    WayOn(AskPort& port, const std::vector<Runner::Wanted>& wanted, const Runner& learned, const std::vector<std::string>& done, bool playedOn = false, Cell over = -1, s32 link = kLastLinkThatGoesOn);
    ~WayOn();
    // The next question, from the answer to the last one (null: the first). Null: there is nothing more to ask
    std::shared_ptr<Bot::Ask> Next(const Bot::Answer* answer);
    static bool AHunterIsWithHim(const WorldView& now);
    void SetKeen(bool keen) { mKeen = keen; } // he has just come down: a run is begun as he lands (Bot::Prim::mKeen)
    void SetOnlyPastExits(bool only) { mOnlyPastExits = only; } // of the steps he can not stay at the end of only those to a door or a well are gone on from
    // Only that action is looked for, at the first widths: whether what is done for it is of use
    void SetOnly(const std::string& action) { mOnly = action; }
    // He or the body he drives came to harm in a try: he is in danger there, not only without a plan
    bool Harmed() const { return mHarmed; }
    // A Slig ended him on one of the ways on: where it stands and looks is another matter a moment later, whoever ended him on the last of them
    bool ByASlig() const { return mByASlig; }
    // The frame, from the world it looks from, that no try of any way came past (-1: nothing was asked)
    s32 LastEnd() const { return mLastEnd; }
    // How the ways on ended: the last answer of the ones he was to stay after, where others were asked after them
    const Bot::Answer& Ended(const Bot::Answer& last) const { return mEnded ? *mEnded : last; }
    const JumpedThings& Jumped() const { return mJumped; } // under the jumps of the ways on that failed
    const std::vector<Bot::LineStep>& LastLine() const { return mLine; }
    // The first step of the way on that was asked last, and by which way and gait: the one that passed, when it did (none where that look went on past a step he can not stay at)
    std::string ItsAction() const { return mGoesOn > 0 ? std::string() : mLast.mAction; }
    std::size_t ItsWay() const { return mLast.mWay; }

private:
    class Port; // the asks of its Runner, kept for the look-ahead that is under way
    bool Begin(const WorldView& now);
    std::shared_ptr<Bot::Ask> NextWithoutTheStay(const Bot::Answer* answer);
    bool GoesToAnExit() const;
    void NoteWhoEndedHim(const Bot::Answer& answer);
    bool AnsweredAsItEndedThere(const WorldView& now);
    // A question that was put, and the action it is of
    struct Asked final
    {
        std::shared_ptr<Bot::Ask> mAsk;
        std::string mAction;
        std::size_t mWay = 0;
    };
    std::unique_ptr<Port> mPort;
    std::vector<Runner::Wanted> mWanted;
    std::size_t mAt = 0;
    Cell mOver;
    std::vector<Never> mDone;
    const Runner& mLearned;
    std::vector<std::unique_ptr<PossibleActions>> mOffers;
    std::vector<std::unique_ptr<Runner>> mRunners; // one for each goal looked at
    Runner* mRunner = nullptr;                     // the last of them, while it asks
    bool mPlayedOn, mOnlyPastExits = false;
    bool mKeen = false;
    std::string mOnly;
    s32 mLink;
    Asked mLast;
    std::vector<Asked> mCantStay;    // got him where he was to go, and he could not stay there
    std::size_t mGoesOn = 0;         // so many of them were asked again, with what comes after
    std::unique_ptr<WayOn> mBeyond;  // the look from the end of the one under way
    std::unique_ptr<Bot::Answer> mEnded;
    std::map<std::string, Bot::Answer> mEndsOfHim; // the ways on at whose end he died at every start: what the game answered
    bool mHarmed = false, mByASlig = false;
    s32 mLastEnd = -1;
    JumpedThings mJumped;
    std::vector<Bot::LineStep> mLine; // of the last question
    std::string mSaid; // what was looked at last, for the log
    std::string mLooked; // and all of it, with what came of it
};

} // namespace BotCore

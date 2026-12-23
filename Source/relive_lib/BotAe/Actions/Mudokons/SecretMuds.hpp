#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them: in a secret gone into by a bird portal past a Scrab (Bot::mSecretPortal), what is done with its
// Mudokons and its Fleeches that the plan has no steps for (Bot::SecretMudsStep). The Mudanchee hub's Secret 13: "Before
// you pull the lever, get 'All ya' to 'Follow me' to make the Mudokons fall into the gap ... have them follow you over the
// edge on the left. Once they're on the ground, tell them to 'Wait'".
class SecretMudsTask final : public Task
{
public:
    // the fetch's wait: true while he is to stay (a Mudokon still up on its floor, or the frames of its landing)
    static bool FetchWaits(bool up, s32 waited, s32& landed);
    enum class Mode
    {
        // From a floor over them on their screen: all o' ya, follow me, and they walk off their floor after him
        eCallDown,
        // On their floor: all o' ya, follow me, to the cell mStand past where they come onto the portal's floor, and
        // all o' ya, wait, once they are there (mWaitX, mWaitY)
        eLeadToWait,
        // The Fleeches about the way out: to mStand, away from it, and waited at (they crawl to under where he is)
        eDrawOff,
        // Followers, on his screen, with a leg ahead that they must not follow: all o' ya is not said, nor follow me: "wait", where
        // they stand and hear it
        eWaitWhereTheyStand,
        // Mudokons waiting on a floor over his, the way to the portal clear: called, and on to mStand along his floor (where they come down
        // after him)
        eFetch,
    };
    // What is said to Mudokons by the state they are in: followers get no hello and no follow me; a leg ahead they must
    // not follow (a drill at work on their way) is a "wait" to those that follow, where they stand and hear it (on his screen:
    // Mudokon::Brain_4 hears him only there); the ones waiting are called with hello and follow me, when they are wanted.
    enum class Words
    {
        eNothing,
        eWait,
        eHelloThenFollowMe,
    };
    static Words WordsFor(bool followers, bool onHisScreen, bool legTheyMustNotFollow, bool wanted);
    SecretMudsTask(Mode mode, std::vector<u32> muds, s32 stand, s32 waitX, s32 waitY)
        : mMode(mode)
        , mMuds(std::move(muds))
        , mStand(stand)
        , mWaitX(waitX)
        , mWaitY(waitY)
    {
    }
    ~SecretMudsTask() override;
    std::string Name() const override
    {
        return mMode == Mode::eCallDown ? "Secret: call its Mudokons down" : mMode == Mode::eLeadToWait ? "Secret: lead its Mudokons to wait" : mMode == Mode::eWaitWhereTheyStand ? "Secret: tell its Mudokons to wait where they stand" : mMode == Mode::eFetch ? "Secret: fetch its Mudokons down" : "Secret: draw the Fleeches off the way out";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // All o' ya then word, facing them: true once said (step is what to do until then)
    bool Say(Bot& bot, u32 word, bool faceLeft, TaskStep& step);
    Mode mMode;
    std::vector<u32> mMuds;
    s32 mStand = -1;
    s32 mWaitX = 0;
    s32 mWaitY = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mPhase = 0;
    s32 mSay = 0;
    s32 mLanded = 0;
    s32 mSaidAt = -1000;
    s32 mFrames = 0;
};

} // namespace BotAe

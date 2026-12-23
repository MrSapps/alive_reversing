#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// The frames the way leaves to spare, whether the Scrab saw him lately, and whether that is enough against the best
// the way could do.
std::optional<TaskStep> ScrabWaryTask::WorkOutHowMuchTimeTheWayLeavesToSpare(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;
    s32& planCur = waiting.mPlanCur;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    waiting.mSpare = stint.mSpare;
    const s32& spare = waiting.mSpare;
    // (and it is still after him for 210 frames from when it last saw him)
    waiting.mAfter = bot.SeenByScrabAt() != 0 && abe.mFrame - bot.SeenByScrabAt() < 230;
    waiting.mBeatKnown = false;
    bool& beatKnown = waiting.mBeatKnown;
    waiting.mAtBest = Spare(bot, PlanFor(bot, planCur, mGoal, entity, hot, true), hot, true, nullptr, &beatKnown);
    const s32& atBest = waiting.mAtBest;
    waiting.mEnough = spare >= kWaryMargin || (beatKnown && spare >= kWaryLeast && spare >= atBest - kWaryNearBest);
    return std::nullopt;
}

// Facing the way he will go, so that no turn is in the way when the moment comes.
std::optional<TaskStep> ScrabWaryTask::FaceTheWayOfTheFirstDropOrHop(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    // Facing the way he will go, so that no turn is in the way when the moment comes
    if (stint.mFirst >= 0 && abe.Settled() && abe.mMove == Move::eIdle && !mTeaseFace)
    {
        const NavEdge& first = nav.Edges()[stint.mPath[stint.mFirst]];
        if ((first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHop) && abe.mFacingLeft != first.mLeft)
        {
            return TaskStep::Do(Prim::Face(first.mLeft));
        }
    }
    return std::nullopt;
}

// A Fleech at him where he waits: no waiting for the best moment, the first that will do it is.
std::optional<TaskStep> ScrabWaryTask::WorkOutWhetherAFleechIsAtHim(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& cur = waiting.mCur;

    // A Fleech at him where he waits: there is no waiting for the best moment, the first that will do it is
    // (the Mudanchee trial, where two are let loose on the ledge he drops from)
    waiting.mBitten = false;
    bool& bitten = waiting.mBitten;
    for (const RockAt& f : world.mFleechesAwake)
    {
        bitten = bitten || (f.mHalf == nav.Nodes()[cur].mHalf && std::abs(f.mY - nav.Nodes()[cur].mY) <= 30 && std::abs(f.mX - nav.Nodes()[cur].mX) * (f.mHalf ? 2 : 1) <= 200);
    }
    return std::nullopt;
}

// AO: with no moment for a long while, one anyway, at the best of those seen; not while the Scrab is after him for
// good, or a Fleech is at him.
std::optional<TaskStep> ScrabWaryTask::WorkOutWhetherToGoAnywayWithNoMoment(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const s32& spare = waiting.mSpare;
    const bool& after = waiting.mAfter;
    bool& guideArmed = waiting.mGuideArmed;
    bool& bitten = waiting.mBitten;

    // (AO: with no moment at all for a long while, one anyway: what the Scrabs do among themselves, a fight that
    // stops one, is not looked at, and a try that fails is tried again at another moment. The Scrabanian Temple's
    // door 8, past the three on the floor at 797 to the bells: one moment in five, measured, gets him by them.)
    // (and at the best of the moments seen while waiting, not the first after the wait: the Scrabanian Temple's path 9,
    // its Scrab's beat seen end to end, -19 at best, gone for at -1000 and killed, and the Scrab after him from then on)
    mBestSpare = std::max(mBestSpare, spare);
    // (the first tries only: the best moment of the Scrabs' nest at 4586,800 killed him every time, and other
    // moments, tried as they came, got him through)
    const bool nearBest = spare >= mBestSpare - 5 || mWaits >= 2 * GoAnywayAfter(bot) || bot.TaskActionFails() > 2;
    // (AO: nor still after him for a long while: one that sees him where he waits and can't get at him is after him for
    // good. The Scrabanian Temple's path 2, at 1539,798 with the Scrab of 1464 facing him: 9000 frames a wait, over and
    // over, for 600,000 frames.)
    const bool afterForGood = after && mWaits >= 3 * GoAnywayAfter(bot);
    waiting.mGoAnyway = !bot.IsAe() && mWaits >= GoAnywayAfter(bot) && (!after || afterForGood) && !bitten && nearBest && (!guideArmed || mWaits >= 3 * GoAnywayAfter(bot)) && BeatAllowsGoAnyway(mBeatDecides, mWaits, GoAnywayAfter(bot)) && !mChaseDecides;
    return std::nullopt;
}

// Going anyway: the first time the action is given up on for now, to try what else there is first; after that it says
// once that it goes anyway, with the frames to spare and the best seen.
std::optional<TaskStep> ScrabWaryTask::WhenItGoesAnywayWithNoMoment(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const s32& spare = waiting.mSpare;
    const bool& goAnyway = waiting.mGoAnyway;

    // (AO: between two refuges with the Scrab walking its beat the go moment comes round every beat: no going anyway, and no giving the round up, for want of frames to spare)
    // (but only once what else there is has been tried: the first time, the action is given up on for now. The
    // Scrabanian Temple's path 2: back over the Scrab's floor from under it, the Scrab stood at the enemy stopper
    // in the way of the jump, gone for anyway six times and killed each time, when rocks from the sack opened the
    // way along the crawlway under it.)
    if (goAnyway && bot.TaskActionFails() == 0)
    {
        return TaskStep::Failed(std::string(kNoMoment) + " (" + std::to_string(spare) + " to spare)", FailWhy::eOther, FailFlag::kNoMoment);
    }
    if (goAnyway && !mSaidAnyway)
    {
        mSaidAnyway = true;
        bot.Log("no moment the Scrab leaves for a while: going for it anyway (" + std::to_string(spare) + " to spare, " + std::to_string(mBestSpare) + " the best seen)");
    }
    return std::nullopt;
}

// AO: whether the Scrab is walking away at the end of its floor, so that the go can come now (a short floor, a long
// floor, or the race along several screens).
std::optional<TaskStep> ScrabWaryTask::WorkOutWhetherTheScrabWalksAwayAtTheMomentOfTheGo(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    bool& bitten = waiting.mBitten;

    if (!bot.IsAe() && !entity && !bitten && stint.mFirst == 0 && mTease <= 0 && stint.mTarget >= 0)
    {
        const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
        if (const std::optional<TaskStep> outcome = WorkOutWhetherTheScrabWalksAwayFromTheLandingNow(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = DrawAScrabOnToHisScreenByALure(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = FollowTheScrabAlongAFloorOfSeveralScreensByARace(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = NoteWhenTheRaceDecides(waiting))
        {
            return *outcome;
        }
        // (with a Scrab on the line he comes down on, only its walk away decides: neither the sum of the frames to spare nor going
        // anyway, for a good while. Measured, the Scrabanian Temple's path 8: the go is the Scrab walking away near its floor's end.)
        const NavNode& land = nav.Nodes()[dropEdge.mTo];
        if (const std::optional<TaskStep> outcome = TrustOnlyTheScrabsWalkAwayWhenOneIsOnHisLine(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = DecideWhetherOnlyTheMomentCounts(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = NoteWhetherTheMudokonToldToFollowIsFollowing(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TellItAgainWhenTheGoDidNotComeInTime(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TellItAgainOnlyWhenItIsNoLongerFollowing(waiting))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SayFollowMeToTheMudokonJustBeforeTheGo(waiting))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// Says that the Scrab behind him is walking away to the end of its floor.
std::optional<TaskStep> ScrabWaryTask::NoteTheMoment(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    bool& moment = waiting.mMoment;
    std::string& momentNote = waiting.mMomentNote;

    if (moment)
    {
        bot.Log("the Scrab behind him is walking away to the end of its floor: the moment" + momentNote);
    }
    return std::nullopt;
}

} // namespace BotAe

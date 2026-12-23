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

// Whether the first edge is a drop, and on a short floor (or a long one with a poor best) whether the Scrab is
// walking away at the end of its floor now.
std::optional<TaskStep> ScrabWaryTask::WorkOutWhetherTheScrabWalksAwayFromTheLandingNow(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const s32& atBest = waiting.mAtBest;
    bool& moment = waiting.mMoment;
    std::string& momentNote = waiting.mMomentNote;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];

    waiting.mDrops = (dropEdge.mKind == EdgeKind::eFall || dropEdge.mKind == EdgeKind::eHop || dropEdge.mKind == EdgeKind::eHoistDown) && hot[dropEdge.mTo];
    const bool& drops = waiting.mDrops;
    // (a short beat: the floor no longer than the Scrab walks while he is on it (ShortBeat): the word is said where the Scrab turns at the near
    // end and the go comes some 60 frames on. Any other floor, the word is said as the Scrab walks away within 150 of the go: the Scrabanian
    // Temple's path 6, the floor of 1264..1639 with the Scrab at 1485)
    const NavNode& landNode = nav.Nodes()[dropEdge.mTo];
    waiting.mGoalOnFloor = GoalOnFloor(nav, stint.mPath, landNode, stint.mTarget);
    const s32& goalOnFloor = waiting.mGoalOnFloor;
    waiting.mTight = ShortBeat(std::abs(FloorEnd(nav, landNode, hot, goalOnFloor < landNode.mX ? -1 : 1) - landNode.mX), stint.mFrames);
    const bool& tight = waiting.mTight;
    // (and where the spare-frames model finds no wide moment even at its best: with 300 frames to spare at best, as on the Scrabanian Temple's long
    // floor to the bells, it is trusted and the Scrab's walk is not waited on)
    // (a floor longer than the Scrab walks while he is on it: he is on it for under 100 frames, or the model finds a moment that leaves less than twice his frames:
    // the word and the go as they were measured on the Scrabanian Temple's path 6, the Scrab at 1485 walking away. Longer on it with only a poor best, or a near
    // miss (-75): the wait for the spare of the Scrabanian Temple's path 8: t6x)
    waiting.mT6x = LongFloorGo(tight, stint.mFrames, atBest);
    const bool& t6x = waiting.mT6x;
    const bool walkRules = tight || t6x;
    moment = walkRules && drops && GoMoment(bot, dropEdge, hot, goalOnFloor, &momentNote);
    // (a floor longer than a screen, the Scrab seen on his screen now: the race along it, ChaseSpare, decides. No going anyway: that is what killed him)
    waiting.mChase = false;
    mWordNow = false;
    return std::nullopt;
}

// With a Scrab on the line he comes down on, only its walk away decides: neither the sum of the frames to spare nor
// going anyway, for a good while.
std::optional<TaskStep> ScrabWaryTask::TrustOnlyTheScrabsWalkAwayWhenOneIsOnHisLine(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    bool& momentOnly = waiting.mMomentOnly;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
    const bool& drops = waiting.mDrops;
    const bool& tight = waiting.mTight;
    const NavNode& land = nav.Nodes()[dropEdge.mTo];

    for (const ScrabAt& scrab : world.mScrabs)
    {
        const s32 at = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        momentOnly = momentOnly || (tight && drops && !scrab.mPossessed && !scrab.mFighting && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && at >= 0 && nav.Nodes()[static_cast<std::size_t>(at)].mLine == land.mLine);
    }
    return std::nullopt;
}

// Whether only the moment counts: while the race decides, or the wait for it has not run out.
std::optional<TaskStep> ScrabWaryTask::DecideWhetherOnlyTheMomentCounts(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    bool& momentOnly = waiting.mMomentOnly;

    momentOnly = momentOnly || mChaseDecides;
    mBeatDecides = momentOnly;
    momentOnly = momentOnly && (mChaseDecides || mWaits < GoAnywayAfter(bot));
    return std::nullopt;
}

} // namespace BotAe

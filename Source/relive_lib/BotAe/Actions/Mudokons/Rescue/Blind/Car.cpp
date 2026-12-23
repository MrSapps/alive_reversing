#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// Which side of the car it stands on, and so the way back along its floor.
std::optional<bool> RescueTask::WorkOutWhichWayItIsLedBackPastTheCar(LeadingBlind& leadingBlind)
{
    const s32& mudX = leadingBlind.mMudX;
    const s32& carX = leadingBlind.mCarX;

    if (mBehindDir == 0)
    {
        mBehindDir = mudX > carX ? 1 : -1;
    }
    mBlindDir = -mBehindDir;
    mBlindTrap = -1;
    mBlindRide = -1;
    return std::nullopt;
}

// Up to a ledge over its floor on its screen first, where there is one: led from there he is never in the Sligs'
// sight; and down from a hang.
std::optional<bool> RescueTask::GoUpToALedgeOverItsFloorFirst(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    const Entity& mud = leadingBlind.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& mudX = leadingBlind.mMudX;

    // (begun only with quiet enough for all of it: hello, its answer, follow me, and its walk back past the
    // car. Off the Slig's floor till then. The Mines' path 5: a Slig comes onto the screen at 2587.)
    // (up to a ledge over its floor on its screen first, where there is one: led from there he is never in
    // the Sligs' sight)
    {
        const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
        const s32 mudCam = nav.CameraOf(mudX, mudY - 5);
        const NavGraph* graph = &nav;
        const auto ledge = [graph, mudY, mudCam](s32 n)
        {
            const NavNode& node = graph->Nodes()[n];
            return node.mY < mudY - 45 && node.mY > mudY - 200 && graph->CameraOf(node.mX, node.mY - 5) == mudCam;
        };
        const s32 abeNode = bot.AbeNode();
        std::vector<s32> up;
        if (mBlindTries == 0 && !mLedgeGone && abeNode >= 0 && std::abs(bot.Abe().mY - mudY) <= 45 && nav.FindPath(abeNode, ledge, bot.EdgeCostFn(), up) && up.size() <= 12)
        {
            if (!mLedgeGo)
            {
                mLedgeGo = std::make_unique<GoToTask>("up over the Mudokon", ledge);
            }
            const TaskStep upStep = mLedgeGo->Next(bot, lastFailed);
            if (upStep.mKind == TaskStep::Kind::ePrim)
            {
                step = upStep;
                return false;
            }
            mLedgeGo.reset();
            mLedgeGone = true;
        }
        if (bot.Abe().mMove == Move::eHang)
        {
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return false;
        }
    }
    return std::nullopt;
}

// AE, saving them: with a motion detector's beam between it and the car, told from the cell of its screen furthest
// from it on the car's side that is out of the beam.
std::optional<bool> RescueTask::TellItFromOutOfTheMotionDetectorsBeam(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& cell = leadingBlind.mCell;
    const s32& mudNode = leadingBlind.mMudNode;
    const s32& mudX = leadingBlind.mMudX;
    const s32& carX = leadingBlind.mCarX;

    // (AE, saving them: with a motion detector's beam between it and the car, told from the cell of its screen
    // furthest from it on the car's side that is out of the beam, see BeamTalkSpot. Said from a cell or two by
    // it, in the beam, the hello is a motion the beam sees (MotionDetector::IsInLaser: only standing still is
    // safe), and the alarm woke the Slig asleep at 3137 beside him. The Mines' path 5, #10005 and #10006 at
    // 2937/2962 past the beam of 2825..2927, talked to from 2887: run from to the ledge of 2312,620 and back
    // 943 times in a full run. It walks through the beam all the same, and the alarm wakes that Slig: "Get them
    // past the Motion Detector, then past the mine car ... take the car and squish the last Slig", Abe on ahead
    // of it off the screen by then.)
    if (mBlindTries == 0 && bot.IsAe() && bot.SavesMudokons() && std::abs(bot.Abe().mY - (mud.mLive ? mud.mLiveY : mud.mY2)) <= 45)
    {
        const s32 spot = Domain::BeamTalkSpot(nav, world, mudNode, mudX, carX, mBlindDir);
        if (spot >= 0)
        {
            const s32 behind = 3 + mGroup;
            mBlindStop = nav.NodeAt(carX - mBehindDir * behind * cell, mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 12);
            if (mBlindStop >= 0)
            {
                ++mBlindTries;
                mBlindTalk = spot;
                mBlindTalkAll = mGroup > 0;
                bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " back past the mine car at " + std::to_string(carX) + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) +
                        ", told from " + std::to_string(nav.Nodes()[spot].mX) + " out of the motion detector's beam");
                mGo = GoToNode(spot);
                mBlindPhase = eBlindToWhereItIsToldFrom;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
        }
    }
    return std::nullopt;
}

// Begun only with quiet enough for all of it: hello, its answer, follow me, and its walk back past the car; off the
// Slig's floor till then.
std::optional<bool> RescueTask::WaitForQuietBeforeSpeakingNearTheSligs(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    TaskStep& step = leadingBlind.mStep;
    const s32& mudX = leadingBlind.mMudX;

    if (mBlindTries == 0)
    {
        const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
        // (up on a ledge HoldForSlig leaves him be: he waits there)
        // (AE, saving them: quiet only for a line and its answer, some 30 frames (RecruitTask waits for each line),
        // looked at every other frame. A Slig shoots a Mudokon that speaks on Abe's screen when it faces it, from anywhere on
        // its floor, and turns to speech on its screen (Slig::Brain_Walking), but one that walks it doesn't see. The
        // Mines' path 5: Slig 8000 walks 2587..2737 at near 3 a frame, never 330 quiet, and the 6,000 frames waited
        // out on the ledge of 2312,620 ran out at any time; #9000's answer to the follow me had it shoot it from 2587.)
        const bool aeTalk = bot.IsAe() && bot.SavesMudokons();
        if (std::abs(bot.Abe().mY - mudY) > 45 && (aeTalk ? bot.QuietForWord(mudY, mud.mHalf) < 95 : bot.QuietFrames(mudX, mudY, mud.mHalf) < 330) && (!aeTalk || mCarHeld < 4000) && (mCarHeld += aeTalk ? 2 : 6) < 6000)
        {
            step = TaskStep::Do(Prim::Wait(aeTalk ? 2 : 6));
            return false;
        }
        if (aeTalk && std::abs(bot.Abe().mY - mudY) > 45 && bot.QuietForWord(mudY, mud.mHalf) < 95)
        {
            step = TaskStep::Failed("no quiet for a word to the blind Mudokon: the Sligs never away for " + std::to_string(mCarHeld) + " frames", FailWhy::eOther, FailFlag::kNoWindow);
            return false;
        }
        if (HoldForSlig(bot, mud, 330, mGo, mCarHeld, step))
        {
            return false;
        }
    }
    return std::nullopt;
}

// The stop is two cells behind the car (AE, saving them: three, as it stops some 12 short); the hello and the follow
// me, from the ledge over it if Abe is up there.
std::optional<bool> RescueTask::StartLeadingItBackToTwoCellsPastTheCar(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudX = leadingBlind.mMudX;
    const s32& carX = leadingBlind.mCarX;

    // (AE, saving them: a cell further, as it stops some 12 short of where wait is said for, and two cells behind the car is
    // what it must be. The Mines' path 5: for 2187 it stopped at 2212, a cell behind the car of 2237.)
    const s32 behind = (bot.IsAe() && bot.SavesMudokons() ? 3 : 2) + mGroup;
    mBlindStop = nav.NodeAt(carX - mBehindDir * behind * cell, mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 12);
    if (mBlindStop < 0 || ++mBlindTries > 8)
    {
        step = TaskStep::Failed("nowhere behind the mine car for the blind Mudokon");
        return false;
    }
    // (from the ledge over it, where he is out of the Sligs' sight: it hears him anywhere on its screen.
    // Hello, follow me and wait all from up there, as it walks back past the car below him.)
    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
    const bool fromLedge = std::abs(bot.Abe().mY - mudY) > 45 && nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == nav.CameraOf(mudX, mudY - 5);
    bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " back past the mine car at " + std::to_string(carX) + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) + (fromLedge ? ", from the ledge" : ""));
    mRecruit = std::make_unique<RecruitTask>(mMud);
    mRecruit->SetSide(mBlindDir);
    mRecruit->SetRemote(fromLedge);
    mRecruit->SetAll(mGroup > 0);
    mBlindPhase = eBlindBeingTold;
    mBlindAhead = fromLedge;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

// Behind a mine car: back along its floor to two cells past the car (AE, saving them: three, and from where it hears
// him out of a motion detector's beam, or from a ledge).
std::optional<bool> RescueTask::LeadItBackPastTheMineCar(LeadingBlind& leadingBlind)
{
    const Entity*& car = leadingBlind.mCar;

    if (car && car->mKind == EntityKind::eMineCar)
    {
        leadingBlind.mCarX = car->mLive ? car->mLiveX : car->CentreX();
        if (const std::optional<bool> outcome = WorkOutWhichWayItIsLedBackPastTheCar(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = GoUpToALedgeOverItsFloorFirst(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = TellItFromOutOfTheMotionDetectorsBeam(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = WaitForQuietBeforeSpeakingNearTheSligs(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = StartLeadingItBackToTwoCellsPastTheCar(leadingBlind))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

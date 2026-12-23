#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// It is on no floor (between two screens, or farted off its floor on its way down): a wait of five frames, up to
// forty times.
std::optional<TaskStep> RecruitTask::WaitWhenTheMudokonIsOnNoFloor(Talking& talking)
{
    Bot& bot = talking.mBot;
    const s32& mudNode = talking.mMudNode;

    if (mudNode < 0)
    {
        // (AO: in the gap between two screens, following him from one to the next: it comes onto a floor in a moment.
        // The Rupture Farms return's first Mudokon.)
        // (AE, saving them all: and one farted off its floor, on its way down: the Mudomo vault's path 15, the angry worker
        // off the ledge of 1437,460, given up in the air)
        if ((!bot.IsAe() || bot.SavesMudokons()) && ++mOffFloor < 40)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        return TaskStep::Failed("the Mudokon isn't on a floor");
    }
    return std::nullopt;
}

// Saving them, in the Barracks or in AO: where no cell of its own floor in reach of it can be got to, the next floor
// level with it across a shut trap door's edge is the floor he talks from.
std::optional<TaskStep> RecruitTask::LookForTheFloorLevelWithItAcrossATrapDoor(Talking& talking)
{
    Bot& bot = talking.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cell = talking.mCell;
    const s32& mudNode = talking.mMudNode;
    const s32& abeNode = talking.mAbeNode;

    // (AE, saving them, the Barracks: where no cell of its own floor in reach of it can be got to, the next floor level
    // with it across a shut trap door's edge as well. Block 2's #5017 at 4437,980, whose floor's only other cell 4462
    // is past the ledge's end; the trap doors of 120 by it shut by Lever#5016, Abe came back to 4412 and was not let
    // talk from there: "can't be had" for good.)
    talking.mAltLine = -1;
    s32& altLine = talking.mAltLine;
    // (AO, saving them, the same: RuptureFarms' path 15, #5004 at 7658,320 on the trap door of 7645..7669, its own line one
    // cell long: "no route ... [goal cells 0, 0 got to]" from its own cell, a5)
    if (bot.SavesMudokons() && (!bot.IsAe() || bot.GetWorld().mBarracks) && abeNode >= 0)
    {
        const NavNode& mn = nav.Nodes()[mudNode];
        std::vector<char> reach(nav.Nodes().size(), 0);
        std::vector<s32> none;
        nav.FindPath(abeNode, [&reach](s32 n)
                     {
                         reach[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), none);
        bool own = false;
        s32 other = -1;
        s32 otherDx = 0;
        for (const NavNode& node : nav.Nodes())
        {
            const s32 ndx = std::abs(node.mX - mn.mX);
            const bool in = ndx * 2 >= cell && ndx * 2 <= 5 * cell && (node.mX - mn.mX) * mSide >= 0 && !node.mHazard && node.mHalf == mn.mHalf &&
                            reach[&node - nav.Nodes().data()] && nav.CameraOf(node.mX, node.mY - 5) == nav.CameraOf(mn.mX, mn.mY - 5);
            own = own || (in && node.mLine == mn.mLine);
            // (the nearest: a sad one is told sorry from the next cell)
            if (in && node.mLine != mn.mLine && std::abs(node.mY - mn.mY) <= 3 && (other < 0 || ndx < otherDx))
            {
                other = node.mLine;
                otherDx = ndx;
            }
        }
        if (!own && other >= 0)
        {
            altLine = other;
            if (mCloseIns == 0) bot.Log("no cell of Mudokon#" + std::to_string(mMud) + "'s floor by it can be got to: told from the floor level with it across the trap doors");
        }
    }
    return std::nullopt;
}

// Sorry is said with a pat on the back, from the cell next to it, and so is a slap; anything else from a cell or two
// away (in half cells, a minimum and a maximum).
std::optional<TaskStep> RecruitTask::WorkOutHowNearToTheMudokonHeTalksFrom(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    // Sorry is said with a pat on the back, from the cell next to it. Anything else from a cell or two away.
    // (and so is a slap)
    // (for the sorry that is still to be said: once said, a sad one stays sad, and is talked to as any other)
    talking.mClose = mud->mLive && ((mud->mMood == MudMood::eUpset && (mSaidHello || mud->mState / 100 == 8) && mSorries < 3) || (mud->mMood == MudMood::eWired && mCalm));
    const bool& close = talking.mClose;
    talking.mMinHalf = close ? 1 : 3;
    talking.mMaxHalf = close ? 3 : 5;
    return std::nullopt;
}

// Told from across the trap doors: a sad one from the next cell, where the sorry, a touch, is heard.
std::optional<TaskStep> RecruitTask::TellASadOneFromTheNextCellAcrossTheTrapDoors(Talking& talking)
{
    const Entity*& mud = talking.mMud;
    s32& altLine = talking.mAltLine;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;

    // (told from across the trap doors, above: a sad one from the next cell, where the sorry, a touch, is heard)
    if (altLine >= 0 && mud->mLive && mud->mMood == MudMood::eUpset && mSorries < 3)
    {
        minHalf = 1;
        maxHalf = 3;
    }
    return std::nullopt;
}

// From the next cell, or from its own, where no cell a cell or two away on its floor can be got to (a gate its way in
// shuts, a trap door, a shaft's wall).
std::optional<TaskStep> RecruitTask::TalkFromFurtherOffWhereNoCellNearIsToBeGotTo(Talking& talking)
{
    Bot& bot = talking.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cell = talking.mCell;
    const s32& mudNode = talking.mMudNode;
    const s32& abeNode = talking.mAbeNode;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;

    // (from the next cell where no cell a cell or two away on its floor can be got to: Zulag 5's Mudokon at
    // 812,360, whose floor's other cells are past the gate at 762 that the way in shuts)
    if (!close && abeNode >= 0)
    {
        const s32 line = nav.Nodes()[mudNode].mLine;
        const s32 mudX = nav.Nodes()[mudNode].mX;
        const s32 halfCell = cell / 2;
        std::vector<s32> way;
        if (!nav.FindPath(abeNode, [&nav, line, mudX, halfCell](s32 n)
                          {
                              const NavNode& node = nav.Nodes()[n];
                              const s32 off = std::abs(node.mX - mudX);
                              return node.mLine == line && off >= 3 * halfCell && off <= 5 * halfCell;
                          }, bot.EdgeCostFn(), way))
        {
            minHalf = 2;
            // (AE, saving them all, the Brewery: and from its own cell where no other on its floor can be got to: it hears
            // him from there all the same. Zulag 9's path 17, #2011 at 687,720 in the cell between the open trap door of
            // 625..675 and the shaft's wall at 700, where he lands: "can't get to the Mudokon" each go, s22/brew/z9b72.)
            if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && !nav.FindPath(abeNode, [&nav, line, mudX, halfCell](s32 n)
                                                                                                {
                                                                                                    const NavNode& node = nav.Nodes()[n];
                                                                                                    const s32 off = std::abs(node.mX - mudX);
                                                                                                    return node.mLine == line && off >= 2 * halfCell && off <= 5 * halfCell;
                                                                                                }, bot.EdgeCostFn(), way))
            {
                minHalf = 0;
            }
        }
    }
    return std::nullopt;
}

// AO: the distance AoHelloBlocker found the Mudokon the nearest one from.
std::optional<TaskStep> RecruitTask::TalkFromTheCellTheHelloBlockerWasClearedFrom(Talking& talking)
{
    Bot& bot = talking.mBot;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;

    if (!bot.IsAe() && mAoHalf != 0 && !close)
    {
        minHalf = mAoHalf;
        maxHalf = mAoHalf;
    }
    return std::nullopt;
}

// Whether he is on the side of the Mudokon that was cleared, and whether it is on another screen than he is (it does
// not hear him from the next, however near).
std::optional<TaskStep> RecruitTask::WorkOutWhetherHeIsOnTheWrongSideOrOnAnotherScreen(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const s32& side = talking.mSide;

    // (and he is in place at that cell: two or three cells off it is not the one AoHelloBlocker cleared)
    talking.mWrongSide = (abe.mX - (mud->mLive ? mud->mLiveX : mud->CentreX())) * side < 0;
    // (on its screen: it doesn't hear him from the next, however near. With Mudokons to save: the Mines' path 5, a
    // hello said fifty times from 3387 to the one at 3337, the screens parting at 3375.)
    talking.mOtherScreen = bot.SavesMudokons() && nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(mud->mLive ? mud->mLiveX : mud->CentreX(), (mud->mLive ? mud->mLiveY : mud->mY2) - 5);
    return std::nullopt;
}

// Saving them: the cells he can get to from here, and, so that no drill at work comes down on him while he talks (an
// AO saw too), how far off the Mudokon he may stand. Said from afar: not worked out.
std::optional<TaskStep> RecruitTask::WorkOutWhichCellsHeCanGetToAndHowFarOffADrillAllowsHimToTalk(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& mudNode = talking.mMudNode;
    const s32& abeNode = talking.mAbeNode;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;

    // (AE, saving them: nor where a drill at work comes down on him while he talks, GoNearMud; from further off if
    // need be, SweepFreeReach)
    // (the cells he can get to from here)
    // (AO too: its meat saws grind him where he stops to talk as AE's drills do, and a hello is heard from anywhere on the
    // Mudokon's screen by the nearest one, Mudokon::LastGameSpeak. RuptureFarms' path 18: #5012 at 6634 told hello from 6684,
    // under the saw of 6666..6691, ground up three times and given up in every full run; from 6609 it is the nearest.)
    talking.mGot = {};
    std::vector<char>& got = talking.mGot;
    if (bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && abeNode >= 0)
    {
        got.assign(nav.Nodes().size(), 0);
        std::vector<s32> none;
        nav.FindPath(abeNode, [&got](s32 n)
                     {
                         got[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), none);
        maxHalf = SweepFreeReach(nav, bot.GetWorld(), mudNode, minHalf, maxHalf, mSide, got);
    }
    return std::nullopt;
}

// AE, saving them: a thing that falls over and over by it (Bonewerkz' crates): told from a cell clear of it, further
// off if need be, and from where he is when he is past it already. Said from afar: not worked out.
std::optional<TaskStep> RecruitTask::WorkOutWhetherAThingThatFallsIsByTheMudokon(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const s32& cell = talking.mCell;
    const s32& dx = talking.mDx;
    const bool& close = talking.mClose;
    s32& maxHalf = talking.mMaxHalf;
    const bool& otherScreen = talking.mOtherScreen;

    // (AE, saving them: one with a thing that falls over and over by it, as Bonewerkz' path 3, Annex 7: #12015 at 1649,149
    // between the crates of 1618..1642 and 1671..1695, every 35 frames. Told from a cell clear of them, further off if need
    // be, with the follow me timed for it to come under them just after one lands, below. "Say Hello to the Mudokon, then
    // say Follow me as a crate starts to fall. The Mudokon will pass by after it hits and before the next one comes down.")
    talking.mFallerBy = false;
    bool& fallerBy = talking.mFallerBy;
    talking.mPastFaller = false;
    bool& pastFaller = talking.mPastFaller;
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing)
    {
        const s32 half = cell / 2;
        fallerBy = GoToTask::FallerBetween(bot.GetWorld(), mud->mLiveX - maxHalf * half - 9, mud->mLiveX + maxHalf * half + 9, mud->mLiveY, mud->mHalf) != nullptr;
        maxHalf = fallerBy ? std::max(maxHalf, 9) : maxHalf;
        // (and from where he is, past it from it, as far as on its screen: not back under it to it. Bonewerkz' path 3, #11007
        // and #11008 told to wait at 2024..2037,159 and he past the crates of 1982..1991 at 1972: he went back to 2011 under them.)
        // (level with it, whatever the graph makes of the floor between: a slam door's cell parts it, as at 1945..1972,159)
        if (std::abs(abe.mY - mud->mLiveY) <= 10 && !otherScreen && GoToTask::FallerBetween(bot.GetWorld(), abe.mX, mud->mLiveX, mud->mLiveY, mud->mHalf) && !GoToTask::UnderFaller(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale))
        {
            fallerBy = true;
            pastFaller = true;
            maxHalf = std::max(maxHalf, std::min(30, dx * 2 / cell + 1));
        }
    }
    return std::nullopt;
}

// Whether he stands under the thing that falls, or where a drill at work comes down on him while he talks.
std::optional<TaskStep> RecruitTask::WorkOutWhetherAThingThatFallsOrADrillIsOverHim(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const bool& sameFloor = talking.mSameFloor;
    const bool& close = talking.mClose;
    bool& fallerBy = talking.mFallerBy;

    talking.mUnderFaller = fallerBy && sameFloor && GoToTask::UnderFaller(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale);
    talking.mUnderSweep = bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && sameFloor && mSweepMoves < 3 && !GoToTask::StandClear(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale, 300);
    return std::nullopt;
}

// AE, saving them: he is within reach of a bird portal's doves waiting for the chant. Said from afar: not worked out.
std::optional<TaskStep> RecruitTask::WorkOutWhetherTheDovesOfABirdPortalAreNear(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const bool& close = talking.mClose;

    // (AE, saving them: nor from within reach of a bird portal's doves waiting for the chant, GoNearMud)
    talking.mByDoves = false;
    bool& byDoves = talking.mByDoves;
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && mCloseIns < 6)
    {
        const s32 scale = abe.mHalfScale ? 2 : 1;
        for (const RockAt& doves : bot.GetWorld().mPortalsIdle)
        {
            byDoves = byDoves || (doves.mHalf == abe.mHalfScale && std::abs(abe.mX - doves.mX) * scale < 75 + 2 && std::abs(abe.mY - doves.mY) * scale < 30);
        }
    }
    return std::nullopt;
}

// AE, saving them, the Brewery: crouched in a tunnel, where he says nothing. Said from afar: not worked out.
std::optional<TaskStep> RecruitTask::WorkOutWhetherHeIsCrouchedInATunnel(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const NavGraph& nav = bot.Nav();
    const bool& close = talking.mClose;

    // (AE, saving them, the Brewery: nor crouched in a tunnel, where he says nothing: GoNearMud)
    const s32 abeAt = bot.AbeNode();
    talking.mInTunnel = bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && mCloseIns < 6 && RecruitTask::CantSpeakAt(nav, abeAt);
    return std::nullopt;
}

// AE, saving them, the Barracks: out of cover from the Sligs in the background while a cell in it will do. Said from
// afar: not worked out.
std::optional<TaskStep> RecruitTask::WorkOutWhetherHeIsOutOfCoverFromTheBackgroundSligs(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const s32& cell = talking.mCell;
    const s32& mudNode = talking.mMudNode;
    const bool& sameFloor = talking.mSameFloor;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;

    // (AE, saving them, the Barracks: nor out of cover from the Sligs in the background while a cell in it will do,
    // GoNearMud. Block 1's #6027 of 437,380, told from 462, 3 px out of the cover of 362..473: shot there, and given up.)
    talking.mZOpen = false;
    bool& zOpen = talking.mZOpen;
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBarracks && !mRemote && !close && mud->mLive && !mud->mFollowing && sameFloor && mCloseIns < 6 &&
        bot.AbeNode() >= 0 && !nav.Nodes()[bot.AbeNode()].mZCover && GoToTask::ZShooterAbout(nav, bot.GetWorld(), abe.mX, abe.mY))
    {
        const s32 line = nav.Nodes()[mudNode].mLine;
        const s32 mudX = nav.Nodes()[mudNode].mX;
        const s32 mudCam = nav.CameraOf(mudX, nav.Nodes()[mudNode].mY - 5);
        for (const NavNode& node : nav.Nodes())
        {
            const s32 ndx = std::abs(node.mX - mudX);
            zOpen = zOpen || (node.mLine == line && ndx * 2 >= minHalf * cell && ndx * 2 <= maxHalf * cell && (node.mX - mudX) * mSide >= 0 && !node.mHazard && node.mZCover &&
                              nav.CameraOf(node.mX, node.mY - 5) == mudCam);
        }
    }
    return std::nullopt;
}

// AO, saving them: at the cell AoHelloBlocker found he is in place (its distance from the Mudokon is in whole cells,
// not the half cells above); else whether he stands too near or too far.
std::optional<TaskStep> RecruitTask::WorkOutWhetherHeIsAtTheCellTheHelloBlockerWasClearedFrom(Talking& talking)
{
    Bot& bot = talking.mBot;
    const s32& cell = talking.mCell;
    const s32& dx = talking.mDx;
    const s32& abeNode = talking.mAbeNode;
    const bool& close = talking.mClose;
    s32& minHalf = talking.mMinHalf;
    s32& maxHalf = talking.mMaxHalf;
    const bool& wrongSide = talking.mWrongSide;

    // (AO, saving them: at the cell AoHelloBlocker found, he is in place: its distance from the Mudokon, in whole cells, is none the
    // 12 px halves above come to)
    talking.mAoCell = !bot.IsAe() && bot.SavesMudokons() && mAoHalf != 0 && !close && mAoNode >= 0;
    const bool& aoCell = talking.mAoCell;
    talking.mOffDistance = aoCell ? abeNode != mAoNode : (dx * 2 < minHalf * cell || dx * 2 > maxHalf * cell || wrongSide);
    return std::nullopt;
}

// Its camera is not loaded yet, or it has walked off: a wait, up to thirty times.
std::optional<TaskStep> RecruitTask::WaitForTheMudokonToComeIntoView(Talking& talking)
{
    const Entity*& mud = talking.mMud;

    if (!mud->mLive)
    {
        // Its camera isn't loaded yet, or it has walked off
        if (++mWaits > 30)
        {
            return TaskStep::Failed("the Mudokon isn't there");
        }
        return TaskStep::Do(Prim::Wait(10));
    }
    return std::nullopt;
}

// Not a word while he is still in a motion of his own.
std::optional<TaskStep> RecruitTask::WaitUntilHeIsStillInAMotionOfHisOwn(Talking& talking)
{
    Bot& bot = talking.mBot;
    const AbeState& abe = bot.Abe();

    // (not a word while he is still in a motion of his own: it is not said. The final Zulag: "All o' ya" from wheel
    // 23 as its last turn ended, and the two at their wheels stayed there for the drill.)
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

} // namespace Bot

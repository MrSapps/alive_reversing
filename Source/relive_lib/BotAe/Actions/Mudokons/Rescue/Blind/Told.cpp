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

// A cell of its floor a cell and a half to two and a half ahead of it on its screen, or further along its way (within
// a cell of the edge of its screen it hears him from the next one too).
std::optional<bool> RescueTask::FindACellAheadOfItOnItsScreen(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudNode = leadingBlind.mMudNode;
    const s32& mudX = leadingBlind.mMudX;
    std::vector<s32>& way = leadingBlind.mWay;

    const s32 line = nav.Nodes()[mudNode].mLine;
    leadingBlind.mDir = mBlindDir;
    const s32& dir = leadingBlind.mDir;
    leadingBlind.mPath = {};
    std::vector<s32>& path = leadingBlind.mPath;
    // (as RecruitTask looks for one: on its screen too, GoNearMud)
    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
    leadingBlind.mOwnCam = nav.CameraOf(mudX, mudY - 5);
    const s32& ownCam = leadingBlind.mOwnCam;
    leadingBlind.mSpot = nav.FindPath(bot.AbeNode(), [&nav, line, mudX, dir, cell, ownCam](s32 n)
                                   {
                                       const NavNode& node = nav.Nodes()[n];
                                       const s32 off = (node.mX - mudX) * dir;
                                       return node.mLine == line && off * 2 >= 3 * cell && off * 2 <= 5 * cell && nav.CameraOf(node.mX, node.mY - 5) == ownCam;
                                   }, bot.EdgeCostFn(), path);
    const bool& spot = leadingBlind.mSpot;
    // (within a cell of the edge of its screen it hears him from the next one too, measured: the one of 737,1400
    // led out from under the drill, told from 787,1500)
    leadingBlind.mCam = nav.CameraOf(mudX + dir * cell, mudY - 5);
    const s32& cam = leadingBlind.mCam;
    for (s32 want = 3; !spot && want >= 2 && mBlindTalk < 0; want--)
    {
        for (const s32 idx : way)
        {
            const s32 n = nav.Edges()[idx].mTo;
            const NavNode& node = nav.Nodes()[n];
            const s32 off = (node.mX - mudX) * dir;
            const s32 nodeCam = nav.CameraOf(node.mX, node.mY - 5);
            if (off >= want * cell && off <= 6 * cell && !node.mHazard && (nodeCam == cam || nodeCam == ownCam) && nav.FindPath(bot.AbeNode(), n, bot.EdgeCostFn(), path))
            {
                mBlindTalk = n;
                break;
            }
        }
    }
    return std::nullopt;
}

// With none of its way to be got to: from any floor of its screen on that side of it (secret 6, the three on the
// ledge told from the floor under it).
std::optional<bool> RescueTask::FindAnyCellOnItsScreenOnThatSide(LeadingBlind& leadingBlind)
{
    const Entity& mud = leadingBlind.mMud;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudX = leadingBlind.mMudX;
    const s32& dir = leadingBlind.mDir;
    std::vector<s32>& path = leadingBlind.mPath;
    const s32& ownCam = leadingBlind.mOwnCam;
    const bool& spot = leadingBlind.mSpot;
    const s32& cam = leadingBlind.mCam;

    // (or, with none of its way to be got to, from any floor of its screen on that side of it: secret 6, the
    // three on the ledge at 580 told from the floor at 720 under it, where the levers are)
    if (!spot && mBlindTalk < 0)
    {
        std::vector<char> got(nav.Nodes().size(), 0);
        nav.FindPath(bot.AbeNode(), [&got](s32 n)
                     {
                         got[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), path);
        s32 best = 0;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            const s32 off = (node.mX - mudX) * dir;
            const s32 miss = std::abs(off - 3 * cell);
            if (got[n] && off >= 2 * cell && off <= 8 * cell && !node.mHazard && !node.mLow && node.mTrapDoor < 0 && node.mHalf == mud.mHalf && (nav.CameraOf(node.mX, node.mY - 5) == cam || nav.CameraOf(node.mX, node.mY - 5) == ownCam) && (mBlindTalk < 0 || miss < best))
            {
                mBlindTalk = static_cast<s32>(n);
                best = miss;
            }
        }
    }
    return std::nullopt;
}

// AE, saving them: no cell of its floor a cell or two ahead of it for him to talk from: from further on along its
// way, on its screen, where it hears him; or from any floor of its screen on that side of it.
std::optional<bool> RescueTask::WorkOutWhereItIsToldFromWhenNoCellAheadOfItIsFree(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const bool& aeSaves = leadingBlind.mAeSaves;

    // (AE, saving them: no cell of its floor a cell or two ahead of it for him to talk from, that floor ending there:
    // from further on along its way, on its screen, where it hears him (RecruitTask::SetRemote). The Mines' path 4:
    // the two blind Mudokons of the ledge of 312..787,1400 are told to follow from the floor at 1500 below, and
    // walk off its end down to him ("have the 2 blind Mudokons 'Follow me' right until they drop down to your
    // level"); the one of 517,2020 from the lift beside it.)
    mBlindTalk = -1;
    mBlindTalkAll = false;
    if (aeSaves && mBlindDir != 0 && bot.AbeNode() >= 0)
    {
        if (const std::optional<bool> outcome = FindACellAheadOfItOnItsScreen(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = FindAnyCellOnItsScreenOnThatSide(leadingBlind))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// AE, saving them: by the edge of its screen the way it is to go, it is first led back off it, three cells the other
// way: it does not hear him from the next screen.
std::optional<bool> RescueTask::LeadItBackFromTheEdgeOfItsScreenFirst(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudNode = leadingBlind.mMudNode;
    const s32& mudX = leadingBlind.mMudX;
    const s32& mudY = leadingBlind.mMudY;

    if (bot.IsAe() && bot.SavesMudokons() && mBlindDir != 0 && mBlindTrap < 0 && mBlindRide < 0 && nav.CameraOf(mudX + mBlindDir * 2 * cell, mudY - 5) != nav.CameraOf(mudX, mudY - 5))
    {
        const s32 back = nav.NodeAt(mudX - mBlindDir * 3 * cell, nav.Nodes()[mudNode].mY, mud.mHalf, 12);
        if (back >= 0 && nav.Nodes()[back].mLine == nav.Nodes()[mudNode].mLine && !nav.Nodes()[back].mHazard)
        {
            mBlindDir = -mBlindDir;
            mBlindStop = back;
            mBlindTalk = -1; // picked for the other way
            bot.Log("the blind Mudokon is by the edge of its screen: first back from it");
        }
    }
    return std::nullopt;
}

// The hello is not said yet: what was said is cleared and the lead is logged; where it is told from is gone to first.
std::optional<bool> RescueTask::SetOffToWhereItIsToldFromFirst(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const s32& mudX = leadingBlind.mMudX;

    mBlindHello = -1;
    mBlindHelloing = false;
    mBlindHelloChecked = false;
    mBlindFaceHellos = 0;
    mBlindFaceWaits = 0;
    bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + (mBlindDir < 0 ? " left" : " right") + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) + "," + std::to_string(nav.Nodes()[mBlindStop].mY) + (mBlindTrap >= 0 ? ", a trap door" : "") +
            (mBlindTalk >= 0 ? ", told from " + std::to_string(nav.Nodes()[mBlindTalk].mX) + "," + std::to_string(nav.Nodes()[mBlindTalk].mY) : ""));
    if (mBlindTalk >= 0)
    {
        mGo = GoToNode(mBlindHello >= 0 ? mBlindHello : mBlindTalk);
        mBlindPhase = eBlindToWhereItIsToldFrom;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

// AE, saving them, the Brewery's Zulag 7: a group at the lift: all listening and facing their way first.
std::optional<bool> RescueTask::WaitForTheGroupBeforeTheFollowMe(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const World& world = bot.GetWorld();
    const s32& cell = leadingBlind.mCell;

    if (ZulagSevenGroupRide(bot) && BlindGroupBy(world, mud, 4 * cell).size() >= 2)
    {
        mBlindPhase = eBlindAGroupFacingTheirWay;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

} // namespace BotAe

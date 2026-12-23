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

// The Mudokon that answers a hello instead of this one, and whether it is alerted.
std::optional<TaskStep> RecruitTask::FindWhichMudokonWouldAnswerTheHelloInsteadOfIt(Talking& talking)
{
    Bot& bot = talking.mBot;
    const AbeState& abe = bot.Abe();

    talking.mAlerted = false;
    bool& alerted = talking.mAlerted;
    talking.mBlocker = AoHelloBlocker(bot.GetWorld(), abe.mX, abe.mY, mMud, &alerted);
    return std::nullopt;
}

// An alerted one is back at its work once it has stood 150 frames (Brain_10): he stands still for that, not a word.
std::optional<TaskStep> RecruitTask::WaitForAnAlertedMudokonToBeBackAtItsWork(Talking& talking)
{
    Bot& bot = talking.mBot;
    bool& alerted = talking.mAlerted;
    const u32& blocker = talking.mBlocker;

    // An alerted one is back at its work once it has stood 150 frames (Brain_10, sub-states 3 and 6): he stands
    // still for that, not a word
    if (blocker != 0 && alerted && mAoReleaseWaits < 600)
    {
        if (mAoReleaseWaits == 0)
        {
            bot.Log("Mudokon#" + std::to_string(blocker) + " still listens to him: no other answers a hello until it is back at its work, waiting for that");
        }
        mAoReleaseWaits += 6;
        return TaskStep::Do(Prim::Wait(6));
    }
    return std::nullopt;
}

// Saving them: the cells he can get to from here.
std::optional<TaskStep> RecruitTask::WorkOutTheCellsHeCanGetToFromHereForTheHello(Talking& talking)
{
    Bot& bot = talking.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& abeNode = talking.mAbeNode;

    // (the cells he can get to from here, saving them)
    talking.mReach = {};
    std::vector<char>& reach = talking.mReach;
    if (bot.SavesMudokons() && abeNode >= 0)
    {
        reach.assign(nav.Nodes().size(), 0);
        reach[abeNode] = 1;
        std::vector<s32> none;
        nav.FindPath(abeNode, [&reach](s32 n)
                     {
                         reach[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), none);
    }
    return std::nullopt;
}

// Each side (the other side of it first) and each distance (four half cells, three, five) for a cell where this
// Mudokon is the nearest: a walk there.
std::optional<TaskStep> RecruitTask::TryEachSideAndDistanceForACellWhereThisOneIsTheNearest(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const s32& mudNode = talking.mMudNode;
    const u32& blocker = talking.mBlocker;
    std::vector<char>& reach = talking.mReach;

    talking.mMudX = mud->mLiveX;
    const s32& mudX = talking.mMudX;
    const s32 first = abe.mX >= mudX ? -1 : 1; // the other side of it first
    for (const s32 s : {first, -first})
    {
        if (mSide != 0 && s != mSide)
        {
            continue;
        }
        for (const s32 halfCells : {4, 3, 5})
        {
            const s32 n = AoHelloCell(nav, bot.GetWorld(), mudNode, mMud, mudX, mud->mLiveY, mud->mHalf, s, halfCells, reach.empty() ? nullptr : &reach);
            if (n < 0)
            {
                continue;
            }
            bot.Log("Mudokon#" + std::to_string(blocker == kAoListener ? 0 : blocker) + " is nearer to him than Mudokon#" + std::to_string(mMud) + ": the hello from " +
                    std::to_string(nav.Nodes()[n].mX) + "," + std::to_string(nav.Nodes()[n].mY) + ", where that one is the nearest");
            mAoMoves++;
            mAoSide = s;
            mAoHalf = halfCells;
            mAoNode = n;
            mCloseIns = 0;
            mGo = GoNearMud(nav, bot.GetWorld(), mudNode, halfCells, halfCells, s, bot.SavesMudokons(), nullptr, false, -1, n);
            return Next(bot, "");
        }
    }
    return std::nullopt;
}

// Or a cell on another floor, where it is the nearest: a walk there.
std::optional<TaskStep> RecruitTask::TryACellOffItsFloorForTheHello(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const NavGraph& nav = bot.Nav();
    const s32& mudNode = talking.mMudNode;
    const u32& blocker = talking.mBlocker;
    std::vector<char>& reach = talking.mReach;
    const s32& mudX = talking.mMudX;

    {
        const s32 off = AoHelloCellOff(nav, bot.GetWorld(), mudNode, mMud, mudX, mud->mLiveY, mud->mHalf, reach.empty() ? nullptr : &reach);
        if (off >= 0)
        {
            bot.Log("Mudokon#" + std::to_string(blocker == kAoListener ? 0 : blocker) + " is nearer to him than Mudokon#" + std::to_string(mMud) + " on its floor: the hello from the floor at " +
                    std::to_string(nav.Nodes()[off].mX) + "," + std::to_string(nav.Nodes()[off].mY) + ", where that one is the nearest");
            mAoMoves++;
            mAoNode = off;
            mAoHalf = 1;
            mCloseIns = 0;
            mGo = GoNearMud(nav, bot.GetWorld(), mudNode, 0, 0, 0, bot.SavesMudokons(), nullptr, false, -1, off);
            return Next(bot, "");
        }
    }
    return std::nullopt;
}

// No cell: the Mudokons that are about are logged and the errand fails (its hello goes to that other).
std::optional<TaskStep> RecruitTask::GiveUpWhereNoCellMakesItTheNearest(Talking& talking)
{
    Bot& bot = talking.mBot;
    const AbeState& abe = bot.Abe();
    const u32& blocker = talking.mBlocker;

    {
        std::string where;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            where += e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone ? " #" + std::to_string(e.mId) + "@" + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) : "";
        }
        bot.Log("hello to Mudokon#" + std::to_string(mMud) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the Mudokons are" + where + ", blocker #" + std::to_string(blocker));
    }
    return TaskStep::Failed("another Mudokon is nearer to him wherever he stands by it: its hello goes to that one", FailWhy::eOther, FailFlag::kOtherMudNearer);
}

// Another is the nearest to him: a cell is looked for, a side and a distance at a time, then one off its floor; a
// walk there; else the errand fails.
std::optional<TaskStep> RecruitTask::LookForACellToSayHelloFromWhereItIsTheNearest(Talking& talking)
{
    bool& alerted = talking.mAlerted;
    const u32& blocker = talking.mBlocker;

    if (blocker != 0 && !alerted && mAoMoves < 3)
    {
        if (const std::optional<TaskStep> outcome = WorkOutTheCellsHeCanGetToFromHereForTheHello(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TryEachSideAndDistanceForACellWhereThisOneIsTheNearest(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TryACellOffItsFloorForTheHello(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GiveUpWhereNoCellMakesItTheNearest(talking))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// AO: one hello is answered by one Mudokon (the nearest to him, none while another is alerted): that one is looked
// for, waited for, or a cell is found where this one is the nearest.
std::optional<TaskStep> RecruitTask::LeaveTheHelloToTheNearestMudokonInAo(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const bool& listening = talking.mListening;

    // (AO: one hello is answered by one Mudokon: none while another is alerted (its follower, one that listens, one
    // running for its portal), and only by the nearest to him (Mudokon.cpp: sAlertedMudCount == 0 &&
    // IAmNearestToAbe()). RuptureFarms' path 18: #6014 left following by a rescue given up stood by him at 7558 as he
    // said hello to #6013 at 7483 from 7533, forty times.)
    if (!bot.IsAe() && !listening && mud->mLive)
    {
        if (const std::optional<TaskStep> outcome = FindWhichMudokonWouldAnswerTheHelloInsteadOfIt(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForAnAlertedMudokonToBeBackAtItsWork(talking))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LookForACellToSayHelloFromWhereItIsTheNearest(talking))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace Bot

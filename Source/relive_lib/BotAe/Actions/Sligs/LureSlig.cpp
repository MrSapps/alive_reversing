#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "LureSlig.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Moves/Table.hpp"
#include "../Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

// Whether the Slig, stood with its back to the way he runs, is at a moment to run off the ledge.
// (AO, saving them: as it comes to a stop at the end of its walk away from the way he runs, the whole of its stand there still ahead: a Slig
// that has stood there a while is about to turn round. The end is the one it was seen to turn at, not the beat's on the map: woken, the Slig
// of Zulag 2's path 10 walks 4386..4436 of a beat of 4373..4471 and never comes within 30 of either end, "the Slig was never drawn off" for
// 3,000 frames, four times. The Scrabania temple's path 3: "off and away" with the Slig stood at 1539 a while, it turned back at once.)
bool LureSligTask::ClearToRunOff(bool saves, bool left, s32 sligX, s32 beatMin, s32 beatMax, s32 seenMin, s32 seenMax, s32 stood)
{
    if (saves)
    {
        if (seenMax - seenMin < 25)
        {
            // (not seen to walk yet: only one with no beat at all, which stands where it is)
            return beatMax <= beatMin && stood <= 6;
        }
        return (left ? sligX >= seenMax - 6 : sligX <= seenMin + 6) && stood <= 6;
    }
    return beatMax <= beatMin || (left ? sligX >= beatMax - 30 : sligX <= beatMin + 30);
}

// Whether a Slig seen at (sligX, sligY) on the screen sligCam has come off the screen fromCam after him, on his floor, behind him as he runs
// (standing, facing away from where he is)
bool LureSligTask::BackTurnedToHim(s32 sligX, bool sligFacesLeft, s32 sligMotion, s32 abeX)
{
    return sligMotion == 0 && sligX != abeX && sligFacesLeft == (sligX < abeX);
}

// (a Slig to hail, or one hailed and still to turn and see him: for 600 frames in all)
bool LureSligTask::HailedOrToHail(s32 hailedFor, bool backTurned)
{
    return hailedFor < 600 && (backTurned || hailedFor > 0);
}

// (the cell he is seen from is the far end of a walk that joins two screens of a path that do not lie side by side: the game
// sets him down a cell further in, and the walk back to that end takes him off the screen again. A cell beside it on its
// floor does as well.)
bool LureSligTask::BesideAJoinsEnd(s32 atX, s32 atY, s32 joinFromX, s32 x, s32 y)
{
    return std::abs(atX - joinFromX) > 100 && std::abs(y - atY) <= 10 && x != atX && std::abs(x - atX) <= 30;
}

s32 LureSligTask::SlideStopX(s32 x, s32 dxPerFrame)
{
    // (each frame it moves by its speed, then is slowed by 2.125, to nothing)
    const double slow = 2.125;
    double v = std::abs(static_cast<double>(dxPerFrame));
    double moved = 0;
    while (v > 0)
    {
        moved += v;
        v -= slow;
    }
    const s32 d = static_cast<s32>(moved + 0.5);
    return dxPerFrame < 0 ? x - d : x + d;
}

bool LureSligTask::CameAfter(bool left, s32 fromCam, s32 sligCam, s32 sligX, s32 sligY, s32 abeX, s32 abeY)
{
    return sligCam != fromCam && std::abs(sligY - abeY) <= 40 && (left ? sligX > abeX : sligX < abeX);
}

TaskStep LureSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    if (mHide >= 0)
    {
        return Seen(bot, lastFailed);
    }
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* e = world.Find(mSlig);
    if (mFromCam < 0)
    {
        mFromCam = nav.CameraOf(abe.mX, abe.mY - 5);
    }
    // (it: the one about on his screen nearest where the map has it)
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        const s32 ex = e ? (e->mLive ? e->mLiveX : e->CentreX()) : s.mX;
        if (!s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == mFromCam && (!slig || std::abs(s.mX - ex) < std::abs(slig->mX - ex)))
        {
            slig = &s;
        }
    }
    mFrames += 2;
    if (mFrames > 3000)
    {
        return TaskStep::Failed("the Slig was never drawn off");
    }
    if (mPhase == 0)
    {
        if (!slig)
        {
            return TaskStep::Failed("no Slig to draw off");
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (asleep: a word wakes it)
        if (slig->mAsleep)
        {
            if (mFrames % 60 == 2)
            {
                bot.Log("waking the Slig at " + std::to_string(slig->mX) + ": hello");
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak1));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        // (awake a while, its back to the way he runs, at the far end of its beat from it: woken and gone at once, he came
        // down by it and was shot)
        mAwake += 2;
        const bool aoSaves = !bot.IsAe() && bot.SavesMudokons();
        // (AO, saving them: where it has been seen to walk, and how long it has stood with its back to the way he runs)
        mSeenMin = mSeenMax > 0 ? std::min(mSeenMin, slig->mX) : slig->mX;
        mSeenMax = std::max(mSeenMax, slig->mX);
        mStood = slig->mFacingLeft != mLeft && slig->mMotion == 0 ? mStood + 2 : 0;
        const bool farEnd = ClearToRunOff(aoSaves, mLeft, slig->mX, slig->mBeatMin, slig->mBeatMax, mSeenMin, mSeenMax, mStood);
        if (mAwake > 120 && farEnd && slig->mFacingLeft != mLeft && slig->mMotion == 0)
        {
            bot.Log("the Slig at " + std::to_string(slig->mX) + " has its back to him: off and away");
            mPhase = 1;
            mRun = MakeRunOffTask(mLeft);
        }
        else
        {
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    if (mPhase == 1)
    {
        const TaskStep step = mRun->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mPhase = 2;
    }
    // (on at a run to the next screen, and on along it until the Slig has come onto it after him, well behind him: the
    // plan is made again from there, with it where it can be taken over. Done as he came onto it, he was sent back up to
    // the ledge it had been drawn off.)
    const s32 here = nav.CameraOf(abe.mX, abe.mY - 5);
    if (here != mFromCam)
    {
        if (mEnterX < 0)
        {
            mEnterX = abe.mX;
        }
        // (AO, saving them: it comes a while after him, once it has said its "Freeze" and waited: he is a screen on by then, and
        // "the Slig did not come after him" was said of one that came. Run on over the next screen, then stood and waited for,
        // until it is seen off its screen on his floor behind him: the plan is made again with it there. Zulag 2's path 10: off
        // the ledge of 4486 at f=265,247, a screen on at 2663 at 265,356, the Slig at 3392 at 265,446.)
        if (!bot.IsAe() && bot.SavesMudokons())
        {
            bool came = false;
            for (const SligAt& s : world.mSligs)
            {
                came = came || (!s.mPossessed && !s.mAsleep && CameAfter(mLeft, mFromCam, nav.CameraOf(s.mX, s.mY - 5), s.mX, s.mY, abe.mX, abe.mY));
            }
            if (came && !slig)
            {
                if (!abe.Settled() && abe.mMove != Move::eRun)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("the Slig has come off its screen after him");
                return TaskStep::Done();
            }
            if (abe.mOnGround && (mWaited > 0 || std::abs(abe.mX - mEnterX) >= 400))
            {
                if (mWaited == 0)
                {
                    bot.Log("a screen on from the Slig's: waiting for it to come after him");
                }
                mWaited += 2;
                if (mWaited > 400)
                {
                    return TaskStep::Failed("the Slig did not come after him");
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
        }
        bool followed = false;
        for (const SligAt& s : world.mSligs)
        {
            followed = followed || (!s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == here && std::abs(s.mX - abe.mX) >= 250);
        }
        // (seen there a while first: the plan made at once still had it on the screen it was drawn off, gave the errand up)
        mFollowed = followed ? mFollowed + 2 : 0;
        if (followed && mFollowed < 60)
        {
            return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
        }
        if (followed || std::abs(abe.mX - mEnterX) >= 400 || !abe.mOnGround)
        {
            if (!followed)
            {
                return TaskStep::Failed("the Slig did not come after him");
            }
            bot.Log("the Slig has come after him onto this screen");
            return abe.Settled() || abe.mMove == Move::eRun ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
    }
    return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
}

// (from its own floor: towards it until it says "Freeze" (AO's Motion_31_SpeakAIFreeze) and waits to shoot, then back off its
// screen at a run before that wait is up, then to the cell to take it over from, off its floor, until it has come onto that
// screen. Gone off it once it shoots, it is let go with the screen instead of coming after him. The Paramonian Temple's
// path 1: seen at 2313, run back over 1639 and into the well at 1339 to 1607,230 in the background, where it stands still
// at some 1290..1590 a hundred frames on.)
TaskStep LureSligTask::Seen(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mHide >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no cell to wait in");
    }
    if (mFromCam < 0)
    {
        mFromCam = nav.CameraOf(abe.mX, abe.mY - 5);
    }
    mFrames += 2;
    if (mFrames > 2000)
    {
        return TaskStep::Failed("the Slig was never drawn off");
    }
    const s32 here = nav.CameraOf(abe.mX, abe.mY - 5);
    if (mPhase == 0)
    {
        const SligAt* slig = nullptr;
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mPossessed && s.mSeen && nav.CameraOf(s.mX, s.mY - 5) == mFromCam && (!slig || std::abs(s.mX - abe.mX) < std::abs(slig->mX - abe.mX)))
            {
                slig = &s;
            }
        }
        if (!slig)
        {
            return TaskStep::Failed("no Slig to draw off");
        }
        // (AE: its "Freeze" is motion 30. He waits for it facing the way off, so that the run off begins at once: off the
        // screen within its wait to shoot, or it is gone with the screen and never comes. FeeCo's lobby, Secret 26: off
        // 1887 facing left it came after him from a start 102..117 frames on, not when he turned first.)
        if (bot.IsAe() && (slig->mMotion == 30 || slig->mMotion == 6))
        {
            bot.Log("seen by the Slig at " + std::to_string(slig->mX) + ": back off its screen");
            mPhase = 1;
        }
        else if (bot.IsAe())
        {
            if (abe.mFacingLeft != mLeft && abe.Settled())
            {
                return TaskStep::Do(Prim::Face(mLeft));
            }
            if ((mAwake += 2) < 1200)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            return TaskStep::Failed("the Slig did not see him");
        }
        else if (slig->mMotion == 31 || slig->mMotion == 6)
        {
            bot.Log("seen by the Slig at " + std::to_string(slig->mX) + ": back off its screen");
            mPhase = 1;
        }
        else if (bot.SavesMudokons() && here == mFromCam && HailedOrToHail(mStood, BackTurnedToHim(slig->mX, slig->mFacingLeft, slig->mMotion, abe.mX)))
        {
            // (AO, saving them: one that stands with its back to him never sees him, however near he steps. A word turns it
            // round: Slig::Brain_Idle answers kEventSpeaking of one on its screen with a turn to the speaker, and it sees him
            // then. RuptureFarms' path 18: Slig#7000 stood at 8582 facing right, he came on at 8457 and went off again, about
            // 99 times in 12,400 frames, twice.)
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // (once hailed it is waited for: its turn (motion 5) and its answer come before it sees him. Given up the frame after
            // the hello, "the Slig did not see him", a26.)
            mStood += 2;
            if (mStood % 60 == 2 && BackTurnedToHim(slig->mX, slig->mFacingLeft, slig->mMotion, abe.mX))
            {
                bot.Log("the Slig at " + std::to_string(slig->mX) + " stands with its back to him: hello");
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak1));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        else if (std::abs(slig->mX - abe.mX) > 150 && here == mFromCam && (mAwake += 2) < 300)
        {
            // (a step at a time towards it, until it has seen him)
            return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eRight : Btn::eLeft)));
        }
        else
        {
            return TaskStep::Failed("the Slig did not see him");
        }
    }
    if (mPhase == 1)
    {
        // (AE, saving them: at a run straight to the foot of the hoist up to the cell to wait in, where the way there has one,
        // and up it: off the screen at a run and on from there, the run slid on past the hoist to 1787 and he came back to it
        // with the Slig on his heels, which stood under him at 1812 and shot. FeeCo's lobby, Secret 26, the lure of Slig#23005:
        // measured, at a run to 1812 and up, he was up as it came onto the screen, and it ran on into the drill of 1762.)
        if (bot.IsAe() && bot.SavesMudokons() && mRunTo < 0)
        {
            mRunTo = 0;
            std::vector<s32> way;
            const s32 hide = mHide;
            if (bot.AbeNode() >= 0 && nav.FindPath(bot.AbeNode(), [hide](s32 n) { return n == hide; }, bot.EdgeCostFn(), way))
            {
                for (std::size_t k = 0; k < way.size(); k++)
                {
                    const NavEdge& e = nav.Edges()[way[k]];
                    if (e.mKind == EdgeKind::eHoistUp)
                    {
                        mRunTo = nav.Nodes()[e.mFrom].mX;
                        break;
                    }
                    if (e.mKind != EdgeKind::eWalk)
                    {
                        break;
                    }
                }
            }
        }
        if (mRunTo > 0)
        {
            if (std::abs(abe.mX - mRunTo) > 3 || !abe.Settled())
            {
                return abe.Settled() || abe.mMove == Move::eIdle ? TaskStep::Do(Prim::MoveTo(mRunTo, Gait::eRun)) : TaskStep::Do(Prim::Wait(1));
            }
        }
        else if (here == mFromCam || !abe.mOnGround)
        {
            return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun));
        }
        mPhase = 2;
        const s32 hide = mHide;
        auto go = std::make_unique<GoToTask>("to " + std::to_string(nav.Nodes()[hide].mX) + "," + std::to_string(nav.Nodes()[hide].mY) + " for the Slig", [hide](s32 n)
                                             { return n == hide; });
        // (AO, saving them, a lever to pull: in the shadow and still before the Slig is on his screen, it starts 50 frames
        // after he leaves and has 150 px to its screen's edge)
        if (mSmashLever)
        {
            go->SetHurry(true);
        }
        mGo = std::move(go);
    }
    if (mPhase == 2)
    {
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPhase = 3;
        mFollowed = 0;
    }
    if (mSmashLever && mPhase == 3)
    {
        const Entity* lever = world.Find(mSmashLever);
        const Entity* e = world.Find(mSlig);
        const Entity* drop = nullptr;
        for (const Entity& d : world.mEntities)
        {
            drop = drop ? drop : (lever && d.mKind == EntityKind::eDropper && d.mSwitch == lever->mSwitch ? &d : nullptr);
        }
        if (!lever || !drop)
        {
            return TaskStep::Failed("no lever or nothing for it to drop");
        }
        if (e && e->mGone)
        {
            bot.Log("the thing came down on the Slig");
            return TaskStep::Done();
        }
        if (mSmashPhase == 1)
        {
            // (pulled: some 8 frames to the switch, 16 or so of fall, and its death)
            if ((mSmashWaits += 2) > 120)
            {
                return TaskStep::Failed("the thing came down and the Slig lived");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        bool faceLeft = false;
        Domain::UseNode(nav, *lever, &faceLeft, lever->CentreX() > nav.Nodes()[mHide].mX ? -1 : 1);
        if (abe.Settled() && abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        const s32 hideCam = nav.CameraOf(nav.Nodes()[mHide].mX, nav.Nodes()[mHide].mY - 5);
        const SligAt* slig = nullptr;
        for (const SligAt& s : world.mSligs)
        {
            slig = slig ? slig : (!s.mPossessed && s.mSeen && nav.CameraOf(s.mX, s.mY - 5) == hideCam && std::abs(s.mY - abe.mY) <= 30 ? &s : nullptr);
        }
        // (pulled as it has stopped running under the thing, or walks in under it: UseTask::DropLandsOn has the walk and
        // its stop at the pull. Its box and the thing's only have to meet, FallingItem.cpp: 20 either way.)
        // (AO: one sliding to a stand is still on its way: where it comes to rest. The Rupture Farms' path 18, the dropper of
        // 7731: pulled with the Slig sliding at 7749 it was under it as it landed; at 7742 it slid on past, and shot him.)
        const bool sliding = slig && !bot.IsAe() && slig->mMotion == 9 && mSmashLastX >= 0;
        const s32 restX = sliding ? SlideStopX(slig->mX, (slig->mX - mSmashLastX) / 2) : slig ? slig->mX : 0;
        mSmashLastX = slig ? slig->mX : -1;
        const bool stopped = slig && slig->mMotion != 4 && slig->mMotion != 2 && std::abs(restX - drop->CentreX()) <= 20;
        if (slig && abe.Settled() && (stopped || UseTask::DropLandsOn(bot, mSmashLever, mSlig)))
        {
            bot.Log("the Slig at " + std::to_string(slig->mX) + " (motion " + std::to_string(slig->mMotion) + ") is under the thing at " + std::to_string(drop->CentreX()) + ": the lever");
            mSmashPhase = 1;
            mSmashWaits = 0;
            return TaskStep::Do(Prim::Press(Btn::eAction));
        }
        if ((mWaited += 2) > 600)
        {
            return TaskStep::Failed("the Slig never came under the thing");
        }
        if (slig && mWaited % 20 == 0)
        {
            bot.Log("the Slig at " + std::to_string(slig->mX) + " motion " + std::to_string(slig->mMotion));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // Waited for in that cell, until it has come onto this screen and stopped
    // (AE: or until it is no more, run into a drill on the way. FeeCo's lobby, Secret 26: the drill of 1762.)
    if (const Entity* gone = bot.IsAe() ? world.Find(mSlig) : nullptr; gone && gone->mGone)
    {
        bot.Log("the Slig that came after him is no more");
        return TaskStep::Done();
    }
    const s32 hideCam = nav.CameraOf(nav.Nodes()[mHide].mX, nav.Nodes()[mHide].mY - 5);
    bool followed = false;
    for (const SligAt& s : world.mSligs)
    {
        followed = followed || (!s.mPossessed && s.mSeen && nav.CameraOf(s.mX, s.mY - 5) == hideCam && s.mMotion != 4);
    }
    mFollowed = followed ? mFollowed + 2 : 0;
    if (mFollowed >= 10)
    {
        bot.Log("the Slig has come after him onto this screen");
        return TaskStep::Done();
    }
    if ((mWaited += 2) > 400)
    {
        return TaskStep::Failed("the Slig did not come after him");
    }
    return TaskStep::Do(Prim::Wait(2));
}

} // namespace BotAe

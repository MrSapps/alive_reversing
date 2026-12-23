#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

static bool OutToHoist(const NavGraph& nav, const std::vector<s32>& path)
{
    for (std::size_t i = 1; i < path.size() && i <= 3; i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        if (e.mKind == EdgeKind::eHoistUp)
        {
            return true;
        }
        if (e.mKind != EdgeKind::eWalk || nav.Nodes()[e.mTo].mHidden)
        {
            return false;
        }
    }
    return false;
}

// AE: out of a shadow on a Slig's floor to a hoist, a jump or the next shadow: only while they walk away.
std::optional<TaskStep> GoToTask::LeaveTheShadowWhileTheSligsWalkAway(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (hidden stood still is a shadow too: Zulag 9's sixth level, 513..565)
    if (nav.Input().mIsAe && !bot.GetWorld().mInvisible && (nav.Nodes()[cur].mHidden || nav.Nodes()[cur].mHiddenStill) && (mShadowWaits < (bot.SavesMudokons() && bot.GetWorld().mBrewery ? 6000 : 2000) || mOpenWaits > 0) &&
        // (the step out to a hoist he then goes up: the walk behind a Slig from shadow to shadow, the hoist in a
        // shadow and the sortie from one have their own timing)
        // (AE, saving Mudokons: a running jump out of it up to a ledge as well, timed as the way out to a hoist is.
        // FeeCo's path 1, Secret 18's way back: "from the middle box, quickly run, jump and hoist to safety while all
        // of the Sligs' backs are turned".)
        ((first.mKind == EdgeKind::eWalk && !nav.Nodes()[first.mTo].mHidden) ||
         (bot.SavesMudokons() && first.mKind == EdgeKind::eRunJump && nav.Nodes()[first.mTo].mY < nav.Nodes()[cur].mY - 20) ||
         // (and a hop out of it to hang from a ledge across a gap: FeeCo's lobby, Secret 26, off 1837,360)
         (bot.SavesMudokons() && bot.GetWorld().mFeeco && first.mKind == EdgeKind::eHop && first.mHung)))
    {
        const NavNode& here = nav.Nodes()[cur];
        const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
        bool orb = false;
        for (const Entity& o : bot.GetWorld().mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        bool wait = false;
        const bool toHoist = OutToHoist(nav, path);
        // (AE, saving Mudokons: with no orb too, as above)
        orb = orb || bot.SavesMudokons();
        // (the hop to hang: by the Sligs of the floor under it as well, which see the hop. FeeCo's lobby: off 1837,360 as the
        // Slig of 1562..1712,460 turned to walk his way, it shot him hanging at 1737,359 from 1662.)
        const bool hungHop = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mFeeco && first.mKind == EdgeKind::eHop && first.mHung;
        // (AE, saving them, in FeeCo: out to a hoist, the top of it too: the Sligs of the floor it goes up to on this screen
        // with their backs to it, and those of this one to him, for the step out and the climb, some 70 frames. FeeCo's
        // lobby, Secret 26: out of the shadow of 1587,460 to the hoist of 1562 as the Slig of this floor walked away, he
        // waited under it for the one of 1587..1712,360 above to go (GoToTask's SligComes), and the one of this floor came
        // back and shot him, six times. "When both Sligs are facing right, sneak one step to the left and hoist to the
        // upper level.")
        s32 hoistTopX = -1;
        s32 hoistTopY = -1;
        bool hoistTopHidden = false;
        for (std::size_t i = 1; toHoist && bot.IsAe() && bot.SavesMudokons() && i < path.size() && i <= 3 && hoistTopX < 0; i++)
        {
            const NavEdge& e = nav.Edges()[path[i]];
            if (e.mKind == EdgeKind::eHoistUp)
            {
                hoistTopX = nav.Nodes()[e.mTo].mX;
                hoistTopY = nav.Nodes()[e.mTo].mY;
                hoistTopHidden = nav.Nodes()[e.mTo].mHidden || nav.Nodes()[e.mTo].mHiddenStill;
            }
        }
        // (AE, saving them: out of a shadow onto open floor and into a mine car: the whole piece to the car is timed as one, OpenPieceGo, not
        // the Sligs by their backs. The Mines' path 5, the shadow of 2612: out as a Slig walked onto his screen, shot at 2537 and 2562.)
        bool owned = false;
        if (bot.IsAe() && bot.SavesMudokons() && first.mKind == EdgeKind::eWalk)
        {
            const OpenVerdict v = OpenPieceGo(bot, path);
            TaskStep beamFail;
            const bool ownsIt = v.mCar && OpenOwns(bot, path, v, "the way out of the shadow to the car", beamFail);
            if (v.mCar && beamFail.mKind == TaskStep::Kind::eFailed)
            {
                return beamFail;
            }
            if (ownsIt)
            {
                owned = true;
                wait = !v.mGo;
                if (wait && mOpenWaits >= OpenPiece::kNoWindowSteps)
                {
                    return TaskStep::Failed("Sligs never away for " + std::to_string(mOpenWaits) + " frames from the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " to the car (open " + std::to_string(v.mFrames) + ")", FailWhy::eOther, FailFlag::kNoWindow);
                }
                if (wait && mOpenWaits++ == 0)
                {
                    bot.Log("in the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + ": held for the car, " + std::to_string(v.mFrames) + " open frames, a Slig certain " + std::to_string(v.mCertain) + (v.mBeam ? "" : ", the beam on it") + ", most " + std::to_string(v.mMost) + (v.mMost < v.mFrames + OpenPiece::kMargin ? " NEVER" : " EXISTS"));
                }
                if (!wait)
                {
                    if (mOpenWaits > 0)
                    {
                        bot.Log("out of the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " for the car: the window came after " + std::to_string(mOpenWaits) + " frames held (open " + std::to_string(v.mFrames) + ", a Slig certain " + std::to_string(v.mCertain) + ")");
                    }
                    // (a leg begun in a window that is certain for this long, and no longer than the leg itself (its open frames), is not broken off by the flee
// reflex: Bot::MakeFlee. FeeCo's depot, path 3: with no Slig the certain frames are endless, and the reflex was off for the rest of the path.)
                    bot.KeepOnUntil(bot.Abe().mFrame + static_cast<u32>(std::max(0, std::min(v.mCertain, v.mFrames))));
                    mOpenWaits = 0;
                }
            }
        }
        for (const SligAt& slig : owned ? NoneOf<SligAt>() : bot.GetWorld().mSligs)
        {
            if (hoistTopX >= 0 && orb && !slig.mAsleep && !slig.mPossessed && slig.mHalf == here.mHalf && nav.CameraOf(slig.mX, slig.mY - 5) == cam &&
                (std::abs(slig.mY - here.mY) <= 10 || std::abs(slig.mY - hoistTopY) <= 10))
            {
                // (the top's Sligs of a hoist that comes up in a shadow only for the pull up: FeeCo's lobby, 1562,360)
                const bool topSlig = std::abs(slig.mY - here.mY) > 10;
                wait = wait || HoistSortieWaits(slig, topSlig, hoistTopHidden, hoistTopX, here.mX);
                continue;
            }
            if (!orb || slig.mAsleep || slig.mPossessed || slig.mHalf != here.mHalf || std::abs(slig.mY - here.mY) > (hungHop ? 160 : 10) || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            // (to a hoist he then goes up: all of them walking away, forty off or more. Otherwise: none with its
            // face to him or turning, which is the walk behind a Slig from one shadow to the next, and the step
            // out behind one that stands with its back to him)
            const bool back = slig.mMotion != 5 && slig.mFacingLeft == (slig.mX < here.mX);
            const bool away = slig.mMotion == 2 && back && std::abs(slig.mX - here.mX) >= 40;
            // (and not one on the side he goes out to: it turns at the end of its beat with him in front of it.
            // Zulag 9's sixth level, out of the shadow at 537 behind the Slig walking right to its turn at 612.
            // Unless it walks away beyond the next shadow along the way: there he is first, and stands still.)
            bool ahead = (slig.mX - here.mX) * (nav.Nodes()[first.mTo].mX - here.mX) > 0;
            if (ahead && slig.mMotion == 2 && back)
            {
                bool shadeOnWay = false;
                for (s32 idx : path)
                {
                    const NavNode& stop = nav.Nodes()[nav.Edges()[idx].mTo];
                    if (stop.mLine != here.mLine)
                    {
                        break;
                    }
                    if (stop.mHidden || stop.mHiddenStill)
                    {
                        ahead = std::abs(stop.mX - here.mX) + 25 >= std::abs(slig.mX - here.mX);
                        shadeOnWay = true;
                        break;
                    }
                }
                // (AE, saving them, in the Brewery: where this walk ends short of the next shadow along the floor (the plan's
                // crossings cut the way up), that shadow all the same; and one whose beat ends by that shadow or past it is
                // walking away for long enough: it stands a while at its end, facing on, and he is still in the shadow by the
                // time it turns. Zulag 9's sixth level, in the shadow by the Brew machine at 662: out behind the Slig walking
                // left to its end at 512, the shadow of 513..565 by it; with the walk 662->637 alone it was never "beyond the
                // next shadow", and he waited 6,000 frames and went out as it came back, s22/brew/z9_54.)
                s32 beatLo = 0;
                s32 beatHi = 0;
                if (!shadeOnWay && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.BeatOf(slig, beatLo, beatHi) && beatHi > beatLo)
                {
                    const s32 dir = nav.Nodes()[first.mTo].mX > here.mX ? 1 : -1;
                    s32 shadeX = -1;
                    for (const NavNode& n : nav.Nodes())
                    {
                        // (by the floor's height, not its line: the trap doors of 612..637 are a line of their own between
                        // the shadow by the Brew machine and that of 513..565, s22/brew/z9_56)
                        if (std::abs(n.mY - here.mY) <= 10 && n.mHalf == here.mHalf && (n.mHidden || n.mHiddenStill) && (n.mX - here.mX) * dir > 0 && std::abs(n.mX - here.mX) <= 6 * NavGraph::GridStep(here.mHalf) &&
                            (shadeX < 0 || std::abs(n.mX - here.mX) < std::abs(shadeX - here.mX)))
                        {
                            shadeX = n.mX;
                        }
                    }
                    const s32 end = slig.mFacingLeft ? beatLo : beatHi;
                    if (shadeX >= 0 && std::abs(end - here.mX) + NavGraph::GridStep(here.mHalf) >= std::abs(shadeX - here.mX))
                    {
                        ahead = false;
                    }
                }
            }
            // (AE, saving them: the running jump up out of it, by the time each has before it can face him rather than by
            // its walking away: one that walks away may be at its beat's end and back at once, one stood in its pause with
            // its back to him has the rest of it. Some 60 frames from the run-up to the pull up. FeeCo's path 1, Secret 18's
            // way out, seed 2: shot on the jump from 2462 again and again, and 2,000 frames waits for all three walking away.)
            // (the hop to hang the same, for the 20 frames or so till he hangs: measured off 1837,360 in FeeCo's lobby, no
            // hit with the Slig of 1587..1712 at its left end facing left, shot on the hop when it faced him)
            if (hungHop)
            {
                // (the Slig of the floor under it: walking away, for the hop, the hang and the let go, some 60 frames: hung at
                // 1737,359 he is in its sight when it faces him. Stood in its pause at 1562,460 with its back to him (the pause
                // left counted as 30 frames and more), it turned 6 frames into the hop and shot him off the ledge, and the hop
                // was banned for the visit: 6 deaths in the lobby and Mudokons #23007 #23008 #23018 given up (c48 seed 2, fe/d4))
                const bool under = std::abs(slig.mY - here.mY) > 10;
                wait = wait || SligBackFor(slig, here.mX) < (under ? 60 : 40) || (under && slig.mMotion != 2);
                continue;
            }
            if (bot.IsAe() && bot.SavesMudokons() && first.mKind == EdgeKind::eRunJump && !toHoist)
            {
                wait = wait || std::abs(slig.mX - here.mX) < 40 || SligBackFor(slig, here.mX) < 60;
                continue;
            }
            wait = wait || (toHoist || first.mKind == EdgeKind::eRunJump ? !away : !back || ahead);
            // (AE, saving Mudokons: and one behind him that walks away, only if it is not at its beat's end and back
            // before he is in the next shadow along the way: a walk at about 2 a frame against its 2.4 and a turn.
            // FeeCo's path 1, Secret 18's way out: off from 2587 left behind the Slig walking right at 2592, it turned
            // at 2612 and shot him at 2503, a cell short of the middle box's shadow.)
            // (the beat as the game has it, or as it was seen walked: a Slig with no zone rect of its own, as the boom machine room's, has only
            // the second. Barracks path 1: Slig#13005 walking 87..187 let him out of the shadow of 112 whenever its back was turned.)
            SligAt timed = slig;
            s32 beatLo = 0;
            s32 beatHi = 0;
            if (bot.BeatOf(slig, beatLo, beatHi))
            {
                timed.mBeatMin = beatLo;
                timed.mBeatMax = beatHi;
            }
            if (bot.SavesMudokons() && !wait && back && !ahead && !toHoist && first.mKind == EdgeKind::eWalk && timed.mBeatMax > timed.mBeatMin)
            {
                // (the cover on his way: the next shadow of the floor, or the foot of a hoist that takes him off it. Barracks
                // path 1's boom machine room: the Slig walking 87..187 left his shadow at 112 only by the 2,000 frame limit.)
                s32 shadeX = -1;
                // (the frames to get there: a steady walk. A roll, hop or jump on the way is heard and is never in time, `noisy`.)
                s32 frames = 57;
                bool noisy = false;
                for (s32 idx : path)
                {
                    const NavEdge& step = nav.Edges()[idx];
                    if (step.mKind == EdgeKind::eHoistUp && nav.Nodes()[step.mFrom].mLine == here.mLine)
                    {
                        shadeX = nav.Nodes()[step.mFrom].mX;
                        break;
                    }
                    const NavNode& stop = nav.Nodes()[step.mTo];
                    if (stop.mLine != here.mLine)
                    {
                        break;
                    }
                    // (a roll, a hop, a jump: heard, and the Slig is round in 12 frames, whatever its timer says: never in time)
                    noisy = noisy || (step.mKind != EdgeKind::eWalk && step.mKind != EdgeKind::eHoistUp);
                    if (stop.mHidden || stop.mHiddenStill)
                    {
                        shadeX = stop.mX;
                        break;
                    }
                }
                wait = shadeX >= 0 && !OutBehindItsBack(timed, here.mX, shadeX, frames, noisy);
                // (and one of his floor that is off his screen now and can come on it facing him before he is in the cover. The
                // Barracks' path 1: the Slig of 287..537 stood at 337 facing left, where it shoots.)
                const s32 camX1 = (here.mX / nav.Input().mCamW) * nav.Input().mCamW;
                for (const SligAt& off : bot.GetWorld().mSligs)
                {
                    SligAt other = off;
                    s32 lo = 0;
                    s32 hi = 0;
                    if (!wait && shadeX >= 0 && !off.mAsleep && !off.mPossessed && off.mSeen && off.mHalf == here.mHalf && std::abs(off.mY - here.mY) <= 10 && nav.CameraOf(off.mX, off.mY - 5) != cam &&
                        bot.BeatOf(off, lo, hi))
                    {
                        other.mBeatMin = lo;
                        other.mBeatMax = hi;
                        wait = ComesBackBefore(other, here.mX, camX1, camX1 + nav.Input().mCamW, frames);
                    }
                }
                if (!wait && shadeX >= 0)
                {
                    bot.Log("out behind the Slig at " + std::to_string(slig.mX) + (slig.mFacingLeft ? " L" : " R") + " m" + std::to_string(slig.mMotion) + " (its back for " + std::to_string(SligBackFor(timed, here.mX)) + " frames; beat " + std::to_string(timed.mBeatMin) + ".." + std::to_string(timed.mBeatMax) + ", pauses " + std::to_string(slig.mPauseLeft) + "/" + std::to_string(slig.mPauseRight) + "): the cover at " + std::to_string(shadeX) + " is " + std::to_string(frames) + " frames off");
                }
            }
        }
        // (AE, saving them all, the Brewery: Sligs that turn where they stand, on his floor or the floors just under it on his
        // screen: out only as each has its back to him for long enough by its own timer (Slig::PauseALittle: Brain_15_Idle
        // turns it when field_120_timer runs out, IdleFramesLeft), not by its back alone. Zulag 4, the shadow of 2037,309:
        // the Sligs at 2206,308 (pauses 80..100) and 2206,338 (140..150), measured from brewery/19/5. Out as both had their
        // backs turned, with 58 frames into the lower one's pause, he was on the ledge of 2128,339 a hundred frames on as it
        // turned and was shot there, twelve times (smg5); out with 34 frames into it, he was hung there just as it turned
        // (smg2). About 85 frames to be off his floor, 110 to be hung under the ledge.)
        if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && orb && !wait && !owned)
        {
            const s32 scale = here.mHalf ? 2 : 1;
            for (const SligAt& s : bot.GetWorld().mSligs)
            {
                if (s.mAsleep || s.mPossessed || !s.mSeen || s.mHalf != here.mHalf || s.mBeatMax > s.mBeatMin || nav.CameraOf(s.mX, s.mY - 5) != cam || (s.mY - here.mY) * scale < -20 ||
                    (s.mY - here.mY) * scale > 90 || std::abs(s.mX - here.mX) > 400)
                {
                    continue;
                }
                // (nor one seen to walk a beat, walking now: it is not one that turns where it stands, and the rules above
                // have it. A SligAt's own mBeatMin/mBeatMax are never set in AE, so this was every Slig of the screen: Zulag
                // 9's sixth level, the Slig of 512..612 kept him in the shadow at 662 for 6,000 frames, s22/brew/z9_55.)
                s32 lo = 0;
                s32 hi = 0;
                if (s.mMotion == 2 && bot.BeatOf(s, lo, hi) && hi > lo)
                {
                    continue;
                }
                const bool back = s.mMotion == 0 && s.mFacingLeft == (s.mX < here.mX);
                const s32 need = std::abs(s.mY - here.mY) * scale <= 20 ? 85 : 110;
                wait = wait || !back || s.mIdleLeftNow < need;
            }
        }
        if (wait)
        {
            if (mShadowWaits++ == 0)
            {
                bot.Log("in the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + ": out when the Sligs of this floor all walk away");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

} // namespace BotAe

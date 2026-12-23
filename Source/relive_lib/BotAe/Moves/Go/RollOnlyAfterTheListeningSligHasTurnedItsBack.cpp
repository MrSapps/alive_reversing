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

#include "Helpers.hpp"

namespace BotAe {

// AE: hidden, where he can only roll: roll two cells just after the Slig has turned its back.
std::optional<TaskStep> GoToTask::RollOnlyAfterTheListeningSligHasTurnedItsBack(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // Hidden, where he can only roll, with a Slig on his level and screen: a Slig that has turned to a noise shoots
    // at what makes one in front of it, hidden or not (Slig's Brain_23_GetAlerted, "Is a mud being noisy"), and a
    // roll is one. So he rolls two cells, no more, just after it has turned its back: it turns to that (some ten
    // frames), finds him still and hidden, and listens out its time. The walkthrough of the Barracks' war room:
    // "Whenever the top Slig turns away, roll forward a couple of spaces, then wait."
    // (one that stands at neither end of its beat long enough for that is not waited on so: the Barracks' path 1,
    // the Slig of the boom machine's floor, waited on for 1,600 frames a time with "too many steps" at the end)
    if (const SligAt* hush = bot.IsAe() && first.mKind == EdgeKind::eRoll && nav.Nodes()[cur].mHidden && !bot.GetWorld().mInvisible ? HushSlig(bot) : nullptr; hush && std::max(hush->mPauseLeft, hush->mPauseRight) >= 55)
    {
        const AbeState& abe = bot.Abe();
        const bool faces = hush->mFacingLeft == (abe.mX < hush->mX);
        // (it stands at the end of its beat that long at least once it has turned to it: the two cells, and the
        // crouch before them, have to be over before that)
        const s32 pause = hush->mFacingLeft ? hush->mPauseLeft : hush->mPauseRight;
        const s32 since = static_cast<s32>(abe.mFrame - mHushSince);
        if (faces || !mHushKnown || since + 35 > pause - 10)
        {
            if (!mHushLogged)
            {
                bot.Log("hidden at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " with the Slig at " + std::to_string(hush->mX) + " on his level: a roll of two cells each time it has just turned its back");
                mHushLogged = true;
            }
            // (turned the way he will go while he waits: the turn is some ten frames, and the Slig of the
            // Barracks' first path is off its screen for under sixty)
            if (abe.mMove == Move::eCrouch && abe.mFacingLeft != first.mLeft)
            {
                return TaskStep::Do(Prim::Wait(2, first.mLeft ? Btn::eLeft : Btn::eRight));
            }
            return TaskStep::Do(Prim::Wait(4));
        }
        std::size_t last = 0;
        if (path.size() > 1 && nav.Edges()[path[1]].mKind == EdgeKind::eRoll && nav.Edges()[path[1]].mLeft == first.mLeft)
        {
            last = 1;
        }
        // (one burst for each time it turns its back)
        mHushKnown = false;
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[last]].mTo].mX, Gait::eRoll));
    }
    // The power to go invisible, and a Fleech near: one awake on his screen, or one on the floor he is on within
    // a screen's width. Chanted for until it takes. (Used no sooner: it lasts 600 frames or so and the way past
    // them is about that long.)
    {
        const World& w = bot.GetWorld();
        const NavNode& from = nav.Nodes()[cur];
        // (the rings of the lock just slapped still on their way to him, and the step at hand wants him unseen:
        // they are waited for here, where it is safe to chant)
        if (w.mInvisComing && !w.mInvisCharge && !w.mInvisible && bot.InvisAtOnce() && mInvisWaits < 120 && !bot.HoldsInvis())
        {
            mInvisWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(2));
        }
        if (w.mInvisCharge && !w.mInvisible && mInvisChants < 30 && !bot.HoldsInvis())
        {
            const s32 scale = from.mHalf ? 2 : 1;
            bool near = false;
            for (const RockAt& f : w.mFleechesAwake)
            {
                near = near || nav.CameraOf(f.mX, f.mY - 5) == nav.CameraOf(from.mX, from.mY - 5);
            }
            for (const RockAt& f : w.mFleechesAsleep)
            {
                near = near || (f.mHalf == from.mHalf && std::abs(f.mY - from.mY) * scale <= 30 && std::abs(f.mX - from.mX) * scale < 320);
            }
            // (kept for a step of the plan that wants him unseen: then, and not for these)
            if (bot.InvisSaved())
            {
                // (or a step sooner with a Fleech awake on his screen: it will not wait)
                bool awake = false;
                for (const RockAt& f : w.mFleechesAwake)
                {
                    awake = awake || (f.mHalf == from.mHalf && nav.CameraOf(f.mX, f.mY - 5) == nav.CameraOf(from.mX, from.mY - 5));
                }
                near = bot.InvisChantNow() || (awake && bot.InvisChantSoon());
                // (as late as can be: where the way goes onto a floor a Scrab can get at him on, only at the
                // last cell before it)
                // (the same before a floor Sligs watch that has no shadow; and no chant on a screen with a
                // security orb, so it is the last cell before that floor whose screen has none. Feeco's path 3:
                // "climb to the upper ledge, then chant to become invisible and start running left".)
                const auto orbAt = [&nav, &w](const NavNode& at)
                {
                    for (const Entity& orb : w.mEntities)
                    {
                        if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5))
                        {
                            return true;
                        }
                    }
                    return false;
                };
                // (a stretch walked in one go is not stopped in for this: with one such cell left, here)
                s32 laterFree = 0;
                bool timedAt = false;
                for (std::size_t i = 0; near && i < path.size(); i++)
                {
                    const NavNode& to = nav.Nodes()[nav.Edges()[path[i]].mTo];
                    // (for a crossing only: a thing used unseen by a Slig has its own timing, ClearSligTask)
                    const bool watched = bot.InvisForCrossing() && Domain::SligWatched(nav, w, to.mX, to.mY, to.mHalf);
                    if (watched || Domain::HuntedAt(nav, w, to.mX, to.mY, to.mHalf))
                    {
                        near = i == 0 || (watched && laterFree <= 1);
                        timedAt = true;
                        break;
                    }
                    laterFree += orbAt(to) ? 0 : 1;
                }
                // (AE, saving them all: for a crossing with no such floor on the way to it, not until it is a few cells off:
                // the power of a tomb's lock is short. The Mudomo vault's path 12: the lock of 612,1160 gives 200 frames, chanted
                // for by it, the hoist up to the floor of 1120 by the Paramite of 887 was some 320 frames on; the power all but
                // gone there, the door of 787 to path 15 had no plan, and he went back to the lock for it forty times over.)
                if (near && !timedAt && !awake && bot.IsAe() && bot.SavesMudokons() && bot.InvisForCrossing() && path.size() > 1)
                {
                    s32 before = 0;
                    for (std::size_t i = 0; i + 1 < path.size(); i++)
                    {
                        const EdgeKind kind = nav.Edges()[path[i]].mKind;
                        before += kind == EdgeKind::eWalk || kind == EdgeKind::eRoll ? 1 : 4;
                    }
                    near = before <= kInvisCrossLead;
                }
                // (where every cell on the way to that floor is on an orb's screen it is here all the same, at the
                // last cell: the power takes on the chant's first frame and the orb's zap, 20 frames on, knocks him
                // back and no more (Abe.cpp, SecurityOrb.cpp). FeeCo's Executive Offices: "Slap it, turn invisible
                // and drop to the bottom level", lock and orb on one screen. Not chanted, he dropped among the
                // Sligs as he was.)
                near = near && !(bot.InvisForCrossing() && orbAt(from) && laterFree > 0);
            }
            // And whatever the plan says: about to step onto a floor a Scrab can get at him on, from one it cannot
            {
                const NavNode& to = nav.Nodes()[first.mTo];
                // (not on a stretch timed against the Scrab's beat with the power kept for something else)
                near = near || (!(bot.InvisSaved() && bot.KeepsTo()) && Domain::HuntedAt(nav, w, to.mX, to.mY, to.mHalf) && !Domain::HuntedAt(nav, w, from.mX, from.mY, from.mHalf));
            }
            // And with the power kept for nothing: onto the floor of any Scrab that is about, one that waits
            // before it strikes as well (the walkthrough's fifth Mudanchee vault: "climb back up to the Scrab's
            // level once again, turn invisible and run to the door")
            // (not on a stretch timed against its beat: that one does without)
            bool scrabFloor = false;
            if (!near && !bot.InvisSaved() && !bot.KeepsTo())
            {
                const std::vector<char> hot = ScrabWaryTask::Hot(bot);
                scrabFloor = hot[first.mTo] && !hot[cur];
                near = scrabFloor;
            }
            if (near && !abe.Settled())
            {
                // (still moving from what went before, a landing with the way on held: stopped for it first)
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            // Kept for a thing a Scrab stands at: not yet (a slap would land on the Scrab, and the power runs out
            // while he waits by it). From out of its reach he waits for it to go.
            if (near && bot.InvisSaved() && bot.UnseenUse() != 0 && !Domain::ScrabReaches(nav, w, from.mX, from.mY, from.mHalf, false))
            {
                const Entity* thing = w.Find(bot.UnseenUse());
                for (const ScrabAt& scrab : w.mScrabs)
                {
                    if (thing && !scrab.mPossessed && scrab.mHalf == thing->mHalf && std::abs(scrab.mY - thing->mY2) * (thing->mHalf ? 2 : 1) <= 30 && std::abs(scrab.mX - thing->CentreX()) * (thing->mHalf ? 2 : 1) <= 90 && mUnseenWaits < 600)
                    {
                        if (mUnseenWaits++ == 0)
                        {
                            bot.Log("a Scrab stands at #" + std::to_string(thing->mId) + ": the chant waits until it has gone");
                        }
                        mSteps--;
                        return TaskStep::Do(Prim::Wait(2));
                    }
                }
            }
            if (near)
            {
                if (mInvisChants++ == 0)
                {
                    bot.Log(bot.InvisSaved() ? "the step that wants him unseen is next: chanting for it" : scrabFloor ? "onto a Scrab's floor with the power to go invisible: chanting for it" : "Fleeches ahead and the power to go invisible: chanting for it");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(20, Btn::eChant));
            }
        }
    }
    // A woken Fleech under the ledge he is about to leave, and another climb ahead of him (hanging from a hoist
    // is where it gets him): not until it has started up after him. It then has to come down again, which is
    // worth a couple of seconds. (Fleech.cpp: it climbs by the hoists, about 25 frames a floor.)
    {
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& down = nav.Nodes()[first.mTo];
        const s32 scale = from.mHalf ? 2 : 1;
        bool climbAhead = false;
        for (std::size_t i = 1; i < path.size(); i++)
        {
            climbAhead = climbAhead || nav.Edges()[path[i]].mKind == EdgeKind::eHoistUp;
        }
        const bool leaves = (first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHop) && (down.mY - from.mY) * scale > 40;
        if (leaves && climbAhead && mLureWaits < 150)
        {
            bool under = false;
            bool coming = false;
            for (const RockAt& f : bot.GetWorld().mFleechesAwake)
            {
                if (f.mHalf != from.mHalf || nav.CameraOf(f.mX, f.mY - 5) != nav.CameraOf(from.mX, from.mY - 5) || std::abs(f.mX - from.mX) * scale > 150)
                {
                    continue;
                }
                // (on the floor below; or off it and on its way up, or up already)
                under = under || f.mY >= down.mY - 5;
                coming = coming || f.mY < down.mY - 25 / scale;
            }
            // (not with a crowd of them about: the Mudomo trial, where four are let loose behind him and three more
            // wake under the ledge. There is only going on.)
            s32 crowd = 0;
            for (const RockAt& f : bot.GetWorld().mFleechesAwake)
            {
                crowd += f.mHalf == from.mHalf && std::abs(f.mX - from.mX) * scale < 500 ? 1 : 0;
            }
            if (under && !coming && crowd <= 2)
            {
                if (mLureWaits++ == 0)
                {
                    bot.Log("a Fleech awake under this ledge: waiting for it to start up before leaving");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // A Slog awake under the ledge he is about to leave: it leaps up at him, 24 frames at a time in which it does
    // nothing else, and he is down and at a run in as many. So he faces the way he goes and leaves as it leaps.
    // (Slog.cpp: under him it leaps or looks up by turns; once he is within 50 pixels of its floor it comes for him
    // at once if it stands idle. Measured in the Mudanchee trial: left as it stood, it had him as he landed.)
    {
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& down = nav.Nodes()[first.mTo];
        const s32 scale = from.mHalf ? 2 : 1;
        const bool leaves = (first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHop) && (down.mY - from.mY) * scale > 40;
        const SlogAt* under = nullptr;
        for (const SlogAt& slog : bot.GetWorld().mSlogs)
        {
            // (not in flight from another: that run is not stopped for this one)
            if (leaves && !mHurry && !DrivenOn(bot, cur) && (mSlogWaits > 0 || abe.Settled()) && !slog.mAsleep && !bot.GetWorld().SlogFed(slog) && from.mHalf == abe.mHalfScale && std::abs(slog.mY - down.mY) * scale <= 30 && std::abs(slog.mX - from.mX) * scale <= 80 && std::abs(slog.mX - down.mX) * scale <= 200)
            {
                under = &slog;
            }
        }
        // (two or more of them: there is no leaving as one leaps. A while here, where the ones level with him over
        // a pit come for him and fall in, and then the plan again: by then the way over the pit may be free. The
        // brewery's fourth Zulag, back at 1587,620 from its Sloggies with one still on the ledge over the pit:
        // the jump to that ledge was barred, the pit was the way left, and he went down to five of them.)
        if (under && nav.Input().mIsAe && !mHurry)
        {
            s32 pack = 0;
            for (const SlogAt& slog : bot.GetWorld().mSlogs)
            {
                // (not ones shut in: Bonewerkz' Executive Office, three behind the slam door at 451,200 by where he
                // comes down)
                // (ones that are after him: one that stirs in its sleep is up for a frame or two and is none.
                // Bonewerkz' first boiler in the run from the Mines: two of its three were up for a moment as he
                // came to the ledge, he did not go down, and the wheels were turned in an order that ends under
                // the crate of 1675.)
                pack += !slog.mAsleep && slog.mChasing && !bot.GetWorld().SlogFed(slog) && std::abs(slog.mY - under->mY) <= 30 && std::abs(slog.mX - under->mX) < 700 && !Domain::WallBetween(nav, slog.mX, down.mX, down.mY, down.mHalf) &&
                                !Domain::GateBetween(nav, bot.GetWorld(), slog.mX, down.mX, down.mY, down.mHalf)
                            ? 1
                            : 0;
            }
            // (unless they are all under the ledge, facing from the way he goes, and all just up in a leap: down
            // and away as they come down, and they are 24 frames turning before they come after him. Zulag 8's
            // second pen: its two Slogs leap side by side under the ledge of 1187,620, the floor they are on is
            // the way on, and the cell beside the ledge keeps him from going over them. 20 frames a leap,
            // measured, and as long to be down and off at a run.)
            const bool goesLeft = down.mX < from.mX;
            const std::vector<SlogAt>& slogs = bot.GetWorld().mSlogs;
            // (one already in a leap when first seen: how far into it is not known, so not taken for one just up)
            const bool fresh = mLeapAge.size() != slogs.size();
            if (fresh)
            {
                mLeapAge.assign(slogs.size(), -1);
            }
            bool allUp = pack >= 2;
            // (AE, saving them, in the Brewery: all of them 1 frame into it at most. He is 18 frames down from the walk
            // off, as long as a leap: one 3 frames into its leap as he went was down 2 frames before him, turned in 11
            // and had him 67 on (Zulag 8, s22/brew/z8t); with both 0 and 1 into theirs they turned as he landed and he
            // was 80 on, out of their reach.)
            const s32 leapAgeMax = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery ? 1 : 4;
            for (std::size_t i = 0; i < slogs.size(); i++)
            {
                const SlogAt& slog = slogs[i];
                // (Motion_19_JumpUpwards)
                mLeapAge[i] = slog.mMotion != 19 ? -1 : fresh ? 100 : mLeapAge[i] + 1;
                const bool inPack = !slog.mAsleep && slog.mChasing && !bot.GetWorld().SlogFed(slog) && std::abs(slog.mY - under->mY) <= 30 && std::abs(slog.mX - under->mX) < 700 &&
                                    !Domain::WallBetween(nav, slog.mX, down.mX, down.mY, down.mHalf) && !Domain::GateBetween(nav, bot.GetWorld(), slog.mX, down.mX, down.mY, down.mHalf);
                if (inPack)
                {
                    const bool behind = goesLeft ? slog.mX >= from.mX - 10 * scale : slog.mX <= from.mX + 10 * scale;
                    allUp = allUp && behind && slog.mFacesLeft != goesLeft && mLeapAge[i] >= 0 && mLeapAge[i] <= leapAgeMax;
                }
            }
            if (pack >= 2 && !(allUp && abe.Settled() && abe.mFacingLeft == goesLeft))
            {
                if (mSlogWaits++ == 0)
                {
                    bot.Log(std::to_string(pack) + " Slogs awake under this ledge: leaving as they all leap up, facing away");
                }
                if (mSlogWaits > 900)
                {
                    return TaskStep::Failed("Slogs awake on the floor under the ledge");
                }
                mSteps--;
                if (abe.Settled() && abe.mFacingLeft != goesLeft)
                {
                    return TaskStep::Do(Prim::Wait(1, goesLeft ? Btn::eLeft : Btn::eRight));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (pack >= 2)
            {
                bot.Log("off the ledge as the Slogs under it leap up");
                under = nullptr;
            }
        }
        if (under && mSlogWaits < 400)
        {
            // (Motion_19_JumpUpwards)
            const bool up = under->mMotion == 19;
            const bool begins = up && !mSlogUp;
            mSlogUp = up;
            if (mSlogWaits++ == 0)
            {
                bot.Log("a Slog awake under this ledge: leaving as it leaps up");
                // (not on the leap it is in the middle of)
                mSlogUp = true;
            }
            if (first.mKind == EdgeKind::eHop && abe.Settled() && abe.mFacingLeft != first.mLeft)
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(1, first.mLeft ? Btn::eLeft : Btn::eRight));
            }
            if (!begins || !abe.Settled())
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

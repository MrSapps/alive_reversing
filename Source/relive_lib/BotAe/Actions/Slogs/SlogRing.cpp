#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "SlogRing.hpp"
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

SlogRingTask::~SlogRingTask() = default;

bool SlogRingTask::PennedBehind(const NavInput& in, const World& world, const NavFeature& f, s32 slogX, s32 underX, s32 underY, bool underHalf, bool cycles, s32 since)
{
    return f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mY1 <= underY + 4 && f.mY2 >= underY - 40 && (f.mX1 + f.mX2) / 2 > std::min(slogX, underX) &&
           (f.mX1 + f.mX2) / 2 < std::max(slogX, underX) && !Domain::FloorOpen(in, world, f.mX1 - 2, f.mX2 + 2, underY + 4, underHalf) && !cycles && since >= 600;
}

TaskStep SlogRingTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* ring = world.Find(mRing);
    if (!ring || mAt < 0)
    {
        return TaskStep::Failed("no such entity");
    }
    if ((mFrames += 1) > 6000)
    {
        return TaskStep::Failed("the Slogs did not go down");
    }
    const NavNode& under = nav.Nodes()[mAt];
    const s32 cam = nav.CameraOf(under.mX, under.mY - 5);
    // The ring pulled: under way, then a while for them to go down
    if (mUse)
    {
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        mAfter = 40;
    }
    std::vector<const SlogAt*> slogs;
    for (const SlogAt& s : world.mSlogs)
    {
        // (not one penned in behind a door that stays shut: the big Slog in its pen two doors off, at 1022 behind
        // the door at 1062, was "out after him again" each time he got over the floor beyond the other door. Zulag 5.)
        bool penned = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            s32 since = 0;
            const bool cycles = bot.SwitchCycles(f.mSwitch, &since);
            penned = penned || (bot.IsAe() && bot.SavesMudokons() && SlogRingTask::PennedBehind(nav.Input(), world, f, s.mX, under.mX, under.mY, under.mHalf, cycles, since));
        }
        if (std::abs(s.mY - under.mY) <= 30 && std::abs(s.mX - under.mX) <= 600 && !penned)
        {
            slogs.push_back(&s);
        }
    }
    // (when the nearest began eating, as it is: a Slog eats a while, then turns and runs at him)
    {
        const SlogAt* eater = nullptr;
        for (const SlogAt* s : slogs)
        {
            eater = !eater || std::abs(s->mX - under.mX) < std::abs(eater->mX - under.mX) ? s : eater;
        }
        const bool eating = eater && bot.IsAe() && eater->mMotion == 20;
        if (eating && mEatFrom == 0)
        {
            mEatFrom = static_cast<s32>(bot.Abe().mFrame);
        }
        if (!eating && mEatFrom != 0)
        {
            mEatFrom = 0;
        }
    }
    // (the ones seen near the ring while at this: what is gone at the end is those. The big Slog in its pen, on the
    // screen next door, was taken for one of the Sloggies.)
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlog && !e.mGone && e.mLive && std::abs(e.mLiveY - under.mY) <= 30 && std::abs(e.mLiveX - under.mX) <= 200)
        {
            mSeenIds.insert(e.mId);
        }
    }
    // (the danger of their floor let for the way down to the ring and the wait there)
    // (the switch the ways down onto it wait on)
    s32 danger = 0;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& to = nav.Nodes()[e.mTo];
        s32 sw = 0;
        s32 value = 0;
        if (std::abs(to.mY - under.mY) <= 5 && std::abs(to.mX - under.mX) <= 50 && nav.Condition(e, &sw, &value) && sw > 1 && world.Switch(sw) != value)
        {
            danger = sw;
        }
    }
    // (none seen counts only with him on the ring's screen: off it they are not loaded)
    const bool here = nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == cam;
    mSeenAny = mSeenAny || !slogs.empty();
    // (one that has not been seen yet is fetched: over its floor to where it is, until it sees him and follows.
    // "Go right across the top. The Slog will chase you.")
    if (!mSeenAny)
    {
        // (only for one that starts away from the ring: those by it are seen as he comes to its screen)
        s32 slogX = 0;
        bool nearOne = false;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && world.mFleechKilled.count(e.mId) == 0 && std::abs(e.mY2 - under.mY) <= 40 && std::abs(e.CentreX() - under.mX) <= 600)
            {
                nearOne = nearOne || std::abs(e.CentreX() - under.mX) <= 200;
                slogX = e.mLive && e.mLiveX != 0 ? e.mLiveX : e.CentreX();
            }
        }
        if (slogX == 0)
        {
            return TaskStep::Failed("no Slog for the ring");
        }
        mSeenAny = nearOne;
    }
    if (!mSeenAny)
    {
        s32 slogX = 0;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && world.mFleechKilled.count(e.mId) == 0 && std::abs(e.mY2 - under.mY) <= 40 && std::abs(e.CentreX() - under.mX) <= 600)
            {
                slogX = e.mLive && e.mLiveX != 0 ? e.mLiveX : e.CentreX();
            }
        }
        if (!mGo)
        {
            const s32 uy = under.mY;
            mGo = std::make_unique<GoToTask>("over the floor to the Slog", [&bot, slogX, uy](s32 n)
                                             {
                                                 const NavNode& node = bot.Nav().Nodes()[n];
                                                 return node.mY <= uy - 60 && node.mY >= uy - 160 && std::abs(node.mX - slogX) <= 300 &&
                                                        bot.Nav().CameraOf(node.mX, node.mY - 5) == bot.Nav().CameraOf(slogX, uy - 5);
                                             });
        }
        TaskStep go;
        if (!RunGo(mGo, bot, lastFailed, go))
        {
            return go;
        }
        mGo.reset();
        if (go.mKind == TaskStep::Kind::eFailed)
        {
            return go;
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (slogs.empty() && here)
    {
        if ((mGone += 1) > 40)
        {
            bot.Log("the Slogs under PullRing#" + std::to_string(mRing) + " are gone");
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlog && !e.mGone && mSeenIds.count(e.mId) != 0)
                {
                    bot.FleechKilled(e.mId);
                }
            }
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    mGone = 0;
    if (mAfter > 0)
    {
        mAfter--;
        if (danger > 1)
        {
            bot.LetDanger(danger, bot.Abe().mFrame + 3);
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    // With bones: from the floor over the ring, one tossed beyond a trap door as a Slog is near, then down to the
    // ring, pulled as it comes back over that door from its meal. ("From the center upper platform, toss down a
    // bone, then climb down and get under the pull ring. When the Slog is finishing his meal and starts to run
    // back towards you, pull the ring to send him crashing down.")
    // (the bone tossed just now, before a replan that began this task anew: down to the ring)
    if (mPhase == 0 && mByBone && bot.RingBoneRecent(mRing))
    {
        mPhase = 3;
    }
    // (one in hand is no longer counted among them)
    if (mPhase == 0 && mByBone && (world.mRocks > 0 || mBoneInHand) && !world.ThrowablesAreMeat() && mBoneTries < 3)
    {
        const SlogAt* nearest = nullptr;
        for (const SlogAt* sl : slogs)
        {
            nearest = !nearest || std::abs(sl->mX - under.mX) < std::abs(nearest->mX - under.mX) ? sl : nearest;
        }
        // (beyond the trap door on the side away from where it is, or the right one)
        const NavFeature* far = nullptr;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            if (nearest && door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring->mSwitch && door.mHalf == under.mHalf && std::abs(door.mY1 - under.mY) < 40 &&
                (!far || ((door.mX1 + door.mX2) / 2 - under.mX) * (nearest->mX - under.mX) < 0))
            {
                far = &door;
            }
        }
        const bool right = far && (far->mX1 + far->mX2) / 2 > under.mX;
        // (onto the door or past it: one that eats it on the door is dropped as it eats, or as it comes back over it)
        s32 x1 = far ? (right ? far->mX1 + 5 : far->mX1 - 100) : 0;
        s32 x2 = far ? (right ? far->mX2 + 100 : far->mX2 - 5) : 0;
        // (short of a slam door past it: beyond one that is shut, or shuts, the Slog does not get to it. Zulag 5:
        // to 1448, past the door at 1425 that the ledge Mudokon keeps turning over, and the Slog sat at 1209)
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (far && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40)
            {
                x2 = right && f.mX1 > far->mX2 ? std::min(x2, f.mX1 - 10) : x2;
                x1 = !right && f.mX2 < far->mX1 ? std::max(x1, f.mX2 + 10) : x1;
            }
        }
        // (from the floor over the ring: the cell nearest it that has a throw there, else the nearest. Zulag 5: from
        // 1312,360 down, onto the door at 1339; nothing from 1287 came down short of the slam door)
        s32 over = -1;
        bool overThrows = false;
        u32 aim = 0;
        s32 frames = 0;
        s32 downX = 0;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf != under.mHalf || node.mHazard || node.mY > under.mY - 60 || node.mY < under.mY - 160 || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mX - under.mX) > 60)
            {
                continue;
            }
            u32 a = 0;
            s32 f = 0;
            s32 dx = 0;
            const bool throws = far && Domain::BoneThrow(nav, static_cast<s32>(n), x1, x2, under.mY, a, f, &dx);
            if (over < 0 || (throws && !overThrows) || (throws == overThrows && std::abs(node.mX - under.mX) < std::abs(nav.Nodes()[over].mX - under.mX)))
            {
                over = static_cast<s32>(n);
                overThrows = throws;
                aim = a;
                frames = f;
                downX = dx;
            }
        }
        if (over >= 0 && bot.AbeNode() != over && !mBoneInHand)
        {
            if (!mGo || mGoTo != over)
            {
                mGo = GoToNode(over);
                mGoTo = over;
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            mGo.reset();
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (over >= 0 && nearest && (std::abs(nearest->mX - under.mX) <= 160 || mBoneInHand))
        {
            (void) frames;
            if (overThrows)
            {
                const bool left = aim % 2 == 1;
                if (bot.Abe().mFacingLeft != left)
                {
                    return TaskStep::Do(Prim::Face(left));
                }
                if (!mBoneInHand)
                {
                    mBoneInHand = true;
                    bot.Log("a bone over the trap door of PullRing#" + std::to_string(mRing) + " to " + std::to_string(downX) + ", the Slog at " + std::to_string(nearest->mX));
                    return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
                }
                mBoneInHand = false;
                mBoneTries++;
                // (and down to the ring once it is past it, at the bone: going down as it ran under him to it, he
                // came down in its way. Zulag 5, the Slog at 1203 and the bone to 1381.)
                mPhase = 4;
                mTossRight = right;
                mTossFrame = static_cast<s32>(bot.Abe().mFrame);
                bot.NoteRingBone(mRing);
                mGo.reset();
                return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(static_cast<ThrowSpot::Kind>((aim & 255) / 2), left)));
            }
        }
        if (over >= 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    if (mPhase == 4)
    {
        bool past = !slogs.empty();
        for (const SlogAt* sl : slogs)
        {
            past = past && (mTossRight ? sl->mX > under.mX + 40 : sl->mX < under.mX - 40);
        }
        if (past || static_cast<s32>(bot.Abe().mFrame) - mTossFrame > 240)
        {
            bot.Log(past ? "the Slog is past the ring, at the bone: down to it" : "no Slog went past the ring for the bone: down to it");
            mPhase = 3;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 0)
    {
        // Shut away: each one well off the ring with something solid between
        // (past a shut slam door, clear of it: one in its doorway as it shuts is still on the ring's side. Zulag 5:
        // at 1447 in the door at 1425..1449, it was on the trap door as he got to the ring.)
        bool away = !slogs.empty();
        for (const SlogAt* s : slogs)
        {
            bool past = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && !Domain::FloorOpen(nav.Input(), world, f.mX1 - 2, f.mX2 + 2, under.mY + 4, under.mHalf))
                {
                    past = past || (s->mX > under.mX ? s->mX > f.mX2 + 10 && f.mX1 > under.mX : s->mX < f.mX1 - 10 && f.mX2 < under.mX);
                }
            }
            away = away && past && std::abs(s->mX - under.mX) >= 120;
        }
        // (and a slam door between that keeps turning over has only just shut: the way down to the ring takes a
        // while. Zulag 5: the Mudokon at lever 139 opens it again and again, and set off when it was shut, he found
        // them on the trap door as he got to the ring.)
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            s32 since = 0;
            if (away && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && bot.SwitchCycles(f.mSwitch, &since))
            {
                for (const SlogAt* sl : slogs)
                {
                    const bool between = (f.mX1 + f.mX2) / 2 > std::min(sl->mX, under.mX) && (f.mX1 + f.mX2) / 2 < std::max(sl->mX, under.mX);
                    away = away && (!between || since <= 6);
                }
            }
        }
        if (away)
        {
            bot.Log("the Slogs under PullRing#" + std::to_string(mRing) + " are shut away from it: to the ring");
            mPhase = 1;
            mGo.reset();
            return TaskStep::Do(Prim::Wait(1));
        }
        // Else over their floor, at the far end of the ring's screen, for them to come out after him
        if (mGoal < 0)
        {
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf == under.mHalf && !node.mHazard && node.mY <= under.mY - 60 && node.mY >= under.mY - 160 && nav.CameraOf(node.mX, node.mY - 5) == cam &&
                    (mGoal < 0 || std::abs(node.mX - under.mX) > std::abs(nav.Nodes()[mGoal].mX - under.mX)))
                {
                    mGoal = static_cast<s32>(n);
                }
            }
            if (mGoal < 0)
            {
                return TaskStep::Failed("no floor over the Slogs");
            }
            bot.Log("the Slogs under PullRing#" + std::to_string(mRing) + ": over their floor at " + std::to_string(nav.Nodes()[mGoal].mX) + "," + std::to_string(nav.Nodes()[mGoal].mY) + " for them to come out after him");
        }
        if (bot.AbeNode() != mGoal)
        {
            if (!mGo)
            {
                mGo = GoToNode(mGoal);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            mGo.reset();
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (danger > 1)
    {
        bot.LetDanger(danger, bot.Abe().mFrame + 3);
    }
    // (first to the floor over the ring, nearest it, and from there down to it only as a slam door between them
    // and the ring that keeps turning over has just shut again: the way down from the far end took longer than it
    // stays shut)
    if (mPhase == 1)
    {
        // (over the floor on the Slogs' side, beyond the slam door that shuts them away and as near it as can be:
        // they follow him along under him, and over the ring itself they come back in under him as it opens. Short
        // of the door, at 1412,360 by the door at 1425, they were in its doorway as it shut, on his side of it. From
        // 1462 it is a run off the end of that floor to the ring.)
        s32 doorX = 0;
        s32 doorFar = 0;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && !slogs.empty() &&
                (f.mX1 + f.mX2) / 2 > std::min(slogs[0]->mX, under.mX) && (f.mX1 + f.mX2) / 2 < std::max(slogs[0]->mX, under.mX))
            {
                doorX = slogs[0]->mX > under.mX ? f.mX1 : f.mX2;
                doorFar = slogs[0]->mX > under.mX ? f.mX2 : f.mX1;
            }
        }
        // (chosen once: following him along their side they come into the doorway, and it is between no more)
        s32 over = mOver;
        for (std::size_t n = 0; mOver < 0 && n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            const bool beyond = doorX != 0 && (node.mX - under.mX) * (doorX - under.mX) > 0 && std::abs(node.mX - under.mX) > std::abs(doorFar - under.mX) + 6;
            if (node.mHalf == under.mHalf && !node.mHazard && node.mY <= under.mY - 60 && node.mY >= under.mY - 160 && nav.CameraOf(node.mX, node.mY - 5) == cam && (doorX == 0 || beyond) &&
                (over < 0 || std::abs(node.mX - under.mX) < std::abs(nav.Nodes()[over].mX - under.mX)))
            {
                over = static_cast<s32>(n);
            }
        }
        mDoorX = mOver < 0 ? doorX : mDoorX;
        mOver = over;
        if (over >= 0 && bot.AbeNode() != over && bot.Abe().mY < under.mY - 40)
        {
            if (!mGo)
            {
                mGo = GoToNode(over);
                mGo->SetHurry(true);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            mGo.reset();
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
        }
        if (over >= 0 && bot.AbeNode() == over)
        {
            bool fresh = true;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                s32 since = 0;
                if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == under.mHalf && f.mY1 <= under.mY + 4 && f.mY2 >= under.mY - 40 && mDoorX >= f.mX1 && mDoorX <= f.mX2)
                {
                    const bool cycles = bot.SwitchCycles(f.mSwitch, &since);
                    const bool shut = !Domain::FloorOpen(nav.Input(), world, f.mX1 - 2, f.mX2 + 2, under.mY + 4, under.mHalf);
                    // (one that has turned over at all lately is gone down on as it has just shut: two turns are
                    // not "cycling" yet, and gone down on 32 frames into its 53 shut, he was too late)
                    fresh = fresh && shut && ((!cycles && since >= 600) || since <= 8);
                }
            }
            bool still = true;
            // (and beyond the door that shuts them away: at 1420 by the door at 1425..1449 as it shut, they were
            // on his side of it)
            for (const SlogAt* sl : slogs)
            {
                still = still && std::abs(sl->mX - under.mX) >= 120 && (mDoorX == 0 || (sl->mX - mDoorX) * (mDoorX - under.mX) > 0);
            }
            if (!still)
            {
                bot.Log("the Slogs under PullRing#" + std::to_string(mRing) + " came back: out after him again");
                mPhase = 0;
                mOver = -1;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!fresh)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("the slam door between has just shut: down to the ring");
            mPhase = 3;
        }
        else if (over < 0)
        {
            mPhase = 3;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 3)
    {
        // (along the ring's floor at a run: walked across the trap door from where he came down, he was at the ring
        // as the big Slog was already on its way)
        // (or a cell of the floor beyond its trap doors with nothing shut between: the door is run over, shut)
        const NavNode* on = bot.AbeNode() >= 0 ? &nav.Nodes()[bot.AbeNode()] : nullptr;
        const bool onFloor = on && on->mHalf == under.mHalf && (on->mLine == under.mLine || (std::abs(on->mY - under.mY) <= 5 && Domain::FloorOpen(nav.Input(), world, on->mX, under.mX, under.mY + 4, under.mHalf)));
        if (bot.AbeNode() != mAt && onFloor && std::abs(bot.Abe().mX - under.mX) > 6)
        {
            // (a stretch of four cells or six from a stand is run and slid to a stop: shorter, the pilot walks it)
            Prim run = Prim::MoveTo(under.mX, Gait::eRun);
            const s32 cells = std::abs(under.mX - bot.Abe().mX) / NavGraph::GridStep(under.mHalf);
            run.mSlide = bot.Abe().mMove == Move::eIdle && bot.Abe().Settled() && cells >= 4 && cells <= 8 && cells % 2 == 0;
            return TaskStep::Do(run);
        }
        if (bot.AbeNode() != mAt)
        {
            // (down onto the ring's floor first, the nearest cell of it, and the rest of the way at a run)
            // (straight down onto that floor where a fall from here comes down on it: quicker than the hop and the
            // hoist. Zulag 5: from 1412,360 that was 73 frames, and the slam door the Mudokon turns over is shut
            // for 53; off the end to 1387 and a run is some 45.)
            if (!mGo && bot.AbeNode() >= 0)
            {
                for (const NavEdge& e : nav.Edges())
                {
                    const NavNode& to = nav.Nodes()[e.mTo];
                    // (at a run, off the end and on along the floor as he lands)
                    const NavNode& here = nav.Nodes()[bot.AbeNode()];
                    const NavNode& edgeFrom = nav.Nodes()[e.mFrom];
                    const bool ahead = edgeFrom.mLine == here.mLine && (edgeFrom.mX - here.mX) * (under.mX - here.mX) >= 0 && std::abs(edgeFrom.mX - here.mX) <= 100;
                    if (ahead && e.mKind == EdgeKind::eFall && !e.mHung && e.mWell < 0 && to.mHalf == under.mHalf && std::abs(to.mY - under.mY) <= 5 && std::abs(to.mX - under.mX) <= 150 &&
                        (to.mX - under.mX) * (to.mX - nav.Nodes()[e.mFrom].mX) < 0 && Domain::FloorOpen(nav.Input(), world, to.mX, under.mX, under.mY + 4, under.mHalf))
                    {
                        Prim off = Prim::WalkOff(to.mX < nav.Nodes()[e.mFrom].mX);
                        off.mRunOff = 1;
                        return TaskStep::Do(off);
                    }
                }
            }
            if (!mGo)
            {
                // (its own stretch of floor, between the trap doors: not beyond a slam door)
                const s32 at = mAt;
                const s32 line = under.mLine;
                mGo = std::make_unique<GoToTask>("down to the ring's floor", [&bot, at, line](s32 n)
                                                 {
                                                     return n == at || bot.Nav().Nodes()[n].mLine == line;
                                                 });
                mGo->SetHurry(true);
            }
            TaskStep go;
            if (!RunGo(mGo, bot, lastFailed, go))
            {
                return go;
            }
            mGo.reset();
            if (go.mKind == TaskStep::Kind::eFailed)
            {
                return go;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 2;
        mLastX.clear();
    }
    // At the ring: pulled as one of them will be on a trap door by the time it opens (at the pace it runs now)
    const s32 frames = std::max(1, static_cast<s32>(bot.Abe().mFrame) - mLastFrame);
    bool on = false;
    std::vector<s32> xs;
    for (const SlogAt* s : slogs)
    {
        xs.push_back(s->mX);
        s32 last = 0;
        for (const s32 x : mLastX)
        {
            last = last == 0 || std::abs(x - s->mX) < std::abs(last - s->mX) ? x : last;
        }
        const s32 seen10 = last != 0 && std::abs(s->mX - last) < 14 * frames ? (s->mX - last) * 10 / frames : 0;
        // (at the quickest it has been seen to go: its run goes 3 to 9 a frame from one frame of it to the next, and
        // from a stand it speeds up. Timed by the pace of the frame just gone, the Sloggie was through before the
        // door opened. Too soon is no matter: the door is open 20 frames.)
        mTopPace10 = std::max(mTopPace10, std::abs(seen10));
        const s32 pace10 = seen10 > 0 ? mTopPace10 : seen10 < 0 ? -mTopPace10 : 0;
        const s32 then = s->mX + pace10 * mDelay / 10;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            // (a door on its side of him: one on the far side it gets to through him. Zulag 5, the big Slog at 1230
            // on the left door coming at him, timed for the right one: dead)
            const bool itsSide = ((door.mX1 + door.mX2) / 2 - under.mX) * (s->mX - under.mX) > 0;
            // (or one stood on it: at the bone tossed there)
            const bool stood = pace10 == 0 && last != 0 && s->mX >= door.mX1 + 2 && s->mX <= door.mX2 - 2;
            on = on || ((pace10 != 0 || stood) && (itsSide || stood) && door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring->mSwitch && std::abs(door.mY1 - under.mY) < 40 && ((then >= door.mX1 + 2 && then <= door.mX2 - 2) || stood));
        }
    }
    // (ones shut behind a slam door that keeps turning over, between them and him: by when it opens next, at the
    // turns seen, and their run from there at the quickest pace seen. The door at 1437 that Zulag 5's ledge
    // Mudokon turns over is shut 53 frames at a time: on the ring as it opened and pulled as they came, they
    // were through before the trap door opened.)
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        s32 last = 0;
        s32 period = 0;
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || f.mHalf != under.mHalf || f.mY1 > under.mY + 4 || f.mY2 < under.mY - 40 || mTopPace10 <= 0 ||
            Domain::FloorOpen(nav.Input(), world, f.mX1 - 2, f.mX2 + 2, under.mY + 4, under.mHalf) || !bot.SwitchRhythm(f.mSwitch, &last, &period))
        {
            continue;
        }
        const s32 fx = (f.mX1 + f.mX2) / 2;
        for (const SlogAt* s : slogs)
        {
            if ((fx - under.mX) * (s->mX - fx) <= 0)
            {
                continue;
            }
            for (const NavFeature& door : nav.Input().mFeatures)
            {
                if (door.mKind != FeatureKind::eTrapDoor || door.mSwitch != ring->mSwitch || std::abs(door.mY1 - under.mY) >= 40 || (door.mX1 - under.mX) * (fx - under.mX) <= 0)
                {
                    continue;
                }
                const s32 nearEdge = fx > under.mX ? door.mX2 : door.mX1;
                const s32 opensIn = last + period - static_cast<s32>(bot.Abe().mFrame);
                const s32 travel = std::abs(s->mX - nearEdge) * 10 / mTopPace10;
                // (the trap door open from mDelay frames on, for 20: they are on it from travel on, for a few)
                if (opensIn >= 0 && opensIn + travel - mDelay <= 6)
                {
                    on = true;
                }
            }
        }
    }
    // (one eating beyond a trap door, by when it began: it eats some 56 frames, turns, and runs at him 68 frames
    // after it began, over the door some 73 to 77. Open for 20 frames, the door has it when it opens 57 to 76 frames
    // after, which is a pull 33 to 52 frames after at the 24 it takes: 42. Zulag 5's big Slog at the bone tossed
    // over the far door: pulled as it set off, it was through before the door opened.)
    for (const SlogAt* s : slogs)
    {
        bool doorBetween = false;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            doorBetween = doorBetween || (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring->mSwitch && std::abs(door.mY1 - under.mY) < 40 && door.mX1 > std::min(s->mX, under.mX) && door.mX2 < std::max(s->mX, under.mX));
        }
        if (doorBetween && mEatFrom != 0 && s->mMotion == 20 && static_cast<s32>(bot.Abe().mFrame) - mEatFrom >= 66 - mDelay)
        {
            on = true;
        }
    }
    mLastX = xs;
    mLastFrame = static_cast<s32>(bot.Abe().mFrame);
    if (!on || !bot.Abe().Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mPulls > 6)
    {
        return TaskStep::Failed("the trap doors did not take the Slogs");
    }
    bot.Log("a Slog will be on a trap door of PullRing#" + std::to_string(mRing) + " in " + std::to_string(mDelay) + " frames: the ring");
    mUse = std::make_unique<UseTask>(mRing, 1);
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe

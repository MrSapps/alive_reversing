#include <cmath>
#include "../TaskBase.hpp"
#include "BlindEscort.hpp"
#include "../Slogs/FeedSlogs.hpp"
#include "../Items/GetRocks.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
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
#include "../../../MapWrapper.hpp"

namespace BotAe {

BlindEscortTask::~BlindEscortTask() = default;

void BlindEscortTask::ListenFacing(const std::vector<const Entity*>& muds, s32 dir, bool& deaf, bool& ready)
{
    for (const Entity* m : muds)
    {
        deaf = deaf || m->mState / 100 != 4;
        ready = ready && m->mState / 100 == 4 && !m->mLiveMoving && m->mLiveFacingLeft == (dir < 0);
    }
}

// Runs a part of the escort: true while it runs (step its move), false once over (step its end: done, or failed)
template <typename T>
static bool EscortPart(std::unique_ptr<T>& part, Bot& bot, const std::string& lastFailed, TaskStep& step)
{
    if (!part)
    {
        step = TaskStep::Done();
        return false;
    }
    step = part->Next(bot, lastFailed);
    if (step.mKind == TaskStep::Kind::ePrim)
    {
        return true;
    }
    part.reset();
    return false;
}

// A cell on a floor of Slogs: in a Slog's pen, or on a stretch of such a floor free of them (World::mSlogFloors)
static bool OnSlogFloor(const NavGraph& nav, const World& world, s32 n)
{
    const NavNode& node = nav.Nodes()[n];
    for (const Entity& slog : world.mEntities)
    {
        if (slog.mKind == EntityKind::eSlog && !slog.mGone && slog.mHalf == node.mHalf && slog.mInputs[3] > slog.mInputs[2] && std::abs(slog.mInputs[4] - node.mY) <= 5 && node.mX >= slog.mInputs[2] && node.mX <= slog.mInputs[3])
        {
            return true;
        }
    }
    for (const World::SlogFloor& f : world.mSlogFloors)
    {
        if (f.mHalf == node.mHalf && std::abs(f.mFloorY - node.mY) <= 5 && node.mX >= f.mX1 && node.mX <= f.mX2)
        {
            return true;
        }
    }
    return false;
}

bool BlindEscortTask::FindCrossing(Bot& bot, const Entity& lead, Crossing& c, std::string& why) const
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    c = Crossing{};
    why.clear();
    const Entity* portal = world.Find(mPortal);
    const s32 node = Domain::UseNode(nav, lead, nullptr);
    std::vector<s32> way;
    if (!portal || node < 0 || !Domain::BlindWay(nav, world, node, *portal, false, way, true))
    {
        why = "no way for the blind Mudokon to the portal from " + std::to_string(lead.mLiveX) + "," + std::to_string(lead.mLiveY);
        return false;
    }
    std::size_t k = 0;
    while (k < way.size() && !(OnSlogFloor(nav, world, nav.Edges()[way[k]].mTo) && nav.Nodes()[nav.Edges()[way[k]].mFrom].mY < nav.Nodes()[nav.Edges()[way[k]].mTo].mY - 30))
    {
        k++;
    }
    if (k == way.size())
    {
        return false;
    }
    const NavEdge& fall = nav.Edges()[way[k]];
    const NavNode& land = nav.Nodes()[fall.mTo];
    c.mFloors = 0;
    for (std::size_t j = k; j < way.size(); j++)
    {
        const NavEdge& e = nav.Edges()[way[j]];
        c.mFloors += OnSlogFloor(nav, world, e.mTo) && nav.Nodes()[e.mFrom].mY < nav.Nodes()[e.mTo].mY - 30 ? 1 : 0;
    }
    c.mFall = way[k];
    c.mFloorY = land.mY;
    // Where they leave the floor: the first of the way off its line
    // (a lift's platform at the floor's height is a line of its own: walked onto, it is still the floor, and its ride down
    // is the way off. Zulag 7's 1150 at 720 and 1375 at 980.)
    s32 leaveFrom = fall.mTo;
    s32 line = land.mLine;
    for (std::size_t j = k + 1; j < way.size(); j++)
    {
        const NavEdge& e = nav.Edges()[way[j]];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (to.mLine != line && e.mKind != EdgeKind::eLift && to.mLiftStop >= 0 && std::abs(to.mY - land.mY) <= 5)
        {
            line = to.mLine;
        }
        if (to.mLine != line)
        {
            c.mExit = way[j];
            leaveFrom = e.mFrom;
            break;
        }
        leaveFrom = e.mTo;
    }
    const NavNode& leave = nav.Nodes()[leaveFrom];
    c.mDir = leave.mX > land.mX ? 1 : -1;
    // (on a lift out, the far cell of its platform: room behind for the others)
    c.mStop = leaveFrom;
    if (c.mExit >= 0 && nav.Edges()[c.mExit].mKind == EdgeKind::eLift && leave.mLiftStop >= 0)
    {
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& o = nav.Nodes()[n];
            if (o.mLine == leave.mLine && o.mLiftStop == leave.mLiftStop && (o.mX - nav.Nodes()[c.mStop].mX) * c.mDir > 0)
            {
                c.mStop = static_cast<s32>(n);
            }
        }
    }
    // (a lift out that is elsewhere now: they stop at the edge of its shaft, not walk into it. z7b11: the lift of 1625 up at
    // 1420, the two fell 1612,1500 -> 1637,1660)
    if (c.mExit >= 0 && nav.Edges()[c.mExit].mKind == EdgeKind::eLift && leave.mLiftStop >= 0)
    {
        const NavFeature& f = nav.Input().mFeatures[leave.mLiftStop];
        if (!world.LiftAtStop(f.mX1, f.mX2, leave.mY, f.mA != 0))
        {
            for (std::size_t j = k + 1; j < way.size(); j++)
            {
                const NavEdge& e = nav.Edges()[way[j]];
                if (nav.Nodes()[e.mTo].mLiftStop == leave.mLiftStop && nav.Nodes()[e.mFrom].mLiftStop < 0)
                {
                    c.mStop = e.mFrom;
                    c.mLeadOff = true;
                    break;
                }
            }
        }
    }
    const s32 lo = std::min(land.mX, nav.Nodes()[c.mStop].mX);
    const s32 hi = std::max(land.mX, nav.Nodes()[c.mStop].mX);
    // Its slam door between where they land and where they stop, and the ring that works it
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 fx = (f.mX1 + f.mX2) / 2;
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && f.mSwitch > 1 && f.mHalf == land.mHalf && std::abs(f.mY2 - c.mFloorY) <= 30 && fx > lo && fx < hi)
        {
            c.mDoorX = fx;
            c.mDoorSwitch = f.mSwitch;
            c.mDoorStartClosed = f.mStartClosed;
        }
    }
    for (const Entity& e : c.mDoorSwitch > 1 ? world.mEntities : NoneOf<Entity>())
    {
        if ((e.mKind == EntityKind::ePullRing || e.mKind == EntityKind::eLever) && e.mSwitch == c.mDoorSwitch && e.mHalf == land.mHalf)
        {
            c.mRing = e.mId;
        }
    }
    for (const Entity& slog : world.mEntities)
    {
        if (slog.mKind == EntityKind::eSlog && !slog.mGone && slog.mHalf == land.mHalf && std::abs(slog.mInputs[4] - c.mFloorY) <= 5 && slog.mInputs[3] > slog.mInputs[2] && slog.mInputs[3] >= lo && slog.mInputs[2] <= hi)
        {
            c.mSlog = slog.mId;
            c.mPenX1 = slog.mInputs[2];
            c.mPenX2 = slog.mInputs[3];
        }
    }
    if (c.mSlog == 0)
    {
        // (a stretch with no Slog of its own: walked as any floor)
        c.mFall = -1;
        return false;
    }
    if (c.mDoorSwitch <= 1 || c.mRing == 0)
    {
        why = "no slam door with a ring between " + std::to_string(lo) + " and " + std::to_string(hi) + "," + std::to_string(c.mFloorY);
        return false;
    }
    return true;
}

bool BlindEscortTask::Feed(Bot& bot, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 at = bot.AbeNode();
    if (at < 0 || world.mRocks <= 0 || mBones >= 30)
    {
        step = TaskStep::Failed("no bone left to keep the Slogs of " + std::to_string(mCross.mFloorY) + " busy (" + std::to_string(world.mRocks) + " in hand, " + std::to_string(mBones) + " thrown)");
        return false;
    }
    // (the far end of the pen from where they go: the Slog goes there and back, away from them)
    const s32 x1 = mCross.mDir < 0 ? mCross.mPenX2 - 50 : mCross.mPenX1;
    const s32 x2 = mCross.mDir < 0 ? mCross.mPenX2 : mCross.mPenX1 + 50;
    u32 aim = 0;
    s32 frames = 0;
    // (else further that way, off the wall at its end; from up over it anywhere in the pen. z7b8: from 1362,720 on the
    // floor no throw fell in 1300..1449, and he walked past the Slog to the ring with none and was killed)
    const s32 w1 = mCross.mDir < 0 ? mCross.mPenX2 - 120 : mCross.mPenX1 - 150;
    const s32 w2 = mCross.mDir < 0 ? mCross.mPenX2 + 150 : mCross.mPenX1 + 120;
    const bool over = nav.Nodes()[at].mY < mCross.mFloorY - 10;
    if (!Domain::BoneThrow(nav, at, x1, x2, mCross.mFloorY, aim, frames, nullptr, nullptr, false, &world) &&
        !Domain::BoneThrow(nav, at, w1, w2, mCross.mFloorY, aim, frames, nullptr, nullptr, false, &world) &&
        !(over && Domain::BoneThrow(nav, at, mCross.mPenX1, mCross.mPenX2, mCross.mFloorY, aim, frames, nullptr, nullptr, false, &world)))
    {
        step = TaskStep::Failed("no throw from " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + " onto the Slogs' pen of " + std::to_string(mCross.mPenX1) + ".." + std::to_string(mCross.mPenX2));
        return false;
    }
    mBones++;
    mFeed = std::make_unique<FeedSlogsTask>(mCross.mSlog, at, aim);
    return true;
}

TaskStep BlindEscortTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cell = NavGraph::GridStep(false);
    if (mKilledAtStart < 0)
    {
        mKilledAtStart = world.mKilled;
    }
    if (world.mKilled > mKilledAtStart)
    {
        return TaskStep::Failed("a Mudokon died on the way down over the Slogs' floors");
    }
    // (saving them: no save from the first follow me to the task's end, a death there goes back to before the lead, where the
    // action is made with all of them: after five rewinds to a save with the first floor shut it was made with one or two,
    // nec/f_m10)
    if (mFollowing && bot.SavesMudokons())
    {
        bot.HoldCheckpoints(bot.Abe().mFrame + 2);
    }
    // The ones still to be saved, the one furthest on first
    std::vector<const Entity*> muds;
    for (const u32 id : mMuds)
    {
        const Entity* m = world.Find(id);
        if (m && !m->mGone)
        {
            muds.push_back(m);
        }
    }
    if (muds.empty())
    {
        return TaskStep::Done();
    }
    for (const Entity* m : muds)
    {
        if (!m->mLive && ((mPhase >= 7 && mPhase <= 8) || (mPhase >= 15 && mPhase <= 18)))
        {
            return TaskStep::Failed("lost Mudokon#" + std::to_string(m->mId) + " on the Slogs' floor");
        }
    }
    const Entity* lead = muds[0];
    if ((mPhase == 8 || (mPhase >= 15 && mPhase <= 18)) && mCross.mDir != 0)
    {
        for (const Entity* m : muds)
        {
            lead = (m->mLiveX - lead->mLiveX) * mCross.mDir > 0 ? m : lead;
        }
    }
    TaskStep step;
    switch (mPhase)
    {
        case 0: // the next leg
        {
            if (++mLegs > 40)
            {
                return TaskStep::Failed("the blind Mudokons don't get down over the Slogs' floors");
            }
            std::string why;
            if (FindCrossing(bot, *lead, mCross, why))
            {
                // Where they are to stand over the floor: where the lift down to it stops (he talks from its edge, the
                // fall's, so that they walk towards him), else the edge itself
                s32 standAt = nav.Edges()[mCross.mFall].mFrom;
                const s32 node = Domain::UseNode(nav, *lead, nullptr);
                std::vector<s32> way;
                const Entity* portal = world.Find(mPortal);
                if (portal && node >= 0 && Domain::BlindWay(nav, world, node, *portal, false, way, true))
                {
                    for (const s32 idx : way)
                    {
                        const NavEdge& e = nav.Edges()[idx];
                        if (idx == mCross.mFall)
                        {
                            break;
                        }
                        // (a drop onto the lift down to it, where it is now: brought up first, to be walked onto and ridden)
                        const NavNode& to = nav.Nodes()[e.mTo];
                        if (e.mKind == EdgeKind::eFall && to.mLiftStop >= 0 && mLiftUps < 2)
                        {
                            const NavNode& top = nav.Nodes()[e.mFrom];
                            const NavFeature& stop = nav.Input().mFeatures[to.mLiftStop];
                            s32 up = -1;
                            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                            {
                                const NavNode& o = nav.Nodes()[n];
                                if (o.mLiftStop >= 0 && o.mY == top.mY && o.mHalf == top.mHalf && std::abs(o.mX - (stop.mX1 + stop.mX2) / 2) <= cell / 2)
                                {
                                    up = static_cast<s32>(n);
                                }
                            }
                            if (up >= 0)
                            {
                                mLiftUps++;
                                bot.Log("bringing the lift up to " + std::to_string(nav.Nodes()[up].mX) + "," + std::to_string(nav.Nodes()[up].mY) + " for the blind Mudokons to walk onto");
                                mGo = GoToNode(up);
                                mPhase = 13;
                                return Next(bot, lastFailed);
                            }
                        }
                        if (e.mKind == EdgeKind::eLift && nav.Nodes()[e.mTo].mLine == nav.Nodes()[nav.Edges()[mCross.mFall].mFrom].mLine)
                        {
                            standAt = e.mTo;
                        }
                    }
                }
                // (there: on the line of the drop, behind its edge, where he stands to call them on over it)
                const NavNode& edge = nav.Nodes()[nav.Edges()[mCross.mFall].mFrom];
                const NavNode& from = nav.Nodes()[standAt];
                const bool there = node >= 0 && nav.Nodes()[node].mLine == edge.mLine && (edge.mX - nav.Nodes()[node].mX) * mCross.mDir >= 0;
                bot.Log("the blind Mudokons over the Slogs' floor of " + std::to_string(mCross.mFloorY) + ": Slog#" + std::to_string(mCross.mSlog) + "'s pen " + std::to_string(mCross.mPenX1) + ".." + std::to_string(mCross.mPenX2) +
                        ", door of switch " + std::to_string(mCross.mDoorSwitch) + " at " + std::to_string(mCross.mDoorX) + ", ring #" + std::to_string(mCross.mRing) + ", stop at " + std::to_string(nav.Nodes()[mCross.mStop].mX) +
                        (there ? "" : "; led first to " + std::to_string(from.mX) + "," + std::to_string(from.mY)));
                if (!there)
                {
                    mLead = std::make_unique<RescueTask>(lead->mId, mPortal);
                    mLead->LeadTo(standAt);
                    mLead->LeadAll();
                    mPhase = 1;
                    return Next(bot, lastFailed);
                }
                mFloorsLeft = mCross.mFloors;
                mPhase = 2;
                return Next(bot, lastFailed);
            }
            if (!why.empty())
            {
                return TaskStep::Failed(why);
            }
            // Past the last of them: to the portal and through, all of them
            bot.Log("the blind Mudokons are past the Slogs' floors: to BirdPortal#" + std::to_string(mPortal) + " (" + std::to_string(muds.size()) + " of them)");
            mLead = std::make_unique<RescueTask>(lead->mId, mPortal);
            mLead->LeadAll();
            mPhase = 20;
            return Next(bot, lastFailed);
        }

        case 1: // led on to the ledge over the floor
        case 20: // to the portal
        {
            if (EscortPart(mLead, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPhase = 0;
            return Next(bot, lastFailed);
        }

        case 2: // bones enough for the floors left
        {
            // (three a floor: one before he drops, one down there, one more while they walk. An AE sack gives only with none
            // in his hands and none out of them (World::mAeThrowablesOut), so the few left are thrown to this floor's Slog
            // first, eaten, and then the sack. z7b14: 9 from the first sack, some spent before, none left on the floor of 1500.)
            const s32 need = std::min(9, 3 * std::max(1, mFloorsLeft));
            const s32 at = bot.AbeNode();
            const Entity* best = nullptr;
            if (world.mRocks < need && mTopUps < 2)
            {
                std::size_t bestLen = 0;
                std::vector<s32> path;
                for (const Entity& sack : at >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    const s32 use = sack.mKind == EntityKind::eRockSack && sack.mInputs[1] != 2 ? Domain::UseNode(nav, sack, nullptr) : -1;
                    if (use >= 0 && nav.FindPath(at, use, bot.EdgeCostFn(), path) && path.size() <= 12 && (!best || path.size() < bestLen))
                    {
                        bool slogs = false;
                        for (const s32 idx : path)
                        {
                            slogs = slogs || OnSlogFloor(nav, world, nav.Edges()[idx].mTo);
                        }
                        if (!slogs)
                        {
                            best = &sack;
                            bestLen = path.size();
                        }
                    }
                }
            }
            if (!best)
            {
                mPhase = 4;
                mGo = GoToNode(nav.Edges()[mCross.mFall].mFrom);
                return Next(bot, lastFailed);
            }
            mSack = best->mId;
            mWaits = 0;
            if (world.mRocks > 0)
            {
                bot.Log(std::to_string(world.mRocks) + " bones for " + std::to_string(mFloorsLeft) + " floors of Slogs: thrown to Slog#" + std::to_string(mCross.mSlog) + " first, for RockSack#" + std::to_string(mSack) + " to give again");
            }
            mPhase = 21;
            return Next(bot, lastFailed);
        }

        case 21: // the bones in hand thrown down to the Slog, and eaten
        {
            if (EscortPart(mFeed, bot, lastFailed, step))
            {
                return step;
            }
            if (world.mRocks > 0)
            {
                // (from the edge over the floor, where the throws are known)
                const s32 edge = nav.Edges()[mCross.mFall].mFrom;
                if (bot.AbeNode() != edge && mWaits == 0)
                {
                    mWaits = 1;
                    mGo = GoToNode(edge);
                    mPhase = 22;
                    return Next(bot, lastFailed);
                }
                if (!Feed(bot, step))
                {
                    mTopUps = 2;
                    mPhase = 4;
                    mGo = GoToNode(nav.Edges()[mCross.mFall].mFrom);
                    return Next(bot, lastFailed);
                }
                return Next(bot, lastFailed);
            }
            if (world.mAeThrowablesOut > 0 && ++mWaits < 1500)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mTopUps++;
            bot.Log("bones from RockSack#" + std::to_string(mSack) + " before the Slogs' floor of " + std::to_string(mCross.mFloorY) + (world.mAeThrowablesOut > 0 ? " (one still out)" : ""));
            mRocks = std::make_unique<GetRocksTask>(mSack);
            mPhase = 3;
            return Next(bot, lastFailed);
        }

        case 22:
        {
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            mPhase = 21;
            return Next(bot, lastFailed);
        }

        case 23: // (Zulag 7) the all o' ya alone, then back to the follow me
        {
            if (EscortPart(mRecruit, bot, lastFailed, step))
            {
                return step;
            }
            mRecruit.reset();
            mPhase = 6;
            return Next(bot, lastFailed);
        }

        case 3:
        {
            if (EscortPart(mRocks, bot, lastFailed, step))
            {
                return step;
            }
            mPhase = 0;
            return Next(bot, lastFailed);
        }

        case 4: // onto the ledge over the floor, with them
        {
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mWaits = 0;
            mPhase = 5;
            return Next(bot, lastFailed);
        }

        case 5: // its door open (a zone by the lift opens some), and the first bone
        {
            const bool open = (world.Switch(mCross.mDoorSwitch) != 0) == mCross.mDoorStartClosed;
            if (!open && ++mWaits < 40)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!open)
            {
                return TaskStep::Failed("the slam door of switch " + std::to_string(mCross.mDoorSwitch) + " is shut across the blind Mudokons' way at " + std::to_string(mCross.mDoorX));
            }
            // (the bones after "follow me", one just before he drops and one down there: z7b9, with the first thrown
            // before the hello the Slog was done with it, by the door, as he dropped, every time)
            mPhase = 6;
            return Next(bot, lastFailed);
        }

        case 6: // the bone thrown: all o' ya, follow me
        {
            if (EscortPart(mFeed, bot, lastFailed, step))
            {
                return step;
            }
            // (AE, saving them, the Brewery's Zulag 7, three or more: all of them listening and facing their way before the
            // follow me, an all o' ya alone first. #1000, #3003 and #11000 on the lift at 1412..1437,620: the follow me came as
            // #1000 listened, #11000 at 1437 never set off and was left there, z7/runs/r3_s1.)
            // (not again once the first bone is thrown (mBoneFirst): "down at once after it". Seed 1 with the path 2 work: the
            // bone thrown from 1387,620, then 150 frames waited for them to face their way, and by the follow me Slog#6003 was
            // back under the drop to 1362,720: no route, the lead begun again, -6.)
            if (bot.IsAe() && bot.SavesMudokons() && muds.size() >= 3 && !mBoneFirst)
            {
                bool deaf = false;
                bool ready = true;
                ListenFacing(muds, mCross.mDir, deaf, ready);
                if (deaf && mFaceHellos < 3)
                {
                    mFaceHellos++;
                    mFaceWaits = 0;
                    bot.Log("all o' ya, said to the " + std::to_string(muds.size()) + " blind Mudokons over the Slogs' floor of " + std::to_string(mCross.mFloorY) + " before the follow me");
                    mRecruit = std::make_unique<RecruitTask>(lead->mId);
                    mRecruit->SetAll(true);
                    mRecruit->SetRemote(true);
                    mRecruit->SetHelloOnly(true);
                    mRecruit->SetSide(mCross.mDir);
                    mPhase = 23;
                    return Next(bot, lastFailed);
                }
                if (!ready && ++mFaceWaits < 150)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("the " + std::to_string(muds.size()) + " blind Mudokons over the Slogs' floor of " + std::to_string(mCross.mFloorY) + (ready ? " listen, facing their way" : " not all listening and facing their way") + " (" +
                        std::to_string(mFaceWaits) + " frames waited)");
                mFaceHellos = 0;
                mFaceWaits = 0;
            }
            // (Zulag 7: one of them where he stands, the first bone before the follow me and down at once after it. A blind
            // Mudokon following him turns to face him, and one on his cell has him on its right (Mudokon::NeedToTurnAround);
            // it stood there as the others walked into it while he threw the bone, turned to face them and walked off the other
            // way, and #11000 was left at 1437,620 short of the door (z2/runs/t19_s1, f=789738). With him gone at once it sets
            // off with the others.)
            if (bot.IsAe() && bot.SavesMudokons() && muds.size() >= 3 && !mBoneFirst)
            {
                bool onHim = false;
                for (const Entity* m : muds)
                {
                    onHim = onHim || (std::abs(m->mLiveX - bot.Abe().mX) <= 12 && std::abs(m->mLiveY - bot.Abe().mY) <= 10);
                }
                if (onHim)
                {
                    const s32 land = nav.Edges()[mCross.mFall].mTo;
                    const s32 w1 = mCross.mDir < 0 ? mCross.mPenX2 - 120 : mCross.mPenX1 - 150;
                    const s32 w2 = mCross.mDir < 0 ? mCross.mPenX2 + 150 : mCross.mPenX1 + 120;
                    u32 aim = 0;
                    s32 frames = 0;
                    if (Domain::BoneThrow(nav, land, w1, w2, mCross.mFloorY, aim, frames, nullptr, nullptr, false, &world))
                    {
                        mBoneFirst = true;
                        bot.Log("a blind Mudokon stands where he does: the first bone before the follow me, and down at once after it");
                        if (!Feed(bot, step))
                        {
                            mBoneFirst = false;
                            return step;
                        }
                        return Next(bot, lastFailed);
                    }
                }
            }
            bot.Log("all o' ya, follow me, to the blind Mudokons over the Slogs' floor of " + std::to_string(mCross.mFloorY));
            mRecruit = std::make_unique<RecruitTask>(lead->mId);
            mRecruit->SetAll(true);
            mRecruit->SetRemote(true);
            mRecruit->SetSide(mCross.mDir);
            mFollowing = true;
            mPhase = 7;
            return Next(bot, lastFailed);
        }

        case 7:
        {
            if (EscortPart(mRecruit, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            if (mBoneFirst)
            {
                mBoneFirst = false;
                mPhase = 18;
                return Next(bot, lastFailed);
            }
            // (down after them at once: they walk slower than he does, and the Slog is back from its bone before they are
            // past its door. z7b7: at the ring only after they stood, a Mudokon was killed every time.)
            {
                // (only with a throw to the far end from where he lands)
                const s32 land = nav.Edges()[mCross.mFall].mTo;
                const s32 w1 = mCross.mDir < 0 ? mCross.mPenX2 - 120 : mCross.mPenX1 - 150;
                const s32 w2 = mCross.mDir < 0 ? mCross.mPenX2 + 150 : mCross.mPenX1 + 120;
                u32 aim = 0;
                s32 frames = 0;
                if (!Domain::BoneThrow(nav, land, w1, w2, mCross.mFloorY, aim, frames, nullptr, nullptr, false, &world))
                {
                    return TaskStep::Failed("no second bone to be thrown from " + std::to_string(nav.Nodes()[land].mX) + "," + std::to_string(nav.Nodes()[land].mY) + " to " + std::to_string(w1) + ".." + std::to_string(w2) + ": not down among the Slogs");
                }
            }
            if (!Feed(bot, step))
            {
                return step;
            }
            mPhase = 18;
            return Next(bot, lastFailed);
        }

        case 18: // the first bone thrown: down after them
        {
            if (EscortPart(mFeed, bot, lastFailed, step))
            {
                return step;
            }
            // (AE, saving them, Zulag 7 (path 6): not down beside the pen's Slog on its way to the bone: only once it eats, or
            // while it is well off the cell he lands on. Seed 3 with the path 2 work, the floor of 1500: the bone from 1212,1400
            // came back off the wall to 1263, Slog#8002 ran from 1180 to it and stood at 1258 as he landed at 1237, turned on
            // him, and #1000 was killed with the bones run out: -6.)
            if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && bot.Abe().mPath == 6 && mDropWaits < 150)
            {
                const s32 landX = nav.Nodes()[nav.Edges()[mCross.mFall].mTo].mX;
                // (only for a bone come down, or coming down, by where he lands: one at the far end takes the Slog away)
                bool boneBy = false;
                for (const RockAt& bone : world.mBones)
                {
                    boneBy = boneBy || (std::abs(bone.mX - landX) < 60 && bone.mY <= mCross.mFloorY + 5 && bone.mY >= mCross.mFloorY - 200);
                }
                bool near = false;
                // (begun, the wait goes on while the Slog is near, the bone or not: it took the bone at 1252 and walked on
                // to 1236 as he would have landed at 1237, seed 3; down then, he and #11000 were killed)
                for (const SlogAt& slog : boneBy || mDropWaits > 0 ? world.mSlogs : NoneOf<SlogAt>())
                {
                    if (std::abs(slog.mY - mCross.mFloorY) <= 20 && slog.mX >= mCross.mPenX1 - 30 && slog.mX <= mCross.mPenX2 + 30)
                    {
                        // (Slog.cpp's Motion_20_Eating)
                        near = near || (!slog.mAsleep && slog.mMotion != 20 && std::abs(slog.mX - landX) < 120);
                    }
                }
                if (near)
                {
                    if (mDropWaits++ == 0)
                    {
                        bot.Log("the Slog of the floor of " + std::to_string(mCross.mFloorY) + " is near where he lands at " + std::to_string(landX) + ", the bone by it and the Slog not at it yet: down once it eats");
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            mDropWaits = 0;
            mDropRetries = 0;
            mDropRetryWait = 0;
            mGo = GoToNode(nav.Edges()[mCross.mFall].mTo);
            mPhase = 15;
            return Next(bot, lastFailed);
        }

        case 15: // dropped down: a second bone ("drop, swivel, throw another bone"), and on to the ring
        {
            // (AE, saving them: the drop refused for the moment, a Slog by where he lands, is waited for and asked again, not the lead
            // given up with the Mudokons following on shut floors: "no route from 1212,1400 (... fall 1212,1400->1237,1500 shut by
            // 9002)", nec/f_m10)
            if (mDropRetryWait > 0)
            {
                if (--mDropRetryWait == 0)
                {
                    mGo = GoToNode(nav.Edges()[mCross.mFall].mTo);
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                if (bot.SavesMudokons() && (step.mFail == FailWhy::eNoRoute) && DropIsRetried(mDropRetries))
                {
                    if (mDropRetries++ == 0)
                    {
                        bot.Log("the drop to the Slogs' floor of " + std::to_string(mCross.mFloorY) + " is refused: waited for and asked again (" + step.mWhy + ")");
                    }
                    mGo.reset();
                    // (every tenth, with a bone in hand besides the one the floor needs: another thrown to take the Slog off, once)
                    if (mDropRetries % 10 == 0 && !mDropReThrown && world.mRocks >= 2)
                    {
                        TaskStep feedStep;
                        if (Feed(bot, feedStep))
                        {
                            mDropReThrown = true;
                            mPhase = 18;
                            return Next(bot, lastFailed);
                        }
                    }
                    mDropRetryWait = 30;
                    return TaskStep::Do(Prim::Wait(1));
                }
                return step;
            }
            // (none: not past the Slog to the ring without it)
            if (!Feed(bot, step))
            {
                return step;
            }
            mPhase = 16;
            const Entity* ring = world.Find(mCross.mRing);
            const s32 use = ring ? Domain::UseNode(nav, *ring, nullptr) : -1;
            if (use < 0)
            {
                return TaskStep::Failed("nowhere to pull ring #" + std::to_string(mCross.mRing) + " from");
            }
            mGo = GoToNode(use);
            return Next(bot, lastFailed);
        }

        case 16:
        {
            if (EscortPart(mFeed, bot, lastFailed, step))
            {
                return step;
            }
            mPhase = 17;
            return Next(bot, lastFailed);
        }

        case 17: // to the ring, ahead of them
        {
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mWaits = 0;
            mStill = 0;
            mWaitSaid = false;
            mLastX = lead->mLiveX;
            mPhase = 8;
            return Next(bot, lastFailed);
        }

        case 8: // at the ring as they walk: wait as the first comes to its stop, the door shut once all are past it
        {
            if (EscortPart(mFeed, bot, lastFailed, step))
            {
                return step;
            }
            if (++mWaits > 1500)
            {
                return TaskStep::Failed("the blind Mudokons didn't get over the Slogs' floor of " + std::to_string(mCross.mFloorY));
            }
            const s32 stopX = nav.Nodes()[mCross.mStop].mX;
            const s32 ahead = (stopX - lead->mLiveX) * mCross.mDir;
            if (!mWaitSaid && lead->mFollowing && ahead <= cell + cell / 2)
            {
                mWaitSaid = true;
                bot.Log("wait, said to the blind Mudokons at " + std::to_string(lead->mLiveX) + " on the Slogs' floor of " + std::to_string(mCross.mFloorY));
                return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            }
            bool past = true;
            for (const Entity* m : muds)
            {
                past = past && (m->mLiveX - mCross.mDoorX) * mCross.mDir >= 25 && std::abs(m->mLiveY - mCross.mFloorY) <= 10;
            }
            if (past)
            {
                bot.Log("the blind Mudokons are past the door of switch " + std::to_string(mCross.mDoorSwitch) + ": ring #" + std::to_string(mCross.mRing) + " shuts it");
                mUse = std::make_unique<UseTask>(mCross.mRing, mCross.mDoorStartClosed ? 0 : 1);
                mPhase = 10;
                return Next(bot, lastFailed);
            }
            // (another bone while none lies there, where one can be thrown from here)
            if (!world.BoneShownOn(mCross.mFloorY, false) && mWaits % 30 == 1)
            {
                TaskStep none;
                if (Feed(bot, none))
                {
                    return Next(bot, lastFailed);
                }
            }
            bool moving = false;
            for (const Entity* m : muds)
            {
                moving = moving || m->mFollowing;
            }
            mStill = lead->mLiveX == mLastX && !moving ? mStill + 1 : 0;
            mLastX = lead->mLiveX;
            if (mStill < 40)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            for (const Entity* m : muds)
            {
                if ((m->mLiveX - mCross.mDoorX) * mCross.mDir < 25 || std::abs(m->mLiveY - mCross.mFloorY) > 10)
                {
                    return TaskStep::Failed("blind Mudokon#" + std::to_string(m->mId) + " stopped at " + std::to_string(m->mLiveX) + "," + std::to_string(m->mLiveY) + ", short of the door of " + std::to_string(mCross.mDoorX));
                }
            }
            return TaskStep::Do(Prim::Wait(1));
        }

        case 10:
        {
            if (EscortPart(mUse, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mCrossings++;
            bot.Log("the Slogs of " + std::to_string(mCross.mFloorY) + " shut in behind the blind Mudokons (" + std::to_string(mCrossings) + " floors)");
            if (mCross.mExit >= 0 && nav.Edges()[mCross.mExit].mKind == EdgeKind::eLift && !mCross.mLeadOff)
            {
                mGo = GoToNode(nav.Edges()[mCross.mExit].mFrom);
                mWaits = 0;
                mStill = 0;
                mPhase = 19;
                return Next(bot, lastFailed);
            }
            mPhase = 0;
            return Next(bot, lastFailed);
        }

        case 13: // a lift brought to them
        {
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPhase = 0;
            return Next(bot, lastFailed);
        }

        case 19: // all of them stood still on the lift out before it goes
        {
            const NavNode& from = nav.Nodes()[nav.Edges()[mCross.mExit].mFrom];
            const NavFeature& lift = nav.Input().mFeatures[from.mLiftStop >= 0 ? from.mLiftStop : 0];
            bool on = from.mLiftStop >= 0;
            bool walking = false;
            for (const Entity* m : muds)
            {
                on = on && m->mLiveX >= lift.mX1 + 4 && m->mLiveX <= lift.mX2 - 4 && std::abs(m->mLiveY - from.mY) <= 10;
                walking = walking || m->mFollowing;
            }
            mStill = !walking && lead->mLiveX == mLastX ? mStill + 1 : 0;
            mLastX = lead->mLiveX;
            if (!on || mStill < 15)
            {
                if (++mWaits > 400)
                {
                    return TaskStep::Failed("the blind Mudokons aren't all stood on the lift at " + std::to_string(lift.mX1) + ".." + std::to_string(lift.mX2) + "," + std::to_string(from.mY));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 11;
            return Next(bot, lastFailed);
        }

        case 11: // onto the lift out with them, and down it
        case 12:
        {
            if (EscortPart(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            if (mPhase == 11)
            {
                mGo = GoToNode(nav.Edges()[mCross.mExit].mTo);
                mPhase = 12;
                return Next(bot, lastFailed);
            }
            mPhase = 0;
            return Next(bot, lastFailed);
        }
    }
    return TaskStep::Failed("no such step");
}

} // namespace BotAe

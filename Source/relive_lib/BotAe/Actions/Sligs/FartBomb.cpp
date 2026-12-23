#include <cmath>
#include "../TaskBase.hpp"
#include "FartBomb.hpp"
#include "../../Moves/GoTo.hpp"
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

FartBombTask::~FartBombTask() = default;

TaskStep FartBombTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* target = world.Find(mTarget);
    // (FartBombTask::kFlyFrom for the machine: flown from the cell mFrom with the Brew he has, not left by its target)
    const bool flyFrom = mBrew == kFlyFrom;
    const Entity* brew = mBrew && !flyFrom ? world.Find(mBrew) : nullptr;
    if (!target || (mBrew && !flyFrom && !brew) || (!brew && mFrom < 0))
    {
        return TaskStep::Failed("no such entity");
    }
    const FartAt& fart = world.mFart;
    const bool isFlier = target->mKind == EntityKind::eFlier;
    const bool isSlig = target->mKind == EntityKind::eSlig || isFlier;
    // The flying Sligs of the path that are not dead yet, each with the one about that is on its track (the
    // nearest to its lines): the one this is for first
    struct OnTrack final
    {
        const Entity* mEntity = nullptr;
        std::vector<NavLine> mLines;
        const FlierAt* mLive = nullptr;
    };
    std::vector<OnTrack> tracks;
    std::vector<std::pair<s32, s32>> ends;
    if (isFlier)
    {
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind != EntityKind::eFlier || (pass == 0) != (e.mId == mTarget) || e.mHalf != target->mHalf || (pass == 1 && (e.mGone || world.mFleechKilled.count(e.mId) != 0)))
                {
                    continue;
                }
                OnTrack t;
                t.mEntity = &e;
                s32 x1 = 0;
                s32 y1 = 0;
                s32 x2 = 0;
                s32 y2 = 0;
                Domain::FlierTrack(nav.Input(), e.CentreX(), (e.mY1 + e.mY2) / 2, x1, y1, x2, y2, pass == 0 ? &ends : nullptr, &t.mLines);
                tracks.push_back(t);
            }
        }
        const auto off = [](const OnTrack& t, const FlierAt& f)
        {
            s32 best = 100000;
            for (const NavLine& line : t.mLines)
            {
                const s64 lx = line.mX2 - line.mX1;
                const s64 ly = line.mY2 - line.mY1;
                const s64 sq = lx * lx + ly * ly;
                s64 t1000 = sq == 0 ? 0 : ((f.mX - line.mX1) * lx + (f.mY - line.mY1) * ly) * 1000 / sq;
                t1000 = std::max<s64>(0, std::min<s64>(1000, t1000));
                const s32 far = std::abs(static_cast<s32>(line.mX1 + lx * t1000 / 1000) - f.mX) + std::abs(static_cast<s32>(line.mY1 + ly * t1000 / 1000) - f.mY);
                best = std::min(best, far);
            }
            return best;
        };
        for (const FlierAt& f : world.mFliers)
        {
            OnTrack* mine = nullptr;
            s32 best = 60;
            for (OnTrack& t : tracks)
            {
                const s32 far = off(t, f);
                if (f.mHalf == target->mHalf && far < best)
                {
                    best = far;
                    mine = &t;
                }
            }
            if (mine)
            {
                mine->mLive = &f;
            }
        }
    }
    const FlierAt* flier = !tracks.empty() ? tracks[0].mLive : nullptr;
    // (a flying Slig's TLV does not say it is dead: it is when the blast has gone off, with its screen still the
    // one shown, and none is on its track. Any other the same blast got is dead as well.)
    if (isFlier && fart.mLive && fart.mExploded && mPhase >= 4 && ++mSinceBlast == 20)
    {
        for (const OnTrack& t : tracks)
        {
            if (!t.mLive && world.mFleechKilled.count(t.mEntity->mId) == 0)
            {
                bot.Log("the fart got FlyingSlig#" + std::to_string(t.mEntity->mId));
                bot.FleechKilled(t.mEntity->mId);
            }
        }
    }
    // (left by a mine and walked away from, not flown: Domain)
    const bool drop = !brew && !flyFrom && (target->mKind == EntityKind::eMine || target->mKind == EntityKind::eSlig);
    const bool gone = target->mGone || (isFlier && world.mFleechKilled.count(mTarget) != 0);
    if (++mFrames > 6000)
    {
        return TaskStep::Failed("the fart never got there");
    }
    // Abe again, with nothing in the air
    if (!fart.mLive && mPhase >= 2)
    {
        if (mPhase != 5)
        {
            mPhase = 5;
            mAfter = 0;
        }
        if (++mAfter < 45 || !bot.Abe().Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (gone)
        {
            bot.Log("the fart got " + std::string(EntityKindName(target->mKind)) + "#" + std::to_string(mTarget));
            if (isSlig)
            {
                bot.FleechKilled(mTarget);
            }
            return TaskStep::Done();
        }
        // (one that ran out of time short of it: the way there is not one a fart gets along, and the machine has only
        // so many. Zulag 9's orb at 629,553: four farts stuck at its room's corner, and none left for the Sligs.)
        if (mShort)
        {
            return TaskStep::Failed("the fart ran out of time short of it", FailWhy::eOther, FailFlag::kOutOfTime);
        }
        if (mFarts >= 4)
        {
            return TaskStep::Failed("four farts and it is still there");
        }
        bot.Log("the fart did not get " + std::string(EntityKindName(target->mKind)) + "#" + std::to_string(mTarget) + ": another");
        if (!brew)
        {
            return TaskStep::Failed("the fart missed, and that was the Brew he had");
        }
        mPhase = 0;
    }
    if (gone && !fart.mLive)
    {
        if (isSlig)
        {
            bot.FleechKilled(mTarget);
        }
        return TaskStep::Done();
    }
    if (!fart.mLive)
    {
        const s32 at = brew ? Domain::UseNode(nav, *brew, nullptr) : mFrom;
        if (!brew && !world.mBrew)
        {
            return TaskStep::Failed("no Brew in him");
        }
        // (Sligs awake on the machine's floor and screen: not down to it while one faces it. Zulag 9's third
        // executive office: "When the Slig leaves, go down and drink a Brew, then climb back up.")
        const auto sligOn = [&](s32 node, bool facing)
        {
            if (node < 0)
            {
                return false;
            }
            const NavNode& n = nav.Nodes()[node];
            for (const SligAt& s : world.mSligs)
            {
                // (on the screen or near it: one just off it walks on in while he chants)
                if (!s.mAsleep && !s.mPossessed && s.mHalf == n.mHalf && std::abs(s.mY - n.mY) <= 30 && std::abs(s.mX - n.mX) < 700 &&
                    (!facing || (s.mFacingLeft == (n.mX < s.mX) && std::abs(s.mX - n.mX) < 400)))
                {
                    return true;
                }
            }
            return false;
        };
        // (hung from a ledge: up on it first, for anything; hung, the Slig below sees him)
        if (bot.Abe().mMove == Move::eHang && world.mBrew && brew)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        // (and not till each Slig of that floor that walks a beat is long enough from seeing the machine for the way down
        // and the drink: 80 frames of it at the machine. With the two of Zulag 9's third executive office he was down
        // as the near one turned, and shot at the machine.)
        bool soon = false;
        if (brew && at >= 0 && bot.AbeNode() >= 0 && bot.AbeNode() != at && nav.Nodes()[bot.AbeNode()].mLine != nav.Nodes()[at].mLine)
        {
            const NavNode& m = nav.Nodes()[at];
            const s32 camW = nav.Input().mCamW;
            const s32 camX1 = m.mX / camW * camW;
            for (const SligAt& seen : world.mSligs)
            {
                // (AE, saving them, in the Brewery: by its beat as watched where the map's bounds for it are not known, and
                // not while it is on the machine's screen at all: the landing is heard there and it turns to it. Zulag 9's
                // third executive office, the Slig of 1412..1562: gone for as it turned its back at 1412, he waited on the
                // way down till it stood at 1562 and was a turn, a sneak and the drink too late back up, shot from 1462
                // over and over, s22/brew/z9_57L. Off as it walks off the screen at 1500 there are some 165 frames.)
                SligAt s = seen;
                const bool brewery = bot.IsAe() && bot.SavesMudokons() && world.mBrewery;
                s32 lo = 0;
                s32 hi = 0;
                if (brewery && s.mBeatMax <= s.mBeatMin && bot.BeatOf(seen, lo, hi))
                {
                    s.mBeatMin = lo;
                    s.mBeatMax = hi;
                }
                if (brewery && !s.mAsleep && !s.mPossessed && s.mHalf == m.mHalf && std::abs(s.mY - m.mY) <= 30 && s.mBeatMax > s.mBeatMin && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(m.mX, m.mY - 5))
                {
                    soon = true;
                }
                if (!s.mAsleep && !s.mPossessed && s.mHalf == m.mHalf && std::abs(s.mY - m.mY) <= 30 && s.mBeatMax > s.mBeatMin && std::abs(s.mX - m.mX) < 700)
                {
                    // (with the stand at the end of the beat it walks to, away from the machine: the time there is
                    // the window, "When the Slig leaves")
                    const bool away = s.mFacingLeft ? m.mX > s.mBeatMax : m.mX < s.mBeatMin;
                    const s32 pause = away ? (s.mFacingLeft ? s.mPauseLeft : s.mPauseRight) : 0;
                    soon = soon || Domain::FramesUntilSees(nav, s, m.mX, camX1, camX1 + camW) + pause < 130;
                    // (and only while it is walking there: stood at that end, how much of its stand is left is not known,
                    // and set off late in it he was caught on its floor coming back)
                    soon = soon || (away && s.mMotion != 2 && std::abs(s.mX - m.mX) < 450);
                }
            }
        }
        // (waited for from the ledge over the machine nearest it, with a hoist down onto its floor: "Go left and jump
        // up to the left ledge. When the Slig leaves, go down and drink a Brew, then climb back up." From a floor
        // further off, the way there takes up the window.)
        if (brew && at >= 0 && bot.AbeNode() >= 0 && bot.AbeNode() != at && nav.Nodes()[bot.AbeNode()].mLine != nav.Nodes()[at].mLine && sligOn(at, false) && !mPerched && mSligWaits < 3000)
        {
            const NavNode& m = nav.Nodes()[at];
            s32 perch = -1;
            for (std::size_t i = 0; i < nav.Edges().size(); i++)
            {
                const NavEdge& e = nav.Edges()[i];
                const NavNode& from = nav.Nodes()[e.mFrom];
                const NavNode& to = nav.Nodes()[e.mTo];
                if (e.mKind == EdgeKind::eHoistDown && to.mLine == m.mLine && std::abs(to.mX - m.mX) <= 2 * NavGraph::GridStep(m.mHalf) &&
                    (perch < 0 || std::abs(from.mX - m.mX) < std::abs(nav.Nodes()[perch].mX - m.mX)))
                {
                    perch = e.mFrom;
                }
            }
            if (perch >= 0 && bot.AbeNode() != perch)
            {
                // (set off for it as for the machine itself, when the Sligs give the time: the way there is across their
                // floor, here from the platform at 1412,880 down to 1312,980 and along it)
                if (!mGo && (sligOn(at, true) || soon) && mSligWaits < 3000)
                {
                    if (mSligWaits++ == 0)
                    {
                        bot.Log("a Slig is about the Brew machine's floor: off to the ledge over it when they give the time");
                    }
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (!mGo)
                {
                    bot.Log("to the ledge over the Brew machine, " + std::to_string(nav.Nodes()[perch].mX) + "," + std::to_string(nav.Nodes()[perch].mY) + ", to wait for the Sligs there");
                    mGo = std::make_unique<GoToTask>("to the ledge over the Brew machine", [perch](s32 n)
                                                     { return n == perch; });
                }
                TaskStep step;
                if (!RunGo(mGo, bot, lastFailed, step))
                {
                    return step;
                }
                mGo.reset();
                mPerched = step.mKind != TaskStep::Kind::eFailed;
                if (!mPerched)
                {
                    bot.Log("the walk to the ledge over the Brew machine failed: " + step.mWhy);
                    if (FailedWalkEnds(++mPerchFails))
                    {
                        return TaskStep::Failed("the walk to the ledge over the Brew machine failed twice: " + step.mWhy, step);
                    }
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            mPerched = true;
        }
        if (brew && at >= 0 && bot.AbeNode() >= 0 && bot.AbeNode() != at && nav.Nodes()[bot.AbeNode()].mLine != nav.Nodes()[at].mLine && (sligOn(at, true) || soon) && mSligWaits < 3000)
        {
            // (hung from the ledge he went up to, which counts as on it: up onto it to wait, hung he is in their sight)
            if (bot.Abe().mMove == Move::eHang)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (mSligWaits++ == 0)
            {
                bot.Log("a Slig faces the Brew machine: down to it when it has turned");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (bot.AbeNode() != at && !(world.mBrew && brew))
        {
            TaskStep step;
            if (!mGo)
            {
                // (AE, saving them, in the Brewery: the ways off where he stands and what they cost, said: Zulag 9's third
                // executive office, the hop taken over the fall from the ledge of 1187,880, s22/brew/z9o60)
                if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.AbeNode() >= 0)
                {
                    const NavGraph::EdgeCost cost = bot.EdgeCostFn();
                    const NavNode& here = nav.Nodes()[bot.AbeNode()];
                    std::string ways;
                    for (s32 k = here.mFirstEdge; k < here.mFirstEdge + here.mEdgeCount; k++)
                    {
                        const NavEdge& e = nav.Edges()[k];
                        ways += std::string(" ") + EdgeKindName(e.mKind) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + "=" + std::to_string(cost(e)) + "/" + std::to_string(e.mCost);
                    }
                    bot.Log("to the Brew machine at " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", the ways off here:" + ways);
                }
                mGo = std::make_unique<GoToTask>(brew ? "to the Brew machine" : "to where the fart is made", [at](s32 n)
                                                 { return n == at; });
            }
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!bot.Abe().Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!world.mBrew)
        {
            if (++mDrinks > 6)
            {
                return TaskStep::Failed("the machine gave no Brew");
            }
            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
        }
        // (and drunk, off that floor before the fart and the chant, where a Slig of it is: up the way he came, or any
        // other floor of the screen near by)
        if (brew && !drop && !mClimbed && sligOn(bot.AbeNode(), false))
        {
            const s32 here = bot.AbeNode();
            const NavNode& h = nav.Nodes()[here];
            const NavGraph* g = &nav;
            if (!mUp)
            {
                const World* w = &world;
                mUp = std::make_unique<GoToTask>("off the floor of the Sligs to fart", [g, h, w](s32 n)
                                                 {
                                                     const NavNode& c = g->Nodes()[n];
                                                     if (std::abs(c.mY - h.mY) <= 40 || g->CameraOf(c.mX, c.mY - 5) != g->CameraOf(h.mX, h.mY - 5) || c.mHalf != h.mHalf)
                                                     {
                                                         return false;
                                                     }
                                                     for (const SligAt& s : w->mSligs)
                                                     {
                                                         if (!s.mAsleep && !s.mPossessed && std::abs(s.mY - c.mY) <= 30)
                                                         {
                                                             return false;
                                                         }
                                                     }
                                                     return true;
                                                 });
            }
            TaskStep step;
            if (!RunGo(mUp, bot, lastFailed, step))
            {
                return step;
            }
            mClimbed = true;
            mUp.reset();
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                bot.Log("no floor off the Sligs' to fart from: from here");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // (hung from the ledge he went up to: up on it first, the Slig below sees him hanging)
        if (bot.Abe().mMove == Move::eHang)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        // (his back to the mine: the fart is made behind him)
        if (drop && target->mKind == EntityKind::eMine && bot.Abe().mFacingLeft != (target->CentreX() > bot.Abe().mX))
        {
            return TaskStep::Do(Prim::Face(target->CentreX() > bot.Abe().mX));
        }
        // (not as a motion detector's beam comes over him before the fart and the chant for it are done: in them
        // he is not kept still, and a Greeter's beam on him has it come and zap him. Zulag 12's at 1637: "go left
        // very carefully past the Greeter's motion sensors".)
        if (!bot.GetWorld().BeamClear(bot.Abe().mX, bot.Abe().mY, bot.Abe().mHalfScale, 0, 0, 30) && ++mBeamWaits < 900)
        {
            if (mBeamWaits == 1)
            {
                bot.Log("a motion detector's beam comes over him before the fart and its chant are done: waiting");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mBeamWaits = 0;
        mPhase = 1;
        mSinceBlast = 0;
        mFarts++;
        mGo.reset();
        mWay.clear();
        return TaskStep::Do(Prim::Wait(2, Btn::eFartOrRoll));
    }
    if (drop)
    {
        // Off to where neither the fart's blast nor the mine's reaches, and wait for it there
        mPhase = 2;
        const s32 fx = fart.mX100 / 100;
        const s32 fy = fart.mY100 / 100;
        const s32 mx = target->CentreX();
        const NavNode& here = nav.Nodes()[std::max(0, bot.AbeNode())];
        if (bot.AbeNode() >= 0 && (std::abs(here.mX - fx) < 200 || std::abs(here.mX - mx) < 200) && std::abs(here.mY - fy) < 150)
        {
            TaskStep step;
            if (!mGo)
            {
                const NavGraph* graph = &nav;
                mGo = std::make_unique<GoToTask>("away from the fart", [graph, fx, fy, mx](s32 n)
                                                 {
                                                     const NavNode& node = graph->Nodes()[n];
                                                     return (std::abs(node.mX - fx) >= 200 && std::abs(node.mX - mx) >= 200) || std::abs(node.mY - fy) >= 150;
                                                 });
            }
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
        }
        // (hung from a ledge over it his legs are in the blast: up. Feeco's lobby, at 1212,1240.)
        if (bot.Abe().mMove == Move::eHang)
        {
            return TaskStep::Do(Prim::Wait(3, Btn::eUp));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!fart.mFlown)
    {
        // His to fly once the chant has taken
        mPhase = 2;
        return TaskStep::Do(Prim::Wait(1, fart.mExploded ? 0u : static_cast<u32>(Btn::eChant)));
    }
    if (fart.mExploded)
    {
        mPhase = 5;
        return TaskStep::Do(Prim::Wait(1));
    }
    // The middle of what its blast will be, and where that is to be: at a mine, or at the most Sligs that are
    // about on the Slig's floor once its screen is the one shown
    const FartFlight::Point body{fart.mX100 / 100, fart.mY100 / 100 - FartFlight::kBody};
    FartFlight::Point aim{target->CentreX(), target->mY2 - 25};
    if (isFlier)
    {
        // To the end of its track nearest to where the fart was made, where it stops a while each time
        if (!mParked)
        {
            mParked = true;
            mParkX = aim.mX;
            mParkY = aim.mY;
            s32 best = -1;
            for (const std::pair<s32, s32>& end : ends)
            {
                const s32 far = std::abs(end.first - body.mX) + std::abs(end.second - body.mY);
                if (best < 0 || far < best)
                {
                    best = far;
                    mParkX = end.first;
                    mParkY = end.second - 20;
                }
            }
            // With another flying Slig's track going by under or over that end: between the two, so that one
            // blast has both when the other comes by while this one stops there (Feeco's path 7, where the two
            // of its corridor meet at 792 each time round)
            mBoth = false;
            for (std::size_t k = 1; k < tracks.size(); k++)
            {
                for (const NavLine& line : tracks[k].mLines)
                {
                    if (mParkX < std::min(line.mX1, line.mX2) || mParkX > std::max(line.mX1, line.mX2) || line.mX1 == line.mX2)
                    {
                        continue;
                    }
                    const s32 y = line.mY1 + (line.mY2 - line.mY1) * (mParkX - line.mX1) / (line.mX2 - line.mX1) - 20;
                    if (std::abs(y - mParkY) >= 20 && std::abs(y - mParkY) <= 100 && !mBoth)
                    {
                        mBoth = true;
                        // (a blast reaches further up than down)
                        mParkY = (mParkY + y) / 2 + (y > mParkY ? 8 : -8);
                    }
                }
            }
        }
        aim.mX = mParkX;
        aim.mY = mParkY;
    }
    else if (isSlig)
    {
        s32 best = 0;
        for (const SligAt& s : world.mSligs)
        {
            if (!s.mSeen || s.mHalf != target->mHalf || std::abs(s.mY - target->mY2) > 30)
            {
                continue;
            }
            s32 count = 0;
            for (const SligAt& o : world.mSligs)
            {
                count += o.mSeen && o.mHalf == s.mHalf && std::abs(o.mY - s.mY) <= 30 && std::abs(o.mX - s.mX) <= 40 ? 1 : 0;
            }
            if (count > best || (count == best && std::abs(s.mX - body.mX) < std::abs(aim.mX - body.mX)))
            {
                best = count;
                aim.mX = s.mX;
                aim.mY = s.mY - 25;
            }
        }
    }
    if (mPhase != 3 && mPhase != 4)
    {
        mPhase = 3;
        std::vector<FartFlight::Point> corners;
        const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), target->mHalf, &world);
        if (!FartFlight::Route(nav.Input(), target->mHalf, body, aim, 3000, corners, nullptr, &gates))
        {
            corners.push_back(aim);
        }
        mWay.clear();
        for (const FartFlight::Point& p : corners)
        {
            mWay.push_back({p.mX, p.mY});
        }
        mCorner = 0;
        bot.Log("the fart is his: " + std::to_string(mWay.size()) + " legs to " + std::to_string(aim.mX) + "," + std::to_string(aim.mY));
    }
    // (the last leg goes to what it is for, which moves: once the line from where the fart is to it is cut, the way
    // is found again from here, at most every 30 frames. The brewery's path 16, the orb at 1437 drifting up and down
    // over the end of the wall at 1525 that the leg first went under: the fart flew into the wall at 1528,815 and
    // ran out of time there, fourteen times.)
    if (mPhase == 3 && mCorner + 1 >= mWay.size() && mRerouted-- <= 0)
    {
        const std::vector<NavLine> gates = FartFlight::Gates(nav.Input(), target->mHalf, &world);
        std::vector<FartFlight::Point> corners;
        if (!FartFlight::Open(nav.Input(), target->mHalf, body, aim, &gates) && FartFlight::Route(nav.Input(), target->mHalf, body, aim, 3000, corners, nullptr, &gates))
        {
            mWay.clear();
            for (const FartFlight::Point& p : corners)
            {
                mWay.push_back({p.mX, p.mY});
            }
            mCorner = 0;
            mCornerBest = 100000;
            mCornerStall = 0;
            mLift = 0;
            mRerouted = 30;
            bot.Log("the way of the fart to " + std::to_string(aim.mX) + "," + std::to_string(aim.mY) + " is cut from " + std::to_string(body.mX) + "," + std::to_string(body.mY) + ": " + std::to_string(mWay.size()) + " legs anew");
        }
    }
    const bool still = fart.mVelX100 == 0 && fart.mVelY100 == 0;
    const bool last = mCorner + 1 >= mWay.size();
    const s32 tx = last ? aim.mX : mWay[mCorner].first;
    // (moved up or down a little more each time it stalls on the way to it: a leg along a floor's line catches on
    // the floor's or a wall's end. Zulag 9, into the room of the orb at 629,553 along 550, stuck on the end of its floor at 526,599.)
    const s32 ty = (last ? aim.mY : mWay[mCorner].second) - mLift;
    const s32 dx = std::abs(tx - body.mX);
    const s32 dy = std::abs(ty - body.mY);
    // (a flying Slig: where it will be when the blast goes off)
    const bool flierNear = flier && std::abs(flier->mX + flier->mVelX * FartFlight::kFuse / 256 - body.mX) <= 40 && std::abs(flier->mY - 20 + flier->mVelY * FartFlight::kFuse / 256 - body.mY) <= 30;
    bool otherNear = false;
    for (std::size_t k = 1; k < tracks.size(); k++)
    {
        const FlierAt* o = tracks[k].mLive;
        otherNear = otherNear || (o && std::abs(o->mX + o->mVelX * FartFlight::kFuse / 256 - body.mX) <= 45 && o->mY - 20 + o->mVelY * FartFlight::kFuse / 256 >= body.mY - 75 && o->mY - 20 + o->mVelY * FartFlight::kFuse / 256 <= body.mY + 45);
    }
    if (mPhase == 4)
    {
        if (isFlier)
        {
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        // Chanted off where it stands: unless what it is for has walked out of its blast meanwhile
        if (isSlig && dx > 45 && fart.mFramesLeft > 120)
        {
            mPhase = 3;
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Do(Prim::Wait(1, Btn::eChant));
    }
    // (or as near as it gets, stalled there: a corner against a wall it is too wide to get to. Zulag 9, from
    // 437,1920 up the shaft: the first corner at 437,1890, the fart held off it at 449 by the wall until it went off.)
    const s32 near = dx + dy;
    mCornerStall = near < mCornerBest ? 0 : mCornerStall + 1;
    mCornerBest = std::min(mCornerBest, near);
    // (down first, further each time, then up: a ceiling's end over the way, or a floor's under it)
    if (mCornerStall >= 40 && (dx > 20 || dy > 20) && mLift < 40)
    {
        mLift = mLift <= 0 && mLift > -40 ? mLift - 10 : (mLift <= -40 ? 10 : mLift + 10);
        mCornerStall = 0;
        mCornerBest = 100000;
    }
    if (!last && ((dx <= 10 && dy <= 10) || (mCornerStall >= 20 && dx <= 20 && dy <= 20)))
    {
        mCorner++;
        mCornerBest = 100000;
        mCornerStall = 0;
        mLift = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    // There, or as good as (a Slig walks on), or out of time: let go and set it off once it stands
    // (out of time short of the way's end, or of the last leg: noted, see above)
    if (fart.mFramesLeft < 60 && (!last || dx > 45 || dy > 45))
    {
        mShort = true;
    }
    if (last && ((dx <= (isFlier ? 10 : (isSlig ? 30 : 8)) && dy <= (isFlier ? 5 : 12)) || fart.mFramesLeft < 60))
    {
        // (for both while there is time, then for the one)
        if (still && isFlier && fart.mFramesLeft >= 60 && (!flierNear || (mBoth && !otherNear && fart.mFramesLeft >= 260)))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (still)
        {
            mPhase = 4;
            bot.Log("the fart is at " + std::to_string(body.mX) + "," + std::to_string(body.mY) + " with " + std::to_string(fart.mFramesLeft) + " frames left: set off");
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mFlownLog++ % 120 == 0)
    {
        bot.Log("the fart is at " + std::to_string(body.mX) + "," + std::to_string(body.mY) + " on its way to " + std::to_string(tx) + "," + std::to_string(ty) + " (leg " + std::to_string(mCorner + 1) + " of " + std::to_string(mWay.size()) + "), " + std::to_string(fart.mFramesLeft) + " frames left");
    }
    return TaskStep::Do(Prim::Wait(1, FartFlight::Steer(fart.mX100, fart.mY100, fart.mVelX100, fart.mVelY100, tx, ty + FartFlight::kBody)));
}

} // namespace BotAe

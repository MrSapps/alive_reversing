#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabFight.hpp"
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

ScrabFightTask::~ScrabFightTask()
{
    if (mKept)
    {
        mKept->KeepTo({});
    }
}

// The cells a Scrab on a floor can come to: along it and over the gaps it jumps, and down off it (Bot::MakeScrabFlee)
static std::set<s32> ScrabFloorCells(const NavGraph& nav, s32 start)
{
    std::set<s32> its{start};
    std::vector<s32> open{start};
    while (!open.empty())
    {
        const s32 n = open.back();
        open.pop_back();
        const NavNode& node = nav.Nodes()[n];
        for (s32 k = node.mFirstEdge; k < node.mFirstEdge + node.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[k];
            const bool level = (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && std::abs(nav.Nodes()[e.mTo].mY - node.mY) <= 10;
            const bool goes = (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || level) && !nav.Nodes()[e.mTo].mLow && !node.mLow;
            if (goes && its.insert(e.mTo).second)
            {
                open.push_back(e.mTo);
            }
        }
    }
    return its;
}

bool ScrabFightTask::Find(const Bot& bot, s32 to, Fight& fight)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 here = bot.AbeNode();
    if (bot.IsAe() || here < 0 || to < 0 || !bot.Abe().mOnGround || world.mInvisible)
    {
        return false;
    }
    const NavNode& at = nav.Nodes()[here];
    const s32 screen = nav.CameraOf(at.mX, at.mY - 5);
    std::vector<s32> way;
    if (!nav.FindPath(here, to, bot.EdgeCostFn(true), way) || way.empty())
    {
        return false;
    }
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (scrab.mId == 0 || scrab.mPossessed || scrab.mFighting || scrab.mHalf != at.mHalf || nav.CameraOf(scrab.mX, scrab.mY - 5) != screen)
        {
            continue;
        }
        const s32 start = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (start < 0)
        {
            continue;
        }
        const std::set<s32> its = ScrabFloorCells(nav, start);
        // (he is where it can't get at him, and the way leads onto its floor)
        if (its.count(here))
        {
            continue;
        }
        s32 landing = -1;
        for (const s32 e : way)
        {
            if (its.count(nav.Edges()[e].mTo))
            {
                landing = nav.Edges()[e].mTo;
                break;
            }
        }
        if (landing < 0)
        {
            continue;
        }
        // (AO, saving them: and every other way down onto its floor from the ledge he stands on, a way of its own to go by when the
        // Scrab is behind that landing and not the first: the Scrabanian Temple's path 6, the hoist at 6609 and a fall off the
        // ledge's end at 6734, the Scrab 80..220 behind the second only, 8 times in a14 "no moment the Scrab is just behind")
        struct Landing final
        {
            s32 mCell = -1;
            // The edges from where he is to it, and what they cost; empty for the first (the way to the refuge is cut from `way`)
            std::vector<s32> mPrefix;
            s32 mCost = 0;
        };
        std::vector<Landing> landings{Landing{landing, {}, 0}};
        if (bot.SavesMudokons())
        {
            std::set<s32> ledge{here};
            std::vector<s32> open{here};
            while (!open.empty())
            {
                const s32 n = open.back();
                open.pop_back();
                const NavNode& node = nav.Nodes()[n];
                for (s32 k = node.mFirstEdge; k < node.mFirstEdge + node.mEdgeCount; k++)
                {
                    const NavEdge& edge = nav.Edges()[k];
                    if (edge.mKind == EdgeKind::eWalk && !its.count(edge.mTo) && ledge.insert(edge.mTo).second)
                    {
                        open.push_back(edge.mTo);
                    }
                }
            }
            for (const s32 from : ledge)
            {
                const NavNode& node = nav.Nodes()[from];
                for (s32 k = node.mFirstEdge; k < node.mFirstEdge + node.mEdgeCount; k++)
                {
                    const NavEdge& edge = nav.Edges()[k];
                    const bool known = std::any_of(landings.begin(), landings.end(), [&](const Landing& l)
                                                   { return l.mCell == edge.mTo; });
                    if (known || !its.count(edge.mTo) || (edge.mKind != EdgeKind::eFall && edge.mKind != EdgeKind::eHoistDown && edge.mKind != EdgeKind::eHop && edge.mKind != EdgeKind::eRunJump))
                    {
                        continue;
                    }
                    Landing extra;
                    extra.mCell = edge.mTo;
                    s32 cost = 0;
                    if (from != here && (!nav.FindPath(here, from, bot.EdgeCostFn(true), extra.mPrefix, &cost) || extra.mPrefix.empty()))
                    {
                        continue;
                    }
                    extra.mPrefix.push_back(k);
                    extra.mCost = cost + edge.mCost;
                    landings.push_back(std::move(extra));
                }
            }
        }
        // The others on that floor, on other screens: the map's while their screen isn't loaded
        std::vector<std::pair<s32, Option>> options;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind != EntityKind::eScrab || e.mId == scrab.mId || e.mGone || e.mHalf != at.mHalf || world.mScrabsKilled.count(e.mId) || world.mScrabParked.count(e.mId))
            {
                continue;
            }
            const ScrabAt* own = world.ScrabOf(e.mId);
            if (own && own->mPossessed)
            {
                continue;
            }
            const s32 ox = own ? own->mX : e.CentreX();
            const s32 oy = own ? own->mY : e.mY2;
            const s32 otherAt = nav.NodeAt(ox, oy, e.mHalf, 30);
            const s32 otherScreen = nav.CameraOf(ox, oy - 5);
            if (otherAt < 0 || !its.count(otherAt) || otherScreen == screen)
            {
                continue;
            }
            // A place on its screen it can't get at, up from their floor: the nearest
            for (const Landing& lan : landings)
            {
            Option best;
            s32 bestCost = 0;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& r = nav.Nodes()[n];
                if (r.mRide || r.mLow || r.mHalf != at.mHalf || its.count(n) || nav.CameraOf(r.mX, r.mY - 5) != otherScreen)
                {
                    continue;
                }
                bool up = false;
                for (const s32 f : its)
                {
                    const NavNode& from = nav.Nodes()[f];
                    for (s32 k = from.mFirstEdge; k < from.mFirstEdge + from.mEdgeCount && !up; k++)
                    {
                        const NavEdge& edge = nav.Edges()[k];
                        up = edge.mTo == n && (edge.mKind == EdgeKind::eHoistUp || edge.mKind == EdgeKind::eRunJump || edge.mKind == EdgeKind::eHop) && r.mY < from.mY - 30;
                    }
                    if (up)
                    {
                        break;
                    }
                }
                std::vector<s32> there;
                s32 cost = 0;
                if (!up)
                {
                    continue;
                }
                if (lan.mPrefix.empty())
                {
                    if (!nav.FindPath(here, n, bot.EdgeCostFn(true), there, &cost) || there.empty())
                    {
                        continue;
                    }
                }
                else
                {
                    std::vector<s32> rest;
                    if (!nav.FindPath(lan.mCell, n, bot.EdgeCostFn(true), rest, &cost) || rest.empty())
                    {
                        continue;
                    }
                    there = lan.mPrefix;
                    there.insert(there.end(), rest.begin(), rest.end());
                    cost += lan.mCost;
                }
                // (by way of their floor, from the landing on)
                bool by = false;
                for (const s32 k : there)
                {
                    by = by || nav.Edges()[k].mTo == lan.mCell;
                }
                if (!by || (best.mRefuge >= 0 && cost >= bestCost))
                {
                    continue;
                }
                bestCost = cost;
                best = Option{};
                best.mOther = e.mId;
                best.mLanding = lan.mCell;
                best.mRefuge = n;
                best.mRight = r.mX > at.mX;
                best.mWay.insert(there.begin(), there.end());
            }
            if (best.mRefuge >= 0)
            {
                options.push_back({bestCost, best});
            }
            }
        }
        if (!options.empty())
        {
            std::stable_sort(options.begin(), options.end(), [](const std::pair<s32, Option>& a, const std::pair<s32, Option>& b)
                             { return a.first < b.first; });
            fight = Fight{};
            fight.mScrab = scrab.mId;
            for (const auto& o : options)
            {
                fight.mOptions.push_back(o.second);
            }
            return true;
        }
    }
    return false;
}

// The Scrab on the floor of the landing, 80 to 220 behind it (the way running right or left) as seen at its scale
bool ScrabFightTask::BehindTheWay(s32 landingX, s32 landingY, s32 scrabX, s32 scrabY, bool right, s32 scale)
{
    const s32 behind = (landingX - scrabX) * (right ? 1 : -1) * scale;
    return std::abs(scrabY - landingY) * scale <= 30 && behind >= 80 && behind <= 220;
}

TaskStep ScrabFightTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const Option& going = mFight.mOptions[std::min(mGoing, mFight.mOptions.size() - 1)];
    const NavNode& refuge = nav.Nodes()[going.mRefuge];
    const s32 scale = refuge.mHalf ? 2 : 1;
    switch (mPhase)
    {
        case 0:
        {
            // The moment: it on their floor a little behind the way, so that it comes after him close behind (a ledge
            // over it hides him until he is down). Gone at with it 140 behind, door 7's first fight was had; with it
            // 250 off and him gone, it didn't come before the one on the next screen had him; with it 42 behind as he
            // let himself down off the ledge the other way, it had him under the ledge. Whichever screen it is far
            // enough behind the way to first.
            const ScrabAt* scrab = world.ScrabOf(mFight.mScrab);
            if (!scrab || scrab->mFighting)
            {
                return TaskStep::Failed("the Scrab to set on another is not about");
            }
            s32 behind = 0;
            mGoing = mFight.mOptions.size();
            for (std::size_t i = 0; i < mFight.mOptions.size() && mGoing == mFight.mOptions.size(); i++)
            {
                const NavNode& landing = nav.Nodes()[mFight.mOptions[i].mLanding];
                behind = (landing.mX - scrab->mX) * (mFight.mOptions[i].mRight ? 1 : -1) * scale;
                if (BehindTheWay(landing.mX, landing.mY, scrab->mX, scrab->mY, mFight.mOptions[i].mRight, scale))
                {
                    mGoing = i;
                }
            }
            if (mGoing == mFight.mOptions.size())
            {
                if (++mWaits > 900)
                {
                    return TaskStep::Failed("no moment the Scrab is just behind the way (it is " + std::to_string(behind) + " behind the last of " + std::to_string(mFight.mOptions.size()) + " landings)");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            const Option& chosen = mFight.mOptions[mGoing];
            bot.Log("the Scrab at " + std::to_string(scrab->mX) + " is " + std::to_string(behind) + " behind the way: off to " + std::to_string(nav.Nodes()[chosen.mRefuge].mX) + "," +
                    std::to_string(nav.Nodes()[chosen.mRefuge].mY) + " with it after him, onto the screen of Scrab#" + std::to_string(chosen.mOther));
            mKilled = world.mScrabsKilled.size();
            mPhase = 1;
            mWaits = 0;
            return Next(bot, lastFailed);
        }
        case 1:
        {
            if (!mGo)
            {
                mGo = GoToNode(going.mRefuge);
                mGo->SetHurry(true);
                mGo->SetPastScrabs(true);
                bot.KeepTo(going.mWay);
                mKept = &bot;
            }
            const TaskStep step = mGo->Next(bot, lastFailed);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mGo.reset();
            bot.KeepTo({});
            mKept = nullptr;
            mPhase = 2;
            mWaits = 0;
            return Next(bot, lastFailed);
        }
        default:
        {
            // Until one of them is dead and the other done with it, or a while
            bool fighting = false;
            for (const ScrabAt& scrab : world.mScrabs)
            {
                fighting = fighting || scrab.mFighting;
            }
            const bool over = world.mScrabsKilled.size() > mKilled && !fighting;
            if (!over && ++mWaits < 600)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log(over ? "the Scrabs have fought: one is dead" : "the Scrabs have not fought");
            return TaskStep::Done();
        }
    }
}

} // namespace BotAe

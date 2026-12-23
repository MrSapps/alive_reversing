#include "../../Domain.hpp"
#include "../TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Planner/DomainHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

void Domain::Builder::BlastAsides(const std::vector<const Entity*>& bombs, std::vector<Goap::Fact>& pre)
{
    // (AO, saving them: a mine's or a UXB's blast takes a Mudokon by it as it takes Abe. The Rupture Farms return's path 16, #6002
    // a cell left of Mine#6022: "Have the Mudokon follow you to the left and tell him to wait. Get some more Spirit Rings and
    // return to clear that bomb out of the way.")
    const NavGraph& nav = mNav;
    if (nav.Input().mIsAe || !mSaves)
    {
        return;
    }
    for (const Entity& mud : mWorld.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || mD.mStart.Get(Key::Mud(mud.mId)) != 0)
        {
            continue;
        }
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        bool hit = false;
        for (const Entity* b : bombs)
        {
            hit = hit || (b->mHalf == mud.mHalf && InBlast(b->CentreX(), b->mY2, mx, my, mud.mHalf));
        }
        if (!hit)
        {
            continue;
        }
        pre.push_back({Key::Aside(mud.mId), 1});
        if (!mAsideBuilt.insert(mud.mId).second)
        {
            continue;
        }
        const s32 at = nav.NodeAt(mx, my, mud.mHalf, 20);
        if (at < 0 || mD.mRegions[at] < 0)
        {
            continue;
        }
        // Where he leads it: the nearest cell of its floor, in its region, out of the reach of every bomb of the path by a margin
        // (it stops behind him, a cell or two nearer to where it came from). Else, in a room too small for that, the cell whose
        // rest cell (a cell behind him on its side) is furthest out of the reach, if that is out by a little (the Rupture Farms
        // return's path 16, #10005 led from by Mine#10011 to the wall cell 3362: it stopped at 3387, 126 off the mine, and the
        // blast took none of the room's three). Never over a bomb, which its step sets off.
        const s32 cell = NavGraph::GridStep(mud.mHalf);
        const s32 scale = mud.mHalf ? 2 : 1;
        s32 stage = -1;
        s32 tight = -1;
        s32 tightOff = 0;
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mLine != nav.Nodes()[at].mLine || mD.mRegions[n] != mD.mRegions[at] || c.mHazard || c.mRide || c.mTrapDoor >= 0 || nav.AtScreenEdge(n) || c.mX == mx)
            {
                continue;
            }
            const s32 restX = c.mX + (mx > c.mX ? cell : -cell);
            bool clear = true;
            bool over = false;
            s32 restOff = 1 << 30;
            for (const Entity& b : mWorld.mEntities)
            {
                const bool bomb = (b.mKind == EntityKind::eMine || b.mKind == EntityKind::eUxb) && !b.mGone && mWorld.Switch(b.mSwitch) == 0 && b.mHalf == mud.mHalf &&
                                  std::abs(b.mY2 - c.mY) * scale <= 53;
                if (!bomb)
                {
                    continue;
                }
                clear = clear && !InBlast(b.CentreX(), b.mY2, c.mX, c.mY, mud.mHalf, 3 * cell * scale);
                over = over || (b.CentreX() > std::min(mx, c.mX) && b.CentreX() < std::max(mx, c.mX));
                restOff = std::min(restOff, std::abs(b.CentreX() - restX) * scale);
            }
            if (over)
            {
                continue;
            }
            if (clear && (stage < 0 || std::abs(c.mX - mx) < std::abs(nav.Nodes()[stage].mX - mx)))
            {
                stage = n;
            }
            if (restOff > 116 + kAsideRestMargin && restOff > tightOff)
            {
                tight = n;
                tightOff = restOff;
            }
        }
        stage = stage >= 0 ? stage : tight;
        if (stage < 0)
        {
            continue;
        }
        // (AO: a word to a Slig asleep on its screen wakes it (Slig::Brain_Sleeping), and it shoots along its floor: dead first,
        // and no plain lead. The Rupture Farms return's path 16, #10005 by Slig#10002 and Slig#10016 asleep: the hello woke
        // one, Abe and #10005 shot inside 60 frames.)
        std::vector<Goap::Fact> needs{regionFact(at), {Key::Mud(mud.mId), 0}, {Key::Aside(mud.mId), 0}};
        for (const Entity& slig : mWorld.mEntities)
        {
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != mud.mHalf || mD.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            bool near = false;
            for (const s32 n : {at, stage})
            {
                const NavNode& c = nav.Nodes()[n];
                near = near || (std::abs(sy - c.mY) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(sx, sy - 5));
            }
            if (near)
            {
                needs.push_back({Key::Mud(slig.mId), 2});
            }
        }
        DomainStep step;
        step.mKind = StepKind::eMudAside;
        step.mEntity = mud.mId;
        step.mEdge = stage;
        add("Lead Mudokon#" + std::to_string(mud.mId) + " out of the blast to " + std::to_string(nav.Nodes()[stage].mX) + "," + std::to_string(nav.Nodes()[stage].mY) + " and have it wait",
            needs, {{Key::Aside(mud.mId), 1}, regionFact(stage)}, 300, step);
    }
}

// AE, saving them, the Brewery only (World::mBrewery): laughing gas whose switch a lever turns on sends the Mudokons in it
// running about, and a Greeter or Slog on their floor kills them. The levers (and the rescues) wait for those to be
// dead, where something in the plan kills them. A Slig a lever calls (StepKind::eSligCall) shoots the Greeters and
// Slogs it can walk to: its action gives them dead, and its step lists them (DomainStep::mKill). The brewery's fourth
// Zulag (path 18): "As the Slig, shoot the Greeters ... have Abe bring the 3 Mudokons to the middle screen", and below,
// "shout 'Look out!', pull the lever and shoot. Kill all the Slogs and Sloggies before the laughing gas takes effect
// and the Mudokon runs into them". (sbk61: lever 5002 pulled first, Mudokon#5001 ran onto the Slogs, 481 deaths.)
void Domain::Builder::GasHazards()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe)
    {
        return;
    }
    const auto isHazard = [](const Entity& h)
    {
        return (h.mKind == EntityKind::eGreeter || h.mKind == EntityKind::eSlog) && !h.mGone;
    };
    struct GatedKill
    {
        std::size_t mAction = 0;
        std::vector<Goap::Fact> mNeeds;
        std::vector<u32> mKill;
    };
    std::vector<GatedKill> gated;
    for (const Entity& h : world.mEntities)
    {
        if ((h.mKind == EntityKind::eGreeter || h.mKind == EntityKind::eSlog) && h.mGone)
        {
            d.mStart.Set(Key::Mud(h.mId), 2);
        }
    }
    // The Slig a lever calls: what it can walk to and shoot
    for (std::size_t ai = 0; ai < d.mActions.size(); ai++)
    {
        Goap::Action& a = d.mActions[ai];
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()) || d.mSteps[a.mTag].mKind != StepKind::eSligCall)
        {
            continue;
        }
        DomainStep& step = d.mSteps[a.mTag];
        const Entity* made = world.Find(step.mOther);
        const s32 lands = made ? SligNode(nav, *made) : -1;
        if (lands < 0)
        {
            continue;
        }
        for (const Entity& h : world.mEntities)
        {
            if (!isHazard(h) || h.mHalf != made->mHalf || d.mStart.Has({Key::Mud(h.mId), 2}))
            {
                continue;
            }
            const auto near = [&](s32 n)
            {
                const NavNode& at = nav.Nodes()[n];
                return at.mHalf == h.mHalf && std::abs(at.mY - h.mY2) <= 30 && std::abs(at.mX - h.CentreX()) <= 200;
            };
            std::vector<Goap::Fact> gates;
            const bool there = near(lands) || !SligWay(nav, lands, near, &gates, nullptr).empty();
            if (!there)
            {
                continue;
            }
            bool ownGate = false;
            std::vector<Goap::Fact> needs;
            for (const Goap::Fact& g : gates)
            {
                // (a gate open now, or a Slog floor's or hazard's own switch: the Slig shoots its way there. One the
                // action's own lever opens: fine for Slogs, shot after the lever; not for Greeters, shot before it.
                // Any other: a second action that needs it open first.)
                const bool pseudo = g.mKey >= Key::Switch(256) && g.mKey < Key::Mud(0);
                if (pseudo || d.mStart.Has(g))
                {
                    continue;
                }
                if (std::find(a.mEffects.begin(), a.mEffects.end(), g) != a.mEffects.end())
                {
                    ownGate = true;
                }
                else if (std::find(needs.begin(), needs.end(), g) == needs.end())
                {
                    needs.push_back(g);
                }
            }
            if (ownGate && h.mKind == EntityKind::eGreeter)
            {
                continue;
            }
            if (!needs.empty())
            {
                // (Zulag 4's Slig lands behind slam door #4001: "At the gate, pull the lever" first, Abe does)
                bool merged = false;
                for (GatedKill& gk : gated)
                {
                    if (gk.mAction == ai && gk.mNeeds == needs)
                    {
                        gk.mKill.push_back(h.mId);
                        merged = true;
                    }
                }
                if (!merged)
                {
                    gated.push_back({ai, needs, {h.mId}});
                }
                continue;
            }
            const Goap::Fact dead{Key::Mud(h.mId), 2};
            if (std::find(a.mEffects.begin(), a.mEffects.end(), dead) == a.mEffects.end())
            {
                a.mEffects.push_back(dead);
                step.mKill.push_back(h.mId);
                a.mName += std::string(step.mKill.size() == 1 ? ", shooting " : " ") + EntityKindName(h.mKind) + "#" + std::to_string(h.mId);
            }
        }
    }
    // (the second actions, with the gates open first)
    for (const GatedKill& gk : gated)
    {
        const Goap::Action base = d.mActions[gk.mAction];
        DomainStep step = d.mSteps[base.mTag];
        std::vector<Goap::Fact> pre = base.mPre;
        pre.insert(pre.end(), gk.mNeeds.begin(), gk.mNeeds.end());
        std::vector<Goap::Fact> effects = base.mEffects;
        std::string name = base.mName + (step.mKill.empty() ? ", with the gate open, shooting" : ", with the gate open, also");
        for (u32 id : gk.mKill)
        {
            const Entity* h = world.Find(id);
            effects.push_back({Key::Mud(id), 2});
            step.mKill.push_back(id);
            name += std::string(" ") + EntityKindName(h ? h->mKind : EntityKind::eGreeter) + "#" + std::to_string(id);
        }
        add(name, pre, effects, base.mCost + 100, step);
    }
    // The gassed Mudokons and what on their floor kills them
    for (const Entity& gas : world.mEntities)
    {
        if (gas.mKind != EntityKind::eLaughingGas || gas.mSwitch <= 1 || world.Switch(gas.mSwitch) != 0)
        {
            continue;
        }
        const Goap::Fact on{Key::Switch(gas.mSwitch), 1};
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.CentreX() < gas.mX1 || mud.CentreX() > gas.mX2 || mud.mY2 < gas.mY1 || mud.mY2 > gas.mY2 + 10 ||
                d.mStart.Get(Key::Mud(mud.mId)) != 0)
            {
                continue;
            }
            std::vector<Goap::Fact> deadFirst;
            for (const Entity& h : world.mEntities)
            {
                // (Slogs: they run to the wired ones. Not Greeters: the rescue wants them dead anyway, and the lever of
                // the gate the Slig that shoots them is behind comes first, "At the gate, pull the lever".)
                // (the Brewery's Zulag 4 (path 18): a Greeter in the gas itself, though. Lever#1001 of sw202 pulled before
                // Greeter#1008 at 662 was shot, #1005 ran wired into its beam, and Abe died at the hoist by it till given up.
                // "As the Slig, shoot the Greeters ... (pull the lever by the left Mudokon to drop the gate there)".)
                const bool inGas = h.mKind == EntityKind::eGreeter && GreeterInGas(h.CentreX(), h.mY2, gas.mX1, gas.mX2, gas.mY1, gas.mY2);
                if (!isHazard(h) || (h.mKind != EntityKind::eSlog && !inGas) || h.mHalf != mud.mHalf || std::abs(h.mY2 - mud.mY2) > 30 || std::abs(h.CentreX() - mud.CentreX()) > 900)
                {
                    continue;
                }
                const Goap::Fact dead{Key::Mud(h.mId), 2};
                // (only where something kills it: else as before, the lever may be the way on)
                bool killed = d.mStart.Has(dead);
                for (const Goap::Action& a : d.mActions)
                {
                    killed = killed || std::find(a.mEffects.begin(), a.mEffects.end(), dead) != a.mEffects.end();
                }
                if (killed && !d.mStart.Has(dead))
                {
                    deadFirst.push_back(dead);
                }
            }
            if (deadFirst.empty())
            {
                continue;
            }
            for (Goap::Action& a : d.mActions)
            {
                const DomainStep* st = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? &d.mSteps[a.mTag] : nullptr;
                const bool gasses = std::find(a.mEffects.begin(), a.mEffects.end(), on) != a.mEffects.end();
                const bool rescue = st && st->mKind == StepKind::eRescue && st->mEntity == mud.mId;
                if (!gasses && !rescue)
                {
                    continue;
                }
                for (const Goap::Fact& dead : deadFirst)
                {
                    // (the Slig that pulls it and shoots them after: its own doing)
                    if (std::find(a.mEffects.begin(), a.mEffects.end(), dead) == a.mEffects.end() && std::find(a.mPre.begin(), a.mPre.end(), dead) == a.mPre.end())
                    {
                        a.mPre.push_back(dead);
                    }
                }
            }
        }
    }
}

void Domain::Builder::RockSackThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    s32 node = UseNode(nav, entity, nullptr);
    bool sleeper = false;
    // (AO: not by a Slig asleep on its floor, which the grenade coming out wakes, and it shoots him as he takes it: Zulag
    // 3's Door #3, path 7, the boom machine of 1404 and the Slig asleep at 1453. Grenades from another path for that one.)
    for (const Entity& slig : !nav.Input().mIsAe && node >= 0 ? mWorld.mEntities : NoneOf<Entity>())
    {
        const NavNode& at = nav.Nodes()[node];
        // (where it lies now, or a cell more off its TLV's middle while its screen isn't loaded: Paramonia's path 1, the
        // sack of 2351 and the Slig asleep at 2513 of the TLV 2524..2548, which hears to 6 cells, woke as he came down
        // from the jump into it at 2363 and shot him)
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 &&
            std::abs(sx - at.mX) <= 150 + (slig.mLive ? 0 : NavGraph::GridStep(at.mHalf)) && !mD.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            node = -1;
            sleeper = true;
            break;
        }
    }
    // (AO: one that hangs out past the end of a floor, over a drop: hopped into off that end, a rock comes out and falls to
    // the floor below, where it is picked up (PickUps). The Stock Yards' way back, path 4's sack of 3540,317 past the end of
    // 3312..3487: "enter the lower level and when it's safe, jump into the sack to free a rock". Measured: the hop
    // 3487,317->3587,680 goes through it, and the rock lies at 3562,680 by where he lands. The rock picked up is worth the
    // sack's rock_amount, and the sack gives again whenever he has none (AO RockSack::VUpdate).)
    // (nor that, by the Slig asleep that kept him from it on foot: the rock comes down by it, and its fall and his walk
    // to it wake it. Paramonia's path 1, the hop off 2413,705 through the sack of 2351: the rock at 2387, 126 from the
    // Slig asleep at 2513, and shot as he went for it.)
    if (node < 0 && !sleeper && !nav.Input().mIsAe && entity.mInputs[1] != 1 && entity.mInputs[1] != 2 && entity.mInputs[1] != 3)
    {
        const s32 sx = entity.CentreX();
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& a = nav.Nodes()[e.mFrom];
            const NavNode& b = nav.Nodes()[e.mTo];
            if ((e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump) || a.mHalf != entity.mHalf || a.mRide || b.mY < a.mY || std::abs(entity.mY1 - a.mY) > 30 ||
                (sx - a.mX) * (b.mX - sx) <= 0 || std::abs(sx - a.mX) > 100 / (a.mHalf ? 2 : 1))
            {
                continue;
            }
            step.mKind = StepKind::eRocks;
            step.mEdge = i;
            step.mOther = 1;
            // (not while a rock is out of his hands: it keeps the sack from giving (World::mThrowablesOut). The Stock Yards'
            // way back, path 4: with the sack's rock lying below, he hopped into it again and again for nothing.)
            if (mWorld.mThrowablesOut == 0)
            {
                add("Get rocks from " + name + " on the " + nav.EdgeName(e) + " " + std::to_string(a.mX) + "," + std::to_string(a.mY) + "->" + std::to_string(b.mX) + "," + std::to_string(b.mY),
                    {regionFact(e.mFrom), {Key::kRocks, 0}}, {regionFact(e.mTo), {Key::kRocks, entity.mInputs[0] > 0 ? entity.mInputs[0] : 1}}, 300 + e.mCost, step);
            }
            // (and a rock in hand thrown down off that end first, for the sack to give again: it gives only to one who has
            // none. The rock lies on the floor below by the sack's, and is picked up with it. The Stock Yards' way back, path
            // 4: one of the sack's two gone on the flying mines, the one left kept it from giving the two path 3 wants;
            // spent on a mine instead, the throw missed or killed him.)
            DomainStep away = step;
            away.mOther = 2;
            add("Throw a rock down off " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " for " + name, {regionFact(e.mFrom)}, {}, 150, away);
            mD.mActions.back().mSpend = {Key::kRocks, 1};
            return;
        }
    }
    // (AO: nor a sack of rocks while a rock is out of his hands, World::mThrowablesOut. Meat out is gone once eaten or after
    // a while lying: GetRocksTask waits for it)
    // (AE, saving them: a sack gives nothing while a bone or rock of his is out of his hands (RockSack::VUpdate), but it is
    // planned with all the same: what is out is waited for at the sack, GetRocksTask::WaitsForWhatIsOut. Hiding it left
    // every plan with no refill for the while, and a plan that needed one many steps later failed. The Mines' path 4, ka/k3.)
    if (node >= 0 && (nav.Input().mIsAe || entity.mInputs[1] == 1 || entity.mInputs[1] == 2 || entity.mInputs[1] == 3 || mWorld.mThrowablesOut == 0))
    {
        step.mKind = StepKind::eRocks;
        // (a sack gives nothing to Abe while he has some)
        const u32 what = entity.mInputs[1] == 1 ? Key::kMeat : Key::kRocks;
        // (AO, saving them: dear from a meat sack whose floors, down and along from it, are those of Paramites that team up: what it
        // drops goes to them (GetRocksTask leaves it to one on its level and goes for another sack's), so meat is brought from
        // another first. The Paramonian Temple's path 2, Secret A: sack 15002 over the floor that runs into the tube of the three;
        // the walkthrough loads up "a few screens to the left".)
        // (AO, saving them: and not at all while he is within the pack's reach (their brains run within 1536 of him) of a pack up and about with the sack over their floor: he is among
        // them. Out and back for the sack outside, as the walkthrough has it, not the sack of the secret with the three at the meat by
        // it. Paramonian Temple path 2, inside after a rescue. From outside the pack is where it was left, and the sack is planned.)
        if (mSaves && !nav.Input().mIsAe && entity.mInputs[1] == 1 && mAbeNode >= 0 && PackAwakeNear(nav, mWorld, mAbeNode) && SackOverPack(nav, mWorld, node, true))
        {
            return;
        }
        const s32 cost = mSaves && !nav.Input().mIsAe && entity.mInputs[1] == 1 && SackOverPack(nav, mWorld, node) ? 3000 : 300;
        add(std::string(entity.mInputs[1] == 1 ? "Get meat from " : entity.mInputs[1] == 2 ? "Get a grenade from " : entity.mInputs[1] == 3 ? "Get bones from " : "Get rocks from ") + name, {regionFact(node), {what, 0}}, {{what, entity.mInputs[0] > 0 ? entity.mInputs[0] : 5}}, cost, step);
    }
}

// AE, saving them: a Greeter on a UXB's floor, kept from it by a slam door. The UXB is armed from the cell beside it away
// from the Greeter while the door keeps it off; then, with the door open, he hangs from the ledge over the UXB till the
// beam is on him and pulls up, and it comes after him onto the bomb. Necrum's path 5, secret 12: "activate the UXB, back
// up and run-jump over it to grab the ledge above ... jump to end up hanging over the active UXB again. Wait until the
// Greeter's beam is on you and pull up, prompting the Greeter to chase you and blow himself up."
void Domain::Builder::GreeterUxb(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (!mSaves || !nav.Input().mIsAe || entity.mSwitch <= 1)
    {
        return;
    }
    const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
    if (at < 0)
    {
        return;
    }
    const NavNode& on = nav.Nodes()[at];
    for (const Entity& greeter : world.mEntities)
    {
        if (greeter.mKind != EntityKind::eGreeter || greeter.mGone || greeter.mHalf != entity.mHalf || std::abs(greeter.mY2 - entity.mY2) > 30 || std::abs(greeter.CentreX() - entity.CentreX()) > 300)
        {
            continue;
        }
        // (the slam doors between them on that floor: shut to arm it, open for the lure)
        std::vector<s32> doors;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && f.mSwitch > 1 && f.mHalf == entity.mHalf && f.mY1 <= on.mY && f.mY2 >= on.mY - 40 &&
                f.mX2 >= std::min(greeter.CentreX(), entity.CentreX()) && f.mX1 <= std::max(greeter.CentreX(), entity.CentreX()))
            {
                doors.push_back(static_cast<s32>(&f - nav.Input().mFeatures.data()));
            }
        }
        if (doors.empty())
        {
            continue;
        }
        const s32 away = entity.CentreX() > greeter.CentreX() ? 1 : -1;
        const s32 stand = nav.NodeAt(on.mX + away * NavGraph::GridStep(entity.mHalf), on.mY, entity.mHalf, 12);
        if (entity.mGone && stand >= 0 && stand != at && nav.Nodes()[stand].mLine == on.mLine && !nav.Nodes()[stand].mHazard && !nav.Nodes()[stand].mLow)
        {
            std::vector<Goap::Fact> pre{regionFact(stand), {Key::Mud(greeter.mId), 0}, {Key::Switch(entity.mSwitch), 1}};
            for (s32 k : doors)
            {
                const NavFeature& f = nav.Input().mFeatures[k];
                pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1});
            }
            DomainStep arm = step;
            arm.mKind = StepKind::eDisarm;
            arm.mEdge = stand;
            arm.mOther = 2;
            add("Arm " + name + " for Greeter#" + std::to_string(greeter.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), pre, {{Key::Switch(entity.mSwitch), 0}}, 300, arm);
        }
        // The ledge over it: a hoist down onto its cell
        for (const NavEdge& e : nav.Edges())
        {
            if (e.mKind != EdgeKind::eHoistDown || e.mTo != at)
            {
                continue;
            }
            std::vector<Goap::Fact> pre{regionFact(e.mFrom), {Key::Mud(greeter.mId), 0}, {Key::Switch(entity.mSwitch), 0}};
            for (s32 k : doors)
            {
                const NavFeature& f = nav.Input().mFeatures[k];
                pre.push_back({Key::Switch(f.mSwitch), f.mStartClosed ? 1 : 0});
            }
            DomainStep lure = step;
            lure.mKind = StepKind::eGreeterLure;
            lure.mEdge = e.mFrom;
            lure.mOther = greeter.mId;
            add("Lure Greeter#" + std::to_string(greeter.mId) + " onto " + name + " from the hang at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY), pre,
                {{Key::Mud(greeter.mId), 2}, {Key::Switch(entity.mSwitch), 1}}, 600, lure);
            break;
        }
    }
}

void Domain::Builder::UxbThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    GreeterUxb(entity, name, step);
    if (entity.mGone)
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        // One that is off, lying in the beat of a Slig awake on its floor: slapped on, the Slig walks into it. From a
        // cell beside it, and off that floor before the Slig comes by. (Scrabania's path 1: "sneak to the left and arm
        // the bomb then roll to the right off the ledge. The Slig will eventually trip the bomb".)
        // (gone is off, as its TLV or the live one has it; one blown up is no more there, which the arming finds)
        const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
        for (const Entity& slig : at >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            if (ArmableFor(nav, world, slig) != &entity || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            for (s32 side = -1; side <= 1; side += 2)
            {
                const s32 stand = nav.NodeAt(nav.Nodes()[at].mX + side * NavGraph::GridStep(entity.mHalf), nav.Nodes()[at].mY, entity.mHalf, 12);
                if (stand < 0 || stand == at || nav.Nodes()[stand].mLow || nav.Nodes()[stand].mHazard || nav.Nodes()[stand].mLine != nav.Nodes()[at].mLine)
                {
                    continue;
                }
                // (on the side of it the floor goes off to another on, away from the bomb: off he goes that way as the
                // Slig comes back. Not between it and the end of a floor with no way off: back over the bomb is in the
                // Slig's face. Scrabania's path 1, the floor at 697 walled at 3351: "arm the bomb then roll to the
                // right off the ledge".)
                bool off = false;
                for (s32 cur = stand, guard = 0; cur >= 0 && !off && guard < 64; guard++)
                {
                    s32 next = -1;
                    const NavNode& c = nav.Nodes()[cur];
                    for (s32 k = c.mFirstEdge; k < c.mFirstEdge + c.mEdgeCount; k++)
                    {
                        const NavEdge& w = nav.Edges()[k];
                        const NavNode& to = nav.Nodes()[w.mTo];
                        if (to.mRide || (to.mX - c.mX) * side <= 0)
                        {
                            continue;
                        }
                        if (to.mLine == c.mLine && w.mKind == EdgeKind::eWalk)
                        {
                            next = w.mTo;
                        }
                        else if (to.mLine != c.mLine && (w.mKind == EdgeKind::eFall || w.mKind == EdgeKind::eHoistDown || w.mKind == EdgeKind::eWalk))
                        {
                            off = true;
                        }
                    }
                    // (a hoist down at the floor's end faces back: down from the cell itself)
                    for (s32 k = c.mFirstEdge; k < c.mFirstEdge + c.mEdgeCount && next < 0; k++)
                    {
                        const NavEdge& w = nav.Edges()[k];
                        off = off || (w.mKind == EdgeKind::eHoistDown && !nav.Nodes()[w.mTo].mRide);
                    }
                    cur = next;
                }
                if (!off)
                {
                    continue;
                }
                step.mKind = StepKind::eDisarm;
                step.mEdge = stand;
                step.mOther = 1;
                add("Arm " + name + " for Slig#" + std::to_string(slig.mId) + " from " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), {regionFact(stand), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}}, 400, step);
            }
        }
        return;
    }
    // From the cell on either side of it, on its floor. (One with a UXB of its own is stood in once
    // that is off.)
    const s32 cell = NavGraph::GridStep(entity.mHalf);
    const s32 at = nav.NodeAt(entity.CentreX(), entity.mY2, entity.mHalf, 12);
    for (s32 side = -1; at >= 0 && side <= 1; side += 2)
    {
        const s32 stand = nav.NodeAt(nav.Nodes()[at].mX + side * cell, nav.Nodes()[at].mY, entity.mHalf, 12);
        if (stand < 0 || stand == at)
        {
            continue;
        }
        const NavNode& on = nav.Nodes()[stand];
        // (AO: with a Slig's beat over it, only from the side its shadow is on: from the other he runs past the bomb into the open. The
        // Scrabanian Temple's path 1: the stand of 1314 chosen from far off, the shadow at 1389 across the bomb of 1340.)
        if (!nav.Input().mIsAe && mSaves && BeatWayTask::ShadowFor(nav, world, entity.mHalf, stand, entity.CentreX()) == -1)
        {
            const s32 other = nav.NodeAt(nav.Nodes()[at].mX - side * cell, nav.Nodes()[at].mY, entity.mHalf, 12);
            if (other >= 0 && other != at && BeatWayTask::ShadowFor(nav, world, entity.mHalf, other, entity.CentreX()) >= 0)
            {
                continue;
            }
        }
        // (AE, saving them: or from a trap door beside it that a zone opens by turns, done between its openings:
        // DisarmTask. Necrum's path 5, secret 12: "roll to the UXB, deactivate it, and roll forward before the
        // trapdoor drops away".)
        const bool timedDoor = mSaves && on.mTrapDoor >= 0 && on.mY == nav.Nodes()[at].mY &&
                               Domain::ZoneCycled(nav, nav.Input().mFeatures[on.mTrapDoor].mSwitch, on.mX, on.mY);
        // (low there is no bar to it: it is done crouched, and the doors of secret 12 are under the ledge of 320)
        if ((on.mLow && !timedDoor) || (on.mHazard && on.mClear < 0) || (on.mLine != nav.Nodes()[at].mLine && !timedDoor))
        {
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(stand)};
        std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
        // (from the door: done from the cell before it, which the task rolls onto it from, timed, and it ends on the
        // UXB's cell, rolled on there before the door opens)
        if (timedDoor)
        {
            const s32 before = nav.NodeAt(on.mX + side * cell, on.mY, entity.mHalf, 12);
            if (before < 0 || before == at || nav.Nodes()[before].mTrapDoor >= 0 || (nav.Nodes()[before].mHazard && nav.Nodes()[before].mClear < 0))
            {
                continue;
            }
            pre[0] = regionFact(before);
            // (the cell before it the UXB beside that, off by then: the second of secret 12's, done from 2387 after 2412)
            if (nav.Nodes()[before].mHazard)
            {
                pre.push_back({Key::Switch(nav.Input().mFeatures[nav.Nodes()[before].mClear].mSwitch), 1});
            }
            gives.push_back(regionFact(at));
        }
        if (on.mClear >= 0)
        {
            pre.push_back({Key::Switch(nav.Input().mFeatures[on.mClear].mSwitch), 1});
        }
        // (the nearer of a UXB's two stands by where he is, a little, only for a stand in his own region: from further on, where the steps
        // before it leave him, not where he is when the plan is made, decides. Brewery Ender 1's UXB#3004 from 1687 was put before the
        // crossing it is turned off from 1737 after: 200 frames slower, and the ending's timer came before the exit.)
        step.mKind = StepKind::eDisarm;
        step.mEdge = stand;
        add("Turn off " + name + " from " + std::to_string(on.mX) + "," + std::to_string(on.mY), pre, gives, 260 + (mAbeNode >= 0 && mD.mRegions[mAbeNode] == mD.mRegions[stand] ? std::min<s32>(std::abs(nav.Nodes()[mAbeNode].mX - on.mX) / 25, 40) : 0), step);
    }
}

void Domain::Builder::MineThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (entity.mGone)
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        return;
    }
    // From any region there is a place to throw from
    // A drill that goes where the rock would fly takes most throws: with it stopped first if it can
    // be, and past it as it runs at a price
    // (one per region, the best of its places; and, AO, another of the region only where it wants less: the one first in
    // ThrowSpots' order may be from the mine's own floor past other mines, which have to be gone first, with a throw from a
    // ledge above in that region that wants none. Rupture Farms' path 15, the right pit of mines under the ledge of 213:
    // each was to be thrown at along the floor of 316 from the left pit past the rest, never from the ledge, and no plan
    // ever had their grenades.)
    std::map<std::pair<s32, u32>, std::vector<std::vector<Goap::Fact>>> from;
    const std::vector<ThrowSpot> spots = ThrowSpots(nav, entity.CentreX(), entity.mY2, entity.mHalf, &world);
    for (const ThrowSpot& spot : spots)
    {
        const Entity* drill = spot.mDrill ? world.Find(spot.mDrill) : nullptr;
        if (drill && !(drill->mInputs[0] == 1 && drill->mInputs[2] == 0 && drill->mSwitch > 1))
        {
            drill = nullptr;
        }
        std::vector<Goap::Fact> pre{regionFact(spot.mNode)};
        for (s32 need : spot.mNeeds)
        {
            pre.push_back({Key::Switch(need), 1});
        }
        for (const std::pair<s32, s32>& open : spot.mOpen)
        {
            pre.push_back({Key::Switch(open.first), open.second});
        }
        BlastAsides({&entity}, pre);
        // (AO, saving them: thrown from a cell of the beat of a Slig awake on that floor and screen, out of the shadows: with that Slig
        // dead. RuptureFarms' return path 7: "Blow up Mine#6005 from 3512,1275" on the beat of Slig#6008 needed only the region and was
        // planned before the grenade at it; shot at 3550 three times on every seed and given up.)
        if (!nav.Input().mIsAe && mSaves)
        {
            const NavNode& at = nav.Nodes()[spot.mNode];
            for (const u32 id : BeatSligsOver(nav, world, d, at.mLine, at.mHalf, at.mX, at.mX, -1))
            {
                if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(id), 2}) == pre.end())
                {
                    pre.push_back({Key::Mud(id), 2});
                }
            }
        }
        std::vector<std::vector<Goap::Fact>>& kept = from[{d.mRegions[spot.mNode], drill ? drill->mId : 0}];
        // (AO only: AE's plans past rows of mines are the ones its runs are made with, and with the others had too its
        // Barracks' path 15 went another way, to die at SligLock#2012)
        bool covered = nav.Input().mIsAe && !kept.empty();
        for (const std::vector<Goap::Fact>& k : kept)
        {
            bool subset = true;
            for (const Goap::Fact& f : k)
            {
                subset = subset && std::find(pre.begin(), pre.end(), f) != pre.end();
            }
            covered = covered || subset;
        }
        if (!covered)
        {
            kept.push_back(pre);
            step.mKind = StepKind::eBlow;
            step.mEdge = spot.mNode;
            // (a throw that may miss is taken back and tried again: dearer)
            const s32 cost = spot.mSure ? 300 : 500;
            const std::string blow = "Blow up " + name + " from " + std::to_string(nav.Nodes()[spot.mNode].mX) + "," + std::to_string(nav.Nodes()[spot.mNode].mY);
            if (drill)
            {
                add(blow + " past Drill#" + std::to_string(drill->mId), pre, {{Key::Switch(entity.mSwitch), 1}}, cost + kPastDrillCost, step);
                d.mActions.back().mSpend = {Key::kRocks, 1};
                pre.push_back({Key::Switch(drill->mSwitch), drill->mInputs[1] ? 1 : 0});
            }
            // (and a Slig asleep by it that its blast reaches is dead: SleeperMines)
            std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
            for (const SleeperMine& sleeper : SleeperMines(world))
            {
                if (sleeper.mMine == entity.mId && sleeper.mBlastKills)
                {
                    gives.push_back({Key::Switch(World::HazardSwitch(sleeper.mSlig)), 1});
                }
            }
            add(blow, pre, gives, cost, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
    MineGroupThrows(entity, name, step);
}

// AO, rocks: a throw that sets this mine off and others of its group with it, whatever their blink (ThrowArc::RockMinesSure):
// from that very cell with that very throw (BlowMineTask's kind). The Stock Yards' way back, path 3, the four mines by the
// bird portal: "throw a rock to take out 3 of the bombs by the portal ... stand on the left edge of the screen and throw the
// rock straight up". One rock each, he had none left for path 2's Mine#4010; the up throw from 4361,697 takes three.
void Domain::Builder::MineGroupThrows(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe || !world.mRealRocks)
    {
        return;
    }
    const s32 scale = entity.mHalf ? 2 : 1;
    std::vector<ThrowArc::Point> mines;
    std::vector<s32> switches;
    bool group = false;
    for (const Entity& m : world.mEntities)
    {
        if (m.mKind != EntityKind::eMine || m.mGone || m.mHalf != entity.mHalf)
        {
            continue;
        }
        mines.push_back({m.CentreX(), m.mY2});
        switches.push_back(m.mSwitch);
        group = group || (m.mId != entity.mId && std::abs(m.CentreX() - entity.CentreX()) * scale <= 120 && std::abs(m.mY2 - entity.mY2) * scale <= 20);
    }
    if (!group)
    {
        return;
    }
    const s32 target = static_cast<s32>(std::find(switches.begin(), switches.end(), entity.mSwitch) - switches.begin());
    const s32 cam = nav.CameraOf(entity.CentreX(), entity.mY2 - 5);
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eUp, ThrowSpot::eDown, ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eCrouched};
    std::set<std::pair<s32, std::vector<s32>>> done;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (as ThrowSpots has it: not from a mine's cell or a screen's edge, on the mine's screen)
        if (n.mHalf != entity.mHalf || n.mHazard || n.mRide || nav.AtScreenEdge(static_cast<s32>(i)) || nav.CameraOf(n.mX, n.mY - 5) != cam ||
            std::abs(n.mX - entity.CentreX()) * scale > 450 || std::abs(n.mY - entity.mY2) * scale > 200)
        {
            continue;
        }
        bool hoistTop = false;
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            hoistTop = hoistTop || nav.Edges()[e].mKind == EdgeKind::eHoistDown;
        }
        for (const ThrowSpot::Kind kind : kKinds)
        {
            if ((n.mLow && kind != ThrowSpot::eCrouched) || (hoistTop && kind == ThrowSpot::eCrouched))
            {
                continue;
            }
            // What it does: what it did when last thrown (World::mGroupThrowsSeen), else what it is sure to do, else, dearer, what
            // it does on half the tries or more, else, dearer still, on any. What it does depends on the order the game has the
            // mines in, which a plan can't know, and one that takes only some of them is taken back (BlowMineTask) and planned
            // again as it went. The Stock Yards' way back, path 3: the sure throw from 4436 took only two of the three as the
            // mines were after the run in from the left, and the forward throw from 4411, or the up throw from 4386, took the
            // three; worked out, neither of those took them.
            std::vector<s32> met;
            s32 cost = 300;
            const auto seen = world.mGroupThrowsSeen.find({static_cast<s32>(i), static_cast<s32>(kind)});
            if (seen != world.mGroupThrowsSeen.end())
            {
                for (std::size_t m = 0; m < switches.size(); m++)
                {
                    if (std::find(seen->second.begin(), seen->second.end(), switches[m]) != seen->second.end())
                    {
                        met.push_back(static_cast<s32>(m));
                    }
                }
            }
            else
            {
                met = ThrowArc::RockMinesSure(nav, n.mX, n.mY, n.mHalf, entity.CentreX() < n.mX, kind, mines);
                if (met.size() < 2 || std::find(met.begin(), met.end(), target) == met.end())
                {
                    const std::vector<s32> counts = ThrowArc::RockMinesCounts(nav, n.mX, n.mY, n.mHalf, entity.CentreX() < n.mX, kind, mines);
                    for (const s32 least : {8, 1})
                    {
                        met.clear();
                        for (std::size_t m = 0; m < counts.size(); m++)
                        {
                            if (counts[m] >= least)
                            {
                                met.push_back(static_cast<s32>(m));
                            }
                        }
                        cost = least == 8 ? 450 : 550;
                        if (met.size() >= 2 && std::find(met.begin(), met.end(), target) != met.end())
                        {
                            break;
                        }
                    }
                }
            }
            if (met.size() < 2 || std::find(met.begin(), met.end(), target) == met.end())
            {
                continue;
            }
            // (none of them going up by him)
            bool near = false;
            std::vector<s32> also;
            for (const s32 m : met)
            {
                near = near || (std::abs(mines[static_cast<std::size_t>(m)].mX - n.mX) * scale <= ThrowArc::kBlastX && std::abs(mines[static_cast<std::size_t>(m)].mY - n.mY) * scale <= ThrowArc::kBlastY);
                if (m != target)
                {
                    also.push_back(switches[static_cast<std::size_t>(m)]);
                }
            }
            std::sort(also.begin(), also.end());
            std::vector<s32> key = also;
            key.push_back(-cost);
            if (near || !done.insert({d.mRegions[i], key}).second)
            {
                continue;
            }
            step.mKind = StepKind::eBlow;
            step.mEdge = static_cast<s32>(i);
            step.mOther = 1 + static_cast<u32>(kind);
            step.mAlso = also;
            std::string blow = "Blow up " + name + " from " + std::to_string(n.mX) + "," + std::to_string(n.mY);
            std::vector<Goap::Fact> gives{{Key::Switch(entity.mSwitch), 1}};
            for (std::size_t k = 0; k < also.size(); k++)
            {
                blow += (k == 0 ? " and with it the mines of switch " : ", ") + std::to_string(also[k]);
                gives.push_back({Key::Switch(also[k]), 1});
            }
            add(blow, {regionFact(static_cast<s32>(i))}, gives, cost, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
    step.mOther = 0;
    step.mAlso.clear();
}

// Sligs a flying Slig or a grenade can get at
void Domain::Builder::Grenades()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<GrenadeTarget>& grenadeTargets = mGrenadeTargets;
    // Sligs he can't take over (a security orb on their screen) that a flying Slig can get at: the one a spawner
    // makes is taken over from a cell of its screen where he isn't seen, flown to a place off each Slig's level
    // and its grenades thrown at them. Until one is dead nothing is crossed onto its floor near it
    // (FeatureKind::eDanger). (The Slig Barracks' path 1: "possess the flying Slig. Fly him upwards and blow up
    // the Sligs there".)
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind == EntityKind::eSlig && world.Switch(World::HazardSwitch(slig.mId)))
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(slig.mId)), 1);
        }
    }
    // Sligs he can't take over on a floor with no shadow, in a path with a boom machine: a grenade from it is
    // thrown onto the floor of each, from each stretch of floor there is a place to throw from on. Until one is
    // dead nothing is crossed onto its floor (FeatureKind::eDanger). (The Barracks' path 1: "From the shadows on
    // the far left, toss the grenade to the middle ledge... Stand on the middle ledge and toss it to the Slig at
    // the top".)
    for (const Entity& orb : world.mEntities)
    {
        if (orb.mKind == EntityKind::eSecurityOrb && orb.mGone)
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(orb.mId)), 1);
        }
    }
    // AO: a Slig on the floor under a trap door, with a boom machine in the path: a grenade thrown onto the door from by the
    // lever that opens it, and dropped onto the Slig's floor as it walks in under (TrapGrenadeTask). Zulag 2's path 3: the
    // Slig asleep at 2531 by the lift's lever under the claw of 2327, the trap door of 2425 and its lever of 2526.
    bool aoMachine = false;
    for (std::size_t k = 0; !nav.Input().mIsAe && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        aoMachine = aoMachine || (world.mEntities[k].mKind == EntityKind::eRockSack && !world.mEntities[k].mGone &&
                                  static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
    }
    for (std::size_t fi = 0; aoMachine && fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& trap = nav.Input().mFeatures[fi];
        if (trap.mKind != FeatureKind::eTrapDoor || trap.mSwitch <= 1)
        {
            continue;
        }
        const s32 trapX = (trap.mX1 + trap.mX2) / 2;
        for (const Entity& lever : world.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch != trap.mSwitch || lever.mHalf != trap.mHalf)
            {
                continue;
            }
            bool faceLeft = false;
            const s32 use = UseNode(nav, lever, &faceLeft);
            if (use < 0 || std::abs(nav.Nodes()[use].mY - trap.mY1) > 20)
            {
                continue;
            }
            const NavNode& at = nav.Nodes()[use];
            const bool left = trapX < at.mX;
            s32 kind = -1;
            for (ThrowSpot::Kind k : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eDown})
            {
                const ThrowArc::Flight f = ThrowArc::Grenade(nav.Input(), at.mX, at.mY, at.mHalf, left, k);
                const ThrowArc::Point& end = f.mPoints.back();
                if (kind < 0 && end.mX >= trap.mX1 && end.mX <= trap.mX2 && std::abs(end.mY - at.mY) <= 6)
                {
                    kind = static_cast<s32>(k);
                }
            }
            for (const Entity& slig : kind >= 0 ? world.mEntities : NoneOf<Entity>())
            {
                const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != trap.mHalf || sy - trap.mY1 < 60 || sy - trap.mY1 > 160 ||
                    std::abs(sx - trapX) > 200 || d.mStart.Has({Key::Mud(slig.mId), 2}))
                {
                    continue;
                }
                DomainStep drop;
                drop.mKind = StepKind::eTrapGrenade;
                drop.mEntity = slig.mId;
                drop.mOther = lever.mId;
                drop.mEdge = use;
                // (the trap door's feature and the throw: fi * 16 + kind)
                drop.mTarget = static_cast<u32>(fi) * 16 + static_cast<u32>(kind);
                add("Drop a grenade through the trap door of " + std::to_string(trapX) + " on Slig#" + std::to_string(slig.mId), {regionFact(use), {Key::Mud(slig.mId), 0}},
                    {{Key::Mud(slig.mId), 2}, {Key::Switch(World::HazardSwitch(slig.mId)), 1}}, 700, drop);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
        }
    }
    grenadeTargets = GrenadeTargets(nav.Input(), world, &nav);
    // (AO, one asleep: only where a way down lands where it wakes, LandsBySlig; elsewhere it is gone by quietly, as ever)
    std::set<u32> woken;
    for (const GrenadeTarget& target : grenadeTargets)
    {
        // (or by a portal whose chant wakes it, WokenByPortal)
        const Entity* sleeper = target.mAsleepAo ? world.Find(target.mSlig) : nullptr;
        if (sleeper && WokenByPortal(nav.Input(), world, *sleeper))
        {
            woken.insert(target.mSlig);
        }
        for (std::size_t i = 0; target.mAsleepAo && woken.count(target.mSlig) == 0 && i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            std::vector<u32> ids;
            if (e.mKind == EdgeKind::eHop && LandsBySlig(nav, world, e, &ids) && std::find(ids.begin(), ids.end(), target.mSlig) != ids.end())
            {
                woken.insert(target.mSlig);
            }
        }
    }
    grenadeTargets.erase(std::remove_if(grenadeTargets.begin(), grenadeTargets.end(), [&woken](const GrenadeTarget& t) { return t.mAsleepAo && woken.count(t.mSlig) == 0; }),
                         grenadeTargets.end());
    for (const GrenadeTarget& target : grenadeTargets)
    {
        const Entity* slig = world.Find(target.mSlig);
        std::set<s32> from;
        for (const GrenadeShot& shot : target.mShots)
        {
            const s32 node = slig ? nav.NodeAt(shot.mX, shot.mY, slig->mHalf, 12) : -1;
            // (saving them: not one that gets a Mudokon still to be saved, GrenadeGetsMud)
            if (node < 0 || (mSaves && GrenadeGetsMud(nav.Input(), world, target, shot, slig->mHalf)) || !from.insert(d.mRegions[node]).second)
            {
                continue;
            }
            DomainStep toss;
            toss.mKind = StepKind::eGrenade;
            toss.mEntity = target.mSlig;
            toss.mEdge = node;
            // (from where he isn't seen before anywhere else)
            // (a security orb over that floor is not got with it: tried in the Barracks' path 7, where the one at
            // 450,40 hangs 40 to 60 over the floor the grenade went off on at 435 and was still there. The
            // walkthrough has it thrown "on the fifth beep", to go off in the air by the orb: not built.)
            // (AO: and it dead, which a lever it lies by waits on: Zulag 2's path 3, the lever of 3450)
            std::vector<Goap::Fact> blown{{Key::Switch(World::HazardSwitch(target.mSlig)), 1}};
            if (!nav.Input().mIsAe)
            {
                blown.push_back({Key::Mud(target.mSlig), 2});
                // (a spawner's chasing Slig dead is what its screen's floors wait on: ChaseSpawnSwitch and ChaseZoneSwitch, given to every
                // action that kills it by ChaseKillsOpenItsFloors)
            }
            // (AO, from the screen over its own: a way of last resort, a drop in onto its floor after the grenade and back up
            // again; dearer than taking over a Slig to shoot it, which Rupture Farms' path 15 has first)
            const bool above = target.mFloorY - shot.mY > 200;
            // (and one asleep from a floor level with it: as dear, a way of last resort too)
            const bool asleepLevel = target.mAsleepAo && !above;
            // (AO: one that goes off on the screen of a claw whose alarm lets out Sligs sets it off, as the orbs' bursts above:
            // dear, so that another way wins, but not refused, as the Slig may be in the way of the only one. The Rupture Farms
            // return's path 4: the grenade for Slig#4004 from 2462 let the claw's Sligs out, and he got away up to 2463,674.)
            const s32 alarmCost = OnAlarmCam(nav, world, shot.mLandX, target.mFloorY) ? 2000 : 0;
            // (AO, saving them: one a zone lets out, not out yet: with the zone's switch on first, GrenadeTarget::mLetOut)
            std::vector<Goap::Fact> tossPre{regionFact(node)};
            if (target.mLetOut > 1)
            {
                tossPre.push_back({Key::Switch(target.mLetOut), 1});
            }
            // (AO, saving them: one gone in after, GrenadeShot::mOffScreen, where the way in comes down into a zone that lets out
            // spawners' Sligs which walk no chase, or onto their floor: with those dead first, as a crossing there (SpawnedSligsLevel).
            // The Rupture Farms return's path 15: the grenade for Slig#18002 from 5562,792, in after it down the hole into the zone of
            // switch 60.)
            const s32 wayIn = !nav.Input().mIsAe && mSaves && shot.mOffScreen && slig ? WayOntoScreen(nav, node, nav.CameraOf(slig->CentreX(), target.mFloorY - 5), slig->mHalf, shot.mLandX) : -1;
            for (const u32 id : wayIn >= 0 ? SpawnedSligsLevel(nav, world, nav.Nodes()[nav.Edges()[static_cast<std::size_t>(wayIn)].mTo], true) : std::vector<u32>{})
            {
                const Entity* spawner = world.Find(id);
                if (spawner && spawner->mInputs[0] != 1 && id != target.mSlig && !d.mStart.Has({Key::Mud(id), 2}))
                {
                    tossPre.push_back({Key::Mud(id), 2});
                }
            }
            // (AO, saving them: from a floor a Slig that comes after him walks down onto off its ledge, SwapSpotOf, with that one
            // dead first: it is down on him before the grenade has gone off. The Rupture Farms return's path 15: the grenade
            // for Slig#12004 from 4536,795 under the ledge of Slig#11006, which came down at 4502 and had him.)
            for (const u32 chaser : mSaves && !nav.Input().mIsAe ? ChasersOver(nav, world, node) : std::vector<u32>())
            {
                if (chaser != target.mSlig && !d.mStart.Has({Key::Mud(chaser), 2}) && std::find(tossPre.begin(), tossPre.end(), Goap::Fact{Key::Mud(chaser), 2}) == tossPre.end())
                {
                    tossPre.push_back({Key::Mud(chaser), 2});
                }
            }
            // (AO, saving them: for a spawner's Slig that is out after him and seen awake, a way of last resort too: it is looking
            // for him, and the way to the throw is in its sight more often than not. The Rupture Farms return's path 15, the
            // grenade for Slig#3009 from 4462,316 under its platform, the way there over the floor of 4486..4561,213 beside it:
            // six deaths each time, with the take-over from 4636,316 the way that works.)
            bool afterHim = false;
            for (const SligAt& at : mSaves && !nav.Input().mIsAe && slig && slig->mSwitch > 1 && slig->mInputs[0] == 1 ? world.mSligs : NoneOf<SligAt>())
            {
                afterHim = afterHim || (at.mId == slig->mId && !at.mAsleep && !at.mPossessed);
            }
            add("Throw a grenade at Slig#" + std::to_string(target.mSlig) + " from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY), tossPre, blown,
                (above || asleepLevel || afterHim ? 1200 : shot.mHidden ? 400 : 600) + alarmCost, toss);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

// AO: a Slig by a timed mine on its floor, got with the mine: to the cell beside it on the far side from the Slig, crouched
// (by a roll, under the low ceiling there), the mine slapped, and back out of its blast at a roll while it ticks. The Rupture
// Farms return's path 4: "Quickly roll into the tube and arm the bomb and roll back out. The Slig will wake up but only in
// time to die and not shoot you." Measured: rolled from 3337 to 3562 and the mine of 3587 slapped, back at 3437; the Slig of
// 3612, woken by the roll, gone as it shot, him untouched. The same with the Slig woken by the alarm before he came.
void Domain::Builder::TimedMines()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& slig : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
    {
        s32 arm = -1;
        s32 retreat = -1;
        const Entity* mine = slig.mKind == EntityKind::eSlig ? TimedMineFor(nav, world, slig, &arm, &retreat) : nullptr;
        if (!mine || d.mRegions[arm] < 0 || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eArmMine;
        step.mTarget = slig.mId + 1;
        step.mEntity = mine->mId;
        step.mEdge = arm;
        step.mOther = static_cast<u32>(retreat);
        // (from the cell it is rolled in from and back to, ArmMineTask: the roll in wakes the Slig (SleeperWokenLanding), so
        // the cells of the tube are another region than that one, got to only by waking it)
        const s32 from = d.mRegions[retreat] >= 0 ? retreat : arm;
        add("Arm TimedMine#" + std::to_string(mine->mId) + " from " + std::to_string(nav.Nodes()[arm].mX) + "," + std::to_string(nav.Nodes()[arm].mY) + " for Slig#" +
                std::to_string(slig.mId),
            {regionFact(from)}, {{Key::Mud(slig.mId), 2}}, 300, step);
    }
    // (and a Slog the map has asleep on the far side of a timed mine on its floor: the mine slapped from the cell beside it
    // away from the Slog, and off at a run, which wakes the Slog; it comes after him and is at the mine as it goes off
    // (ArmMineTask's slog). paramonia_temple path 7: "Crouch and arm the bomb then roll/run to the right. The Slog will wake
    // up and chase you arriving at the bomb about the same time it goes off." The mine of 411 ticks 60 frames, the Slog of
    // 291; measured, ran from 440 to 590 and it was gone.)
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        const s32 sx = slog.CentreX();
        for (const Entity& mine : world.mEntities)
        {
            const s32 mx = mine.CentreX();
            if (mine.mKind != EntityKind::eTimedMine || mine.mGone || mine.mHalf != slog.mHalf || std::abs(mine.mY2 - slog.mY2) > 20 || std::abs(mx - sx) < 60 ||
                std::abs(mx - sx) > 200 || mine.mInputs[0] <= 0 || mine.mInputs[0] > 90)
            {
                continue;
            }
            const s32 away = mx > sx ? 1 : -1;
            const s32 arm = nav.NodeAt(mx + away * NavGraph::GridStep(slog.mHalf), slog.mY2, slog.mHalf, 12);
            if (arm < 0 || d.mRegions[arm] < 0)
            {
                continue;
            }
            // (and on along that floor out of its blast, as far as he ran)
            s32 back = -1;
            for (std::size_t n = 0; n < nav.Nodes().size() && back < 0; n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mLine == nav.Nodes()[arm].mLine && !c.mHazard && (c.mX - mx) * away >= 170 && (c.mX - mx) * away < 200)
                {
                    back = static_cast<s32>(n);
                }
            }
            if (back < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eArmMine;
            step.mEntity = mine.mId;
            step.mEdge = arm;
            step.mOther = static_cast<u32>(back);
            step.mSetSlog = slog.mId + 1;
            add("Arm TimedMine#" + std::to_string(mine.mId) + " from " + std::to_string(nav.Nodes()[arm].mX) + "," + std::to_string(nav.Nodes()[arm].mY) + " for Slog#" +
                    std::to_string(slog.mId),
                {regionFact(arm)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 300, step);
            break;
        }
    }
}

// AO's ring Mudokons: hello, and its code back, from beside it: the ring's power, or its lever pulled. And with the
// ring's power, a chant on a screen with bombs blows them up. (Scrabania's path 2: "obtain the Spirit Rings by saying
// 'Hello' then repeating the following whistles ... head right and chant to eliminate the mine"; "Say 'Hello' then
// offer up the password ... to make him pull the lever".)
// A rock lying on a floor: from the cell on it, crouched (Abe::Motion_21_StandToCrouch picks up what is under him)
void Domain::Builder::PickUps()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    for (const RockAt& rock : world.mLooseRocks)
    {
        const s32 cell = nav.NodeAt(rock.mX, rock.mY, rock.mHalf, 12);
        if (cell < 0 || nav.Nodes()[cell].mHazard || nav.Nodes()[cell].mRide || std::abs(nav.Nodes()[cell].mX - rock.mX) > NavGraph::GridStep(rock.mHalf) / 2)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::ePickUp;
        step.mEdge = cell;
        const std::size_t index = static_cast<std::size_t>(&rock - world.mLooseRocks.data());
        add("Pick up the rock at " + std::to_string(rock.mX) + "," + std::to_string(rock.mY), {regionFact(cell), {Key::kRocks, world.mRocks}, {Key::RockTaken(index), 0}},
            {{Key::kRocks, world.mRocks + 1}, {Key::RockTaken(index), 1}}, 150, step);
    }
}

// AO: a way past flying mines that never leave the time for it (GoToTask, World::mMineBlocked): rocks thrown at them from
// where he stands before it, each as one comes to where the rock goes (RockBombsTask). A rock sets one off
// (MovingBomb::VOnThrowableHit) and its blast takes those by it. The Stock Yards' way back, path 4: "Four mines are
// circling in a pretty cool pattern. If you are good you can take all four out with the 2 rocks you brought with you."
// (one rock to the plan: what is left is planned for again once it has gone up)
void Domain::Builder::FlyingMineRocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // (not where what he throws is grenades: one goes through a flying mine and off where it lands. Zulag 3's Door #2,
    // path 5, the mines of the lever of 329: 4 deaths "with rocks" that were the boom machine's grenades.)
    if (nav.Input().mIsAe || !world.mRealRocks)
    {
        return;
    }
    std::set<std::pair<s32, std::vector<u32>>> done;
    for (const auto& blocked : world.mMineBlocked)
    {
        if (blocked.first < 0 || blocked.first >= static_cast<s32>(nav.Edges().size()))
        {
            continue;
        }
        // (from a cell or two back from where the way past them begins, on its floor and in its region: there the mines
        // come round within reach of his arm as he throws, which is wider than he is. The Stock Yards' way back, path 4: at
        // 4461 the four that circle by the way out come to 4491, and he stood there with the rock in his hand till one had
        // him.)
        s32 from = nav.Edges()[blocked.first].mFrom;
        {
            const NavNode& start = nav.Nodes()[from];
            const s32 back = nav.Edges()[blocked.first].mLeft ? 1 : -1;
            const s32 cell = NavGraph::GridStep(start.mHalf);
            for (s32 k = 2; k >= 1; k--)
            {
                const s32 n = nav.NodeAt(start.mX + back * k * cell, start.mY, start.mHalf, 12);
                if (n >= 0 && nav.Nodes()[n].mLine == start.mLine && !nav.Nodes()[n].mHazard && !nav.AtScreenEdge(n) && mD.mRegions[n] == mD.mRegions[from])
                {
                    from = n;
                    break;
                }
            }
        }
        std::vector<Goap::Fact> gives;
        std::vector<u32> live;
        for (const u32 id : blocked.second)
        {
            const Entity* bomb = world.Find(id);
            if (bomb && world.Switch(bomb->mSwitch) == 0)
            {
                gives.push_back({Key::Switch(bomb->mSwitch), 1});
                live.push_back(id);
            }
        }
        if (gives.empty() || !done.insert({from, live}).second)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRockBombs;
        step.mEdge = from;
        add("Blow up the " + std::to_string(live.size()) + " flying mines by " + std::to_string(nav.Nodes()[nav.Edges()[blocked.first].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[blocked.first].mTo].mY) +
                " with rocks from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY),
            {regionFact(from)}, gives, 300, step);
        mD.mActions.back().mSpend = {Key::kRocks, 1};
    }
    // (and a flying mine going round the screen of a sack hopped into (RockSackThing), while it goes: from the cell of the
    // floor hopped off that is farthest from it on that screen, step.mOther 3, which Bot::Replan sees to before stocking up
    // there. Timed, the hops and the ways to and from the sack died to it again and again, and he left with a rock short.
    // The Stock Yards' way back, path 4: "Pick up the rock and climb back up on the left. You can now throw the rock and take
    // out the hovering mine. Make sure you are standing far to the left so the shockwave doesn't kill you.")
    std::set<s32> sackEdges;
    for (const DomainStep& sack : mD.mSteps)
    {
        if (sack.mKind == StepKind::eRocks && (sack.mOther == 1 || sack.mOther == 2) && sack.mEdge >= 0 && sack.mEdge < static_cast<s32>(nav.Edges().size()))
        {
            sackEdges.insert(sack.mEdge);
        }
    }
    for (const s32 edge : sackEdges)
    {
        const s32 offNode = nav.Edges()[edge].mFrom;
        const NavNode& off = nav.Nodes()[offNode];
        const s32 cam = nav.CameraOf(off.mX, off.mY - 5);
        bool going = false;
        for (const BombCycle::Seen& seen : world.mBombs)
        {
            going = going || (seen.mHalf == off.mHalf && nav.CameraOf(seen.mX / 256, seen.mY / 256 - 5) == cam);
        }
        std::vector<Goap::Fact> gives;
        std::vector<u32> live;
        s32 bombX = 0;
        s32 bombY = 0;
        for (const Entity& bomb : going ? world.mEntities : NoneOf<Entity>())
        {
            if (bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && world.Switch(bomb.mSwitch) == 0 && bomb.mHalf == off.mHalf && nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5) == cam)
            {
                gives.push_back({Key::Switch(bomb.mSwitch), 1});
                live.push_back(bomb.mId);
                bombX = bomb.CentreX();
                bombY = bomb.mY2;
            }
        }
        if (gives.empty())
        {
            continue;
        }
        // (the farthest on the floor hopped off, else in its region)
        s32 from = -1;
        s32 fromDist = -1;
        for (s32 pass = 0; pass < 2 && from < 0; pass++)
        {
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& at = nav.Nodes()[n];
                if (at.mHalf != off.mHalf || at.mHazard || at.mRide || at.mLow || nav.AtScreenEdge(n) || nav.CameraOf(at.mX, at.mY - 5) != cam || mD.mRegions[n] != mD.mRegions[offNode] ||
                    (pass == 0 && at.mLine != off.mLine))
                {
                    continue;
                }
                const s32 dist = std::abs(at.mX - bombX) + std::abs(at.mY - bombY);
                if (dist > fromDist)
                {
                    from = n;
                    fromDist = dist;
                }
            }
        }
        if (from < 0 || !done.insert({from, live}).second)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eRockBombs;
        step.mEdge = from;
        step.mOther = 3;
        add("Blow up the " + std::to_string(live.size()) + " flying mines by the rock sack hopped into off " + std::to_string(off.mX) + "," + std::to_string(off.mY) + " with rocks from " +
                std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY),
            {regionFact(from)}, gives, 300, step);
        mD.mActions.back().mSpend = {Key::kRocks, 1};
    }
}

// AO: a rolling ball let go by stepping on its plate (GameView's LinkRollingBalls), and outrun: it rolls along that floor,
// crushing what is on it, so from the plate at a run the way it goes to the nearest hoist up off that floor, and up.
// From the cell before the plate on that side. The Paramonian Temple's path 2: "The Paramites will run toward the meat and
// trip a huge stone disk which will starting rolling towards them and YOU ... Retreat to the left screen and jump to that
// ledge as the stone rolls beneath you." Measured: on the plate at 5485,324, at a run from there to 4586 and up the hoist,
// hung from it at frame 72 after the plate, the ball under him some ten frames later; walked the last cells, crushed.
void Domain::Builder::RollingBalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& ball : world.mEntities)
    {
        if (ball.mKind != EntityKind::eRollingBall || ball.mSwitch <= 1 || ball.mInputs[6] != 1 || ball.mInputs[1] <= 1 || world.Switch(ball.mSwitch) != 0 ||
            world.Switch(ball.mInputs[1]) != 0)
        {
            continue;
        }
        const s32 plate = nav.NodeAt((ball.mInputs[2] + ball.mInputs[3]) / 2, ball.mInputs[4], ball.mHalf, 30);
        if (plate < 0)
        {
            continue;
        }
        const s32 dir = ball.mInputs[0];
        const NavNode& on = nav.Nodes()[plate];
        // (the side the ball comes from is the far one: he comes to the plate from the side it rolls on to)
        if ((ball.CentreX() - on.mX) * dir > 0)
        {
            continue;
        }
        const s32 before = nav.NodeAt(on.mX + dir * NavGraph::GridStep(on.mHalf), on.mY, on.mHalf, 6);
        if (before < 0 || mD.mRegions[before] < 0)
        {
            continue;
        }
        s32 best = -1;
        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eHoistUp || from.mHalf != on.mHalf || std::abs(from.mY - on.mY) > 10 || (from.mX - on.mX) * dir <= 0 || to.mY > on.mY - 50 ||
                (best >= 0 && std::abs(from.mX - on.mX) >= std::abs(nav.Nodes()[nav.Edges()[best].mFrom].mX - on.mX)))
            {
                continue;
            }
            best = i;
        }
        if (best < 0)
        {
            continue;
        }
        const NavEdge& up = nav.Edges()[best];
        // (and a Paramite on that floor on the way back, off the plate's screen, busy with meat or dead: one on its own backs
        // off from him as he goes to the plate, over the screen's edge onto the plate's, and two there go for him together.
        // The Paramonian Temple's path 2: the one of camera 11 came on ahead of him into camera 12 and they killed him by
        // the plate, six times. "Throw the meat to occupy the Paramite ... Continue to the next screen".)
        std::vector<Goap::Fact> pre{regionFact(before)};
        const s32 footX = nav.Nodes()[up.mFrom].mX;
        const s32 plateCam = nav.CameraOf(on.mX, on.mY - 5);
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mHalf == on.mHalf && std::abs(para.mY2 - on.mY) <= 30 &&
                para.mX1 >= std::min(footX, on.mX) - 200 && para.mX1 <= std::max(footX, on.mX) && nav.CameraOf(para.mX1, para.mY2 - 5) != plateCam)
            {
                pre.push_back({Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1});
            }
        }
        DomainStep step;
        step.mKind = StepKind::eRollBall;
        step.mEntity = ball.mId;
        step.mEdge = best;
        step.mOther = static_cast<u32>(before);
        add("Set off RollingBall#" + std::to_string(ball.mId) + " from the plate at " + std::to_string(on.mX) + "," + std::to_string(on.mY) + " and up at " +
                std::to_string(nav.Nodes()[up.mFrom].mX) + " out of its way",
            pre, {{Key::Switch(ball.mSwitch), 1}, {Key::Switch(ball.mInputs[1]), 1}, regionFact(up.mTo)}, 400, step);
    }
}

// Security orbs to be blown up
void Domain::Builder::Orbs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<GrenadeTarget>& grenadeTargets = mGrenadeTargets;
    for (const OrbTarget& target : OrbTargets(nav.Input(), world, &nav))
    {
        const Entity* orb = world.Find(target.mOrb);
        // (AO: not with a Slig asleep at its level on the blast's screen, which the bang wakes, and it shoots him
        // where he threw from. Zulag 2's path 2, the claw of 2327 and the Slig asleep at 2538: taken over instead.)
        bool sleeper = false;
        const s32 blastX = target.mBomb ? target.mBombX : orb ? orb->CentreX() : 0;
        const s32 blastY = target.mBomb ? target.mBombY : orb ? orb->mY2 : 0;
        for (const Entity& slig : !nav.Input().mIsAe && (orb || target.mBomb) ? world.mEntities : NoneOf<Entity>())
        {
            sleeper = sleeper || (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState == 1 && slig.mSwitch <= 1 && std::abs(slig.mY2 - blastY) <= 120 &&
                nav.CameraOf(slig.CentreX(), slig.mY2 - 5) == nav.CameraOf(blastX, blastY - 5) && !d.mStart.Has({Key::Mud(slig.mId), 2}));
        }
        // (AO: nor on the screen of a claw whose alarm lets out Sligs: the blast is a shot to it (AirExplosion broadcasts
        // kEventShooting), and the claw sets the alarm off before the blast gets it. The Rupture Farms return's path 9: the
        // claw of 1348 burst from 1289 to stock up, the three Sligs of its alarm came down and shot him on his way back.)
        if (sleeper || (!target.mBomb && orb && OnAlarmCam(nav, world, blastX, blastY)))
        {
            continue;
        }
        std::set<s32> from;
        for (const OrbShot& shot : target.mShots)
        {
            const s32 node = orb ? nav.NodeAt(shot.mX, shot.mY, orb->mHalf, 12) : -1;
            if (node < 0 || !from.insert(d.mRegions[node]).second)
            {
                continue;
            }
            DomainStep toss;
            toss.mKind = StepKind::eGrenadeOrb;
            toss.mEntity = target.mOrb;
            toss.mEdge = node;
            // (a Slig a grenade is for on the floor it is thrown from: that one first)
            std::vector<Goap::Fact> pre{regionFact(node)};
            for (const GrenadeTarget& slig : grenadeTargets)
            {
                if (slig.mFloorY == shot.mY && shot.mX >= slig.mLineX1 && shot.mX <= slig.mLineX2)
                {
                    pre.push_back({Key::Switch(World::HazardSwitch(slig.mSlig)), 1});
                }
            }
            // (a bomb its switch sets going: that on, or it never comes to the stopper)
            for (const NavFeature& m : target.mBomb ? nav.Input().mFeatures : NoneOf<NavFeature>())
            {
                if (m.mKind == FeatureKind::eFlyingMine && m.mId == target.mOrb && m.mA > 1)
                {
                    pre.push_back({Key::Switch(m.mA), 1});
                }
            }
            add(std::string(target.mBomb ? "Burst a grenade by the moving bomb #" : "Burst a grenade by SecurityOrb#") + std::to_string(target.mOrb) + " from " + std::to_string(shot.mX) + "," + std::to_string(shot.mY), pre, {{Key::Switch(World::HazardSwitch(target.mOrb)), 1}}, shot.mHidden ? 450 : 700, toss);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

} // namespace BotAe

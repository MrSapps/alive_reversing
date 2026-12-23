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

namespace Bot {

// The naked Sligs and the armed ones on the floor a Slig taken over walks it shoots: the floor by a locker for
// guns that its way goes along is clear after, and that floor is no gate on its way, it is what clears it. The
// Barracks' Slig Bunks (path 7): "if ever you need another one, pull the lever on the upper left" for the Slig
// that walks to the lever of the electric wall past the locker at 1075, where a crawler has put on pants.
static void LockersCleared(const NavGraph& nav, const World& world, const std::vector<s32>& way, std::vector<Goap::Fact>& pre, std::vector<Goap::Fact>& gives)
{
    for (const Entity& locker : world.mEntities)
    {
        bool along = false;
        for (s32 edge : way)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[edge].mTo];
            along = along || (n.mHalf == locker.mHalf && std::abs(n.mY - locker.mY2) <= 30 && std::abs(n.mX - locker.CentreX()) <= World::kLockerReach);
        }
        if (locker.mKind == EntityKind::ePantsLocker && along)
        {
            gives.push_back({Key::Switch(locker.mSwitch), 1});
            pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(locker.mSwitch), 1}), pre.end());
        }
    }
}

void Domain::Builder::PantsLockerThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const World& world = mWorld;
    Domain& d = mD;
    // (the floor by it is clear as things are)
    if (world.Switch(entity.mSwitch))
    {
        d.mStart.Set(Key::Switch(entity.mSwitch), 1);
    }
}

// A button for naked Sligs with one of them on its floor
void Domain::Builder::NakedSligButtons()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A button for naked Sligs with one of them on its floor: taken over from a cell of its screen that is not
    // on that floor, once no orb is over that screen. (The walkthrough of the Barracks' Slig bunks: "possess a
    // naked Slig, move him in front of the green button controlling the slam doors and hold up".)
    for (const Entity& button : world.mEntities)
    {
        s32 crawlerX = 0;
        if (button.mKind != EntityKind::eSligButton || button.mSwitch <= 1 || !CrawlerFor(nav.Input(), world, button, &crawlerX))
        {
            continue;
        }
        const s32 now = world.Switch(button.mSwitch);
        const s32 after = button.mOp == 0 ? 1 : button.mOp == 1 ? 0 : (now ? 0 : 1);
        if (now == after)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(crawlerX, button.mY2 - 5);
        std::vector<Goap::Fact> orbs;
        for (const Entity& orb : world.mEntities)
        {
            if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == cam)
            {
                orbs.push_back({Key::Switch(World::HazardSwitch(orb.mId)), 1});
            }
        }
        std::set<s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf != button.mHalf || node.mHazard || std::abs(node.mY - button.mY2) <= 45 || nav.CameraOf(node.mX, node.mY - 5) != cam || !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep press;
            press.mKind = StepKind::eCrawlerButton;
            press.mEntity = button.mId;
            press.mEdge = static_cast<s32>(n);
            std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Switch(button.mSwitch), now}};
            pre.insert(pre.end(), orbs.begin(), orbs.end());
            add("Press SligButton#" + std::to_string(button.mId) + " sw" + std::to_string(button.mSwitch) + " with a naked Slig taken over from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre, {{Key::Switch(button.mSwitch), after}}, 900, press);
        }
    }
}

// The Glukkons about, and one a switch calls in that is not about yet (Zulag 1: the lever at 2400 calls one in
// at 2337, and again each time it dies)
std::vector<Domain::Builder::GlukkonSource> Domain::Builder::GlukkonSources() const
{
    std::vector<GlukkonSource> sources;
    for (const GlukkonAt& glukkon : mWorld.mGlukkons)
    {
        sources.push_back({glukkon.mX, glukkon.mY, glukkon.mHalf, glukkon.mPossessed, glukkon.mSpawnSwitch, glukkon.mOut});
    }
    for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
    {
        bool about = false;
        for (const GlukkonAt& glukkon : mWorld.mGlukkons)
        {
            about = about || glukkon.mSpawnSwitch == spawn.mSwitch;
        }
        if (!about)
        {
            sources.push_back({spawn.mX, spawn.mY, spawn.mHalf, false, spawn.mSwitch, false});
        }
    }
    return sources;
}

void Domain::Builder::addForGlukkon(const GlukkonSource& glukkon, const std::string& what, const Goap::Fact& first, std::vector<Goap::Fact> needs, const std::vector<Goap::Fact>& gives, DomainStep step, bool takeOverInOther)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // (one a switch calls in: while that switch is on, which it is no more once it is dead)
    // (not the one he is in: it is here, whatever its switch. Zulag 9's third executive office: through the
    // teleporter the game had set 187 back to 0, and the plan was for another Glukkon.)
    // (nor one out already: a wheel that is on only while turned calls it in and goes off again. Zulag 14's at
    // 675,860.)
    if (glukkon.mSpawn > 1 && !glukkon.mPossessed && !glukkon.mOut)
    {
        needs.push_back({Key::Switch(glukkon.mSpawn), 1});
    }
    if (glukkon.mPossessed)
    {
        // (from where he stands in his trance: a step of his own first is the Glukkon let go of. The
        // Barracks' war room, planned as "off the ledge, then the last lock with the Glukkon".)
        std::vector<Goap::Fact> pre{first};
        if (mAbeNode >= 0)
        {
            pre.push_back(regionFact(mAbeNode));
        }
        pre.insert(pre.end(), needs.begin(), needs.end());
        add(what, pre, gives, 300, step);
        return;
    }
    const s32 cam = nav.CameraOf(glukkon.mX, glukkon.mY - 5);
    std::vector<Goap::Fact> pre{first};
    for (const Entity& orb : world.mEntities)
    {
        if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == cam)
        {
            pre.push_back({Key::Switch(World::HazardSwitch(orb.mId)), 1});
        }
    }
    pre.insert(pre.end(), needs.begin(), needs.end());
    // (one a switch calls in: from off its floor, where it can be: that floor is its Sligs'. Zulag 1: from 2262,460
    // the second time, Abe was shot by the Slig that came down to the lift's floor.)
    std::vector<s32> order;
    for (s32 pass = 0; pass < 2; pass++)
    {
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const bool off = std::abs(nav.Nodes()[n].mY - glukkon.mY) > 40;
            if (glukkon.mSpawn <= 1 ? pass == 0 : off == (pass == 0))
            {
                order.push_back(static_cast<s32>(n));
            }
        }
    }
    const auto watchedAt = [&](const NavNode& node)
    {
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 30 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                return true;
            }
        }
        // (or one a spawner with its switch on drops onto that floor, out yet or not: lever 206 there)
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && world.Switch(e.mSwitch) != 0 && e.mHalf == node.mHalf && e.mY2 < node.mY &&
                nav.CameraOf(e.CentreX(), node.mY - 5) == cam)
            {
                // (the first floor under where it drops, and no other: there, the floor at 1499, not the platform of
                // 1399 beside it)
                s32 land = -1;
                for (const NavNode& other : nav.Nodes())
                {
                    if (other.mHalf == node.mHalf && other.mY > e.mY2 && std::abs(other.mX - e.CentreX()) <= 13 && (land < 0 || other.mY < land))
                    {
                        land = other.mY;
                    }
                }
                if (land >= 0 && std::abs(node.mY - land) <= 30)
                {
                    return true;
                }
            }
        }
        return false;
    };
    bool anyClear = false;
    for (const NavNode& node : nav.Nodes())
    {
        anyClear = anyClear || (node.mHalf == glukkon.mHalf && !node.mHazard && nav.CameraOf(node.mX, node.mY - 5) == cam && !watchedAt(node));
    }
    std::set<s32> from;
    for (const s32 n : order)
    {
        const NavNode& node = nav.Nodes()[n];
        // (not from a lift's platform: his body rides it when the Glukkon has it worked, and the screen shown is
        // still the one he was taken from when he is himself again, as the game has it. Zulag 14: from 412,980 on
        // the lift of 46, he came to at 1400 with 780's screen up, where no chant took a Slig and no Mudokon heard.)
        if (node.mHalf != glukkon.mHalf || node.mHazard || node.mLiftStop >= 0 || nav.CameraOf(node.mX, node.mY - 5) != cam)
        {
            continue;
        }
        // (not from a floor an awake Slig walks on that screen, where there is somewhere else on it: the chant is
        // done in its sight. Zulag 9's second executive office: "pull the lever and immediately jump to the upper
        // platform. Possess the Glukkon"; he waited above for the Slig to leave the floor under him, for good.)
        if ((anyClear && watchedAt(node)) || !from.insert(mD.mRegions[n]).second)
        {
            continue;
        }
        if (takeOverInOther)
        {
            step.mOther = static_cast<u32>(n) + 1;
        }
        else
        {
            step.mEdge = static_cast<s32>(n);
        }
        std::vector<Goap::Fact> at{regionFact(static_cast<s32>(n))};
        at.insert(at.end(), pre.begin(), pre.end());
        add(what + " taken over from " + std::to_string(node.mX) + "," + std::to_string(node.mY), at, gives, 600, step);
    }
}

// A voice lock with a Glukkon on its floor
void Domain::Builder::VoiceLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<GlukkonSource> sources = GlukkonSources();
    // A voice lock with a Glukkon on its floor and nothing shut between them: walked into the lock's box, it says
    // what the lock wants said. (The walkthrough of the Barracks' war room: "possess General Dripik! Move him in
    // front of the Glukkon Phone, say "Hey", then "Do it"".)
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eVoiceLock || lock.mSwitch <= 1)
        {
            continue;
        }
        for (const GlukkonSource& glukkon : sources)
        {
            std::vector<Goap::Fact> needs;
            if (glukkon.mHalf != lock.mHalf || !GlukkonWay(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, lock, &needs, nullptr, nullptr, nullptr, glukkon.mSpawn > 1))
            {
                continue;
            }
            const s32 now = world.Switch(lock.mSwitch);
            DomainStep say;
            say.mKind = StepKind::eVoiceLock;
            say.mEntity = lock.mId;
            say.mEdge = -1;
            addForGlukkon(glukkon, "Answer VoiceLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with the Glukkon", {Key::Switch(lock.mSwitch), now}, needs, {{Key::Switch(lock.mSwitch), now ? 0 : 1}}, say);
        }
    }
    // A mine in the way that a Glukkon a switch calls in again is walked onto: gone with it, and the next one is
    // called in. ("At the end, have the Glukkon walk onto the mines, blowing one up in the process ... summon
    // another Glukkon. With him, follow the same path as the last and blow up the other mine by the lever.")
    for (const Entity& mine : world.mEntities)
    {
        if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mSwitch <= 1)
        {
            continue;
        }
        for (const GlukkonSource& glukkon : sources)
        {
            const s32 step = NavGraph::GridStep(glukkon.mHalf);
            std::vector<Goap::Fact> needs;
            if (glukkon.mSpawn <= 1 || glukkon.mHalf != mine.mHalf || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, mine.CentreX() - step / 2, mine.CentreX() + step / 2, mine.mY2, &needs, nullptr, nullptr, nullptr, true))
            {
                continue;
            }
            std::vector<Goap::Fact> pre;
            for (const Goap::Fact& need : needs)
            {
                if (need.mKey != Key::Switch(mine.mSwitch))
                {
                    pre.push_back(need);
                }
            }
            DomainStep walk;
            walk.mKind = StepKind::eVoiceLock;
            walk.mEntity = mine.mId;
            walk.mEdge = -1;
            addForGlukkon(glukkon, "Blow up Mine#" + std::to_string(mine.mId) + " with the Glukkon", {Key::Switch(mine.mSwitch), 0}, pre, {{Key::Switch(mine.mSwitch), 1}, {Key::Switch(glukkon.mSpawn), 0}}, walk);
        }
    }
    // A lift that one of them rides, brought to a stop by Abe riding it there (Key::LiftAt). ("With Abe, bring the
    // lift back down, climb back up via the yellow ledges to the left, and summon another Glukkon.")
    // (and any, where a lift is only where it is ridden to, NavInput::mLiftsStay: Scrabania's path 6, the lift of 4576
    // taken down to 1757 on the way back from the ring Mudokon, for the beast to be ridden up on later)
    // (and AE, a run that saves Mudokons: a lift a mover brought to a stop, ridden off since, is back there once he rides it
    // there. The Mines' path 4: the lift of 161 taken down to 1920 for the ring of the Slig's drills, and the way out from
    // the portal at 1812,1500 is onto its stop at 437,1500. Thought out again at 1062,1400 every rescue there was "the way
    // out needs it as it is", and he left #7008, #11006, #11007 and #14005.)
    if (!world.mGlukkonSpawn.empty() || nav.Input().mLiftsStay || (nav.Input().mIsAe && nav.Input().mSaves))
    {
        for (std::size_t i = 0; i < mEdges.size(); i++)
        {
            const NavEdge& e = mEdges[i];
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eLift || from.mLiftStop < 0 || to.mLiftStop < 0)
            {
                continue;
            }
            const NavFeature& stop = nav.Input().mFeatures[from.mLiftStop];
            if (!world.LiftAtStop(stop.mX1, stop.mX2, from.mY, stop.mA != 0))
            {
                continue;
            }
            DomainStep ride;
            ride.mKind = StepKind::eCross;
            ride.mEdge = static_cast<s32>(i);
            // (and gone from the stop it was at: it can't be at both. Paramonia's path 5: brought down to 2247 and then planned to be
            // stood on at 1782 still, for the drop from there to the ledge of the beast)
            std::vector<Goap::Fact> bring{regionFact(e.mFrom)};
            std::vector<u32> past;
            LiftPastSligs(nav, world, e, &past);
            for (const u32 slig : past)
            {
                bring.push_back({Key::Mud(slig), 2});
            }
            // (AE, saving them, Zulag 1 (the Brewery's path 1): brought before a Glukkon is called in, none called in yet. "With Abe,
            // bring the lift back down, climb back up via the yellow ledges to the left, and summon another Glukkon." Called in
            // first, with the lift brought down after it, he waited for the Glukkon on the lift's floor, where the Slig that comes
            // with it drops, and was shot there 400 times, b23/runs/b1p1.)
            for (const GlukkonSpawn& spawn : mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 1 ? world.mGlukkonSpawn : NoneOf<GlukkonSpawn>())
            {
                bring.push_back({Key::Switch(spawn.mSwitch), 0});
            }
            // (AO only: in AE, giving the stop it left 0 changed the planning in the Brewery's path 10 and the full run got stuck there)
            std::vector<Goap::Fact> gives{regionFact(e.mTo), {Key::LiftAt(to.mLiftStop), 1}};
            if (GetGameType() == GameType::eAo)
            {
                gives.push_back({Key::LiftAt(from.mLiftStop), 0});
            }
            // (AO, saving them: from there only while it still is there: a way off another of its stops takes it away first)
            if (mSaves && nav.Input().mLiftsStay && mD.mStart.Get(Key::LiftAt(from.mLiftStop)) == 1)
            {
                bring.push_back({Key::LiftAt(from.mLiftStop), 1});
            }
            add("Bring the lift from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " to " + std::to_string(to.mX) + "," + std::to_string(to.mY), bring,
                gives, 150 + e.mCost, ride);
        }
    }
}

// A lever a Slig comes down to when a Glukkon calls for help
void Domain::Builder::GlukkonCalls()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    // A lever on a floor that a Slig comes down onto when a Glukkon he is in calls for help: the Glukkon goes to
    // the cell a lever is pulled from, calls, has the Slig come to it and says "Do it" (a Slig that listens pulls
    // the lever a cell from it: Slig::Brain_4_ListeningToGlukkon). The walkthrough of the Barracks' war room:
    // "Have him follow you to the left and pull the lever there while you're standing on the trapdoor."
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mGone)
        {
            continue;
        }
        // (where the Slig comes down)
        s32 spawnX = 0;
        bool spawner = false;
        for (const Entity& s : world.mEntities)
        {
            if (s.mKind == EntityKind::eSlig && s.mSwitch > 1 && std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), s.mSwitch) != world.mGlukkonHelp.end() && s.mHalf == lever.mHalf &&
                std::abs(s.CentreX() - lever.CentreX()) <= 300 && s.mY2 < lever.mY2 && lever.mY2 - s.mY2 <= 260)
            {
                spawner = true;
                spawnX = s.CentreX();
            }
        }
        const s32 now = world.Switch(lever.mSwitch);
        const s32 after = lever.mOp == 0 ? 1 : lever.mOp == 1 ? 0 : (now ? 0 : 1);
        const s32 cell = NavGraph::GridStep(lever.mHalf);
        const s32 leverX = nav.SnapUp(lever.CentreX() - cell / 2, lever.mHalf);
        for (const GlukkonAt& glukkon : world.mGlukkons)
        {
            // (one he is in, or one he can be: the task takes it over first where it is not his yet. The Executive
            // Office of Bonewerkz: the first thing Director Phleg has done is a lever pulled.)
            // (a Slig to do it: one that comes down at a call for help, or one that is with the Glukkon now, which
            // it brings along. The last lever of Bonewerkz' Executive Office has no spawner over it.)
            // (brought along on foot or on a lift it works for the Glukkon, but not down off the end of a floor: it does
            // not follow that. Zulag 9's third executive office: the Glukkon dropped by the voice lock of 195 to the
            // lever of 196, the Slig stayed above. The last of Bonewerkz' Executive Office: "go to the lift on the
            // left here and go down. Stand to the left of the lever with the Slig".)
            const bool sameFloor = std::abs(lever.mY2 - glukkon.mY) <= 30;
            bool follows = sameFloor;
            if (!follows && glukkon.mPossessed)
            {
                std::vector<s32> wayNodes;
                std::vector<bool> wayLifts;
                follows = GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, lever.CentreX() - 3 * cell, lever.CentreX() + 3 * cell, lever.mY2, nullptr, &wayNodes, nullptr, &wayLifts);
                for (std::size_t i = 1; follows && i < wayNodes.size(); i++)
                {
                    follows = wayLifts[i] || std::abs(nav.Nodes()[wayNodes[i]].mY - nav.Nodes()[wayNodes[i - 1]].mY) <= 30;
                }
            }
            bool with = false;
            for (const SligAt& slig : world.mSligs)
            {
                with = with || (glukkon.mPossessed && !slig.mPossessed && !slig.mAsleep && slig.mHalf == glukkon.mHalf && std::abs(slig.mY - glukkon.mY) <= 20 && follows &&
                                nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(glukkon.mX, glukkon.mY - 5) && (!sameFloor || FloorOpen(nav.Input(), world, slig.mX, lever.CentreX(), lever.mY2 + 4, lever.mHalf)));
            }
            // (or one of the path's Sligs that is on the lever's own floor and screen already, which the Glukkon goes
            // down to: that screen need not be loaded while the Glukkon is above it. There, the Slig of level 3, "use
            // the Slig to pull the lever (aren't you glad you kept him alive now?)")
            bool onFloor = false;
            for (const Entity& e : world.mEntities)
            {
                const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
                const s32 ey = e.mLive ? e.mLiveY : e.mY2;
                // (with nothing shut between it and the lever: Zulag 9's first executive office, the Slig behind the
                // gate whose own lever is on the Glukkon's side)
                // (or one a spawner has let out, its switch on and it seen: Zulag 9's offices, the Slig 187 lets out with
                // the Glukkon, down on the floor of the lever of 189)
                onFloor = onFloor || (e.mKind == EntityKind::eSlig && !e.mGone && (e.mSwitch <= 1 || (world.Switch(e.mSwitch) != 0 && e.mLive)) && e.mState != 1 && e.mHalf == lever.mHalf && std::abs(ey - lever.mY2) <= 30 &&
                                nav.CameraOf(ex, ey - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5) && FloorOpen(nav.Input(), world, ex, lever.CentreX(), lever.mY2 + 4, lever.mHalf));
            }
            // (with the one he is in: a plan of it from the start is the Barracks' and FeeCo's, left as they were. Or
            // with one on the lever's screen already, on its floor or the one over it, which the task takes over first:
            // Zulag 9's offices, the Glukkon at 1762,878 over the lever of 189, with the one he had been in left down at
            // 1499.)
            const bool glukkonThere = glukkon.mY <= lever.mY2 + 30 && lever.mY2 - glukkon.mY <= 260 && nav.CameraOf(glukkon.mX, glukkon.mY - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
            onFloor = onFloor && (glukkon.mPossessed || glukkonThere);
            with = with || onFloor;
            if ((!spawner && !with) || now == after || glukkon.mHalf != lever.mHalf)
            {
                continue;
            }
            // Where the Glukkon stands: the cell next to the lever if it can get there, else the nearest one of
            // the lever's screen and floor that it can, on the side away from where the Slig comes down (the
            // Slig stops at a lever on its way to what calls it). Not within a mine's blast, if the Slig's way
            // goes over mines: the Barracks' war room, "stand one step back from the gate".
            // (or, with the Slig on the lever's floor already, the floor under the lever, from which it is called to
            // the lever over it: Zulag 9's second executive office, "Tell the Slig to move to beside the lever, pull it")
            s32 underY = -1;
            for (const NavNode& n : onFloor ? nav.Nodes() : NoneOf<NavNode>())
            {
                if (n.mHalf == lever.mHalf && std::abs(n.mX - leverX) <= cell && n.mY > lever.mY2 + 30 && n.mY <= lever.mY2 + 260 && (underY < 0 || n.mY < underY) &&
                    nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(lever.CentreX(), lever.mY2 - 5))
                {
                    underY = n.mY;
                }
            }
            bool added = false;
            // (first, with a Slig there already, a place got to with nothing to open: it hears him through a gate
            // between them, SligLeverTask. Zulag 9's first executive office, "tell the Slig to "C'mere" to beside
            // the gate, then "Do it" to pull the lever"; planned with the gate opened first, which only Abe could,
            // in front of that Slig.)
            for (s32 free = with && !spawner ? 1 : 0; free >= 0 && !added; free--)
            for (s32 pass = 0; pass < (underY >= 0 ? 2 : 1) && !added; pass++)
            for (s32 k = pass == 0 ? 1 : 0; k <= (pass == 0 ? 10 : 1) && !added; k++)
            {
                for (s32 side = -1; side <= 1 && !added; side += 2)
                {
                    const s32 sx = leverX + side * k * cell;
                    const s32 stand = nav.NodeAt(sx, pass == 0 ? lever.mY2 : underY, lever.mHalf, 30);
                    if (stand < 0 || std::abs(nav.Nodes()[stand].mX - sx) > cell / 2 || nav.Nodes()[stand].mHazard || nav.CameraOf(sx, lever.mY2 - 5) != nav.CameraOf(lever.CentreX(), lever.mY2 - 5) ||
                        (k > 1 && (sx < leverX) == (spawnX < leverX)))
                    {
                        continue;
                    }
                    bool blast = false;
                    for (const Entity& mine : world.mEntities)
                    {
                        blast = blast || (mine.mKind == EntityKind::eMine && !mine.mGone && mine.mHalf == lever.mHalf && std::abs(mine.mY2 - lever.mY2) <= 30 && mine.CentreX() > std::min(spawnX, sx) &&
                                          mine.CentreX() < std::max(spawnX, sx) && std::abs(mine.CentreX() - sx) < 120);
                    }
                    std::vector<Goap::Fact> needs;
                    if (blast || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, sx - 5, sx + 5, nav.Nodes()[stand].mY, &needs))
                    {
                        continue;
                    }
                    bool own = false;
                    for (const Goap::Fact& f : needs)
                    {
                        own = own || f.mKey == Key::Switch(lever.mSwitch);
                    }
                    if (own || (free == 1 && !needs.empty()))
                    {
                        continue;
                    }
                    DomainStep order;
                    order.mKind = StepKind::eSligLever;
                    order.mEntity = lever.mId;
                    order.mEdge = stand;
                    std::vector<Goap::Fact> pre{{Key::Switch(lever.mSwitch), now}};
                    if (abeNode >= 0)
                    {
                        pre.push_back(regionFact(abeNode));
                    }
                    pre.insert(pre.end(), needs.begin(), needs.end());
                    add("Have a Slig pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + (after ? " on" : " off") + " for the Glukkon at " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY), pre,
                        {{Key::Switch(lever.mSwitch), after}}, 400, order);
                    added = true;
                }
            }
        }
    }
    // A lever on the floor under a Glukkon, with a Slig of that floor on its screen: the Glukkon stands over the
    // floor on the side of the lever away from the Slig, and "Come here" brings the Slig along its floor under it
    // past the lever, where it stops; "Do it" and it pulls it. (Zulag 1: "At the bottom, stand over the trapdoor.
    // Get the bottom Slig's attention with "All o' ya" and have him "C'mere" to beside the lower lever, then "Do
    // it" to pull it." Only a summoned Glukkon's: one that comes again.)
    const std::vector<GlukkonSource> sources = GlukkonSources();
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mGone)
        {
            continue;
        }
        const s32 now = world.Switch(lever.mSwitch);
        const s32 after = lever.mOp == 0 ? 1 : lever.mOp == 1 ? 0 : (now ? 0 : 1);
        const s32 cell = NavGraph::GridStep(lever.mHalf);
        const s32 leverX = lever.CentreX();
        const s32 cam = nav.CameraOf(leverX, lever.mY2 - 5);
        if (now == after)
        {
            continue;
        }
        // (AE, saving them, in the Brewery: and one out on that floor now, as seen, whatever let it out: Zulag 9's third
        // executive office, the Slig lever 9015's spawner drops under lever 9006 once the walker of 1412..1562 is farted.
        // By the map's Sligs alone the order was gone, and "a Slig that can't be taken over watches Use #9006" left no
        // plan, s22/brew/z9g.)
        std::vector<s32> sligXs;
        for (const Entity& slig : world.mEntities)
        {
            // (one of the floor, or one a call for help brings down onto it: "yell "Help" at the Slig Machine")
            const bool help = slig.mSwitch > 1 && std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), slig.mSwitch) != world.mGlukkonHelp.end();
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || (slig.mSwitch > 1 && !help) || slig.mHalf != lever.mHalf ||
                (help ? (lever.mY2 - slig.mY2 < 0 || lever.mY2 - slig.mY2 > 100) : std::abs(slig.mY2 - lever.mY2) > 30) || nav.CameraOf(slig.CentreX(), lever.mY2 - 5) != cam || std::abs(slig.CentreX() - leverX) < cell)
            {
                continue;
            }
            sligXs.push_back(slig.CentreX());
        }
        for (const SligAt& slig : sligXs.empty() && nav.Input().mIsAe && nav.Input().mSaves && world.mBrewery ? world.mSligs : std::vector<SligAt>{})
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mSeen && slig.mHalf == lever.mHalf && std::abs(slig.mY - lever.mY2) <= 30 && nav.CameraOf(slig.mX, lever.mY2 - 5) == cam)
            {
                // (by the lever itself: the far end of its beat from where it faces is where it is called from)
                sligXs.push_back(std::abs(slig.mX - leverX) < cell ? leverX + (slig.mFacingLeft ? -cell : cell) : slig.mX);
            }
        }
        for (const s32 sligX : sligXs)
        {
            const s32 side = sligX < leverX ? 1 : -1;
            for (const GlukkonSource& glukkon : sources)
            {
                if (glukkon.mSpawn <= 1 || glukkon.mHalf != lever.mHalf)
                {
                    continue;
                }
                // (the nearest cell over the floor past the lever, a cell or more past it)
                s32 stand = -1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    const s32 past = (node.mX - leverX) * side;
                    if (node.mHalf != lever.mHalf || node.mHazard || past < cell || past > 4 * cell || node.mY > lever.mY2 - 50 || node.mY < lever.mY2 - 160 || nav.CameraOf(node.mX, node.mY - 5) != cam)
                    {
                        continue;
                    }
                    if (stand < 0 || past < (nav.Nodes()[stand].mX - leverX) * side)
                    {
                        stand = static_cast<s32>(n);
                    }
                }
                std::vector<Goap::Fact> needs;
                if (stand < 0 || !GlukkonWayTo(nav, world, glukkon.mX, glukkon.mY, glukkon.mHalf, nav.Nodes()[stand].mX - 5, nav.Nodes()[stand].mX + 5, nav.Nodes()[stand].mY, &needs, nullptr, nullptr, nullptr, true))
                {
                    continue;
                }
                bool own = false;
                for (const Goap::Fact& f : needs)
                {
                    own = own || f.mKey == Key::Switch(lever.mSwitch);
                }
                if (own)
                {
                    continue;
                }
                DomainStep order;
                order.mKind = StepKind::eSligLever;
                order.mEntity = lever.mId;
                order.mEdge = stand;
                addForGlukkon(glukkon, "Have the Slig under it pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + (after ? " on" : " off") + " for the Glukkon at " + std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY),
                              {Key::Switch(lever.mSwitch), now}, needs, {{Key::Switch(lever.mSwitch), after}}, order, true);
            }
        }
    }
}

// A Slig lock, answered by a Slig taken over
void Domain::Builder::SligLocks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // A Slig lock: a Slig that Abe has taken over says its code back to it. The Slig is one a spawner makes when
    // its lever is pulled, taken over from by the lever (on its screen, with no orb there), and walked to the
    // lock (SligWay): what is shut on its way has to be open first, and the Sligs it walks into it shoots.
    // (Feeco's path 3: "pull the lever to summon a Slig, then possess him. Walk him right. Say Hi to the Slig
    // Lock, then repeat after it".)
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch <= 1 || slig.mHalf != lock.mHalf)
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                // (or a wheel: Zulag 14, "Climb to the upper wheel and turn it to summon a Slig ... possess the
                // Slig ... talk to the Slig Voice Lock")
                if ((lever.mKind != EntityKind::eLever && lever.mKind != EntityKind::eWorkWheel) || lever.mSwitch != slig.mSwitch)
                {
                    continue;
                }
                const s32 stand = UseNode(nav, lever, nullptr);
                if (stand < 0)
                {
                    continue;
                }
                const s32 cam = nav.CameraOf(nav.Nodes()[stand].mX, nav.Nodes()[stand].mY - 5);
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
                }
                // (and none with a Glukkon on that screen: see below)
                if (GlukkonOn(nav, world, cam, lever.mSwitch))
                {
                    continue;
                }
                // (with an orb there: taken over from out of a well on the lock's screen, where it comes after him.
                // The brewery's fourth Zulag: "Pull the lever to summon a Slig. When he passes right, climb down
                // behind him and run left. He'll chase you, so jump into the well on the next screen. Possess
                // him from the background.")
                if ((orb && SligLockPerch(nav, world, lock, slig) < 0) || nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5) != cam)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(stand)};
                const std::vector<s32> way = SligWay(nav, start, [&](s32 n)
                                                     { return AtSligLock(nav, lock, n); }, &pre, nullptr);
                if (way.empty() && !AtSligLock(nav, lock, start))
                {
                    continue;
                }
                // (what it opens itself is no gate on its way, nor what the lever that calls it opens)
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}), pre.end());
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lever.mSwitch), 1}), pre.end());
                std::vector<Goap::Fact> gives{{Key::Switch(lock.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = lock.mId;
                step.mOther = slig.mId;
                step.mEdge = static_cast<s32>(lever.mId);
                const std::string name = "Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " called by " + EntityKindName(lever.mKind) + "#" + std::to_string(lever.mId);
                add(name, pre, gives, 600 + 20 * static_cast<s32>(way.size()), step);
                // And on from the lock, the Sligs of the map it can get to with what is open then, killed with it
                // before it is burst (Zulag 14: "Take the lift down. Kill all of the Sligs, moving left to the
                // end."): SligLockTask, mKill
                const s32 at = way.empty() ? start : nav.Edges()[way.back()].mTo;
                std::vector<u32> kill;
                std::vector<Goap::Fact> killPre = pre;
                std::vector<Goap::Fact> killGives = gives;
                for (const Entity& other : world.mEntities)
                {
                    const s32 otherAt = other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mState != 1 && other.mHalf == slig.mHalf ? SligNode(nav, other) : -1;
                    if (otherAt < 0 || mD.mStart.Has({Key::Mud(other.mId), 2}) || std::find(gives.begin(), gives.end(), Goap::Fact{Key::Mud(other.mId), 2}) != gives.end())
                    {
                        continue;
                    }
                    const s32 line = nav.Nodes()[otherAt].mLine;
                    std::vector<Goap::Fact> gates;
                    const std::vector<s32> on = SligWay(nav, at, [&](s32 n)
                                                        { return nav.Nodes()[n].mLine == line; }, &gates, nullptr);
                    if (on.empty() && nav.Nodes()[at].mLine != line)
                    {
                        continue;
                    }
                    // (only through what is open now, or what the lock and its caller open)
                    bool shut = false;
                    for (const Goap::Fact& g : gates)
                    {
                        shut = shut || (!(g == Goap::Fact{Key::Switch(lock.mSwitch), 1}) && !(g == Goap::Fact{Key::Switch(lever.mSwitch), 1}) && !mD.mStart.Has(g));
                    }
                    if (!shut)
                    {
                        kill.push_back(other.mId);
                        killGives.push_back({Key::Mud(other.mId), 2});
                    }
                }
                if (!kill.empty())
                {
                    std::string names;
                    for (u32 id : kill)
                    {
                        names += " #" + std::to_string(id);
                    }
                    DomainStep killStep = step;
                    killStep.mKill = kill;
                    add(name + ", then kill Sligs" + names + " with it", killPre, killGives, 900 + 20 * static_cast<s32>(way.size()) + 200 * static_cast<s32>(kill.size()), killStep);
                }
            }
        }
    }

    // And a Slig the map puts there, taken over by his chant from a place on its screen (with no orb on it): Zulag
    // 12, "possess the lower Slig and talk to the Slig Voice Lock", the one by the security door at 775..901,980
    // that opens the tunnel's doors (switch 103).
    for (const Entity& lock : world.mEntities)
    {
        if (lock.mKind != EntityKind::eSligLock || lock.mSwitch <= 1 || world.Switch(lock.mSwitch) != 0 || world.mLockCodes.count(lock.mId) == 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            // (AO: from the screen next to it too, Zulag 2's start: "possess the Slig. Have him go left until you reach the voice
            // print machine", the Slig of 1342 and the machine of 456)
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != lock.mHalf || (nav.Input().mIsAe && std::abs(slig.CentreX() - lock.CentreX()) > 800))
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            const s32 cam = nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5);
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
            }
            if (orb || GlukkonOn(nav, world, cam, 0))
            {
                continue;
            }
            // (from the place on its screen furthest from it that is off its floor, or on it if there is none: the best of each
            // region, as one may be got to and another not. AO, Zulag 2's start: the ledge of 1464..1639,699 has a wall at
            // 1603, and the far side of it, the best, can't be got to.)
            std::map<s32, std::pair<s32, s32>> bestOf;
            s32 stand = -1;
            s32 standScore = -1;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || node.mHazard || nav.CameraOf(node.mX, node.mY - 5) != cam || mD.mRegions[n] < 0)
                {
                    continue;
                }
                const s32 score = std::abs(node.mX - slig.CentreX()) + (std::abs(node.mY - slig.mY2) > 30 ? 1000 : 0);
                if (score > standScore)
                {
                    standScore = score;
                    stand = n;
                }
                auto it = bestOf.find(mD.mRegions[n]);
                if (it == bestOf.end() || score > it->second.first)
                {
                    bestOf[mD.mRegions[n]] = {score, n};
                }
            }
            // (AE as it was: the one best of all, the first of them)
            if (nav.Input().mIsAe)
            {
                bestOf.clear();
                if (stand >= 0)
                {
                    bestOf[mD.mRegions[stand]] = {standScore, stand};
                }
            }
            for (const auto& [region, best] : bestOf)
            {
                const s32 from = best.second;
                std::vector<Goap::Fact> pre{regionFact(from)};
                const std::vector<s32> way = SligWay(nav, start, [&](s32 n)
                                                     { return AtSligLock(nav, lock, n); }, &pre, nullptr);
                if (way.empty() && !AtSligLock(nav, lock, start))
                {
                    continue;
                }
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}), pre.end());
                // (and the Slig alive then: not one a plan has shot first, as "take over Slig#A for Slig#B to shoot, then that one")
                pre.push_back({Key::Mud(slig.mId), 0});
                std::vector<Goap::Fact> gives{{Key::Switch(lock.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = lock.mId;
                step.mOther = slig.mId;
                // (no lever: the place it is taken over from, as -1 - node)
                step.mEdge = -1 - from;
                add("Open SligLock#" + std::to_string(lock.mId) + " sw" + std::to_string(lock.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " taken over from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY), pre, gives, 700 + 20 * static_cast<s32>(way.size()), step);
            }
        }
    }

    // (AE, saving them, the Brewery's Zulag 10: the lever pulls that then go on to kill, added after the others, below)
    struct PendingKill
    {
        std::string mName;
        std::vector<Goap::Fact> mPre;
        std::vector<Goap::Fact> mGives;
        DomainStep mStep;
        u32 mSlig = 0;
        u32 mLever = 0;
        s32 mSwitch = 0;
    };
    std::vector<PendingKill> pendingKills;
    std::map<std::pair<u32, u32>, std::set<s32>> sentTo;
    // A lever only a Slig gets to: the Slig of a spawner, called and taken over as for a lock, walked there and has
    // it pull it. (Zulag 10: "pull the lever, then possess the Slig that appears. Go right and kill the other Sligs
    // as you go ... Go left and teleport to the background near Abe, and pull the right lever to turn off the last
    // electric fence.")
    for (const Entity& target : world.mEntities)
    {
        if (target.mKind != EntityKind::eLever || target.mSwitch <= 1 || world.Switch(target.mSwitch) != 0)
        {
            continue;
        }
        bool faceLeft = false;
        const s32 at = UseNode(nav, target, &faceLeft);
        if (at < 0)
        {
            continue;
        }
        for (const Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch <= 1 || slig.mSwitch == target.mSwitch)
            {
                continue;
            }
            const s32 start = SligNode(nav, slig);
            if (start < 0)
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mSwitch != slig.mSwitch || lever.mId == target.mId)
                {
                    continue;
                }
                const s32 stand = UseNode(nav, lever, nullptr);
                if (stand < 0)
                {
                    continue;
                }
                const s32 cam = nav.CameraOf(nav.Nodes()[stand].mX, nav.Nodes()[stand].mY - 5);
                bool orb = false;
                for (const Entity& e : world.mEntities)
                {
                    orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
                }
                // (nor with a Glukkon on that screen: the chant takes it before the Slig, Abe::FindObjectToPossess.
                // Zulag 9's third executive office, where the Glukkon is the one to call the Slig.)
                orb = orb || GlukkonOn(nav, world, cam, lever.mSwitch);
                if (orb || nav.CameraOf(nav.Nodes()[start].mX, nav.Nodes()[start].mY - 5) != cam)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(stand), {Key::Switch(target.mSwitch), 0}};
                const std::vector<s32> way = SligWay(nav, start, [at](s32 n)
                                                     { return n == at; }, &pre, nullptr);
                if (way.empty() && start != at)
                {
                    continue;
                }
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(target.mSwitch), 1}), pre.end());
                pre.erase(std::remove(pre.begin(), pre.end(), Goap::Fact{Key::Switch(lever.mSwitch), 1}), pre.end());
                std::vector<Goap::Fact> gives{{Key::Switch(target.mSwitch), 1}};
                LockersCleared(nav, world, way, pre, gives);
                for (u32 met : SligsMet(nav, world, start, way, slig.mId))
                {
                    gives.push_back({Key::Mud(met), 2});
                }
                DomainStep step;
                step.mKind = StepKind::eSligLock;
                step.mEntity = target.mId;
                step.mOther = slig.mId;
                step.mEdge = static_cast<s32>(lever.mId);
                const std::string name = "Pull Lever#" + std::to_string(target.mId) + " sw" + std::to_string(target.mSwitch) + " with Slig#" + std::to_string(slig.mId) + " called by Lever#" + std::to_string(lever.mId);
                const s32 cost = 900 + 20 * static_cast<s32>(way.size());
                add(name, pre, gives, cost, step);
                // (AE, saving them, the Brewery's Zulag 10: and then on to the Sligs of the floors of the Mudokons still to be
                // saved, that it can get to with what is open then, and shot with it before it is burst or kept, SligLockTask's
                // mKill: the one way that is sure. "At the end, use the teleporter to reach the top level, kill the Slig up there
                // (be sure to yell 'Look out!' if he's around Mudokons when you shoot him) and teleport back down." Left to
                // Abe's chant from the floor under it (ClearSligTask), the top floor's Slig of 2187..2850 ran from it and back,
                // and #7001 and #8001 were saved in some full runs and not in others. Wanted by their rescues, below.)
                if (mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 10)
                {
                    sentTo[{slig.mId, lever.mId}].insert(target.mSwitch);
                    std::vector<u32> kill;
                    std::vector<Goap::Fact> killGives = gives;
                    std::vector<Goap::Fact> killPre = pre;
                    // (with the drills on its ways still: under them it walks, SligWay, and they are all of lever 62's. Planned
                    // after that lever, the Slig walked into the drill of 2001 on its way to the teleporter of 2762,460 and was
                    // lost, z10/runs/n3s1. "At the end, use the teleporter ... teleport back down. ... pull the right lever".)
                    const auto stillOn = [&](const std::vector<s32>& route)
                    {
                        for (s32 idx : route)
                        {
                            for (s32 n : {nav.Edges()[idx].mFrom, nav.Edges()[idx].mTo})
                            {
                                for (s32 high = 0; high < 2; high++)
                                {
                                    const Entity* drill = DrillAt(nav, world, n, high != 0);
                                    const Goap::Fact still{Key::Switch(drill ? drill->mSwitch : 0), drill && drill->mInputs[1] ? 1 : 0};
                                    if (drill && drill->mSwitch > 1 && std::find(killPre.begin(), killPre.end(), still) == killPre.end())
                                    {
                                        killPre.push_back(still);
                                    }
                                }
                            }
                        }
                    };
                    stillOn(way);
                    for (u32 id : SligsByMudokons(nav, world, slig.mHalf))
                    {
                        const Entity* other = world.Find(id);
                        const s32 otherAt = other ? SligNode(nav, *other) : -1;
                        if (otherAt < 0 || id == slig.mId || mD.mStart.Has({Key::Mud(id), 2}) || std::find(gives.begin(), gives.end(), Goap::Fact{Key::Mud(id), 2}) != gives.end())
                        {
                            continue;
                        }
                        const s32 line = nav.Nodes()[otherAt].mLine;
                        std::vector<Goap::Fact> gates;
                        const std::vector<s32> on = SligWay(nav, at, [&](s32 n)
                                                            { return nav.Nodes()[n].mLine == line; }, &gates, nullptr);
                        if (on.empty() && nav.Nodes()[at].mLine != line)
                        {
                            continue;
                        }
                        bool shut = false;
                        for (const Goap::Fact& g : gates)
                        {
                            shut = shut || (!(g == Goap::Fact{Key::Switch(target.mSwitch), 1}) && !(g == Goap::Fact{Key::Switch(lever.mSwitch), 1}) && !mD.mStart.Has(g));
                        }
                        if (!shut)
                        {
                            kill.push_back(id);
                            killGives.push_back({Key::Mud(id), 2});
                            stillOn(on);
                        }
                    }
                    if (!kill.empty())
                    {
                        std::string names;
                        for (u32 id : kill)
                        {
                            names += " #" + std::to_string(id);
                        }
                        DomainStep killStep = step;
                        killStep.mKill = kill;
                        // (cheap: the rescue that wants it is not to be put off for it. Dear, #7001's came after #11000's, and
                        // the way back up to the lever that calls the Slig was gone by then, "can't be had from here", z10/runs/n2s1)
                        pendingKills.push_back({name + ", then kill Sligs" + names + " with it", killPre, killGives, killStep, slig.mId, lever.mId, target.mSwitch});
                    }
                }
            }
        }
    }
    // (first, with a Slig fresh from its spawner: the levers it is sent to as they are now. Planned after Lever#14008's,
    // the Slig kept from that one was down at 2037,1499 with no way up to the teleporter lever of 2737,460, z10/runs/n4s1.
    // "Go right and kill the other Sligs as you go. At the end, use the teleporter to reach the top level, kill the Slig
    // up there".)
    for (PendingKill& k : pendingKills)
    {
        for (s32 sw : sentTo[{k.mSlig, k.mLever}])
        {
            const Goap::Fact asNow{Key::Switch(sw), world.Switch(sw) != 0 ? 1 : 0};
            bool has = sw == k.mSwitch;
            for (const Goap::Fact& f : k.mPre)
            {
                has = has || f.mKey == asNow.mKey;
            }
            if (!has)
            {
                k.mPre.push_back(asNow);
            }
        }
        add(k.mName, k.mPre, k.mGives, 300, k.mStep);
    }
}

// A Slig on a floor only a lift goes to, and naked Sligs
void Domain::Builder::PantsSligs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // A Slig on a floor only a lift goes to, where a Glukkon's call for help sends a naked Slig for pants: that
    // one, come after him through an open gate whose lever is off its floor, is shut in, taken over from the
    // lever and ridden up the lift to shoot it (PantsSligTask). Until then nothing is drunk or used on that Slig's
    // floor. (The brewery's first hub: "Say Hi to the Brewmaster Glukkon. He'll call for help and wake the
    // sleeping naked Slig ... pull the lever once the Slig comes in, trapping him. Possess him ... Ride it all
    // the way up and shoot the other Slig".)
    for (const Entity& crawler : world.mEntities)
    {
        if (crawler.mKind != EntityKind::eCrawler || crawler.mGone || crawler.mInputs[0] <= 1 || std::find(world.mGlukkonHelp.begin(), world.mGlukkonHelp.end(), crawler.mInputs[0]) == world.mGlukkonHelp.end())
        {
            continue;
        }
        const Entity* locker = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::ePantsLocker && !e.mGone && e.mHalf == crawler.mHalf &&
                (!locker || std::abs(e.CentreX() - crawler.CentreX()) + std::abs(e.mY2 - crawler.mY2) < std::abs(locker->CentreX() - crawler.CentreX()) + std::abs(locker->mY2 - crawler.mY2)))
            {
                locker = &e;
            }
        }
        if (!locker)
        {
            continue;
        }
        const s32 floorY = locker->mY2;
        const s32 step = NavGraph::GridStep(locker->mHalf);
        bool added = false;
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            if (added || gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mHalf != locker->mHalf || std::abs(gate.mY2 - floorY) > 30 || world.Switch(gate.mSwitch) != 0)
            {
                continue;
            }
            const s32 gateX = (gate.mX1 + gate.mX2) / 2;
            const s32 side = gateX > locker->CentreX() ? 1 : -1;
            const s32 helloNode = nav.NodeAt(locker->CentreX() + side * 3 * step, floorY, locker->mHalf, 12);
            for (const Entity& lever : world.mEntities)
            {
                const s32 at = lever.mKind == EntityKind::eLever && lever.mSwitch == gate.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (added || at < 0 || helloNode < 0 || std::abs(nav.Nodes()[at].mY - floorY) <= 45)
                {
                    continue;
                }
                for (const Entity& target : world.mEntities)
                {
                    if (added || target.mKind != EntityKind::eSlig || target.mGone || target.mHalf != locker->mHalf || target.mY2 > floorY - 100 || world.mFleechKilled.count(target.mId) != 0)
                    {
                        continue;
                    }
                    bool lift = false;
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        for (const NavFeature& g : nav.Input().mFeatures)
                        {
                            lift = lift || (f.mKind == FeatureKind::eLiftStop && g.mKind == FeatureKind::eLiftStop && std::abs(f.mY1 - floorY) <= 12 && (f.mX1 - gateX) * side > 0 && std::abs(g.mX1 - f.mX1) <= 2 &&
                                            std::abs(g.mY1 - target.mY2) <= 30);
                        }
                    }
                    if (!lift)
                    {
                        continue;
                    }
                    const Goap::Fact dead{Key::Mud(target.mId), 2};
                    // (what is drunk or used on its floor waits for that)
                    for (Goap::Action& a : d.mActions)
                    {
                        const DomainStep& s2 = d.mSteps[a.mTag];
                        const Entity* thing = s2.mKind == StepKind::eDrink || s2.mKind == StepKind::eUse ? world.Find(s2.mEntity) : nullptr;
                        if (thing && thing->mHalf == target.mHalf && std::abs(thing->mY2 - target.mY2) <= 30 && std::abs(thing->CentreX() - target.CentreX()) <= 400)
                        {
                            a.mPre.push_back(dead);
                        }
                    }
                    DomainStep call;
                    call.mKind = StepKind::ePantsSlig;
                    call.mEntity = target.mId;
                    call.mOther = lever.mId;
                    call.mEdge = helloNode;
                    add("Kill Slig#" + std::to_string(target.mId) + " with the Slig a Glukkon calls, from " + std::to_string(nav.Nodes()[helloNode].mX) + "," + std::to_string(nav.Nodes()[helloNode].mY) + " and Lever#" + std::to_string(lever.mId),
                        {regionFact(helloNode)}, {dead}, 900, call);
                    added = true;
                }
            }
        }
    }
    // (AE, saving them: a Greeter blown up)
    for (const Entity& greeter : mSaves && nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
    {
        if (greeter.mKind == EntityKind::eGreeter && greeter.mGone)
        {
            d.mStart.Set(Key::Mud(greeter.mId), 2);
        }
    }
    for (const Entity& slig : world.mEntities)
    {
        // (gone, or dropped through a trap door: World::mFleechKilled holds whatever was got rid of that way)
        // (or seen on a floor under the one it was put on: down a trap door whoever opened it)
        // (AE, saving them, in FeeCo: not one down there with another Slig of its screen, which is taken over with it: the
        // lobby's Secret 26, the top Slig let down its trap door onto the floor of the other)
        const bool withMate = slig.mLive && FeecoScreenMate(mNav, world, mSaves, slig) != nullptr;
        // (AO: nor a spawner's on the floor it drops onto, which is under where the map puts its spawner: the Rupture Farms return's
        // path 15, the four of switch 60 put at 1058..1082 and out on the floor of 1175, taken for dead as they were seen there)
        const std::size_t self = static_cast<std::size_t>(&slig - world.mEntities.data());
        // (AO, saving them: nor one a spawner let out that is after him, on whatever floor it came down on: the Stock Yards' path 3, the two
        // chasers of the spawners at 650 and 722,192 on the floor of 313 were "dead" as seen under where the map puts them, and
        // the host that was to shoot the Sligs of the screen before it was blown up left them)
        const bool chasing = slig.mLive && slig.mSwitch > 1 && slig.mInputs[0] == 1 && !nav.Input().mIsAe && mSaves;
        const bool dropped = chasing || (slig.mLive && SpawnerOut(nav.Input(), world, self) && std::abs(slig.mLiveY - SpawnerFloorY(nav.Input(), slig)) * (slig.mHalf ? 2 : 1) <= 60);
        // (AO, saving them: nor one that walked off the end of its ledge by itself, floors swapped with it, SwapSpotOf: it is
        // down there to be taken over from its ledge)
        SwapSpot swap;
        const bool swapped = slig.mKind == EntityKind::eSlig && slig.mLive && !slig.mGone && !nav.Input().mIsAe && mSaves && SwapSpotOf(nav, world, slig, swap);
        if (slig.mKind == EntityKind::eSlig && (slig.mGone || world.mFleechKilled.count(slig.mId) != 0 || (slig.mLive && !withMate && !dropped && !swapped && (slig.mLiveY - slig.mY2) * (slig.mHalf ? 2 : 1) > 60)))
        {
            d.mStart.Set(Key::Mud(slig.mId), 2);
        }
    }
}

} // namespace Bot

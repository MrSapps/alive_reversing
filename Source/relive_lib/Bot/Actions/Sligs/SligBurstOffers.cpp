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

// AO, saving them: a Slig that is taken over as one of a pair, its screen's other Slig shooting it first, taken over alone where some
// action kills that other Slig first (a "hello" off its floor's end, GreetOffs): with it dead the cells it kept him out of are open, and
// the one taken over is not shot as it is. Those take-overs are made as the plain ones, with that Slig assumed dead for the cells, and
// need it dead (Mud 2) first. The Stock Yards' path 1: Slig#8007 off its floor's end, then Slig#8006 and its bomb from 5385,1276.
void Domain::Builder::SligBurstsDeadFirst()
{
    if (mNav.Input().mIsAe || !mSaves)
    {
        return;
    }
    std::set<std::pair<u32, u32>> done;
    const std::size_t count = mD.mActions.size();
    for (std::size_t i = 0; i < count; i++)
    {
        const DomainStep step = mD.mSteps[mD.mActions[i].mTag];
        if (step.mKind != StepKind::eBurstSlig || step.mPair == 0 || !done.insert({step.mEntity, step.mPair - 1}).second)
        {
            continue;
        }
        const u32 dead = step.mPair - 1;
        bool killable = false;
        for (std::size_t k = 0; k < count && !killable; k++)
        {
            const Goap::Fact fact{Key::Mud(dead), 2};
            killable = k != i && mD.mSteps[mD.mActions[k].mTag].mKind != StepKind::eBurstSlig &&
                       std::find(mD.mActions[k].mEffects.begin(), mD.mActions[k].mEffects.end(), fact) != mD.mActions[k].mEffects.end();
        }
        if (killable)
        {
            SligBursts(step.mEntity, dead);
        }
    }
}

void Domain::Builder::SligBursts(u32 onlySlig, u32 deadId)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // (the second pass: one Slig, the other assumed dead for the cells, and what it adds kept with that dead first)
    const std::size_t first = d.mActions.size();
    const s32 deadWas = deadId != 0 ? d.mStart.Get(Key::Mud(deadId)) : 0;
    if (deadId != 0)
    {
        d.mStart.Set(Key::Mud(deadId), 2);
    }
    struct DeadFirst
    {
        Domain& mD;
        std::size_t mFirst;
        u32 mOnly;
        u32 mDead;
        s32 mWas;
        ~DeadFirst()
        {
            if (mDead == 0)
            {
                return;
            }
            mD.mStart.Set(Key::Mud(mDead), mWas);
            std::vector<Goap::Action> keep(mD.mActions.begin(), mD.mActions.begin() + static_cast<std::ptrdiff_t>(mFirst));
            for (std::size_t k = mFirst; k < mD.mActions.size(); k++)
            {
                Goap::Action a = mD.mActions[k];
                if (mD.mSteps[a.mTag].mKind != StepKind::eBurstSlig || mD.mSteps[a.mTag].mEntity != mOnly || mD.mSteps[a.mTag].mPair != 0)
                {
                    continue;
                }
                a.mPre.push_back({Key::Mud(mDead), 2});
                a.mName += ", Slig#" + std::to_string(mDead) + " dead first";
                a.mCost += 100;
                keep.push_back(a);
            }
            mD.mActions = keep;
        }
    } deadFirst{d, first, onlySlig, deadId, deadWas};
    // (AE, saving them: the raid on a sad Mudokon's keeper, SadKeeper. Bonewerkz' Secret 22: "possess a Slig from the
    // background. Kill the other Slig and pull the lever at the bottom from the right side to teleport to the background and
    // join Abe. Go left and shoot the Sligs in the foreground".)
    std::set<u32> raided;
    for (const Entity& mud : onlySlig != 0 ? NoneOf<Entity>() : world.mEntities)
    {
        const Entity* keeper = mud.mKind == EntityKind::eMudokon ? SadKeeper(nav, world, mud) : nullptr;
        if (!keeper || !raided.insert(keeper->mId).second || d.mStart.Has({Key::Mud(keeper->mId), 2}))
        {
            continue;
        }
        const s32 cell = RaidCell(nav, world, d.mRegions, *keeper);
        if (cell < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eBurstSlig;
        step.mEntity = 0;
        step.mEdge = cell;
        add("Raid on Slig#" + std::to_string(keeper->mId) + " by a Slig taken over from " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY), {regionFact(cell), {Key::Mud(keeper->mId), 0}},
            {{Key::Mud(keeper->mId), 2}}, 1500, step);
    }
    for (const Entity& slig : world.mEntities)
    {
        if (onlySlig != 0 && slig.mId != onlySlig)
        {
            continue;
        }
        // (AO: one a spawner has made, there now: as any other. Zulag 3's path 7, the Slig the lever of 74 sends down on the
        // lift at 415: "OOPS! A Slig is on that elevator! ... chant and possess the Slig", taken over as it comes down.)
        const bool made = !nav.Input().mIsAe && slig.mSwitch > 1 && slig.mLive && world.Switch(slig.mSwitch) != 0;
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch > 1 && !made && !d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            KennelLure(slig);
        }
        if (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !made) || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        const s32 cam = nav.CameraOf(sx, sy - 5);
        // (AO, saving them: not one that doesn't fire at a Slig taken over, shoot_possessed_sligs off with a shoot-on-sight delay:
        // seeing it, it turns or walks on (Slig::RespondToEnemyOrPatrol), and is shot by it as one alone's floor mates are. The
        // Rupture Farms return's path 15, the Sligs of 7597 and 7696 with #13011 between them: "chant to possess a Slig. WHAT'S
        // THIS?! The other Slig didn't kill him! Okay - yell look out and waste the other Slig". As a pair (the other to shoot the
        // one taken over) it was refused for the Mudokon in the line of that shot, and nothing took either over.)
        // (and only one seen facing away from it: the chant panics it (Slig::Brain_Idle, kEventAbeOhm), and one panicking
        // shoots whatever is taken over that it faces on its floor, spared or not (Brain_PanicRunning). RuptureFarms' path 16,
        // the pair of 7011 and 7012 by Mudokon#7006: the one taken over was shot before it fired, four times over, and the
        // Mudokon with it.)
        // (the map's facing for one not seen only with him on its screen or one next to it, corners too: from further off they
        // may face anywhere by the time he is there. RuptureFarms' path 16, the pair of 7011 and 7012 by #7006 planned so from
        // 2438,314, four screens off: #10011 went first, and the lever's door it needed was shut for good, 8 rescued down to 4.
        // The Rupture Farms return's path 15: the pair by #13011 is planned for from 8507,313, the screen over and to the right.)
        s32 abeCamX = -1000;
        s32 abeCamY = -1000;
        if (mAbeNode >= 0 && nav.Input().mCamW > 0 && nav.Input().mCamH > 0)
        {
            abeCamX = nav.Nodes()[mAbeNode].mX / nav.Input().mCamW;
            abeCamY = (nav.Nodes()[mAbeNode].mY - 5) / nav.Input().mCamH;
        }
        const bool abeNear = nav.Input().mCamW > 0 && nav.Input().mCamH > 0 &&
                             std::abs(sx / nav.Input().mCamW - abeCamX) <= 1 && std::abs((sy - 5) / nav.Input().mCamH - abeCamY) <= 1;
        const bool farGuess = world.mFarGuess;
        bool& farGuessed = d.mFarGuessed;
        const auto spares = [&nav, &world, sx, abeNear, farGuess, &farGuessed](const Entity& other)
        {
            if (nav.Input().mIsAe || !nav.Input().mSaves || other.mInputs[kSligShootsPossessed] != 0 || other.mInputs[3] <= 0)
            {
                return false;
            }
            for (const SligAt& at : world.mSligs)
            {
                if (at.mId == other.mId && !at.mPossessed)
                {
                    return at.mX != sx && at.mFacingLeft == (at.mX < sx);
                }
            }
            // (not seen: as the map has it face, for a plan from off its screen; looked at again there. The Rupture Farms
            // return's path 15: the pair of 7597 and 7696 by #13011, under the trap door of 7631, refused as a pair from the
            // floor above, so neither Mudokon under it could be had from the way in, and he never went down there.)
            // (from further off: only when planned as a guess, World::mFarGuess; said so in the domain, for the bot to ask for that)
            const bool mapSpares = !other.mLive && other.CentreX() != sx && (other.mOp == 1) == (other.CentreX() < sx);
            farGuessed = farGuessed || (mapSpares && !abeNear);
            return (abeNear || farGuess) && mapSpares;
        };
        bool alone = true;
        // (one not seen that spares it as the map has it face: a guess, so the take-over costs more than any other way there. The
        // facing is right as the plan is made only: RuptureFarms' path 16, the pair of 7011 and 7012 by #7006, planned so from
        // off their screen in place of the drop of #7011 through the trap door, and #10011 went first: 8 rescued of 10 down to 4.)
        bool guessed = false;
        // (AO, saving them: one on a ledge whose screen's other Slig, awake, walks the floor under it, off its level: that one
        // can't shoot it up there, but shoots it when it comes down onto that floor, and Abe as he chants from it. Taken over
        // with that one dead first, not refused as one of a pair. The Rupture Farms return's path 16, Slig#9018 on the ledge of
        // 695 over Slig#9010's floor of 797: "When he is gone and the Slig next to you has his back turned, drop down. Now you can
        // chant to take over the Slig up top. Have him drop down then drop down again until he is on the floor with two other
        // Sligs". Refused as the second of a pair, nothing had #9018 nor the two asleep two floors down. Only for one that would
        // be refused, below: a pair is taken over as before.)
        std::vector<Goap::Fact> offFloorMates;
        bool onlyOffFloor = true;
        for (const Entity& other : world.mEntities)
        {
            const bool same = other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && !d.mStart.Has({Key::Mud(other.mId), 2}) &&
                              nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam;
            const bool spared = same && spares(other);
            const s32 oy = other.mLive ? other.mLiveY : other.mY2;
            if (same && !spared && !nav.Input().mIsAe && mSaves && oy - sy > 40 && oy - sy <= 200 && other.mState != 1 && !d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                offFloorMates.push_back({Key::Mud(other.mId), 2});
            }
            else if (same && !spared)
            {
                onlyOffFloor = false;
            }
            alone = alone && !(same && !spared);
            bool seen = false;
            for (const SligAt& at : world.mSligs)
            {
                seen = seen || at.mId == other.mId;
            }
            guessed = guessed || (spared && !seen);
        }
        // (and so every way of taking it over that only its being alone allows, burst and all, costs more: a guess. RuptureFarms'
        // path 16, Slig#10009 burst from 3362,1174 for #10011 went before #7006, and the lever's door after it was shut for good.)
        struct GuessCost
        {
            std::vector<Goap::Action>& mActions;
            std::size_t mFrom;
            bool mOn;
            ~GuessCost()
            {
                for (std::size_t k = mFrom; mOn && k < mActions.size(); k++)
                {
                    mActions[k].mCost += 3100;
                }
            }
        } guessCost{d.mActions, d.mActions.size(), guessed};
        // (AO: two on a screen, the other shoots the one taken over, and is taken over next: "possess a Slig. When he gets
        // shot, possess the other and kill him", Zulag 3's Door #3, path 9's Sligs of 355 and 403 by the lever of 305)
        // (AE, saving them, in FeeCo as well: the lobby's Secret 26, "possess both Sligs from up here", the one taken over
        // first shot by the other. Measured from 1562,360 with both on 460.)
        const Entity* feecoMate = FeecoScreenMate(nav, world, mSaves, slig);
        u32 pair = 0;
        if (!alone && (!nav.Input().mIsAe || feecoMate))
        {
            s32 others = 0;
            for (const Entity& other : world.mEntities)
            {
                if (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                    nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    others++;
                    pair = other.mId;
                }
            }
            pair = others == 1 && slig.mId < pair ? pair : 0;
            // (AO, saving them: not a pair with a Mudokon between them, AoPairShotCrossesMud: not taken over at all while both
            // are there; one is rid of another way first (a trap door, SligDrop). The guide: "whenever a Slig is possessed in
            // view of another Slig there will be some gunfire and we don't want our friend to eat a bullet. Eliminate one of
            // the Sligs by pulling the lever and dropping him through the trap door.")
            const Entity* mate = pair != 0 ? world.Find(pair) : nullptr;
            if (!nav.Input().mIsAe && nav.Input().mSaves && mate && AoPairShotCrossesMud(world, slig, *mate))
            {
                continue;
            }
        }
        // (AE, saving them, the Barracks: Sligs in the background, two or more on a screen: taken over one at a time from
        // a cover he stands in, where they can't shoot him as he chants, the nearest first (Abe::FindObjectToPossess takes
        // the nearest), each burst before the next. Block 1, path 10's first screen: the two of 1933..1959,339 and
        // 2102..2154,399 over the boom machine, never both looking away for the 80 frames out from under it and up.)
        const auto liveOf = [&world](const Entity& e) -> const SligAt*
        {
            const SligAt* live = nullptr;
            for (const SligAt& at : world.mSligs)
            {
                live = std::abs(at.mX - (e.mLive ? e.mLiveX : e.CentreX())) <= 40 && std::abs(at.mY - (e.mLive ? e.mLiveY : e.mY2)) <= 40 ? &at : live;
            }
            return live;
        };
        std::vector<const Entity*> zOthers;
        bool zChain = false;
        if (!alone && pair == 0 && nav.Input().mIsAe && mSaves && world.mBarracks && slig.mHalf)
        {
            const SligAt* self = liveOf(slig);
            zChain = self && self->mZShoot && !self->mPossessed && !self->mAsleep;
            for (const Entity& other : world.mEntities)
            {
                if (zChain && other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                    nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    const SligAt* live = liveOf(other);
                    zChain = live && live->mZShoot && !live->mPossessed && !live->mAsleep;
                    zOthers.push_back(&other);
                }
            }
        }
        // (AO, saving them: nor one with another asleep of its floor and screen and a Mudokon between where they are, AoMudBetween:
        // the chant wakes the sleeper, and a Slig taken over in its sight draws its fire. The Rupture Farms return's
        // path 16: Slig#10016 asleep at 3587,1276 taken over and burst from 3562,1174, Slig#10002 asleep at 3412 woke, and #10005 at
        // 3462 between them was killed four times out of four.)
        bool crossfire = false;
        for (const Entity& other : !nav.Input().mIsAe && mSaves ? world.mEntities : NoneOf<Entity>())
        {
            crossfire = crossfire || (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                                      !d.mStart.Has({Key::Mud(other.mId), 2}) && nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam &&
                                      other.mState == 1 && AoMudBetween(world, slig, other));
        }
        if (crossfire)
        {
            continue;
        }
        if (!alone && pair == 0 && !zChain && !offFloorMates.empty() && onlyOffFloor)
        {
            alone = true;
        }
        else
        {
            offFloorMates.clear();
        }
        if (!alone && pair == 0 && !zChain)
        {
            continue;
        }
        // (AO, saving them: one alone in the background that shoots into the foreground, taken over from a cover in the
        // foreground, where its shots can't get him as he chants (the chant takes one of either scale: Abe::FindObjectToPossess).
        // The guide, RuptureFarms: "Before you crouch and roll under the wall you had better chant and explode that tiny Slig
        // in the background". Without, the rescues past the wall waited by the cover for its back to be turned long enough,
        // "too many steps" four times, a36.)
        const SligAt* zSelf = !nav.Input().mIsAe && mSaves && alone && pair == 0 && slig.mHalf ? liveOf(slig) : nullptr;
        // (and one not seen now, its screen not loaded, as the map has it: a lead that wants it gone is planned from other screens too. The Rupture Farms
        // return's path 18: #10022's rescue is planned from the other side of the level, where Slig#10005 is not loaded.)
        const bool zLone = (zSelf && zSelf->mZShoot && !zSelf->mPossessed && !zSelf->mAsleep) ||
                           (!nav.Input().mIsAe && mSaves && alone && pair == 0 && slig.mHalf && !slig.mLive && slig.mInputs[7] == 1 && slig.mState != 1 && liveOf(slig) == nullptr);
        std::vector<Goap::Fact> orbs;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam)
            {
                orbs.push_back({Key::Switch(World::HazardSwitch(e.mId)), 1});
            }
        }
        // (AO: a claw on its screen, which zaps any chant there: drawn off the screen instead, to be taken over on the next
        // one when it has come after him (the plan made again from where it is then). From a ledge over its floor with a
        // drop off the end of it, towards the nearer edge of the screen. Zulag 2's path 10: the Slig asleep at 4411 by the
        // lever of the kennel, with the claw of 4401: "Wait for the Slig to turn his back (facing right) then run off the
        // ledge and back into the other room ... You should now be in a position to safely possess the Slig below".)
        bool lured = false;
        // (AO, saving them: not one whose beat takes it off that screen by itself: it is off the claw's screen half the
        // time, and there is nothing to draw off. Nor from a ledge another Slig's beat comes onto on that screen: the walk
        // to the cell is in that one's sight. The Stock Yards' path 1: the Slig of 3439,322 with bounds 2630..3582 under
        // the claw of 3388, from the ledge of 3512,220 that the Slig of 4470 walks to 3536; dead twelve times, a5.)
        const s32 camLeft0 = sx / 1024 * 1024;
        const bool walksOff = mSaves && slig.mBeatMax > slig.mBeatMin && (slig.mBeatMin < camLeft0 || slig.mBeatMax > camLeft0 + 1024);
        if (!nav.Input().mIsAe && !orbs.empty() && slig.mSwitch <= 1 && !walksOff)
        {
            const s32 camLeft = sx / 1024 * 1024;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || nav.CameraOf(node.mX, node.mY - 5) != cam || sy - node.mY < 60 || sy - node.mY > 150 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                // (AO, saving them: nor a cell in the open under a Slig of the background that shoots whatever is in front of it: he
                // waits there for the Slig below to turn its back, and it is shot first. The Scrabania temple's path 3, dead at
                // 1514,1175 three times in four.)
                if (!LureCellOk(nav, world, static_cast<s32>(n)))
                {
                    continue;
                }
                bool othersLedge = false;
                for (const Entity& o : mSaves ? world.mEntities : NoneOf<Entity>())
                {
                    if (o.mKind != EntityKind::eSlig || o.mId == slig.mId || o.mGone || o.mHalf != node.mHalf || d.mStart.Has({Key::Mud(o.mId), 2}))
                    {
                        continue;
                    }
                    const s32 oy = o.mLive ? o.mLiveY : o.mY2;
                    const s32 ox = o.mLive ? o.mLiveX : o.CentreX();
                    // (the point of its beat nearest the cell: on the cell's screen, level with it)
                    const s32 nearX = o.mBeatMax > o.mBeatMin ? std::clamp(node.mX, o.mBeatMin, o.mBeatMax) : ox;
                    othersLedge = othersLedge || (std::abs(oy - node.mY) <= 40 && nav.CameraOf(nearX, oy - 5) == cam);
                }
                if (othersLedge)
                {
                    continue;
                }
                const bool left = node.mX - camLeft < camLeft + 1024 - node.mX;
                bool drop = false;
                for (s32 k = 0; k < node.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[node.mFirstEdge + k];
                    drop = drop || (e.mKind == EdgeKind::eFall && e.mLeft == left && nav.Nodes()[e.mTo].mY > node.mY + 40);
                }
                // (and only one that can come after him onto the next screen that way, along its floors: not through a
                // tunnel it can't get under, the Slig of 2577 past the one of 2426..2501, drawn off over and over)
                const s32 from = SligNode(nav, slig);
                const s32 nextCam = nav.CameraOf(left ? camLeft - 300 : camLeft + 1024 + 300, sy - 5);
                std::vector<s32> follow;
                if (!drop || from < 0 || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                                        { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                        SligWays(nav, world, false), follow))
                {
                    continue;
                }
                DomainStep lure;
                lure.mKind = StepKind::eLureSlig;
                lure.mEntity = slig.mId;
                lure.mEdge = static_cast<s32>(n);
                lure.mOther = left ? 1 : 0;
                add("Lure Slig#" + std::to_string(slig.mId) + " off its screen from " + std::to_string(node.mX) + "," + std::to_string(node.mY), {regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}}, orbs, 1500, lure);
                lured = true;
                break;
            }
        }
        // (AO: or, with no ledge over its floor, from its own floor at the edge of its screen, for one that goes after what it
        // has seen: seen there, it says "Freeze" and waits before it shoots (Slig::Brain_SpottedEnemy); gone off its screen in
        // that wait, it comes after him onto the next one (ToChase), where he is by then off its floor, in a cell to take it
        // over from. The Paramonian Temple's path 1, the Slig of 2588 by the lift, with the orb of 2634: "head right and get
        // the Slig to follow you. Run back and jump in the well to reappear in the background where you can safely chant to
        // possess your host".)
        // (AE, saving them, the same: FeeCo's lobby, Secret 26, the Slig of 1962..2162,460 under the orb of 2166,300, "Wait at
        // the edge for the Slig there to notice you, then step back into the previous screen and climb up to the first
        // ledge. When the Slig who is chasing you runs onto the screen, he'll get chopped up by the drill." Measured: gone
        // off its screen in its wait after "Freeze" it comes, later it is gone with the screen.)
        if ((!nav.Input().mIsAe || (nav.Input().mSaves && world.mFeeco)) && !orbs.empty() && slig.mSwitch <= 1 && !lured && slig.mState != 1 && slig.mInputs[1] == 1 && slig.mInputs[3] > 0)
        {
            const s32 from = SligNode(nav, slig);
            for (std::size_t n = 0; n < nav.Nodes().size() && from >= 0 && !lured; n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mHalf != slig.mHalf || node.mHazard || node.mRide || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) > 10 || mD.mRegions[n] < 0)
                {
                    continue;
                }
                // (the last cell of the screen, a walk over its edge onto the next, along the same floor)
                for (s32 k = 0; k < node.mEdgeCount && !lured; k++)
                {
                    const NavEdge& out = nav.Edges()[node.mFirstEdge + k];
                    const NavNode& over = nav.Nodes()[out.mTo];
                    const s32 nextCam = nav.CameraOf(over.mX, over.mY - 5);
                    if (out.mKind != EdgeKind::eWalk || nextCam == cam || std::abs(over.mY - node.mY) > 10)
                    {
                        continue;
                    }
                    bool nextOrb = false;
                    for (const Entity& e : world.mEntities)
                    {
                        nextOrb = nextOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nextCam);
                    }
                    std::vector<s32> follow;
                    if (nextOrb || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                                 { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                 SligWays(nav, world, false), follow))
                    {
                        continue;
                    }
                    // Where he waits for it, off its floor on that screen: of its scale first, then of the other (the
                    // take-over is planned again from there, with it on that screen)
                    s32 hide = -1;
                    for (s32 pass = 0; pass < 2 && hide < 0; pass++)
                    {
                        for (std::size_t h = 0; h < nav.Nodes().size(); h++)
                        {
                            const NavNode& c = nav.Nodes()[h];
                            if ((c.mHalf != slig.mHalf) != (pass == 1) || c.mHazard || c.mRide || c.mLow || nav.AtScreenEdge(static_cast<s32>(h)) || nav.CameraOf(c.mX, c.mY - 5) != nextCam ||
                                (c.mHalf == slig.mHalf && std::abs(c.mY - sy) <= 40) || mD.mRegions[h] < 0)
                            {
                                continue;
                            }
                            if (hide < 0 || std::abs(c.mX - over.mX) < std::abs(nav.Nodes()[hide].mX - over.mX))
                            {
                                hide = static_cast<s32>(h);
                            }
                        }
                    }
                    if (hide < 0)
                    {
                        continue;
                    }
                    // (begun a cell in from the edge: a cell over the screen's gap is stopped short of, on the screen before)
                    s32 at = static_cast<s32>(n);
                    for (s32 j = 0; j < node.mEdgeCount; j++)
                    {
                        const NavEdge& in = nav.Edges()[node.mFirstEdge + j];
                        const NavNode& c = nav.Nodes()[in.mTo];
                        if (in.mKind == EdgeKind::eWalk && (c.mX > node.mX) == (over.mX < node.mX) && c.mHalf == node.mHalf && std::abs(c.mY - node.mY) <= 10 &&
                            nav.CameraOf(c.mX, c.mY - 5) == cam && !c.mHazard && mD.mRegions[in.mTo] == mD.mRegions[n])
                        {
                            at = in.mTo;
                            break;
                        }
                    }
                    DomainStep lure;
                    lure.mKind = StepKind::eLureSlig;
                    lure.mEntity = slig.mId;
                    lure.mEdge = at;
                    lure.mOther = over.mX < node.mX ? 1 : 0;
                    lure.mTarget = static_cast<u32>(hide) + 1;
                    // (AE, saving them, in FeeCo: its way after him goes under a drill at work, which it runs into: dead then.
                    // The lobby's Secret 26, the Slig of 1962 into the drill of 1762.)
                    std::vector<Goap::Fact> lureGives = orbs;
                    // (its way along its floor on the next screen, past where the path to that screen ends: v103 looked at
                    // that path only, which stops at the screen's edge, short of the drill)
                    bool drilled = false;
                    for (std::size_t m = 0; nav.Input().mIsAe && world.mFeeco && m < nav.Nodes().size() && !drilled; m++)
                    {
                        const NavNode& c = nav.Nodes()[m];
                        if (c.mHalf != slig.mHalf || std::abs(c.mY - sy) > 10 || nav.CameraOf(c.mX, c.mY - 5) != nextCam || (c.mX - over.mX) * (over.mX - node.mX) < 0)
                        {
                            continue;
                        }
                        for (s32 high = 0; high < 2 && !drilled; high++)
                        {
                            const Entity* drill = Domain::DrillAt(nav, world, static_cast<s32>(m), high != 0);
                            drilled = drill && drill->mHalf == slig.mHalf && world.SweepRuns(*drill);
                        }
                    }
                    if (drilled)
                    {
                        lureGives.push_back({Key::Mud(slig.mId), 2});
                    }
                    add("Lure Slig#" + std::to_string(slig.mId) + " off its screen, seen from " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", to " +
                            std::to_string(nav.Nodes()[hide].mX) + "," + std::to_string(nav.Nodes()[hide].mY) + (drilled ? " into the drill" : ""),
                        {regionFact(at), {Key::Mud(slig.mId), 0}}, lureGives, 1500, lure);
                    lured = true;
                }
            }
        }
        // (AO, saving them: or one that comes after what it has seen, drawn onto the next screen of its floor under a thing
        // a lever drops there, the lever pulled from a shadow of that floor past the thing: gone off its screen in its wait
        // after "Freeze" it runs after him (Slig::Brain_SpottedEnemy, ToChase), and on the screen he is on, with him not
        // to be seen, it runs on for its stop_chase_delay and turns (Brain_Chasing, Brain_StopChasing). RuptureFarms' path
        // 18: the Slig of 8582 by the portal of 8782, the barrel of 7731 and the lever of 7535 in the shadow of 7424..7546:
        // "you need to be running and stop just to the left of the lever and in the shadows ... he stops where a certain
        // barrel will land. Yank the lever". Without, six rescues: "a Slig that can't be taken over watches", a5.)
        if (!nav.Input().mIsAe && mSaves && slig.mSwitch <= 1 && !lured && slig.mState != 1 && slig.mInputs[1] == 1 && slig.mInputs[3] > 0 && SligNode(nav, slig) >= 0)
        {
            for (const Entity& drop : world.mEntities)
            {
                if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0 || drop.mHalf != slig.mHalf)
                {
                    continue;
                }
                const s32 dropX = drop.CentreX();
                const s32 dropCam = nav.CameraOf(dropX, sy - 5);
                // (on the next screen along its floor, not on its own: SligSmashes has those)
                if (dropCam == cam || drop.mY1 > sy || (slig.mBeatMax > slig.mBeatMin && dropX >= slig.mBeatMin && dropX <= slig.mBeatMax))
                {
                    continue;
                }
                const bool leftOf = dropX < sx;
                for (const Entity& lever : world.mEntities)
                {
                    if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch != drop.mSwitch)
                    {
                        continue;
                    }
                    // (the side of the lever that is in the shadow)
                    s32 use = -1;
                    for (s32 side : {-1, 1})
                    {
                        const s32 n = UseNode(nav, lever, nullptr, side);
                        if (n >= 0 && mD.mRegions[n] >= 0 && (nav.Nodes()[n].mHidden || nav.Nodes()[n].mHiddenStill))
                        {
                            use = n;
                            break;
                        }
                    }
                    if (use < 0)
                    {
                        continue;
                    }
                    const NavNode& at = nav.Nodes()[use];
                    // (level with the Slig, on the thing's screen, the thing between the lever and where the Slig comes from)
                    if (std::abs(at.mY - sy) > 10 || nav.CameraOf(at.mX, at.mY - 5) != dropCam || (at.mX < dropX) != leftOf || std::abs(at.mX - dropX) < 60)
                    {
                        continue;
                    }
                    // (the cell of its screen he is seen from: the last one before the edge towards the thing, one cell in,
                    // and the Slig's way along the floor to under the thing)
                    s32 seenFrom = -1;
                    for (std::size_t n = 0; n < nav.Nodes().size() && seenFrom < 0; n++)
                    {
                        const NavNode& node = nav.Nodes()[n];
                        if (node.mHalf != slig.mHalf || node.mHazard || node.mRide || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) > 10 || mD.mRegions[n] < 0)
                        {
                            continue;
                        }
                        for (s32 k = 0; k < node.mEdgeCount; k++)
                        {
                            const NavEdge& out = nav.Edges()[node.mFirstEdge + k];
                            const NavNode& over = nav.Nodes()[out.mTo];
                            if (out.mKind == EdgeKind::eWalk && nav.CameraOf(over.mX, over.mY - 5) == dropCam && std::abs(over.mY - node.mY) <= 10)
                            {
                                seenFrom = static_cast<s32>(n);
                            }
                        }
                    }
                    std::vector<s32> under;
                    if (seenFrom < 0 || !nav.FindPath(SligNode(nav, slig), [&nav, dropX, sy](s32 x)
                                                      { return std::abs(nav.Nodes()[x].mX - dropX) <= 13 && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                      SligWays(nav, world, false), under))
                    {
                        continue;
                    }
                    // (AO, saving them: a Mudokon at its work under the thing is killed with the Slig. RuptureFarms' path 18: #6014 works at
                    // 7708, the barrel of Dropper#6000 lands on 7712..7726, a27. Not a precondition "that one saved first": its portal is
                    // the one this Slig watches, so nothing was planned and the workers were led into its sight instead, three shot, a31.
                    // It is called off the thing before the lure: ClearTheDropTask.)
                    std::vector<Goap::Fact> lurePre{regionFact(seenFrom), {Key::Mud(slig.mId), 0}};
                    DomainStep lure;
                    lure.mKind = StepKind::eLureSlig;
                    lure.mEntity = slig.mId;
                    lure.mEdge = seenFrom;
                    lure.mOther = leftOf ? 1 : 0;
                    lure.mTarget = static_cast<u32>(use) + 1;
                    lure.mLever2 = lever.mId + 1;
                    add("Lure Slig#" + std::to_string(slig.mId) + " under Dropper#" + std::to_string(drop.mId) + ", seen from " + std::to_string(nav.Nodes()[seenFrom].mX) + "," +
                            std::to_string(nav.Nodes()[seenFrom].mY) + ", and drop it with Lever#" + std::to_string(lever.mId) + " from " + std::to_string(at.mX) + "," + std::to_string(at.mY),
                        lurePre, {{Key::Mud(slig.mId), 2}}, 700, lure);
                    lured = true;
                    break;
                }
                if (lured)
                {
                    break;
                }
            }
        }
        // (from the other scale too, only where there is no cell of its own scale on its screen to do it from, and no
        // Slig of the other scale there for the chant to go to first: the chant takes one of either
        // (Abe::FindObjectToPossess; AE's would sooner have one of his scale). Scrabania's path 1: "You are now in the
        // background and can possess the Slig in the foreground".)
        bool otherScale = world.mTakeOverAcross || zChain || zLone;
        for (const Entity& other : world.mEntities)
        {
            otherScale = otherScale && !(other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf != slig.mHalf &&
                                         nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam);
        }
        // (AO, saving them: floors swapped with one that comes after him, SwapSpotOf: hung under the end of its ledge until it has
        // walked off it onto the floor below, which it can't come back up from, and up onto the ledge, where it is taken over
        // from. The Rupture Farms return's path 15, Slig#11006 on the ledge of 694: "jump to the left to avoid the Slig. Run to
        // the right and jump to the ledge where the Slig used to be. Now that you switched places go ahead and possess him".)
        // (one action with the take-over, DomainStep::mSwap: between the two the floor it is down on is no place for anything
        // else of the plan, and he is taken to be where the jump starts from, which is one region with the ledge's end)
        SwapSpot swap;
        const bool swaps = !nav.Input().mIsAe && mSaves && pair == 0 && SwapSpotOf(nav, world, slig, swap) &&
                           d.mRegions[nav.Edges()[static_cast<std::size_t>(swap.mEdge)].mFrom] == d.mRegions[swap.mTop];
        // (down there now: seen on a floor it comes down on)
        bool swapped = false;
        for (const SligAt& at : swaps ? world.mSligs : NoneOf<SligAt>())
        {
            swapped = swapped || (at.mId == slig.mId && !at.mPossessed && at.mY > nav.Nodes()[swap.mTop].mY + 40);
        }
        std::set<s32> regions;
        std::set<s32> hiddenRegions;
        bool any = false;
        // (AO, saving them: each scale's cells in two goes, first those level with no other awake Slig of their screen, then, for
        // the regions with none such, those with that Slig dead first: Domain::ChantLevelSligs)
        // (the cells in the graph's order, the first of a region taken; AO, saving them, for a spawner's Slig that is out after
        // him: the nearest by his way first, so that he chants from where he comes into the region, not from a cell the way
        // to which is past it. The Rupture Farms return's path 15, Slig#3009 on its platform of 4336..4411,213: taken over
        // "from 4411,316" under it, the way there from 4636,315 on that floor went up by 4561,212 beside it, and he was run
        // back and shot three times.)
        std::vector<std::size_t> cellOrder(nav.Nodes().size());
        for (std::size_t k = 0; k < cellOrder.size(); k++)
        {
            cellOrder[k] = k;
        }
        if (!nav.Input().mIsAe && mSaves && made && slig.mInputs[0] == 1 && mAbeNode >= 0 && AbeReaches(mAbeNode))
        {
            std::stable_sort(cellOrder.begin(), cellOrder.end(), [this](std::size_t a, std::size_t b)
                             { const s32 ca = mAbeReach[a] < 0 ? 1 << 30 : mAbeReach[a];
                               const s32 cb = mAbeReach[b] < 0 ? 1 << 30 : mAbeReach[b];
                               return ca < cb; });
        }
        const u32 pairAll = pair;
        for (s32 pp = 0; pp < (otherScale ? 4 : 2) && !(any && pp % 2 == 0); pp++)
        {
            const s32 pass = pp / 2;
            const bool dirty = pp % 2 == 1;
            for (std::size_t k = 0; k < cellOrder.size(); k++)
            {
                const std::size_t n = cellOrder[k];
                const NavNode& node = nav.Nodes()[n];
                // (AO, saving them: the pair's other Slig, the one level with a hung rim whose beat leaves the screen, is no pair from there:
                // the rim is waited at hung for its window and the Slig taken over alone, HangRimWindow)
                pair = pairAll;
                if (pairAll != 0 && !nav.Input().mIsAe && mSaves)
                {
                    const std::vector<u32> level = ChantLevelSligs(nav, world, d, static_cast<s32>(n), slig.mId, 0);
                    if (level.size() == 1 && level[0] == pairAll && HangRimWindow(nav, world, slig.mId, static_cast<s32>(n), level))
                    {
                        pair = 0;
                    }
                }
                // (nor a cell by a screen's edge where the floor goes on far off: stopped at, the stop slides him over onto
                // the other screen, and back for it he goes over again. Monsaic Lines' path 1, the take-over from 9456,1172.)
                // (AO: nor a cell in a screen's void, past its first or last cell he can stand in: told to stop there, he stops
                // short of it and the task waits for him to be on it for good. Paramonia's path 9, the take-over from 245,266, 11
                // into the void of the ledge of 245..323 and the way back to path 8: stood at 258, "too many steps", twice.)
                const s32 nodeLocal = node.mX - (node.mX >= 0 ? node.mX / 1024 : (node.mX - 1023) / 1024) * 1024;
                const bool atEdge = nav.AtScreenEdge(n) || (!nav.Input().mIsAe && (nodeLocal < 256 || nodeLocal > 624));
                // (AO: or a screen the rest of its beat takes it onto, where it comes by under him: the Rupture Farms return's
                // path 18, the Slig of 2305..3651 seen first off on the right, taken over from the ledge of 2363,215 on the left)
                const s32 nodeCam = nav.CameraOf(node.mX, node.mY - 5);
                const bool beatCam = !nav.Input().mIsAe && slig.mBeatMax > slig.mBeatMin && std::abs(sy - node.mY) <= 150 &&
                                     (nodeCam == nav.CameraOf(slig.mBeatMin, sy - 5) || nodeCam == nav.CameraOf(slig.mBeatMax, sy - 5));
                // (and not from a screen of its beat with an orb or claw of its own, unless that is gone: the orbs looked at
                // are those of the Slig's screen. Zulag 2's path 10: drawn off onto the next screen, it was to be taken over
                // from the ledge by the lever again, under the claw of 4401.)
                bool nodeOrb = false;
                for (const Entity& e : nodeCam != cam ? world.mEntities : NoneOf<Entity>())
                {
                    nodeOrb = nodeOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nodeCam);
                }
                // (AO: nor by an electric wall, which the chant's arms reach: Zulag 3's first path, burnt chanting at 365,694 by
                // the wall of 390)
                bool byWall = false;
                for (const NavFeature& f : nav.Input().mIsAe ? NoneOf<NavFeature>() : nav.Input().mFeatures)
                {
                    byWall = byWall || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == node.mHalf && node.mX >= f.mX1 - 40 && node.mX <= f.mX2 + 40 && node.mY >= f.mY1 && node.mY - 40 <= f.mY2);
                }
                // (FeeCo's pair: off the floor of each. The two on two floors: from the top one's, once it is let down its
                // trap door onto the other's (TrapDoorSligs), over the other by more than its floor.)
                bool offPair = true;
                s32 pairTop = 0;
                if (feecoMate && pair != 0)
                {
                    const s32 py = feecoMate->mLive ? feecoMate->mLiveY : feecoMate->mY2;
                    offPair = std::abs(node.mY - py) > 40;
                    if (std::abs(py - sy) > 40)
                    {
                        pairTop = static_cast<s32>(py < sy ? pair : slig.mId);
                        offPair = node.mY < std::max(py, sy) - 40;
                    }
                }
                // (AO, saving them: nor a cell level with the other of the pair on that one's screen with no wall between: it
                // shoots him long before the chant takes (Abe::Motion_150_Chant, 90 frames and 30; its shoot_on_sight_delay
                // 60). The Stock Yards' path 1, Secret Area B: from 4386,1278 where the portal lets him out, the Slig of
                // 4722,1283 facing him over the pit; dead 68 frames on, twice, a5.)
                bool inMateSight = false;
                if (!nav.Input().mIsAe && mSaves && pair != 0)
                {
                    const Entity* other = world.Find(pair);
                    const s32 my = other ? (other->mLive ? other->mLiveY : other->mY2) : 0;
                    const s32 mx = other ? (other->mLive ? other->mLiveX : other->CentreX()) : 0;
                    const s32 nearX = other && other->mBeatMax > other->mBeatMin ? std::clamp(node.mX, other->mBeatMin, other->mBeatMax) : mx;
                    // (hidden or not: a shadow is no cover while he chants, Domain::ChantLevelSligs)
                    inMateSight = other && std::abs(my - node.mY) <= 40 && nav.CameraOf(nearX, my - 5) == nodeCam &&
                                  !Domain::WallBetween(nav, nearX, node.mX, node.mY, node.mHalf);
                }
                // (nor level with one that spares a Slig taken over, spares(): it shoots Abe)
                for (const Entity& other : !alone || pair != 0 ? NoneOf<Entity>() : world.mEntities)
                {
                    if (other.mId == slig.mId || other.mKind != EntityKind::eSlig || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || !spares(other) ||
                        d.mStart.Has({Key::Mud(other.mId), 2}) || nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) != cam)
                    {
                        continue;
                    }
                    const s32 my = other.mLive ? other.mLiveY : other.mY2;
                    const s32 mx = other.mLive ? other.mLiveX : other.CentreX();
                    const s32 nearX = other.mBeatMax > other.mBeatMin ? std::clamp(node.mX, other.mBeatMin, other.mBeatMax) : mx;
                    inMateSight = inMateSight || (!node.mHidden && std::abs(my - node.mY) <= 40 && nav.CameraOf(nearX, my - 5) == nodeCam &&
                                                  !Domain::WallBetween(nav, nearX, node.mX, node.mY, node.mHalf));
                }
                // (AO, saving them: or a cell level with it, where he is hidden stood and it can't come: an enemy stopper that
                // stops it between them. It sees nothing in the shadow (Slig::Brain_Walking), it turns at the stopper
                // (HandleEnemyStopper), and chanted at with its back turned it panics (ToPanic) and never shoots into a shadow
                // (Brain_PanicRunning) for its panic_timeout, which has to outlast the chant: 100 frames once it is found
                // (Abe::Motion_150_Chant). The Stock Yards' path 2, Secret Area C: Slig#9003 penned in 5460..5560 by the stopper
                // of 5376..5449, he in the zone of 5329..5434 at 5385,213 with his way down past it; "never left a way" x40, a10.)
                const bool ownFloorHidden = !nav.Input().mIsAe && mSaves && pair == 0 && pairTop == 0 && std::abs(node.mY - sy) <= 40 && node.mHidden &&
                                            slig.mInputs[kSligPanicTimeout] >= 200 && StopperKeepsOff(world, sx, node.mX, sy, slig.mHalf);
                // (AO, saving them: nor a cell of the region he is in that he only gets to over the Slig's own floor, through
                // its beat and out of any shadow: he is shot on the way to the chant. The Stock Yards' path 2: Slig#9003's spot
                // of 5660,317 from 4486,319, the way over the top floor through 5460..5560; 148 deaths, a11.)
                bool overItsFloor = false;
                if (!nav.Input().mIsAe && mSaves && !ownFloorHidden && mAbeNode >= 0 && d.mRegions[mAbeNode] == d.mRegions[n] && std::abs(node.mY - sy) > 40 &&
                    node.mHalf == slig.mHalf && !node.mRide && !node.mHazard && !node.mLow && !atEdge && nodeCam == cam && offPair && !inMateSight)
                {
                    const s32 lo = (slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : sx) - 25;
                    const s32 hi = (slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : sx) + 25;
                    const auto onBeat = [&](s32 at)
                    {
                        const NavNode& c = nav.Nodes()[at];
                        return c.mHalf == slig.mHalf && !c.mHidden && std::abs(c.mY - sy) <= 40 && c.mX >= lo && c.mX <= hi;
                    };
                    std::vector<s32> way;
                    overItsFloor = !onBeat(mAbeNode) && !nav.FindPath(mAbeNode, static_cast<s32>(n), [&](const NavEdge& e)
                                                                      { return onBeat(e.mTo) ? -1 : e.mCost; }, way);
                }
                // (AO, saving them: nor, while there is another way, a cell level with another Slig awake on its screen: Domain::
                // ChantLevelSligs. Taken from in the end, it wants that one dead first.)
                std::vector<u32> levelSligs = !nav.Input().mIsAe && mSaves && !ownFloorHidden ? ChantLevelSligs(nav, world, d, static_cast<s32>(n), slig.mId, pair) : std::vector<u32>{};
                // (AO, saving them: but the rim a hop over a gap hangs from, while each of those Sligs' beats leaves this screen: waited for
                // hung, up and chanted at when none of them is in sight, DomainStep::mWindow, BeatWayTask::Window. The Stock Yards' path 1,
                // Secret B: Slig#8006 from the rim of 4536,1278 with Slig#8007 off on its way to 5509.)
                s32 hopFrom = -1;
                const bool windowStand = !levelSligs.empty() && pair == 0 && HangRimWindow(nav, world, slig.mId, static_cast<s32>(n), levelSligs, &hopFrom);
                if (windowStand)
                {
                    levelSligs.clear();
                }
                if (levelSligs.empty() == dirty)
                {
                    continue;
                }
                std::set<s32>& seen = ownFloorHidden ? hiddenRegions : regions;
                // (AO, saving them, one floors are swapped with: from the end of its ledge with it down, and from no cell of the
                // floor it comes down on while it is up: the chant brings it down onto that floor long before it takes. The
                // Rupture Farms return's path 15: chanting at 4386,795, Slig#11006 was off its ledge and down at 4511 46 frames
                // on and shot him 20 after that, 66 into a chant of some 120.)
                const bool swapStand = swaps && static_cast<s32>(n) == swap.mTop;
                if (swaps && !swapStand && (node.mLine == nav.Nodes()[swap.mTop].mLine || (!swapped && std::find(swap.mDrops.begin(), swap.mDrops.end(), node.mLine) != swap.mDrops.end())))
                {
                    continue;
                }
                if ((node.mHalf != slig.mHalf) != (pass == 1) || node.mRide || node.mHazard || node.mLow || atEdge || (nodeCam != cam && !beatCam) || nodeOrb || byWall ||
                    (std::abs(node.mY - sy) <= 40 && pairTop == 0 && !ownFloorHidden && !swapStand) || !offPair || inMateSight || overItsFloor || (!swapStand && !windowStand && !seen.insert(d.mRegions[n]).second))
                {
                    continue;
                }
                // (the chain: from a cover he stands in, with each of the others nearer to it than this one burst first; and
                // the lone one in the background from a cover as well, when taken over from the foreground: from its own scale
                // it is as before, Scrabania temple's path 3, #4006 taken over from 271,1152 to pull the lever of 4009)
                if ((zChain && (!node.mZCover || node.mHalf)) || (zLone && pass == 1 && !node.mZCover))
                {
                    regions.erase(d.mRegions[n]);
                    continue;
                }
                any = true;
                // (a window stand is where a hop over the gap hangs him: from the region the hop is from, and in the region of the rim after)
                std::vector<Goap::Fact> pre{regionFact(windowStand && hopFrom >= 0 ? hopFrom : static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
                pre.insert(pre.end(), orbs.begin(), orbs.end());
                for (const Goap::Fact& f : offFloorMates)
                {
                    if (std::find(pre.begin(), pre.end(), f) == pre.end())
                    {
                        pre.push_back(f);
                    }
                }
                for (const u32 id : levelSligs)
                {
                    if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(id), 2}) == pre.end())
                    {
                        pre.push_back({Key::Mud(id), 2});
                    }
                }
                const auto far = [&node](const Entity& e)
                {
                    const s32 dx = (e.mLive ? e.mLiveX : e.CentreX()) - node.mX;
                    const s32 dy = (e.mLive ? e.mLiveY : e.mY2) - node.mY;
                    return dx * dx + dy * dy;
                };
                for (const Entity* other : zOthers)
                {
                    if (far(*other) <= far(slig))
                    {
                        pre.push_back({Key::Mud(other->mId), 2});
                    }
                }
                // (AO: and the Slogs the map has asleep on the screen chanted on dead first: the chant wakes them, and they
                // come for him. The Rupture Farms return's path 8, the Slog of 3449 under the Slig of 3512: chanted at from
                // 3337, it woke and had him. "When you reach the next sleeping Slog do the same thing you did before".)
                // (not one whose floor is below a ledge he chants from: woken, it jumps up at him under the ledge and gets
                // nowhere. Zulag 3's first path, "turn and run to the right and jump to the ledge. Everyone is awake ...
                // Possess the Slig and have the Slog follow you": measured by hand (rfr/h13c.txt), chanting at 1514,694 the
                // Slog of 1555,796 woke and did Slog_JumpUpwards under him, and the Slig was his.)
                for (const Entity& slog : world.mAoSlogsAsleep)
                {
                    if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == node.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == nodeCam && !d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}) &&
                        node.mY >= slog.mY2 - 60)
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(slog.mId)), 1});
                    }
                }
                DomainStep step;
                step.mKind = StepKind::eBurstSlig;
                step.mEntity = slig.mId;
                step.mEdge = static_cast<s32>(n);
                step.mOwnFloor = ownFloorHidden;
                step.mSwap = swapStand ? swap.mEdge + 1 : 0;
                step.mWindow = windowStand;
                // (AO: or the Slog set on another Slig it can't shoot, a wall between: "Here boy", along to that one's screen,
                // "Get 'em", and the Slog called back and shot. Zulag 2's path 10: "possess the Slig and command the Slog
                // to follow you to the right. Have him attack the other Slig before you kill him and yourself": the Slig of
                // 2577 past the tunnel of 2426..2501.)
                // (the Slig that does it: the one taken over, or the second of a pair; who: the take-over's name, and the facts and cost
                // it has as a burst)
                const auto setSlogs = [&](const Entity& user, const std::string& who, const std::vector<Goap::Fact>& burstGives, s32 cost)
                {
                    const s32 ux = user.mLive ? user.mLiveX : user.CentreX();
                    const s32 uy = user.mLive ? user.mLiveY : user.mY2;
                    const s32 setFrom = !nav.Input().mIsAe ? nav.NodeAt(ux, uy, user.mHalf, 30) : -1;
                    // (AO: and one the map has asleep, woken by the Slig's call)
                    std::vector<Entity> slogs = setFrom >= 0 && nav.Input().mSligsPullLevers ? world.mEntities : std::vector<Entity>{};
                    if (setFrom >= 0 && nav.Input().mSligsPullLevers)
                    {
                        slogs.insert(slogs.end(), world.mAoSlogsAsleep.begin(), world.mAoSlogsAsleep.end());
                    }
                    for (const Entity& slog : slogs)
                    {
                        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mHalf != user.mHalf || slog.mInputs[3] > slog.mInputs[2])
                        {
                            continue;
                        }
                        for (const Entity& other : world.mEntities)
                        {
                            if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mId == user.mId || other.mGone || other.mSwitch > 1 || other.mHalf != user.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                            {
                                continue;
                            }
                            const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                            const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                            const s32 tcam = nav.CameraOf(tx, ty - 5);
                            std::vector<s32> way;
                            if (!nav.FindPath(setFrom, [&nav, ty, tcam](s32 x)
                                              { const NavNode& c = nav.Nodes()[x];
                                                return std::abs(c.mY - ty) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == tcam; },
                                              SligWays(nav, world, false), way))
                            {
                                continue;
                            }
                            const s32 end = way.empty() ? setFrom : nav.Edges()[way.back()].mTo;
                            // (or one it mustn't shoot: under a claw whose alarm lets Sligs out, where a Slog's bite is no shot.
                            // Zulag 3's path 9: "Call the Slog and lead him back to the left where you can NOW have the Slog
                            // attack the Slig. Lead the Slog back to the right and kill him. Do NOT fire in the Commando room!",
                            // the Slig of 1503 under the claw of 1348)
                            const bool alarm = OnAlarmCam(nav, world, tx, ty);
                            if (!alarm && !WallBetween(nav, nav.Nodes()[end].mX, tx, nav.Nodes()[end].mY, other.mHalf))
                            {
                                continue;
                            }
                            // (with the Slog shut away behind a Slig lock's gate: the lock's code said with the Slig first, and the
                            // Slog called through. The same path: "go to the voice print machine and once again say "hi" and repeat
                            // the VPIC to turn off the energy field. Call the Slog", the lock of 2338 and the Slog asleep at 2602.)
                            std::vector<Goap::Fact> setGives = burstGives;
                            setGives.push_back({Key::Mud(other.mId), 2});
                            setGives.push_back({Key::kSlogLoose, 0});
                            u32 lockFirst = 0;
                            const s32 slogAt = nav.NodeAt(slog.mLive ? slog.mLiveX : slog.CentreX(), slog.mLive ? slog.mLiveY : slog.mY2, slog.mHalf, 30);
                            std::vector<Goap::Fact> gates;
                            if (slogAt >= 0 && !SligWay(nav, setFrom, [slogAt](s32 n)
                                                        { return n == slogAt; }, &gates, nullptr).empty())
                            {
                                for (const Entity& lock : world.mEntities)
                                {
                                    if (lockFirst == 0 && lock.mKind == EntityKind::eSligLock && lock.mSwitch > 1 && world.Switch(lock.mSwitch) == 0 && world.mLockCodes.count(lock.mId) != 0 &&
                                        lock.mHalf == user.mHalf && std::find(gates.begin(), gates.end(), Goap::Fact{Key::Switch(lock.mSwitch), 1}) != gates.end() &&
                                        (AtSligLock(nav, lock, setFrom) || !SligWay(nav, setFrom, [&nav, &lock](s32 n)
                                                                                   { return AtSligLock(nav, lock, n); }, nullptr, &world).empty()))
                                    {
                                        lockFirst = lock.mId + 1;
                                        setGives.push_back({Key::Switch(lock.mSwitch), 1});
                                    }
                                }
                            }
                            DomainStep set = step;
                            set.mTarget = other.mId + 1;
                            set.mSetSlog = slog.mId + 1;
                            set.mLockFirst = lockFirst;
                            add(who + (lockFirst != 0 ? ", open SligLock#" + std::to_string(lockFirst - 1) + " with it" : "") + " and set Slog#" + std::to_string(slog.mId) + " on Slig#" +
                                    std::to_string(other.mId),
                                pre, setGives, cost, set);
                        }
                    }
                };
                if (pair != 0)
                {
                    step.mPair = pair + 1;
                    pre.push_back({Key::Mud(pair), 0});
                    if (pairTop != 0)
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(static_cast<u32>(pairTop))), 1});
                    }
                    add("Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre,
                        {{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}}, 900, step);
                    // (AO: or the second of the pair sets a Slog on another Slig, as below)
                    setSlogs(*world.Find(pair), "Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," +
                                 std::to_string(node.mY),
                             {{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}}, 1000);
                    PairShootsOn(slig, pair, node, pre, step);
                    continue;
                }
                std::vector<Goap::Fact> burstGives{{Key::Mud(slig.mId), 2}};
                if (windowStand && hopFrom >= 0)
                {
                    burstGives.push_back(regionFact(static_cast<s32>(n)));
                }
                add("Take over Slig#" + std::to_string(slig.mId) + " and burst it from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + (ownFloorHidden ? ", hidden on its floor" : ""), pre,
                    burstGives, ownFloorHidden ? 580 : 600, step);
                const std::size_t burst = d.mActions.size() - 1;
                // (AO, saving them: or walked first into the trigger zone of Slog kennels on a floor it can get to, past a hazard
                // Abe can clear first (a UXB turned off), and stood there between them to shoot what they let out, ClearSligTask's
                // ambush: the kennels' floor is open after. The Scrabanian Temple's path 1, Secret Area A: "Chant to possess the
                // Slig ... Run into the next room and stand exactly in the middle of the screen ... A Slog will charge from the
                // left. Kill it with a SINGLE shot then turn to the right and kill the Slog charging from that side", Slig#7000
                // past UXB#7005 into the zone of 428..625.)
                const s32 zoneFrom = !nav.Input().mIsAe && mSaves ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                for (const NavFeature& zone : zoneFrom >= 0 ? nav.Input().mFeatures : NoneOf<NavFeature>())
                {
                    std::vector<s32> clears;
                    std::vector<std::size_t> kennels;
                    const s32 into = AoKennelZoneWalk(nav, world, zoneFrom, zone, &clears, &kennels);
                    std::vector<Goap::Fact> zonePre = pre;
                    std::vector<Goap::Fact> zoneGives{{Key::Mud(slig.mId), 2}};
                    for (const std::size_t k : kennels)
                    {
                        if (!d.mStart.Has({Key::Switch(World::KennelSwitch(k)), 1}))
                        {
                            zoneGives.push_back({Key::Switch(World::KennelSwitch(k)), 1});
                        }
                    }
                    // (a hazard on its way that Abe can clear is a precondition: the UXB turned off first, DisarmTask's slap window on the
                    // beat of the Slig that guards it. The Scrabanian Temple's path 1, UXB#7005 under the patrol of Slig#7000)
                    if (into < 0 || zoneGives.size() < 2)
                    {
                        continue;
                    }
                    for (const s32 sw : clears)
                    {
                        if (std::find(zonePre.begin(), zonePre.end(), Goap::Fact{Key::Switch(sw), 1}) == zonePre.end())
                        {
                            zonePre.push_back({Key::Switch(sw), 1});
                        }
                    }
                    DomainStep walkIn = step;
                    walkIn.mZone = into + 1;
                    for (const std::size_t k : kennels)
                    {
                        walkIn.mKennels.push_back(static_cast<s32>(k));
                    }
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it into the zone of the Slog kennels at " +
                            std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mX) + "," + std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mY),
                        zonePre, zoneGives, 1500, walkIn);
                }
                // (AO, saving them: or walked into the zone of an invisible switch that lets out spawners' Sligs which walk no chase
                // (SpawnZoneWalk): they drop and shoot it, the switch is on for good, and they stay on their floor to be thrown at from the
                // screen over it (GrenadeTarget::mLetOut). The Slig taken over is the price. The Rupture Farms return's path 15, Slig#17008
                // off the end of the floor of 792 into the zone of switch 60 at 5573..5745,1175, whose four Sligs keep #18022 and
                // #18023's portal: "Possess the Slig below you and have him drop down one level ... Four other Sligs fall from the sky
                // and kill you. Now drop down and stand about in the middle of the ledge and start throwing grenades down the hole".)
                std::set<s32> sprung;
                for (const NavFeature& zone : zoneFrom >= 0 ? nav.Input().mFeatures : NoneOf<NavFeature>())
                {
                    const s32 into = SpawnZoneWalk(nav, world, zoneFrom, zone);
                    if (into < 0 || d.mStart.Has({Key::Switch(zone.mSwitch), 1}) || !sprung.insert(zone.mSwitch).second)
                    {
                        continue;
                    }
                    DomainStep walkIn = step;
                    walkIn.mZone = into + 1;
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it into the zone of switch " + std::to_string(zone.mSwitch) + " at " +
                            std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mX) + "," + std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mY),
                        pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(zone.mSwitch), 1}}, 1500, walkIn);
                }
                // AE, for a run that saves Mudokons: or walked onto a mine on a floor it can get to first, which blows up with it,
                // where nothing else clears that mine. The Mines' path 2, Secret 4: "possess the Slig below and walk him onto
                // the mine below him", the mine of 3511,1740 in front of the door the Mudokons are behind, with no rocks there.
                // (Measured: run off the end of its floor at 3524,1680 it came down past the mine, at 3481,1740, and walked back
                // right onto it, the two went up together, and he was back by his chant at 3485,1621.)
                const s32 sligNode = nav.Input().mIsAe && mSaves ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                for (const Entity& mine : sligNode >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mSwitch <= 1 || mine.mHalf != slig.mHalf || d.mStart.Has({Key::Switch(mine.mSwitch), 1}))
                    {
                        continue;
                    }
                    const s32 mineNode = nav.NodeAt(mine.CentreX(), mine.mY2, mine.mHalf, 30);
                    std::vector<s32> way;
                    if (mineNode < 0 || mineNode == sligNode || !nav.FindPath(sligNode, mineNode, SligWaysOnto(nav, world, mineNode), way))
                    {
                        continue;
                    }
                    DomainStep onto = step;
                    onto.mOnto = mine.mId + 1;
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it onto Mine#" + std::to_string(mine.mId), pre,
                        {{Key::Mud(slig.mId), 2}, {Key::Switch(mine.mSwitch), 1}}, 700, onto);
                }
                setSlogs(slig, "Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY), {{Key::Mud(slig.mId), 2}}, 700);
                // (AO: on a floor a Slog is loose on, it shoots that first, ClearSligTask's ambush: the Slog dealt with too.
                // Zulag 2's path 10: "possess the Slig and command the Slog to follow you", from the hidden ledge of
                // 1464,216 with the Slog after him below.)
                const s32 sligAt = !nav.Input().mIsAe ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                if (sligAt >= 0 && mLooseLines.count(nav.Nodes()[sligAt].mLine) != 0)
                {
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor with it", pre,
                        {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}}, 650, step);
                    // (and on to another Slig it can get to after, shot too: the Slog was to have got that one. Zulag 2's path
                    // 10: "Have him attack the other Slig before you kill him and yourself", the Slig of 2577.)
                    for (const Entity& other : nav.Input().mSligsPullLevers ? world.mEntities : NoneOf<Entity>())
                    {
                        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                        {
                            continue;
                        }
                        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                        const s32 tcam = nav.CameraOf(tx, ty - 5);
                        std::vector<s32> way;
                        if (!nav.FindPath(sligAt, [&nav, tx, ty, tcam, &other](s32 x)
                                          { const NavNode& c = nav.Nodes()[x];
                                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   !WallBetween(nav, c.mX, tx, c.mY, other.mHalf); },
                                          SligWays(nav, world, false), way))
                        {
                            continue;
                        }
                        DomainStep both = step;
                        both.mTarget = other.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor and Slig#" + std::to_string(other.mId) + " with it", pre,
                            {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}, {Key::Mud(other.mId), 2}}, 640, both);
                    }
                }
                // Or walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what
                // he can't get to himself. Scrabania's path 7: "climb the left ledges to the screen above and chant to
                // possess the Slig. Have him go to the right and kill the sleeping Slig. Take the elevator down then drop
                // to the ground and pull the lever."
                s32 from = nav.Input().mSligsPullLevers ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
                // (AO: one stood in the void past a screen's edge, where no cell is: from the nearest cell of its floor, a few
                // cells off. Paramonia's path 9, Slig#1008 at 661 past the edge at 624 of the floor of 245..622: no cell, so it
                // was never walked to shoot Slig#2003, and the way out that needs that one dead was never found. "Use him to
                // kill the other Slig on the right then destroy him".)
                for (s32 k = 1; from < 0 && !nav.Input().mIsAe && nav.Input().mSligsPullLevers && k <= 3; k++)
                {
                    for (const s32 side : {-1, 1})
                    {
                        const s32 near = nav.NodeAt(sx + side * k * NavGraph::GridStep(slig.mHalf), sy, slig.mHalf, 30);
                        if (from < 0 && near >= 0 && !nav.Nodes()[near].mRide)
                        {
                            from = near;
                        }
                    }
                }
                for (const Entity& lever : from >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mSwitch <= 1 || world.Switch(lever.mSwitch) != 0 || lever.mHalf != slig.mHalf)
                    {
                        continue;
                    }
                    // (AO, saving them: a lever whose switch nothing known reads, SwitchIsRead, is a way of last resort: the walk
                    // to it is likely for nothing, and its take-over outbid the ones that shoot at once. The Rupture Farms
                    // return's path 15, Lever#12011 of switch 61: "pull Lever#12011 sw61 with it, then shoot Slig#12013" in
                    // every plan. Not left out: what reads a switch is not all known. Scrabania's path 7, Lever#17003 of
                    // switch 52, pulled by Slig#15000, is the only way on there, and left out he was stuck with 33.)
                    const bool unread = !nav.Input().mIsAe && mSaves && !SwitchIsRead(nav, world, lever.mSwitch);
                    const s32 use = SligUseNode(nav, world, lever, from, 0, false, nullptr);
                    if (use < 0)
                    {
                        continue;
                    }
                    DomainStep pull = step;
                    pull.mOther = lever.mId + 1;
                    // (AO: with the Slogs the map has asleep on the lever's screen dead too: its shots there wake them, and they are
                    // loose on the floors he goes back by. The Rupture Farms return's path 8: the Slig pulled lever 46 at 2462 and
                    // woke the Slog asleep at 2428 below; on his way back to lever 85 it had him six times.)
                    std::vector<Goap::Fact> pullPre = pre;
                    const s32 leverCam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
                    for (const Entity& slog : world.mAoSlogsAsleep)
                    {
                        const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog.mId)), 1};
                        if (!nav.Input().mIsAe && !slog.mGone && slog.mHalf == lever.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == leverCam && !d.mStart.Has(dead) &&
                            std::find(pullPre.begin(), pullPre.end(), dead) == pullPre.end())
                        {
                            pullPre.push_back(dead);
                        }
                    }
                    // (AO, saving them: and the Sligs spawners let out after it on the screens of its way, ArmedChaser: it comes onto
                    // each as he would, and shoots what comes out at it (ClearSligTask). The Rupture Farms return's path 18: taken
                    // over from the zone of 49 at 2313,215, it shot the Slig let out at 3737 on its way to lever 84; with that
                    // Slig left to be, #3006 and #5009 were led past it and he was shot at 3423 each time.)
                    std::vector<Goap::Fact> pullGives{{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}};
                    std::vector<s32> pullWay;
                    if (mSaves && !nav.Input().mIsAe && nav.FindPath(from, use, SligWays(nav, world, false), pullWay))
                    {
                        std::vector<s32> on{from};
                        for (s32 idx : pullWay)
                        {
                            on.push_back(nav.Edges()[idx].mTo);
                        }
                        for (std::size_t k = 0; k < world.mEntities.size(); k++)
                        {
                            const Entity& out = world.mEntities[k];
                            const Goap::Fact dead{Key::Mud(out.mId), 2};
                            if (out.mId == slig.mId || out.mHalf != slig.mHalf || d.mStart.Has(dead) || !ArmedChaser(nav, world, k, static_cast<s32>(n)))
                            {
                                continue;
                            }
                            bool level = false;
                            for (s32 c : on)
                            {
                                const NavNode& at = nav.Nodes()[c];
                                level = level || (std::abs(at.mY - out.mY2) <= 30 && nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(out.CentreX(), out.mY2 - 5) && !WallBetween(nav, at.mX, out.CentreX(), at.mY, at.mHalf));
                            }
                            if (level)
                            {
                                pullGives.push_back(dead);
                            }
                        }
                    }
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it",
                        pullPre, pullGives, unread ? 1800 : 900, pull);
                    // (AO, saving them: and pulled again as each Slig over the self-closing trap door it opens comes onto it, the
                    // Sligs it drops alive onto its floor shot as they land (ClearSligTask::DropSligs). The Rupture Farms return's
                    // path 12: "Possess him then go start pulling the lever on the left to drop the Sligs above you down to your
                    // level. Shoot them as they land. Repeat until everyone is dead including yourself.")
                    s32 dropDoor = -1;
                    const std::vector<u32> dropped = AoLeverDropsAlive(nav, world, lever, use, &dropDoor);
                    if (!dropped.empty())
                    {
                        DomainStep drops = pull;
                        drops.mDropSligs = true;
                        std::vector<Goap::Fact> dropGives{{Key::Mud(slig.mId), 2}};
                        std::string names;
                        for (const u32 id : dropped)
                        {
                            if (!d.mStart.Has({Key::Mud(id), 2}))
                            {
                                dropGives.push_back({Key::Mud(id), 2});
                                names += " #" + std::to_string(id);
                                drops.mGroup.push_back(id);
                            }
                        }
                        const NavFeature& df = nav.Input().mFeatures[static_cast<std::size_t>(dropDoor)];
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and drop the Sligs" + names + " through the trap door at " +
                                std::to_string((df.mX1 + df.mX2) / 2) + "," + std::to_string(df.mY1) + " with Lever#" + std::to_string(lever.mId) + ", shot as they land",
                            pullPre, dropGives, 1100, drops);
                    }
                    // (AO: and on from a lever that sets a Slog kennel going to another such, once the first has let out all it
                    // has: both are its to pull, as Abe's pulls are dear (UseThing). The Rupture Farms return's path 11: "Let your
                    // gun cool down then head to the left. Pull the lever in this room from the right side and shoot the Slog
                    // coming in from the left", the lever of 114 and then the one of 113 past the wall 114 turns off.)
                    for (const Entity& next : !nav.Input().mIsAe && SetsKennel(world, lever) ? world.mEntities : NoneOf<Entity>())
                    {
                        if (next.mId == lever.mId || next.mGone || next.mHalf != slig.mHalf || world.Switch(next.mSwitch) != 0 || !SetsKennel(world, next))
                        {
                            continue;
                        }
                        if (SligUseNode(nav, world, next, use, lever.mSwitch, false, nullptr) < 0)
                        {
                            continue;
                        }
                        DomainStep both = pull;
                        both.mLever2 = next.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " and then Lever#" + std::to_string(next.mId) + " sw" + std::to_string(next.mSwitch) + " with it",
                            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Switch(next.mSwitch), 1}}, 950, both);
                    }
                    // (AO: and on from any lever to another it can get to after: the Slig taken over is spent with the first pull, and
                    // where it is the only way to a second lever another goal wants (a door's errand), a plan that pulls the first alone
                    // leaves that one for good. Only PlanSparingWantedSligs plans with it (Key::kSparing): planned freely, Zulag 3's path 7
                    // had Slig#8004 pull 132 and 74 for Mudokon#8007, and the chant at 1464,1173 was turned back from by the reflex off a
                    // floor over and over, st r8a. The Rupture Farms return's path 8: Abe's pull of Lever#2007 (85) given up to the
                    // Slogs, Slig#4003 pulled it for Mudokon#2006's rescue, and Lever#3003 (46, the door of path 14) was out of reach
                    // after: back and forth between paths 8 and 4 to the end, b91.)
                    for (const Entity& next : !nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
                    {
                        if (next.mKind != EntityKind::eLever || next.mId == lever.mId || next.mGone || next.mSwitch <= 1 || next.mSwitch == lever.mSwitch || next.mHalf != slig.mHalf ||
                            world.Switch(next.mSwitch) != 0 || (SetsKennel(world, lever) && SetsKennel(world, next)))
                        {
                            continue;
                        }
                        if (SligUseNode(nav, world, next, use, lever.mSwitch, false, nullptr) < 0)
                        {
                            continue;
                        }
                        std::vector<Goap::Fact> bothPre = pullPre;
                        bothPre.push_back({Key::kSparing, 1});
                        const s32 nextCam = nav.CameraOf(next.CentreX(), next.mY2 - 5);
                        for (const Entity& slog : world.mAoSlogsAsleep)
                        {
                            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog.mId)), 1};
                            if (!slog.mGone && slog.mHalf == next.mHalf && nav.CameraOf(slog.CentreX(), slog.mY2 - 5) == nextCam && !d.mStart.Has(dead) &&
                                std::find(bothPre.begin(), bothPre.end(), dead) == bothPre.end())
                            {
                                bothPre.push_back(dead);
                            }
                        }
                        DomainStep both = pull;
                        both.mLever2 = next.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " and then Lever#" + std::to_string(next.mId) + " sw" + std::to_string(next.mSwitch) + " with it",
                            bothPre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Switch(next.mSwitch), 1}}, kSligTwoLeversCost, both);
                    }
                    // (and on from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper
                    // than the pull alone: the Slig taken over is spent either way, and a Slig the plan has no use for dead
                    // now may well be in the way of what comes after, which a plan for the lever alone doesn't see: the
                    // Scrabanian Temple's path 3, "Pull the lever to light the torch ... Now go right and kill the lone Slig
                    // then end your own miserable life", the Slig that watches the hand stone)
                    for (const Entity& other : world.mEntities)
                    {
                        if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                        {
                            continue;
                        }
                        const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                        const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                        const s32 tcam = nav.CameraOf(tx, ty - 5);
                        std::vector<s32> on;
                        if (!nav.FindPath(use, [&nav, tx, ty, tcam](s32 x)
                                          { const NavNode& c = nav.Nodes()[x];
                                            return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                                          SligWays(nav, world, false), on))
                        {
                            continue;
                        }
                        DomainStep both = pull;
                        both.mTarget = other.mId + 1;
                        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and pull Lever#" + std::to_string(lever.mId) + " sw" + std::to_string(lever.mSwitch) + " with it, then shoot Slig#" + std::to_string(other.mId),
                            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(lever.mSwitch), 1}, {Key::Mud(other.mId), 2}}, 890, both);
                    }
                }
                // Or walked to where another Slig is level with it on its screen, within the 200 of a shot
                // (ClearSligTask::AsSlig), and made to shoot it, across a gap too:
                // one he can't get past himself. Scrabania's path 8: "Possess the Slig and have him head to the right
                // until he can shoot another Slig across the gap."
                for (const Entity& other : from >= 0 ? world.mEntities : NoneOf<Entity>())
                {
                    if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                    {
                        continue;
                    }
                    // (AO, saving them: not one asleep of its own floor with a Mudokon between them, AoMudBetween: woken by the chant,
                    // it shoots back, and the gunfire takes it. The Rupture Farms return's path 16: Slig#10002 asleep at 3412,1276 taken over to shoot
                    // Slig#10016 at 3587, #10005 at 3462 shot four times out of four.)
                    if (!nav.Input().mIsAe && mSaves && other.mState == 1 && AoMudBetween(world, slig, other))
                    {
                        continue;
                    }
                    const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                    const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                    const s32 tcam = nav.CameraOf(tx, ty - 5);
                    std::vector<s32> way;
                    if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                                      { const NavNode& c = nav.Nodes()[x];
                                        return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                                   (nav.Input().mIsAe || !WallBetween(nav, c.mX, tx, c.mY, c.mHalf)); },
                                      SligWays(nav, world, false), way))
                    {
                        continue;
                    }
                    DomainStep shoot = step;
                    shoot.mTarget = other.mId + 1;
                    // (AO, saving them: and the others level with that one on its screen that don't fire at a Slig taken over
                    // (shoot_possessed_sligs off): shot one after the other from where it stands, "drop down and waste them")
                    std::vector<Goap::Fact> gives{{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}};
                    std::string names;
                    for (const Entity& more : !nav.Input().mIsAe && mSaves ? world.mEntities : NoneOf<Entity>())
                    {
                        if (more.mKind == EntityKind::eSlig && more.mId != slig.mId && more.mId != other.mId && !more.mGone && more.mSwitch <= 1 && more.mHalf == other.mHalf &&
                            !d.mStart.Has({Key::Mud(more.mId), 2}) && std::abs((more.mLive ? more.mLiveY : more.mY2) - ty) <= 30 &&
                            nav.CameraOf(more.mLive ? more.mLiveX : more.CentreX(), ty - 5) == tcam && more.mInputs[kSligShootsPossessed] == 0 && other.mInputs[kSligShootsPossessed] == 0)
                        {
                            gives.push_back({Key::Mud(more.mId), 2});
                            names += " and Slig#" + std::to_string(more.mId);
                        }
                    }
                    shoot.mAllOfFloor = !names.empty();
                    add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + names + " with it",
                        pre, gives, 900, shoot);
                    // (it bursts all the same after: taken over only to burst it, a Slig it could shoot is a waste, so that
                    // costs more. Scrabania's path 8: looking about, the Slig asleep at 1528 was burst, and with it went the
                    // only way to the guard of the gap to path 9. Left for if the shot keeps failing.)
                    d.mActions[burst].mCost = std::max(d.mActions[burst].mCost, d.mActions.back().mCost + 1);
                }
            }
        }
        pair = pairAll;
        // (AE, with Mudokons to save: or, a half-scale one, taken over from a cell of its screen off its floor, walked along
        // its floor to over a Slig in front that walks among Mudokons, and made to shoot it out of the screen (Down + Throw,
        // Bullet.cpp's ePossessedSligZBullet_1: the nearest bigger thing within a cell of its x on the screen),
        // ClearSligTask::LeverStep. The Mines' path 10: "possess the Slig in the background with you ... Use him to shoot
        // the other in the foreground (very carefully, from the right edge of the screen when the target Slig is also on the
        // right)", the Slig of 1287 among the four blind Mudokons, where the car stops; left, it shot him as he got out of the
        // car. From the ledge of 1055..1120,560, 40 over the Slig's floor: at half scale that is a floor of its own, which
        // the take-overs above, at 40 whatever the scale, don't count.)
        const s32 behindAt = nav.Input().mIsAe && mSaves && slig.mHalf ? nav.NodeAt(sx, sy, true, 30) : -1;
        s32 behindX1 = sx;
        s32 behindX2 = sx;
        for (const NavNode& c : behindAt >= 0 ? nav.Nodes() : NoneOf<NavNode>())
        {
            if (c.mHalf && c.mLine == nav.Nodes()[behindAt].mLine)
            {
                behindX1 = std::min(behindX1, c.mX);
                behindX2 = std::max(behindX2, c.mX);
            }
        }
        for (const Entity& other : behindAt >= 0 ? world.mEntities : NoneOf<Entity>())
        {
            if (other.mKind != EntityKind::eSlig || other.mGone || other.mSwitch > 1 || other.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                continue;
            }
            const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
            const s32 ty = other.mLive ? other.mLiveY : other.mY2;
            const s32 tcam = nav.CameraOf(tx, ty - 5);
            if (tx < behindX1 - 25 || tx > behindX2 + 25 || ty <= sy || nav.CameraOf(std::max(behindX1, std::min(behindX2, tx)), sy - 5) != tcam)
            {
                continue;
            }
            bool among = false;
            for (const Entity& mud : world.mEntities)
            {
                among = among || (mud.mKind == EntityKind::eMudokon && !mud.mGone && !mud.mHalf && std::abs(mud.mY2 - ty) <= 30 && nav.CameraOf(mud.CentreX(), mud.mY2 - 5) == tcam &&
                                  !d.mStart.Has({Key::Mud(mud.mId), 1}) && !d.mStart.Has({Key::Mud(mud.mId), 2}));
            }
            std::set<s32> from;
            for (std::size_t n = 0; among && n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (!node.mHalf || node.mRide || node.mHazard || node.mLow || nav.AtScreenEdge(static_cast<s32>(n)) || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) <= 20 ||
                    d.mRegions[n] < 0 || !from.insert(d.mRegions[n]).second)
                {
                    continue;
                }
                std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}};
                pre.insert(pre.end(), orbs.begin(), orbs.end());
                DomainStep shoot;
                shoot.mKind = StepKind::eBurstSlig;
                shoot.mEntity = slig.mId;
                shoot.mEdge = static_cast<s32>(n);
                shoot.mTarget = other.mId + 1;
                add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot Slig#" + std::to_string(other.mId) + " from behind with it",
                    pre, {{Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 900, shoot);
                mShotFromBehind.insert(other.mId);
                mShootsFromBehind.insert(slig.mId);
            }
        }
    }
}

void Domain::Builder::SpawnedSligTakeOvers()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe)
    {
        return;
    }
    // What lets them out: a lever, or (a zone that sets a switch when he is in it, an invisible switch) the first cell he
    // stands in in the zone
    struct Trigger final
    {
        const Entity* mLever = nullptr;
        s32 mSwitch = 0;
        bool mHalf = false;
        s32 mNode = -1;
    };
    std::vector<Trigger> triggers;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch > 1 && world.Switch(lever.mSwitch) == 0)
        {
            triggers.push_back({&lever, lever.mSwitch, lever.mHalf, -1});
        }
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eSwitchZone || f.mA != 0 || f.mSwitch <= 1 || world.Switch(f.mSwitch) != 0)
        {
            continue;
        }
        // (a cell of it with no hazard, else one with a hazard that has a region of its own, which the crossings into it get
        // rid of first: the Rupture Farms return's path 2, the zone of 200 at 3448..3527,233 on the four mines of 3424..3523,
        // whose Slig#5006 "will arrive just after the blast")
        const s32 cell = ZoneTriggerCell(nav, d.mRegions, f);
        if (cell >= 0)
        {
            triggers.push_back({nullptr, f.mSwitch, nav.Nodes()[cell].mHalf, cell});
        }
    }
    for (const Trigger& t : triggers)
    {
        const s32 sw = t.mSwitch;
        for (std::size_t i = 0; i < world.mEntities.size() && i < world.mTlvs.size(); i++)
        {
            const Entity& slig = world.mEntities[i];
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mLive || slig.mSwitch != sw || slig.mHalf != t.mHalf || slig.mInputs[0] != 1 || !pTlv ||
                pTlv->mTlvType != ReliveTypes::eSligSpawner || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            // (it comes down onto the cell he pulls from, the side of the lever that is, and waits a while before it shoots
            // at what it sees)
            // (use: where it comes down, and is back at after; at: where he is for it)
            s32 side = 0;
            s32 use = t.mLever ? SpawnLandsOn(nav, *t.mLever, slig, &side) : -1;
            // (a zone's: the cell of the floor it comes out onto nearest it, a spawner in the void past the screen's edge too:
            // Slig#5008's at 6351..6375 by the first cell of 313, 6384)
            for (std::size_t n = 0; !t.mLever && n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf == slig.mHalf && std::abs(c.mY - slig.mY2) <= 30 && std::abs(c.mX - slig.CentreX()) <= 2 * NavGraph::GridStep(c.mHalf) &&
                    (use < 0 || std::abs(c.mX - slig.CentreX()) < std::abs(nav.Nodes()[use].mX - slig.CentreX())))
                {
                    use = static_cast<s32>(n);
                }
            }
            const s32 at = t.mLever ? use : t.mNode;
            if (t.mLever && (use < 0 || d.mRegions[use] < 0 || static_cast<const relive::Path_Slig*>(pTlv)->mShootOnSightDelay < 60))
            {
                continue;
            }
            // (AO: a zone's: one that comes down on his screen onto a floor that is not his and that it can't get to his from,
            // where he takes it over as it comes. The Rupture Farms return's path 15, the ledge of 214 over the floor of 313: the
            // zone of 6428..6521 lets out Slig#5008 under him; "possess the Slig who arrives on the scene ... go left and shoot
            // the Sligs in this room". Left to be, it walked the floor of 313 that was his way back for good.)
            std::vector<s32> toHim;
            if (!t.mLever && (use < 0 || nav.CameraOf(nav.Nodes()[use].mX, nav.Nodes()[use].mY - 5) != nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) ||
                              std::abs(nav.Nodes()[use].mY - nav.Nodes()[at].mY) <= 40 || nav.FindPath(use, at, SligWays(nav, world, false), toHim)))
            {
                ChaserBurst(slig, sw, use, at);
                continue;
            }
            const auto base = [&]()
            {
                DomainStep step;
                if (t.mLever)
                {
                    step.mKind = StepKind::eUse;
                    step.mEntity = t.mLever->mId;
                    step.mOther = side == 1 ? 1 : 0;
                }
                else
                {
                    step.mKind = StepKind::eZone;
                    step.mEdge = t.mNode;
                    step.mOther = static_cast<u32>(sw);
                }
                return step;
            };
            const std::string what = t.mLever ? "Use Lever#" + std::to_string(t.mLever->mId) + " sw" + std::to_string(sw) + " on" :
                                                "Walk into the zone of switch " + std::to_string(sw) + " at " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY);
            // (not one on the screen of a security claw whose alarm lets out Sligs: the shot sets it off, Sligs come down on
            // the floors there, and the one taken over is no use against them where it has to be back for him. The Rupture
            // Farms return's path 4, the Slig of 2651 by the claw of 2514: three let out onto the floor of 774 that is his
            // way on, and he was shot there sixty times.)
            const std::set<s32> alarmCams = AlarmCams(nav, world);
            // (where it shoots each other Slig it can get to from: the cell it is walked to, and from which it can get back to
            // his floor, the lift it took down ridden back up for him (ClearSligTask): not one it can only drop down to)
            const auto reach = [&](s32 from, const Entity& other, s32* cost = nullptr) -> s32
            {
                const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
                const s32 ty = other.mLive ? other.mLiveY : other.mY2;
                const s32 tcam = nav.CameraOf(tx, ty - 5);
                if (alarmCams.count(tcam) != 0)
                {
                    return -1;
                }
                std::vector<s32> way;
                if (!nav.FindPath(from, [&nav, tx, ty, tcam](s32 x)
                                  { const NavNode& c = nav.Nodes()[x];
                                    return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                           !WallBetween(nav, c.mX, tx, c.mY, c.mHalf); },
                                  SligWays(nav, world, false), way, cost))
                {
                    return -1;
                }
                const s32 end = way.empty() ? from : nav.Edges()[way.back()].mTo;
                std::vector<s32> back;
                if (end != use && !nav.FindPath(end, use, SligWays(nav, world, false), back))
                {
                    return -1;
                }
                return end;
            };
            std::vector<std::pair<const Entity*, s32>> targets;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
                {
                    continue;
                }
                const s32 end = reach(use, other);
                if (end < 0)
                {
                    continue;
                }
                targets.push_back({&other, end});
                DomainStep step = base();
                step.mTarget = other.mId + 1;
                add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                        std::to_string(other.mId) + " with it",
                    {regionFact(at), {Key::Switch(sw), 0}}, {{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(other.mId), 2}}, 600, step);
            }
            // (and on from there to a second, a little cheaper: the guide's way has the one Slig kill all it can get to, "go right
            // and kill both the Sligs in this room. Take the elevator down ... Continue down and head right and kill the Slig
            // across the gap". Walked on after its first alone, it was burst, and the Slig of 2651 across the gap of the claw's
            // screen shot him there.)
            for (const auto& first : targets)
            {
                for (const auto& second : targets)
                {
                    if (first.first == second.first || reach(first.second, *second.first) < 0)
                    {
                        continue;
                    }
                    DomainStep step = base();
                    step.mTarget = first.first->mId + 1;
                    step.mTargetsAfter = {second.first->mId + 1};
                    add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" +
                            std::to_string(first.first->mId) + ", then Slig#" + std::to_string(second.first->mId) + " with it",
                        {regionFact(at), {Key::Switch(sw), 0}},
                        {{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(first.first->mId), 2}, {Key::Mud(second.first->mId), 2}}, 590, step);
                }
            }
            // (and all it can get to, one after the other, the nearest next each time, cheaper still: the Rupture Farms return's
            // path 4, the two by the lift's top and the two by its bottom, which the plan with two of them left to come down on
            // the floor of 774 under the lift, in his way)
            std::vector<const Entity*> chain;
            for (s32 at = use; chain.size() < targets.size();)
            {
                const Entity* next = nullptr;
                s32 nextEnd = -1;
                s32 nextCost = 0;
                for (const auto& t : targets)
                {
                    s32 cost = 0;
                    const s32 end = std::find(chain.begin(), chain.end(), t.first) == chain.end() ? reach(at, *t.first, &cost) : -1;
                    if (end >= 0 && (!next || cost < nextCost))
                    {
                        next = t.first;
                        nextEnd = end;
                        nextCost = cost;
                    }
                }
                if (!next)
                {
                    break;
                }
                chain.push_back(next);
                at = nextEnd;
            }
            if (chain.size() >= 3)
            {
                DomainStep step = base();
                step.mTarget = chain[0]->mId + 1;
                std::string names = std::to_string(chain[0]->mId);
                std::vector<Goap::Fact> gives{{Key::Switch(sw), 1}, {Key::Mud(slig.mId), 2}, {Key::Mud(chain[0]->mId), 2}};
                for (std::size_t k = 1; k < chain.size(); k++)
                {
                    step.mTargetsAfter.push_back(chain[k]->mId + 1);
                    names += ", Slig#" + std::to_string(chain[k]->mId);
                    gives.push_back({Key::Mud(chain[k]->mId), 2});
                }
                add(what + ", take over Slig#" + std::to_string(slig.mId) + " it lets out and shoot Slig#" + names + " with it",
                    {regionFact(at), {Key::Switch(sw), 0}}, gives, 580, step);
            }
        }
    }
}

// AO, saving them: a zone's Slig that starts out after him (Slig::Brain_StartChasing) and comes on his screen to the floor he
// is on, where a lever's trap door that shuts by itself is his way down (TimedTrapDoors' "and at once"): it runs after him onto
// that door, and down through it with him when it opens, where it shoots him by the Sligs he takes over there. The guide's way,
// the Rupture Farms return's path 16: "Run and jump to the ledge and possess the Slig who just ran in. Explode him then pull the
// lever to go down." Measured there: let out at 3287,213 by the zone of 172 at 3551..3645,313, it ran off its ledge to the
// door of 3537 and fell with him to 695, where "a Slig is awake next to Abe at 3537,694" shot him by Slig#9010, six times a
// seed; and alive, its spawner shut the way back east along 213 (GameView::MarkChaseSpawnEntries). Taken over as it comes from
// the zone's cell (ClearSligTask's ambush, the zone's step with mEntity) and burst, and only then the lever and through.
// (the guard is the other half of ChaserBurst's take-over: past the zone, with that to be planned, its floor waits for it.
// With none, it shut the floor for good: the Board Room's path 6, the zone of switch 66 under the spawners of 1196 and 1245 on
// 234, the only way to the end through the door down to 334 and along it, and he went back and forth between paths 6 and 11
// till he was stuck. As before the guard, it is gone through as it is.)
// (a spawner's chasing Slig dead is what its screen's floors wait on, as its burst has: ChaseSpawnSwitch and ChaseZoneSwitch. Rupture Farms'
// path 15, Slig#2002: killed by the grenade from 2587,214, the way back east along the floor of its screen still "lacked" 503002 and the rescues
// of Secret A had no way out; the return's path 16, Slig#3005: "take over as it comes and burst it" gave only the kill, and the plan for the room
// below found no way out.) One pass over every action, so that no way of killing one is left out.
void Domain::Builder::ChaseKillsOpenItsFloors()
{
    GiveChaseKillsTheirFloors(mWorld, mNav.Input().mIsAe, mD.mActions);
}

void Domain::Builder::ChaseZoneGuardsWithNoWay()
{
    if (mNav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mSwitch <= 1 || e.mInputs[0] != 1 || e.mGone)
        {
            continue;
        }
        const Goap::Fact open{Key::Switch(World::ChaseZoneSwitch(e.mId)), 1};
        bool way = mD.mStart.Has(open);
        for (const Goap::Action& a : mD.mActions)
        {
            way = way || std::find(a.mEffects.begin(), a.mEffects.end(), open) != a.mEffects.end();
        }
        if (!way)
        {
            mD.mStart.Set(open.mKey, 1);
        }
    }
}

void Domain::Builder::ChaserBurst(const Entity& slig, s32 sw, s32 use, s32 at)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (nav.Input().mIsAe || !mSaves || use < 0 || at < 0 || world.Switch(sw) != 0)
    {
        return;
    }
    const s32 cam = nav.CameraOf(nav.Nodes()[use].mX, nav.Nodes()[use].mY - 5);
    std::vector<s32> toHim;
    if (nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) != cam || !nav.FindPath(use, at, SligWays(nav, world, false), toHim))
    {
        return;
    }
    const Goap::Fact dead{Key::Mud(slig.mId), 2};
    std::vector<Goap::Action*> doors;
    for (Goap::Action& a : d.mActions)
    {
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()))
        {
            continue;
        }
        const DomainStep& s = d.mSteps[a.mTag];
        if (s.mKind != StepKind::eTimedDoor || s.mEdge < 0)
        {
            continue;
        }
        const NavNode& from = nav.Nodes()[nav.Edges()[s.mEdge].mFrom];
        std::vector<s32> toDoor;
        if (nav.CameraOf(from.mX, from.mY - 5) != cam || !nav.FindPath(use, nav.Edges()[s.mEdge].mFrom, SligWays(nav, world, false), toDoor) ||
            std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end())
        {
            continue;
        }
        doors.push_back(&a);
    }
    // (and the plain way through the same door, the lever pulled before: the chaser is on the door all the same)
    std::vector<Goap::Action*> plain;
    for (Goap::Action& a : d.mActions)
    {
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()) || d.mSteps[a.mTag].mKind != StepKind::eCross ||
            std::find(a.mPre.begin(), a.mPre.end(), dead) != a.mPre.end())
        {
            continue;
        }
        for (const Goap::Action* door : doors)
        {
            if (d.mSteps[door->mTag].mEdge == d.mSteps[a.mTag].mEdge)
            {
                plain.push_back(&a);
                break;
            }
        }
    }
    doors.insert(doors.end(), plain.begin(), plain.end());
    const bool any = !doors.empty();
    // (chanted at from a cell of its screen it can't come back to once it is down on his floor, the nearest to the zone's: there it
    // is never level with him. Measured, path 16: chanted at from the zone's cell at 3637,313, its take-over was under way at
    // frame 101 after it was let out and its shot came at 103; from the ledge of 214, gone to as it ran off it (at 3412 by
    // frame 74), it was his at 140, and it walked the floor under him till then.)
    s32 chant = -1;
    if (any)
    {
        const std::vector<s32> costs = nav.CostsFrom(at, [](const NavEdge& e) { return e.mCost; });
        for (std::size_t n = 0; n < nav.Nodes().size() && n < costs.size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            std::vector<s32> back;
            if (costs[n] < 0 || c.mHazard || c.mHalf != slig.mHalf || nav.CameraOf(c.mX, c.mY - 5) != cam || std::abs(c.mY - nav.Nodes()[at].mY) <= 40 ||
                nav.FindPath(at, static_cast<s32>(n), SligWays(nav, world, false), back) || (chant >= 0 && costs[n] >= costs[static_cast<std::size_t>(chant)]))
            {
                continue;
            }
            chant = static_cast<s32>(n);
        }
    }
    if (chant < 0)
    {
        // (none: as before, the lever and through as it is)
        return;
    }
    for (Goap::Action* a : doors)
    {
        a->mPre.push_back(dead);
    }
    DomainStep step;
    step.mKind = StepKind::eZone;
    step.mEdge = at;
    step.mOther = static_cast<u32>(sw);
    step.mEntity = slig.mId;
    step.mLure = chant + 1;
    add("Walk into the zone of switch " + std::to_string(sw) + " at " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", take over Slig#" +
            std::to_string(slig.mId) + " it lets out and burst it",
        {regionFact(at), {Key::Switch(sw), 0}}, {{Key::Switch(sw), 1}, dead, regionFact(chant)}, 600, step);
}

} // namespace Bot

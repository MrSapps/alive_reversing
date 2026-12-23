#include "../Bot.hpp"
#include "../Actions/ActionTask.hpp"
#include "../Actions/Mudokons/Table.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Actions/Mudokons/BlindEscort.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "../Actions/Use/DrillOff.hpp"
#include "../Actions/Use/DrillShelter.hpp"
#include "../Actions/Slogs/FeedSlogs.hpp"
#include "../Actions/Fleeches/FleechDrop.hpp"
#include "../Actions/Use/GateShepherd.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Sligs/HangDrillSlig.hpp"
#include "../Actions/Sligs/Hide.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../Actions/Scrabs/ScrabPen.hpp"
#include "../Actions/Sligs/SligCall.hpp"
#include "../Actions/Sligs/SligLock.hpp"
#include "../Actions/Slogs/SlogGuard.hpp"
#include "../Actions/Slogs/SlogTrap.hpp"
#include "../Actions/Use/TimedDoor.hpp"
#include "../Actions/Mudokons/WorkTogether.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace Bot {

bool Bot::FollowingEndangers() const
{
    if (!mKnow || !mWorld.mMount.mLive)
    {
        return false;
    }
    // (a moving bomb that waits for a switch, at its level: it walks along that, floor to floor, after him; or a Slig asleep
    // there, which its steps wake as it comes near (Slig::Brain_Sleeping, a noise in its wake-up distance). Scrabania's
    // path 8: "dismount after the last gap so you can sneak onto the next screen", the Slig asleep at 1539,319.)
    for (const Entity& e : mWorld.mEntities)
    {
        const bool bomb = e.mKind == EntityKind::eMovingBomb && e.mInputs[0] > 1 && !e.mHalf && mWorld.mMount.mY >= e.mY1 && mWorld.mMount.mY <= e.mY2 + 60;
        const bool sleeper = e.mKind == EntityKind::eSlig && e.mState == 1 && e.mSwitch <= 1 && !e.mHalf && std::abs(e.mY2 - mWorld.mMount.mY) <= 30;
        if (!e.mGone && (bomb || sleeper))
        {
            return true;
        }
    }
    return false;
}

void Bot::ZapFailed(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mZapFailed.insert(sligId);
    }
}

void Bot::SligNeverTurns(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mSligNeverTurns.insert(sligId);
        mWorld.mSligNeverTurns.insert(sligId);
    }
}

bool Bot::SwitchTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    return SwitchCycles(sw, nullptr) || WorkerTurns(sw);
}

bool Bot::ZoneCyclesHere(s32 sw) const
{
    return SavesMudokons() && mKnow && IsAe() && Domain::ZoneCycled(mKnow->mNav, sw, mAbe.mX, mAbe.mY);
}

std::array<bool, 256> Bot::ZonesOver(const NavInput& in, s32 x, s32 y)
{
    std::array<bool, 256> here{};
    for (const NavFeature& z : in.mFeatures)
    {
        if (z.mKind == FeatureKind::eSwitchZone && z.mA == 2 && z.mSwitch > 1 && z.mSwitch < 256 && x >= z.mX1 && x <= z.mX2 && y >= z.mY1 && y <= z.mY2 + 20)
        {
            here[static_cast<std::size_t>(z.mSwitch)] = true;
        }
    }
    return here;
}

bool Bot::WorkerTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
        {
            continue;
        }
        for (const Entity& mud : mWorld.mEntities)
        {
            if (Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                return true;
            }
        }
    }
    return false;
}

s32 Bot::QuietForWord(s32 y, bool half) const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    s32 x1 = mAbe.mX;
    s32 x2 = mAbe.mX + 1;
    while (x1 > mAbe.mX - 2000 && nav.CameraOf(x1 - 25, mAbe.mY - 5) == cam)
    {
        x1 -= 25;
    }
    while (x2 < mAbe.mX + 2000 && nav.CameraOf(x2 + 25, mAbe.mY - 5) == cam)
    {
        x2 += 25;
    }
    return World::QuietForWord(mWorld.mSligs, mBeats, y, half, x1 - 25, x2 + 25);
}

bool Bot::SligAsleepNow(const World& world, u32 id)
{
    const Entity* e = world.Find(id);
    if (!e || e->mState != 1)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mId == id && !s.mAsleep && !s.mPossessed)
        {
            return false;
        }
    }
    return true;
}

bool Bot::ShadowNear(s32 node, s32 maxEdges, std::vector<s32>* way, s32* cost) const
{
    const NavGraph& nav = mKnow->mNav;
    const NavGraph* graph = &nav;
    const auto shadow = [graph](s32 n)
    {
        return graph->Nodes()[n].mHidden;
    };
    std::vector<s32> path;
    s32 total = 0;
    bool near = node >= 0 && nav.FindPath(node, shadow, EdgeCostFn(), path, &total) && static_cast<s32>(path.size()) <= maxEdges;
    for (s32 edge : path)
    {
        const EdgeKind kind = nav.Edges()[edge].mKind;
        near = near && (kind == EdgeKind::eWalk || kind == EdgeKind::eHoistDown || kind == EdgeKind::eHoistUp || kind == EdgeKind::eFall);
    }
    if (near && way)
    {
        *way = path;
    }
    if (near && cost)
    {
        *cost = total;
    }
    return near;
}

std::unique_ptr<Task> Bot::MakeReflex()
{
    // (AO: none while he runs past a Slig at a run held all the way, Domain's RunPasts: the run is the way from it. Stopped
    // by the reflex off its floor as he came onto its screen, the Rupture Farms return's path 4 at 2313, he was shot at
    // 2374 each time.)
    if (!mIsAe && (mTaskAction.rfind("Run past Slig#", 0) == 0 || mTaskAction.rfind("Arm TimedMine#", 0) == 0))
    {
        return nullptr;
    }
    // (AE: nor while he rolls past a Slig just made, Domain's SligRollPasts: the roll is the way past it. A run off its floor
    // from in front of it, as the reflex has it, is into its shots.)
    if (mIsAe && (mTaskAction.rfind("Drop past Slig#", 0) == 0 || mTaskAction.rfind("Roll past Slig#", 0) == 0))
    {
        return nullptr;
    }
    // (AE, saving them: nor while he drops Fleeches through a trap door, FleechDropTask: the wired Mudokons tag along to the
    // gate unslapped ("Don't slap them yet"), and at the lever he chants and pulls it with the Fleeches coming, which is the
    // way: Zulag 9's second part)
    if (mIsAe && SavesMudokons() && dynamic_cast<const FleechDropTask*>(mTask.get()))
    {
        return nullptr;
    }
    // (AE, saving Mudokons: nor while he draws Sligs to a door to take them over, Domain's DoorDraws: he goes onto their floor
    // to be seen, and back through the door, and that is the way)
    if (mIsAe && SavesMudokons() && mTaskAction.rfind("Draw Slig#", 0) == 0)
    {
        return nullptr;
    }
    // (nor while he goes from shadow to shadow timed by the Sligs' beats, BeatWayTask: the timing is the way past them, and
    // stood in the open waiting for one to walk off, he is where the task wants him)
    if (!mIsAe && mTask && mTask->Name().rfind(BeatWayTask::Prefix(), 0) == 0)
    {
        return nullptr;
    }
    if (mAuto && !mAbe.mOnGround && !mAbe.mTransition)
    {
        return MakeSlogFlee();
    }
    if (!mAuto || !mAbe.mOnGround || mAbe.mTransition)
    {
        return nullptr;
    }
    // (AE, saving them: in a secret gone into past a Scrab, its Mudokons that follow him told to wait where they stand, before the
    // leg that has drills on their way, where they hear it: not after leading them down it, SecretMudsStep)
    if (mIsAe && SavesMudokons() && mSecretPortal >= 0 && mSecretPortal != kSecretByWell && !mSecretLed && mAbe.Settled())
    {
        if (std::unique_ptr<Task> wait = SecretMudsStep(true))
        {
            return wait;
        }
    }
    // (and called from where he is, once the lever that stopped the drills is pulled: the fetch, SecretMudsStep)
    if (mIsAe && SavesMudokons() && mSecretPortal >= 0 && mSecretPortal != kSecretByWell && mSecretLed && !mSecretFetched && mAbe.Settled())
    {
        if (std::unique_ptr<Task> fetch = SecretMudsStep(false, true))
        {
            return fetch;
        }
    }
    // (AO, saving them: with the Shrykull's power, a Slig awake on his floor on his screen that faces him: zapped there and then,
    // the chant takes every one on the screen. The Rupture Farms return's path 16: the three Sligs switch 171 lets out come
    // running along the floor of 313 as he goes west from #8005's portal, "Three Sligs come running in from nowhere so quickly
    // chant to kill them all"; gone on, he was shot at 5648 every time.)
    // (and while a chant as the Shrykull planned from a cell further on is on its way there: the same three, facing him at
    // 5732 as he went on to chant from 5648 for the Zap of the screen of 4524, shot him six times; Task::IsUsingUpAPower)
    if (!mIsAe && SavesMudokons() && mWorld.mShrykull && AbeNode() >= 0 && mKnow && !(mTask && mTask->IsUsingUpAPower(AbeNode())))
    {
        const NavGraph& nav = mKnow->mNav;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || slig.mAsleep || slig.mHalf != mAbe.mHalfScale || std::abs(slig.mY - mAbe.mY) > 40 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(mAbe.mX, mAbe.mY - 5) ||
                slig.mFacingLeft != (mAbe.mX < slig.mX))
            {
                continue;
            }
            Log("a Slig at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " faces him on his floor, and he has the Shrykull's power: zapped from here");
            return std::make_unique<ActionTask>(MakeChant(AbeNode(), Power::eShrykull));
        }
    }
    // (AE, saving Mudokons: Mudokons under a drill at work on his screen that it will come down on before they can be got out
    // the usual way: told to step out from under it first, DrillOffTask. Necrum's path 2, Secret 11: the three UXBs by them
    // are off by then, some 280 frames in, and the drill is on them some 500 frames in.)
    // (not while a Scrab is penned, ScrabPenTask, nor in a secret gone into past a Scrab, mSecretPortal: the pen sees to
    // the drills itself, by a lift ride off the screen and back (ResetDrills), and the rescue there by its own calls and
    // rides (RescueTask::DrillRide). Called out under them, at the Mudanchee vault's path 2, Secret 15, one died.)
    // (nor while he drops a drill on a Slig from its own floor, HangDrillSligTask: hung there, he is timed to its back.
    // Secret 24: called away to the Mudokon on the lift the zone had sent down, he fell back down and began again.)
    if (mIsAe && SavesMudokons() && mAbe.Settled() && AbeNode() >= 0 && !dynamic_cast<const ScrabPenTask*>(mTask.get()) && !dynamic_cast<const HangDrillSligTask*>(mTask.get()) &&
        (mSecretPortal < 0 || mSecretPortal == kSecretByWell))
    {
        const u32 drill = DrillOffTask::Wanted(*this, 300);
        if (drill != 0 && mDrillOffs.insert(drill).second)
        {
            return std::make_unique<DrillOffTask>(drill);
        }
    }
    // AE, saving them all: Fleeches after him, and a corner under a drill they have to come down through to get at him:
    // crouched there until it has had them (DrillShelterTask, the Mudomo vault's path 15). Stood where he was, under a
    // low ceiling at 1262,620, he was eaten there over and over.
    // (not in a secret gone into past a Scrab, mSecretPortal: its Mudokons are led to the portal under the drills, and
    // crouched in the corner there as they came, the Mudanchee hub's Secret 13, one of them died)
    if (mIsAe && SavesMudokons() && mDrillShelters < 6 && mAbe.Settled() && !dynamic_cast<const DrillShelterTask*>(mTask.get()) && !dynamic_cast<const TimedDoorTask*>(mTask.get()) &&
        (mSecretPortal < 0 || mSecretPortal == kSecretByWell))
    {
        const s32 shelter = DrillShelterTask::Find(*this);
        if (shelter >= 0)
        {
            mDrillShelters++;
            Log("Fleeches after him and a corner under a drill at " + std::to_string(mKnow->mNav.Nodes()[shelter].mX) + "," + std::to_string(mKnow->mNav.Nodes()[shelter].mY) + ": crouched there till they are drilled");
            return std::make_unique<DrillShelterTask>(shelter);
        }
    }
    // (AE, saving them all, the Brewery: Mudokons slapping each other in anger on his screen (Mudokon brain 4, sub-states 17
    // and 18, RageSlap): "Stop it!", or they slap one another dead (TakeASlap: 0.077 a slap). They hear it only on his
    // screen (Mudokon::LastGameSpeak). Zulag 6: lever #1008 of switch 30 works the well and showers #1001 (its angry
    // switch), and the five there fight: "Say "Stop it!" once you're up top so that they'll stop slapping each other".
    // Gone on to the lift for #9000, one of them died at f=766702, every try from the oldest checkpoint: STUCK.)
    // (and after a death's rewind to before the last one: mAbe.mFrame < mStopItAt)
    // (not where the arm of a word would show beyond the cover to a Slig in the background: Barracks' path 10, "stop it" said at
    // 912,340 beside the cover's edge, the Slig of 860 and the one of 1055 shot him dead in 120 frames, f=528740 of the s3 r176 state.
    // It is said from where the whole of him, arm out, is in cover, or he goes on to where it is.)
    const bool speechShows = mKnow && GoToTask::ZShooterAbout(mKnow->mNav, mWorld, mAbe.mX, mAbe.mY) && GoToTask::SpeechShows(mKnow->mNav, mAbe.mX, mAbe.mY, mAbe.mFacingLeft);
    if (mIsAe && SavesMudokons() && !speechShows && mAbe.Settled() && mAbe.mMove == Move::eIdle && (mAbe.mFrame >= mStopItAt + 40 || mAbe.mFrame < mStopItAt))
    {
        // (they hear him only at their own scale (Mudokon::LastGameSpeak: Abe's words need the same sprite scale): Zulag 6's
        // floor of 960 under them, where he pulls lever #1008 and walks to the well, is half scale. Said from there, every
        // "Stop it!" and "Sorry" went unheard and they slapped on: two dead by the time he was on the lift.)
        // (and "Sorry" 40 frames after it, stood where he is, which all of them on his screen hear: stopped by "Stop it!" alone
        // they slapped again 600 frames on, measured from brewery/5/1 with switch 30 set; with "Sorry" 40 frames after it they
        // went back to work and stayed there 2,800 frames. Left to a reflex of its own, the "Sorry" was said off their
        // screen, at 812,880, once he had walked on, and two died.)
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && (e.mState == 417 || e.mState == 418) && e.mHalf == mAbe.mHalfScale && e.mLiveX / 375 == mAbe.mX / 375 && (e.mLiveY - 5) / 260 == (mAbe.mY - 5) / 260)
            {
                mStopItAt = mAbe.mFrame;
                Log("Mudokons slapping each other on his screen (" + std::to_string(e.mId) + " at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + "): stop it");
                for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
                {
                    mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
                }
                return std::make_unique<StopItTask>();
            }
        }
        // (or angry at each other between slaps, StopItTask::Angry: the slap states are only part of the time, and he may
        // be on their screen for one check only, as he comes out of Zulag 6's well. Again at most every 1,500 frames, so
        // that ones a sorry did not calm don't hold him there.)
        if (AngerBetweenSlapsIsAFight(mProfile.mEnding) && (mAbe.mFrame >= mStopItAngryAt + 1500 || mAbe.mFrame < mStopItAngryAt))
        {
            if (const Entity* e = StopItTask::Angry(*this))
            {
                mStopItAt = mAbe.mFrame;
                mStopItAngryAt = mAbe.mFrame;
                Log("Mudokons angry at each other on his screen (" + std::to_string(e->mId) + " at " + std::to_string(e->mLiveX) + "," + std::to_string(e->mLiveY) + " state " + std::to_string(e->mState) + "): stop it");
                for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
                {
                    mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
                }
                return std::make_unique<StopItTask>();
            }
        }
        // (or one its switch has made angry, or is about to, before the rest are: waited for and stopped all the same, before
        // he walks off their screen. Not again for it, unless a death's rewind took him back to before.)
        for (auto it = mShowerCalmed.begin(); it != mShowerCalmed.end();)
        {
            it = mAbe.mFrame < it->second ? mShowerCalmed.erase(it) : std::next(it);
        }
        if (const Entity* e = StopItTask::Showered(*this, mShowerCalmed))
        {
            const u32 id = e->mId;
            Log("Mudokon#" + std::to_string(id) + " on his screen with its angry switch " + std::to_string(e->mInputs[5]) + " on (state " + std::to_string(e->mState) + "): waited for, then stop it");
            for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
            {
                mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
            }
            mStopItAt = mAbe.mFrame;
            mStopItAngryAt = mAbe.mFrame;
            return std::make_unique<StopItTask>(id);
        }
    }
    // (AE, saving them, the Brewery's Zulag 13: Mudokons under him left behind a pair of slam doors of their floor, he up top
    // on its far side: he waits there and lets them through, GateShepherdTask. Not again and again for a pair that won't
    // come: three goes each, until a Mudokon is saved.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mPath == 20 && mAbe.Settled() && mAbe.mMove == Move::eIdle && !dynamic_cast<const GateShepherdTask*>(mTask.get()))
    {
        if (mShepherdRescued != mWorld.mRescued)
        {
            mShepherdRescued = mWorld.mRescued;
            mShepherdRuns.clear();
        }
        const std::vector<GateShepherdTask::Gate>& gates = GateShepherdTask::Zulag13();
        for (std::size_t i = 0; i < gates.size(); i++)
        {
            const GateShepherdTask::Gate& g = gates[i];
            const bool top = std::abs(mAbe.mY - g.mTopY) <= 10 && mAbe.mX >= g.mZoneX1 && mAbe.mX <= g.mZoneX2;
            const bool low = g.mHold2X != 0 && std::abs(mAbe.mY - g.mLowY) <= 10 && mAbe.mX >= g.mHold2X - 25 && mAbe.mX <= g.mZoneX2;
            const std::vector<s32> muds = GateShepherdTask::MudsOf(g, mWorld);
            if ((top || low) && !muds.empty() && mShepherdRuns[static_cast<s32>(i)] < 3 &&
                GateShepherdTask::Decide(g, muds, mWorld.Switch(g.mSw1), mWorld.Switch(g.mSw2)) != GateShepherdTask::Act::eDone)
            {
                mShepherdRuns[static_cast<s32>(i)]++;
                Log(std::to_string(muds.size()) + " Mudokons under him left behind the slam doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X) + ": he lets them through (" +
                    std::to_string(mShepherdRuns[static_cast<s32>(i)]) + " of 3)");
                return std::make_unique<GateShepherdTask>(static_cast<s32>(i));
            }
        }
    }
    // On the Slogs' own floor, with one bone or none lying there: another, so that they go from one to the next
    // and not for him between ("Walk down, throw down another bone for good measure"). Not the bones the plan
    // has throws for later.
    // (not while the blind ones are led over it: BlindEscortTask feeds them itself, and is lost if put aside. z7b10:
    // put aside on the floor of 980, the two blind Mudokons were split)
    if (mIsAe && mAbe.Settled() && mAbe.mMove == Move::eIdle && mRefeeds < 8 && AbeNode() >= 0 && !dynamic_cast<const FeedSlogsTask*>(mTask.get()) &&
        !dynamic_cast<const BlindEscortTask*>(mTask.get()))
    {
        s32 later = 0;
        for (std::size_t i = 1; i < mKeptPlan.size(); i++)
        {
            // (and the one a Slog's drop through a ring's trap doors is tossed over the far one with: SlogRingTask)
            later += mKeptPlan[i].rfind("Throw a bone away", 0) == 0 ? 2 : mKeptPlan[i].rfind("Throw a bone", 0) == 0 || mKeptPlan[i].rfind("Drop Slog ", 0) == 0 ? 1 : 0;
            // (past a sack on the way there are as many again)
            if (mKeptPlan[i].rfind("Get bones", 0) == 0)
            {
                break;
            }
        }
        const NavNode& at = mKnow->mNav.Nodes()[AbeNode()];
        for (const Entity& e : mWorld.mEntities)
        {
            // (AE, saving them: or on a ledge over it, about to drop down onto it: the second bone before he goes, as in
            // the guide's Terminal 4 ("throw a bone down and drop to the ground. Throw another bone so that you'll have
            // time to pull the lever and get back up"). With the one bone the four Slogs were back on him at the lever of
            // 15004, at 62, before he was.)
            const bool dropping = SavesMudokons() && !mKeptPlan.empty() && mKeptPlan[0].rfind("Cross fall ", 0) == 0 && at.mY < e.mInputs[4] - 10 && at.mY >= e.mInputs[4] - 150;
            // (and from just past the end of their stretch: the lever of 15004 at 37, past the door of 100, pulled with the
            // last bone kept, and the Slogs back on him at 45..70 as he walked back to the ledge, five times in the full run)
            const s32 beyond = SavesMudokons() ? 100 : 0;
            if (e.mKind != EntityKind::eSlog || e.mGone || e.mInputs[3] <= e.mInputs[2] || e.mHalf != at.mHalf || at.mX < e.mInputs[2] - beyond || at.mX > e.mInputs[3] + beyond ||
                (std::abs(at.mY - e.mInputs[4]) > 10 && !dropping) ||
                mWorld.mRocks <= later)
            {
                continue;
            }
            s32 lying = 0;
            for (const RockAt& bone : mWorld.mBones)
            {
                lying += bone.mX >= e.mInputs[2] && bone.mX <= e.mInputs[3] && bone.mY <= e.mInputs[4] + 10 && bone.mY >= e.mInputs[4] - 140 ? 1 : 0;
            }
            bool slogs = false;
            for (const SlogAt& slog : mWorld.mSlogs)
            {
                slogs = slogs || (slog.mX >= e.mInputs[2] - 5 && slog.mX <= e.mInputs[3] + 5 && std::abs(slog.mY - e.mInputs[4]) <= 30);
            }
            u32 aim = 0;
            s32 frames = 0;
            // (not stood in the open for it under Sligs in the background that shoot)
            bool shot = false;
            for (const SligAt& slig : mWorld.mSligs)
            {
                shot = shot || (slig.mZShoot && !slig.mPossessed && !at.mZCover && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(at.mX, at.mY - 5));
            }
            // (only for the profiles that keep Mudokons alive: `any` throws it as before, its run must not change)
            const bool spareWaits = SavesMudokons() && SpareBoneWaits(lying, std::abs(at.mY - e.mInputs[4]) <= 10, PlanNode() >= 0 && mKnow->mNav.Nodes()[PlanNode()].mLine == at.mLine, PlanNode() == AbeNode());
            if (slogs && !shot && lying <= 1 && !spareWaits && Domain::BoneThrow(mKnow->mNav, AbeNode(), e.mInputs[2], e.mInputs[3], e.mInputs[4], aim, frames, nullptr, nullptr, false, &mWorld))
            {
                mRefeeds++;
                Log("on the Slogs' floor with " + std::to_string(lying) + " bone lying and " + std::to_string(mWorld.mRocks) + " in hand (" + std::to_string(later) + " for later): another");
                return std::make_unique<FeedSlogsTask>(e.mId, AbeNode(), aim);
            }
            break;
        }
    }
    // Slogs on the floor below the ledge he is on, or on his own, coming for him (loose: the stretch they were
    // fed on is behind them): another bone for them where they are. ("Throw another bone", at the Sloggie that
    // chases him back to the previous screen: the guide's Terminal 4.)
    // (nor while the blind ones are led over a Slogs' floor: BlindEscortTask feeds them itself, and is lost if put aside)
    if (mIsAe && mAbe.Settled() && mAbe.mMove == Move::eIdle && mLooseFeeds < 6 && AbeNode() >= 0 && mWorld.mRocks > 0 && !dynamic_cast<const FeedSlogsTask*>(mTask.get()) &&
        !dynamic_cast<const BlindEscortTask*>(mTask.get()))
    {
        s32 x1 = 0;
        s32 x2 = 0;
        s32 fy = 0;
        s32 count = 0;
        s32 nearest = 100000;
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            const s32 under = slog.mY - mAbe.mY;
            // (AE, saving them, the Brewery: not one shut off from him by a slam door. Zulag 7's fourth Slog screen: with
            // ring #8003 pulled, the Slog behind its door at 1387 had his last bone thrown at it, and there were none
            // for the Slogs at the bottom.)
            if (!Domain::SlogCanGetTo(mKnow->mNav, mWorld, slog, mAbe.mX, mAbe.mHalfScale))
            {
                continue;
            }
            if (!slog.mAsleep && !slog.mWaking && under >= -10 && under <= 40 && std::abs(slog.mX - mAbe.mX) <= 350 && !mWorld.SlogFed(slog))
            {
                x1 = count == 0 ? slog.mX : std::min(x1, slog.mX);
                x2 = count == 0 ? slog.mX : std::max(x2, slog.mX);
                fy = slog.mY;
                count++;
                nearest = std::min(nearest, std::abs(slog.mX - mAbe.mX));
            }
        }
        bool lying = false;
        for (const RockAt& bone : mWorld.mBones)
        {
            lying = lying || (bone.mX >= x1 - 60 && bone.mX <= x2 + 60 && bone.mY <= fy + 10 && bone.mY >= fy - 140);
        }
        u32 aim = 0;
        s32 frames = 0;
        const NavNode& at = mKnow->mNav.Nodes()[AbeNode()];
        if (count > 0 && nearest <= 220 && !lying && Domain::BoneThrow(mKnow->mNav, AbeNode(), x1 - 150, x2 + 150, fy, aim, frames) && at.mY < fy + 10)
        {
            mLooseFeeds++;
            Log("Slogs loose and coming at " + std::to_string(x1) + ".." + std::to_string(x2) + " with " + std::to_string(mWorld.mRocks) + " bones in hand: another for them");
            return std::make_unique<FeedSlogsTask>(x1 - 150, x2 + 150, fy, AbeNode(), aim);
        }
    }
    if (!mAbe.Settled())
    {
        // In mid step only what can't wait: a Slig that has just woken beside him
        const bool stepping = mAbe.mMove == Move::eWalk || mAbe.mMove == Move::eSneak || mAbe.mMove == Move::eRun;
        return stepping ? MakeFlee() : nullptr;
    }
    // Slogs after him, and walls on this floor to fry them with
    if (SlogTrapTask::AnyAwake(mWorld) && mSlogTraps < 6)
    {
        SlogTrapTask::Setup setup;
        if (SlogTrapTask::Find(mKnow->mNav, mWorld, mAbe.mY, mAbe.mHalfScale, setup) && mWorld.Switch(setup.mSwitch) == 0)
        {
            mSlogTraps++;
            Log("Slogs about and electric walls on switch " + std::to_string(setup.mSwitch) + " at " + std::to_string(setup.mX1) + ".." + std::to_string(setup.mX2) + ": luring them into those");
            return std::make_unique<SlogTrapTask>(setup);
        }
    }
    // Slogs gathering behind a gate on his floor, and a Slig that can be brought to it: that shoots them
    if (mSlogGuards < 3)
    {
        SlogGuardTask::Setup setup;
        if (SlogGuardTask::Find(*this, setup))
        {
            mSlogGuards++;
            Log("Slogs behind a gate on this floor, and a Slig at " + std::to_string(setup.mSligX) + "," + std::to_string(setup.mSligY) + " that a teleporter at " + std::to_string(setup.mPlateX) + " brings here: taking it over to shoot them");
            return std::make_unique<SlogGuardTask>(setup);
        }
    }
    // A flying Slig that is coming, or is where he has to go: into an invisible zone, if one is near on this
    // floor, and there until it has gone by and is behind him. (It only sees what is on its screen, in front of
    // it and not in such a zone: FlyingSlig::CanChase.)
    if (mFlierDash)
    {
        bool here = false;
        for (const FlierAt& flier : mWorld.mFliers)
        {
            here = here || mKnow->mNav.CameraOf(flier.mX, flier.mY) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        }
        mFlierDash = here;
    }
    // (AE: not for Mudokons worked from under their floor, which keeps out of their sight itself, by what each one sees
    // from where it is: the Mines' path 7, where the two of camera 12 never leave and the way to the next thing is
    // under their track all along, so this held him in the shadow at 1812,640 for good)
    const WorkTogetherTask* together = dynamic_cast<const WorkTogetherTask*>(mTask.get());
    // (AE, saving them, Zulag 2: not from the flying Sligs a spawner let out, which chase him left to where he takes one over:
    // "pull the lever and run left from the flying Sligs, jumping over the mines". A hide in the shadows by the mines held him
    // at 2712 and 2737, their grenades set the mines off under them, and both were lost, or he was. On at a run instead.)
    const bool zulag2Run = Zulag2Chase();
    if (zulag2Run)
    {
        RunFor(20);
    }
    if (!zulag2Run && !mWorld.mFliers.empty() && !mFlierDash && AbeNode() != mFlierTimedNode && !(mIsAe && together && together->MindsFliers()) && FlierThreat() && mFlierHides < 40)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 node = AbeNode();
        // (AE, saving them: not where hides have ended three times with it never gone by: the plan is gone on with, and
        // what that comes to is dealt with as deaths are. The Barracks' path 14: in the zone at 1662,1500 with Lever#4002
        // to pull, a hide begun every 4000 frames for 3.2 million frames, never STUCK, nec/smg30.)
        const bool hideSpent = mIsAe && node >= 0 && HideIsSpent(SavesMudokons(), mHideFails[{mAbe.mLevel * 1000 + mAbe.mPath, node}]);
        if (node >= 0 && nav.Nodes()[node].mHidden && !hideSpent)
        {
            return std::make_unique<HideTask>();
        }
        const NavGraph* graph = &nav;
        const auto shadow = [graph](s32 n)
        {
            return graph->Nodes()[n].mHidden;
        };
        std::vector<s32> way;
        if (!hideSpent && ShadowNear(node, 40, &way, nullptr))
        {
            mFlierHides++;
            Log("a flying Slig is about at " + std::to_string(mWorld.mFliers[0].mX) + "," + std::to_string(mWorld.mFliers[0].mY) + " (" + mFlierWhy + "): into the invisible zone " + std::to_string(way.size()) + " cells off until it has gone by");
            return std::make_unique<GoToTask>("into an invisible zone", shadow);
        }
    }
    if (std::unique_ptr<Task> flee = MakeFlee())
    {
        // (AO: a stock-up turned back by a Slig awake on the way counts as one that killed him: after kStockDeaths it is
        // given up. The Rupture Farms return's hub: the way to lever 140's boom machine went past the Slig of 1364, the
        // reflex took him off its floor, and the stock-up sent him back, every 132 frames with no death to end it.)
        if (!mIsAe && mStockGoal)
        {
            mStockDeaths[mAbe.mLevel * 1000 + mAbe.mPath]++;
        }
        // (AO: and any step of a plan the reflex has turned him back from kFleeTurns times in this path is given up, so
        // that the plan changes. The hub's "Cross walk 1264,316->615,319" was taken again after each run off the floor of
        // the Slig of 1364, with no death to end it.)
        NoteFleeTurn();
        return flee;
    }
    // Sligs awake on his screen, all of them on another level than his (they can't see him there), and no
    // security orb: one is taken over from where he stands, shoots the rest and bursts. Left alone they shoot
    // out of the screen at him as soon as he is in front of them at full size.
    // (not a Slig he has called for a lock: that one is the task's to take over and keep)
    const bool perPath = mIsAe && SavesMudokons();
    s32& perchKills = perPath ? mPerchKillsIn[mAbe.mLevel * 1000 + mAbe.mPath] : mPerchKills;
    if (perchKills < 6 && !dynamic_cast<const SligLockTask*>(mTask.get()) && !dynamic_cast<const SligCallTask*>(mTask.get()))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        // (not with the power to go unseen in hand or on its way: the chant would spend that and take no Slig. Nor
        // unseen: that time is for what the plan has him do unseen.)
        // (AE only: in AO's Rupture Farms the chant took no Slig and he stood in it for 800 frames)
        bool can = mIsAe && mAbe.mMove == Move::eIdle && !mWorld.mInvisCharge && !mWorld.mInvisComing && !mWorld.mInvisible;
        // (AE, saving Mudokons: nor where the plan takes a Slig over to walk it onto a mine, Domain's take-over onto a mine:
        // burst from here, the mine stays, and what is behind it with it. The Mines' path 2, Secret 4, the Slig of 3637,1680.)
        can = can && !(SavesMudokons() && mPlanText.find("and walk it onto Mine#") != std::string::npos);
        // (AE, saving them, in FeeCo: nor at one lured into a drill, on its way to it: FeeCo's lobby, Secret 26, Slig#23005
        // came after him onto the screen of the drill of 1762 and stood under him at 1812; the chant turned it back off the
        // screen, not taken over, and the lure began again, for ever)
        can = can && !(SavesMudokons() && mWorld.mFeeco && mPlanText.find("into the drill") != std::string::npos);
        for (const Entity& e : mWorld.mEntities)
        {
            can = can && !(e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        s32 below = 0;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            if (slig.mHalf != mAbe.mHalfScale)
            {
                continue;
            }
            // (a chant wakes one that sleeps, and one on his own level sees him)
            can = can && !slig.mAsleep && std::abs(slig.mY - mAbe.mY) > (mAbe.mHalfScale ? 35 : 45);
            // (nor one on a beat that goes on off the screen, that panics: at the chant it runs, off the screen
            // and back, and is never on it long enough to be taken. The Barracks' path 7: three chants under the
            // Slig of 1012 to 1262, 200 frames each, and it ran its beat at 6 a frame for as long after. One
            // that has come after him off its beat is taken: the Mines' path 10, at 2683,599.)
            if (slig.mPanics && slig.mBeatMax > slig.mBeatMin && slig.mX >= slig.mBeatMin && slig.mX <= slig.mBeatMax)
            {
                const s32 cell = NavGraph::GridStep(slig.mHalf);
                can = can && nav.CameraOf(slig.mBeatMin + 2 * cell, slig.mY - 5) == cam && nav.CameraOf(slig.mBeatMax - 2 * cell, slig.mY - 5) == cam;
            }
            below++;
        }
        // (not with a Glukkon about: the chant takes that, and the Sligs are its to order. The Executive Office of
        // Bonewerkz: four hundred frames of chant for a Slig, in Director Phleg all the while.)
        if (can && below > 0 && mWorld.mGlukkons.empty())
        {
            perchKills++;
            Log(std::to_string(below) + " Slig(s) awake on this screen and none on Abe's level: taking one over from here");
            return ClearSligTask::Ambush();
        }
    }
    // Wired Mudokons follow on their own and laugh, which wakes Sligs: a slap sorts them out, where the gas that
    // did it isn't on the screen (it would wire them again) and no sleeping Slig is there to hear it
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eLaughingGas && e.mCamera == mAbe.mCamera && mWorld.Switch(e.mSwitch))
        {
            return nullptr;
        }
    }
    for (const SligAt& slig : mWorld.Threats())
    {
        if (slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            return nullptr;
        }
    }
    // (nor with a flying Slig about within two screens: the slaps are a second each stood still under it. The
    // Barracks' path 14: bombed at 1487,1500 sorting out the two the slam door at 1589 let through.)
    for (const FlierAt& f : mWorld.mFliers)
    {
        if (f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 750 && std::abs(f.mY - mAbe.mY) < 300)
        {
            return nullptr;
        }
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mMood == MudMood::eWired && e.mHalf == mAbe.mHalfScale && std::abs(e.mLiveY - mAbe.mY) < 20 && mReflexTries[e.mId] < 3)
        {
            // (the slap lands on the first of those stood together in the cell ahead (Abe::Motion_62_Punch), the same one every time:
            // RecruitTask steps on and lets them settle apart first, wherever it is: Zulag 13's five, Mines 1's two followers)
            // (AE, saving them: nor one he has no way to. The Barracks' path 14: #3006 on its ledge at 512,1380 behind the
            // trap door of 212, he at 487,1380: "no route" nine times in a frame, and the flying Slig's burst at orb #5001 was
            // never done; the four of portal #5002 were lost. nec/f_m3)
            if (SavesMudokons() && !WiredInReach(mKnow->mNav, AbeNode(), e.mLiveX, e.mLiveY, e.mHalf, EdgeCostFn()))
            {
                continue;
            }
            mReflexTries[e.mId]++;
            Log("a wired Mudokon is tagging along: Mudokon#" + std::to_string(e.mId));
            return std::make_unique<RecruitTask>(e.mId, true);
        }
    }
    return nullptr;
}

bool Bot::WiredInReach(const NavGraph& nav, s32 from, s32 mudX, s32 mudY, bool half, const NavGraph::EdgeCost& cost)
{
    if (from < 0)
    {
        return false;
    }
    // (its own cell: RecruitTask's goal cell is the Mudokon's, and the cell beside it with no edge to it is no way there)
    const s32 at = nav.NodeAt(mudX, mudY, half, 10);
    std::vector<s32> way;
    return at >= 0 && (at == from || nav.FindPath(from, at, cost, way));
}

} // namespace Bot

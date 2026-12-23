#include <array>
#include "../../GameView.hpp"
#include "../../BombCycle.hpp"
#include "../../TrapCycle.hpp"
#include "../../../GameObjects/TrapDoor.hpp"
#include "../../Domain.hpp"
#include "../../../GameObjects/IBirdPortal.hpp"
#include "../../../BaseMap.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../Collisions.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../Engine.hpp"
#include "../../../GameType.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/EnumSerialization.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/BrewMachine.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include "../../../../AliveLibAO/Abe.hpp"
#include "../../../../AliveLibAO/Bat.hpp"
#include "../../../../AliveLibAO/ZBall.hpp"
#include "../../../../AliveLibAO/FallingItem.hpp"
#include "../../../../AliveLibAO/MovingBomb.hpp"
#include "../../../../AliveLibAO/Rock.hpp"
#include "../../../../AliveLibAE/FallingItem.hpp"
#include "../../../../AliveLibAO/Slig.hpp"
#include "../../../../AliveLibAO/Slog.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/Greeter.hpp"
#include "../../../../AliveLibAE/UXB.hpp"
#include "../../../../AliveLibAO/UXB.hpp"
#include "../../../../AliveLibAE/Drill.hpp"
#include "../../../GameObjects/GasCountDown.hpp"
#include "../../../../AliveLibAE/MovingBomb.hpp"
#include "../../../../AliveLibAE/MotionDetector.hpp"
#include "../../../../AliveLibAE/Slig.hpp"
#include "../../../../AliveLibAE/Glukkon.hpp"
#include "../../../../AliveLibAE/EvilFart.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../../AliveLibAE/Slog.hpp"
#include "../../../GameObjects/BaseThrowable.hpp"
#include "../../../GameObjects/ThrowableArray.hpp"
#include "../../../../AliveLibAE/Fleech.hpp"
#include "../../../../AliveLibAE/Paramite.hpp"
#include "../../../../AliveLibAE/SlapLock.hpp"
#include "../../../../AliveLibAE/SecurityDoor.hpp"
#include "../../../../AliveLibAE/GameSpeak.hpp"
#include "../../../../AliveLibAO/GameSpeak.hpp"
#include "../../../../AliveLibAE/DDCheat.hpp"
#include "../../../../AliveLibAO/Mudokon.hpp"
#include "../../../../AliveLibAO/DDCheat.hpp"
#include "../../../../AliveLibAO/MotionDetector.hpp"
#include "../../../../AliveLibAO/Scrab.hpp"
#include "../../../../AliveLibAO/Paramite.hpp"
#include "../../../../AliveLibAO/SlingMudokon.hpp"
#include "../../../../AliveLibAO/ChimeLock.hpp"
#include "../../../../AliveLibAO/Elum.hpp"
#include "../../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../../AliveLibAO/MeatSaw.hpp"
#include "../../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../../AliveLibAO/SecurityClaw.hpp"
#include "../../../SwitchStates.hpp"
#include "../../../GameObjects/PlatformBase.hpp"
#include "../GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

void SligBeat::Choose(const std::vector<Bound>& bounds, s32 boundId, s32 sligX, s32 sligY, bool nearest, s32& beatMin, s32& beatMax, s32* turnMax)
{
    const Bound* pLeft = nullptr;
    const Bound* pRight = nullptr;
    const auto onFloor = [sligY, nearest](const Bound& t)
    {
        return !nearest || std::abs(t.mY2 - sligY) <= 40;
    };
    for (const Bound& b : bounds)
    {
        if (b.mId != boundId || !onFloor(b))
        {
            continue;
        }
        if (!b.mRight && (!nearest || (b.mX1 <= sligX && (!pLeft || b.mX1 > pLeft->mX1))))
        {
            pLeft = &b;
        }
        if (b.mRight && (!nearest || (b.mX2 >= sligX && (!pRight || b.mX2 < pRight->mX2))))
        {
            pRight = &b;
        }
    }
    if (pLeft && pRight && pLeft->mX1 < pRight->mX2)
    {
        beatMin = pLeft->mX1;
        beatMax = pRight->mX2;
        if (turnMax)
        {
            *turnMax = pRight->mX1;
        }
    }
    else if (!nearest)
    {
        // (AE: the last pair found was none, or not around the Slig: the pair of its floor around it, as AO has it. The Barracks'
        // path 1, Slig#13005 walking 87..187 on the floor of 1240, was given no beat.)
        Choose(bounds, boundId, sligX, sligY, true, beatMin, beatMax, turnMax);
    }
}

// The ends of the beat the path's bounds with this id give a Slig (both 0 when there are none)
// (the pair around the Slig on its floor: a bound id can be used again on another screen, AO's Rupture Farms path 16 has
// 9 at 3426..3695 and at 6377..6621, and the last one found was taken for the Slig at 3600 over the trap door at 3539)
void SligBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 sligY, s32& beatMin, s32& beatMax, s32* turnMax, bool forceNearest)
{
    std::vector<Bot::SligBeat::Bound> bounds;
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            const relive::Path_TLV* pOther = upTlv.get();
            if (pOther->mTlvType == ReliveTypes::eSligBoundLeft || pOther->mTlvType == ReliveTypes::eSligBoundRight)
            {
                bounds.push_back({pOther->mTlvType == ReliveTypes::eSligBoundRight, static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId, pOther->mTopLeftX, pOther->mTopLeftY, pOther->mBottomRightX, pOther->mBottomRightY});
            }
        }
    }
    // (AO only: AE's runs are measured with the last one found, and the Brewery's path 10 got stuck with this)
    SligBeat::Choose(bounds, boundId, sligX, sligY, GetGameType() != GameType::eAe || forceNearest, beatMin, beatMax, turnMax);
}

// AO: the ends of the beat of a spawner's Slig that walks: it is made at the top of the spawner's TLV (tlvY) and drops onto the
// floor under it, so the bounds of its number are the nearest pair around it below that, within a screen's height (both left as
// they are when there are none)
void SpawnerBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 tlvY, s32& beatMin, s32& beatMax)
{
    const relive::Path_TLV* pLeft = nullptr;
    const relive::Path_TLV* pRight = nullptr;
    const auto under = [tlvY](const relive::Path_TLV* t)
    {
        return t->mBottomRightY > tlvY && t->mBottomRightY - tlvY <= 240;
    };
    for (auto& cam : path.GetCameras())
    {
        if (!cam)
        {
            continue;
        }
        for (auto& upTlv : cam->mTlvs.mTlvs)
        {
            const relive::Path_TLV* pOther = upTlv.get();
            if (pOther->mTlvType == ReliveTypes::eSligBoundLeft && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && under(pOther) && pOther->mTopLeftX <= sligX &&
                (!pLeft || pOther->mTopLeftX > pLeft->mTopLeftX))
            {
                pLeft = pOther;
            }
            if (pOther->mTlvType == ReliveTypes::eSligBoundRight && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && under(pOther) && pOther->mBottomRightX >= sligX &&
                (!pRight || pOther->mBottomRightX < pRight->mBottomRightX))
            {
                pRight = pOther;
            }
        }
    }
    if (pLeft && pRight && pLeft->mTopLeftX < pRight->mBottomRightX)
    {
        beatMin = pLeft->mTopLeftX;
        beatMax = pRight->mBottomRightX;
    }
}

// The Sligs that walk over the trap doors of a pull ring on their own floor (Domain::TrapDoorSligs drops them): the
// stretches of their screen's floor out in the open, with no shadow to wait in on one side or the other, are not
// gone onto until they are all down (FeatureKind::eDanger, mA 1, the switch World::HazardSwitch of the ring, which
// World::Switch has on once they all are). A stretch between two shadows is sneaked over as they walk away. The
// Sligs are marked with the ring's id + 1 (mInputs[4]). (Zulag 5: "Sneak on the next screen behind
// the Sligs to the middle. Pull the ring when they're over the trapdoors". Coming back from the left, out in the
// open from the slam door at 1537 on, he was shot.)
void MarkRingSligs(NavInput& in, World& world)
{
    const s32 camW = std::max(1, in.mCamW);
    for (const Entity& ring : world.mEntities)
    {
        if (ring.mKind != EntityKind::ePullRing || ring.mGone || ring.mSwitch <= 1)
        {
            continue;
        }
        // (its floor: the one its trap doors are in, under it)
        s32 floorY = 0;
        for (const NavFeature& door : in.mFeatures)
        {
            if (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == ring.mHalf && door.mY1 > ring.mY2 && door.mY1 - ring.mY2 <= 160 && std::abs((door.mX1 + door.mX2) / 2 - ring.CentreX()) <= 250)
            {
                floorY = door.mY1;
            }
        }
        if (floorY == 0)
        {
            continue;
        }
        std::vector<Entity*> sligs;
        s32 x0 = 0;
        s32 x1 = 0;
        for (Entity& slig : world.mEntities)
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mHalf != ring.mHalf || std::abs(slig.mY2 - floorY) > 40 || slig.mBeatMax <= slig.mBeatMin ||
                ring.CentreX() < slig.mBeatMin || ring.CentreX() > slig.mBeatMax)
            {
                continue;
            }
            bool over = false;
            for (const NavFeature& door : in.mFeatures)
            {
                over = over || (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && std::abs(door.mY1 - floorY) <= 10 && door.mX2 >= slig.mBeatMin && door.mX1 <= slig.mBeatMax);
            }
            if (!over)
            {
                continue;
            }
            x0 = sligs.empty() ? slig.mBeatMin / camW * camW : std::min(x0, slig.mBeatMin / camW * camW);
            x1 = sligs.empty() ? (slig.mBeatMax / camW + 1) * camW - 1 : std::max(x1, (slig.mBeatMax / camW + 1) * camW - 1);
            sligs.push_back(&slig);
        }
        if (sligs.empty())
        {
            continue;
        }
        // (the cells of that floor a shadow hides him in, stood still: NavGraph's mHiddenStill)
        const s32 step = ring.mHalf ? 13 : 25;
        const s32 width = ring.mHalf ? 7 : 13;
        const auto covered = [&in, &ring, floorY, width](s32 x)
        {
            for (const NavFeature& f : in.mFeatures)
            {
                if (f.mKind == FeatureKind::eInvisibleZone && f.mHalf == ring.mHalf && x - width >= f.mX1 && x + width <= f.mX2 && floorY >= f.mY1 + NavGraph::ZoneTall(in, false) && floorY <= f.mY2 + 4)
                {
                    return true;
                }
            }
            return false;
        };
        // (only where he waits at the ring unseen, in a shadow: that is what the drop is done from as they walk by.
        // FeeCo's path 5, the ring at 1637 out in the open by the Slig of 1700: the drop was never got, and the way
        // on that was got past it before was shut)
        const s32 cell = ring.mHalf ? 12 : 25;
        const s32 ringX = (ring.CentreX() - cell / 2) / cell * cell + cell / 2;
        if (!covered(ringX) && !covered(ringX + cell) && !covered(ringX - cell))
        {
            continue;
        }
        // (and beside its trap doors, not over one: pulled from its own floor between them, as Domain's
        // TrapDoorSligs has it. FeeCo's path 2: the ring at 1587 over the door at 1577..1628)
        bool overDoor = false;
        for (const NavFeature& door : in.mFeatures)
        {
            overDoor = overDoor || (door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && std::abs(door.mY1 - floorY) <= 10 && ringX >= door.mX1 - 12 && ringX <= door.mX2 + 12);
        }
        if (overDoor)
        {
            continue;
        }
        for (s32 x = x0 + step / 2; x <= x1;)
        {
            if (covered(x))
            {
                x += step;
                continue;
            }
            const s32 from = x;
            while (x <= x1 && !covered(x))
            {
                x += step;
            }
            // (between two shadows: sneaked over)
            if (from - step >= x0 && x <= x1)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = from - step / 2;
            f.mX2 = x - step / 2;
            f.mY1 = floorY - 60;
            f.mY2 = floorY + 10;
            f.mHalf = ring.mHalf;
            f.mA = 1;
            f.mId = sligs[0]->mId;
            f.mSwitch = World::HazardSwitch(ring.mId);
            in.mFeatures.push_back(f);
        }
        // (and down onto any of that floor from over it, shadow or not: they see him land. Zulag 5: off the end of the
        // floor over it at a run into the shadow at 1637, he was shot)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = x0;
            f.mX2 = x1;
            f.mY1 = floorY - 60;
            f.mY2 = floorY + 10;
            f.mHalf = ring.mHalf;
            f.mA = 3;
            f.mId = sligs[0]->mId;
            f.mSwitch = World::HazardSwitch(ring.mId);
            in.mFeatures.push_back(f);
        }
        for (Entity* slig : sligs)
        {
            slig->mInputs[4] = static_cast<s32>(ring.mId) + 1;
        }
    }
}

// (the Rupture Farms return's path 16: the spawner of 3276,213 that the zone of 172 at 3551..3645,313 sets off. Back from
// the west along 213 to the lever of 3387 with the switch on, its Slig was made behind him at 3287 and shot him at 3475,
// 76 times; come up onto 214 from 313, as on the way in, it ran off its ledge past him.)
void GameView::MarkChaseSpawnEntries(NavInput& in, const World& world)
{
    if (in.mIsAe || in.mCamW <= 0)
    {
        return;
    }
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mInputs[0] != 1 || spawner.mGone)
        {
            continue;
        }
        const s32 camX = spawner.CentreX() / in.mCamW * in.mCamW;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = camX;
        f.mX2 = camX + in.mCamW - 1;
        f.mY1 = spawner.mY2 - 30;
        f.mY2 = spawner.mY2 + 30;
        f.mHalf = spawner.mHalf;
        // (from the side of the screen it is on: it is made behind him. Come in from the other side, it is in front of him, and
        // was zapped there as the Shrykull: the Rupture Farms return's path 16, the three of 5310..5360,313 from 6384,315.)
        f.mA = 4;
        f.mDir = spawner.CentreX() - camX < in.mCamW / 2 ? 0 : 1;
        f.mId = spawner.mId;
        f.mSwitch = World::ChaseSpawnSwitch(spawner.mId);
        in.mFeatures.push_back(f);
        // (and a zone of its screen that sets its switch, on a floor under it: past the zone on the spawner's side, it comes down
        // onto him there. That floor is not gone onto from the zone until it is dead (World::ChaseZoneSwitch; Domain's
        // ChaserBurst takes it over as it comes, from where it can't get back to). The Rupture Farms return's path 16: the zone of
        // 172 at 3551..3645,313; walked past to the west, its Slig was let out onto him, he went on west with it alive, and the
        // way back east along 213 was shut for good.)
        const std::size_t zones = in.mFeatures.size();
        for (std::size_t k = 0; k < zones; k++)
        {
            const NavFeature z = in.mFeatures[k];
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != spawner.mSwitch || z.mA != 0 || !(z.mAnyScale || z.mHalf == spawner.mHalf) || z.mX1 < camX ||
                z.mX2 >= camX + in.mCamW || z.mY2 - 40 <= spawner.mY2 + 40)
            {
                continue;
            }
            NavFeature g;
            g.mKind = FeatureKind::eDanger;
            const bool left = spawner.CentreX() < z.mX1;
            g.mX1 = left ? camX : z.mX2 + 1;
            g.mX2 = left ? z.mX1 - 1 : camX + in.mCamW - 1;
            g.mY1 = z.mY2 - 40;
            g.mY2 = z.mY2 + 35;
            g.mHalf = spawner.mHalf;
            g.mA = 4;
            // (gone onto from the zone's side)
            g.mDir = left ? 1 : 0;
            g.mId = spawner.mId;
            g.mSwitch = World::ChaseZoneSwitch(spawner.mId);
            in.mFeatures.push_back(g);
        }
    }
}

void MarkSpawnTraps(NavInput& in, const World& world)
{
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const Entity& spawner = world.mEntities[i];
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mInputs[0] != 1 || !pTlv || pTlv->mTlvType != ReliveTypes::eSligSpawner)
        {
            continue;
        }
        bool zone = false;
        for (const NavFeature& z : in.mFeatures)
        {
            // (a zone he sets off at the size the Slig is: one for the foreground that lets Sligs loose on the
            // background is no trap of their floor. He is not on it when they come, and until then it is a floor
            // like another. The brewery's fourth Zulag: the Greeters' platform at 1183..1391,349 is the beat of
            // the Sligs that the zone at the door of 1350,460 sets on him as he runs by in front, and nothing got
            // rid of them: the platform was shut for good.)
            zone = zone || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == spawner.mSwitch && z.mA == 0 && (z.mAnyScale || z.mHalf == spawner.mHalf));
        }
        // (AO: the bounds around it on its floor, SligBeat's nearest pair. The Rupture Farms return's path 18, the spawner
        // of 3749 given the bounds of the same id from two screens off, 2305.., and the floor there shut for good.)
        const s32 boundId = static_cast<const relive::Path_Slig*>(pTlv)->mSligBoundId;
        const relive::Path_TLV* pLeft = nullptr;
        const relive::Path_TLV* pRight = nullptr;
        const bool aoNearest = GetGameType() != GameType::eAe;
        const s32 sx = (pTlv->mTopLeftX + pTlv->mBottomRightX) / 2;
        for (auto& cam : static_cast<BinaryPath*>(const_cast<void*>(world.mPath))->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& upTlv : cam->mTlvs.mTlvs)
            {
                const relive::Path_TLV* pOther = upTlv.get();
                const bool near = !aoNearest || std::abs(pOther->mBottomRightY - pTlv->mBottomRightY) <= 40;
                if (pOther->mTlvType == ReliveTypes::eSligBoundLeft && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && near &&
                    (!aoNearest || (pOther->mTopLeftX <= sx && (!pLeft || pOther->mTopLeftX > pLeft->mTopLeftX))))
                {
                    pLeft = pOther;
                }
                if (pOther->mTlvType == ReliveTypes::eSligBoundRight && static_cast<const relive::Path_SligBound*>(pOther)->mSligBoundId == boundId && near &&
                    (!aoNearest || (pOther->mBottomRightX >= sx && (!pRight || pOther->mBottomRightX < pRight->mBottomRightX))))
                {
                    pRight = pOther;
                }
            }
        }
        if (!zone || !pLeft || !pRight)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = pLeft->mTopLeftX;
        f.mX2 = pRight->mBottomRightX;
        f.mY1 = pLeft->mBottomRightY - 60;
        f.mY2 = pLeft->mBottomRightY + 6;
        f.mHalf = spawner.mHalf;
        f.mA = 1;
        f.mId = spawner.mId;
        f.mSwitch = World::HazardSwitch(spawner.mId);
        in.mFeatures.push_back(f);
    }
}

// AO: the way out of a tunnel (a wall over the floor with a gap under it to roll through) into the beat of a Slig awake
// on that floor: he comes out crouched in front of it with no timing it from in there, so not until it is dead (its
// hazard switch, World::Switch). Zulag 2's path 10, the tunnel of 2426..2501 and the Slig of 2577 beyond it: rolled
// through, he was shot at 2513 twenty times. The guide has the Slog get it first.
void MarkAoTunnelSligs(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        const s32 floorY = slig.mY2;
        const s32 scale = slig.mHalf ? 2 : 1;
        for (const NavLine& l : in.mLines)
        {
            if ((l.mType != 1 && l.mType != 2) || l.mX1 != l.mX2)
            {
                continue;
            }
            const s32 x = l.mX1;
            const s32 top = std::min(l.mY1, l.mY2);
            const s32 bottom = std::max(l.mY1, l.mY2);
            if (bottom < floorY - 45 / scale || bottom > floorY - 12 / scale || top > floorY - 50 / scale || x < slig.mBeatMin - 60 || x > slig.mBeatMax + 60 ||
                x / 1024 != slig.CentreX() / 1024)
            {
                continue;
            }
            const bool right = (slig.mBeatMin + slig.mBeatMax) / 2 > x;
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = right ? x : x - 50 / scale;
            f.mX2 = right ? x + 50 / scale : x;
            f.mY1 = floorY - 60 / scale;
            f.mY2 = floorY + 6;
            f.mHalf = slig.mHalf;
            f.mA = 1;
            f.mId = slig.mId;
            f.mSwitch = World::HazardSwitch(slig.mId);
            in.mFeatures.push_back(f);
        }
    }
}

// AO: two Sligs awake on one floor of one screen, walking their beats: that stretch of floor is not gone onto until both are dead
// (FeatureKind::eDanger, mA 1, each one's World::HazardSwitch), as walked through they shoot him whichever way they face. They
// are taken over one after the other from above (Domain's pair, SligBursts): "Go to the screen on the left and possess a
// Slig. When he gets shot, possess the other and kill him", Zulag 3's Door #3, path 7, the Sligs of 1339..1589 at 1274.
void MarkAoSligPairs(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    const auto live = [](const Entity& s)
    { return s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch <= 1 && s.mState != 1 && s.mBeatMax > s.mBeatMin; };
    for (const Entity& slig : world.mEntities)
    {
        if (!live(slig))
        {
            continue;
        }
        const Entity* pair = nullptr;
        s32 others = 0;
        for (const Entity& other : world.mEntities)
        {
            if (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                other.CentreX() / in.mCamW == slig.CentreX() / in.mCamW && other.mY2 / in.mCamH == slig.mY2 / in.mCamH)
            {
                others++;
                pair = &other;
            }
        }
        if (others != 1 || !live(*pair) || std::abs(pair->mY2 - slig.mY2) > 10)
        {
            continue;
        }
        const s32 scale = slig.mHalf ? 2 : 1;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = std::min(slig.mBeatMin, pair->mBeatMin) - 40 / scale;
        f.mX2 = std::max(slig.mBeatMax, pair->mBeatMax) + 40 / scale;
        f.mY1 = slig.mY2 - 60 / scale;
        f.mY2 = slig.mY2 + 6;
        f.mHalf = slig.mHalf;
        f.mA = 1;
        f.mId = slig.mId;
        f.mSwitch = World::HazardSwitch(slig.mId);
        in.mFeatures.push_back(f);
    }
}

// AE, saving them, in FeeCo: a Slig with another of its screen on a floor under its own, over a trap door a pull ring opens:
// its beat is not gone onto until it is down (its World::HazardSwitch, on once it is seen below its floor or dead; Domain's
// TrapDoorSligs gives that for the drop), but for the ring's cell. The lobby's Secret 26, the Slig of 1587..1712,360 over
// the doors of PullRing#22021 and the Slig of 1562..1712,460: reached along that floor from the hop to 1737, he was shot
// there over and over; the guide drops down, goes by the shadows under it and hoists up to the ring.
void MarkFeecoDropSligs(NavInput& in, const World& world)
{
    const s32 camW = std::max(1, in.mCamW);
    const s32 camH = std::max(1, in.mCamH);
    for (const Entity& slig : world.mEntities)
    {
        if (!in.mIsAe || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        bool mate = false;
        for (const Entity& other : world.mEntities)
        {
            mate = mate || (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && other.mY2 - slig.mY2 > 40 &&
                            other.mY2 - slig.mY2 < 160 && other.CentreX() / camW == slig.CentreX() / camW && (other.mY2 - 5) / camH == (slig.mY2 - 5) / camH);
        }
        bool ringDoor = false;
        for (const NavFeature& door : in.mFeatures)
        {
            for (const Entity& ring : world.mEntities)
            {
                ringDoor = ringDoor || (ring.mKind == EntityKind::ePullRing && !ring.mGone && door.mKind == FeatureKind::eTrapDoor && door.mSwitch == ring.mSwitch && door.mHalf == slig.mHalf &&
                                        std::abs(door.mY1 - slig.mY2) <= 10 && door.mX2 >= slig.mBeatMin && door.mX1 <= slig.mBeatMax);
            }
        }
        if (!mate || !ringDoor)
        {
            continue;
        }
        const s32 cell = slig.mHalf ? 12 : 25;
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = slig.mBeatMin + cell / 2 + 1;
        // (to the last cell it walks to only: the beat's bounds are the right edge of its bound TLV, 1749 in the lobby, and
        // it turns at 1712. The next cell on, 1737,360, is the top of the hoist from the shadow of 1737,460 and has the fast
        // drill of 1762 by it, whose zone the way in there is gated by (NavGraph: of several, the one whose middle is
        // nearest), so the climb at 1737 was open and the walk on along this floor to 1562 inside it: shot each time, v111
        // to v113 from sa_f2sh, twelve deaths; logged "1737,360c64 1712,360c-1 ...")
        f.mX2 = slig.mBeatMax - cell;
        f.mY1 = slig.mY2 - 60;
        f.mY2 = slig.mY2 + 10;
        f.mHalf = slig.mHalf;
        f.mA = 1;
        f.mId = slig.mId;
        f.mSwitch = World::HazardSwitch(slig.mId);
        in.mFeatures.push_back(f);
    }
}

} // namespace Bot

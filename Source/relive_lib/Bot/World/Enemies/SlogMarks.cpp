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

// The beat of a Slig that a spawner lets loose when he walks into the zone of its switch, where that Slig starts
// out after him: it shoots as it comes, seen or not (Slig::Brain_18_StartChasing), so its floor is not gone onto.
// (One a lever lets loose is the lever's business: Abe pulls that when he means to.) The Barracks' war room: the
// floor at 1800 to 1950, 981, under the spawner at 1912 that the zone of switch 233 sets off.
// In a level whose sacks give bones: the stretch of floor each Slog that is awake has, from wall to wall, is one
// nothing is crossed onto until a bone lies on it (FeatureKind::eDanger). What the game does (Slog.cpp): a Slog
// looks for a bone that has landed on the screen shown, at its own height, before it looks at him
// (Brain_ChasingAbe_State_2_Thinking), walks to it and eats for its eating time; all of a stretch go for the
// same bone, and it is gone when the first is done. FeeCo's path 9, the walkthrough's "path to Bonewerkz":
// "Stand at the hand panel and throw down a bone to the Sloggies."
void MarkSlogPens(NavInput* in, World& world, bool bones)
{
    if (!bones)
    {
        return;
    }
    const NavInput& lines = *in;
    world.mSlogFloors.clear();
    std::vector<const NavLine*> floors;
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlog)
        {
            continue;
        }
        // The floor under it (a Slog is the size the level says and walks the floor Abe does). Line types: 0 a
        // floor, 1 and 2 walls; 4, 5 and 6 those of the background.
        const s32 x = e.CentreX();
        const NavLine* floor = nullptr;
        for (const NavLine& line : lines.mLines)
        {
            if ((line.mType == 0 || line.mType == 4) && std::min(line.mX1, line.mX2) <= x && std::max(line.mX1, line.mX2) >= x && std::abs((line.mY1 + line.mY2) / 2 - e.mY2) <= 20 &&
                (!floor || line.mType == (e.mHalf ? 4 : 0)))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        s32 x1 = std::min(floor->mX1, floor->mX2);
        s32 x2 = std::max(floor->mX1, floor->mX2);
        for (const NavLine& line : lines.mLines)
        {
            const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (!wall || std::min(line.mY1, line.mY2) > y - 10 || std::max(line.mY1, line.mY2) < y - 10)
            {
                continue;
            }
            const s32 wx = (line.mX1 + line.mX2) / 2;
            if (wx < x)
            {
                x1 = std::max(x1, wx + 1);
            }
            else
            {
                x2 = std::min(x2, wx - 1);
            }
        }
        // (Brewery, save_all: by one that is open too, the Slog's side of it being its stretch. Zulag 7's third
        // screen: the door at 1288 splits the floor, the Slog starts right of it and the lift down is left of it; with
        // the floor taken as one stretch the bone was thrown left of the door, the ring that shuts it was never
        // pulled, and the Slog came after him at the lift. As two, Domain's PenGates has the door shut before he
        // goes on from the far side.)
        // (and by a slam door that is shut: what is behind one is shut in until it opens. Bonewerkz' Executive Office:
        // three Slogs behind the slam door at 451,200, let out by the sensor a screen on; the floor past the door
        // was taken for theirs, and there was no way down onto it.)
        for (const NavFeature& door : lines.mFeatures)
        {
            if (door.mKind != FeatureKind::eBarrier || !door.mSolid || door.mHalf != half || door.mSwitch <= 1 || std::abs(door.mY2 - y) > 30 ||
                ((world.Switch(door.mSwitch) != 0) == door.mStartClosed && !world.mOpenGatesPen))
            {
                continue;
            }
            const s32 dx = (door.mX1 + door.mX2) / 2;
            if (dx < x)
            {
                x1 = std::max(x1, door.mX2 + 1);
            }
            else
            {
                x2 = std::min(x2, door.mX1 - 1);
            }
        }
        // A Slog goes for a bone on the screen shown, and Abe is seen from where it stands: the Slogs of one screen
        // are one pen, which is the stretch of floor on that screen, and a bone thrown from that screen is the
        // one for it. (FeeCo's path 4: the floor is four screens long, the Slogs of the next screen see him as
        // he comes onto it, and have had no bone.)
        if (lines.mCamW > 0)
        {
            const s32 left = (x / lines.mCamW) * lines.mCamW;
            x1 = std::max(x1, left);
            x2 = std::min(x2, left + lines.mCamW - 1);
        }
        e.mHalf = half;
        e.mInputs[2] = x1;
        e.mInputs[3] = x2;
        e.mInputs[4] = y;
        if (!e.mGone && std::find(floors.begin(), floors.end(), floor) == floors.end())
        {
            floors.push_back(floor);
        }
        if (in && !e.mGone)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = x1;
            f.mX2 = x2;
            f.mY1 = y - 60;
            f.mY2 = y + 6;
            f.mHalf = half;
            f.mA = 1;
            f.mId = e.mId;
            f.mSwitch = e.mSwitch;
            in->mFeatures.push_back(f);
        }
    }
    // The rest of each such floor, a screen at a time: no Slog starts there, and it is free to walk until one of
    // them is after him. Then they come along it to wherever he is (Slog.cpp's chasing brain follows him off its
    // screen), and it is crossed like their own stretch: with them at a bone. (Terminal 4: the floor between the
    // cage and the next Slogs, on his way back out through the tunnel.)
    for (const NavLine* floor : floors)
    {
        if (lines.mCamW <= 0)
        {
            break;
        }
        const bool half = floor->mType == 4;
        const s32 y = (floor->mY1 + floor->mY2) / 2;
        const s32 fx1 = std::min(floor->mX1, floor->mX2);
        const s32 fx2 = std::max(floor->mX1, floor->mX2);
        for (s32 column = fx1 / lines.mCamW; column <= fx2 / lines.mCamW; column++)
        {
            const s32 left = column * lines.mCamW;
            bool pen = false;
            for (const Entity& e : world.mEntities)
            {
                pen = pen || (e.mKind == EntityKind::eSlog && !e.mGone && e.mHalf == half && e.mInputs[4] == y && e.mInputs[3] > e.mInputs[2] && e.mInputs[2] / lines.mCamW == column);
            }
            if (pen)
            {
                continue;
            }
            World::SlogFloor stretch;
            stretch.mSwitch = World::SlogFloorSwitch(y, column);
            stretch.mX1 = std::max(fx1, left);
            stretch.mX2 = std::min(fx2, left + lines.mCamW - 1);
            stretch.mFloorY = y;
            stretch.mHalf = half;
            for (const NavFeature& door : lines.mFeatures)
            {
                if (world.mOpenGatesPen && door.mKind == FeatureKind::eBarrier && door.mSolid && !door.mBeam && door.mHalf == half && door.mSwitch > 1 && std::abs(door.mY2 - y) <= 30)
                {
                    stretch.mGates.push_back({(door.mX1 + door.mX2) / 2, door.mSwitch, door.mStartClosed ? 1 : 0});
                }
            }
            world.mSlogFloors.push_back(stretch);
            if (in)
            {
                NavFeature f;
                f.mKind = FeatureKind::eDanger;
                f.mX1 = stretch.mX1;
                f.mX2 = stretch.mX2;
                f.mY1 = y - 60;
                f.mY2 = y + 6;
                f.mHalf = half;
                // (2: shut to what comes onto it along the floor only. Down onto it from a ledge is as it was: they
                // are under that ledge or they are not, and that is seen from up there.)
                f.mA = 2;
                f.mId = 0;
                f.mSwitch = stretch.mSwitch;
                in->mFeatures.push_back(f);
            }
        }
    }
}

// The floors of Slogs to be lured onto a mine (Domain::SlogMines): nothing is crossed onto that stretch until the Slog
// is dead
void MarkSlogMines(NavInput& in, const World& world)
{
    for (const Domain::SlogMine& lure : Domain::SlogMines(world, in.mIsAe))
    {
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = lure.mX1;
        f.mX2 = lure.mX2;
        f.mY1 = lure.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = lure.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = lure.mHalf;
        f.mA = 1;
        f.mId = lure.mSlog;
        f.mSwitch = World::HazardSwitch(lure.mSlog);
        in.mFeatures.push_back(f);
    }
}

// AO: the invisible switch that sets a Slog kennel going, on his floor: not crossed until the kennel has let out all it has
// (World::KennelSwitch), as they come out after him there three at a time. A Slig taken over gets them (ClearSligTask
// holds facing the kennel). Zulag 2's path 10, the kennel of 4673 by the lever of 4625 and its switch of 4499..4599: "Go
// to the right and slaughter all the Slogs as they charge out of their kennel. Pull the lever".
void MarkAoKennels(NavInput& in, const World& world)
{
    if (in.mIsAe)
    {
        return;
    }
    const std::size_t count = in.mFeatures.size();
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        // (Only a kennel that lets out more than one: a spawner of a single Slog is a Slog like any other, run from and
        // jumped clear of. The Stock Yards' way back, path 4's Slog of 1241 on switch 88: "A Slog will chase you so run
        // into the next room and jump to the ledge".)
        const s32 sw = world.mSlogSpawners[i][3] > 1 ? world.mSlogSpawners[i][2] : 0;
        for (std::size_t k = 0; k < count && sw > 1; k++)
        {
            const NavFeature z = in.mFeatures[k];
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != sw || z.mA != 0 || std::abs(z.mY2 - world.mSlogSpawners[i][1]) > 40)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = z.mX1;
            f.mX2 = z.mX2;
            f.mY1 = z.mY1 - 40;
            f.mY2 = z.mY2 + 10;
            f.mHalf = z.mHalf;
            f.mAnyScale = z.mAnyScale;
            f.mA = 1;
            f.mSwitch = World::KennelSwitch(i);
            in.mFeatures.push_back(f);
        }
    }
}

// AO: the floor of the invisible switch that wakes a Slog the map has asleep (its anger switch), Domain::ZoneSlogs: nothing is
// crossed onto it until that Slog is dead (its World::HazardSwitch). The Rupture Farms return's path 8: the zone of 406..507 by
// the door of 390 sets the Slog of 291 on him; walked or rolled through, he was had at 483.
void MarkZoneSlogs(NavInput& in, const World& world)
{
    for (std::size_t i = 0; !in.mIsAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        const Entity& slog = world.mAoSlogsAsleep[i];
        const relive::Path_TLV* pTlv = i < world.mAoSlogAsleepTlvs.size() ? static_cast<const relive::Path_TLV*>(world.mAoSlogAsleepTlvs[i]) : nullptr;
        const bool gone = pTlv && pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        if (gone || slog.mInputs[5] <= 1 || world.Switch(slog.mInputs[5], true) != 0)
        {
            continue;
        }
        std::vector<NavFeature> zones;
        for (const NavFeature& z : in.mFeatures)
        {
            if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == slog.mInputs[5] && z.mA == 0 && (z.mAnyScale || z.mHalf == slog.mHalf) && z.mY1 <= slog.mY2 + 20 &&
                z.mY2 >= slog.mY2 - 20)
            {
                zones.push_back(z);
            }
        }
        for (const NavFeature& z : zones)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = z.mX1;
            f.mX2 = z.mX2;
            f.mY1 = std::min(z.mY1, slog.mY2 - 40);
            f.mY2 = std::max(z.mY2, slog.mY2 + 10);
            f.mHalf = slog.mHalf;
            f.mA = 1;
            f.mId = slog.mId;
            f.mSwitch = World::HazardSwitch(slog.mId);
            in.mFeatures.push_back(f);
        }
    }
}

// The cells under a drill that a switch sets going, where the map has put Slogs to sleep: nothing is crossed onto
// them until those Slogs are dead, which is what the drill is there for. (Bonewerkz' Executive Office: "Stand
// beside the lever and pull it twice, once to drill the Slogs and once to turn the drills back off.")
void MarkDrilledSlogs(NavInput& in, const World& world)
{
    for (const Entity& drill : world.mEntities)
    {
        if (drill.mKind != EntityKind::eDrill || drill.mInputs[0] != 1 || drill.mSwitch <= 1 || world.SlogsAsleepUnder(drill) == 0)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = drill.mX1 - 14;
        f.mX2 = drill.mX2 + 14;
        f.mY1 = drill.mY2 - 40;
        f.mY2 = drill.mY2 + 10;
        f.mHalf = drill.mHalf;
        f.mA = 1;
        f.mId = drill.mId;
        f.mSwitch = World::HazardSwitch(drill.mId);
        in.mFeatures.push_back(f);
    }
}

// (SlogSpawner's constructor: the Slog is made at the TLV's top left, faced left or right as the TLV says, at its scale)
std::array<s32, 3> GameView::KennelSpawn(const relive::Path_SlogSpawner& tlv)
{
    return {tlv.mTopLeftX, tlv.mStartDirection == relive::Path_SlogSpawner::StartDirection::eLeft ? 1 : 0, tlv.mScale != relive::reliveScale::eFull ? 1 : 0};
}

} // namespace Bot

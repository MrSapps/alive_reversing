#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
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
#include <array>
#include "../../GameView.hpp"
#include "../../BombCycle.hpp"
#include "../../TrapCycle.hpp"
#include "../../../GameObjects/TrapDoor.hpp"
#include "../../../GameObjects/IBirdPortal.hpp"
#include "../../../BaseMap.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../Collisions.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../Engine.hpp"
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
#include "../../Planner/DomainHelpers.hpp"
#include "../GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

// AO: the ends of each Paramite's floor (from wall to wall, or the line's end) where it can be cornered: Paramite.cpp,
// Brain_0_Patrol, one on its own backs off from him while he is within six cells of it, turns at the end of its floor
// (two cells from it) and strikes once he is within three. Where it stands, or two cells in from an end, and three cells
// and a half on from there, is a stretch nothing is gone into while it is to be feared there (FeatureKind::eDanger,
// World::ParamiteCornerSwitch): meat thrown away from that end draws it off. Paramonian Temple's path 2, the hoist down
// at 1514,1280 with the Paramite at 1537: "Toss the meat back to your right to distract the Paramite and continue left and
// lower yourself down". In mInputs[3] and [4] the inner ends of the two stretches (0: none), [5] the floor's height,
// [6] and [7] its ends. Only those that patrol from the start: one up a web comes down where Abe is.
void MarkParamiteCorners(NavInput* in, World& world)
{
    const NavInput& lines = *in;
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eParamite || e.mInputs[0] != 0)
        {
            continue;
        }
        const s32 x = e.mX1;
        const NavLine* floor = nullptr;
        for (const NavLine& line : lines.mLines)
        {
            if ((line.mType == 0 || line.mType == 4) && std::min(line.mX1, line.mX2) <= x && std::max(line.mX1, line.mX2) >= x && std::abs((line.mY1 + line.mY2) / 2 - e.mY2) <= 25 &&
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
        // (a line that ends in a screen's void, past what is shown, goes on as the floor at its height on the next screen:
        // it backs off along it over the gap, as he walks. The Paramonian Temple's path 4, camera 9: the one of 4327 ran on
        // ahead of him onto camera 8's floor, to 3387.)
        const auto shown = [](s32 at)
        {
            const s32 local = at - (at >= 0 ? at / 1024 : (at - 1023) / 1024) * 1024;
            return local >= 240 && local <= 615;
        };
        for (s32 guard = 0; guard < 4; guard++)
        {
            bool on = false;
            for (const NavLine& line : lines.mLines)
            {
                const s32 lx1 = std::min(line.mX1, line.mX2);
                const s32 lx2 = std::max(line.mX1, line.mX2);
                if (line.mType != floor->mType || std::abs((line.mY1 + line.mY2) / 2 - y) > 10)
                {
                    continue;
                }
                // (and a gap it hops, three cells or less: the Paramonian Temple's path 4, the one of 2577 on 2451..2884 was
                // over the gap at 2405..2451 on 2155..2405 later, and struck him there as he came onto that screen)
                const s32 hop = 3 * NavGraph::GridStep(floor->mType == 4);
                if (lx2 < x1 && lx2 >= x1 - (shown(x1) ? hop : 700))
                {
                    x1 = lx1;
                    on = true;
                }
                if (lx1 > x2 && lx1 <= x2 + (shown(x2) ? hop : 700))
                {
                    x2 = lx2;
                    on = true;
                }
            }
            if (!on)
            {
                break;
            }
        }
        for (const NavLine& line : lines.mLines)
        {
            const bool wall = half ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
            if (!wall || std::min(line.mY1, line.mY2) > y - 10 || std::max(line.mY1, line.mY2) < y - 10)
            {
                continue;
            }
            const s32 wx = (line.mX1 + line.mX2) / 2;
            if (wx < x && wx >= x1)
            {
                x1 = wx;
            }
            else if (wx > x && wx <= x2)
            {
                x2 = wx;
            }
        }
        // (one with another on its screen and floor is no lone one: Paramite.cpp's AnotherParamiteNear sets them both after
        // him, and they follow him off the screen. The Paramonian Temple's escape, camera 3: the two of 3462 and 3537 ran on
        // after him into camera 4, and a corner at the line's end at 3804 cut the only way on.)
        bool pack = false;
        for (const Entity& o : world.mEntities)
        {
            pack = pack || (&o != &e && o.mKind == EntityKind::eParamite && !o.mGone && o.mHalf == e.mHalf && std::abs(o.mY2 - e.mY2) <= 30 && std::abs(o.mX1 - e.mX1) <= 400);
        }
        // (it is put at its TLV's left edge: the Paramonian Temple's path 2, at 1525 for the TLV of 1525..1549. Stopped at
        // 1614 he was not struck.)
        const s32 cell = NavGraph::GridStep(half);
        const s32 reach = 3 * cell + cell / 2;
        e.mInputs[3] = !pack ? std::min(x2, std::min(e.mX1, x1 + 2 * cell) + reach) : 0;
        e.mInputs[4] = !pack ? std::max(x1, std::max(e.mX1, x2 - 2 * cell) - reach) : 0;
        e.mInputs[5] = y;
        e.mInputs[6] = x1;
        e.mInputs[7] = x2;
        if (e.mGone)
        {
            continue;
        }
        for (s32 side = 0; side <= 1; side++)
        {
            if (e.mInputs[3 + side] == 0)
            {
                continue;
            }
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = side == 0 ? x1 : e.mInputs[4];
            f.mX2 = side == 0 ? e.mInputs[3] : x2;
            f.mY1 = y - 60;
            f.mY2 = y + 6;
            f.mHalf = half;
            f.mA = 2;
            f.mId = e.mId;
            f.mSwitch = World::ParamiteCornerSwitch(e.mId, side);
            in->mFeatures.push_back(f);
            // (come down onto the floor's own end, the corner is behind him and it backs off from him along the floor, the
            // other way: only along the floor is that end gone into with it there. The Paramonian Temple's path 6, the lever
            // floor of 528..770: hung and dropped onto 540 with the Paramite of camera 1 at 590, it ran off right into camera
            // 1 (d23/hd1.txt). Not an end cell that is all of the stretch.)
            if (side == 0)
            {
                f.mX1 = x1 + cell + 1;
            }
            else
            {
                f.mX2 = x2 - cell - 1;
            }
            if (f.mX1 <= f.mX2)
            {
                f.mA = 3;
                in->mFeatures.push_back(f);
            }
        }
    }
}

} // namespace Bot

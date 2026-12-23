#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"
#include "../../../MapWrapper.hpp"


namespace Bot {

// AE: along a floor out of one shadow to the next: only when no Slig of the floor can see him on the way.
std::optional<TaskStep> GoToTask::SneakFromShadowToShadow(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AE, saving them, the Brewery's path 15, Secret 27: along the floor of 460 out of a shadow to the next one of his way,
    // or on to the last cell of his way on that floor, only when no Slig of the floor may see him on the way, whatever the
    // lengths of their pauses (FloorLegSeen); till then he stays in the shadow. "Drop off the ledge into the shadows while
    // the Slig's away. When he comes back, sneak along immediately behind him to the next screen, stopping in the first
    // shadow ... You may need to wait a while again for the patrol patterns to match up". Timed by the Sligs' backs alone,
    // he was seen out of the shadows of 862 and 1237 and shot 28 to 78 times, and the secret given up, b20.)
    // (or from a cell of that floor on a screen none of its Sligs can be on: back from 2037 for the ring, he ran on into the
    // sight of the Slig of 1355..1795 and was shot 8 times, and the trip given up, s27 build 7)
    const auto offTheirScreens = [&bot, &nav, cur]()
    {
        const NavNode& at = nav.Nodes()[cur];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            s32 lo = s.mX;
            s32 hi = s.mX;
            if (s.mAsleep || s.mPossessed || s.mHalf != at.mHalf || std::abs(s.mY - at.mY) > 10)
            {
                continue;
            }
            if (!bot.BeatOf(s, lo, hi))
            {
                lo = hi = s.mX;
            }
            if (nav.CameraOf(s.mX, at.mY - 5) == cam || nav.CameraOf(lo, at.mY - 5) == cam || nav.CameraOf(hi, at.mY - 5) == cam)
            {
                return false;
            }
        }
        for (const Entity& ent : bot.GetWorld().mEntities)
        {
            if (ent.mKind == EntityKind::eSlig && !ent.mGone && !ent.mLive && ent.mHalf == at.mHalf && std::abs(ent.mY2 - at.mY) <= 10 && nav.CameraOf(ent.CentreX(), at.mY - 5) == cam)
            {
                return false;
            }
        }
        return true;
    };
    return std::nullopt;
}

} // namespace Bot

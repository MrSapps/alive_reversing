#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

#include "OneSlig.hpp"

namespace BotAe {

// AO, saving them: a Slig that goes after what it sees is drawn onto the next screen of its floor under a thing a
// lever drops there, the lever pulled from a shadow past the thing.
std::optional<OneSligVerdict> Domain::Builder::LureTheSligOntoWhatALeverDropsOnTheNextScreenInAo(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    bool& lured = one.mLured;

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
    return std::nullopt;
}

} // namespace BotAe

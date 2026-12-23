#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Going.hpp"

namespace Bot {

// Other Sligs on its floor: it stands where it came onto their floor and shoots each as it comes onto the screen.
std::optional<TaskStep> SligLockTask::StandAndShootTheSligsThatComeOntoItsScreen(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    const s32& node = going.mNode;

    // Other Sligs on its floor. A shot takes the nearest thing in its line anywhere on the screen (Bullet.cpp),
    // and these shoot a Slig that is not their own as soon as they face it: so it does not go to them. It
    // stands where it came onto their floor, faces the way they come from and shoots each as it comes onto the
    // screen. (The walkthrough: "shoot the walking Sligs before they shoot you".)
    {
        const s32 cam = nav.CameraOf(me->mX, me->mY - 5);
        const SligAt* target = nullptr;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mPossessed || s.mHalf != me->mHalf || std::abs(s.mY - me->mY) > 45 || nav.CameraOf(s.mX, s.mY - 5) != cam)
            {
                continue;
            }
            // (AO: not one it walks past, under a claw whose alarm a shot sets off: Domain::WalkedPast)
            const Entity* known = s.mId != 0 ? world.Find(s.mId) : nullptr;
            if (known && Domain::WalkedPast(nav, world, *known, s.mX, s.mY))
            {
                continue;
            }
            const s32 other = nav.NodeAt(s.mX, me->mY, me->mHalf, 45);
            if (other >= 0 && nodes[other].mLine == nodes[node].mLine && (!target || std::abs(s.mX - me->mX) < std::abs(target->mX - me->mX)))
            {
                target = &s;
            }
        }
        if (target)
        {
            const bool left = target->mX < me->mX;
            if (me->mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
            }
            mShots++;
            return TaskStep::Do(Prim::Wait(2, Btn::eThrow));
        }
        const std::vector<u32> onFloor = Domain::SligsMet(nav, world, node, {}, mSlig);
        if (!onFloor.empty() && mHold < kHoldFrames)
        {
            if (mHold == 0)
            {
                bot.Log("the Slig holds " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " until the " + std::to_string(onFloor.size()) + " Sligs of this floor have come to it");
            }
            mHold += 2;
            mStuck = 0;
            // (facing where they are)
            s32 sum = 0;
            for (u32 id : onFloor)
            {
                const Entity* e = world.Find(id);
                sum += e && e->CentreX() < me->mX ? -1 : 1;
            }
            // At the end of the floor away from them, so that they come from one side only (and it is out from
            // under the flying Sligs of Feeco's path 3, whose grenades got it three cells further in: the
            // walkthrough's "wait on the left side on the ground")
            s32 end = node;
            for (bool more = true; more;)
            {
                more = false;
                for (s32 k = 0; k < nodes[end].mEdgeCount; k++)
                {
                    const NavEdge& back = edges[nodes[end].mFirstEdge + k];
                    if (back.mKind == EdgeKind::eWalk && !nodes[back.mTo].mLow && !nodes[back.mTo].mHazard && nodes[back.mTo].mLine == nodes[end].mLine && (nodes[back.mTo].mX < nodes[end].mX) == (sum > 0) && !nav.Condition(back, nullptr, nullptr))
                    {
                        end = back.mTo;
                        more = true;
                        break;
                    }
                }
            }
            if (std::abs(nodes[end].mX - me->mX) > 3)
            {
                return StepTo(*me, nodes[end].mX);
            }
            if (me->mMotion == 0 && me->mFacingLeft != (sum < 0))
            {
                return TaskStep::Do(Prim::Wait(2, sum < 0 ? Btn::eLeft : Btn::eRight));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

} // namespace Bot

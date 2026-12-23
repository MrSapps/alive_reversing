#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// Crossings that only take him to where wheels are worked together from: straight on to that, its task leads the
// Mudokons there by the same way.
std::optional<bool> Bot::GoStraightOnToWheelsWorkedTogether(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    const Goap::Action& first = *re.mFirst;
    const Goap::Action*& doing = re.mDoing;

    // Crossings that only take him to where wheels are worked together from: straight on to that. Its task goes
    // to the Mudokons wherever they are and leads them there by the same way, so the crossings first are a walk
    // there and back. (The final Zulag: from the last UXB at 1637,980, beside the Mudokon at 1562, over the drill
    // to the wheel at 1812 and back for him, under it a third time with him; and through the gate of 1212,1500
    // and back to the two at 1262 and 1287.)
    // (on foot along and between floors only: what a door, well, lift, teleporter or bird portal takes him through
    // is a crossing of its own. Necrum after the trials: the bird portal at 2337,980 out to the sick Mudokons at
    // 4037,1240, left to the task that leads them, was walked at for 50000 frames.)
    const auto onFoot = [&](const DomainStep& st)
    {
        if (st.mKind != StepKind::eCross || st.mOther != 0 || st.mEdge < 0)
        {
            return false;
        }
        const EdgeKind kind = mKnow->mNav.Edges()[st.mEdge].mKind;
        return kind == EdgeKind::eWalk || kind == EdgeKind::eRoll || kind == EdgeKind::eHop || kind == EdgeKind::eRunJump || kind == EdgeKind::eFall || kind == EdgeKind::eHoistUp || kind == EdgeKind::eHoistDown;
    };
    // (and only where they are walked back: the way from where they end to each Mudokon goes by where they
    // begin. Zulag 14: the drop at 487,1400 down to the wheels of 1500, with the two Mudokons at 912 on the
    // floor of 1400, which the Glukkon's Slig clears; gone straight at, along it past the two Sligs there.)
    const auto walkedBack = [&](s32 lastEdge, const Goap::Action& together)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 start = nav.Edges()[domain.mSteps[first.mTag].mEdge].mFrom;
        const NavGraph::EdgeCost plain = [](const NavEdge& e) -> s32
        {
            return e.mCost;
        };
        for (const Goap::Fact& pre : together.mPre)
        {
            for (const Entity& mud : pre.mKey >= Key::Mud(0) && pre.mKey < Key::Mud(1000000) ? mWorld.mEntities : NoneOf<Entity>())
            {
                const s32 at = mud.mId == pre.mKey - Key::Mud(0) ? nav.NodeAt(mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf) : -1;
                std::vector<s32> way;
                if (at < 0)
                {
                    continue;
                }
                if (!nav.FindPath(nav.Edges()[lastEdge].mTo, at, plain, way) || std::none_of(way.begin(), way.end(), [&](s32 e)
                                                                                               { return nav.Edges()[e].mTo == start; }))
                {
                    return false;
                }
            }
        }
        return true;
    };
    if (mTask && doing == &first && onFoot(domain.mSteps[first.mTag]))
    {
        s32 lastEdge = domain.mSteps[first.mTag].mEdge;
        for (std::size_t i = 1; i < best.mSteps.size(); i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic || onFoot(next))
            {
                lastEdge = onFoot(next) ? next.mEdge : lastEdge;
                continue;
            }
            if (next.mKind == StepKind::eTogether && walkedBack(lastEdge, actions[best.mSteps[i]]))
            {
                doing = &actions[best.mSteps[i]];
                Log("the crossings are on the way to the wheels: straight on to " + doing->mName);
                mTask = MakeTask(domain, *doing);
            }
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

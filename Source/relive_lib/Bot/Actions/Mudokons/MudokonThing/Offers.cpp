#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// AE, saving them, the Brewery's Zulag 10: with a Slig on its floor whose beat goes over more than one screen dead
// first, dearer if it is not.
void Domain::Builder::OfferToRescueWithTheSligOfItsFloorDeadFirst(Rescuing& rescuing)
{
    const std::string& name = rescuing.mName;
    DomainStep& step = rescuing.mStep;
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity*& best = rescuing.mBest;
    s32& bestDist = rescuing.mBestDist;
    std::vector<Goap::Fact>& effects = rescuing.mEffects;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    s32& dearer = rescuing.mDearer;

    if (mSaves && nav.Input().mIsAe && world.mBrewery && nav.Input().mPath == 10 && !entity.mBlind)
    {
        const s32 mudNode = nav.NodeAt(entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, 30);
        std::vector<Goap::Fact> deadFirst = pre;
        for (u32 id : mudNode >= 0 ? SligsByMudokons(nav, world, entity.mHalf, nav.Nodes()[mudNode].mLine) : std::vector<u32>{})
        {
            if (!d.mStart.Has({Key::Mud(id), 2}))
            {
                deadFirst.push_back({Key::Mud(id), 2});
            }
        }
        if (deadFirst.size() > pre.size())
        {
            add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId) + ", the Slig of its floor dead first", deadFirst, effects, 400 + bestDist / 4, step);
            dearer = 5000;
        }
    }
}

} // namespace Bot

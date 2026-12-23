// What each kind of fact is, asked of the game (WorldView::IsTrue)
#include "WorldView.hpp"
#include "../Bot.hpp"
#include "../NavGraph.hpp"

namespace BotAe {

bool WorldView::IsTrue(const Fact& fact) const
{
    switch (fact.mKind)
    {
        case Fact::Kind::eAbeIsAt:
        case Fact::Kind::eAbeStandsAt:
        case Fact::Kind::eAbeOnFeet:
        case Fact::Kind::eAbeFaces:
        case Fact::Kind::eCrouched:
        case Fact::Kind::eHanging:
        case Fact::Kind::eAbeOffFloor:
        case Fact::Kind::eAbeLeftPath:
            return IsTrueOfAbe(fact);
        case Fact::Kind::eSwitchIs:
            return Switch(fact.mA) == fact.mB;
        case Fact::Kind::eSwitchIsOn:
            return mBot.GetWorld().Switch(fact.mA, true) != 0;
        case Fact::Kind::eSlogsOut:
        {
            const Entity* stretch = Find(static_cast<u32>(fact.mA));
            return stretch && mBot.GetWorld().SlogsOut(*stretch);
        }
        case Fact::Kind::eCarries:
            return Rocks() >= fact.mB;
        case Fact::Kind::eHasPower:
            return HasPower(static_cast<Power>(fact.mA));
        case Fact::Kind::eLiftIsAt:
            return mBot.GetWorld().LiftAtStop(fact.mA, fact.mB, fact.mC, false);
        case Fact::Kind::eGone:
        case Fact::Kind::eMudIs:
        case Fact::Kind::eMudAt:
        case Fact::Kind::ePortalOpen:
            return IsTrueOfThing(fact);
    }
    return false;
}

bool WorldView::IsTrueOfAbe(const Fact& fact) const
{
    const AbeState& abe = Abe();
    const bool onFeet = abe.mMove != Move::eCrouch && abe.mMove != Move::eHang;
    switch (fact.mKind)
    {
        case Fact::Kind::eAbeIsAt:
            return AbeCell() == fact.mA;
        case Fact::Kind::eAbeStandsAt:
            return AbeCell() == fact.mA && onFeet && abe.mFacingLeft == (fact.mB != 0);
        case Fact::Kind::eAbeOnFeet:
            return onFeet;
        case Fact::Kind::eAbeFaces:
            return abe.mFacingLeft == (fact.mA != 0);
        case Fact::Kind::eCrouched:
            return abe.mMove == Move::eCrouch;
        case Fact::Kind::eHanging:
            return abe.mMove == Move::eHang;
        case Fact::Kind::eAbeOffFloor:
            return !abe.mOnGround || std::abs(abe.mY - fact.mA) > 20;
        default:
            return abe.mPath != fact.mA;
    }
}

const std::vector<RockAt>& WorldView::MovingBombs() const
{
    return mBot.GetWorld().mMovingBombs;
}

bool WorldView::HasPower(Power power) const
{
    const World& world = mBot.GetWorld();
    switch (power)
    {
        case Power::eBrew:
            return world.mBrew;
        case Power::eRing:
            return world.mRing;
        case Power::eHealing:
            return world.mHealing;
        case Power::eInvisible:
            return world.mInvisCharge || world.mInvisible;
        case Power::eShrykull:
            return world.mShrykull;
    }
    return false;
}

bool WorldView::IsTrueOfThing(const Fact& fact) const
{
    const Entity* thing = Find(static_cast<u32>(fact.mA));
    switch (fact.mKind)
    {
        case Fact::Kind::eGone:
            return thing == nullptr || thing->mGone;
        case Fact::Kind::eMudIs:
            return thing && MudIsIn(*thing, static_cast<MudState>(fact.mB));
        case Fact::Kind::eMudAt:
            return thing && thing->mLive && Map().NodeAt(thing->mLiveX, thing->mLiveY, thing->mHalf, 12) == fact.mB;
        default:
            return thing && PortalIsOpen(*thing);
    }
}

bool WorldView::MudIsIn(const Entity& mud, MudState state) const
{
    if (!mud.mLive)
    {
        return false;
    }
    const bool follows = World::FollowsAbe(mud.mFollowing, mud.mState);
    switch (state)
    {
        case MudState::eFollows:
            return follows;
        case MudState::eWaits:
            return !follows;
        case MudState::eCalm:
            return mud.mMood == MudMood::eNormal;
        case MudState::eListens:
            for (const World::ListenerAt& listener : mBot.GetWorld().mListeners)
            {
                if (listener.mListens && std::abs(listener.mX - mud.mLiveX) <= 30 && std::abs(listener.mY - mud.mLiveY) <= 30)
                {
                    return true;
                }
            }
    }
    return false;
}

// (the match the planner makes of an open portal with its feature: within 40 across and 120 up and down)
bool WorldView::PortalIsOpen(const Entity& portal) const
{
    for (const RockAt& at : mBot.GetWorld().mPortalsOpen)
    {
        if (portal.mKind == EntityKind::eBirdPortal && std::abs(at.mX - portal.CentreX()) <= 40 && std::abs(at.mY - portal.mY2) <= 120)
        {
            return true;
        }
    }
    return false;
}

bool WorldView::AreTrue(const Facts& facts) const
{
    for (const Fact& fact : facts)
    {
        if (!IsTrue(fact))
        {
            return false;
        }
    }
    return true;
}

} // namespace BotAe

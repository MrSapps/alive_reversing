#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/EvilFart.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"

// What flies in Exoddus: where each flying Slig is and whether it is after him, and what he flies himself (a flying Slig or his fart), by their own classes.
namespace Bot {

static s32 Hundredths(const FP& speed)
{
    return static_cast<s32>(static_cast<s64>(speed.fpValue) * 100 / 65536);
}

static void PutSpeed(const BaseAliveGameObject& body, FlownAt& at)
{
    at.mVelX100 = Hundredths(body.mVelX);
    at.mVelY100 = Hundredths(body.mVelY);
    at.mStill = body.mVelX == FP_FromInteger(0) && body.mVelY == FP_FromInteger(0);
    at.mHalf = body.GetSpriteScale() != FP_FromInteger(1);
}

// (gone off, it is his no more, though the pad comes back to him some 35 to 50 frames later: EvilFart::VUpdate)
static FlownAt FlownFart(const ::EvilFart& fart)
{
    FlownAt at;
    at.mFart = true;
    at.mLive = !fart.Exploded() && fart.mState != ::FartStates::eIdle_0;
    at.mX = FP_GetExponent(fart.mXPos);
    at.mY = FP_GetExponent(fart.HitY());
    PutSpeed(fart, at);
    return at;
}

// (it takes no key while it is being taken over; from then on it is his until it is dead: Brain_12_Possessed, at a lever, in the chant that ends it)
static FlownAt FlownSlig(::FlyingSlig& flier)
{
    using F = ::FlyingSlig;
    FlownAt at;
    const bool alive = flier.mHealth > FP_FromInteger(0);
    const ::eFlyingSligMotions motion = static_cast<::eFlyingSligMotions>(flier.VGetMotion(eMotionType::eCurrentMotion));
    at.mLive = alive && !flier.BrainIs(&F::Brain_13_Possession);
    at.mX = FP_GetExponent(flier.field_294_nextXPos); // (where it is without its bobbing: FlyingSlig::Movement)
    at.mY = FP_GetExponent(flier.field_298_nextYPos);
    PutSpeed(flier, at);
    at.mFacingLeft = flier.GetAnimation().GetFlipX();
    at.mIdles = flier.BrainIs(&F::Brain_12_Possessed) && motion == ::eFlyingSligMotions::Motion_0_Idle;
    at.mSpeaks = motion == ::eFlyingSligMotions::Motion_8_GameSpeak;
    at.mHurt = !alive && flier.mHurtBy.mSet;
    return at;
}

FlownAt AeSide::Flown() const
{
    BaseAliveGameObject* body = sControlledCharacter;
    if (!body || body->GetDead())
    {
        return {};
    }
    return body->Type() == ReliveTypes::eEvilFart ? FlownFart(static_cast<const ::EvilFart&>(*body)) : body->Type() == ReliveTypes::eFlyingSlig ? FlownSlig(static_cast<::FlyingSlig&>(*body)) : FlownAt();
}

// (FlyingSlig::CollisionLeftRight, CollisionUp and CollisionDown; a fart is a point to EvilFart::VUpdate. It only orders what the game is asked: what stops it is
// what the game says)
AirRoom AeSide::AirRoomOf(bool fart) const
{
    return fart ? AirRoom() : AirRoom{17, 20, 10};
}

static std::vector<std::array<s32, 2>> RoundOf(::FlyingSlig& slig)
{
    std::vector<std::array<s32, 2>> round;
    for (const PathLine* pLine : slig.PatrolLines())
    {
        const s32 across = pLine->mRect.w - pLine->mRect.x;
        const s32 down = pLine->mRect.h - pLine->mRect.y;
        const s32 parts = std::max(std::abs(across), std::abs(down)) / NavGraph::GridStep(false) + 1; // (a cell apart: a screen it only cuts the corner of is of no use)
        for (s32 i = 0; i <= parts; i++)
        {
            round.push_back({pLine->mRect.x + across * i / parts, pLine->mRect.y + down * i / parts});
        }
    }
    return round;
}

void AeSide::ReadTheFliers(Reading& reading)
{
    World& world = reading.mWorld;
    world.mFlown = Now().Flown();
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        Entity& e = world.mEntities[k];
        if (e.mKind != EntityKind::eFlier)
        {
            continue;
        }
        bool died = false;
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (!pObj || pObj->Type() != ReliveTypes::eFlyingSlig || pObj->mBaseGameObjectTlvInfo != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            const bool alive = !pObj->GetDead() && pObj->mHealth > FP_FromInteger(0);
            world.mFlown.mId = pObj == sControlledCharacter ? e.mId : world.mFlown.mId;
            died = died || !alive;
            if (alive)
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                e.mAfterHim = Now().Hunts(*pObj);
                e.mRound = RoundOf(static_cast<::FlyingSlig&>(*pObj));
            }
        }
        // (a spawner makes another as often as its switch comes on, and turns it off itself when the one it made is dead: FlyingSligSpawner::VUpdate)
        e.mGone = !e.mLive && (e.mSpawner ? world.Switch(e.mSwitch) == 0 : e.mGone || died);
    }
}

} // namespace Bot

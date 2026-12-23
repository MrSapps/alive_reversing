#include "Throws.hpp"
#include "BotThrowMap.hpp"
#include "../../FixedPoint.hpp"
#include "../../CollisionRaycast.hpp"
#include "../../Grid.hpp"
#include "../../GameObjects/BaseThrowable.hpp"
#include "../../GameObjects/Grenade.hpp"
#include "../../../AliveLibAO/Rock.hpp"
#include "../../../AliveLibAO/Meat.hpp"
#include <algorithm>
#include <cmath>

namespace Bot {

static f64 ToDouble(const FP& v)
{
    return static_cast<f64>(v.fpValue) / 65536.0;
}

Throws::Speed Throws::OutOfTheHand(s32 aim)
{
    return {kThrowVelocities[aim].mX, kThrowVelocities[aim].mY};
}

// The animation frame's point where the thing leaves the hand (the first row of every recorded flight shows it)
Throws::Point Throws::ReleasePoint(s32 aim)
{
    return aim >= 4 ? Point{22, -15} : Point{11, -55};
}

s32 Throws::Gravity()
{
    return kThrowableGravity;
}

s32 Throws::Countdown()
{
    return ::Grenade::kExplodeCountdown;
}

static Throws::Point Whole(const ThrowBody& b)
{
    return {FP_GetExponent(b.mX), FP_GetExponent(b.mY)};
}

// One flight as it goes on: the thing, the map it flies over and what has happened to it so far
struct Flying final
{
    Flying(const NavInput& in, bool half, const Throws::Question* ask, s32 countdown)
        : mMap(in, half)
        , mScale(half ? FP_FromDouble(0.5) : FP_FromInteger(1))
        , mAsk(ask)
        , mCountdown(countdown)
    { }

    Throws::Path mPath;
    ThrowBody mBody;
    BotMap mMap;
    FP mScale;
    const Throws::Question* mAsk;
    // A grenade's fuse left, whether it has come to rest, and the floor it rests on
    s32 mCountdown;
    bool mResting = false;
    const NavLine* mFloor = nullptr;
};

static void NoteWhereItIs(Flying& f)
{
    f.mPath.mPoints.push_back(Whole(f.mBody));
    f.mPath.mExact.push_back({ToDouble(f.mBody.mX), ToDouble(f.mBody.mY)});
}

// This frame's floor or wall that it came off or came to rest on
static void NoteItMetTheMap(Flying& f)
{
    f.mPath.mMet.push_back(static_cast<s32>(f.mPath.mPoints.size()));
}

// What it meets besides the map, asked of the caller as the game asks its objects (CheckPlatformCollision): the body is bounced
// off it as the game's OnCollision of the kind does it
static void BounceOffWhatIsMet(Flying& f, bool isGrenade)
{
    if (!f.mAsk)
    {
        return;
    }
    const std::optional<Throws::Meeting> met = (*f.mAsk)(static_cast<s32>(f.mPath.mPoints.size()), Whole(f.mBody));
    if (!met)
    {
        return;
    }
    if (isGrenade)
    {
        Grenade::BounceOff(f.mBody, met->mBox);
    }
    else
    {
        f.mBody.BounceBackFrom(met->mBox);
    }
    f.mPath.mHit.push_back({static_cast<s32>(f.mPath.mPoints.size()), met->mId});
}

// Abe_OnFrame: the speed is the table's times his scale, the other way facing left, and the thing is put at the animation
// frame's point from him; a wall between him and that point puts it on the wall, going the other way
static ThrowBody LeaveTheHand(Flying& f, s32 aim, s32 x, s32 y, bool left)
{
    FP velX = FP_FromInteger(kThrowVelocities[aim].mX) * f.mScale;
    const FP velY = FP_FromInteger(kThrowVelocities[aim].mY) * f.mScale;
    const Throws::Point release = Throws::ReleasePoint(aim);
    FP directedX = left ? -(f.mScale * FP_FromInteger(release.mX)) : (f.mScale * FP_FromInteger(release.mX));
    if (left)
    {
        velX = -velX;
    }
    const FP dataY = FP_FromInteger(release.mY);
    const FP abeX = FP_FromInteger(x);
    const FP abeY = FP_FromInteger(y);
    const ThrowRayHit wall = f.mMap.Cast(abeX, abeY + dataY, abeX + directedX, abeY + dataY, ThrowRayKind::eWalls);
    if (wall.mHit)
    {
        directedX = wall.mX - abeX;
        velX = -velX;
    }

    ThrowBody b;
    b.mX = directedX + abeX;
    b.mY = (f.mScale * dataY) + abeY;
    b.mVelX = velX;
    b.mVelY = velY;
    return b;
}

// Rock::VUpdate, bouncing: the step, then what it meets
static void RockFliesOneFrame(Flying& f)
{
    const AO::Rock::StepResult step = AO::Rock::StepInTheAir(f.mBody, false, f.mMap);
    if (step.mDead || step.mFloor == AO::Rock::Floor::eFallsOut)
    {
        f.mPath.mEnd = Throws::End::eFallsAway;
    }
    if (step.mFloor == AO::Rock::Floor::eBounced || step.mWallBounced)
    {
        NoteItMetTheMap(f);
    }
    BounceOffWhatIsMet(f, false);
    // (state 5, falling out of the world, once it comes down faster than 30)
    if (f.mBody.mVelY > FP_FromInteger(30))
    {
        f.mPath.mEnd = Throws::End::eFallsAway;
    }
}

static void MeatFliesOneFrame(Flying& f)
{
    const AO::Meat::StepResult step = AO::Meat::StepInTheAir(f.mBody, f.mScale, f.mMap);
    if (step.mLanded)
    {
        f.mPath.mEnd = Throws::End::eLands;
        NoteItMetTheMap(f);
        return;
    }
    if (step.mBounced)
    {
        NoteItMetTheMap(f);
    }
    BounceOffWhatIsMet(f, false);
}

// eHitGround_5: half the speed along its floor, PathLine::MoveOnLine's own sum for a floor that is level: along it by that much,
// at the height it was. (A floor that slopes, or one the next line continues, is not followed: mSlidOffTheEnd says it ran off
// the end of this one, and a slope is taken as level.)
static void GrenadeSlidesOnItsFloor(Flying& f)
{
    ThrowBody& b = f.mBody;
    b.mVelX = FP_FromRaw(b.mVelX.fpValue / 2);
    const bool forward = f.mFloor->mX2 >= f.mFloor->mX1;
    b.mX = forward ? b.mX + b.mVelX : b.mX - b.mVelX;
    const f64 along = ToDouble(b.mX);
    if (along < std::min(f.mFloor->mX1, f.mFloor->mX2) || along > std::max(f.mFloor->mX1, f.mFloor->mX2))
    {
        f.mPath.mSlidOffTheEnd = true;
    }
}

// In the air: the step. Whether the fuse is counted this frame: the frame it comes to rest on is not.
static bool GrenadeFliesOneFrame(Flying& f)
{
    const Grenade::StepResult step = Grenade::StepInTheAir(f.mBody, true, false, f.mMap);
    if (!step.mRests)
    {
        if (step.mBouncedOffFloor || step.mBouncedOffWall)
        {
            NoteItMetTheMap(f);
        }
        return true;
    }
    // Its floor is the line the step's floor raycast hit (the walls' raycast, which it does not make when it rests, is not asked)
    f.mResting = true;
    NoteItMetTheMap(f);
    f.mMap.Cast(f.mBody.mPrevX, f.mBody.mPrevY, f.mBody.mX, f.mBody.mY, ThrowRayKind::eFloor);
    f.mFloor = f.mMap.LastLine();
    return false;
}

static void GrenadeOneFrame(Flying& f)
{
    bool countsTheFuse = true;
    if (f.mResting)
    {
        GrenadeSlidesOnItsFloor(f);
    }
    else
    {
        countsTheFuse = GrenadeFliesOneFrame(f);
    }
    if (!countsTheFuse)
    {
        return;
    }
    f.mCountdown--;
    if (f.mCountdown == 0)
    {
        f.mPath.mEnd = Throws::End::eBursts;
    }
    else if (!f.mResting)
    {
        BounceOffWhatIsMet(f, true);
    }
}

Throws::Path Throws::Fly(const NavInput& in, Kind kind, s32 aim, s32 x, s32 y, bool half, bool left, s32 frames, s32 countdown, const Question* ask)
{
    Flying f(in, half, ask, countdown);
    f.mBody = LeaveTheHand(f, aim, x, y, left);
    NoteWhereItIs(f);
    for (s32 frame = 0; frame < frames && f.mPath.mEnd == End::eFlying; frame++)
    {
        switch (kind)
        {
            case Kind::eRock:
                RockFliesOneFrame(f);
                break;
            case Kind::eMeat:
                MeatFliesOneFrame(f);
                break;
            case Kind::eGrenade:
                GrenadeOneFrame(f);
                break;
        }
        NoteWhereItIs(f);
    }
    return f.mPath;
}

} // namespace Bot

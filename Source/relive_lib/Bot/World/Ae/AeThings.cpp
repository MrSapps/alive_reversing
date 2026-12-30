#include "AeSide.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

// The things of a path only Exoddus has, in the world's words: a wheel that is turned, and what sets a switch once all its wheels turn.
namespace Bot {

s32 OpOf(relive::reliveSwitchOp op); // (ReadGame.cpp)

// All of the switches (up to six; 0 and 1 are the game's constants, none) on which one more switch hangs
static void AllOf(Entity& logic, s32 out, const s32 (&inputs)[6])
{
    logic.mKind = EntityKind::eSwitchLogic;
    logic.mSwitch = out;
    s32 count = 0;
    for (const s32 input : inputs)
    {
        if (input > 1)
        {
            logic.mInputs[count++] = input;
        }
    }
}

// A Glukkon, and a lock that wants to hear one
static bool OfTheGlukkons(const relive::Path_TLV& tlv, Entity& thing)
{
    if (tlv.mTlvType == ReliveTypes::eGlukkon)
    {
        const auto& glukkon = static_cast<const relive::Path_Glukkon&>(tlv);
        thing.mKind = EntityKind::eGlukkon;
        thing.mHalf = glukkon.mScale == relive::reliveScale::eHalf;
        thing.mSwitch = static_cast<s32>(glukkon.mSpawnSwitchId);
        return true;
    }
    if (tlv.mTlvType == ReliveTypes::eGlukkonSwitch)
    {
        const auto& lock = static_cast<const relive::Path_GlukkonSwitch&>(tlv);
        thing.mKind = EntityKind::eVoiceLock;
        thing.mHalf = lock.mScale == relive::reliveScale::eHalf;
        thing.mSwitch = static_cast<s32>(lock.mOkSwitchId);
        return true;
    }
    return false;
}

static const s32 kDressAtOne = 5; // search: Sligs that put their trousers on at one locker, and are told apart

bool AeSide::ThingOf(const relive::Path_TLV& tlv, Entity& thing) const
{
    switch (tlv.mTlvType)
    {
        case ReliveTypes::eSlogSpawner:
            return GameView::AKennel(static_cast<const relive::Path_SlogSpawner&>(tlv), thing);
        case ReliveTypes::eWorkWheel:
        {
            const auto& wheel = static_cast<const relive::Path_WorkWheel&>(tlv);
            thing.mKind = EntityKind::eWorkWheel;
            thing.mHalf = wheel.mScale == relive::reliveScale::eHalf;
            thing.mSwitch = wheel.mSwitchId;
            thing.mHoldOnly = wheel.mTurnOffWhenStopped;
            thing.mInputs[0] = wheel.mActivationTime;
            return true;
        }
        // (WheelSyncer::VUpdate: its output is on while all six inputs are; the other requirements are not read)
        case ReliveTypes::eWheelSyncer:
        {
            const auto& syncer = static_cast<const relive::Path_WheelSyncer&>(tlv);
            AllOf(thing, syncer.mOutputSwitchId, {syncer.mInputSwitchId1, syncer.mInputSwitchId2, syncer.mInputSwitchId3, syncer.mInputSwitchId4, syncer.mInputSwitchId5, syncer.mInputSwitchId6});
            return syncer.mOutputRequirement == relive::Path_WheelSyncer::OutputRequirement::eAllOn;
        }
        // (MultiSwitchController::WaitingForAllOn: its output is set once all inputs have come on within its delay of each other)
        case ReliveTypes::eMultiSwitchController:
        {
            const auto& all = static_cast<const relive::Path_MultiSwitchController&>(tlv);
            AllOf(thing, all.mOutputSwitchId, {all.mInputSwitchId1, all.mInputSwitchId2, all.mInputSwitchId3, all.mInputSwitchId4, all.mInputSwitchId5, all.mInputSwitchId6});
            thing.mWithin = all.mOnOffDelay;
            return all.mAction == relive::reliveSwitchOp::eSetTrue;
        }
        // (where it stands is read with the game's own placing of it: AeCar.cpp)
        case ReliveTypes::eMineCar:
            thing.mKind = EntityKind::eMineCar;
            thing.mHalf = static_cast<const relive::Path_MineCar&>(tlv).mScale == relive::reliveScale::eHalf;
            return true;
        // (a TV or a stone that shows a film: read like a hand stone, by the up key, Abe::Motion_86_HandstoneBegin, and it sets its switch as that does)
        case ReliveTypes::eMovieHandStone:
        {
            const auto& film = static_cast<const relive::Path_MovieStone&>(tlv);
            thing.mKind = EntityKind::eHandStone;
            thing.mHalf = film.mScale == relive::reliveScale::eHalf;
            thing.mSwitch = film.mTriggerSwitchId;
            return film.mTriggerSwitchId > 1;
        }
        // (SlapLock::VTakeDamage: with a spirit in it the second of its tomb switches comes on when the spirit is at its door, SlapLockWhirlWind)
        case ReliveTypes::eSlapLock:
        {
            const auto& lock = static_cast<const relive::Path_SlapLock&>(tlv);
            thing.mKind = EntityKind::eSpiritLock;
            thing.mHalf = lock.mScale == relive::reliveScale::eHalf;
            thing.mSwitch = static_cast<s32>(lock.mHasGhost ? lock.mTargetTombSwitchId2 : lock.mSlapOutputSwitchId);
            thing.mHoldOnly = !lock.mHasGhost;
            thing.mInputs[0] = lock.mHasGhost ? static_cast<s32>(lock.mSlapOutputSwitchId) : 0;
            thing.mInputs[1] = lock.mGiveInvisibilityPowerup ? 1 : 0;
            return true;
        }
        // (BoneBag::VUpdate: it gives as a rock sack does, at any touch of him while nothing thrown is out)
        case ReliveTypes::eBoneBag:
        {
            const auto& bag = static_cast<const relive::Path_BoneBag&>(tlv);
            thing.mKind = EntityKind::eRockSack;
            thing.mHalf = bag.mScale == relive::reliveScale::eHalf;
            thing.mInputs[0] = bag.mBoneAmount;
            return true;
        }
        case ReliveTypes::eInvisibleSwitch:
        {
            const auto& zone = static_cast<const relive::Path_InvisibleSwitch&>(tlv);
            thing.mKind = EntityKind::eSwitchZone;
            thing.mHalf = zone.mScale == relive::Path_InvisibleSwitch::InvisibleSwitchScale::eHalf;
            thing.mInputs[0] = zone.mScale == relive::Path_InvisibleSwitch::InvisibleSwitchScale::eAny ? 1 : 0;
            thing.mSwitch = zone.mSwitchId;
            thing.mOp = OpOf(zone.mAction);
            return !zone.mSetOffAlarm;
        }
        case ReliveTypes::eFleech:
            thing.mKind = EntityKind::eFleech;
            thing.mHalf = static_cast<const relive::Path_Fleech&>(tlv).mScale == relive::reliveScale::eHalf;
            thing.mAsleep = static_cast<const relive::Path_Fleech&>(tlv).mAsleep;
            return true;
        // (what is left in it is read each time: AeBrew.cpp)
        case ReliveTypes::eBrewMachine:
            thing.mKind = EntityKind::eBrewMachine;
            return true;
        case ReliveTypes::eFlyingSlig:
        case ReliveTypes::eFlyingSligSpawner:
        {
            const auto& flier = static_cast<const relive::Path_FlyingSlig&>(tlv);
            thing.mKind = EntityKind::eFlier;
            thing.mHalf = flier.mScale == relive::reliveScale::eHalf;
            thing.mSpawner = tlv.mTlvType == ReliveTypes::eFlyingSligSpawner;
            thing.mSwitch = thing.mSpawner ? static_cast<s32>(flier.mSpawnerSwitchId) : 0;
            return true;
        }
        case ReliveTypes::eCrawlingSlig:
            thing.mKind = EntityKind::eNakedSlig;
            thing.mHalf = static_cast<const relive::Path_CrawlingSlig&>(tlv).mScale == relive::reliveScale::eHalf;
            return true;
        case ReliveTypes::eSligGetPants:
            thing.mKind = EntityKind::eSlig;
            thing.mHalf = static_cast<const relive::Path_Slig&>(tlv).mScale == relive::reliveScale::eHalf;
            thing.mSoMany = kDressAtOne;
            return true;
        case ReliveTypes::eCrawlingSligButton:
        {
            const auto& button = static_cast<const relive::Path_CrawlingSligButton&>(tlv);
            thing.mKind = EntityKind::eNakedButton;
            thing.mHalf = button.mScale == relive::reliveScale::eHalf;
            thing.mSwitch = static_cast<s32>(button.mSwitchId);
            thing.mOp = OpOf(button.mAction);
            return true;
        }
        default:
            return OfTheGlukkons(tlv, thing);
    }
}

} // namespace Bot

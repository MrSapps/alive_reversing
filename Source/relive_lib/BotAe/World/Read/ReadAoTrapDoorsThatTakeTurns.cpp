#include "../GameViewHelpers.hpp"

namespace BotAe {

// AO: the trap doors that take turns to open, as floors that sweep.
void GameView::ReadAoTrapDoorsThatTakeTurns(Reading& reading)
{
    World& world = reading.mWorld;
    BinaryPath* pPath = reading.mPath;
    const bool isAe = reading.mGameIsAe;

    // Trap doors that take turns for good (TrapCycle), as sweeps of the floor they are while open: the game's doors run on
    // ahead together, a switch at a time, with the zones that set that switch (as he is in them now or not)
    if (!isAe)
    {
        std::map<s32, std::vector<std::pair<std::size_t, ::TrapDoor::BotView>>> bySwitch;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eTrapDoor)
            {
                continue;
            }
            const ::TrapDoor::BotView v = static_cast<::TrapDoor*>(pObj)->ForBot();
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eDrill && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eTrapDoor &&
                    v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    bySwitch[v.mSwitchId].push_back({k, v});
                }
            }
        }
        const FP abeX = sControlledCharacter ? sControlledCharacter->mXPos : FP_FromInteger(-100000);
        const FP abeY = sControlledCharacter ? sControlledCharacter->mYPos : FP_FromInteger(-100000);
        for (const auto& sw : bySwitch)
        {
            TrapCycle cycle;
            cycle.mSwitchValue = SwitchStates_Get(static_cast<s16>(sw.first)) != 0 ? 1 : 0;
            for (const auto& d : sw.second)
            {
                TrapCycle::Door door;
                door.mStartOpen = d.second.mOpensAt == 0;
                door.mSelfClosing = d.second.mSelfClosing;
                door.mState = d.second.mState == TrapDoorState::eClosed ? TrapCycle::State::eShut : d.second.mState == TrapDoorState::eOpening ? TrapCycle::State::eOpening : d.second.mState == TrapDoorState::eOpen ? TrapCycle::State::eOpen : TrapCycle::State::eShutting;
                door.mLeft = door.mState == TrapCycle::State::eOpen ? d.second.mOpenLeft : d.second.mAnimLeft;
                cycle.mDoors.push_back(door);
            }
            // (the zones that set it: he is in them or not, as he is now)
            bool in = false;
            for (auto& cam : pPath->GetCameras())
            {
                if (!cam)
                {
                    continue;
                }
                for (auto& upTlv : cam->mTlvs.mTlvs)
                {
                    const relive::Path_TLV& tlv = *upTlv;
                    if (tlv.mTlvType != ReliveTypes::eInvisibleSwitch || static_cast<const relive::Path_InvisibleSwitch&>(tlv).mSwitchId != sw.first ||
                        static_cast<const relive::Path_InvisibleSwitch&>(tlv).mAction != relive::reliveSwitchOp::eSetTrue)
                    {
                        continue;
                    }
                    TrapCycle::Zone zone;
                    zone.mDelay = static_cast<const relive::Path_InvisibleSwitch&>(tlv).mActivationDelay;
                    cycle.mZones.push_back(zone);
                    // (or a cell from it: on his way in. The Rupture Farms' path 20, the tunnel's zone from 1270, he waits at 1264.)
                    in = in || (abeX >= FP_FromInteger(tlv.mTopLeftX - 25) && abeX <= FP_FromInteger(tlv.mBottomRightX + 25) && abeY >= FP_FromInteger(tlv.mTopLeftY) && abeY <= FP_FromInteger(tlv.mBottomRightY));
                }
            }
            const std::vector<std::vector<u8>> shut = cycle.ShutAhead(TrapCycle::kAhead, in);
            for (std::size_t i = 0; i < sw.second.size(); i++)
            {
                Entity& e = world.mEntities[sw.second[i].first];
                e.mLive = true;
                SweepAt sweep;
                sweep.mId = e.mId;
                sweep.mX1 = e.mX1;
                sweep.mY1 = e.mY1;
                sweep.mX2 = e.mX2;
                sweep.mY2 = e.mY2;
                sweep.mHalf = e.mHalf;
                sweep.mVertical = true;
                sweep.mPhase = 1;
                sweep.mByMiddle = true;
                sweep.mShutAt = shut[i];
                world.mSweeps.push_back(sweep);
            }
        }
    }
}

} // namespace BotAe

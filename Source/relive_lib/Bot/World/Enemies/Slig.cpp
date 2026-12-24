#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include <array>
#include <cctype>
#include "../../../BaseMap.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Planner/DomainHelpers.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace Bot {

bool Domain::SpawnerOut(const NavInput& in, const World& world, std::size_t i)
{
    if (i >= world.mEntities.size() || i >= world.mTlvs.size())
    {
        return false;
    }
    const Entity& s = world.mEntities[i];
    const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
    return s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch > 1 && pTlv && pTlv->mTlvType == ReliveTypes::eSligSpawner && world.Switch(s.mSwitch) != 0;
}

bool Domain::ZoneLetsOut(const NavInput& in, const World& world, std::size_t i)
{
    if (!in.mSaves || i >= world.mEntities.size() || i >= world.mTlvs.size())
    {
        return false;
    }
    const Entity& s = world.mEntities[i];
    const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
    // (not one that comes out chasing: those run to him wherever he is, MarkSpawnTraps and the chasers' own ways)
    if (s.mKind != EntityKind::eSlig || s.mGone || s.mSwitch <= 1 || s.mInputs[0] == 1 || s.mState == 1 || !pTlv || pTlv->mTlvType != ReliveTypes::eSligSpawner || world.Switch(s.mSwitch) != 0)
    {
        return false;
    }
    return ZoneSetsSpawner(in, s);
}

s32 Domain::SpawnerFloorY(const NavInput& in, const Entity& spawner)
{
    // (made at the top left of its TLV, AO Slig::Slig, and it falls from there)
    const s32 floorType = spawner.mHalf ? 4 : 0;
    s32 best = -1;
    for (const NavLine& line : in.mLines)
    {
        if (line.mType == floorType && line.mY1 == line.mY2 && std::min(line.mX1, line.mX2) <= spawner.CentreX() && std::max(line.mX1, line.mX2) >= spawner.CentreX() &&
            line.mY1 >= spawner.mY1 + 5 && (line.mY1 - 5) / in.mCamH == spawner.mY1 / in.mCamH && (best < 0 || line.mY1 < best))
        {
            best = line.mY1;
        }
    }
    return best;
}

bool Domain::WokenByPortal(const NavInput& in, const World& world, const Entity& slig, const Entity* only)
{
    if (!in.mSaves || slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState != 1 || in.mCamW <= 0 || in.mCamH <= 0)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mSeen && s.mId == slig.mId && !s.mAsleep)
        {
            return false;
        }
    }
    const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
    const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
    for (const Entity& p : world.mEntities)
    {
        if ((!only || &p == only || p.mId == only->mId) && p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && !p.mGone && p.mHalf == slig.mHalf && std::abs(p.mY2 - sy) <= 150 &&
            p.CentreX() / in.mCamW == sx / in.mCamW && (p.mY2 - 5) / in.mCamH == (sy - 5) / in.mCamH)
        {
            return true;
        }
    }
    return false;
}

} // namespace Bot

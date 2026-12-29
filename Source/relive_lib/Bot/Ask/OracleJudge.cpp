#include "Oracle.hpp"
#include "../../SwitchStates.hpp"
#include "../World/GameSide.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>
#include <cstdlib>
#include <functional>

namespace Bot {

const char* Oracle::TypeName(ReliveTypes type)
{
    return ReliveTypeName(type);
}

u64 Oracle::KeyOfStopper(ReliveTypes type, const Guid& id, const char* how)
{
    if (type == ReliveTypes::eNone)
    {
        // (no object: a fall is a fall wherever it was)
        return how && how[0] ? std::hash<std::string>()(how) | 1u : 0;
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == type && pObj->mBaseGameObjectId == id)
        {
            u64 key = (static_cast<u64>(type) << 56) ^ (std::hash<std::string>()(id.ToString()) & 0x00FFFFFFFFFFFFFFull);
            key = key * 31 + (pObj->GetDead() ? 1 : 0);
            key = key * 31 + (pObj == sControlledCharacter ? 1 : 0);
            // (not where it stands: a Slig walks its beat. What changes it: dead, taken over, and for a Slig whether it knows of Abe)
            if (type == ReliveTypes::eSlig)
            {
                key = key * 31 + (GameSide::Now().SligKnowsOfAbe(*pObj) ? 1 : 0);
            }
            return key;
        }
    }
    // A thing that is not a living one (a saw, an electric wall, a dropper): there while it is, and gone or not
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == type && pObj->mBaseGameObjectId == id)
        {
            return ((static_cast<u64>(type) << 56) ^ (std::hash<std::string>()(id.ToString()) & 0x00FFFFFFFFFFFFFFull)) * 31 + (pObj->GetDead() ? 1 : 0);
        }
    }
    return 0;
}

BaseAliveGameObject* Oracle::FindObject(const Guid& id)
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->mBaseGameObjectId == id)
        {
            return pObj;
        }
    }
    return nullptr;
}

const char* Oracle::DeathWithoutObject(s16 motion)
{
    return GameSide::Now().DeathWithoutObject(motion);
}

bool Oracle::HurtByOf(const BaseAliveGameObject* pVictim, u32 sinceFrame, ReliveTypes& type, Guid& id, Guid& tlvId)
{
    if (!pVictim || !pVictim->mHurtBy.mSet || pVictim->mHurtBy.mFrame < sinceFrame)
    {
        return false;
    }
    type = pVictim->mHurtBy.mType;
    id = pVictim->mHurtBy.mId;
    tlvId = pVictim->mHurtBy.mTlvId;
    return true;
}

bool Oracle::StruckNow(ReliveTypes by, u32 frame, u32 now)
{
    const bool watches = by == ReliveTypes::eSecurityOrb || by == ReliveTypes::eSecurityClaw;
    return watches && frame <= now && frame + 1 >= now; // (the frame may have been counted on since)
}

bool Oracle::DiedStruck(const Answer::Stop& stop, const Struck& struck)
{
    return (stop.mKind == StopKind::eAbeDead || stop.mKind == StopKind::eAbeHurt) && struck.mIn >= 0 && struck.mIn == stop.mPrim;
}

s32 Oracle::PlayLength(s32 start, s32 endTurn, s32 goalTurn)
{
    return start + std::max(endTurn, goalTurn);
}

std::vector<u32> Oracle::ChainButtons(const std::vector<u32>& first, const std::vector<std::pair<bool, std::vector<u32>>>& links)
{
    std::vector<u32> buttons;
    for (std::size_t i = 0; i < links.size() && links[i].first && !links[i].second.empty(); i++)
    {
        buttons.insert(buttons.end(), links[i].second.begin(), links[i].second.end());
    }
    if (!buttons.empty())
    {
        buttons.insert(buttons.begin(), first.begin(), first.end());
    }
    return buttons;
}

bool Oracle::InTail(bool goalDone, bool lineOver)
{
    return goalDone && lineOver;
}

bool Oracle::NamedByTheKilled(StopKind kind, bool keepNamesWho, bool killed)
{
    return killed && (kind == StopKind::eMudokonKilled || (kind == StopKind::eKeepBroken && !keepNamesWho));
}

Verdict Oracle::NoStartVerdict(bool overBudget, bool anyReachedTheGoal)
{
    return overBudget ? Verdict::eOverBudget : (anyReachedTheGoal ? Verdict::eCantStay : Verdict::eNoWay);
}

StopKind Oracle::JudgeDriven(bool driven, bool seenControlled, bool released, bool alive, bool lineOver, bool lineEndsPossession)
{
    if (!driven || !seenControlled || released || alive)
    {
        return StopKind::eNone;
    }
    // (a line that is the end of the possession (a held chant) has the Slig die in its middle: the game blows it up 30 frames into the chant)
    return lineEndsPossession ? StopKind::eNone : StopKind::eDrivenDead;
}

s32 Oracle::FirstBrokenKeep(const std::vector<Keep>& keeps, std::vector<bool>& seenTrue)
{
    seenTrue.resize(keeps.size(), false);
    for (std::size_t i = 0; i < keeps.size(); i++)
    {
        if (!keeps[i].mHolds)
        {
            continue;
        }
        if (keeps[i].mHolds())
        {
            seenTrue[i] = true;
        }
        else if (seenTrue[i])
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

bool Oracle::MudokonsLost(bool sameScreen, s32 liveNow, s32 rescuedSince, s32 liveAtStart)
{
    return sameScreen && liveNow + rescuedSince < liveAtStart;
}

s32 Oracle::KilledBefore(s32 killedAtStart, s32 rescuedAtStart, bool cameIn, s32 accounts)
{
    return cameIn && accounts > 0 ? std::max(killedAtStart, accounts - rescuedAtStart) : killedAtStart;
}

bool Oracle::BittenByOneHeMinds(const std::vector<Guid>& minded, bool named, const Guid& by, s32 healthNow, s32 healthBefore, bool inTail)
{
    return named && !inTail && healthNow < healthBefore && std::find(minded.begin(), minded.end(), by) != minded.end();
}

StopKind Oracle::Judge(bool abeValid, bool abeDead, s32 healthNow, s32 healthAtStart, s32 killedNow, s32 killedAtStart, bool mindsMudokons)
{
    if (!abeValid || abeDead || healthNow <= 0)
    {
        return StopKind::eAbeDead;
    }
    // (on the way to the end of the game alone a sting or two is nothing: he lives)
    if (mindsMudokons && healthNow < healthAtStart)
    {
        return StopKind::eAbeHurt;
    }
    // (where nobody has to be saved a Mudokon killed ends no try: only what happens to him does)
    return mindsMudokons && killedNow > killedAtStart ? StopKind::eMudokonKilled : StopKind::eNone;
}

// Whether Abe stands in the cells of the goal (a range of them, or the one)
static bool InCells(const Goal& g, const AbeState& abe)
{
    if (g.mX2 > g.mX)
    {
        return abe.mX >= g.mX - abe.Grid2() / 2 && abe.mX <= g.mX2 + abe.Grid2() / 2;
    }
    return std::abs(abe.mX - g.mX) * 2 <= abe.Grid2();
}

static bool AtRest(const AbeState& abe, bool lineOver)
{
    return lineOver && abe.mMove == Move::eIdle;
}

// At rest, and on none of the floors the goal says he is not to be on
static bool AtRestOff(const Goal& g, const AbeState& abe, bool lineOver)
{
    if (!AtRest(abe, lineOver))
    {
        return false;
    }
    for (const Goal::Floor& f : g.mAvoid)
    {
        if (abe.mX >= f.mX1 - abe.Grid2() / 2 && abe.mX <= f.mX2 + abe.Grid2() / 2 && std::abs(abe.mY - f.mY) <= g.mAvoidYTol)
        {
            return false;
        }
    }
    return true;
}

static bool SwitchGoal(const Goal& g, const AbeState& abe, bool lineOver)
{
    if (SwitchStates_Get(static_cast<u16>(g.mSwitch)) == 0)
    {
        return false;
    }
    if (!g.mAndRest)
    {
        return true;
    }
    return AtRest(abe, lineOver) && (g.mYTol == 0 || (InCells(g, abe) && std::abs(abe.mY - g.mY) <= g.mYTol));
}

bool Oracle::GoalHolds(const AbeState& abe, bool lineOver) const
{
    const Goal& g = mAsk.mDone;
    switch (g.mKind)
    {
        case Goal::Kind::eLineEnd:
            return lineOver;
        case Goal::Kind::eSwitchSet:
            return SwitchGoal(g, abe, lineOver);
        case Goal::Kind::eAtRest:
            return AtRest(abe, lineOver) && std::abs(abe.mX - g.mX) * 2 <= abe.Grid2();
        case Goal::Kind::eAtRestAt:
            return AtRest(abe, lineOver) && InCells(g, abe) && std::abs(abe.mY - g.mY) <= g.mYTol;
        case Goal::Kind::eAtRestOff:
            return AtRestOff(g, abe, lineOver);
        case Goal::Kind::eFact:
            return g.mFact && g.mFact(lineOver);
        case Goal::Kind::eHanging:
            return lineOver && abe.mMove == Move::eHang && InCells(g, abe);
    }
    return false;
}

} // namespace Bot

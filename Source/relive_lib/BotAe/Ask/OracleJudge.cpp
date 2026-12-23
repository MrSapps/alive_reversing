#include "Oracle.hpp"
#include "../../SwitchStates.hpp"
#include <cstdlib>

namespace BotAe {

const char* Oracle::TypeName(ReliveTypes type)
{
    switch (type)
    {
        case ReliveTypes::eScrab: return "Scrab";
        case ReliveTypes::eSlig: return "Slig";
        case ReliveTypes::eSlog: return "Slog";
        case ReliveTypes::eFleech: return "Fleech";
        case ReliveTypes::eParamite: return "Paramite";
        case ReliveTypes::eFlyingSlig: return "FlyingSlig";
        case ReliveTypes::eGreeter: return "Greeter";
        case ReliveTypes::eGlukkon: return "Glukkon";
        case ReliveTypes::eMine: return "Mine";
        case ReliveTypes::eUXB: return "UXB";
        case ReliveTypes::eGrenade: return "Grenade";
        case ReliveTypes::eDrill: return "Drill";
        case ReliveTypes::eBat: return "Bat";
        case ReliveTypes::eMudokon: return "Mudokon";
        default: return "";
    }
}

bool Oracle::DangerousType(ReliveTypes type)
{
    return TypeName(type)[0] != '\0';
}

bool Oracle::Alike(const std::vector<Answer::Stop>& stops, s32 tries, s32 n)
{
    if (n <= 0 || tries != n || static_cast<s32>(stops.size()) != n)
    {
        return false;
    }
    for (const Answer::Stop& s : stops)
    {
        if (s.mKind != stops[0].mKind || s.mBy != stops[0].mBy || s.mPrim != stops[0].mPrim)
        {
            return false;
        }
    }
    return true;
}

StopKind Oracle::Judge(bool abeValid, bool abeDead, s32 healthNow, s32 healthAtStart, s32 killedNow, s32 killedAtStart)
{
    if (!abeValid || abeDead || healthNow <= 0)
    {
        return StopKind::eAbeDead;
    }
    if (healthNow < healthAtStart)
    {
        return StopKind::eAbeHurt;
    }
    return killedNow > killedAtStart ? StopKind::eMudokonKilled : StopKind::eNone;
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
        case Goal::Kind::eHanging:
            return lineOver && abe.mMove == Move::eHang && InCells(g, abe);
    }
    return false;
}

} // namespace BotAe

#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class SlogPenTask final : public Task
{
public:
    SlogPenTask(u32 mud, u32 portal)
        : mMud(mud)
        , mPortal(portal)
    {
    }
    ~SlogPenTask() override;
    std::string Name() const override
    {
        return "Lead Mudokon#" + std::to_string(mMud) + " past the Slog of its pen";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // Go to the cell (true: on the way, step set)
    bool GoTo(Bot& bot, s32 node, const std::string& lastFailed, TaskStep& step);
    // Set door i shut or open by its lever (true: under way, step set)
    bool SetDoor(Bot& bot, s32 i, bool shut, const std::string& lastFailed, TaskStep& step);
    // Take over the Slig of the portal's screen and burst it, from where he stands (true: under way, step set)
    bool BurstSlig(Bot& bot, TaskStep& step);
    // Hello and Follow me from where he stands, once the Sligs of the background aren't facing him
    TaskStep Call(Bot& bot);
    u32 mMud;
    u32 mPortal;
    bool mFound = false;
    Domain::SlogPen mPen;
    s32 mFrames = 0;
    s32 mMudX = 0;
    s32 mSlogX = 0;
    // The frames the Mudokon has stood where it is
    s32 mMudStill = 0;
    s32 mLastMudX = 0;
    // Waits for the Slog to come where it is wanted, for a Slig to turn, after a call
    s32 mWaits = 0;
    s32 mSaveWaits = 0;
    bool mLeverGo = false;
    s32 mZWaits = 0;
    s32 mCalls = 0;
    s32 mCallWait = 0;
    s32 mChants = 0;
    s32 mPossessChants = 0;
    s32 mPossessedFor = 0;
    s32 mGoes = 0;
    s32 mUses = 0;
    s32 mGoTo = -1;
    s32 mPhaseLogged = -1;
    // The Slig of the portal's screen seen gone, from the far cell
    bool mSligDone = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

} // namespace BotAe

#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

class GetRocksTask final : public Task
{
public:
    explicit GetRocksTask(u32 sack)
        : mSack(sack)
    {
    }
    ~GetRocksTask() override;
    std::string Name() const override
    {
        return "Get rocks #" + std::to_string(mSack);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE, saving them: a sack gives nothing while a rock or bone of his is out of his hands (RockSack::VUpdate:
    // gThrowableArray's count), for 600 frames at most (one out can stay out for good, World::mAeOutFor). Waited out
    // at the sack. Not a boom machine.
    // AO: the bird portal (index in the nav's features) to chant open before the sack is had, or -1: one on his screen
    // whose doves still wait, not open, which a claw there would zap the chant for once he holds what the sack gives
    // (GoToTask::ClawScattersThrowables), and which the plan crosses later (portalLater). He holds none yet and stands out
    // of its doves' reach. Rupture Farms' path 15: the boom machine on the ledge of 8757,694 over the portal of 8761, the
    // way back through it next.
    // (notOpen: any not open, its doves seen or not: just come onto its screen, they are not seen yet)
    static s32 PortalBeforeSack(const World& world, const NavGraph& nav, const AbeState& abe, bool portalLater, bool notOpen = false);
    static bool WaitsForWhatIsOut(bool isAe, bool saves, const World& world, const Entity& sack);
    // (AE, saving them) A bone or rock r lies on a floor a Slog is awake on (within 30 in y, 400 in x) that no slam door
    // shuts off from it: it is what he threw, which the Slog eats
    static bool SlogBy(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);

private:
    // A boom machine's button has been pressed with a Slig about: off its screen first
    bool mRetreat = false;
    // At a boom machine a Slig guards: in the shadow by it until the Slig turns its back, then out
    bool mPrimed = false;
    bool mHid = false;
    bool mGuardSeen = false;
    bool mGuardAway = false;
    s32 mHidFrames = 0;
    // Where that shadow is, to go back into once the button is pressed
    s32 mHideX = 0;
    // Out of it again for the grenade: whether he has left, and the watch on the Slig's back until he does
    bool mOut = false;
    bool mOutSeen = false;
    bool mOutAway = false;
    s32 mOutFrames = 0;
    s32 mRetreatX = 0;
    // The grenade is in hand and he has been sent into the nearest shadow
    bool mShade = false;
    u32 mSack;
    std::unique_ptr<GoToTask> mGo;
    s32 mJumps = 0;
    // (AO: frames waited at a meat sack for the meat out of his hands to be gone)
    s32 mOutWaits = 0;
    s32 mWaits = 0;
    s32 mPicks = 0;
    // Lying rocks that would not be picked up (where they lie): left be, and the sack jumped at instead
    std::vector<std::pair<s32, s32>> mUnpicked;
    // The way the jump through the sack went, and on and off a Slog's floor after it
    bool mJumpLeft = false;
    bool mEscape = false;
    s32 mSlogWaits = 0;
    // (AO) the chants at a bird portal before the sack (PortalBeforeSack)
    s32 mPortalChants = 0;
    s32 mPortalStandWaits = 0;
    // Meat with a Paramite on the sack's level: what the first sack drops is left for it, and the meat to keep
    // is had from another sack of that level while it eats (mBaitX: the first sack)
    bool mBaited = false;
    s32 mBaitX = 0;
    // AO: a boom machine on the screen of a Slig awake that sees him anywhere there (AoGuard): the cell off that screen
    // he goes in from at a sneak and back out to (-1: none)
    s32 AoGuard(const Bot& bot, const Entity& sack, s32 under) const;
    s32 mAoOut = 0;
};

} // namespace BotAe

#pragma once
#include "../TaskBase.hpp"
#include "../Items/GetRocks.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "../Slogs/FeedSlogs.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them: a blind Mudokon penned in with a Slog on a floor cut by four slam doors (Domain::FindSlogPen; FeeCo's
// Secret 21). The Slog follows Abe along the floor above, and goes for a Mudokon that is listening to him; one that has
// lost him (he has gone to another screen) it leaves alone, and that one still makes for an open portal in its reach.
// The foot switches flip the doors under whoever steps on them, the Slog too. Worked out by hand (build-bot/fee/s21):
//  1. the Slog under the cell he calls from, between the second and third doors; the second shut behind it, the third
//     and fourth shut; the Slig of the portal's screen taken over and burst (he chants for the portal there)
//  2. called from there, the Mudokon walks to the second door (its steps open the far two)
//  3. from the far cell (the last door's lever): the Slog follows, through to the last stretch, and its own steps open
//     the second door; the last door shut on it
//  4. called again, the Mudokon walks on past the second door to under him, near enough to the portal
//  5. from the far cell, the last door open, the chant: the Mudokon, no longer listening, goes through by itself.
// AE, saving them, the Brewery: the blind Mudokons gathered at a cell, led together down over the floors of Slogs under it
// to their portal (Domain's BlindSlogEscorts). A floor at a time: on the ledge (or lift) over it with them, a bone thrown to
// the far end of the Slogs' pen, "all o' ya" and "follow me", more bones while they walk, "wait" on the lift out, down to
// the ring and its slam door shut on the Slogs, and down the lift with them. Between the floors and after the last, led
// as one is (RescueTask, all of them hearing). Zulag 7: "Slog floors: blind ones to the right edge of the lift, Abe on the
// left edge, All o' ya + Follow me, throw a bone down, drop, swivel, throw another bone right, they walk to the left lift,
// pull the ring as the Slog goes for the 2nd bone (slam door traps it)".
class BlindEscortTask final : public Task
{
public:
    BlindEscortTask(u32 portal, s32 stage, std::vector<u32> muds)
        : mPortal(portal)
        , mStage(stage)
        , mMuds(std::move(muds))
    {
    }
    ~BlindEscortTask() override;
    // The drop to the Slogs' floor refused for the moment (a Slog by where he lands): waited for and asked again, 30 frames
    // a time, 40 times (1200 frames), before the lead is given up with the Mudokons following
    static bool DropIsRetried(s32 retries)
    {
        return retries < 40;
    }
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " blind Mudokons over the Slogs' floors to BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Blind Mudokons over the Slogs' floor: deaf is set when one of them has not been spoken to (not listening, state/100 != 4),
    // ready stays true while all of them listen, stand still and face dir (< 0: left)
    static void ListenFacing(const std::vector<const Entity*>& muds, s32 dir, bool& deaf, bool& ready);

private:
    // The next floor of Slogs on their way: the fall onto it, where the first of them is to stop on it (the far cell of the
    // lift out, else where they leave it), the edge they leave it by, its slam door, the ring that shuts it, its Slog's pen
    struct Crossing final
    {
        s32 mFall = -1;
        s32 mFloorY = 0;
        s32 mDir = 0;
        s32 mStop = -1;
        s32 mExit = -1;
        s32 mDoorX = 0;
        s32 mDoorSwitch = 0;
        bool mDoorStartClosed = false;
        u32 mRing = 0;
        u32 mSlog = 0;
        s32 mPenX1 = 0;
        s32 mPenX2 = 0;
        // The lift out is not at the floor: they stop short of its shaft, and are led onto it after (RescueTask)
        bool mLeadOff = false;
        // The floors of Slogs from this one on
        s32 mFloors = 0;
    };
    // False with why empty: no floor of Slogs left on the way
    bool FindCrossing(Bot& bot, const Entity& lead, Crossing& c, std::string& why) const;
    // A bone onto the far end of the pen from where he stands (false: none to be thrown, step set)
    bool Feed(Bot& bot, TaskStep& step);
    u32 mPortal;
    s32 mStage;
    std::vector<u32> mMuds;
    s32 mPhase = 0;
    Crossing mCross;
    std::unique_ptr<RescueTask> mLead;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<FeedSlogsTask> mFeed;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GetRocksTask> mRocks;
    s32 mKilledAtStart = -1;
    s32 mWaits = 0;
    s32 mBones = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    bool mWaitSaid = false;
    s32 mCrossings = 0;
    s32 mLegs = 0;
    s32 mLiftUps = 0;
    s32 mFloorsLeft = 0;
    s32 mTopUps = 0;
    u32 mSack = 0;
    // (Zulag 7, three or more: all o' yas said and frames waited for all of them to listen, facing their way, case 6)
    s32 mFaceHellos = 0;
    bool mBoneFirst = false;
    s32 mFaceWaits = 0;
    // (Zulag 7: frames waited on the ledge for the pen's Slog to be at its bone before the drop, case 18)
    s32 mDropWaits = 0;
    // (AE, saving them: the drop onto the Slogs' floor refused for the moment, waited for and asked again, case 15)
    s32 mDropRetries = 0;
    s32 mDropRetryWait = 0;
    bool mDropReThrown = false;
    // (told to follow: no save is taken from here to the task's end)
    bool mFollowing = false;
};

} // namespace BotAe

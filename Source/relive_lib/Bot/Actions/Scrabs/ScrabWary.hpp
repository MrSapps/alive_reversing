#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// A way that leads over the floor of a Scrab that waits before it strikes (its attack delay), by a player's
// rule: from somewhere it can't see him (a ledge, a platform) he waits until it is so far off that he is down,
// done and out of its sight again before it could be at him, and only then goes. The floor is crossed a stint at
// a time, from one such place to the next. With an entity, that is used on the way and the nearest safe place
// made for.
class ScrabWaryTask final : public Task
{
    friend struct BotTestAccess;

public:
    // The word and the go of a floor that is not a short beat: the Scrabanian Temple's path 6's. Measured on two floors only: stints of under 100 frames, or a
    // best moment leaving less than twice the frames on the floor; the path 8's long floor (120 frames, best 612 or -75) is not it
    static bool LongFloorGo(bool tight, s32 frames, s32 atBest)
    {
        return !tight && (frames < 100 || (atBest >= 0 && atBest < 2 * frames));
    }
    static s32 FallInsteadOfHop(const NavGraph& nav, const std::vector<s32>& path, const std::vector<char>& hot);
    // Why it fails when a Scrab has given no moment for a long while and nothing else has been tried yet
    static constexpr const char* kNoMoment = "no moment the Scrab leaves for a while";
    ScrabWaryTask(std::string name, s32 goal, u32 entity, s32 value)
        : mName(std::move(name))
        , mGoal(goal)
        , mEntity(entity)
        , mValue(value)
    {
    }
    ~ScrabWaryTask() override;
    void SetSay(u32 mud)
    {
        mSayMud = mud;
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether the way from where Abe is to a cell (or, with an entity, to where that is used from) is one for
    // this task: he is out of the Scrabs' sight now, the way leads over such a floor, and its first stint can be
    // done in the time the Scrab gives when it is at the far end of its beat
    // note: what was found, for the log
    // (chased: a crossing that is the only way on with something after him; Fleeches awake don't rule it out)
    // The cells a loose Scrab can get at him on. waitingOnly: only those of Scrabs that wait before they strike.
    static std::vector<char> Hot(const Bot& bot, bool waitingOnly = false);
    static bool BansPortalEdge(bool isAe, EdgeKind kind, s32 destX, s32 targetX);
    static bool BeatAllowsGoAnyway(bool beatDecides, s32 waits, s32 goAnywayAfter);
    static bool HurryOnTheFloor(bool isAe, bool going, s32 wentAt);
    static s32 FloorEnd(const NavGraph& nav, const NavNode& land, const std::vector<char>& hot, s32 dir);
    // (whether a chant can open this portal from where he stands: its doves are there (an idle portal seen) and he is out of their reach. Gone, no chant opens it
    // and he stands there for ever: Stock Yards 6's ledge, 600 frames of chant at the portal at 1341)
    static bool ChantOpens(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe, bool half);
    // (the frames from the go to the stint's first place, the landing: the hoist down's turn and fall, measured 7)
    static const s32 kRaceDrop = 7;
    static const s32 kWordLead = 70;
    static s32 FramesToGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32 maxFrames);
    static bool RaceGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32* gapAtLanding = nullptr);
    // (the lure is offered when the stint is along a floor of several screens, a Scrab of it is known but not seen, and he stands on a ledge off that floor to come back to)
    static bool WantsLure(s32 screenChanges, s32 framesOnFloor, bool scrabSeen, bool scrabKnown, bool onALedge, s32 lureState);
    static bool Patrols(s32 motion);
    static bool StaysOnTheFloor(bool curOnIt, bool targetOnIt, bool endsInAPortalOnIt);
    static bool LeavesTheFloorOfATarget(bool targetOnItAndHeComesOntoIt, bool fromOnIt, bool toOnIt, bool byAPortal);
    // The floors the race and the lure are for: two gaps between screens at least and more frames on it than a Scrab's walk to its end and back is (Stock Yards 6's
    // lower floor: 311 to 600 frames over four screens), not a temple's floor of 46 to 108, which the walk rules time
    static constexpr s32 kLongFloorScreens = 2;
    static constexpr s32 kLongFloorFrames = 250;
    static bool UsesChase(s32 screenChanges, s32 framesOnFloor, bool scrabSeenOnHisScreen);
    static bool ShortBeat(s32 floorLength, s32 frames);
    // Where the way leads along the floor he lands on (the last place on it), not where the whole way ends: a portal's far side is another screen
    static s32 GoalOnFloor(const NavGraph& nav, const std::vector<s32>& path, const NavNode& land, s32 target);
    static bool GoMoment(const Bot& bot, const NavEdge& first, const std::vector<char>& hot, s32 goalX, std::string* note, s32 window = 22, s32 low = 0, bool turning = false);
    static bool Wanted(const Bot& bot, s32 goal, u32 entity, std::string* note = nullptr, bool chased = false);

private:
    static s32 GoAnywayAfter(const Bot& bot);
    // AO: a Scrab that walks its beat over the whole floor ahead of him gives no moment: it is teased over to his side first.
    // Hung from the ledge over its floor it sees him and runs at him; pulled up as it runs, it walks on under him and from then
    // on keeps to the floor behind him. The guide: "Drop and hang from the left edge to tease the Scrab then pull up as he
    // charges under you." (Scrabanian Temple's path 8, Secret C; the Stock Yards' path 6 is the same.) Read from the Scrab as
    // it is seen: where it is, whether it runs or is in the air.
    // 0 not begun, 1 down onto the hoist until hung, 2 hung until it runs, 3 pulling up, -1 not again (it did not work, or done)
    s32 mTease = 0;
    s32 mTeases = 0;
    bool mTeaseFace = false;
    s32 mTeaseTries = 0;
    u32 mTeaseFrom = 0;
    u32 mTeaseRunAt = 0;
    s32 mTeaseY = 0;
    u32 mTeaseId = 0;
    bool mTeaseHalf = false;
    // Whether the tease has a step to take now (out), and what is wanted of it
    bool TeaseStep(Bot& bot, TaskStep& out);
    // The Mudokon led over its floor: told "follow me" late, just before the go (see Next)
    u32 mSayMud = 0;
    bool mSaidFollow = false;
    s32 mSaidAt = 0;
    s32 mFollowSeenAt = -1;
    bool mBeatDecides = false;
    bool mChaseDecides = false;
    bool mWordNow = false;
    // AO: the lure of a Scrab that is not seen from the ledge (Stock Yards 6's lower floor of five screens, its Scrab loaded only on the camera it is on): 0 not
    // begun, 1 out along the floor to the first cell of its camera, 2 back to the ledge (the Scrab seen on his screen: it comes after him), 3 done
    s32 mLure = 0;
    s32 mLureRefuge = -1;
    s32 mLureEntry = -1;
    u32 mLureScrab = 0;
    s32 mChaseLoggedAt = -1000;
    std::unique_ptr<Task> mSay;
    // AO: his own bird portal on a floor a Scrab may be drawn onto is chanted open first (a Scrab within 75 of an idle portal scares its
    // doves for good; one that is open stays open): from where he is, out of the doves' reach. True with a step to take.
    bool OpenPortalStep(Bot& bot, const std::vector<char>& hot, TaskStep& out);
    s32 mPortalChants = 0;
    // Whether the Scrab behind him is where it leaves him the head start to go (its place against the end of its floor), for the stint's first edge
    // (when a way over its floor was last found)
    s32 mFoundAt = -1;
    struct Stint final
    {
        // The edges of the way from where he is: mFirst is the first onto the Scrab's floor (-1: none on the way)
        std::vector<s32> mPath;
        s32 mFirst = -1;
        // The cell where he is out of its sight again, or -1 when the stint ends at the thing to use
        s32 mExit = -1;
        // Where he is on that floor and how many frames in, and the frames in all
        std::vector<std::pair<s32, s32>> mAt;
        s32 mFrames = 0;
        bool mFound = false;
        // After the thing is used: the place out of its sight to make for (the one that leaves most time)
        s32 mRetreat = -1;
        // The cell it ends at, and for a lock the side it is slapped from (0: as it comes)
        s32 mTarget = -1;
        s32 mSide = 0;
        s32 mSpare = 0;
        // The edges of the stint, on to where he is out of sight again: the way that was timed
        std::set<s32> mEdges;
        // The frames from setting out until it can see him: the turn, the jump, the drop
        s32 mLead = 0;
        // The thing is used from a trap door that it opens: the cell on the Scrab's floor he comes down on (-1: no)
        s32 mDrop = -1;
        // The first cell of the Scrab's floor he is on (or drops past, into a well in it)
        s32 mOnto = -1;
        // AO: a hop off a ledge's end with floor behind it for a run-up is a running jump with the run held through the landing (research/scrab_go_plan.md, section 6): the
        // cell it is begun from (the farthest of the ledge that gives the run-up), and the cell of the floor it comes down on, a cell past the hop's
        s32 mRunUp = -1;
        s32 mRunUpLand = -1;
    };
    // The run-up of a hop: from the take-off cell the cells of its ledge behind it, up to kRunUpCells; -1 when there is none, or where the running jump would come down in the mouth of a
    // well or on no cell of the floor. land gets the cell it comes down on
    static s32 RunUpOf(const NavGraph& nav, const NavEdge& hop, const std::vector<char>& hot, s32* land);
    static constexpr s32 kRunUpCells = 2;
    // The take-off cell of a hop that cell is the run-up of (cur itself when it is none)
    static s32 RunUpBase(const NavGraph& nav, s32 cur, const std::vector<char>& hot);
    // The cells the way goes on at a run past the landing of the running jump, and the least that takes (a run stops within three)
    static s32 RunOnAfter(const NavGraph& nav, const std::vector<s32>& path, s32 land, bool left);
    static constexpr s32 kRunOnCells = 4;

    // best: as it would be with the Scrabs at the ends of their beats that suit best
    // face: the way he has to face to use the thing (-1 left, 1 right, 0 any)
    // drop: the cell he falls to when the thing is used (-1: he stays where he uses it)
    static Stint Plan(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const NavGraph::EdgeCost* all = nullptr);
    // One way, with some edges left out. Plan tries again without the stint of a way whose first stint can't be done
    // in time even at the best moment: the way with the least of the Scrab's floor may lead through its beat.
    static Stint PlanOnce(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const std::set<s32>& banned, const NavGraph::EdgeCost* allCost = nullptr);
    // The same for a cell or for an entity, which may have two sides to use it from: the one that leaves most time
    static Stint PlanFor(const Bot& bot, s32 cur, s32 goal, const Entity* entity, const std::vector<char>& hot, bool best);
    static std::vector<Domain::LooseScrab> Scrabs(const World& world, bool waitingOnly = false);
    // The frames to spare with the Scrabs where they are (negative: not enough), or with each put at the end
    // of its beat that suits best
    // note: where the Scrab is and where it is taken to be by then, for the log
    // beatKnown: whether every Scrab that counts has been seen to walk its beat from end to end
    static s32 Spare(const Bot& bot, const Stint& stint, const std::vector<char>& hot, bool best, std::string* note = nullptr, bool* beatKnown = nullptr);

    std::string mName;
    s32 mGoal;
    u32 mEntity;
    s32 mValue;
    bool mUsed = false;
    s32 mWaits = 0;
    // (the most to spare seen while waiting: gone for anyway only at a moment that near it)
    s32 mBestSpare = -100000;
    bool mSaidAnyway = false;
    bool mSaid = false;
    u32 mWentAt = 0;
    s32 mRetreat = -1;
    // AO: the Scrab under the ledge he waits on, as last looked at (its id, the frame, its motion), and the frame it was
    // first seen in its turn at the end of its beat there (0: not seen from its start)
    u32 mTurnScrab = 0;
    u32 mTurnLook = 0;
    s32 mTurnMotion = -1;
    u32 mTurnFrom = 0;
    // The bot it has told to keep to the stint's edges
    Bot* mKept = nullptr;
    // On the way to where a stint starts from, kept to the edges that are out of the Scrabs' sight
    bool mPrefix = false;
    s32 mPrefixFails = 0;
    s32 mDepth = 0;
    // The teleporter by the landing was gone for once (see Next)
    bool mTeleTried = false;
    s32 mTeleDrop = -1;
    s32 mTeleHeld = 0;
    s32 mTeleLand = -1;
    s32 mTeleOut = -1;
    std::set<s32> mTeleFirst;
    std::set<s32> mTeleOn;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
};

} // namespace Bot

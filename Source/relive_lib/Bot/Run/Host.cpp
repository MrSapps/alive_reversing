#include "Host.hpp"
#include "../Ask/GamePort.hpp"
#include "../World/LeadsOn.hpp"
#include "Owner.hpp"
#include "../World/WorldView.hpp"
#include "../Ask/Checkpoint.hpp"
#include "../World/GameView.hpp"
#include "../World/NavGraph.hpp"
#include "../World/World.hpp"
#include "../World/GameSide.hpp"
#include "../World/MoveProbe.hpp"
#include "../../BaseMap.hpp"
#include "../../StateHash.hpp"
#include "../../logger.hpp"
#include <algorithm>

namespace BotCore {

Host::Host() : mWorld(std::make_unique<Bot::World>()), mAbe(std::make_unique<Bot::AbeState>()) {}

Host::~Host() = default;

bool Host::ProfileOk(const std::string& text, std::string& error)
{
    Bot::Profile profile;
    return Bot::Profile::Parse(text, profile, error);
}

void Host::Start(const std::string& text)
{
    std::string error;
    Bot::Profile::Parse(text, mProfile, error);
    AllowAsking(!mProfile.mNoAsk);
    mRoute.Set(mProfile.mCoreIn, mOrder.TheRoute());
    mState = State::eRunning;
    mWhy.clear();
    mEnd.clear();
    mFilm.Clear();
    mOwner.reset();
    mPort.reset();
    mDoneLevel = -1;
    mDonePath = -1;
    Log("start profile " + mProfile.Text());
}

void Host::Stop()
{
    mState = State::eIdle;
    mOwner.reset();
    mPort.reset();
}

void Host::Log(const std::string& text)
{
    char head[96]; // packing: a line of the report
    snprintf(head, sizeof(head), "f=%u %d,%d ", mAbe->mFrame, mAbe->mX, mAbe->mY);
    mLog += head;
    mLog += text;
    mLog += "\n";
    LOG_INFO("[bot] %s%s", head, text.c_str());
}

// Thinking is free (as Bot::Turn): while the core has a question to put, the game does not take a turn; only a "can't ask now" waits for a frame.
void Host::TakeTurn(BaseMap& map, bool betweenFrames)
{
    mTurn++;
    if (mWayBack.Loading(map, betweenFrames))
    {
        return;
    }
    if (StepAsk(map, betweenFrames, nullptr))
    {
        // (a line played for real may take him to another path: the report says where he is, not where the line began)
        if (!Trying())
        {
            *mAbe = Bot::GameView::ReadAbe(map);
        }
        return;
    }
    static const u32 kMaxQuestionsATurn = 2000; // search: a bound against a core that asks for ever without a frame passing: past it is a FAULT
    for (u32 asked = 0; asked < kMaxQuestionsATurn; asked++)
    {
        if (TakeNewAnswer() && WasPlayed() && mOwner)
        {
            mWayBack.Keep(TakeWorldBefore(), mOwner->TheRunner().InHand(), mCellBefore);
        }
        if (mState != State::eRunning || !PlayPath(map) || !betweenFrames || !AskWaiting() || StepAsk(map, betweenFrames, nullptr))
        {
            return;
        }
    }
    End("FAULT: more than " + std::to_string(kMaxQuestionsATurn) + " asks without a frame passing (asks so far " + std::to_string(Asks()) + ")");
}

// The next path is another game to the owner, in the list or not: what was planned and learned in the last one ends at the door
void Host::LeavePath(BaseMap& map)
{
    if (mOwner && mAbe->mValid && (mOwnerLevel != mAbe->mLevel || mOwnerPath != mAbe->mPath))
    {
        Bot::GameView::ReadWorld(map, *mWorld);
        Log("[core] left " + Bot::GameView::LevelName(mOwnerLevel) + " " + std::to_string(mOwnerPath) + ": " + Report(*mOwner));
        if (mOwnerLevel == mAbe->mLevel && mHubDoors.StillWant(*mPort) && mRoute.Again())
        {
            Log("[core] a door of the hub still wants something of path " + std::to_string(mOwnerPath) + ": there again");
        }
        mRoundAbout.Left(mOwnerPath);
        mWayBack.Clear();
        mMaps.OpenAgain(mOwnerLevel, mOwnerPath);
        mCellBefore = -1;
        mOwner.reset();
        mPort.reset();
    }
}

std::string Host::Report(const Owner& owner) const
{
    return owner.Report(mWorld->mRescued, mWorld->mKilled) + " | traps left again " + std::to_string(mWayBack.Taken());
}

// A path of the list begins: its owner, what is wanted there and what there is
void Host::EnterPath(BaseMap& map, const WorldView& view, const Route::Stop& onTheRoute)
{
    const std::string level = Bot::GameView::LevelName(mAbe->mLevel);
    const Route::Stop stop = mRoundAbout.Begins(map, view.Map(), level, onTheRoute, mRoute, [this](const std::string& text) { Log(text); }) ? mRoute.In(level, mAbe->mPath) : onTheRoute;
    mPort = std::make_unique<GamePort>(*this, [this](const std::string& text) { Log(text); }, *mWorld, mTurn, map, view.Map());
    mOwner = std::make_unique<Owner>(*mPort);
    mOwnerLevel = mAbe->mLevel;
    mOwnerPath = mAbe->mPath;
    std::vector<Order::Wish> wishes = mOrder.For(level + "/" + std::to_string(mAbe->mPath), Saves());
    const Order::Wish round = mRoundAbout.WantedIn(mAbe->mPath);
    wishes.insert(wishes.end(), round.mText.empty() ? 0 : 1, round);
    // (the last path of the route: nothing comes after it, or what is named is nowhere any way out leads to)
    const bool last = stop.mNextLevel.empty() ? stop.mNextPath < 0 : Maps::LevelOfAWayOut(view.Map(), stop.mNextLevel) < 0;
    for (const Order::Wish& wish : mHubDoors.WantedHere(map, view, last ? Bot::GameSide::Now().SwitchOfTheEnd() : -1))
    {
        const bool there = std::any_of(wishes.begin(), wishes.end(), [&wish](const Order::Wish& w) { return w.mGoal == wish.mGoal; });
        wishes.insert(wishes.end(), there ? 0 : 1, wish);
    }
    mOwner->SetOrder(wishes);
    mOwner->Owe(mWayBack.Begin(map, view, *mPort));
    mOwner->Enter(view, stop.mNextLevel.empty() ? -1 : Maps::LevelOfAWayOut(view.Map(), stop.mNextLevel), stop.mNextPath, Saves(), stop.mOnlyMud,
                  [&](const std::vector<s32>& exits) { return mRoundAbout.Exits(mAbe->mPath, LeadsOn::Sorted(map, view.Map(), exits, stop)); });
    mOwner->SetOnlyRiddenBeyond(LeadsOn::OnlyRiddenBeyond(map, view.Map(), LeadsOn::ExitsTo(view.Map(), stop.mNextLevel.empty() ? -1 : Maps::LevelOfAWayOut(view.Map(), stop.mNextLevel), stop.mNextPath), stop));
    // (two games that come in with the same world are one game from here on)
    Log("[core] in " + level + " " + std::to_string(mAbe->mPath) + " | world " + std::to_string(StateHash::Compute(map, false).mTotalNoAnimOrder) + " | he is " + Bot::MoveName(mAbe->mMove) + (mAbe->mThrough == Bot::Through::eDoor ? " in a door" : "") + " | carries " + std::to_string(view.Carried()));
    for (const Bot::Entity& e : mWorld->mEntities)
    {
        Log("[core] thing " + std::string(Bot::EntityKindName(e.mKind)) + "#" + std::to_string(e.mId) + " at " + std::to_string(e.CentreX()) + "," + std::to_string(e.mY2) + (e.mSwitch > 1 ? " switch " + std::to_string(e.mSwitch) : ""));
    }
}

// While the profile lists the path, the core plays it
bool Host::PlayPath(BaseMap& map)
{
    *mAbe = Bot::GameView::ReadAbe(map);
    LeavePath(map);
    const Bot::AbeState& abe = *mAbe;
    const Route::Stop stop = abe.mValid && !abe.mTransition && (mOwner || Bot::Checkpoint::TheDeadAreGone()) ? mRoute.In(Bot::GameView::LevelName(abe.mLevel), abe.mPath) : Route::Stop(); // (entered when nothing dead waits to go: the world at the door is saved as it is)
    if (!stop.mPlays || (mDoneLevel == abe.mLevel && mDonePath == abe.mPath))
    {
        return mOwner != nullptr;
    }
    Bot::GameView::ReadWorld(map, *mWorld);
    Bot::NavGraph& nav = mMaps.Of(map, abe.mLevel, abe.mPath, Saves(), [this](const std::string& text) { Log(text); });
    const WorldView view(*mWorld, abe, nav);
    mOwner ? void() : EnterPath(map, view, stop);
    if (IsOver(map, view))
    {
        return false;
    }
    mPort->Turn(map, nav);
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0 && here != mCellBefore)
    {
        mWayBack.Note(view, mCellBefore, here, mOwner->TheRunner().InHand(), [this]() { return mWayBack.KeepsALine() ? mWayBack.TakeLine() : TakeWorldBefore(); });
        mCellBefore = here;
    }
    mBeasts.TakeNews() ? mOwner->ForgetNoLines() : void();
    BotCore::Turn turn = mSurvey.Step(view, *mPort, mOwner->TheRunner().AtBoundary()) || mBeasts.Step(view, *mPort, mOwner->TheRunner().AtBoundary()) ? BotCore::Turn::eAsking : mOwner->Step(view); // (the rails are asked about first)
    if (abe.mGameEnds && turn != BotCore::Turn::eDone)
    {
        Log("[core] the game ends: what was still wanted here is wanted no more");
        turn = BotCore::Turn::eDone;
    }
    switch (turn)
    {
        case BotCore::Turn::eDone:
            Log("[core] done: " + Report(*mOwner));
            mEnd = "core f=" + std::to_string(abe.mFrame) + " " + Report(*mOwner);
            mDoneLevel = mOwnerLevel;
            mDonePath = mOwnerPath;
            mOwner.reset();
            mState = State::eDone;
            return false;
        case BotCore::Turn::eStuck:
            Log("[core] stuck: " + mOwner->TheRunner().Why() + " | " + Report(*mOwner));
            mTellStuck ? mTellStuck(map) : void();
            if (std::string passage; mWayBack.GoBack(map, nav, mOwner->StoppedBy(view), mOwner->StoppedBy(view, true), passage))
            {
                Log("[core] a trap: back to before he took the " + passage);
                PutBack();
                return false;
            }
            mWhy = "core: " + mOwner->TheRunner().Why();
            mState = State::eStuck;
            mOwner.reset();
            return true;
        default:
            return true;
    }
}

bool Host::OracleTrying() { return Trying(); }

IBotDriver::State Host::GetState() { return mState; }

std::string Host::Why()
{
    return mWhy;
}

std::string Host::Report()
{
    const char* state = mState == State::eDone ? "done" : mState == State::eStuck ? "stuck" : mState == State::eRunning ? "running" : "idle";
    std::string out = "bot f=" + std::to_string(mAbe->mFrame) + " " + Bot::GameView::LevelName(mAbe->mLevel) + "/" + std::to_string(mAbe->mPath) + "/" + std::to_string(mAbe->mCamera) +
                      " profile=" + mProfile.Text() + " state=" + state + (Trying() ? " in_a_try" : "") + " rescued=" + std::to_string(mWorld->mRescued) + " killed=" + std::to_string(mWorld->mKilled) + "\n";
    if (!mEnd.empty())
    {
        out += mEnd + "\n";
    }
    if (!mWhy.empty())
    {
        out += "why " + mWhy + "\n";
    }
    return out;
}

std::string Host::ReportWithOracle()
{
    return Report() + ReportLine() + "\n";
}

const std::string& Host::LogText()
{
    return mLog;
}

s32 Host::Restores()
{
    return AskDesk::Restores();
}

IBotDriver::AbeNow Host::Abe()
{
    AbeNow now;
    now.mX = mAbe->mX;
    now.mY = mAbe->mY;
    now.mFrame = mAbe->mFrame;
    now.mMove = Bot::MoveName(mAbe->mMove);
    return now;
}

bool Host::NavDump(BaseMap& map, bool saves, std::string& text)
{
    text = mMaps.Of(map, static_cast<s32>(map.mCurrentLevel), map.mCurrentPath, saves, [this](const std::string& line) { Log(line); }).Text();
    return true;
}

bool Host::ProbeMoves(BaseMap& map, bool betweenFrames, std::string& text)
{
    if (!mProbe)
    {
        mProbe = std::make_unique<Bot::MoveProbe>(Maps::Reckoned(map));
    }
    if (mProbe->Step(map, betweenFrames))
    {
        return false;
    }
    text = mProbe->Text();
    mProbe.reset();
    return true;
}

bool Host::OracleClean(bool pass, std::string& why)
{
    return Clean(pass, why);
}
IBotDriver::AskStatus Host::Ask(BaseMap&, bool, const std::vector<std::string>&, const std::string&, const std::function<std::string(const std::string&)>&, s32&, std::string&, std::string& error)
{
    error = "bot_ask needs the old bot (RELIVE_BOT_OLD=ON)";
    return AskStatus::eFailed;
}

} // namespace BotCore

std::unique_ptr<IBotDriver> IBotDriver::MakeAo()
{
    return std::make_unique<BotCore::Host>();
}

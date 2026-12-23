#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "RingMud.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace Bot {

RingMudTask::~RingMudTask() = default;

bool RingMudTask::BeginsCode(s32& clearRun, s32 clear, s32 need)
{
    clearRun = clear > need ? clearRun + 1 : 0;
    return clearRun >= kSteadyCalls;
}

TaskStep RingMudTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* mud = world.Find(mMud);
    // (the lift kind walks off once it has brought the lift down: its code said, that is done)
    if ((!mud || mud->mGone) && mSaid)
    {
        return TaskStep::Done();
    }
    if (!mud || mud->mGone)
    {
        return TaskStep::Failed("the Mudokon isn't there");
    }
    // (done once he has the ring, or it has taken the code and gone back to waiting: its lever is pulled)
    if (mud->mInputs[0] == 1 && world.mRing)
    {
        return TaskStep::Done();
    }
    // A mine going round where he talks to it: it hears him anywhere on its screen (Mudokon::Brain_2_SingSequenceIdle
    // listens to what he says, not where from; he only has to face its way), so he talks from where he is and keeps out
    // of the mine's way, running to where it is longest in coming as it comes. (Scrabania's path 9, a room the mine's
    // track fills: "Keep moving to avoid the unpredictable mine and say "Hello" to the Mudokon until he offers a song
    // for you to sing.")
    const NavGraph& nav = bot.Nav();
    const BombCycle& bombs = bot.GetBombCycle();
    const s32 here = bot.AbeNode();
    const bool dodging = bombs.Any() && here >= 0 && nav.Nodes()[here].mHalf == nav.Nodes()[mAt].mHalf && nav.CameraOf(nav.Nodes()[here].mX, nav.Nodes()[here].mY - 5) == nav.CameraOf(mud->CentreX(), mud->mY2 - 5);
    if (dodging)
    {
        if (mRefuge >= 0 && here != mRefuge)
        {
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mRefuge].mX, mRefugeRolled ? Gait::eRoll : Gait::eRun));
        }
        mRefuge = -1;
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        const s32 clearHere = GoToTask::MinesClearFor(nav, bombs, here, 0, 45);
        if (clearHere <= 45)
        {
            s32 clear = 0;
            bool rolled = false;
            const s32 refuge = GoToTask::MineRefuge(nav, bombs, here, clearHere + 1, &clear, &rolled);
            if (refuge >= 0)
            {
                bot.Log("a mine comes: off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + (rolled ? " at a roll" : "") + ", clear for " + std::to_string(clear) + " frames there");
                mRefuge = refuge;
                mRefugeRolled = rolled;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[refuge].mX, rolled ? Gait::eRoll : Gait::eRun));
            }
        }
    }
    if (bot.AbeNode() != mAt && !dodging)
    {
        if (!mGo)
        {
            mGo = GoToNode(mAt);
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        if (bot.AbeNode() != mAt)
        {
            return TaskStep::Failed("not at the cell beside the Mudokon");
        }
    }
    const World::ListenerAt* live = nullptr;
    for (const World::ListenerAt& at : world.mListeners)
    {
        // (the lift kind walks in off its TLV first, Mudokon::Brain_0_ComingIn: Paramonia's path 2, from 302 to 365)
        if (at.mHalf == mud->mHalf && std::abs(at.mX - mud->CentreX()) <= (mud->mInputs[0] == 2 ? 100 : 40) && std::abs(at.mY - mud->mY2) <= 40)
        {
            live = &at;
        }
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (facing it: some want that, Mudokon's field_198_abe_must_face_mud, which is facing the other way from it)
    const bool faceLeft = live ? !live->mFacingLeft : mud->CentreX() < abe.mX;
    if (abe.mFacingLeft != faceLeft)
    {
        return TaskStep::Do(Prim::Face(faceLeft));
    }
    // (it gave up on what he said, or he got out of the mine's way before it was all said: from its hello again, the code
    // from the start. Left said, the hello it wanted was given and the code it listened for then never was, till the
    // task gave up 1,500 waits on: Scrabania's path 9, "the Mudokon didn't take the code" again and again.)
    if (live && live->mWantsHello)
    {
        mSay.clear();
        mSaid = false;
        mSaying = false;
        mClearRun = 0;
    }
    if (!mSay.empty())
    {
        // (a word keeps him where he is some 19 frames, and once he has begun it hears no more than 60 frames between two
        // (Mudokon::Brain_3_SingSequenceSing, Brain_4_SingSequencePassword): the code is said all at once, begun only where
        // the mine leaves time for all of it and for getting out of its way after. Until he begins, it waits for him as long
        // as it takes, so he keeps out of the mine's way till then: to where that time is, or waiting where he is till it
        // is there. Scrabania's path 9: begun a word at a time, the mine came in the middle of the code, he got out of its
        // way, and the Mudokon, with half a code, gave up on it, again and again for 30,000 frames.)
        static const s32 kWordFrames = 19;
        static const s32 kWordMargin = 60;
        const s32 need = static_cast<s32>(mSay.size()) * kWordFrames + kWordMargin;
        const s32 codeClear = dodging && !mSaying ? GoToTask::MinesClearFor(nav, bombs, here, 0, need) : need + 1;
        // (enough time here, not yet for kSteadyCalls running: waited for where he is)
        if (dodging && !mSaying && !BeginsCode(mClearRun, codeClear, need) && codeClear > need)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (dodging && !mSaying && codeClear <= need)
        {
            s32 clear = 0;
            bool rolled = false;
            const s32 refuge = GoToTask::MineRefuge(nav, bombs, here, need + 1, &clear, &rolled);
            if (refuge >= 0)
            {
                bot.Log("off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + (rolled ? " at a roll" : "") + " to say the code, clear of the mine for " + std::to_string(clear) + " frames there");
                mRefuge = refuge;
                mRefugeRolled = rolled;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[refuge].mX, rolled ? Gait::eRoll : Gait::eRun));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mSaying = true;
        const u32 word = mSay.front();
        mSay.erase(mSay.begin());
        return TaskStep::Do(Prim::Wait(3, word));
    }
    if (++mWaits > 1500)
    {
        return TaskStep::Failed("the Mudokon didn't take the code");
    }
    if (live && live->mWantsHello && mHellos < 4 && mWaits - mHelloAt > 60)
    {
        // (with a mine going round: from where it is clear long enough for all of it, the hello, its song back and his
        // code, some 50 frames and 19 a word, with time over; at once there if there is such a place, waiting where he
        // is till there is. Dodging between the words, the Mudokon gave up listening, Scrabania's path 9.)
        static const s32 kExchangeFrames = 50 + 4 * 19 + 30;
        if (dodging && GoToTask::MinesClearFor(nav, bombs, here, 0, kExchangeFrames) <= kExchangeFrames)
        {
            s32 clear = 0;
            bool rolled = false;
            const s32 refuge = GoToTask::MineRefuge(nav, bombs, here, kExchangeFrames + 1, &clear, &rolled);
            if (refuge >= 0)
            {
                bot.Log("off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + (rolled ? " at a roll" : "") + " to talk to the Mudokon, clear of the mine for " + std::to_string(clear) + " frames there");
                mRefuge = refuge;
                mRefugeRolled = rolled;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[refuge].mX, rolled ? Gait::eRoll : Gait::eRun));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mHellos++;
        mHelloAt = mWaits;
        return TaskStep::Do(Prim::Wait(3, bot.SpeakHello()));
    }
    if (live && live->mListens && !mSaid)
    {
        bot.Log("the Mudokon listens: its code, " + std::to_string(live->mSay.size()) + " words");
        mSay = live->mSay;
        mSaid = true;
        mSaying = false;
        mClearRun = 0;
        return Next(bot, lastFailed);
    }
    // (the lever kind: its code taken, it goes and pulls; done as soon as its switch is on, for what it sets going may
    // be on its way to him: Scrabania's path 2, the sentry's lever of 41 and the bombs it sends round over the lift)
    const s32 lever = mud->mInputs[0] == 0 ? Domain::RingMudLever(world, *mud) : 0;
    if (mSaid && lever > 1 && world.Switch(lever, true) != 0)
    {
        return TaskStep::Done();
    }
    if (mSaid && live && !live->mListens && mud->mInputs[0] != 1 && ++mAfter > 90)
    {
        return TaskStep::Done();
    }
    return TaskStep::Do(Prim::Wait(2));
}

} // namespace Bot

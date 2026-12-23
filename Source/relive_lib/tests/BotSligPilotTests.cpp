#include "BotTestsShared.hpp"
#include "BotCore/SligPilot.hpp"
#include "BotCore/SligBody.hpp"
#include "../AliveLibAO/Slig.hpp"

// The pilot of a Slig Abe holds, against bodies made by hand: what keys it presses for what the Slig does.

static Bot::AbeState Body(s32 x, AO::eSligMotions motion, bool left = false, s32 velX = 0)
{
    Bot::AbeState s;
    s.mValid = true;
    s.mX = x;
    s.mFacingLeft = left;
    s.mMotion = static_cast<s16>(motion);
    s.mVelXFp = velX;
    s.mMove = Bot::Move::eIdle;
    s.mHealthFp = FP_FromInteger(1).fpValue;
    return s;
}

TEST(BotSligPilot, StandingAwayFromTheCellItPressesTowardIt)
{
    auto drive = BotCore::SligPilot::MoveTo(1000, false);
    u32 bits = 0;
    drive->Start(Body(100, AO::eSligMotions::Motion_0_StandIdle));
    EXPECT_EQ(drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle), bits), Bot::PilotStatus::eRunning);
    EXPECT_EQ(bits & Bot::Btn::eRight, static_cast<u32>(Bot::Btn::eRight));
    drive->Step(Body(1000, AO::eSligMotions::Motion_0_StandIdle, true), bits);
    EXPECT_EQ(bits, 0u);
}

TEST(BotSligPilot, StandingOnTheCellItIsDone)
{
    auto drive = BotCore::SligPilot::MoveTo(1000, true);
    u32 bits = 0;
    drive->Start(Body(1000, AO::eSligMotions::Motion_0_StandIdle));
    EXPECT_EQ(drive->Step(Body(1000, AO::eSligMotions::Motion_0_StandIdle), bits), Bot::PilotStatus::eDone);
}

TEST(BotSligPilot, ARunningSligIsLetGoNearTheCell)
{
    auto drive = BotCore::SligPilot::MoveTo(2000, true);
    u32 bits = 0;
    drive->Start(Body(100, AO::eSligMotions::Motion_4_Running));
    drive->Step(Body(100, AO::eSligMotions::Motion_4_Running, false, 1000), bits);
    EXPECT_NE(bits & Bot::Btn::eRun, 0u);
    drive->Step(Body(1990, AO::eSligMotions::Motion_4_Running, false, 1000), bits);
    EXPECT_EQ(bits, 0u);
}

TEST(BotSligPilot, ADeadSligFailsTheStep)
{
    auto drive = BotCore::SligPilot::MoveTo(2000, true);
    u32 bits = 0;
    Bot::AbeState dead = Body(100, AO::eSligMotions::Motion_0_StandIdle);
    dead.mMove = Bot::Move::eDead;
    drive->Start(dead);
    EXPECT_EQ(drive->Step(dead, bits), Bot::PilotStatus::eFailed);
}

TEST(BotSligPilot, ASpeakWhatAnswersAPressThatHadNoUse)
{
    auto drive = BotCore::SligPilot::Press(Bot::Btn::eAction);
    u32 bits = 0;
    drive->Start(Body(100, AO::eSligMotions::Motion_0_StandIdle));
    drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle), bits);
    EXPECT_EQ(bits, static_cast<u32>(Bot::Btn::eAction));
    EXPECT_EQ(drive->Step(Body(100, AO::eSligMotions::Motion_30_SpeakWhat), bits), Bot::PilotStatus::eFailed);
}

TEST(BotSligPilot, APressIsDoneWhenWhatItStartedHasPlayedOut)
{
    auto drive = BotCore::SligPilot::Press(Bot::Btn::eThrow);
    u32 bits = 0;
    drive->Start(Body(100, AO::eSligMotions::Motion_0_StandIdle));
    drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle), bits);
    EXPECT_EQ(drive->Step(Body(100, AO::eSligMotions::Motion_6_Shoot), bits), Bot::PilotStatus::eRunning);
    EXPECT_EQ(drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle), bits), Bot::PilotStatus::eDone);
}

TEST(BotSligPilot, FacingTheOtherWayPressesTheDirectionUntilItFaces)
{
    auto drive = BotCore::SligPilot::Face(true);
    u32 bits = 0;
    drive->Start(Body(100, AO::eSligMotions::Motion_0_StandIdle));
    drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle), bits);
    EXPECT_EQ(bits, static_cast<u32>(Bot::Btn::eLeft));
    EXPECT_EQ(drive->Step(Body(100, AO::eSligMotions::Motion_0_StandIdle, true), bits), Bot::PilotStatus::eDone);
}

TEST(BotSligBody, TheMotionsAreClassedByTheGamesEnum)
{
    using D = BotCore::SligBody::Doing;
    EXPECT_EQ(BotCore::SligBody::DoingOf(AO::eSligMotions::Motion_0_StandIdle), D::eStanding);
    EXPECT_EQ(BotCore::SligBody::DoingOf(AO::eSligMotions::Motion_4_Running), D::eRunning);
    EXPECT_EQ(BotCore::SligBody::DoingOf(AO::eSligMotions::Motion_2_Walking), D::eWalking);
    EXPECT_EQ(BotCore::SligBody::DoingOf(AO::eSligMotions::Motion_6_Shoot), D::eShooting);
}

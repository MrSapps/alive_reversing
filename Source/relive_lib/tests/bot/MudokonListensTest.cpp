#include "../../Bot/Facts/MudokonListens.hpp"
#include <gtest/gtest.h>

namespace Bot {

TEST(MudokonListens, ItHearsHimWhenItLooksHisWayAndHeIsWithinTwoCellsOrItCanWalkNoNearer)
{
    EXPECT_TRUE(MudokonListens::Listens(true, 50, 25, false, false));
    EXPECT_FALSE(MudokonListens::Listens(true, 51, 25, false, false));
    EXPECT_TRUE(MudokonListens::Listens(true, 300, 25, true, false));
    EXPECT_TRUE(MudokonListens::Listens(true, 300, 25, false, true));
    EXPECT_FALSE(MudokonListens::Listens(false, 10, 25, true, true));
    // half scale: a cell is 13
    EXPECT_TRUE(MudokonListens::Listens(true, 26, 13, false, false));
    EXPECT_FALSE(MudokonListens::Listens(true, 27, 13, false, false));
}

TEST(MudokonListens, ItAnswersTheFrameAfterItsTimerWhichIsTwentyForAWordThirtyForAFartAndADrawForAComfort)
{
    EXPECT_EQ(MudokonListens::LeastFramesBeforeItAnswers(MudokonWord::eHello), 21);
    EXPECT_EQ(MudokonListens::MostFramesBeforeItAnswers(MudokonWord::eFollowMe), 21);
    EXPECT_EQ(MudokonListens::LeastFramesBeforeItAnswers(MudokonWord::eFart), 31);
    EXPECT_EQ(MudokonListens::LeastFramesBeforeItAnswers(MudokonWord::eComfort), 23);
    EXPECT_EQ(MudokonListens::MostFramesBeforeItAnswers(MudokonWord::eComfort), 31);
}

TEST(MudokonListens, ItGivesUpWaitingAfterAHundredAndFiftyIdleFramesExceptBetweenCameras)
{
    EXPECT_TRUE(MudokonListens::StillWaits(150, false));
    EXPECT_FALSE(MudokonListens::StillWaits(151, false));
    EXPECT_TRUE(MudokonListens::StillWaits(1000, true));
}

} // namespace Bot

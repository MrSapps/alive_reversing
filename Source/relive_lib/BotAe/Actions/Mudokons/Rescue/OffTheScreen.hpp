#pragma once

#include "Rescuing.hpp"

namespace BotAe {

// What the parts of GoOffTheScreenOutOfReachOfTheDoves hand on to each other.
struct RescueTask::OffTheScreen final
{
    Rescuing& mRe;

    const NavGraph* mG{};   // the nav graph (made by NoteWhereThePortalAndItsDovesAre)
    const World* mW{};   // the world (made by NoteWhereThePortalAndItsDovesAre)
    s32 mCam{};   // the portal's screen (made by NoteWhereThePortalAndItsDovesAre)
    s32 mLeft{};   // the portal's left edge (made by NoteWhereThePortalAndItsDovesAre)
    s32 mPy{};   // the portal's floor (made by NoteWhereThePortalAndItsDovesAre)
    s32 mScale{};   // 2 for a half-size portal (made by NoteWhereThePortalAndItsDovesAre)
    bool mHalf{};   // the portal is half size (made by NoteWhereThePortalAndItsDovesAre)
    s32 mFrom{};   // where Abe is (made by NoteWhereThePortalAndItsDovesAre)
    std::shared_ptr<std::vector<char>> mClean{};   // the cells off the screen to come back from (made by FindTheCellsOffTheScreenToComeBackFrom)
    s32 mCleanCount{};   // how many (made by FindTheCellsOffTheScreenToComeBackFrom)
};

} // namespace BotAe

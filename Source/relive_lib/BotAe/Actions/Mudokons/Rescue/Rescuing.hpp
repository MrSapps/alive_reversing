#pragma once

#include "../Rescue.hpp"
#include "Helpers.hpp"

namespace BotAe {

// What the rules of RescueTask::Next hand on to each other: made in the order of the rules, read only by the rules behind the one that makes it
// (Rescue/Rules.cpp has the order, and each rule says what it is for).
struct RescueTask::Rescuing final
{
    Bot& mBot;
    const std::string& mLastFailed;

    // What is looked at
    const World* mWorld{};   // the world as the bot sees it (made by FindTheMudokonAndItsPortal)
    const Entity* mMud{};   // the Mudokon to be rescued (made by FindTheMudokonAndItsPortal)
    const Entity* mPortal{};   // its bird portal (made by FindTheMudokonAndItsPortal)
    const AbeState* mAbe{};   // Abe (made by FindTheMudokonAndItsPortal)
    bool mBringing{};   // a lift is bringing them (made by NoteWhetherALiftIsBringingThem)
    bool mByXThere{};   // the Mudokon is brought along its own floor by his x (made by NoteWhetherTheyAreBroughtAlongTheirOwnFloorByHisX)
    TaskStep mStep{};   // the step of the way to the portal (made by TakeTheNextStepOfTheWay)
    s32 mCell{};   // the size of a cell of its floor (made by NoteTheSizeOfACell)
};

} // namespace BotAe

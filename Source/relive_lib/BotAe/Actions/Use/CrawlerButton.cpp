#include <cmath>
#include "../TaskBase.hpp"
#include "../Sligs/ClearSlig.hpp"
#include "CrawlerButton.hpp"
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

namespace BotAe {

CrawlerButtonTask::~CrawlerButtonTask() = default;

TaskStep CrawlerButtonTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const Entity* button = world.Find(mButton);
    if (!button)
    {
        return TaskStep::Failed("no such entity");
    }
    const SligAt* me = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed)
        {
            me = &s;
        }
    }
    const bool pressed = mPresses > 0 && world.Switch(button->mSwitch) != (mWas ? 1 : 0);
    if (me)
    {
        // It has its gun: the naked ones of its floor, and any that came by a gun before it, then burst
        s32 targetX = 0;
        bool target = mShot < 1500 && ClearSligTask::Target(world, *me, nullptr, targetX) && std::abs(targetX - me->mX) <= 380 && Domain::FloorOpen(nav.Input(), world, targetX, me->mX, me->mY, me->mHalf);
        for (const RockAt& crawler : world.mCrawlers)
        {
            if (!target && mShot < 1500 && crawler.mHalf == me->mHalf && std::abs(crawler.mY - me->mY) <= 20 && std::abs(crawler.mX - me->mX) <= 500 && std::abs(crawler.mX - me->mX) >= 30 && Domain::FloorOpen(nav.Input(), world, crawler.mX, me->mX, me->mY, me->mHalf))
            {
                target = true;
                targetX = crawler.mX;
            }
        }
        if (target)
        {
            mShot += 2;
            mQuiet = 0;
            const bool left = targetX < me->mX;
            return TaskStep::Do(Prim::Wait(2, me->mFacingLeft == left ? static_cast<u32>(Btn::eThrow) : static_cast<u32>(left ? Btn::eLeft : Btn::eRight)));
        }
        if ((mQuiet += 2) < 60)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }
    if (world.mCrawlerMine)
    {
        if (++mCrawled > 1500)
        {
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        s32 toX = button->CentreX();
        if (pressed)
        {
            // To a locker for guns of this floor, if the way to one is open now
            const Entity* locker = nullptr;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::ePantsLocker && e.mHalf == button->mHalf && std::abs(e.mY2 - button->mY2) <= 20 && Domain::FloorOpen(nav.Input(), world, e.CentreX(), world.mCrawlerX, world.mCrawlerY, e.mHalf) &&
                    (!locker || std::abs(e.CentreX() - world.mCrawlerX) < std::abs(locker->CentreX() - world.mCrawlerX)))
                {
                    locker = &e;
                }
            }
            if (!locker || mPresses > 8)
            {
                return TaskStep::Do(Prim::Wait(20, Btn::eChant));
            }
            toX = locker->CentreX();
        }
        // (what it was told to do last, done with)
        if (mPressWait > 0)
        {
            mPressWait -= 2;
            return TaskStep::Do(Prim::Wait(2));
        }
        const s32 dx = toX - world.mCrawlerX;
        // (it goes a cell at a time, and on into the next if a way is held as it comes to the end of one: let go
        // half a cell before)
        if (std::abs(dx) > 14)
        {
            mMoved = true;
            return TaskStep::Do(Prim::Wait(2, dx < 0 ? Btn::eLeft : Btn::eRight));
        }
        // (up counts on the frame it is first held, and only while it lies still: CrawlingSlig.cpp HandleCommon)
        if (mMoved)
        {
            mMoved = false;
            mPressWait = 24;
            return TaskStep::Do(Prim::Wait(2));
        }
        if (!pressed && mPresses == 0)
        {
            mWas = world.Switch(button->mSwitch) != 0;
        }
        mPresses++;
        if (!mSaid || pressed)
        {
            mSaid = !pressed;
            bot.Log(std::string("the naked Slig at ") + std::to_string(world.mCrawlerX) + "," + std::to_string(world.mCrawlerY) + (pressed ? ": at the locker for its gun" : ": at the button"));
        }
        mPressWait = 40;
        return TaskStep::Do(Prim::Wait(3, Btn::eUp));
    }
    // Abe
    if (pressed)
    {
        return TaskStep::Done();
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
    if (!Domain::CrawlerFor(nav.Input(), world, *button))
    {
        return TaskStep::Failed("no naked Slig that can get to the button");
    }
    if (bot.AbeNode() != mFrom)
    {
        if (bot.AbeNode() < 0)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        mGo = GoToNode(mFrom);
        return Next(bot, "");
    }
    if ((mChanted += 20) > 900)
    {
        return TaskStep::Failed("the chant took no naked Slig");
    }
    return TaskStep::Do(Prim::Wait(20, Btn::eChant));
}

} // namespace BotAe

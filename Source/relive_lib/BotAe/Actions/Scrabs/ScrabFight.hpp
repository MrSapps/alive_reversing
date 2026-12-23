#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO: two Scrabs on one floor that runs from screen to screen fight each other as soon as both are on the screen he is
// on (Scrab::FindScrabToFight), and leave him be meanwhile. With more than one on the floor a way leads over, the one
// on his screen is set on the next: from where it can't get at him he waits until it is a little behind the way, runs
// to the place it can't get at him on the next one's screen with it after him, and waits there while they fight. The
// Scrabanian Temple's door 7 (path 6): "Watch the Scrabs fight and when the remaining one moves to the right then run
// off to the left and onto the next screen jumping to the ledge while the Scrabs battle below."
class ScrabFightTask final : public Task
{
public:
    // A screen it can be led onto: the other Scrab there, the first cell of their floor on the way, the place on
    // that screen it can't get at, and the way there
    struct Option final
    {
        u32 mOther = 0;
        s32 mLanding = -1;
        s32 mRefuge = -1;
        std::set<s32> mWay;
        // The way runs right
        bool mRight = false;
    };
    struct Fight final
    {
        // The one after him (its entity), and the screens it can be led onto, the nearest first
        u32 mScrab = 0;
        std::vector<Option> mOptions;
    };
    explicit ScrabFightTask(Fight fight)
        : mFight(std::move(fight))
    {
    }
    ~ScrabFightTask() override;
    std::string Name() const override
    {
        return "Set Scrab#" + std::to_string(mFight.mScrab) + " on another";
    }
    // Whether the Scrab is 80 to 220 behind the landing, on its floor
    static bool BehindTheWay(s32 landingX, s32 landingY, s32 scrabX, s32 scrabY, bool right, s32 scale);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // One for the way to `to`, if it leads over the floor of a Scrab on his screen and another is on that floor
    static bool Find(const Bot& bot, s32 to, Fight& fight);

private:
    Fight mFight;
    // The option gone for
    std::size_t mGoing = 0;
    // 0 waiting for the moment, 1 on to the place, 2 there while they fight
    s32 mPhase = 0;
    s32 mWaits = 0;
    // The Scrabs dead when he set out
    std::size_t mKilled = 0;
    Bot* mKept = nullptr;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe

#include "GlukkonPilot.hpp"
#include <utility>

// What a Glukkon says: once, not when it is needless, or over and over.
namespace BotCore {

static const s32 kPressFrames = 120; // search: a word that has not begun and played out by now fails

class GlukkonSpeaks final : public Bot::BodyStep
{
public:
    explicit GlukkonSpeaks(u32 bits, std::function<bool()> needless = nullptr) : mBits(bits), mNeedless(std::move(needless)) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mDown = false;
        mStarted = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (mFrames == 0 && mNeedless && mNeedless())
        {
            return Bot::PilotStatus::eDone;
        }
        if (++mFrames > kPressFrames || GlukkonPilot::Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        if (GlukkonPilot::Stands(body) && mStarted)
        {
            return Bot::PilotStatus::eDone;
        }
        mStarted = mStarted || !GlukkonPilot::Stands(body);
        // (only a key that goes down counts: held from before it says nothing, so it is let go between two tries)
        mDown = !mStarted && !mDown;
        bits = mDown ? mBits : 0;
        return Bot::PilotStatus::eRunning;
    }

private:
    u32 mBits;
    std::function<bool()> mNeedless;
    s32 mFrames = 0;
    bool mDown = false;
    bool mStarted = false;
};

// The key goes down and up again: each time it goes down as it stands it says the word
class GlukkonRepeats final : public Bot::BodyStep
{
public:
    GlukkonRepeats(u32 bits, std::function<bool()> done, std::function<bool()> needless, s32 maxFrames) : mBits(bits), mDone(std::move(done)), mNeedless(std::move(needless)), mMaxFrames(maxFrames) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > mMaxFrames || GlukkonPilot::Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const bool done = mDone();
        if (done && GlukkonPilot::Stands(body))
        {
            return Bot::PilotStatus::eDone;
        }
        bits = !done && mFrames % 2 == 1 && !(mNeedless && mNeedless()) ? mBits : 0;
        return Bot::PilotStatus::eRunning;
    }

private:
    u32 mBits;
    std::function<bool()> mDone;
    std::function<bool()> mNeedless; // (null: never)
    s32 mMaxFrames;
    s32 mFrames = 0;
};

std::shared_ptr<Bot::BodyStep> GlukkonPilot::Press(u32 bits)
{
    return std::make_shared<GlukkonSpeaks>(bits);
}

static u32 KeyOf(GlukkonWord word)
{
    static const u32 kKeys[] = {Bot::Btn::eSpeak1, Bot::Btn::eSpeak2, Bot::Btn::eSpeak3, Bot::Btn::eSpeak4, Bot::Btn::eSpeak5, Bot::Btn::eSpeak6, Bot::Btn::eSpeak7, Bot::Btn::eSpeak8}; // (as GlukkonWord)
    return kKeys[static_cast<std::size_t>(word)];
}

Step GlukkonPilot::Say(GlukkonWord word)
{
    return Step::Press(KeyOf(word));
}

Step GlukkonPilot::SayUnless(GlukkonWord word, const Fact& fact)
{
    Step step = Step::ByItsPilot([word, fact](const LiveFact& live) {
        Bot::LineStep says;
        says.mDrive = std::make_shared<GlukkonSpeaks>(KeyOf(word), live(fact));
        return says;
    });
    step.mBits = KeyOf(word);
    return step;
}

Step GlukkonPilot::SayUntil(GlukkonWord word, const Fact& fact, s32 maxFrames, const std::optional<Fact>& needless)
{
    Step step = Step::ByItsPilot([word, fact, maxFrames, needless](const LiveFact& live) {
        Bot::LineStep says;
        says.mDrive = std::make_shared<GlukkonRepeats>(KeyOf(word), live(fact), needless ? live(*needless) : nullptr, maxFrames);
        return says;
    });
    step.mBits = KeyOf(word);
    return step;
}

} // namespace BotCore

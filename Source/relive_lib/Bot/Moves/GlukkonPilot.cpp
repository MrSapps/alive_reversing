#include "GlukkonPilot.hpp"
#include <cstdlib>
#include <utility>

namespace BotCore {

static const s32 kMoveFrames = 900;  // search: a move that takes longer than this fails
static const s32 kPressFrames = 120; // search: a word or a jump that has not begun and played out by now fails

static bool Lost(const Bot::AbeState& body)
{
    return !body.mValid || body.mMove == Bot::Move::eDead;
}

static bool Stands(const Bot::AbeState& body)
{
    return body.mMove == Bot::Move::eIdle;
}

static u32 DirectionKey(bool left)
{
    return left ? Bot::Btn::eLeft : Bot::Btn::eRight;
}

// (it reads the keys at the end of each half stride: held while more than half a cell is left, it stops on the cell)
class GlukkonWalks final : public Bot::BodyStep
{
public:
    explicit GlukkonWalks(s32 x) : mX(x) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        // (in the air it has walked off a floor, busy it has walked into a wall or is shot: this is no walk any more)
        const bool walks = Stands(body) || body.mMove == Bot::Move::eWalk;
        if (++mFrames > kMoveFrames || Lost(body) || !walks)
        {
            return Bot::PilotStatus::eFailed;
        }
        const s32 away = mX - body.mX;
        const bool there = std::abs(away) * 2 <= Bot::NavGraph::GridStep(body.mHalfScale);
        if (there && Stands(body))
        {
            return Bot::PilotStatus::eDone;
        }
        bits = there ? 0 : DirectionKey(away < 0);
        return Bot::PilotStatus::eRunning;
    }

private:
    s32 mX;
    s32 mFrames = 0;
};

class GlukkonTurns final : public Bot::BodyStep
{
public:
    explicit GlukkonTurns(bool left) : mLeft(left) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > kPressFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        if (Stands(body) && body.mFacingLeft == mLeft)
        {
            return Bot::PilotStatus::eDone;
        }
        bits = Stands(body) ? DirectionKey(mLeft) : 0;
        return Bot::PilotStatus::eRunning;
    }

private:
    bool mLeft;
    s32 mFrames = 0;
};

// Turned the right way first (a jump goes the way it faces), then one key until it has left its stand, then nothing until it stands again
class GlukkonLeaps final : public Bot::BodyStep
{
public:
    GlukkonLeaps(bool left, u32 bits) : mLeft(left), mBits(bits) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
        mWent = false;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > kMoveFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const bool faces = body.mFacingLeft == mLeft;
        const bool offItsFloor = body.mMove == Bot::Move::eAir;
        if (mWent && Stands(body))
        {
            return Bot::PilotStatus::eDone;
        }
        mWent = mWent || offItsFloor || (mBits == Bot::Btn::eHop && faces && body.mMove == Bot::Move::eWalk);
        bits = mWent ? 0 : faces ? mBits : Stands(body) ? DirectionKey(mLeft) : 0;
        return Bot::PilotStatus::eRunning;
    }

private:
    bool mLeft;
    u32 mBits;
    s32 mFrames = 0;
    bool mWent = false;
};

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
        if (++mFrames > kPressFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        if (Stands(body) && mStarted)
        {
            return Bot::PilotStatus::eDone;
        }
        mStarted = mStarted || !Stands(body);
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
    GlukkonRepeats(u32 bits, std::function<bool()> done, s32 maxFrames) : mBits(bits), mDone(std::move(done)), mMaxFrames(maxFrames) {}
    void Start(const Bot::AbeState&) override
    {
        mFrames = 0;
    }
    Bot::PilotStatus Step(const Bot::AbeState& body, u32& bits) override
    {
        bits = 0;
        if (++mFrames > mMaxFrames || Lost(body))
        {
            return Bot::PilotStatus::eFailed;
        }
        const bool done = mDone();
        if (done && Stands(body))
        {
            return Bot::PilotStatus::eDone;
        }
        bits = !done && mFrames % 2 == 1 ? mBits : 0;
        return Bot::PilotStatus::eRunning;
    }

private:
    u32 mBits;
    std::function<bool()> mDone;
    s32 mMaxFrames;
    s32 mFrames = 0;
};

std::shared_ptr<Bot::BodyStep> GlukkonPilot::WalkTo(s32 x)
{
    return std::make_shared<GlukkonWalks>(x);
}

std::shared_ptr<Bot::BodyStep> GlukkonPilot::Face(bool left)
{
    return std::make_shared<GlukkonTurns>(left);
}

std::shared_ptr<Bot::BodyStep> GlukkonPilot::Jump(bool left)
{
    return std::make_shared<GlukkonLeaps>(left, Bot::Btn::eHop);
}

std::shared_ptr<Bot::BodyStep> GlukkonPilot::Off(bool left)
{
    return std::make_shared<GlukkonLeaps>(left, DirectionKey(left));
}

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
    return Step::ByItsPilot([word, fact](const LiveFact& live) {
        Bot::LineStep says;
        says.mDrive = std::make_shared<GlukkonSpeaks>(KeyOf(word), live(fact));
        return says;
    });
}

Step GlukkonPilot::SayUntil(GlukkonWord word, const Fact& fact, s32 maxFrames)
{
    return Step::ByItsPilot([word, fact, maxFrames](const LiveFact& live) {
        Bot::LineStep says;
        says.mDrive = std::make_shared<GlukkonRepeats>(KeyOf(word), live(fact), maxFrames);
        return says;
    });
}

std::vector<Bot::LineStep> GlukkonPilot::Steps(const Line& line, const Bot::NavGraph& map, const LiveFact& live)
{
    std::vector<Bot::LineStep> out;
    const auto drive = [&out](std::shared_ptr<Bot::BodyStep> by) {
        out.emplace_back();
        out.back().mDrive = std::move(by);
    };
    const auto xOf = [&map](Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mX; };
    for (const Step& step : line)
    {
        switch (step.mKind)
        {
            case Step::Kind::eMoveTo:
                drive(WalkTo(xOf(step.mCell)));
                break;
            case Step::Kind::eRunJump:
                drive(WalkTo(xOf(step.mCell)));
                drive(Jump(step.mLeft));
                break;
            case Step::Kind::eFace:
                drive(Face(step.mLeft));
                break;
            case Step::Kind::ePress:
                drive(Press(step.mBits));
                break;
            case Step::Kind::eByItsPilot:
                out.push_back(step.mMade(live));
                break;
            case Step::Kind::eHold:
                out.emplace_back();
                out.back().mPrim = Bot::Prim::Wait(step.mFrames, step.mBits);
                break;
            case Step::Kind::eUntil:
                out.push_back(Bot::LineStep::Until(live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                break;
            case Step::Kind::eHoldUntil:
                out.push_back(Bot::LineStep::HoldUntil(step.mBits, live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                break;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                if (edge.mKind != Bot::EdgeKind::eFall)
                {
                    return {};
                }
                drive(Off(edge.mLeft));
                break;
            }
            case Step::Kind::eSay: // (Abe's words)
                return {};
        }
    }
    return out;
}

} // namespace BotCore

#include "GlukkonPilot.hpp"
#include <cstdlib>
#include <utility>

namespace BotCore {

static const s32 kMoveFrames = 900;  // search: a move that takes longer than this fails
static const s32 kPressFrames = 120; // search: a turn that has not begun and played out by now fails

bool GlukkonPilot::Lost(const Bot::AbeState& body)
{
    return !body.mValid || body.mMove == Bot::Move::eDead;
}

bool GlukkonPilot::Stands(const Bot::AbeState& body)
{
    return body.mMove == Bot::Move::eIdle;
}

static bool Lost(const Bot::AbeState& body) { return GlukkonPilot::Lost(body); }
static bool Stands(const Bot::AbeState& body) { return GlukkonPilot::Stands(body); }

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
        // (it stands only on the grid: the nearest place to one between two of them is half a step off, rounded up)
        const bool there = std::abs(away) <= (Bot::NavGraph::GridStep(body.mHalfScale) + 1) / 2;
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

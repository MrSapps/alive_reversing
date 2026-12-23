#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Stepping.hpp"
#include "Calling.hpp"

namespace BotAe {

// It went off the end of its floor: he goes down after it; else it is called, from below, to step off.
std::optional<TaskStep> RescueTask::StepItOffTheEndOrCallItDown(Rescuing& r, Stepping& stepping)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const NavGraph& g = *stepping.mG;

    if (mDropEdge >= 0 && mud->mLiveY >= g.Nodes()[g.Edges()[mDropEdge].mFrom].mY + 40)
    {
        bot.Log("Mudokon#" + std::to_string(mMud) + " went off the end of its floor at " + std::to_string(g.Nodes()[g.Edges()[mDropEdge].mFrom].mX) + ", down to " + std::to_string(mud->mLiveX) + "," +
                std::to_string(mud->mLiveY) + ": down after it to lead it on");
        // (down after it at once, his own way: it follows him there as he comes, and stood 150 frames it is back at its
        // work. Led on from up there, the lead's way (walks, falls, lifts) had none for him, he waited 200 frames, came down
        // the hoist after it was back at its work beside the saw, and it was never had: RuptureFarms' path 16, #9008.)
        const s32 land = g.Edges()[mDropEdge].mTo;
        mDropEdge = -1;
        mDropLand = land;
        mDropAgain = 0;
        mDropGo = GoToNode(land);
        mDropAfter = true;
        mGo.reset();
        mPhase = RescuePhase::eLeadItToThePortal;
        mWaits = 0;
        mRecruits = 0;
        mDropGoes = 0;
        mDropCalls = 0;
    }
    else
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Calling&);
        };
        static const Part kParts[] = {
            // The edge of its floor it is to step off over: the one found already, or the one it comes to as it follows him.
            {"FindTheEdgeItIsToStepOffOver", &RescueTask::FindTheEdgeItIsToStepOffOver},
            // An edge not called over yet: where he calls it from, a cell he gets to near by, on that screen or the next.
            {"CallItFromBelowOverAnEdgeNotCalledOverYet", &RescueTask::CallItFromBelowOverAnEdgeNotCalledOverYet},
            // Called over an edge: waits for it, faces it, and tells it to step off.
            {"TellItToStepOffTheEdge", &RescueTask::TellItToStepOffTheEdge},
        };
        Calling calling{r, &stepping};
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, calling))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe


#include "LineScript.hpp"
#include "../Automation.hpp"
#include <sstream>

namespace BotAe {

bool LineScript::Parse(const std::string& text, std::vector<LineStep>& out, std::string& error)
{
    out.clear();
    std::istringstream in(text);
    std::string lineText;
    s32 lineNo = 0;
    while (std::getline(in, lineText))
    {
        lineNo++;
        const std::size_t hash = lineText.find('#');
        if (hash != std::string::npos)
        {
            lineText.resize(hash);
        }
        std::istringstream words(lineText);
        std::vector<std::string> w;
        std::string word;
        while (words >> word)
        {
            w.push_back(word);
        }
        if (w.empty())
        {
            continue;
        }
        const auto fail = [&](const std::string& why)
        {
            error = "line " + std::to_string(lineNo) + ": " + why;
            return false;
        };
        const auto buttons = [&](const std::string& name, u32& bits)
        {
            std::string e;
            if (!Automation::ParseButtons(name, bits, e))
            {
                error = "line " + std::to_string(lineNo) + ": " + e;
                return false;
            }
            return true;
        };
        LineStep step;
        if (w[0] == "hold" && w.size() == 3)
        {
            u32 bits = 0;
            if (!buttons(w[1], bits))
            {
                return false;
            }
            step.mHold = true;
            step.mPrim = Prim::Wait(std::stoi(w[2]), bits);
        }
        else if (w[0] == "wait_frames" && w.size() == 2)
        {
            step.mHold = true;
            step.mPrim = Prim::Wait(std::stoi(w[1]), 0);
        }
        else if (w[0] == "bot_do" && w.size() >= 2)
        {
            const std::string& what = w[1];
            const auto arg = [&](std::size_t i) { return i < w.size() ? w[i] : std::string(); };
            if (what == "wait" && w.size() >= 3)
            {
                u32 bits = 0;
                if (w.size() > 3 && !buttons(w[3], bits))
                {
                    return false;
                }
                step.mPrim = Prim::Wait(std::stoi(w[2]), bits);
            }
            else if (what == "move" && w.size() >= 3)
            {
                Gait gait = Gait::eWalk;
                if (w.size() > 3)
                {
                    gait = w[3] == "run" ? Gait::eRun : w[3] == "sneak" ? Gait::eSneak : w[3] == "roll" ? Gait::eRoll : Gait::eWalk;
                }
                step.mPrim = Prim::MoveTo(std::stoi(w[2]), gait);
            }
            else if (what == "runroll" && w.size() == 4)
            {
                step.mPrim = Prim::RunRoll(std::stoi(w[2]), std::stoi(w[3]));
            }
            else if (what == "face" && w.size() == 3)
            {
                step.mPrim = Prim::Face(arg(2) == "left");
            }
            else if (what == "runjump" && (w.size() == 4 || (w.size() == 5 && w[4] == "runout")))
            {
                step.mPrim = Prim::RunJump(std::stoi(w[2]), arg(3) == "left");
                step.mPrim.mRunOut = w.size() == 5;
            }
            else if (what == "walkoff" && w.size() == 3)
            {
                step.mPrim = Prim::WalkOff(arg(2) == "left");
            }
            else if (what == "press" && w.size() >= 3)
            {
                u32 bits = 0;
                if (!buttons(w[2], bits))
                {
                    return false;
                }
                step.mPrim = Prim::Press(bits, w.size() > 3 ? std::stoi(w[3]) : 12);
            }
            else
            {
                return fail("not a step: " + lineText);
            }
        }
        else
        {
            return fail("not a step: " + lineText);
        }
        out.push_back(step);
    }
    if (out.empty())
    {
        error = "no steps";
        return false;
    }
    return true;
}

} // namespace BotAe

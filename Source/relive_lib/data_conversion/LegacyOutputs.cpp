#include "stdafx.h"
#include "LegacyOutputs.hpp"
#include <algorithm>
#include <filesystem>

static bool HasPrefix(const std::string& s, const char* prefix)
{
    return s.rfind(prefix, 0) == 0;
}

static bool HasSuffix(const std::string& s, const char* suffix)
{
    const size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

std::vector<std::string> LegacyOutputs::Find(const std::string& dataDir)
{
    namespace fs = std::filesystem;
    std::vector<std::string> found;
    std::error_code error;
    if (!fs::is_directory(dataDir, error))
    {
        return found;
    }

    // 1. files directly in the themed groups' folders
    for (const char* group : {"falling_items", "foot_switches", "lever", "lifts", "pull_ring_rope", "ropes", "slam_doors", "trap_doors"})
    {
        const fs::path dir = fs::path(dataDir) / "animations" / group;
        for (const auto& entry : fs::directory_iterator(dir, error))
        {
            if (entry.is_regular_file(error))
            {
                found.push_back((fs::path("animations") / group / entry.path().filename()).generic_string());
            }
        }
        error.clear();
    }

    // 2. the old font palettes and masks, where the font's .png is there
    for (const auto& entry : fs::directory_iterator(dataDir, error))
    {
        if (!entry.is_regular_file(error))
        {
            continue;
        }
        const std::string name = entry.path().filename().string();
        std::string font;
        if (HasPrefix(name, "ledfont_") && HasSuffix(name, ".pal"))
        {
            font = name.substr(0, name.size() - 4);
        }
        else if (HasPrefix(name, "main_menu_font_") && HasSuffix(name, ".pal"))
        {
            font = name.substr(0, name.size() - 4);
        }
        else if (HasPrefix(name, "main_menu_font_") && HasSuffix(name, "_mask.png"))
        {
            font = name.substr(0, name.size() - 9);
        }
        if (!font.empty() && fs::exists(fs::path(dataDir) / (font + ".png"), error))
        {
            found.push_back(name);
        }
    }
    error.clear();

    // 3. the renamed page
    {
        const fs::path pages = fs::path(dataDir) / "animations" / "pages";
        if (fs::exists(pages / "menu_abe_speak_3.png", error))
        {
            for (const char* name : {"meat_sack_3.png", "meat_sack_3_mask.png"})
            {
                if (fs::exists(pages / name, error))
                {
                    found.push_back((fs::path("animations") / "pages" / name).generic_string());
                }
            }
        }
    }

    // 4. movies named X.DDV.webm, where X.webm is there
    for (const auto& entry : fs::directory_iterator(fs::path(dataDir) / "fmvs", error))
    {
        const std::string name = entry.path().filename().string();
        if (entry.is_regular_file(error) && HasSuffix(name, ".DDV.webm"))
        {
            const std::string current = name.substr(0, name.size() - 9) + ".webm";
            if (fs::exists(entry.path().parent_path() / current, error))
            {
                found.push_back((fs::path("fmvs") / name).generic_string());
            }
        }
    }

    std::sort(found.begin(), found.end());
    return found;
}

size_t LegacyOutputs::Remove(const std::string& dataDir)
{
    size_t removed = 0;
    for (const std::string& file : Find(dataDir))
    {
        std::error_code error;
        if (std::filesystem::remove(std::filesystem::path(dataDir) / file, error))
        {
            LOG_INFO("[conversion] removed %s: a file of an older conversion that today's does not write", file.c_str());
            removed++;
        }
    }
    return removed;
}

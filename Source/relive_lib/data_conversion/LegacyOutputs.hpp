#pragma once

#include <string>
#include <vector>

// Files that older versions of the converter wrote into relive_data/<game> and that the converter of today does not (and never deletes), so a data directory that
// was converted again after a change of layout keeps them for good. They hid a real bug once (an object that asked for a file only an old conversion had made,
// see Source/Tools/editor/DATA_DRIVEN.md section 9) and the audit Source/Tools/audit/check_pended_animations.py only sees it on a conversion from scratch.
//
// The rule is a list of exact patterns, not "everything the converter did not write": this removes
//  1. every file that lies DIRECTLY in animations/<group>/ for the groups the themes moved into <group>/<Theme>/ (falling_items, foot_switches, lever, lifts,
//     pull_ring_rope, ropes, slam_doors, trap_doors): a conversion of today puts no file there;
//  2. in the game's directory itself: ledfont_*.pal, main_menu_font_*.pal and main_menu_font_*_mask.png (the fonts are .png now), when the .png of the font is there;
//  3. animations/pages/meat_sack_3.png and meat_sack_3_mask.png (the page was renamed menu_abe_speak_3), when the new one is there;
//  4. fmvs/*.DDV.webm (the name an old encoder gave a movie: X.DDV.webm; today's is X.webm), when X.webm is there.
// Only inside <dataDir> (relive_data/ae or relive_data/ao), only regular files that match, never a mod's directory, a save or a setting (none of them is there).
namespace LegacyOutputs
{
// The files the rule would remove from <dataDir> (relative to it), sorted. Touches nothing.
std::vector<std::string> Find(const std::string& dataDir);

// Removes them and logs each one; returns how many. Call it only after a conversion that finished without being cancelled or failing.
size_t Remove(const std::string& dataDir);
}

#include "LcdMessages.hpp"
#include "ButtonGlyphs.hpp"
#include <string>

static const char_type* const sAeMessages[101] = {
    "",
    "                               SoulStorm Mining Company is an equal opportunity employer.",
    "                               Work! Do it!",
    "                               You break it, you bought it.",
    "                               Drink cool, clear, depressing SoulStorm Brew.",
    "                               Depressed ... ? Then work harder!",
    "                               Need a (permanent) vacation?  Consult a Slig supervisor.",
    "                               Smuggling bones in your pants is grounds for immediate termination!",
    "                               Molluck's MouthLube --  Say it, don't spray it!",
    "                               FeeCo Food Extractors...Eat Twice...Feels Nice...One Price!",
    "                               SoulStorm Brew...Our spew is your brew!",
    "                               Scrab Cakes  MMMM MMMM  They'll cost ya an arm and a leg!",
    "                               New and improved SoulStorm Brew...Twice the flavor...twice the bones...twice the price!",
    "                               If yer blue, drink Brew!",
    "                               SoulStorm Brew: Just drink it!",
    "                               Feeco Depot: Where will we send you today?",
    "                               Wanted: Bullet catchers and grenade testers. Apply in person to General Dripik. Qualified recruits only.",
    "                               AzGasCo: Growing one fart at a time.",
    "                               Find the secret prize inside every specially marked package of RuptureFarms mystery meat!",
    "                               New from RuptureFarms: Weenie babies! Sausage has never been this much fun!",
    "                               Wanted: Mudokon Fleech flusher. No experience necessary.",
    "                               Vykkers Labs. Molding the future out of you.",
    "                               Phlegs Bonepaste...good to the last glop.",
    "                               Moolah Ticker...SolstrmBrw UP...FeeCo UP Bonwrkz UP...Rptfrms DOWN! DOWN! DOWN!",
    "                               Blowco Bonesaws. Perfect powder - every time.",
    "                               Keep yer employees in the dark with the all- new Eyestitch 2000. The ultimate blinding machine",
    "                               FeeCo FatVats. When you got serious fat, you need a serious vat.",
    "                               Vykkers Lab reports SoulStorm Brew totally safe! Dont think, drink!",
    "                               Legz Iz Uz : if you can find a better leg, buy it!",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "                               To enter the door, stand in front of it and press " kUp ".",
    "                               To enter the well, stand in front of it and press " kUp ".",
    "                               To hoist, stand under the falling debris and press " kUp " (up arrow).",
    "                               To hop, press " kJump ".",
    "                               To sneak past the sleeping Slig, hold " kSneak " while you move.",
    "                               To pull the lever, stand next to it and press " kAction ".",
    "                               To use the ring, stand under it, and press " kUp ", just like a hoist.",
    "                               To ride the platform, stand in the center of it, and press " kUp " (up).",
    "                               To enter the well, stand in front of it and press " kUp ".",
    "                               To deactivate a bomb, crouch next to it by pressing" kDown ".   Then carefully press " kAction " when the bomb blinks green.  Press " kAction " again to reactivate it.",
    "                               Sneak to shadows by holding " kSneak " while you move.   Stand still in shadows while Slig is facing you, or you will be seen.  Sneak behind Slig when it walks away from you.",
    "                               To get a rock from the rock sack, stand under it and press " kUp ".   To pick up a rock, crouch next to it and press " kAction ".   To throw the rock, hold " kThrow ", then press any directional button.   Different directions will throw at different angles.",
    "                               Practice throwing here. You can stand on the arrow and hit every mine.   It is possible to throw while crouching.",
    "                               To alert a Mudokon, say hello by pressing " kHello ".   Then, talk to Mudokons by pressing " kHello ", " kFollowMe ", " kWait ", " kWork ", " kAnger ", " kAllYa ", " kSorry " or " kStopIt ".   Experiment!",
    "                               Possess Sligs by chanting.   Chant by holding " kChant ".",
    "                               To help Mudokons escape from slavery chant when you see a circle of birds.   To chant, hold " kChant ".",
    "                               To roll, first crouch by pressing " kDown ".   Then roll left or right by pressing " kLeft " or " kRight ".",
    "                               To walk, press " kLeft " (left) or " kRight " (right). To run, hold " kRun " while you move.",
    "                               To avoid the alarm, stand still when the Motion Detectors touch you.",
    "                               Use Slig to talk your way past the security door.",
    "                               Sligs can talk to Slogs.",
    "                               Use lever to operate bone saw.",
    "                               Lead Mudokons to bird portals, then chant to rescue them.  Chant by holding " kChant ".",
    "                               To turn the wheel, stand in front of it and press " kUp ".",
    "                               After saying hello to the Mudokon, tell it you are sorry by standing next to it and pressing " kSorry ".",
    "                               Execute a roll while running by pressing " kFart " while you run.",
    "                               Stand on top of the arrow and press " kDown " (down arrow)",
    "                               Sligs ahead ... be quiet.",
    "                               Laughing gas makes Mudokons slap-happy.",
    "                               The only way to make a Mudokon calm down is to slap it.   To slap a Mudokon, stand next to it and press " kAnger ".",
    "                               Sneak behind the Slig as it walks away from you.",
    "                               You will need help to turn all the wheels at once.   Position a Mudokon in front of a wheel, then tell it to work by pressing " kWork ".   You may need to slap the Mudokon to get it to calm down.",
    "                               If you sneak, any Mudokons following you will also sneak.",
    "                               Say hello to all the Mudokons at once by pressing " kAllYa ".   Then tell them to follow you by pressing " kFollowMe ".",
    "                               Try bouncing rocks off the wall.",
    "                               Blind Mudokons keep walking until you tell them to wait. Tell them to wait by pressing " kWait ".",
    "                               Only a fool or a murderer would pull this lever.",
    "                               You can make a possessed Slig blast stuff in the foreground by pressing " kThrow " while holding " kDown ".",
    "                               Press " kJump " to hop.",
    "                               To enter the mine car, stand in front of it and press " kUp ". To exit the mine car, press " kAction ". To make the mine car drop from a ceiling, press " kAction ".",
    "",
    "",
    "",
    "",
    "",
    "",
    "                               To run, hold " kRun " while you move.",
    "                               If you are silent and still in shadows, you cannot be seen.",
    "",
    "",
    "",
    "",
};

static const char_type* const sAoMessages[90] = {
    "",
    "                               The profits justify the means.",
    "                               You are who you eat.",
    "                               Only 1,236 work related accidents this month. Keep up the good work!",
    "                               Don't play with your food, unless it plays with you first.",
    "                               Venerate Authority.",
    "                               Lead Mudokons to bird portals.",
    "                               You are not the only one who can hide in shadows.",
    "                               When a Slig shouts, Look Out!, the wise Mudokon hits the deck.",
    "                               Decapitation toll cut in half!",
    "                               Work hard, die young, win valuable prizes!",
    "                               A little hard work never killed anyone important.",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "                               To hoist, stand under the ledge and press " kAO_Up " (up).",
    "                               To jump, press " kAO_Jump_Or_Hello ".   To run and jump, press " kAO_Jump_Or_Hello " while you run using " kAO_Run ".",
    "                               To sneak past the sleeping Slig, hold " kAO_Sneak " while you move.",
    "                               To pull the lever, stand next to it and press " kAO_Action ".",
    "                               To use the ring, stand under it, and press " kAO_Up ", just like a hoist.",
    "                               To ride the platform, stand in the center of it, and press " kAO_Down " (down).",
    "                               To enter the door, stand in front of it and press " kAO_Up ".",
    "                               To deactivate a bomb, crouch next to it by pressing " kAO_Down ".   Then carefully press " kAO_Action "  when the bomb blinks green.  Press " kAO_Action " again to reactivate it.",
    "                               Sneak to shadows by holding " kAO_Sneak " while you move.   Stand still in shadows while Slig is facing you, or you will be seen.  Sneak behind Slig when it walks away from you.",
    "                               To get a grenade from the Boom Machine, stand in front of it and press " kAO_Up ".   To pick up a grenade, crouch next to it and press " kAO_Action ".   To throw the grenade, hold " kAO_Throw ", then press any directional button.   Different directions will throw at different angles.",
    "                               It is possible to throw while crouching.",
    "                               To alert a Mudokon, say hello by holding " kAO_Speak1 " and pressing " kAO_Jump_Or_Hello ".   Then, talk to Mudokons by holding " kAO_Speak1 " or " kAO_Speak2 " and pressing the " kAO_Jump_Or_Hello ", " kAO_Action ", " kAO_Throw ", or " kAO_Crouch " button.   Experiment!",
    "                               Possess Sligs by chanting.   Chant by holding " kAO_Speak1 " and " kAO_Speak2 " at the same time or pressing (0) (zero) on the keyboard.",
    "                               To help Mudokons escape from slavery in Rupture Farms, chant when you see a circle of birds.   To chant, hold " kAO_Speak1 " and " kAO_Speak2 " at the same time or pressing (0) on the keyboard.",
    "                               To roll, first crouch by pressing " kAO_Down ".   Then roll left or right by pressing " kAO_Left " or " kAO_Right ".",
    "                               To run, hold " kAO_Run " while you press " kAO_Left " (left) or " kAO_Right " (right).",
    "                               To avoid the alarm, stand still when the Motion Detectors touch you.",
    "                               Use Slig to talk your way past the security door.",
    "                               Sligs can talk to Slogs.",
    "                               Use lever to operate meat saw.",
    "                               Lead Mudokons to bird portals, then chant to rescue them.  Chant by holding " kAO_Speak1 " and " kAO_Speak2 ".",
    "",
    "",
    "",
    "",
    "                               You're almost free, Abe!   You must get through the stockyards.   Good luck ...  and watch out for those Scrabs!   They haven't been fed in awhile.",
    "                               Mudokons entering this door will be slaughtered and packaged as disgusting yet yummy novelty meat products.",
    "                               Do it, Abe ...  do it!!!",
    "                               Your first task is to escape from Rupture Farms. Watch out for Sligs!",
    "                               Run, Abe!   The Sligs have orders to shoot you on sight!",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    ""
};

const char_type* LcdMessages::Get(GameType game, u32 messageId)
{
    if (game == GameType::eAe)
    {
        return sAeMessages[messageId < Count(game) ? messageId : 0];
    }
    return sAoMessages[messageId < Count(game) ? messageId : 0];
}

u32 LcdMessages::Count(GameType game)
{
    return game == GameType::eAe ? static_cast<u32>(sizeof(sAeMessages) / sizeof(sAeMessages[0])) : static_cast<u32>(sizeof(sAoMessages) / sizeof(sAoMessages[0]));
}

std::string LcdMessages::Preview(GameType game, const char_type* message)
{
    static const char* const kAeNames[26] = {"", "Up", "Down", "Left", "Right", "Run", "Action", "Sneak", "Throw", "Jump", "Fart", "Hello", "FollowMe", "Wait", "Work", "Anger", "AllYa", "Sorry", "StopIt", "Chant", "", "Confirm", "Back", "", "Speak1", "Speak2"};
    static const char* const kAoNames[23] = {"", "", "", "", "", "", "Esc", "", "Speak1", "Speak2", "Run", "Sneak", "Jump or Hello", "Action", "Throw", "Crouch", "Up", "Down", "Left", "Right", "Or", "DirectionalButtons", "ConfirmContinue"};
    std::string text;
    for (const char_type* p = message; *p; p++)
    {
        const u8 c = static_cast<u8>(*p);
        const char* name = nullptr;
        if (game == GameType::eAe)
        {
            name = c < 26 ? kAeNames[c] : nullptr;
        }
        else
        {
            name = c < 23 ? kAoNames[c] : nullptr;
        }
        if (name && name[0])
        {
            text += "[";
            text += name;
            text += "]";
        }
        else if (c >= 32)
        {
            text += *p;
        }
    }
    return text;
}

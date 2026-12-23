import os
import tempfile
import unittest

import gate_guard


def kinds(src):
    return sorted((h.fn, h.kind) for h in gate_guard.scan_text('T.cpp', src))


def wrap(body):
    return 'void Bot::Think()\n{\n    ' + body + '\n}\n'


class Declarations(unittest.TestCase):
    def test_a_declaration_is_no_gate(self):
        self.assertEqual(kinds('static bool Zulag14Stands(const NavGraph& nav, s32 x);\n'), [])
        self.assertEqual(kinds('const Entity* FeecoScreenMate(const NavGraph& nav,\n                          const World& world);\n'), [])

    def test_the_definition_and_a_variable_still_count(self):
        self.assertEqual(kinds('static bool Zulag14Stands(s32 x)\n{\n    return x;\n}\n'), [('(file scope)', 'flag')])
        self.assertEqual(kinds('static const s32 kZulag2[2] = {1, 2};\n'), [('(file scope)', 'flag')])

    def test_an_indented_declaration_or_a_call_counts(self):
        self.assertEqual(kinds(wrap('Zulag14Stands(a);')), [('Bot::Think', 'flag')])


class MustFail(unittest.TestCase):
    def test_level_enum(self):
        self.assertEqual(kinds(wrap('if (lvl == EReliveLevelIds::eBrewery) {}')), [('Bot::Think', 'level')])

    def test_level_flag(self):
        self.assertEqual(kinds(wrap('if (mWorld.mBrewery) {}')), [('Bot::Think', 'flag')])
        self.assertEqual(kinds(wrap('if (mWorld.mBarracks || mWorld.mFeeco) {}')), [('Bot::Think', 'flag'), ('Bot::Think', 'flag')])

    def test_path_number(self):
        self.assertEqual(kinds(wrap('if (mAbe.mPath == 14) {}')), [('Bot::Think', 'path')])
        self.assertEqual(kinds(wrap('if (destPath != 6) {}')), [('Bot::Think', 'path')])

    def test_object_id_and_switch(self):
        self.assertEqual(kinds(wrap('if (spawner.mId == 2005) {}')), [('Bot::Think', 'id')])
        self.assertEqual(kinds(wrap('if (world.Switch(113) == 0) {}')), [('Bot::Think', 'id')])
        self.assertEqual(kinds(wrap('auto* e = world.Find(2002);')), [('Bot::Think', 'id')])
        self.assertEqual(kinds(wrap('if (name.find("WorkWheel#100") != npos) {}')), [('Bot::Think', 'id')])

    def test_world_coordinate(self):
        self.assertEqual(kinds(wrap('if (c.mX >= 1975 && c.mX <= 2250) {}')), [('Bot::Think', 'coord'), ('Bot::Think', 'coord')])
        self.assertEqual(kinds(wrap('if (std::abs(y - 720) <= 15) {}')), [('Bot::Think', 'coord')])
        self.assertEqual(kinds(wrap('static const s32 kSpot[2][2] = {{1348, 464}, {1673, 459}};')), [('Bot::Think', 'coord')] * 2)

    def test_disguised_as_a_helper(self):
        src = ('static bool Zulag() { return mWorld.mThing; }\n'
               'void Bot::Think()\n{\n    if (Zulag()) {}\n}\n')
        got = kinds(src)
        self.assertIn(('Bot::Think', 'flag'), got)

    def test_disguised_in_a_variable(self):
        self.assertEqual(kinds(wrap('const bool zulag14 = a && b;')), [('Bot::Think', 'flag')])

    def test_in_a_lambda_counts_for_its_function(self):
        self.assertEqual(kinds(wrap('auto f = [&](int a) { return mAbe.mPath == 3; };')), [('Bot::Think', 'path')])

    def test_a_new_function_fails_and_a_higher_count_fails(self):
        hits = gate_guard.scan_text('T.cpp', wrap('if (mAbe.mPath == 14) {}'))
        self.assertTrue(gate_guard.check(hits, {}))
        self.assertTrue(gate_guard.check(hits + hits, {('T.cpp', 'Bot::Think', 'path'): 1}))

    def test_message_names_file_function_line_kind_and_advice(self):
        hits = gate_guard.scan_text('T.cpp', wrap('if (mAbe.mPath == 14) {}'))
        text = '\n'.join(gate_guard.check(hits, {}))
        for word in ('T.cpp:3', 'Bot::Think', 'path number', 'Instead:'):
            self.assertIn(word, text)


class MustPass(unittest.TestCase):
    def test_a_game_flag(self):
        self.assertEqual(kinds(wrap('if (mIsAe && !mIsAo) {}')), [])

    def test_a_coordinate_that_is_a_width_or_a_frame_count(self):
        self.assertEqual(kinds(wrap('if (mFrames > 300 || width >= 375 || mWait < 1200) {}')), [])
        self.assertEqual(kinds(wrap('const s32 camW = 1024; if (mX - 300 < left) {}')), [])

    def test_a_distance_between_two_things(self):
        self.assertEqual(kinds(wrap('if (slig.mY - abe.mY <= 150 && abe.mX - slig.mX < 400) {}')), [])
        self.assertEqual(kinds(wrap('if (rightEnd - x < 600) {}')), [])

    def test_the_explosive_called_mines_is_not_a_level(self):
        self.assertEqual(kinds(wrap('if (RockMines.empty() && mMine.mGone) {}')), [])

    def test_a_list_of_values_to_try_or_a_table_of_speeds(self):
        self.assertEqual(kinds(wrap('for (const s32 speed : {500, 570, 640}) {}')), [])
        self.assertEqual(kinds(wrap('static const s32 kSpeeds[] = {500, 570, 640};')), [])

    def test_range_checks_and_small_numbers(self):
        self.assertEqual(kinds(wrap('if (mAbe.mPath < 0 || world.Switch(1) == 0 || e.mKey < Key::Switch(256)) {}')), [])

    def test_words_in_comments_and_strings(self):
        self.assertEqual(kinds(wrap('// if (mBrewery && mPath == 3)\n    Log("Brewery path == 3");')), [])
        self.assertEqual(kinds('/* mBrewery\n mPath == 3 */\n' + wrap('int a = 1;')), [])

    def test_menu_and_credits_levels(self):
        self.assertEqual(kinds(wrap('if (lvl == EReliveLevelIds::eMenu || lvl == EReliveLevelIds::eCredits) {}')), [])

    def test_equal_list_passes(self):
        hits = gate_guard.scan_text('T.cpp', wrap('if (mAbe.mPath == 14) {}'))
        self.assertEqual(gate_guard.check(hits, {('T.cpp', 'Bot::Think', 'path'): 1}), [])


class TheListOnlyShrinks(unittest.TestCase):
    def test_a_stale_entry_fails(self):
        hits = gate_guard.scan_text('T.cpp', wrap('if (mAbe.mPath == 14) {}'))
        msgs = gate_guard.check(hits, {('T.cpp', 'Bot::Think', 'path'): 2})
        self.assertEqual(len(msgs), 1)
        self.assertIn('stale entry', msgs[0])
        self.assertIn('--lower', msgs[0])

    def test_an_entry_for_a_function_without_gates_fails(self):
        self.assertTrue(gate_guard.check([], {('T.cpp', 'Gone', 'flag'): 1}))

    def test_lower_never_raises_or_adds(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, 'T.cpp'), 'w') as f:
                f.write(wrap('if (mAbe.mPath == 14) {}') + 'void Other()\n{\n    if (mWorld.mBrewery) {}\n}\n')
            allow = os.path.join(d, 'allow.tsv')
            with open(allow, 'w') as f:
                f.write('T.cpp\tBot::Think\tpath\t3\nT.cpp\tGone\tflag\t2\n')
            self.assertEqual(gate_guard.main(['x', '--bot-dir', d, '--allow', allow, '--lower']), 0)
            got, _ = gate_guard.read_allow(allow)
            self.assertEqual(got, {('T.cpp', 'Bot::Think', 'path'): 1})
            self.assertEqual(gate_guard.main(['x', '--bot-dir', d, '--allow', allow]), 1)  # Other is still new


if __name__ == '__main__':
    unittest.main()

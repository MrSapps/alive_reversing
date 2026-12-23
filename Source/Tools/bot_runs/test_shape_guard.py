import os
import tempfile
import unittest

import shape_guard

LONG = 'void F()\n{\n' + '    x();\n' * 70 + '}\n'


def tree(files):
    d = tempfile.mkdtemp(dir=os.environ.get('TMPDIR'))
    for rel, text in files.items():
        p = os.path.join(d, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'w') as fh:
            fh.write(text)
    return d


class ShapeGuardTest(unittest.TestCase):
    def failures(self, files):
        return shape_guard.scan(tree(files))[0]

    def test_a_short_action_passes(self):
        self.assertEqual(self.failures({'Actions/Use/A.cpp': 'void F()\n{\n    x();\n}\n'}), [])

    def test_a_long_function_in_an_action_fails(self):
        self.assertEqual(len(self.failures({'Actions/Use/A.cpp': LONG})), 1)

    def test_a_long_function_in_an_old_file_is_only_counted(self):
        failures, counts = shape_guard.scan(tree({'Old.cpp': LONG}), {'Old.cpp'})
        self.assertEqual(failures, [])
        self.assertEqual(counts, {})

    def test_a_game_check_in_an_action_fails(self):
        self.assertEqual(len(self.failures({'Actions/Use/A.cpp': 'bool F()\n{\n    return IsAe();\n}\n'})), 1)

    def test_text_compared_in_an_action_fails_but_not_in_the_bridge(self):
        text = 'bool F(const std::string& s)\n{\n    return s == "x";\n}\n'
        self.assertEqual(len(self.failures({'Actions/Use/A.cpp': text})), 1)
        self.assertEqual(self.failures({'Actions/Bridge.cpp': text}), [])

    def test_an_action_file_may_not_mention_the_bridge(self):
        self.assertEqual(len(self.failures({'Actions/Use/A.cpp': '// Bridge\nvoid F()\n{\n}\n'})), 1)
        self.assertEqual(len(self.failures({'Actions/Use/A.cpp': '#include "../Bridge.hpp"\nvoid F()\n{\n}\n'})), 1)


if __name__ == '__main__':
    unittest.main()

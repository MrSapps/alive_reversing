"""python3 -m unittest test_numbers_guard (from this folder)"""
import unittest

import numbers_guard as guard


class NumbersGuardTests(unittest.TestCase):
    def test_what_is_a_number(self):
        self.assertEqual(guard.count("a = 2; b = 3; c = 0x10; // 99\n"), (2, 0))
        self.assertEqual(guard.count('#include "x3.hpp"\nlog("5 cells");\nm.mX1 = kFour4;\n'), (0, 0))

    def test_what_is_a_margin(self):
        self.assertEqual(guard.count("if (n.mX >= plate.mX1 - 2 && n.mX <= plate.mX2 + 2)\n"), (0, 1))
        self.assertEqual(guard.count("if (std::abs(plate.mY2 - y) <= 30)\n"), (1, 1))
        self.assertEqual(guard.count("if (std::abs(a - b) < cell)\n"), (0, 0))

    def test_more_fails_and_so_does_a_new_file(self):
        self.assertEqual(guard.faults({"Bot/A.cpp": (4, 1)}, {}, {"Bot/A.cpp": (4, 1)}), [])
        self.assertEqual(len(guard.faults({"Bot/A.cpp": (5, 1)}, {}, {"Bot/A.cpp": (4, 1)})), 1)
        self.assertEqual(len(guard.faults({"Bot/New.cpp": (1, 0)}, {}, {})), 1)

    def test_fewer_is_written_down(self):
        allowed = {"Bot/A.cpp": (4, 1), "Bot/Gone.cpp": (9, 9)}
        self.assertEqual(len(guard.faults({"Bot/A.cpp": (3, 1)}, {}, {"Bot/A.cpp": (4, 1)})), 1)
        self.assertEqual(guard.lower({"Bot/A.cpp": (3, 2), "Bot/New.cpp": (7, 0)}, allowed), {"Bot/A.cpp": (3, 1)})

    def test_the_core_has_no_margin(self):
        self.assertEqual(len(guard.faults({}, {"Bot/World/WorldView.cpp": (9, 1)}, {})), 1)


if __name__ == "__main__":
    unittest.main()

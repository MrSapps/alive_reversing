import unittest
from placement_rules import *


class Rules(unittest.TestCase):
    def test_grid_positions_are_left_alone_by_the_snap(self):
        # AE full scale: x = 12 mod 25
        self.assertEqual(grid_xs_in(True, 1.0, 800, 824), [812])
        # a rectangle a cell wide (24 across, both ends in) holds exactly one position, wherever it starts
        for left in range(700, 760):
            self.assertEqual(len(grid_xs_in(True, 1.0, left, left + 24)), 1)
            self.assertEqual(len(grid_xs_in(False, 1.0, left, left + 24)), 1)
        # AO full scale: 15 mod 25 from the camera's left (1024 per camera: the grid shifts by 1 each camera)
        self.assertEqual(grid_xs_in(False, 1.0, 800, 824), [815])
        self.assertEqual(grid_xs_in(False, 1.0, 1024 + 800, 1024 + 824), [1024 + 815])
        self.assertEqual(snap_world(False, 1.0, 1024 + 20), 1024 + 15)
        # half scale: 13 across holds one
        for left in range(700, 760):
            self.assertEqual(len(grid_xs_in(False, 0.5, left, left + 12)), 1)
        # (a rectangle 24 wide can still hold none or two on a camera edge in AO: the camera's grid restarts there)

    def test_the_snap_is_the_closed_forms_relive_lib_tests_checks_against_the_games_own_functions(self):
        # GridSnapTests.cpp (relive_lib_tests) checks these same closed forms against SnapToXGrid_AE / _AO
        for x in range(0, 12000):
            self.assertEqual(is_grid_x(True, 1.0, x), (x - 12) % 25 == 0)
            self.assertEqual(is_grid_x(True, 0.5, x), ((x % 375) - 6) % 13 == 0)
            self.assertEqual(is_grid_x(False, 1.0, x), ((x % 1024) - 15) % 25 == 0)
            self.assertEqual(is_grid_x(False, 0.5, x), ((x % 1024) - 11) % 13 == 0)

    def test_floor_at_x(self):
        lines = [{'x': 0, 'y': 100, 'w': 200, 'h': 100, 'line_type': 'floor'},
                 {'x': 0, 'y': 300, 'w': 200, 'h': 300, 'line_type': 'floor'},
                 {'x': 0, 'y': 100, 'w': 200, 'h': 100, 'line_type': 'background_floor'}]
        self.assertEqual(floors_at(lines, 1.0, 50, 0, 200), [100])
        self.assertEqual(floors_at(lines, 1.0, 50, 0, 400), [100, 300])
        self.assertEqual(floors_at(lines, 1.0, 250, 0, 400), [])
        self.assertEqual(floors_at(lines, 0.5, 50, 0, 400), [100])

    def test_door_exit(self):
        lines = [{'x': 0, 'y': 450, 'w': 1000, 'h': 450, 'line_type': 'floor'}]
        tlv = {'base': {'top_left_x': 800, 'top_left_y': 440, 'bottom_right_x': 824, 'bottom_right_y': 464}, 'scale': 'full'}
        self.assertEqual(door_exit(True, tlv, lines), (812, 450, True))
        self.assertEqual(door_exit(True, tlv, []), (812, 440, False))
        # AO: no ceiling in the mask, no hit leaves Y alone
        ceil = [{'x': 0, 'y': 445, 'w': 1000, 'h': 445, 'line_type': 'ceiling'}]
        self.assertEqual(door_exit(False, tlv, ceil), (815, None, False))
        self.assertEqual(door_exit(True, tlv, ceil), (812, 445, True))


if __name__ == '__main__':
    unittest.main()

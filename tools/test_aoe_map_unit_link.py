import unittest
from aoe_map_unit_link import link

class LinkTests(unittest.TestCase):
    def test_civilization_and_missing_links(self):
        scenario = {"objects": [{"owner": n, "object_id": 7} for n in range(5)]}
        units = [
            {"civ_index": "1", "unit_index": "7", "standing_graphic": "10"},
            {"civ_index": "2", "unit_index": "7", "standing_graphic": "11"},
            {"civ_index": "3", "unit_index": "7", "standing_graphic": "-1"},
        ]
        graphics = [{"index": 10, "slp": 100, "frames": 3},
                    {"index": 11, "slp": 200, "frames": 8}]
        rows = link(scenario, units, graphics, {"0": 1, "1": 2, "2": 3, "3": 4})
        self.assertEqual([r["status"] for r in rows],
                         ["linked", "linked", "graphic_missing", "unit_missing", "owner_unmapped"])
        self.assertEqual([r["slp"] for r in rows], [100, 200, None, None, None])
        self.assertEqual(rows[1]["graphic"]["frames"], 8)

    def test_duplicate_slots(self):
        unit = {"civ_index": "1", "unit_index": "7", "standing_graphic": "10"}
        graphic = {"index": 10, "slp": 100}
        with self.assertRaises(ValueError):
            link({"objects": []}, [unit, unit], [], {})
        with self.assertRaises(ValueError):
            link({"objects": []}, [], [graphic, graphic], {})

if __name__ == "__main__":
    unittest.main()

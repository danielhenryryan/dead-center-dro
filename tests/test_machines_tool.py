#!/usr/bin/env python3
"""Tests for tools/machines.py: sound profiles pass, and each kind of mistake
is caught with a message that says where it is."""
import copy
import importlib.util
import sys

sys.dont_write_bytecode = True  # keep tools/ free of cache files
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("machines", str(ROOT / "tools" / "machines.py"))
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

SCHEMA = tool.load_schema()
CLAUSING = tool.read_json(tool.MACHINES_DIR / "clausing-1301.json")


def faults(profile, stem="clausing-1301"):
    return ["%s %s" % f for f in tool.check_profile(profile, stem, SCHEMA)]


class SoundProfiles(unittest.TestCase):
    def test_every_profile_passes(self):
        machines = tool.load_all()
        self.assertIn("clausing-1301", [m["id"] for m in machines])
        for m in machines:
            self.assertEqual(faults(m, m["id"]), [])

    def test_built_table_is_up_to_date(self):
        built = tool.DATA_PATH.read_text(encoding="ascii")
        self.assertEqual(built, tool.render(tool.load_all()),
                         "run tools/machines.py build and commit the result")

    def test_clausing_chart_is_six_rows_of_nine(self):
        gears = tool.flatten_chart(CLAUSING["chart"])
        self.assertEqual(len(gears), 54)
        self.assertEqual(gears[0], {"at": ["B", "C", "1"], "tpi": "4", "feed": ".0374"})
        self.assertEqual(gears[27]["at"], CLAUSING["chart"]["start_at"])
        self.assertEqual(gears[43]["feed"], ".00136")

    def test_ids_have_distinct_keys(self):
        keys = [tool.machine_key(m["id"]) for m in tool.load_all()]
        self.assertEqual(len(keys), len(set(keys)))

    def test_range_choice_matches_the_firmware_rule(self):
        ranges = CLAUSING["speeds"]["ranges"]
        self.assertEqual([tool.range_for(ranges, rpm) for rpm in (100, 200, 240, 750, 950, 2000, 30, 2500)],
                         [0, 0, 1, 1, 2, 2, -1, -1])

    def test_c_strings_are_escaped(self):
        self.assertEqual(tool.c_string('a "b" \\ c??'), '"a \\"b\\" \\\\ c\\?\\?"')
        self.assertEqual(tool.c_string(None), "NULL")


class Mistakes(unittest.TestCase):
    def broken(self, change, expect, stem="clausing-1301"):
        m = copy.deepcopy(CLAUSING)
        change(m)
        found = faults(m, stem)
        self.assertTrue(found, "nothing was caught")
        self.assertTrue(any(expect in f for f in found), "expected %r in %r" % (expect, found))

    def test_file_name_must_match_id(self):
        self.broken(lambda m: None, "they must match", stem="some-other-name")

    def test_unknown_field(self):
        self.broken(lambda m: m.update(colour="blue"), "colour is not something a profile has")

    def test_missing_field(self):
        self.broken(lambda m: m.pop("pickup"), 'is missing "pickup"')

    def test_wrong_layout_version(self):
        self.broken(lambda m: m.update(schema=2), "schema must be 1")

    def test_name_too_long(self):
        self.broken(lambda m: m.update(name="A" * 25), "is too long")

    def test_range_name_too_long_for_its_tile(self):
        self.broken(lambda m: m["speeds"]["ranges"][0].update(name="THIRTEEN CHAR"), "is too long")

    def test_range_name_must_be_capitals(self):
        self.broken(lambda m: m["speeds"]["ranges"][0].update(name="Low"), "in capitals")

    def test_range_upside_down(self):
        self.broken(lambda m: m["speeds"]["ranges"][0].update(min_rpm=300), "min_rpm must be below max_rpm")

    def test_ranges_out_of_order(self):
        self.broken(lambda m: m["speeds"]["ranges"].reverse(), "slowest first")

    def test_too_many_ranges(self):
        self.broken(lambda m: m["speeds"]["ranges"].extend([dict(m["speeds"]["ranges"][2], name="X"),
                                                             dict(m["speeds"]["ranges"][2], name="Y")]),
                    "is the most allowed")

    def test_speed_too_fast_for_the_pickup(self):
        self.broken(lambda m: m["speeds"]["ranges"][2].update(max_rpm=6001), "above the most allowed")

    def test_too_many_magnets_for_the_top_speed(self):
        def change(m):
            m["speeds"]["ranges"][2]["max_rpm"] = 6000
            m["pickup"]["magnets"] = 8
        self.broken(change, "use fewer magnets")

    def test_fraction_of_an_rpm(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "x.json"
            path.write_text('{"min_rpm": 45.5}', encoding="ascii")
            with self.assertRaises(tool.Fault) as caught:
                tool.read_json(path)
            self.assertIn("not a whole number", str(caught.exception))

    def test_start_target_outside_every_range(self):
        def change(m):
            m["speeds"]["ranges"] = [m["speeds"]["ranges"][0]]
        self.broken(change, "not inside any range")

    def test_start_target_off_the_knob_grid(self):
        self.broken(lambda m: m["speeds"].update(start_target_rpm=752), "multiple of 5")

    def test_mark_off_the_grid(self):
        self.broken(lambda m: m["speeds"]["ranges"][0]["mark"][0].update(x=40), "runs off the 42 by 42 grid")

    def test_mark_outline_too_thick(self):
        self.broken(lambda m: m["speeds"]["ranges"][0]["mark"][0].update(line=5), "too thick")

    def test_unfinished_source(self):
        self.broken(lambda m: m["speeds"].update(source="FILL IN: where from"), "still says FILL IN")
        self.broken(lambda m: m["chart"].update(source="fill in later please"), "still says FILL IN")

    def test_position_the_large_type_cannot_show(self):
        self.broken(lambda m: m["chart"]["controls"][0].update(positions=["A", "F"]), "only digits, a period, a hyphen and A to E")

    def test_row_at_unknown_position(self):
        self.broken(lambda m: m["chart"]["rows"][0].update(at=["B", "1"]), "is not a position of GEAR SELECTOR")

    def test_row_listed_twice(self):
        self.broken(lambda m: m["chart"]["rows"][1].update(at=["B", "C"]), "listed twice")

    def test_row_with_a_value_missing(self):
        self.broken(lambda m: m["chart"]["rows"][2]["feed"].pop(), "use null for a blank cell")

    def test_thread_without_feed(self):
        def change(m):
            m["chart"]["rows"][0]["feed"][3] = None
        self.broken(change, "give both or make both null")

    def test_value_not_as_a_plate_prints_it(self):
        def change(m):
            m["chart"]["rows"][0]["tpi"][0] = "4 TPI"
        self.broken(change, "exactly as the plate prints it")

    def test_value_as_a_number_instead_of_text(self):
        def change(m):
            m["chart"]["rows"][0]["tpi"][0] = 4
        self.broken(change, "must be string or null")

    def test_start_setting_not_on_the_chart(self):
        self.broken(lambda m: m["chart"].update(start_at=["A", "C", "0"]), "is not a setting on this chart")

    def test_too_many_controls(self):
        self.broken(lambda m: m["chart"]["controls"].append({"name": "FOURTH", "positions": ["1"]}),
                    "is the most allowed")

    def test_note_too_long_for_the_screen(self):
        self.broken(lambda m: m["chart"].update(note="Stop the spindle. " * 5), "is too long")

    def test_words_must_be_lower_case(self):
        self.broken(lambda m: m["words"].update(machine="Lathe"), "lower case")

    def test_duplicate_key_in_the_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "x.json"
            path.write_text('{"id": "a", "id": "b"}', encoding="ascii")
            with self.assertRaises(tool.Fault) as caught:
                tool.read_json(path)
            self.assertIn("appears twice", str(caught.exception))

    def test_non_ascii_text(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "x.json"
            path.write_bytes('{"name": "Sch\u00e4ublin"}'.encode("utf-8"))
            with self.assertRaises(tool.Fault) as caught:
                tool.read_json(path)
            self.assertIn("plain ASCII", str(caught.exception))

    def test_schema_keywords_are_all_understood(self):
        # A schema keyword this tool does not act on would be a silent gap.
        with self.assertRaises(ValueError):
            tool.schema_faults("x", {"type": "string", "format": "date"}, SCHEMA, "")


if __name__ == "__main__":
    unittest.main()

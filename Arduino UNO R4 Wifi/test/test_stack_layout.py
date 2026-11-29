import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from verify_stack import validate_got, validate_layout


class StackLayoutTests(unittest.TestCase):
    def layout(self, reserve=12288):
        return dict(initial_sp=0x20007F00, stack_top=0x20007F00,
                    heap_limit=0x20007F00 - reserve,
                    stack_limit=0x20007F00 - reserve,
                    heap_base=0x20000D78, heap_end=0x20002D78, reserve=reserve)

    def test_no_placeholder_allows_small_bounded_heap(self):
        layout = self.layout(25600)
        layout["heap_end"] = layout["heap_base"]
        validate_layout(layout)
        self.assertEqual(layout["heap_limit"] - layout["heap_base"], 3464)

    def test_static_data_overlap_still_rejected_without_placeholder(self):
        layout = self.layout(25600)
        layout["heap_end"] = layout["heap_base"] = layout["heap_limit"] + 8
        with self.assertRaisesRegex(ValueError, "overlaps"):
            validate_layout(layout)

    def test_invalid_heap_end_is_rejected(self):
        layout = self.layout()
        layout["heap_end"] = layout["heap_base"] - 8
        with self.assertRaisesRegex(ValueError, "precedes"):
            validate_layout(layout)

    def test_both_experiment_reserves(self):
        for reserve in (12288, 6144):
            with self.subTest(reserve=reserve):
                validate_layout(self.layout(reserve))

    def test_old_reset_vector_is_rejected(self):
        layout = self.layout()
        layout["initial_sp"] = 0x20005300
        with self.assertRaisesRegex(ValueError, "Reset vector"):
            validate_layout(layout)

    def test_custom_stack_reservations(self):
        for reserve in (4096, 16384, 20480, 22528, 24576, 25600, 26112, 26624):
            with self.subTest(reserve=reserve):
                layout = self.layout(reserve)
                layout["heap_end"] = 0x20001000
                validate_layout(layout)

    def test_unaligned_reservation_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "Stack limit"):
            validate_layout(self.layout(12289))

    def test_unprotected_heap_is_rejected(self):
        layout = self.layout()
        layout["heap_limit"] = 0x20007B00
        with self.assertRaisesRegex(ValueError, "reserve"):
            validate_layout(layout)

    def test_heap_overlap_is_rejected(self):
        layout = self.layout()
        layout["heap_end"] = layout["heap_limit"] + 8
        with self.assertRaisesRegex(ValueError, "overlaps"):
            validate_layout(layout)

    def test_boundary_mismatch_is_rejected(self):
        layout = self.layout()
        layout["stack_limit"] += 8
        with self.assertRaisesRegex(ValueError, "disagree"):
            validate_layout(layout)

    def test_old_orphan_got_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "Global offset table"):
            validate_got(0x20000000, 0x200002E4, 0x20000364,
                         [(".got", 0x200002E4, 0x80), (".got.plt", 0x20000364, 12)])

    def test_merged_got_is_initialized(self):
        validate_got(0x20000000, 0x20000370, 0x20000364,
                     [(".data", 0x20000000, 0x370)])

    def test_build_without_got(self):
        validate_got(0x20000000, 0x20000370, None, [])

    def test_got_section_extending_past_data_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "startup data"):
            validate_got(0x20000000, 0x20000370, 0x20000364,
                         [(".got", 0x20000360, 32)])


if __name__ == "__main__":
    unittest.main()

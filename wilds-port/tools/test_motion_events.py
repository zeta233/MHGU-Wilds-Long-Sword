"""Synthetic LMT 67 fixtures, no game assets required."""

import struct
import unittest

from repair_motion_events import repair_motion_events


def shared_table(frames, runs):
    data = bytearray(16 + 4 * len(frames))
    struct.pack_into("<4sHH", data, 0, b"LMT\0", 67, len(frames))
    table = len(data) + 64 * len(frames)
    for slot, length in enumerate(frames):
        desc = len(data)
        data.extend(bytes(64))
        struct.pack_into("<I", data, 8 + 4 * slot, desc)
        struct.pack_into("<I", data, desc + 8, length)
        struct.pack_into("<I", data, desc + 0x34, table)
    data.extend(bytes(4 * 0x48))
    for channel in range(4):
        start = table + channel * 0x48
        data[start] = channel + 1
        struct.pack_into("<II", data, start + 0x40, len(runs), len(data))
        for mask, duration in runs:
            data.extend(struct.pack("<II", mask, duration))
    return data


def table_at(data, slot):
    desc, = struct.unpack_from("<I", data, 8 + slot * 4)
    return struct.unpack_from("<I", data, desc + 0x34)[0]


class MotionEvents(unittest.TestCase):
    def test_roundslash_keeps_original_table(self):
        data = shared_table([48, 111], [(8, 53), (1, 27), (2, 1), (6, 29), (0, 1)])
        repaired, changed = repair_motion_events(data)
        self.assertEqual(changed, {0})
        original = table_at(data, 1)
        self.assertEqual(table_at(repaired, 1), original)
        self.assertEqual(repaired[original:len(data)], data[original:])
        for channel in range(4):
            start = table_at(repaired, 0) + channel * 0x48
            self.assertEqual(repaired[start], channel + 1)
            count, pointer = struct.unpack_from("<II", repaired, start + 0x40)
            self.assertEqual(count, 1)
            self.assertGreaterEqual(pointer, len(data))
            self.assertEqual(struct.unpack_from("<II", repaired, pointer), (8, 48))

    def test_three_clips_and_repeated_repair(self):
        data = shared_table([98, 82, 82], [(1, 30), (2, 68)])
        repaired, changed = repair_motion_events(data)
        self.assertEqual(changed, {1, 2})
        tables = {table_at(repaired, slot) for slot in range(3)}
        self.assertEqual(len(tables), 3)
        pointers = {struct.unpack_from("<I", repaired, table + 0x44 + i * 0x48)[0]
                    for table in tables for i in range(4)}
        self.assertEqual(len(pointers), 12)
        for pointer in pointers:
            if pointer >= len(data):
                self.assertEqual(struct.unpack_from("<4I", repaired, pointer), (1, 30, 2, 52))
        self.assertEqual(repair_motion_events(repaired), (repaired, set()))

    def test_missing_table(self):
        data = shared_table([12], [(1, 12)])
        desc, = struct.unpack_from("<I", data, 8)
        struct.pack_into("<I", data, desc + 0x34, 0)
        repaired, changed = repair_motion_events(data)
        self.assertEqual(changed, {0})
        for channel in range(4):
            field = table_at(repaired, 0) + channel * 0x48 + 0x40
            count, pointer = struct.unpack_from("<II", repaired, field)
            self.assertEqual(count, 1)
            self.assertEqual(struct.unpack_from("<II", repaired, pointer), (0, 12))

    def test_equal_length_copies_keep_the_first_owner(self):
        data = shared_table([8, 8], [(1, 3), (2, 5)])
        repaired, changed = repair_motion_events(data)
        self.assertEqual(changed, {1})
        self.assertNotEqual(table_at(repaired, 0), table_at(repaired, 1))

    def test_short_runs_for_longest_motion_are_rejected(self):
        with self.assertRaises(ValueError):
            repair_motion_events(shared_table([48, 111], [(8, 48)]))

    def test_truncated_runs_are_rejected(self):
        data = shared_table([48, 111], [(8, 111)])
        with self.assertRaises(ValueError):
            repair_motion_events(data[:-1])


if __name__ == "__main__":
    unittest.main()

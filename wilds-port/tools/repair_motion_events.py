"""Give each w07 motion its own native event table before packaging."""

import argparse
import struct
from pathlib import Path

from portkit import ANIM_ENTRY, Lmt, arc_replace, read_arc


def append_table(output, source, table, frames, owner_frames):
    """Copy all four LMT 67 channels, clipping runs at the end of the motion."""
    output.extend(bytes(-len(output) % 16))
    new_table = len(output)
    if table:
        if table + 4 * 0x48 > len(source):
            raise ValueError("Truncated motion event table")
        output.extend(source[table:table + 4 * 0x48])
    else:
        output.extend(bytes(4 * 0x48))

    for channel in range(4):
        field = channel * 0x48 + 0x40
        events = len(output)
        if not table:
            # A single zero-mask run is a native silent channel.
            output.extend(struct.pack("<II", 0, frames))
        else:
            count, pointer = struct.unpack_from("<II", source, table + field)
            if not pointer or pointer + count * 8 > len(source):
                raise ValueError("Invalid motion event pointer or count")
            remaining = frames
            total = 0
            for i in range(count):
                mask, duration = struct.unpack_from("<II", source, pointer + i * 8)
                total += duration
                if not remaining:
                    continue
                span = min(duration, remaining)
                output.extend(struct.pack("<II", mask, span))
                remaining -= span
            if total < owner_frames:
                raise ValueError("Shared event channel shorter than the motion")
        struct.pack_into("<II", output, new_table + field, (len(output) - events) // 8, events)
    return new_table


def repair_motion_events(data):
    motion = Lmt(data)
    repaired = bytearray(data)
    slots = set()
    motions = {}
    owners = {}
    for slot in range(motion.count):
        offset, = struct.unpack_from("<I", data, 8 + 4 * slot)
        if not offset or offset in motions:
            continue
        frames, = struct.unpack_from("<I", data, offset + 8)
        table, = struct.unpack_from("<I", data, offset + 0x34)
        motions[offset] = slot, frames, table
        # Keep the longest clip's table even if a shorter copy occurs first
        # (e.g. slot 83 precedes the original roundslash in slot 219).
        if table and (table not in owners or frames > owners[table][0]):
            owners[table] = frames, offset

    for offset, (slot, frames, table) in motions.items():
        owner_frames, owner = owners.get(table, (0, None))
        if owner == offset:
            continue
        if not frames or data[offset + 0x33] & 2:
            raise ValueError(f"Cannot add a relative event table to motion {slot}")

        # The loader can relocate pointers in place. Sharing a table between
        # descriptors risks adding the base address twice to its event runs.
        new_table = append_table(repaired, data, table, frames, owner_frames)
        struct.pack_into("<I", repaired, offset + 0x34, new_table)
        slots.add(slot)
    return repaired, slots


def repair_arc(source, destination):
    _, entries = read_arc(source)
    motion = next(entry for entry in entries if entry.name == ANIM_ENTRY)
    data, slots = repair_motion_events(motion.data())
    arc_replace(source, destination, {ANIM_ENTRY: data})
    return slots


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    slots = repair_arc(args.source, args.destination)
    print(f"Repaired native event tables for {len(slots)} motions.")

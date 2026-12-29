"""Compare Blender's binary FBX 7400 figures without changing either export.

Keep every byte, including compressed array contents, ordering and the footer,
except the export clock and a consistent renumbering of object IDs. Never guess
at a different representation. An unfamiliar file can take the normal import.
"""
import struct


def _canonical(data):
    if not data.startswith(b"Kaydara FBX Binary  \x00\x1a\x00" + struct.pack("<I", 7400)):
        raise ValueError
    ids = {0: 0}
    references = []

    def visit(offset, limit, parent):
        while offset < limit:
            end, count, size, length = struct.unpack_from("<IIIB", data, offset)
            if not end:
                if data[offset:offset + 13] != bytes(13) or (parent and offset + 13 != limit):
                    raise ValueError
                return
            start = offset + 13 + length
            if not length or not start + size <= end <= limit:
                raise ValueError
            name = bytes(data[offset + 13:start])
            path = parent + (name,)
            if parent == (b"FBXHeaderExtension", b"CreationTimeStamp") and name in (
                    b"Year", b"Month", b"Day", b"Hour", b"Minute", b"Second", b"Millisecond"):
                if count != 1 or size != 5 or data[start] != ord("I"):
                    raise ValueError
                data[start + 1:start + 5] = bytes(4)
            elif parent == (b"Objects",) or path == (b"Documents", b"Document"):
                if not count or size < 9 or data[start] != ord("L"):
                    raise ValueError
                uid, = struct.unpack_from("<q", data, start + 1)
                if uid in ids:
                    raise ValueError
                ids[uid] = len(ids)
                references.append(start + 1)
            elif path == (b"Objects", b"Pose", b"PoseNode", b"Node"):
                if count != 1 or size != 9 or data[start] != ord("L"):
                    raise ValueError
                references.append(start + 1)
            elif path == (b"Connections", b"C"):
                if (count != 3 or size != 25 or data[start:start + 8] != b"S\x02\0\0\0OOL"
                        or data[start + 16] != ord("L")):
                    raise ValueError
                references.extend((start + 8, start + 17))
            if start + size < end:
                visit(start + size, end, path)
            offset = end
        raise ValueError  # A child list must end with the null record.

    visit(27, len(data), ())
    if len(ids) == 1:
        raise ValueError
    for offset in references:
        uid, = struct.unpack_from("<q", data, offset)
        struct.pack_into("<q", data, offset, ids[uid])
    return data


def equivalent(first, second):
    if len(first) != len(second):
        return False
    try:
        return _canonical(bytearray(first)) == _canonical(bytearray(second))
    except (KeyError, ValueError, RecursionError, struct.error):
        return False

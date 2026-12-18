"""Extract the server-negotiated profile; do not resync using an older enum.

Input TSV: tshark -r capture.pcapng -Y "tcp.stream==N && tcp.len>0"
  -T fields -e tcp.srcport -e tcp.seq -e tcp.payload
Output intentionally excludes packet bodies, account identities and tickets.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib


def reassemble(rows):
    pieces = {}
    for sequence, data in rows:
        if sequence in pieces and pieces[sequence] != data:
            # Different packet sizes may retransmit a matching prefix.
            previous = pieces[sequence]
            common = min(len(previous), len(data))
            if previous[:common] != data[:common]:
                raise ValueError("Conflicting TCP retransmission")
            data = max((previous, data), key=len)
        pieces[sequence] = data
    if not pieces:
        raise ValueError("Empty stream")
    start = min(pieces)
    result = bytearray()
    for sequence, data in sorted(pieces.items()):
        offset = sequence - start
        if offset > len(result):
            raise ValueError(f"TCP stream gap at {sequence}")
        overlap = min(len(data), len(result) - offset)
        if result[offset:offset + overlap] != data[:overlap]:
            raise ValueError("Conflicting overlapping TCP data")
        result.extend(data[overlap:])
    return bytes(result)


def login_profile(stream):
    if len(stream) < 92 or struct.unpack_from("<H", stream)[0] != 1002:
        raise ValueError("Stream must start with the real server1002, not a partial capture")
    total = struct.unpack_from("<H", stream, 2)[0]
    if total < 92 or total > len(stream):
        raise ValueError("Incomplete1002")
    inflater = zlib.decompressobj()
    plain = inflater.decompress(stream[90:total], 4093)
    if len(plain) != 4092 or not inflater.eof or inflater.unused_data or inflater.unconsumed_tail:
        raise ValueError("Expected exactly1023 signed32-bit sizes, with no trailing padding")
    sizes = struct.unpack("<1023i", plain)
    if any(size < -1 or size > 65535 for size in sizes):
        raise ValueError("Invalid message size table")
    return sizes, total, plain


def split_server(stream, sizes):
    offset = 0
    rows = []
    while offset < len(stream):
        if offset + 2 > len(stream):
            raise ValueError(f"Partial opcode at {offset}")
        opcode = struct.unpack_from("<H", stream, offset)[0]
        if opcode >= len(sizes) or sizes[opcode] == 0:
            raise ValueError(f"Undefined server opcode{opcode} at {offset}")
        length = sizes[opcode]
        if length == -1:
            if offset + 4 > len(stream):
                raise ValueError("Partial variable frame header")
            length = struct.unpack_from("<H", stream, offset + 2)[0]
            if length < 4:
                raise ValueError("Invalid variable frame size")
        if length < 2 or offset + length > len(stream):
            raise ValueError(f"Incomplete server frame{opcode} at {offset}")
        rows.append(dict(offset=offset, opcode=opcode, length=length))
        offset += length
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tsv", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--server-port", default="8701")
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Use a new output directory; earlier evidence is preserved")
    directions = {}
    for line in args.tsv.read_text(encoding="ascii").splitlines():
        port, sequence, payload = line.split("\t")
        direction = "server" if port == args.server_port else "client"
        directions.setdefault(direction, []).append((int(sequence), bytes.fromhex(payload.replace(":", ""))))
    server = reassemble(directions["server"])
    sizes, total, plain = login_profile(server)
    frames = split_server(server, sizes)
    result = dict(source_sha256=hashlib.sha256(args.tsv.read_bytes()).hexdigest(),
                  server_bytes=len(server), server_frames=len(frames), resync_bytes=0,
                  login_ack_bytes=total, table_sha256=hashlib.sha256(plain).hexdigest(),
                  server_stream_sha256=hashlib.sha256(server).hexdigest(),
                  first_frames=frames[:10], credential_payloads_exported=False)
    args.output.mkdir(parents=True)
    (args.output / "server-sizes.json").write_text(json.dumps(sizes), encoding="utf8")
    (args.output / "frames.json").write_text(json.dumps(frames, indent=2), encoding="utf8")
    (args.output / "summary.json").write_text(json.dumps(result, indent=2), encoding="utf8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()

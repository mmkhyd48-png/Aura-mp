#!/usr/bin/env python3
"""Generate the exact original synthetic map used for the Android SA-MP join smoke test.

No GTA assets, game data or third-party recordings. The IMG contains a single
15-unit triangle mesh, a two-pixel texture and a placeholder actor; it is
solely for protocol, collision and render-path checks, not visual fidelity.
"""
import argparse
import base64
import struct
import zlib
from pathlib import Path

# Compressed original fixture IMG v2: test.dff, paint.txd, male01.dff,
# and male01.txd. These were generated from primitive test geometry.
_IMG_B64 = (
    "eNrt181qwkAQB/DZJFYLhXppkR6Kh57Feuix0kN9ABGPBWEVBBXBHDxKn6JKH8Nz0ffwXbaTdRY3"
    "SSkFoYj8fzBm4iSbDwKz231tNyIiUjYUxf1ZXNODAWUEUp/2hpO4Fs91ph5Kfdwb9euP+RGidD0/"
    "AAAAAPybMscbN39jwsod523JlfRsl19zPHm1T6ldydwhlO1kvTMuDldZNP08Oa5oZxRpSoJout2H"
    "zV8Oudv3pcf28xL/vnvP8CB5yW6N+e29FDla3rllybP3e8FxT/l35uZMgex38KkBAMAJueX4oJ96"
    "fkA3Sbf1alrySzn36J5WIHuNgDtpVUUq6cu7tTaa5w6hHJLtuQAAAHCe6//Vcvnl/uP8OX/XmybW"
    "/wAAAFj/AwAAwN99A4n2mVQ="
)

def create_fixture(directory: Path) -> None:
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "fixture.ide").write_text("objs\n1, Test, Paint, 100, 0\nend\n", encoding="ascii")
    (directory / "fixture.ipl").write_text(
        "inst\n1, Test, 0, 1600, -2500, 13.55, 0, 0, 0, 1, -1\nend\n",
        encoding="ascii",
    )
    (directory / "fixture.img").write_bytes(zlib.decompress(base64.b64decode(_IMG_B64)))
    # COL2 matches the original render mesh: one triangle at z=0
    # in model-local coordinates. IPL places the triangle at the server spawn.
    name = struct.pack("<22sH", b"Test", 1)
    bounds = struct.pack("<10f", -15, -15, 0, 15, 15, 0, 0, 0, 0, 22)
    metadata = bytearray(36)
    struct.pack_into("<HHH", metadata, 0, 0, 0, 1)
    struct.pack_into("<II", metadata, 24, 104, 122)
    vertices = b"".join(
        struct.pack("<hhh", *(v * 128 for v in vertex))
        for vertex in ((-15, -15, 0), (15, -15, 0), (0, 15, 0))
    )
    triangle = struct.pack("<HHHBB", 0, 1, 2, 0, 0)
    payload = name + bounds + metadata + vertices + triangle
    (directory / "fixture.col").write_bytes(b"COL2" + struct.pack("<I", len(payload)) + payload)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    create_fixture(parser.parse_args().directory)

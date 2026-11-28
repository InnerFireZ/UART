#!/usr/bin/env python3
"""Stage the UART install component and create a Debian package without root."""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", default="build-arm64")
    parser.add_argument("--output", default="dist")
    parser.add_argument("--maintainer", default="InnerFireZ <InnerFireZ@users.noreply.github.com>")
    args = parser.parse_args()
    build = (ROOT / args.build).resolve()
    manifest = json.loads((ROOT / "app-builder.json").read_text())
    binary = build / manifest["bin_name"]
    header = binary.read_bytes()[:20]
    if header[:4] != b"\x7fELF" or header[4:6] != b"\x02\x01":
        parser.error("UART must be a little-endian 64-bit ELF executable")
    machine = struct.unpack_from("<H", header, 18)[0]
    if machine != 183:
        parser.error("Only the ARM64 device build may be packaged for the store (ELF machine 183)")
    if "\n" in args.maintainer or "\r" in args.maintainer:
        parser.error("Maintainer must be a single line")
    output = (ROOT / args.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    deb = output / f"{manifest['package_name']}_{manifest['version']}_arm64.deb"
    with tempfile.TemporaryDirectory(prefix="uart-package-") as temp:
        stage = Path(temp)
        stage.chmod(0o755)
        subprocess.run(["cmake", "--install", str(build), "--prefix", "/usr", "--component", "UART", "--strip"],
                       check=True, env={**os.environ, "DESTDIR": temp})
        # Gh0st's slim image retains copyright while excluding other documentation.
        doc = stage / "usr/share/doc/cardputer-uart"
        (doc / "copyright").write_text("\n\n".join(
            name + "\n" + (doc / name).read_text()
            for name in ("LICENSE", "LVGL-LICENSE.txt", "LIBVTERM-LICENSE.txt", "FONT-LICENSE.txt")))
        control = stage / "DEBIAN"
        control.mkdir()
        (control / "control").write_text(
            f"Package: {manifest['package_name']}\nVersion: {manifest['version']}\n"
            f"Architecture: arm64\nMaintainer: {args.maintainer}\n"
            "Section: utils\nPriority: optional\nDepends: libc6 (>= 2.36), libstdc++6, libgcc-s1\n"
            f"Homepage: {manifest['store']['source_repo']}\n"
            "Description: UART serial console for Cardputer Zero\n"
            " Keyboard-driven TTL UART console, hex tools and raw RX captures.\n")
        (control / "control").chmod(0o644)
        subprocess.run(["dpkg-deb", "--root-owner-group", "--build", str(stage), str(deb)], check=True)
    print(deb)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Build a Switch 2 NRO, SD packages and an optional IZ2S App library import."""
from argparse import ArgumentParser
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from assets import Wad
from music_bank import build as build_music

ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.2.0"
COMMON_FLAGS = ["-std=gnu11", "-O2", "-fno-strict-aliasing", "-fwrapv"]
CORE = [ROOT / "native/game.c", ROOT / "native/music.c"]


def run(*args, **kwargs):
    subprocess.run([str(arg) for arg in args], check=True, **kwargs)


def prepare(work):
    work.mkdir(parents=True, exist_ok=True)
    engine = work / "PureDOOM.h"
    shutil.copyfile(ROOT / "vendor/PureDOOM.h", engine)
    for name in ("PureDOOM-movement.patch", "PureDOOM-native.patch", "PureDOOM-widescreen.patch"):
        with (ROOT / "patches" / name).open("rb") as patch:
            run("patch", "--batch", "--silent", "--fuzz=0", engine, stdin=patch)
    romfs = work / "romfs"
    (romfs / "licenses").mkdir(parents=True, exist_ok=True)
    wad = ROOT / "game-data/DOOM1.WAD"
    shutil.copyfile(wad, romfs / "doom1.wad")
    build_music(ROOT, Wad(wad.read_bytes()), engine.read_text(), work)
    shutil.copyfile(work / "music-bank.bin", romfs / "music-bank.bin")
    return romfs


def build_nro(sdk, work, romfs, output, platform=None):
    libounce = sdk / "libounce"
    gcc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    tools = sdk / "tools/bin"
    required = [gcc, libounce / "lib/libounce.a", tools / "nacptool", tools / "elf2nro"]
    for path in required:
        if not path.is_file():
            raise SystemExit(f"SDK file missing: {path}")

    env = {**os.environ, "DEVKITPRO": str(sdk)}
    elf, nacp, icon = (work / f"izdoom.{extension}" for extension in ("elf", "nacp", "jpg"))
    run(gcc, *COMMON_FLAGS, f"-ffile-prefix-map={ROOT}=.", f"-ffile-prefix-map={work}=.",
        "-mcpu=cortex-a78c+crypto", "-mtp=soft", "-fPIE",
        "-ffunction-sections", "-fdata-sections", "-D__SWITCH__", "-D__SWITCH2__",
        "-I", work, "-isystem", libounce / "include", f"-specs={libounce / 'switch.specs'}",
        f"-L{libounce / 'lib'}", *CORE, ROOT / "native/switch.c", "-lounce", "-lm", "-o", elf, env=env)
    run(tools / "nacptool", "--create", "IZDOOM", "IZMYSH", VERSION, nacp)
    run("magick", ROOT / "assets/izdoom-icon.png", "-thumbnail", "256x256", "-background", "#151015",
        "-alpha", "remove", "-gravity", "center", "-extent", "256x256", "-strip", "-quality", 90, icon)

    for path in list((ROOT / "LICENSES").glob("*.txt")) + list((libounce / "licenses").glob("*.txt")):
        shutil.copyfile(path, romfs / "licenses" / path.name)
    shutil.copyfile(ROOT / "LICENSE", romfs / "licenses/IZDOOM-GPL-2.0.txt")
    shutil.copyfile(ROOT / "NOTICE.md", romfs / "licenses/NOTICE.md")

    staging = work / "izdoom.nro"
    run(tools / "elf2nro", elf, staging, f"--nacp={nacp}", f"--icon={icon}", f"--romfsdir={romfs}")
    nro = output / "izdoom.nro"
    shutil.copyfile(staging, nro)
    paths = [(nro, None), (output / f"IZDOOM-v{VERSION}-IZ2S.zip", "iz2s/modules/izdoom/launcher.nro"),
             (output / f"IZDOOM-v{VERSION}-KaiHEN.zip", "switch/izdoom/izdoom.nro")]
    data = nro.read_bytes()
    for path, target in paths:
        if target is None:
            continue
        temp = work / (path.name + ".tmp")
        with ZipFile(temp, "w") as archive:
            archive.writestr(ZipInfo(target), data, ZIP_DEFLATED, compresslevel=9)
        os.replace(temp, path)
    if platform:
        iza = output / "izdoom.iza"
        run("node", ROOT / "tools/package-iza.cjs", platform, nro, iza, VERSION)
        paths.append((iza, None))
    checksums = ""
    for path, _ in paths:
        with path.open("rb") as artifact:
            checksums += f"{hashlib.file_digest(artifact, 'sha256').hexdigest()}  {path.name}\n"
    (output / "SHA256SUMS").write_text(checksums)
    print(checksums, end="")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--devkitpro", type=Path, default=os.environ.get("DEVKITPRO"))
    parser.add_argument("--iz2s-platform", type=Path, default=os.environ.get("IZ2S_PLATFORM_ROOT"),
                        help="IZ2S 0.5.0 installation used to encode and verify the IZA package")
    parser.add_argument("--output", type=Path, default=ROOT / "build/native")
    args = parser.parse_args()
    if args.devkitpro is None:
        parser.error("set DEVKITPRO or supply --devkitpro")
    output = args.output.resolve()
    work = output / "work"
    romfs = prepare(work)
    build_nro(args.devkitpro.resolve(), work, romfs, output, args.iz2s_platform)


if __name__ == "__main__":
    main()

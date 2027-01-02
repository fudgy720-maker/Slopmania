#!/usr/bin/env python3
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET


def run(command, cwd):
    subprocess.run([str(part) for part in command], cwd=cwd, check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sdk", required=True)
    parser.add_argument("--content-id", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--update-content-id", required=True)
    parser.add_argument("--update-output", required=True)
    args = parser.parse_args()

    root = Path.cwd()
    sdk = Path(args.sdk)
    bin_dir = sdk / "bin"
    sdk_lib_dir = sdk / "target/usr/lib"
    mesa_libraries = [
        "libEGL.so.1",
        "libGLESv2.so.2",
        "libvulkan.so.1",
    ]
    mesa_libraries += tuple(sorted(path.name for path in sdk_lib_dir.glob("libgallium-*.so")))
    if len(mesa_libraries) != 4 or any(not (sdk_lib_dir / name).is_file()
                                       for name in mesa_libraries):
        raise SystemExit("PacBrew Mesa runtime is missing; install the ps4-homebrew-mesa port")

    staged_mesa = [root / "sce_module" / name for name in mesa_libraries]
    for source, destination in zip(
        (sdk_lib_dir / name for name in mesa_libraries), staged_mesa
    ):
        sprx = root / "build" / (destination.name + ".sprx")
        run([bin_dir / "orbis-elf2self", "--ptype", "npdrm_dynlib", source, sprx], root)
        shutil.copyfile(sprx, destination)

    required = [
        root / "eboot.bin",
        root / "sce_sys/param.sfo",
        root / "sce_sys/icon0.png",
        root / "sce_module/README.txt",
        root / "sce_module/MESA-LICENSE.txt",
    ]
    required.extend(staged_mesa)
    required.extend(sorted(path for path in (root / "assets").rglob("*") if path.is_file()))
    missing = [str(path.relative_to(root)) for path in required if not path.is_file()]
    if missing:
        raise SystemExit("Package files missing: " + ", ".join(missing))

    gp4 = root / "pkg.gp4"
    run([bin_dir / "orbis-mkgp4", "-c", args.content_id, "-o", gp4,
         *[path.relative_to(root).as_posix() for path in required]], root)
    gp4_text = gp4.read_text(errors="replace")
    for expected in ("eboot.bin", "sce_sys/param.sfo", "sce_module/", "assets/"):
        if expected not in gp4_text:
            raise SystemExit("Generated GP4 does not list required package content: " + expected)
    for library in staged_mesa:
        if library.relative_to(root).as_posix() not in gp4_text:
            raise SystemExit("Generated GP4 omits Mesa runtime library: " + library.name)

    output = Path(args.output)
    run([bin_dir / "orbis-mkpkg", "-o", output, gp4], root)
    if not output.is_file() or output.stat().st_size == 0:
        raise SystemExit("PKG builder did not produce a non-empty package")

    update_root = root / "build/update"
    update_module_dir = update_root / "sce_module"
    update_module_dir.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(root / "eboot.bin", update_root / "eboot.bin")
    for library in staged_mesa:
        shutil.copyfile(library, update_module_dir / library.name)
    update_sfo = update_root / "sce_sys/param.sfo"
    update_sfo.parent.mkdir(parents=True, exist_ok=True)
    run([
        bin_dir / "orbis-mksfo",
        "-i", "APP_TYPE=1", "-i", "ATTRIBUTE=0", "-i", "SYSTEM_VER=1020",
        "-i", "DOWNLOAD_DATA_SIZE=0", "-s", "8", "APP_VER=01.02",
        "-s", "8", "VERSION=01.02", "-s", "4", "CATEGORY=gp",
        "-s", "4", "FORMAT=obs", "-s", "48",
        f"CONTENT_ID={args.update_content_id}", "-s", "12", "TITLE_ID=OSUM00001",
        "-s", "128", "TITLE=osu!mania PS4", update_sfo,
    ], root)

    update_inputs = [
        "eboot.bin",
        "sce_sys/param.sfo",
        *[f"sce_module/{path.name}" for path in staged_mesa],
    ]
    update_gp4 = root / "pkg-update.gp4"
    run([
        bin_dir / "orbis-mkgp4", "-c", args.update_content_id, "-o", update_gp4,
        "-C", update_root, *update_inputs,
    ], root)
    gp4_tree = ET.parse(update_gp4)
    package_node = gp4_tree.getroot().find("./volume/package")
    if package_node is None:
        raise SystemExit("Generated update GP4 is missing its package declaration")
    package_node.set("app_type", "patch")
    gp4_tree.write(update_gp4, encoding="UTF-8", xml_declaration=True)
    update_text = update_gp4.read_text(errors="replace")
    if 'app_type="patch"' not in update_text:
        raise SystemExit("Generated update GP4 is not marked as a patch")
    for path in update_inputs:
        if f'targ_path="{path}"' not in update_text:
            raise SystemExit("Generated update GP4 omits " + path)

    update_output = Path(args.update_output)
    run([bin_dir / "orbis-mkpkg", "-o", update_output, update_gp4], root)
    if not update_output.is_file() or update_output.stat().st_size == 0:
        raise SystemExit("PKG builder did not produce a non-empty update package")
    print("Verified full install and patch update packages with PS4-loadable Mesa SPRX modules")
    print(f"Created {output} ({output.stat().st_size} bytes)")
    print(f"Created update {update_output} ({update_output.stat().st_size} bytes)")


if __name__ == "__main__":
    main()

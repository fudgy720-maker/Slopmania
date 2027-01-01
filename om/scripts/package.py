#!/usr/bin/env python3
import argparse
import filecmp
import os
from pathlib import Path
import shutil
import subprocess
import sys


def run(command, cwd):
    subprocess.run([str(part) for part in command], cwd=cwd, check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sdk", required=True)
    parser.add_argument("--content-id", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    root = Path.cwd()
    sdk = Path(args.sdk)
    bin_dir = sdk / "bin"
    sdk_lib_dir = sdk / "target/usr/lib"
    mesa_libraries = [
        sdk_lib_dir / "libEGL.so.1",
        sdk_lib_dir / "libGLESv2.so.2",
        sdk_lib_dir / "libvulkan.so.1",
    ]
    mesa_libraries.extend(sorted(sdk_lib_dir.glob("libgallium-*.so")))
    if len(mesa_libraries) != 4 or any(not library.is_file() for library in mesa_libraries):
        raise SystemExit("PacBrew Mesa runtime is missing; install the ps4-homebrew-mesa port")

    staged_mesa = []
    for library in mesa_libraries:
        destination = root / "sce_module" / library.name
        if destination.exists():
            if not destination.is_file() or not filecmp.cmp(library, destination, shallow=False):
                raise SystemExit(f"Refusing to overwrite different module: {destination}")
        else:
            shutil.copyfile(library, destination)
        staged_mesa.append(destination)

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
    print("PKG content verified in generated GP4: eboot.bin, param.sfo, Mesa runtime, assets")
    print(f"Created {output} ({output.stat().st_size} bytes)")


if __name__ == "__main__":
    main()

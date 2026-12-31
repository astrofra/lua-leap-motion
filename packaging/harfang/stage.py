"""Assemble the HARFANG hand tracking tutorial from prebuilt components."""

import argparse
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
APP = "Harfang Leap Motion.app"
TUTORIAL = "input_leap_motion.lua"


def run(*args):
    subprocess.run(args, check=True)


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(src, dst)


def stage_assets(src, dst, mac):
    for name in ("cyclo/cyclo.scn", "cyclo/cyclo.geo", "font/default.ttf",
                 "core/pbr/brdf.dds", "core/pbr/probe.hdr.irradiance", "core/pbr/probe.hdr.radiance",
                 "core/shader/pbr.hps", "core/shader/default.hps"):
        copy(src / name, dst / name)

    # Metal and DX11 use identical filenames. Check the actual shader payload.
    marker = b"metal_stdlib" if mac else b"DXBC"
    programs = ["font"] + [f"default_var-{v}_pipe-forward-cfg-{c}" for v in range(4) for c in range(10)]
    for program in programs:
        for ext, header in (("vsb", b"VSH"), ("fsb", b"FSH")):
            name = Path("core/shader") / f"{program}.{ext}"
            data = (src / name).read_bytes()
            if not data.startswith(header) or marker not in data:
                raise ValueError(f"Invalid shader or wrong graphics backend in {src / name}")
            copy(src / name, dst / name)


def stage_licenses(args, dst, version, mac):
    hg, sdk = args.harfang, args.sdk
    for name in ("LICENSE", "LICENSE.GPL3", "LICENSE-3RD-PARTIES"):
        copy(hg / name, dst / f"HARFANG-{name}.txt")
    copy(hg / "extern/glfw/LICENSE.md", dst / "GLFW.md")
    copy(hg / "extern/lua/src/lua.h", dst / "lua.h")
    copy(hg / "extern/OpenXR/LICENSES/Apache-2.0.txt", dst / "Roboto-Apache-2.0.txt")
    copy(PROJECT / "LICENSE", dst / "lua-leap-motion-GPL-3.0.txt")
    copy(sdk / "ThirdPartyNotices.md", dst / "Ultraleap-ThirdPartyNotices.md")
    if mac:
        copy(sdk / "LICENSE.md", dst / "Ultraleap-LICENSE.md")
        copy(sdk / "lib/LICENSE.protobuf", dst / "Ultraleap-protobuf.txt")
    else:
        # The Windows 6.2.0 installer spells the RTF file extension .rft.
        copy(sdk / "LICENSE.rft", dst / "Ultraleap-LICENSE.rtf")
        copy(sdk / "lib/x64/LICENSE.protobuf", dst / "Ultraleap-protobuf.txt")
        if args.llvm_license:
            copy(args.llvm_license, dst / "LLVM.txt")

    revision = subprocess.check_output(["git", "-C", PROJECT, "rev-parse", "HEAD"], text=True).strip()
    run("git", "-C", PROJECT, "archive", "--format=zip", "--prefix=lua-leap-motion/",
        "-o", dst / "lua-leap-motion-source.zip", revision)
    (dst / "Sources.txt").write_text(f"""lua-leap-motion {version} and the tutorial launchers
https://github.com/astrofra/lua-leap-motion/tree/{revision}
See lua-leap-motion-source.zip for the source and build instructions.

HARFANG 3D 4.0.0, Lua 5.4.4 and GLFW
https://github.com/astrofra/harfang3d/tree/v4.0.0

Lua tutorial and original assets
https://github.com/astrofra/harfang3d/tree/1d0cc1b0721445014d05c2b396bf337bbf24db87/tutorials

Roboto Light, copyright 2011 Google Inc. All Rights Reserved.
Distributed under the Apache License, Version 2.0.

Hand tracking by Ultraleap. The included LeapC 6.2.0 client requires
the Ultraleap tracking service and is subject to Ultraleap's terms.
https://www.ultraleap.com/downloads/leap-controller/
""", encoding="utf-8")


def stage_mac(args, folder, version):
    contents = folder / APP / "Contents"
    exe, lib, res = (contents / d for d in ("MacOS", "Frameworks", "Resources"))
    copy(HERE / "run.sh", folder / "run.sh")
    copy(folder / TUTORIAL, res / TUTORIAL)
    copy(args.runtime / "lua", exe / "lua")
    for name in ("harfang.so", "libglfw3.dylib", "liblua54.dylib"):
        copy(args.runtime / name, lib / name)
    copy(args.module / "leap.so", lib / "leap.so")
    copy(args.sdk / "lib/libLeapC.6.dylib", lib / "libLeapC.6.dylib")
    run("install_name_tool", "-rpath", "@loader_path", "@executable_path/../Frameworks", exe / "lua")
    run("install_name_tool", "-rpath", args.sdk / "lib", "@loader_path", lib / "leap.so")
    run("clang", "-O2", "-arch", "arm64", "-mmacosx-version-min=14.0", HERE / "launch.c", "-o", exe / "LeapMotion")
    info = dict(CFBundleExecutable="LeapMotion", CFBundleName="Harfang Leap Motion",
                CFBundleIdentifier="com.harfang3d.tutorial.leapmotion", CFBundleInfoDictionaryVersion="6.0",
                CFBundlePackageType="APPL", CFBundleShortVersionString=version, CFBundleVersion=version,
                CFBundleDevelopmentRegion="en", NSHighResolutionCapable=True, LSMinimumSystemVersion="14.0",
                LSApplicationCategoryType="public.app-category.education")
    if args.icon:
        copy(args.icon, res / "Harfang.icns")
        info["CFBundleIconFile"] = "Harfang.icns"
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    return res


def stage_windows(args, folder):
    binary = folder / "bin"
    copy(HERE / "run.cmd", folder / "run.cmd")
    for name in ("lua.exe", "lua54.dll", "harfang.dll", "glfw3.dll"):
        copy(args.runtime / name, binary / name)
    copy(args.module / "leap.dll", binary / "leap.dll")
    copy(args.sdk / "lib/x64/LeapC.dll", binary / "LeapC.dll")
    for name in ("msvcp140", "msvcp140_2", "concrt140", "vcruntime140", "vcruntime140_1"):
        copy((args.vc_runtime or args.runtime) / (name + ".dll"), binary / (name + ".dll"))
    return folder


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("macos-arm64", "windows-x64"))
    parser.add_argument("--harfang", type=Path, default=PROJECT.parent / "harfang3d", help="HARFANG source checkout")
    parser.add_argument("--assets", type=Path, help="Compiled tutorial resources for this platform")
    parser.add_argument("--runtime", type=Path, required=True, help="HARFANG hg_lua runtime directory")
    parser.add_argument("--module", type=Path, required=True, help="Installed lua-leap-motion directory")
    parser.add_argument("--sdk", type=Path, required=True, help="Ultraleap LeapSDK directory")
    parser.add_argument("--vc-runtime", type=Path, help="Windows x64 CRT directory, defaults to --runtime")
    parser.add_argument("--llvm-license", type=Path, help="LLVM license for an LLVM-MinGW build")
    parser.add_argument("--icon", type=Path, help="Optional macOS .icns file")
    parser.add_argument("--output", type=Path, default=PROJECT / "build/tutorial")
    args = parser.parse_args()
    args.sdk = args.sdk.resolve()
    mac = args.platform == "macos-arm64"
    cmake = (PROJECT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = re.search(r"project\(lua-leap-motion VERSION (\d+\.\d+\.\d+)", cmake).group(1)
    target = args.output.resolve() / f"harfang-leap-motion-{args.platform}"
    if target.exists():
        parser.error(f"{target} already exists. Choose a fresh --output directory.")
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        folder = Path(tmp) / target.name
        tutorials = args.harfang / "tutorials"
        copy(tutorials / TUTORIAL, folder / TUTORIAL)
        data = stage_mac(args, folder, version) if mac else stage_windows(args, folder)
        stage_assets(args.assets or tutorials / "resources_compiled", data / "resources_compiled", mac)
        stage_licenses(args, data / "licenses", version, mac)
        readme = (HERE / "QUICKSTART.txt").read_text(encoding="utf-8").format(
            version=version, graphics="Metal" if mac else "Direct3D 11",
            start=f"On macOS 14 or newer with Apple Silicon, double-click {APP}." if mac
                  else "On Windows x64, double-click run.cmd.",
            restart=("Open Terminal in this folder and run the following command.\n\n"
                     "    sh run.sh\n\nThe app always opens the original copy.") if mac
                    else "Double-click run.cmd again to try your changes.",
            sources="See Contents/Resources/licenses/Sources.txt inside the app." if mac
                    else "See licenses/Sources.txt for details.")
        if not mac:
            readme = readme.replace("\n", "\r\n")
        (folder / "README.txt").write_bytes(readme.encode("utf-8"))
        folder.rename(target)
    print(target)


if __name__ == "__main__":
    main()

# Packaging the HARFANG tutorial

`stage.py` assembles a folder for one platform. It copies the editable [Lua tutorial](https://github.com/astrofra/harfang3d/blob/1d0cc1b0721445014d05c2b396bf337bbf24db87/tutorials/input_leap_motion.lua), the runtime libraries, the compiled assets it uses, the launchers and the licence notices. The source ZIP in `licenses` comes from the current lua-leap-motion Git commit. Use a clean checkout matching the module you built.

Run the commands below from the lua-leap-motion repository with Python 3.9 or later and Git. Use a sibling [HARFANG checkout](https://github.com/astrofra/harfang3d/tree/1d0cc1b0721445014d05c2b396bf337bbf24db87) with submodules initialized, or pass its path with `--harfang`. Build and install [lua-leap-motion](../../README.md#build-from-source) first. Use the Lua runtime and asset compiler from HARFANG 4.0.0 and the LeapSDK folder from Hyperion 6.2.0.

## macOS 14 or later on Apple Silicon

Use the installed `leap.so` and the same SDK path used to build it. The launcher requires the Xcode command line tools. Pass `--icon path/to/icon.icns` to set an application icon.

```sh
../install/assetc/assetc -platform osx -api MTL ../harfang3d/tutorials/resources build/metal
python3 packaging/harfang/stage.py macos-arm64 \
  --assets build/metal --runtime ../install/lua_bullet/hg_lua \
  --module ../install/lua-leap-motion \
  --sdk "/Applications/Ultraleap Hand Tracking.app/Contents/LeapSDK"
```

Staging adjusts library paths in the copied binaries. Sign the nested binaries and app before running the bundle. Keep distribution signing and notarization separate from staging. After signing, check that the app launches its built-in tutorial and `sh run.sh` picks up changes to the external file.

## Windows x64

The example uses PowerShell and assumes `assetc.exe` is on PATH. Set `$crt` to the directory containing the x64 Visual C++ runtime DLLs. For builds made with LLVM-MinGW, pass its licence file with `--llvm-license`.

```powershell
assetc.exe -platform windows -api DX11 ../harfang3d/tutorials/resources build/dx11
python packaging/harfang/stage.py windows-x64 `
  --assets build/dx11 --runtime ../install/lua_bullet/hg_lua `
  --module installs --sdk "$env:ProgramFiles/Ultraleap/LeapSDK" `
  --vc-runtime "$crt"
```

Run `run.cmd` from the staged folder. Check that the frame number advances and that bringing a hand into view displays the skeleton.

## Distribution

The default destination is `build/tutorial/harfang-leap-motion-<platform>`. Use `--output` to choose a different parent directory. The script refuses to overwrite an existing folder and checks the graphics backend of each shader.

Review the redistribution terms for the bundled components before publishing. Archive the entire folder, preserving the macOS app and executable permissions. The tracking service must be installed separately on the destination machine.

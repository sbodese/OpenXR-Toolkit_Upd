# How to build OpenXR Toolkit (incl. CAS upscaling)

CAS upscaling is already enabled in the code on `main` (commit `75a03dd`), but not in any released version.
Building from source gives you a layer where **Performance → Upscaling → CAS** is selectable.

## Prerequisites

| Tool | Notes |
|---|---|
| Visual Studio 2019 or 2022 | Workloads "Desktop development with C++" (toolset **v142** must be installed) and ".NET desktop development" |
| Microsoft Visual Studio Installer Projects | VS extension, **only** needed for the MSI (step 5) |
| Python 3 on `PATH` | Pre-build runs `framework\dispatch_generator.py` |
| Git | Submodules |

All commands below run in PowerShell from the repository root.
`MSBuild.exe` can be located with:

```powershell
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest `
    -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe
```

## 1. Get the dependencies (submodules)

```powershell
git submodule update --init
```

## 2. Restore NuGet packages (Detours, fmt, WIL)

```powershell
& $msbuild XR_APILAYER_MBUCCHIA_toolkit\XR_APILAYER_MBUCCHIA_toolkit.vcxproj -t:restore `
    -p:RestorePackagesConfig=true -p:Configuration=Release -p:Platform=x64
```

(Alternative: `nuget restore OpenXR-Toolkit.sln` if `nuget.exe` is on `PATH`.)

## 3. Optional: set a version

Create `version.info` in the repository root (not committed, see `RELEASING.md`):

```
major=1
minor=2
patch=0
pretty_name=CAS-Preview
```

Without it the build keeps the version strings currently in `layer.h` / `resource.rc`.
Note: the pre-build step rewrites these tracked files in place; revert them with
`git checkout -- XR_APILAYER_MBUCCHIA_toolkit/layer.h XR_APILAYER_MBUCCHIA_toolkit/resource.rc` before committing.

## 4. Build the layer

```powershell
& $msbuild XR_APILAYER_MBUCCHIA_toolkit\XR_APILAYER_MBUCCHIA_toolkit.vcxproj `
    -p:Configuration=Release -p:Platform=x64 -m
```

Output in `bin\x64\Release\`:
- `XR_APILAYER_MBUCCHIA_toolkit.dll`, `XR_APILAYER_MBUCCHIA_toolkit.json`
- `shaders\` (incl. `CAS.hlsl`, compiled at runtime)
- `Install-Layer.ps1`, `Uninstall-Layer.ps1`

DLLs are only signed when the environment variable `PFX_PASSWORD` is set; unsigned is fine for local use.

## 5. Optional: build the MSI installer

Requires the Installer Projects extension.

1. Update the label in `installer/README.rtf` and the `Version` property of the `installer` project
   (choose *Yes* when asked to update the product code).
2. Build the whole solution with `devenv` (MSBuild cannot build `.vdproj`):

```powershell
$devenv = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property productPath
& ($devenv -replace 'devenv.exe$','devenv.com') OpenXR-Toolkit.sln /Build "Release|x64"
```

Output: `installer\output\OpenXR-Toolkit.msi`.

## 6. Install for testing

1. Uninstall the released OpenXR Toolkit (or disable it in the companion app) so the layer isn't loaded twice.
2. Run `bin\x64\Release\Install-Layer.ps1` (asks for admin rights, registers the layer under
   `HKLM\Software\Khronos\OpenXR\1\ApiLayers\Implicit`). Undo with `Uninstall-Layer.ps1`.
3. Start the game, open the menu with **Ctrl+F2** → Performance → Upscaling → **CAS**; set Size and Sharpness.
   Keep Size **≥ 50 %** – below that CAS exceeds AMD's 4× area limit (see `casUpscalingCheck.md`, task CAS-1).
4. Check the log: `%LOCALAPPDATA%\OpenXR-Toolkit\logs\XR_APILAYER_MBUCCHIA_toolkit.log`.

## Known issues

- CI (`.github/workflows/msbuild.yml`) currently fails because `actions/upload-artifact@v2` is retired
  (`taskPlan.md`, CI-1).
- `main` also contains the foveated-rendering regressions R-1/R-2 (`taskPlan.md`).

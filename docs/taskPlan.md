# Task plan

*Created 2026-11-27 against `main` (`6b9ecb6`).*

Every task ends with a build of the layer (`msbuild … /p:Configuration=Release /p:Platform=x64`), the verification
listed, and **one commit per task** (style: see `AGENTS.md`). There is no automated test suite, so "headset test"
means a manual run with the layer installed via `Install-Layer.ps1`.

Legend: ✅ = finding verified in the code, ○ = reported by review, not yet re-verified (check before fixing).

## Progress

| Task | Status | Commit |
|---|---|---|
| R-1 VRS mask out-of-bounds read | done, unit tested (`tests/UnitTests`) | `5ae3fe6` |
| R-4 D3D11 `RSSetViewports` hook not detached | done (attach/detach generated from one list; not unit-testable without a D3D device) | `1407486` |
| R-8 D3D12 descriptor / timer leak | done, unit tested (`SlotAllocator`) | `9a0d483` |
| Unit test project | added | `a8a4cdd` |
| Version 1.4.0 (CAS-Preview) | `version.info` + installer version; local build packaged in `bin\dist\` (unsigned, no MSI) | `5c21064` |

All three fixes still need a headset test (D3D11 + D3D12 app, fixed and eye-tracked foveated rendering, swapchain
recreation / repeated session start).

---

## 1. CAS upscaling

Details and rationale: [`casUpscalingCheck.md`](casUpscalingCheck.md).

| ID | Task | Files | Verify |
|---|---|---|---|
| CAS-1 | Enforce AMD's 4× area limit: menu Size/Anamorphic 50–200 % when CAS is selected; clamp with `CasSupportScaling()` in `layer.cpp` and `Log()` it | `menu.cpp`, `layer.cpp` | Select CAS → slider stops at 50 %; registry value 25 → log shows clamp |
| CAS-2 | Use the FP16 path when `IsDeviceSupportingFP16()` is true, FP32 fallback | `cas.cpp` | GPU time in Advanced overlay vs. before; no visual change |
| CAS-3 | *(Optional)* own `ffx_a.h` copy for CAS | `.vcxproj` post-build, `CAS.hlsl`, `cas.cpp` | Shaders compile; FSR and CAS both work |
| CAS-4 | Headset test matrix (D3D11/D3D12, sRGB/non-sRGB, VPRT, 50/67/77/100 %, anamorphic, Reload Shaders, OpenComposite) | – | Results recorded in this file |
| CAS-5 | Document CAS upscaling and its 2× limit | `docs/feature.md`, release notes | – |

---

## 2. Technical review and improvements

Results of the full code review (layer, D3D backends, VRS, input/eye tracking, framework, tools, CI/installer).
Ordered by priority; work top-down.

### 2.1 Regressions and crashes (priority 1)

| ID | Finding | Location | Fix | Verify | |
|---|---|---|---|---|---|
| R-1 | VRS mask loop runs `std::size(mask.mask)+1` = 4 iterations; without eye tracking `eye` is not wrapped → `m_gazeLocation[3]` / `m_Rates` out of bounds. Regression from `080794c` | `vrs.cpp:875`, `:1099` | Loop per view only; always `eye %= ViewCount`; also check `m_Rates[i][3]` at `:634` | Fixed and eye-tracked foveated, D3D11 + D3D12, Developer "show eye gaze" | ✅ |
| R-2 | Shader combines rates with `min()`, but `SHADING_RATE_CULL` is the largest value → "Cull outer mask (HAM)" never applies. Regression from `080794c` | `VRS.hlsl:94` | Special-case cull (cull wins) before `min()` | HAM cull visible with VRS debug overlay | ✅ |
| R-3 | `restore()` calls `CSGetUnorderedAccessViews` instead of `CSSetUnorderedAccessViews` → app compute UAVs not restored, references leak | `d3d11.cpp:249` | Use `CSSet…` with saved views/counts | D3D11 app using compute (e.g. MSFS DX11) with upscaling on | ✅ |
| R-4 | `RSSetViewports` hook attached but not detached → crash after layer unload | `d3d11.cpp:1639-1664` | Detach it in `uninitializeInterceptor` | Start/stop session repeatedly; exit app cleanly | ✅ |
| R-5 | `m_hasPerformanceCounterKHR = !isVive;` overwrites the extension check → null call of `xrConvertWin32PerformanceCounterToTimeKHR` | `layer.cpp:252`, `:498` | `&& !isVive` instead of assignment | Runtime without the extension + prediction dampening on | ✅ |
| R-6 | `CHECK_XRCMD` in the dummy-instance path outside any `try`; outer `try` catches only `std::runtime_error` → exception escapes into the loader | `framework/dispatch.cpp:150-206`, `:276` | Wrap in `try`, catch `std::exception`/`...`, return `XR_ERROR_RUNTIME_FAILURE` and call `ResetInstance` | Force failure (bad runtime) → app gets error, no crash | ✅ |
| R-7 | Projection layer rewrite assumes 2 views → out of bounds for quad-view apps | `layer.cpp:2650-2671` | Handle `viewCount` generically or skip processing for ≠2 views | Varjo quad-view app (or log check) | ○ |
| R-8 | D3D12 descriptor heaps and timestamp slots never freed, overflow only `assert`ed; `resolveQueries` can overflow `m_queryBuffer[512]` | `d3d12.cpp` | Free-list for descriptors/queries, runtime bounds check | Recreate swapchains repeatedly with D3D12 debug layer | ○ |

### 2.2 Security (priority 1)

| ID | Finding | Location | Fix | |
|---|---|---|---|---|
| S-1 | Hand-tracking UDP config socket bound to `INADDR_ANY:10001`, no authentication; `std::string line(buffer)` without NUL terminator; joint indices from cfg/UDP not range-checked | `hand2controller.cpp ~195-210, 428-433` | Bind to `127.0.0.1`, enable only in developer mode, terminate buffer with received length, validate all indices | ✅ |
| S-2 | Signing certificates (`comodo.pfx`, `selfsigncert.pfx`) and `signtool.exe` committed | `installer/` | Move certs to CI secrets, remove from repo, consider certificate rotation; use SDK signtool | ○ |
| S-3 | signtool without `/fd sha256` and `/tr` timestamp | `.vcxproj`, CI | Add SHA-256 digest and RFC 3161 timestamp | ○ |

### 2.3 CI (priority 1)

| ID | Finding | Fix | |
|---|---|---|---|
| CI-1 | `actions/upload-artifact@v2` retired → CI fails; `checkout@v2`, `setup-python@v2.3.1`, Python 3.8 outdated | Update to current major versions and a supported Python | ✅ |
| CI-2 | `${{env.GITHUB_WORKSPACE}}` is always empty | Use `${{ github.workspace }}` | ○ |

### 2.4 Correctness – medium (priority 2)

| ID | Finding | Location | |
|---|---|---|---|
| M-1 | Two settings changed within ~1 s: registry watcher refresh reverts the pending delayed write; `m_needRefresh` data race | `config.cpp:241-253` | logic ✅ |
| M-2 | Negative mip-map bias: `MinLOD -= ceilf(bias)` gives `MinLOD = 1` → blurrier textures (affects all upscalers) | `d3d11.cpp:1976` | ✅ |
| M-3 | D3D12 single upload buffer without fence → constants shared between eyes/passes (VRS mirror, CA per eye) | `d3d12.cpp` | ○ |
| M-4 | D3D12 command allocators reset without fence check | `d3d12.cpp` | ○ |
| M-5 | `onCopyTexture` uses src description for dst | `d3d12.cpp:2266` | ○ |
| M-6 | D3D12 RTV map stores raw pointers without AddRef | `d3d12.cpp` | ○ |
| M-7 | D3D hooks: installed before construction completes, no try/catch in hook bodies, not thread-safe; `saveContext` misses OM UAVs | `d3d11.cpp`, `d3d12.cpp` | ○ |
| M-8 | VRS state shared across D3D11 contexts; `maskDoubleWide` wrong resource state on D3D12 | `vrs.cpp` | ○ |
| M-9 | Turbo mode timeout calls `xrBeginFrame` anyway and blocks callbacks | `layer.cpp` | ○ |
| M-10 | `xrEndFrame` no cleanup on exception; `m_posesForFrame` overwritten by every `xrLocateViews` | `layer.cpp` | ○ |
| M-11 | Eye-tracker action set attach can break apps that attach their own action sets later | `layer.cpp` | ○ |
| M-12 | Cylinder/equirect/cube composition layers never copied back | `layer.cpp` | ○ |
| M-13 | Pinch mapped to `Gesture::Squeeze` | `hand2controller.cpp:866` | ✅ |
| M-14 | Hand tracking: `operator[]` creates phantom sub-actions, stale `m_preferredBaseSpace` across sessions, dangling pointer into deque, `CHECK_HRCMD` on an `XrResult` | `hand2controller.cpp` | ○ |
| M-15 | `if (!eye_data)` tests the enum instead of the parameter | `eyetracker.cpp:519` | ✅ |
| M-16 | Pimax callbacks never unregistered (use-after-free), data races; base destructor calls virtual `endSession` | `eyetracker.cpp` | ○ |
| M-17 | `RegSetString` size from UTF-8 length; ANSI module path treated as UTF-8 | `utilities.cpp` | ✅ |
| M-18 | `g_bypass` never reset; failure path doesn't call `ResetInstance`; `getenv("LOCALAPPDATA")` not null-checked; loader version check too strict | `framework/dispatch.cpp`, `entry.cpp` | ○ |
| M-19 | Logging not thread-safe (`std::localtime`, unlocked stream) | `log.cpp` | ○ |
| M-20 | Frame analyzer ForwardRender heuristic can mislabel eyes | `frameanalyzer.cpp` | ○ |
| M-21 | Installer custom action: layer reorder non-atomic, forces layer enabled; `Install-Layer.ps1` re-enables Ultraleap and ignores exit code | `companion/CustomSetupActions.cs`, `scripts/Install-Layer.ps1` | ○ |
| M-22 | Pre-build `sed -i` edits tracked files, unquoted paths, masked errorlevel | `.vcxproj` | ○ |
| M-23 | Companion: one bad registry key aborts the app list | `companion/Form1.cs` | ○ |

### 2.5 Low priority (priority 3)

| ID | Finding | Location | |
|---|---|---|---|
| L-1 | Off-by-one `visibility[std::min(v, size)]` | `layer.cpp:3129` | ✅ |
| L-2 | 5 s async wait not bounded; `xrGetVisibilityMaskKHR` returns success when capacity too small; visibility-mask events injected without the extension; `formats[0]` used blindly in `createMenuSwapchain` | `layer.cpp` | ○ |
| L-3 | Green gain change not detected | `imageprocess.cpp` | ○ |
| L-4 | Timeouts array indexed without bounds check; stale state after "Restore defaults" | `menu.cpp` | ○ |
| L-5 | Shader compile failure kills the session (should disable the feature) | upscalers / `d3d1x.cpp` | ○ |
| L-6 | FSR/NIS run on linear (sRGB-decoded) data | `nis.cpp`, `fsr.cpp` | ○ |
| L-7 | Log file truncated on each start | `entry.cpp` | ○ |
| L-8 | Companion: update message always empty, `Split('(')` app-name bug, CLI always exits 0, User-Agent "PimaxXR/Updated" | `companion/` | ○ |
| L-9 | Mapping tool: parse crash on bad input, `UdpClient` leak | `mappingstool/Form1.cs` | ○ |

### 2.6 Maintainability (priority 3)

| ID | Improvement | Location | |
|---|---|---|---|
| I-1 | Copy-paste bug: checks `xrCreateInstance` where message says `xrDestroyInstance` | `framework/dispatch_generator.py:50` | ✅ |
| I-2 | `g_traceGlobal` declared but `g_traceActivity` defined | `log.h` | ○ |
| I-3 | Replace the 6× repeated `NIS \|\| FSR \|\| CAS` checks with one helper (`isUpscalerType()`) – also simplifies CAS-1 | `layer.cpp` | ○ |
| I-4 | Split `xrEndFrame` (~750 lines) into upscale / post-process / menu / overlay steps | `layer.cpp` | ○ |
| I-5 | Reduce duplicated D3D11/D3D12 code; name hook offset constants; unnamed fence events | `d3d11.cpp`, `d3d12.cpp` | ○ |
| I-6 | Duplicate `SAMPLE_HDR_OUTPUT` define | `fsr.cpp` | ○ |
| I-7 | Add `version.info` to `.gitignore` | `.gitignore` | ○ |

---

## 3. Suggested order

1. **2.1 + 2.3** – fix regressions/crashes and get CI green (each fix individually testable).
2. **2.2** – security (S-1 code, S-2/S-3 need the maintainer's signing setup).
3. **1. CAS-1 … CAS-2** – combined with I-3 helper.
4. **2.4** – medium items, D3D12 synchronisation (M-3, M-4) as one block.
5. **CAS-4 / CAS-5** – headset validation and docs, together with a release.
6. **2.5 + 2.6** – low priority and refactoring.

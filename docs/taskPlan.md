# Task plan

*Created 2026-11-27 against `main` (`6b9ecb6`). Re-verified 2026-11-27 against `main` (`b7bae86`).*

Every task ends with a build of the layer (`msbuild … /p:Configuration=Release /p:Platform=x64`), the verification
listed, and **one commit per task** (style: see `AGENTS.md`). There is no automated test suite, so "headset test"
means a manual run with the layer installed via `Install-Layer.ps1`.

---

# Reviews and findings

This section is the single place where **all** review findings are consolidated: the original full code review
(layer, D3D11/D3D12 backends, VRS, input/eye tracking, framework, tools, CI/installer), the CAS upscaling review
([`casUpscalingCheck.md`](casUpscalingCheck.md)), and the verification pass that re-checked every row against the
source at `b7bae86`.

## Status marks

| Mark | Meaning |
|---|---|
| ✅ | Fix is present in the code (verified by reading the code at `b7bae86`) |
| ❌ | Previously marked ✅, but the fix is **not** in the code — the bug is still there |
| ○ | Confirmed open in the current code (re-verified) |
| ~ | Partially addressed; what remains is described in the row |
| — | Not an issue on re-inspection (wrong finding, or already fixed before the plan was written) |
| ? | Reported, but not re-verified (needs a GPU/headset run or the maintainer's signing setup) |

## Verification pass (2026-11-27, `b7bae86`)

The whole layer, the framework, the D3D11/D3D12 backends, VRS, input/eye tracking, the C# tools and the CI/installer
files were re-read to check every row below. **The most important result: 12 findings that this document had marked ✅
are not fixed in the code.** Nothing was fixed in this pass; the document was only corrected so that work does not get
skipped.

### Claimed done, but the bug is still in the code (❌)

| ID | Where the bug still is |
|---|---|
| R-2 | `VRS.hlsl:94` still does `min(u_Output[pos], rate)`; no cull special-case → "Cull outer mask (HAM)" still has no effect |
| R-3 | `d3d11.cpp:260` still calls `CSGetUnorderedAccessViews` in `restore()` (the saved UAVs are read into a local array and thrown away) |
| R-5 | `layer.cpp:498` still `m_hasPerformanceCounterKHR = !isVive;` (assignment, overwrites the extension check) |
| R-6 | `framework/dispatch.cpp:278/308/332` still only `catch (std::runtime_error&)`; `...`/`std::exception` still escape to the loader |
| S-1 | `hand2controller.cpp:204` still binds `INADDR_ANY:10001`; no developer-mode gate; joint indices from cfg/UDP still unvalidated (`:621` uses `m_config.gripJointIndex` unchecked) |
| CI-1 | `.github/workflows/msbuild.yml` still uses `actions/checkout@v2`, `setup-python@v2.3.1`, `upload-artifact@v2`, Python 3.8 |
| M-2 | `d3d11.cpp:1944` still `desc.MinLOD -= std::ceilf(m_mipMapBias);` → `MinLOD = 1` for a `-1` bias |
| M-13 | `hand2controller.cpp:867` still maps pinch to `Gesture::Squeeze` |
| M-15 | `eyetracker.cpp:520` still tests `if (!eye_data)` (the enum) instead of the `eyeData` parameter |
| M-17 | `utilities.cpp:142` still passes `2 * (stringValue.length() + 1)` bytes for the converted wide string |
| L-1 | `layer.cpp:3130-3131` still uses `std::size(visibility)` instead of `std::size(visibility) - 1` as the clamp |
| I-1 | `framework/dispatch_generator.py:50` still checks `xrCreateInstance` in the `xrDestroyInstance` message |

Checked and **correct**: R-1, R-4, R-8, M-1 (ignore-list logic), and `L-7` is a non-issue (log opened with
`ios_base::ate`). `I-7` must **not** be implemented as written: `version.info` is tracked on purpose (the pre-build step
reads it); what should be ignored instead is `installer/*.pfx` and `signtool.exe` (see S-2).

Method/limits of this pass: everything above was verified by reading the code. Items that can only be judged on a
GPU/headset (`M-8`, `M-20`, part of `M-3`/`M-4`, `I-5`, `I-6`, `L-5`, `L-6`, and all "headset test" columns) are marked
`?`.

### New findings from this pass

| ID | Finding | Location |
|---|---|---|
| N-1 | Exceptions escape from `xrEndFrame` into the host application: `throw std::runtime_error("Swapchain is not registered")` (twice) plus every `CHECK_XRCMD`/`CHECK_HRCMD` in the frame path. Nothing wraps `xrEndFrame`, so a bad swapchain or a failed GPU call terminates the game instead of disabling a feature. Fix once, in `xrEndFrame` (this also closes M-10): wrap the body in `try/catch`, log, and submit the frame unprocessed | `layer.cpp:2687`, `:3007`, whole `xrEndFrame` `:2550-3295` |
| N-2 | The hand-tracking config UDP datagram is silently truncated at 100 bytes (`char buffer[100]`), so a mapping-tool update with a long line is cut mid-statement and then parsed. Also no `MSG_TRUNC` / length check | `hand2controller.cpp:425-434` |
| N-3 | `D3D11ContextState::restore()` restores only the CS UAV slots; the OM UAV slots saved/used through `OMSetRenderTargetsAndUnorderedAccessViews` are never restored (the hook is installed, the state is not) — extends M-7 | `d3d11.cpp:178-184`, `:255-261` |
| N-4 | The loader negotiation rejects any loader whose `maxInterfaceVersion` is **newer** than the one the layer was built against (`maxInterfaceVersion > XR_CURRENT_LOADER_API_LAYER_VERSION` is a hard failure), so a future loader makes the layer silently disappear. Accept `>=` and only require `max >= our` / `min <= our` | `framework/entry.cpp:108` |

## 1. Regressions and crashes (priority 1)

| ID | Finding | Location | Fix | Status |
|---|---|---|---|---|
| R-1 | VRS mask loop ran `std::size(mask.mask)+1` = 4 iterations; without eye tracking `eye` was not wrapped → `m_gazeLocation[3]` / `m_Rates` out of bounds. Regression from `080794c` | `vrs.cpp:875`, `:1099` | Loop per view only; always `eye %= ViewCount`; also check `m_Rates[i][3]` at `:634` | ✅ `vrsmaskpasses.h::GetMaskPasses()` returns only valid indices, arrays are `ViewCount + 1` |
| R-2 | Shader combines rates with `min()`, but `SHADING_RATE_CULL` is the largest value → "Cull outer mask (HAM)" never applies. Regression from `080794c` | `VRS.hlsl:94` | Special-case cull (cull wins) before `min()` | ❌ still `min()` at `VRS.hlsl:94` |
| R-3 | `restore()` calls `CSGetUnorderedAccessViews` instead of `CSSetUnorderedAccessViews` → app compute UAVs not restored, references leak | `d3d11.cpp:249` | Use `CSSet…` with saved views/counts | ❌ still `CSGetUnorderedAccessViews` at `d3d11.cpp:260` |
| R-4 | `RSSetViewports` hook attached but not detached → crash after layer unload | `d3d11.cpp:1639-1664` | Detach it in `uninitializeInterceptor` | ✅ `D3D11_CONTEXT_HOOKS(X)` used by both init and `uninitializeInterceptor()` (`:44`, `:1610`, `:1625`) |
| R-5 | `m_hasPerformanceCounterKHR = !isVive;` overwrites the extension check → null call of `xrConvertWin32PerformanceCounterToTimeKHR` | `layer.cpp:252`, `:498` | `&& !isVive` instead of assignment | ❌ `layer.cpp:498` unchanged |
| R-6 | `CHECK_XRCMD` in the dummy-instance path outside any `try`; outer `try` catches only `std::runtime_error` → exception escapes into the loader | `framework/dispatch.cpp:150-206`, `:276` | Wrap in `try`, catch `std::exception`/`...`, return `XR_ERROR_RUNTIME_FAILURE` and call `ResetInstance` | ❌ only `catch (std::runtime_error&)` (`:278`, `:308`, `:332`) |
| R-7 | Projection layer rewrite assumes 2 views → out of bounds for quad-view apps | `layer.cpp:2650-2671` | Handle `viewCount` generically or skip processing for ≠2 views | ○ `layer.cpp:2652` builds a 2-element `std::array`, `:2671` guards with `assert` only (compiled out in Release), `*proj` keeps `viewCount` — quad-view submits 4 views → OOB read |
| R-8 | D3D12 descriptor heaps and timestamp slots never freed, overflow only `assert`ed; `resolveQueries` can overflow `m_queryBuffer[512]` | `d3d12.cpp` | Free-list for descriptors/queries, runtime bounds check | ✅ `slotallocator.h` + `advanceEpoch()` (`:1233-1240`) + `m_timerSlots.free()` (`:1481`) + `static_assert` (`:1474`) |

## 2. Security (priority 1)

| ID | Finding | Location | Fix | Status |
|---|---|---|---|---|
| S-1 | Hand-tracking UDP config socket bound to `INADDR_ANY:10001`, no authentication; `std::string line(buffer)` without NUL terminator; joint indices from cfg/UDP not range-checked | `hand2controller.cpp:204`, `:428-433` | Bind to `127.0.0.1`, enable only in developer mode, terminate buffer with received length, validate all indices | ❌ `INADDR_ANY` (`:204`); no dev-mode gate; `gripJointIndex`/`aimJointIndex`/`custom1*` from `std::stoi` (`:1123-1135`) indexed unchecked (`:621`). Note: `buffer` is zero-initialised each iteration, so the string *is* NUL-terminated within 100 bytes — the remaining real issues are the open socket, the missing index validation and the truncation (N-2) |
| S-2 | Signing certificates (`comodo.pfx`, `selfsigncert.pfx`) and `signtool.exe` committed | `installer/` | Move certs to CI secrets, remove from repo, consider certificate rotation; use SDK signtool | ○ all three are still tracked (`git ls-files installer`); `installer/.gitignore` only ignores `Output/` |
| S-3 | signtool without `/fd sha256` and `/tr` timestamp | `.vcxproj`, CI | Add SHA-256 digest and RFC 3161 timestamp | ○ `…vcxproj:104,105,184,185` and `msbuild.yml` sign without `/fd`/`/tr` |

## 3. CI (priority 1)

| ID | Finding | Fix | Status |
|---|---|---|---|
| CI-1 | `actions/upload-artifact@v2` retired → CI fails; `checkout@v2`, `setup-python@v2.3.1`, Python 3.8 outdated | Update to current major versions and a supported Python | ❌ workflow unchanged (`checkout@v2`, `setup-python@v2.3.1`, `upload-artifact@v2`, `python-version: 3.8`) |
| CI-2 | `${{env.GITHUB_WORKSPACE}}` is always empty | Use `${{ github.workspace }}` | ○ used as `working-directory` in 3 steps |

## 4. Correctness – medium (priority 2)

| ID | Finding | Location | Status |
|---|---|---|---|
| M-1 | Two settings changed within ~1 s: registry watcher refresh reverts the pending delayed write; `m_needRefresh` data race | `config.cpp:241-253` | ~ the ignore-list logic is in place (`tick()` `:82-113`), but `m_needRefresh` is still a plain `bool` written from the watcher thread (`:63`) and read in `tick()` → still a data race (use `std::atomic_bool`) |
| M-2 | Negative mip-map bias: `MinLOD -= ceilf(bias)` gives `MinLOD = 1` → blurrier textures (affects all upscalers) | `d3d11.cpp:1976` | ❌ now at `d3d11.cpp:1944`, unchanged |
| M-3 | D3D12 single upload buffer without fence → constants shared between eyes/passes (VRS mirror, CA per eye) | `d3d12.cpp` | ○ one `m_uploadBuffer` per `IShaderBuffer` (`:466-508`, `:803-807`), `Map`+`memcpy`+`UpdateSubresources` with no fence/ring |
| M-4 | D3D12 command allocators reset without fence check | `d3d12.cpp` | ○ `:1255` resets the allocator right after `ExecuteCommandLists`, only `flushContext(blocking)` waits |
| M-5 | `onCopyTexture` uses src description for dst | `d3d12.cpp:2266` | ○ now `:2355` — `const D3D12_RESOURCE_DESC& destinationTextureDesc = pSrcResource->GetDesc();` |
| M-6 | D3D12 RTV map stores raw pointers without AddRef | `d3d12.cpp` | ○ `:2271` `insert_or_assign(handle, std::make_pair(resource, resourceDesc))` with the raw `ID3D12Resource*` |
| M-7 | D3D hooks: installed before construction completes, no try/catch in hook bodies, not thread-safe; `saveContext` misses OM UAVs | `d3d11.cpp`, `d3d12.cpp` | ~ installation is now deliberately delayed (`:910-1021`), so "before construction completes" is no longer accurate; still no `try/catch` in the hook bodies, still not thread-safe, and OM UAVs are still not saved/restored (N-3) |
| M-8 | VRS state shared across D3D11 contexts; `maskDoubleWide` wrong resource state on D3D12 | `vrs.cpp` | ? not verifiable by reading; the class keeps one `m_Rates`/`m_renderScales` per upscaler instance (`:1075`), i.e. still per-device, not per-context |
| M-9 | Turbo mode timeout calls `xrBeginFrame` anyway and blocks callbacks | `layer.cpp` | ○ `:3254-3260` — on `wait_for(1s)` timeout `m_asyncWaitPromise` is kept **and** `xrBeginFrame` is still called |
| M-10 | `xrEndFrame` no cleanup on exception; `m_posesForFrame` overwritten by every `xrLocateViews` | `layer.cpp` | ○ no `try` in `xrEndFrame` (see N-1 for the concrete crash path); `:1713-1716`/`:1815-1816` still overwrite `m_posesForFrame` from every `xrLocateViews` |
| M-11 | Eye-tracker action set attach can break apps that attach their own action sets later | `layer.cpp` | ○ `:1291-1308` appends the eye-tracker action set to the app's attach call (inherent OpenXR limitation, needs an app-side workaround decision) |
| M-12 | Cylinder/equirect/cube composition layers never copied back | `layer.cpp` | ○ only `PROJECTION` (`:2638`) and `QUAD` (`:2985`) are handled; every non-depth swapchain gets a separate `appTexture` (`:1200`), so any other layer type submits the *empty* runtime texture |
| M-13 | Pinch mapped to `Gesture::Squeeze` | `hand2controller.cpp:866` | ❌ still `Gesture::Squeeze` at `:867` |
| M-14 | Hand tracking: `operator[]` creates phantom sub-actions, stale `m_preferredBaseSpace` across sessions, dangling pointer into deque, `CHECK_HRCMD` on an `XrResult` | `hand2controller.cpp` | ○ `m_actions` now uses `find` (`:309`, `:356`), but `CHECK_HRCMD` is still used on `xrStringToPath` (`:216-220`), `endSession()` (`:404-418`) never resets `m_preferredBaseSpace` (`:666` is its only write), cfg joint indices still unvalidated (see S-1) |
| M-15 | `if (!eye_data)` tests the enum instead of the parameter | `eyetracker.cpp:519` | ❌ `eyetracker.cpp:520` unchanged (`eyeData` is the parameter) |
| M-16 | Pimax callbacks never unregistered (use-after-free), data races; base destructor calls virtual `endSession` | `eyetracker.cpp` | ○ `aSeeVR_register_callback` ×3 (`:440-442`) with no matching unregister; `endSession()` only calls `aSeeVR_stop()` (`:458-461`); base dtor calls the virtual `endSession()` (`:49`) |
| M-17 | `RegSetString` size from UTF-8 length; ANSI module path treated as UTF-8 | `utilities.cpp` | ❌ `:142` still `2 * (stringValue.length() + 1)` for the `utf8_to_wide()` buffer (over-reads for non-ASCII values) |
| M-18 | `g_bypass` never reset; failure path doesn't call `ResetInstance`; `getenv("LOCALAPPDATA")` not null-checked; loader version check too strict | `framework/dispatch.cpp`, `entry.cpp` | ○ `getenv` used unchecked (`entry.cpp:76`), `maxInterfaceVersion >` rejected (`:108`, see N-4), `g_bypass` set once (`dispatch.cpp:86`) and never cleared (`:39`); `ResetInstance()` *is* called on the failure path (`:306`) |
| M-19 | Logging not thread-safe (`std::localtime`, unlocked stream) | `log.cpp` | ○ `log.cpp:42-51` — `std::localtime` + unguarded `logStream` (also used from the stats path, `layer.cpp:2391`) |
| M-20 | Frame analyzer ForwardRender heuristic can mislabel eyes | `frameanalyzer.cpp` | ? heuristic logic unchanged (`:65-91`); needs a misrendering repro |
| M-21 | Installer custom action: layer reorder non-atomic, forces layer enabled; `Install-Layer.ps1` re-enables Ultraleap and ignores exit code | `companion/CustomSetupActions.cs`, `scripts/Install-Layer.ps1` | ○ all four sub-findings confirmed (`CustomSetupActions.cs:28-83`, delete-then-recreate, `SetValue(jsonPath, 0)`; `Install-Layer.ps1:19,23,29`) |
| M-22 | Pre-build `sed -i` edits tracked files, unquoted paths, masked errorlevel | `.vcxproj` | ○ `:121-129` / `:201-209` — `sed -i` rewrites the tracked `layer.h` and `resource.rc`; paths unquoted; failures not checked |
| M-23 | Companion: one bad registry key aborts the app list | `companion/Form1.cs` | ○ `Form1.cs:101-113` inside a single `try` (`:78`); `OpenSubKey` result dereferenced unchecked |

## 5. Low priority (priority 3)

| ID | Finding | Location | Status |
|---|---|---|---|
| L-1 | Off-by-one `visibility[std::min(v, size)]` | `layer.cpp:3129` | ❌ now `:3130-3131`, still `std::size(visibility)` |
| L-2 | 5 s async wait not bounded; `xrGetVisibilityMaskKHR` returns success when capacity too small; visibility-mask events injected without the extension; `formats[0]` used blindly in `createMenuSwapchain` | `layer.cpp` | ~ async wait is now bounded to 1 s (`:3254`, which also introduced M-9); events are gated on `m_hasVisibilityMaskKHR` (`:772`, `:866`); `formats[0]` still used blindly (`createMenuSwapchain`, `:3342`); capacity handling not re-verified |
| L-3 | Green gain change not detected | `imageprocess.cpp` | ○ `:133` still only checks `SettingPostColorGainR`/`B` |
| L-4 | Timeouts array indexed without bounds check; stale state after "Restore defaults" | `menu.cpp` | ○ `:374-376` `timeouts[getValue(SettingMenuTimeout)]` on a 4-element array, value comes from the registry |
| L-5 | Shader compile failure kills the session (should disable the feature) | upscalers / `d3d1x.cpp` | ? not re-verified |
| L-6 | FSR/NIS run on linear (sRGB-decoded) data | `nis.cpp`, `fsr.cpp` | ? not re-verified |
| L-7 | Log file truncated on each start | `entry.cpp` | — not an issue: opened with `std::ios_base::ate` (`entry.cpp:86`) |
| L-8 | Companion: update message always empty, `Split('(')` app-name bug, CLI always exits 0, User-Agent "PimaxXR/Updated" | `companion/` | ~ three of four confirmed (`Form1.cs:835-836` shows `"null"`, `:785` `Split('(')`, `:348` User-Agent); CLI exit code is **correct** (`Program.cs` `Usage()` → `Environment.Exit(1)`) |
| L-9 | Mapping tool: parse crash on bad input, `UdpClient` leak | `mappingstool/Form1.cs` | ○ `ParseVec`/`ParseEuler` (`:792-805`) and `new UdpClient()` without dispose (`:718-721`); `loadMenuItem_Click` has `finally` but no `catch` |

## 6. Maintainability (priority 3)

| ID | Improvement | Location | Status |
|---|---|---|---|
| I-1 | Copy-paste bug: checks `xrCreateInstance` where message says `xrDestroyInstance` | `framework/dispatch_generator.py:50` | ❌ unchanged |
| I-2 | `g_traceGlobal` declared but `g_traceActivity` defined | `log.h` | ○ `log.h:61` declares `g_traceGlobal`, `log.cpp:36` defines `g_traceActivity` |
| I-3 | Replace the 6× repeated `NIS \|\| FSR \|\| CAS` checks with one helper (`isUpscalerType()`) – also simplifies CAS-1 | `layer.cpp` | ○ still 6 literal checks (`:703`, `:738`, `:1075`, `:2438`, `:2764`, `:2802`) |
| I-4 | Split `xrEndFrame` (~750 lines) into upscale / post-process / menu / overlay steps | `layer.cpp` | ○ still one function, `:2550-3295` (~745 lines) |
| I-5 | Reduce duplicated D3D11/D3D12 code; name hook offset constants; unnamed fence events | `d3d11.cpp`, `d3d12.cpp` | ? partly done for the hook list (`D3D11_CONTEXT_HOOKS` macro names the offsets), rest not re-verified |
| I-6 | Duplicate `SAMPLE_HDR_OUTPUT` define | `fsr.cpp` | ? not re-verified |
| I-7 | Add `version.info` to `.gitignore` | `.gitignore` | — do **not** do this: `version.info` is tracked on purpose (the pre-build step reads it). What should be ignored instead is `installer/*.pfx` and `signtool.exe` (S-2) |

## 7. CAS upscaling (feature review)

Details and rationale: [`casUpscalingCheck.md`](casUpscalingCheck.md).

| ID | Task | Files | Verify | Status |
|---|---|---|---|---|
| CAS-1 | Enforce AMD's 4× area limit: menu Size/Anamorphic 50–200 % when CAS is selected; clamp with `CasSupportScaling()` in `layer.cpp` and `Log()` it | `menu.cpp`, `layer.cpp` | Select CAS → slider stops at 50 %; registry value 25 → log shows clamp | ○ not implemented (no `CasSupportScaling()` anywhere) |
| CAS-2 | Use the FP16 path when `IsDeviceSupportingFP16()` is true, FP32 fallback | `cas.cpp` | GPU time in Advanced overlay vs. before; no visual change | ○ not implemented (`cas.cpp:114` hard-codes `CAS_SAMPLE_FP16 = 0`) |
| CAS-3 | *(Optional)* own `ffx_a.h` copy for CAS | `.vcxproj` post-build, `CAS.hlsl`, `cas.cpp` | Shaders compile; FSR and CAS both work | ○ |
| CAS-4 | Headset test matrix (D3D11/D3D12, sRGB/non-sRGB, VPRT, 50/67/77/100 %, anamorphic, Reload Shaders, OpenComposite) | – | Results recorded in this file | ○ |
| CAS-5 | Document CAS upscaling and its 2× limit | `docs/feature.md`, release notes | – | ○ |

Notes from the verification pass: `m_isSharpenOnly` is captured when the upscaler is constructed (session start) and
feeds `CAS_SAMPLE_SHARPEN_ONLY` / the FSR input choice, but the menu already tells the user to restart the VR session
for scaling changes, so this is *not* a bug — only the upscaler is created in `xrCreateSession` (`layer.cpp:711-734`).

---

# Progress

| Task | Status | Commit |
|---|---|---|
| R-1 VRS mask out-of-bounds read | ✅ fixed + unit tested (`vrsmaskpasses.h`) | `65e6d85` |
| R-4 D3D11 `RSSetViewports` hook not detached | ✅ fixed (attach/detach generated from one macro) | `96a20fb` |
| R-8 D3D12 descriptor / timer leak | ✅ fixed (`SlotAllocator` + epochs, `static_assert` on the query buffer) | `453e9e2` |
| Unit test project | ✅ added | `475696d` |
| Version 1.4.0 (CAS-Preview) | ✅ `version.info` + installer version; local build packaged in `bin\dist\` (unsigned, no MSI) | `38d0271` |
| Verification pass over all findings | done (document only, no code change) | — |

The three fixes still need a headset test (D3D11 + D3D12 app, fixed and eye-tracked foveated rendering, swapchain
recreation / repeated session start).

---

# Suggested order

1. **Crashes and regressions: R-3, R-2, R-5, R-6, plus S-1 and CI-1** – they were believed fixed but are
   crashes/regressions/security, and CI is red (each fix individually testable).
2. **N-1, R-7, M-2, L-1** – small, isolated correctness patches in the frame path.
3. **M-13, M-15, M-17, I-1** – one-liners.
4. **Security (S-2, S-3)** – needs the maintainer's signing setup.
5. **CAS-1 … CAS-2** – combined with the I-3 helper.
6. **The M-items** – medium items, D3D12 synchronisation (M-3, M-4) as one block.
7. **CAS-4 / CAS-5** – headset validation and docs, together with a release.
8. **The L- and I-items** – low priority and refactoring.

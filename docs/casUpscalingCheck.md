# CAS upscaling – status check and implementation plan

*Checked on 2026-11-27 against `main` (`6b9ecb6`).*

## Summary

CAS (AMD FidelityFX Contrast Adaptive Sharpening) **upscaling is already implemented**, not only prepared.
It was enabled by commit `75a03dd` ("re-enable CAS upscaling and fix black screen issue", March 2023).
That commit is **after the last release tag** (`git describe` → `1.1.0-204-g6b9ecb6`), so it has never shipped in a
release, and there is no evidence it was validated in a headset.

## What already works

| Area | Status |
|---|---|
| `cas.cpp` | `CASUpscaler` supports scaling and sharpen-only. Sharpen-only is used when Size = 100 % and anamorphic is off (`m_isSharpenOnly`). Calls `CasSetup()` with input/output sizes and the `sharpness` setting. |
| `CAS.hlsl` | AMD sample compute shader. Contains both the FP32 and FP16 paths; `CAS_SAMPLE_SHARPEN_ONLY` selects the mode. |
| `layer.cpp` | CAS is treated like NIS/FSR everywhere: reduced recommended render size (`xrEnumerateViewConfigurationViews`), smaller swapchains (`xrCreateSwapchain`), mip-map bias, corrected `imageRect` offsets/extents, upscale pass in `xrEndFrame`. |
| `menu.cpp` | When CAS is selected, Size / Anamorphic / Sharpness / Mip-map bias are shown. |

## Gaps found

1. **CAS scaling limit is not enforced (bug).**
   AMD defines `CAS_AREA_LIMIT 4.0` and `CasSupportScaling()` in `external/FidelityFX-CAS/ffx-cas/ffx_cas.h`
   (max. 4× pixel area ≈ 2× per axis). The menu allows Size 25–400 %; per `GetScaledInputSize()` both 25 % and
   400 % mean ¼ resolution per axis = **16× area**. Below 50 % (or above 200 %) CAS runs far outside its design range
   → blurry / artifacting output.
2. **FP16 path unused.** `cas.cpp` hard-codes `CAS_SAMPLE_FP16 = 0`, although the shader supports the packed FP16
   path and `IsDeviceSupportingFP16()` exists in `factories.h`. Optional performance gain, not a bug.
3. **Shared `ffx_a.h` dependency.** The post-build step only copies FSR's `ffx_a.h` into `shaders\`, and the include
   path order picks FSR's copy for C++ too. `ffx_cas.h` was written against its own (older) `ffx_a.h`. It works today,
   but an FSR submodule update could silently break CAS.
4. **No validation.** No automated tests; no record of headset testing for the D3D12 path, VPRT (texture array)
   swapchains or sRGB formats.
5. **Not documented** for users (website / README / release notes).

Not CAS-specific (same pattern in NIS/FSR): the constant buffer is shared between both eyes and uploaded every frame
(`// TODO: We can use an IShaderBuffer cache per swapchain`). Harmless today since both eyes have identical sizes.

## Implementation plan

| Step | Change | Files | Effort |
|---|---|---|---|
| 1 | **Enforce the area limit.** In the menu, restrict the Size and Anamorphic sliders to 50–200 % when CAS is selected. In `layer.cpp`, when creating the CAS upscaler, check with `CasSupportScaling()`; if over the limit, clamp to 2× per axis and `Log()` it. | `menu.cpp`, `layer.cpp` | small |
| 2 | **Enable FP16** when `IsDeviceSupportingFP16(m_device)` is true (keep FP32 fallback). Thread-group math stays the same (16×16 region per group). | `cas.cpp` | small |
| 3 | *(Optional)* Give CAS its own `ffx_a.h` copy (e.g. `shaders\cas\`) to decouple it from the FSR submodule. | `.vcxproj` post-build, `CAS.hlsl`, `cas.cpp` | small |
| 4 | **Headset test matrix:** D3D11 + D3D12 apps; sRGB and non-sRGB swapchains; VPRT/texture-array path; Size 50 / 67 / 77 / 100 %; anamorphic; both eyes; Reload Shaders (developer tab); GPU time vs. NIS/FSR in the Advanced overlay; OpenComposite. | – | main effort |
| 5 | **Document** CAS upscaling and its 2× limit in `docs/feature.md`, user docs and release notes. | docs | small |

Steps 1–2 are small code changes; most of the effort is the headset validation in step 4.

## References

- `XR_APILAYER_MBUCCHIA_toolkit/cas.cpp`, `XR_APILAYER_MBUCCHIA_toolkit/CAS.hlsl`
- `XR_APILAYER_MBUCCHIA_toolkit/layer.cpp` (search `ScalingType::CAS`)
- `XR_APILAYER_MBUCCHIA_toolkit/menu.cpp` (`setupPerformanceTab`)
- `XR_APILAYER_MBUCCHIA_toolkit/utilities.cpp` (`GetScaledInputSize`, `GetScaledDimensions`)
- `external/FidelityFX-CAS/ffx-cas/ffx_cas.h` (`CAS_AREA_LIMIT`, `CasSupportScaling`)
- Commit `75a03dd`

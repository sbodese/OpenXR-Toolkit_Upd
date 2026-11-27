# OpenXR Toolkit – Feature list

Inventory of the features currently implemented in the code base (`XR_APILAYER_MBUCCHIA_toolkit/`).
Features are configured per application through the in-headset menu (tabs: **Performance**, **Appearance**,
**Inputs**, **System**, **Menu**, **Developer**) and stored in `HKCU\SOFTWARE\OpenXR_Toolkit\<app>`.
Registry keys are given in `code font`. *Expert* = only visible with "Show expert settings".

Supported: Windows x64, Direct3D 11 and Direct3D 12 applications.

---

## 1. Upscaling & sharpening  (Performance tab → "Upscaling/Sharpening")

| Option | Values | Key | Default |
|---|---|---|---|
| Algorithm | Off, **NIS** (NVIDIA Image Scaling), **FSR** (AMD FidelityFX Super Resolution 1.0), **CAS** (AMD FidelityFX Contrast Adaptive Sharpening) | `scaling_type` | Off |
| Size (proportional) | 25 % – 400 % of the display resolution | `scaling` | 100 % |
| Anamorphic | separate width / height scale | `anamorphic` | off (-100) |
| **Sharpness** | 0 – 100 % | `sharpness` | 20 % |
| Mip-map bias *(Expert, D3D11 only, shown when size ≠ 100 %)* | Off, Anisotropic, All | `mipmap_bias` | Anisotropic (Off under OpenComposite) |

### Sharpening behaviour
- The layer lowers the render resolution reported to the app (`xrEnumerateViewConfigurationViews`), then upscales
  the swapchain images in `xrEndFrame` with the selected algorithm.
- **Sharpen-only mode:** when Size = 100 % and anamorphic is off, no upscaling is done and only the sharpening pass
  runs. All three algorithms support this:
  | Algorithm | Upscale pass | Sharpen-only pass | How `sharpness` is applied |
  |---|---|---|---|
  | NIS (`nis.cpp`) | `NIS_Scaler` compute shader | `NISSharpen` compute shader | passed to `NVScalerUpdateConfig` / `NVSharpenUpdateConfig` |
  | FSR (`fsr.cpp`) | EASU (upscale) + RCAS (sharpen) | RCAS only | RCAS attenuation = `1 - sharpness` |
  | CAS (`cas.cpp`) | CAS with scaling | `CAS_SAMPLE_SHARPEN_ONLY` | passed to `CasSetup` (clamped 0–1) |
- Shaders (`NIS.hlsl`, `FSR.hlsl`, `CAS.hlsl`) are compiled at runtime from the install folder's `shaders\` directory.
- Mip-map bias: adjusts texture LOD bias on the app's D3D11 samplers (via Detours hooks) to compensate for the
  lower render resolution.

## 2. Foveated rendering (Performance tab)

Variable Rate Shading (`vrs.cpp`, `VRS.hlsl`). Label is "Fixed foveated rendering", or "Foveated rendering" when an
eye tracker is available.

- **Requirements:** D3D11 → NVIDIA GPU with VRS support (via NVAPI); D3D12 → VRS Tier 2 GPU.
- **Modes** (`vrs`): Off, **Preset**, **Custom**.
  - Preset: Mode = Performance / Quality (`vrs_quality`), Pattern = Wide / Balanced / Narrow (`vrs_pattern`).
  - Custom: inner / middle / outer resolution (1x, 1/2, 1/4, 1/8, 1/16, Cull), inner / outer ring size,
    prefer horizontal or vertical resolution, horizontal scale, horizontal / vertical offset, left/right bias.
- **Eye tracking** (dynamic foveated rendering): ring center follows the gaze; eye projection distance
  (`eye_projection`, default 2 m).
- **Cull outer mask (HAM)**: skip shading in the hidden-area mask (`vrs_cull_mask`).
- **Kill switch** (safe mode only): disables the D3D API interceptor (`disable_interceptor`).
- Frame analyzer (`frameanalyzer.cpp`) detects per-eye render passes so VRS is only applied to the right targets.

## 3. Performance & frame pacing (Performance tab)

| Feature | Description | Key |
|---|---|---|
| Overlay | None / FPS / Advanced (CPU/GPU timings, headroom) / Developer | `overlay` |
| Target frame rate | Shows headroom vs. a target FPS in the overlay | `target_rate`, `target_rate2` |
| Frame rate throttling | Caps the app frame rate (15 – max, Off) | `frame_throttle` |
| Turbo mode *(Experimental)* | Runs `xrWaitFrame` asynchronously to remove blocking | `turbo` |
| Record statistics | Writes CSV to `%LOCALAPPDATA%\OpenXR-Toolkit\stats\` | `record_stats` |
| High-rate statistics *(Expert)* | Per-frame instead of per-second stats | `high_rate_stats` |

## 4. Appearance / post-processing (Appearance tab, `imageprocess.cpp`, `postprocess.hlsl`)

| Feature | Values | Key |
|---|---|---|
| Post processing | Off / On (/ CA correction when enabled) | `post_process` |
| Sun glasses | None / Light / Dark / Night | `post_sunglasses` |
| Contrast, Brightness, Exposure, Saturation, Vibrance, Highlights, Shadows | sliders | `post_contrast`, `post_brightness`, `post_exposure`, `post_saturation`, `post_vibrance`, `post_highlights`, `post_shadows` |
| Color gains R / G / B | sliders | `post_gain_r/g/b` |
| Chromatic aberration correction | red / blue channel scale (hidden unless `allow_ca_correction`) | `post_ca_r`, `post_ca_b` |
| World scale | 0.1 % – 1000 % (changes IPD / ICD) | `world_scale` |

## 5. Inputs (Inputs tab)

| Feature | Description | Key |
|---|---|---|
| Over-prediction reduction | Dampens pose prediction (needs `XR_KHR_win32_convert_performance_counter_time`) | `prediction_dampen` |
| Controller emulation (hand tracking) | Off / Both / Left / Right — maps `XR_EXT_hand_tracking` gestures to controller input; per-app mapping `.cfg` files (`mappings/`, `%LOCALAPPDATA%\…\configs\`) | `enable_hand_tracking` |
| Hand skeleton | Hidden / Bright / Medium / Dark / Darker skin tone | `hand_visibility` |
| Hand occlusion | Occlude hands with app depth (only if the app submits depth) | `hand_occlusion` |
| Controller timeout | 0 (always on) – 60 s | `hand_timeout` |

Hand tracking sources: any runtime/layer exposing `XR_EXT_hand_tracking` (e.g. WMR, Ultraleap).

## 6. Eye tracking (`eyetracker.cpp`)

Used by dynamic foveated rendering. Supported sources:
- `XR_EXT_eye_gaze_interaction` (e.g. Varjo, HP Reverb G2 Omnicept via runtime)
- `XR_FB_eye_tracking_social` (Meta Quest Pro)
- HP Omnicept SDK (direct)
- Pimax / Droolon via aSeeVR client (`droolon_port`, default 5347)

## 7. System (System tab)

| Feature | Description | Key |
|---|---|---|
| Override resolution | Force per-eye display resolution | `override_resolution`, `resolution_height` |
| Motion reprojection *(WMR only)* | Default / Off / On, plus lock rate (Unlocked, 45, 30, 22.5 fps) | `motion_reprojection`, `motion_reprojection_rate` |
| Field of view | Simple (one slider) or Advanced (up, down, left/left, left/right, right/left, right/right), 50 – 100 % | `fov_type`, `fov*` |
| Zoom | 1x – 150x | `zoom` |
| Blind eye | None / Left / Right — blank one eye | `blind_eye` |
| Disable mask (HAM) *(Expert)* | Remove the hidden-area mesh | `disable_ham` |

## 8. Screenshots

- Hotkey **Ctrl+F12** (configurable `key_screenshot`), enabled with `enable_screenshot`.
- Formats: DDS, **PNG** (default), JPG, BMP (`screenshot_fileformat`); eye selection (`screenshot_eye`).
- Saved to `%LOCALAPPDATA%\OpenXR-Toolkit\screenshots\` (`utils/ScreenGrab11/12`).

## 9. In-headset menu (Menu tab, `menu.cpp`)

- Hotkeys: **Ctrl+F2** open/next, **Ctrl+F1 / Ctrl+F3** decrease/increase (Shift = faster); keys and modifiers configurable
  (`key_menu`, `key_left`, `key_right`, `key_up`, `ctrl_modifier`, `alt_modifier`).
- Options: show expert settings, font size, menu timeout, menu distance, opacity, legacy menu mode, menu eye offset,
  overlay clock and position, restore defaults.

## 10. Developer tab (only when `HKLM\SOFTWARE\OpenXR_Toolkit\developer = 1`)

Simulate canting, force VPRT path, VRS scale filter, simulate eye tracker with controller, show eye gaze,
debug CPU/GPU load, reload shaders.

## 11. Companion app & tools

- **Companion app** (`companion/`): enable/disable the layer, safe mode, per-app enable/bypass and reset,
  open logs/screenshots, start/stop ETW tracing.
- **Mapping tool** (`mappingstool/`): edit hand-tracking gesture → controller `.cfg` mappings.
- **Safe mode** (`HKLM\SOFTWARE\OpenXR_Toolkit\safe_mode`): ignores all saved settings (defaults only, nothing
  persisted) and disables the D3D API interceptor, for troubleshooting.

## 12. Diagnostics

- Log file: `%LOCALAPPDATA%\OpenXR-Toolkit\logs\XR_APILAYER_MBUCCHIA_toolkit.log`.
- ETW provider `OpenXRToolkit`, WPR profiles `scripts/OXRTK.wprp`, `scripts/OXRTK_WMR.wprp`.

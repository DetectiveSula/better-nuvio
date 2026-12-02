# Implemented rendering improvements

Practical implementation in the isolated Samsung Debug core, based on the
installed bootstrap's frozen source. No TV connection, deployment, TPK,
production checkout changes, commit or push was made. Direct EGL stays separate
and experimental. The normal API11 GLView presentation backend is retained.

## Integrated changes

**Retain unchanged subtitle-outline layers.** The original renderer stamps each
outline eight times into a scratch framebuffer and composites it. With two
different-width subtitle lines, that scratch texture also changes size twice
per frame. The new implementation retains up to four masks, capped at 2 MiB
total nominal RGBA storage. A line must remain at the same position across
consecutive text frames before admission. Fades still composite at their current
alpha; animations and update clocks continue normally.

Keys include the immutable text texture, dimensions, exact position and scale.
Text texture deletion/replacement changes the cache revision. Cache clearing
releases targets. Moving/fractional layouts, transforms, HDR, group opacity,
unusual renderer state, foreign textures, allocation failure and oversized masks
keep the original path. No resolution or visual setting is reduced. The two
measured retained masks use 381,672 bytes (0.364 MiB), in addition to the original
scratch target if it has been used. Cache admission is bounded and requires no
timer, polling loop or frame-rate adjustment.

**Remove a redundant profile-wall clear.** In the eligible default rendering
state, the profile layer's first operation already clears its entire target
opaque black. It now omits the preceding transparent clear. The original mini
API and fallback remain for other state/callers. Target dimensions, wall motion,
glass invalidation and shaders are unchanged.

**Enable the locally validated, quality-preserving work-admission paths in this
Debug core.** Existing clipped-draw omission, animation preparation and file-index
controls now start enabled, and remain reversible through their existing runtime
controls. Clipping omits only a wholly invisible final draw submission; material,
hash, capture and state side effects still execute.

Focused animation file reading/mapping/decoder preparation runs on the existing
bounded worker. The render-side cache-file check now uses a nonblocking index
lookup. An unready/busy index means pending, keeps normal background demand alive,
and does not fall back to synchronous file probing or falsely trigger an eviction
redownload. Pending animation metadata is reported as pending. The normal enabled
path avoids the repeated file open/seek/close and full-file preparation hazard;
the old paths remain available when controls are disabled. This does not remove
every file operation elsewhere in the application, nor prove GIF preparation
caused the historical stall.

The previously confirmed navigation-test repair is included. Native core updates,
accounts, settings, host input handling, player/video integration, presentation
policy, glass quality and previous fixes retain the installed bootstrap behaviour.
The cache is a renderer implementation change; the runtime flags are not a new
autonomous FPS-based quality governor.

## Measured local results

Apple M5, macOS OpenGL, 1920×1080 offscreen output. Each comparison uses five
alternating-order paired batches of 240 frames after warmup. No per-frame
readback or finish is used in throughput samples; each batch ends with a GPU
drain. These are saturated microbenchmarks, not presented FPS or TV GPU timings.

| Workload | Original → integrated | Interpretation |
| --- | --- | --- |
| Two unchanged outlined lines: draw calls/frame | 18 → 2 | Reuse removes the repeated sixteen glyph stamps. |
| Same workload: texture allocations/frame | 2 → 0 | Retained framebuffer/texture reuse removes alternating-width reallocation. |
| Same workload: framebuffer binds/frame | 8 → 0 | No per-frame mask bake after admission. |
| Same workload: drained batch ms/frame, median | 0.2243 → 0.0199 | Strong local benefit for this narrow workload, not a whole-app speed-up. |
| Glass over the unchanged outlines: draw calls/frame | 20 → 4 | Existing glass appearance/cache behaviour is retained; no blur-quality change. |
| Same glass workload: drained batch ms/frame, median | 0.5626 → 0.1707 | Local benefit from retained text layers. No reduction in required glass effects is claimed. |
| Moving text and group-opacity cases | Identical draw, clear, query, framebuffer-bind and allocation counts | Original path used; no cache churn or claimed acceleration. |
| Profile layer: clear calls/frame in synthetic scene | 3.5 → 2.5 | Exactly one redundant clear removed; other work unchanged. |
| Same profile scene: drained batch ms/frame, median | 0.5319 → 0.5143 | Small local timing gain; driver/hardware sensitivity remains. |

Early moving-text samples exposed a regression. The final stable-position
admission rule rejects that use: the final benchmark asserts that GPU operation
and allocation counts match the original for moving/unsupported cases. This
avoids promoting a broad cache solely from the stationary result.

## Render-target ring benchmark: not enabled

The earlier 108 matching frames established local visual parity, not speed.
The existing single target already persists between frames; the ring changes
resource reuse distance rather than eliminating per-frame allocation.

| Metric | One target | Three-target ring |
| --- | --- | --- |
| Nominal RGBA target storage | 3.516 MiB | 10.547 MiB |
| Target creation plus drain, median | 0.0646 ms | 0.0805 ms |
| Drained batch ms/frame, median | 0.4747 | 0.4841 |
| CPU submission ms/frame, median | 0.3989 | 0.4153 |
| Draw calls/frame | 15.5 | 15.5 |
| Steady-state texture allocations | 0 | 0 |
| Mac process peak RSS, median | 95,567,872 bytes | 95,633,408 bytes |

The ring won only one of five paired throughput trials and requires another
7,372,800 nominal target bytes. It stays optional in the separate prototype;
it is not enabled or linked into the optimized core. Process RSS does not measure
GPU residency: the driver can defer backing allocation or charge it elsewhere.
Target byte accounting excludes driver overhead/compression. No S90C memory or
timing claim is inferred from these Mac observations.

## Regression evidence

- Exact RGBA parity for 96 outline frames covering two lines, alpha fades,
  fractional positions, glass overlays, group opacity, transforms, scale and
  scissor; text texture deletion/replacement checked separately.
- Exact RGBA parity for 108 profile-clear frames; identical glass capture and
  blur-pass counts in all six cases, including partial opacity and video holes.
- All five existing clipping comparisons pass with zero changed pixels/alpha;
  the synthetic offscreen cases retain the expected skipped submissions.
- Actual outline admission/LRU/lifetime/failure/budget logic passes ASan/UBSan
  with a fake GPU. Actual graphical outline paths pass UBSan. The graphical
  ASan executable aborted before application output and is **not** marked passed.
- Existing GIF decoder and animated WebP tests pass ASan/UBSan. The injected
  file-read test measured approximately 3005 ms blocking in the original path,
  versus at most 0.064 ms asynchronous polling in that run; nine decoded frames
  and their delays match. Stale-focus/runtime-disable checks pass.
- Index busy/unready, exact 512/513-byte threshold and eviction tests pass
  ASan/UBSan. A held index mutex returns pending without waiting.
- All 23 Python tests, native automation/HTTP sanitizer fixtures and 30 .NET
  host checks pass. These are local fixtures, not new TV crash-recovery evidence.
- The ARMv7 softfp Debug library builds, requires GLIBC 2.28, retains all host
  ABI exports, and has no new EGL dependency. The nine changed native source
  files reproduce from the frozen bootstrap plus the saved integration script
  and repaired automation source.

No general draw-call sorting, shader/atlas rewrite or scene-graph replacement is
integrated. The current material uniforms and blending order constrain batching;
the measured win comes from removing repeated compatible work entirely. Existing
uniform/binding shadows and glass capture reuse are preserved. More aggressive
glass reuse or caching animated walls would require assumptions about changing
content, so neither is introduced.

## Review artifacts and limits

`build/samsung-lab/implementation/` contains:

- `libnuvio-s90c-local-optimised-arm.so`: built optimized Debug native core.
- `optimised-debug-source-changes.zip` and `improvements.patch`: isolated native
  source changes, without signing keys, local properties or account data.
- `build-manifest.json`: exact library/source hashes and ABI verification.
- `benchmark-summary.json`: structured metrics, raw-log hashes and test boundaries.
- Raw paired timing/operation samples, pixel results and sanitizer/regression logs.

`apply-improvements.py` integrates the changes into an isolated bootstrap tree
and refuses a Git checkout. `summarise-improvements.py` checks the measurements,
assembles review artifacts and performs no publication or device action.

This is an implemented and built local optimization candidate, not a measured
S90C performance release. Samsung driver scheduling, physical input latency,
memory residency and frame pacing remain hardware-specific uncertainties. The
historical three-second draw remains unattributed; the implementation removes a
source-proven blocking opportunity without claiming that it caused that event.
No VSync or presentation-backend change is included. No deployment, installation
or further manual TV testing is requested.

# Samsung presentation architecture review

Subsequent practical implementation and benchmarks are documented in
[IMPLEMENTATION-REVIEW.md](IMPLEMENTATION-REVIEW.md). The ring is not enabled in
the optimized core; measured retained-layer and work-reduction changes are.

1 December 2026. Offline investigation; TV disconnected at the user's request.
No reconnection, installation, new TPK, native deployment, commit, push or
release was performed in this increment. Shared application sources and the
installed renderer remain untouched. Experiments live in `architectures/` and
disposable source copies. This report supersedes older documents' current-state
claims; their historical measurements remain valid.

## Decision

**Retain Nuvio's renderer and API11 GLView as the stable fallback.** Replacing
the renderer is unnecessary to explore presentation improvements: Android
already runs the same renderer through SDL's native EGL path. Two distinct
alternatives are worth separating:

1. DALi's isolated direct-rendering GLView backend could avoid its native-image
   queue without introducing a second top-level window. This is the most
   promising integration route, but availability and context-transfer semantics
   on this firmware are unverified.
2. An exclusively owned native EGL window can run GLES without GLView. The local
   prototype works. Providing that window safely on this retail TV remains an
   unsolved platform integration requirement, not a missing `eglSwapBuffers` call.

Neither route is enabled automatically. A shader rewrite, Vulkan port, new UI
framework or second GLWindow is not justified by the evidence. No measured S90C
speed-up or stable replacement-backend build is claimed.

## What the collected S90C evidence establishes

| Observation | Conclusion and boundary |
| --- | --- |
| Initial Home idle: 59.082 FPS, frame p95 17.839 ms | Rules out a universal application/platform 50 FPS ceiling. Counts application frames, not panel scan-out. |
| Settings/login historical mean 20 ms, with approximately 16.7/33.3 ms frame groups | Missed/withheld turns can produce this average; a fixed 20 ms timer is not established. |
| Five-second no-draw control: 300 skipped draws; one straddling window has 252 callback gaps below 18.5 ms | Callback delivery can approach 60 Hz when submission stops. Rendering/presentation back-pressure is a strong lead; the control also changes CPU work and does not isolate GPU execution. |
| Home scroll 39.082 FPS; profile preview 25.787 FPS in the first suite | Scene-dependent costs matter. Subsequent different-boot/cache scenes cannot certify benefits. |
| Historical Home frame 2965.6 ms, including 2942.3 ms drawing, 1.0 ms updating, zero recorded upload work and 21.9 ms handoff | The blocking operation occurred inside the draw bracket. Presentation alone does not explain that bracket. No operation-level trace attributes it. |
| Adjacent input-to-handoff maximum 2946 ms | Responsiveness suffered through the stall; this is synthetic/host input timing, not physical remote-to-photon latency. |

Primary artifacts are under `build/samsung-lab/`: `s90c-baseline-001/acceptance.json`,
`s90c-callback-control-002.json`, `s90c-history.json` and the retained historical
analysis under `build/samsung-perf-stage3/device/`. The first-run historical log
is a prefix of the longer log, not an independent repeat. Later Home-scroll
automation drift invalidated a comparison; it is not a measured regression.

## Presentation alternatives

| Architecture | Can keep the C renderer? | Availability, benefit and risks | Disposition |
| --- | --- | --- | --- |
| Current NUI GLView / native-image queue | Yes | Known to launch correctly. Rendering passes through an image queue and DALi composition. Upstream queue gating occurs before our callback. | Stable fallback. |
| GLView `DIRECT_RENDERING` with isolated context | Potentially | Upstream DALi supports drawing within its graphics pipeline. It avoids the old native-image path, but the examined public C# GLView exposes only the colour-format constructor. The native colour-format-only factory explicitly selects NativeImage. Native ABI availability on S90C is unknown. | Best architectural lead, not a working Samsung integration. |
| GLView `DIRECT_RENDERING_THREADED` | Potentially | Upstream uses its own context/thread, FBO textures, a queue and a blit into DALi. It is not queue-free direct-to-window rendering. | Possible compatibility trade-off; no proven benefit. |
| GLView unsafe direct mode | Requires major state/ownership care | Shares DALi's context. Existing Nuvio code leaves its own shader, VBO, blend and texture state active and hands context ownership to another thread. | Rejected for stable use. |
| Separate GLWindow | Yes | Previously tested Tizen 8/9 focus/launch regression: pause after about three seconds and eventual closure when launched normally. | Do not restore on API11. |
| Exclusively owned EGL native window | Yes, with a new platform adapter | Removes GLView's intermediate image path, not compositor/VSync/GPU costs. Needs a legitimate EGL-native window, exclusive presentation, lifecycle/input integration and alpha/video-plane verification. NUI's exposed handle is not proof of EGL-native ABI or ownership. | Separate local prototype only. |
| Evas GL direct rendering | Potentially | Public EFL APIs document a conditional path to the canvas backbuffer, with indirect fallback. This is a different API from NUI GLView. Retail-TV availability and app packaging are not established by common/mobile API documentation. Requires host/lifecycle/player integration. | Feasible platform research, not an available drop-in. |
| NativeImage/TBM/Wayland queue manipulation | Yes in theory | Existing public image abstractions do not bypass composition by themselves. Platform/internal TBM or Wayland usage is not evidence of ordinary-app permission or ABI support. | No private-API integration. |
| Vulkan / replacement scene graph | Substantial port | Requires different rendering/resource code and verified TV features; offers no automatic fix for synchronous draw-path I/O. | Too speculative for stability goal. |

The examined DALi sources include direct modes introduced in 2022 and subsequent
changes; they are not simply a new switch guaranteed by this TV's API level.
Current upstream binaries and the TV's proprietary firmware may differ.

Crucially, `nv_tpk_quadro` may return at its bounded deadline while the app still
owns the context. That contract cannot be transplanted into a callback where
DALi must immediately continue drawing to the same window. A direct adapter needs
an ownership contract that completes/relinquishes before return, or an independent
offscreen producer. Reusing the current handoff unchanged would risk concurrent
context use. Moving all updates outside context ownership is also unsafe:
existing login teardown can delete textures.

## Implemented local prototypes and results

`architectures/egl_window.c` owns a GLES2 context/window surface on a provider's
initialized display. It dynamically loads EGL, requires explicit exclusive
window ownership, refuses a pre-existing current context, requires alpha,
confines operations to one thread, and handles presentation, pause/resume, size
queries and cleanup. Failed candidates remain failed; there is no automatic
retry loop. It neither steals NUI's window nor terminates the provider's display.

Actual tests passed:

- Mac ASan/UBSan: ownership refusal, missing alpha, nine initialization failure
  points, cleanup, wrong-thread calls, pause/resume and failed swap handling.
- ARM compiler container, Xvfb and software Mesa: real `EGL_WINDOW_BIT` surface,
  RGBA readback with alpha 128, swap, pause/resume and resize from 320×180 to
  640×360. The renderer is llvmpipe, not Samsung Mali. No timing comparison is
  meaningful here.

This is an EGL presentation component and X11 smoke provider, not a complete
Nuvio/Tizen host. It has no TV remote or multimedia provider. The stable host
still supplies those services; video/input equivalence of an alternative host
cannot be claimed. Safe selection would occur before renderer initialization;
failure after initialization needs a clean process/renderer restart, not an
in-process swap of context-bound textures.

The separate profile-layer experiment (`apply-profile-ring.py`) retains the
existing 1280×720 wall rendering, shaders, animation time and upscale. It rotates
three targets to reduce immediate render-target reuse while prior work may still
sample a texture. Additional RGBA storage is approximately 7.03 MiB, excluding
driver overhead. Three targets do not guarantee completed GPU work or eliminate
synchronization. Allocation failure sticks to the original target; allocations
are bounded rather than repeated every visit.

Physical texture names remain real for binding/dependency tracking. A scoped
logical identity is used only in the glass hash; otherwise rotating names would
invalidate the existing ten-Hz glass reuse on every frame. This is an actual
renderer experiment with an opt-in profile consumer, not a change to glass
appearance or animation cadence.

**108 measured frames matched exactly, every RGBA byte**, across opaque layer,
glass, partial opacity, scissored glass, moving glass and video-hole cases at
1920×1080. Each glass case retained three captures over eighteen frames and
identical blur-pass counts. These synthetic scenes exercise the real renderer;
they are not complete Home/profile screenshots or profile lifecycle tests.
Readback synchronizes the GPU, so these tests cannot establish a speed-up.
The experiment remains outside stable source and opt-in only.

## Retained layers, batching, atlases and glass

Nuvio already retains text/artwork resources, shadows uniform values, tracks
texture/program bindings, bakes ambient light, and reuses blurred regions across
frames. Replacing everything with a retained scene graph would duplicate these
systems and risk invalidation errors. Retain cached *unchanged* layers, not frozen
animations. The profile ring tests show that changing physical storage need not
invalidate a logically unchanged glass backdrop.

Draw-call batching can reduce driver overhead for adjacent compatible draws.
It does not remove overdraw or fragment cost. Existing shaders put rectangle and
material parameters in uniforms, so multi-rectangle batching needs a vertex/
instance-data path. Sorting translucent draws would change appearance; glass
captures, video holes, scissors and render-target transitions are barriers. A
general batching rewrite is not validated by current measurements.

Atlasing small text/icons could reduce binds, but Nuvio has differing sampling,
cover, mipmap and lifetime rules for artwork. Padding, eviction generations and
glass dependencies must survive packing. Full artwork atlasing can raise memory
and upload churn. No atlas is substituted without pixel and residency evidence.

Glass already shares capture/blur work and invalidates from region/content
dependencies. Its existing profile-wall cadence is preserved. No longer reuse
interval, lower-resolution glass, frozen animation or reduced shader quality is
introduced. Reusing a stale framebuffer for the whole UI is not equivalent to
caching the glass backdrop.

Netflix's public descriptions support a native custom graphics layer, bounded
surface caching, preloading near the viewport and avoiding repeated property
work. They do not disclose a reusable S90C backend or prove privileged APIs are
available to ordinary apps. Some documented Netflix fallbacks remove effects or
change presentation; those do not meet this task's visual-preservation constraint.

## Home stall, pacing and adaptive policy

The historical draw bracket still cannot identify which operation consumed
2942.3 ms. Zero recorded upload work, text raster time and glass captures rule
out charging it directly to those measured phases; a driver can still block a
later GL call on earlier work. Adjacent worker timing does not prove a lock was
held across I/O. Existing source releases the main artwork mutex before decode.

The focused animation path does perform synchronous file checks, full-file
reads, metadata mapping and decoder allocations before its decode worker starts.
The existing async-preparation/index experiments address that source-proven
hazard. Retained fault-injection evidence showed an injected ~3005 ms read and
nonblocking async polling with nine identical decoded frames/delays. This is
not identification of the actual S90C stall. The nominal 3120 ms GIF loop length
is not an elapsed decode measurement. A new presentation backend alone would
leave these synchronous operations intact.

No Home/login/Settings 20 ms sleep was found. The host's `50` configuration is
a maximum callback wait in milliseconds, not FPS. API9+ retains interval zero;
changing it to one already caused a severe TV regression in earlier work.
`player_frame_wait` belongs to player overlays. Timer resolution changes or
additional sleeps are not evidence-backed fixes for the observed cadence.

Android shares Nuvio's renderer but uses SDL's native window/EGL presentation
instead of Samsung's image-queue composition/handoff. Android's frame-pacing
library uses presentation feedback and synchronization to avoid queue stuffing;
copying Android timing constants or requesting its extensions on Tizen would not
provide equivalent feedback. No artificial frame cap is added.

Permanent adaptive changes are **not enabled** from unmatched/invalid trials.
Existing scheduling already bounds uploads, uses nonblocking admission in key
paths, prioritizes visible/urgent work and preserves hot artwork. Reducing cache
budgets blindly can cause repeated downloads; throttling work blindly can delay
artwork. Existing quality settings and GPU preferences remain unchanged. There
is no new adaptive policy that reduces visual quality, animation rate or glass.
No autonomous source/deploy loop is started without evidence it can evaluate its
own outcomes.

The confirmed navigation-harness bug *is fixed* in the lab: direction advances
per emitted gesture rather than elapsed wall-clock slot. Five variable-cadence
replays, including a one-second interruption, remain within Home columns 0–3.
There are no catch-up input bursts. Unexpected scenes, invalid frame clocks and
insufficient samples now have explicit failure codes 2, 9 and 10. This fixes
test validity, not the user's physical remote responsiveness.

## Validation and delivery boundary

New evidence: `build/samsung-lab/architecture-local/` contains EGL contract and
Mesa logs, six pixel-case results, the isolated profile patch, automation
sanitizer output, public framework snapshots and regression logs. All 23 Python
tests and 30 .NET host checks passed; native automation and HTTP fixtures passed
ASan/UBSan. Local host crash fixtures are not evidence of actual TV crash recovery.

No new diagnostic-only build or installable package was generated. A stable
replacement backend, verified physical input/video behaviour, an operation-level
root cause for the historical stall, and a measured S90C performance gain remain
unverified. None is marked complete from simulation. The stable renderer remains
available without any TV action or installation.

Reproduce the new checks with `architectures/run-egl-contract.sh`, the optional
`architectures/run-egl-mesa.sh`, and `architectures/run-profile-pixels.sh` after
applying the profile patch to a disposable frozen bootstrap copy. Scripts contain
no TV commands. Existing full local checks remain in `run-local-tests.sh`.

## Primary sources

- [DALi GLView backend definitions, pinned revision](https://github.com/dalihub/dali-toolkit/blob/eae8c112663e0d01133c2fa32104e5116548210b/dali-toolkit/public-api/controls/gl-view/gl-view.h)
- [DALi drawable renderer, pinned revision](https://github.com/dalihub/dali-toolkit/blob/eae8c112663e0d01133c2fa32104e5116548210b/dali-toolkit/internal/controls/gl-view/drawable-view-native-renderer.cpp)
- [TizenFX GLView C# source](https://github.com/Samsung/TizenFX/blob/main/src/Tizen.NUI/src/public/BaseComponents/GLView.cs), snapshot retained locally
- [Samsung GLView API](https://samsung.github.io/TizenFX/stable/api/Tizen.NUI.BaseComponents.GLView.html)
- [API11 Window.NativeHandle](https://samsung.github.io/TizenFX/API11/api/Tizen.NUI.Window.html#Tizen_NUI_Window_NativeHandle)
- [Evas GL direct-rendering documentation](https://docs.stg.tizen.org/application/native/api/common/9.0/group__Elementary__GL__Helpers.html)
- [SDL Android EGL presentation](https://github.com/libsdl-org/SDL/blob/release-2.30.9/src/video/android/SDL_androidgl.c)
- [Android frame pacing](https://developer.android.com/games/sdk/frame-pacing/)
- [Netflix UI performance](https://netflixtechblog.com/crafting-a-high-performance-tv-user-interface-using-react-3350e5a6ad3b)
- [Netflix surface-cache design](https://netflixtechblog.com/bringing-rich-experiences-to-memory-constrained-tv-devices-6de771eabb16)

The package skill's recorded GLWindow launch regression is also preserved in
`.claude/skills/samsung-tpk/SKILL.md`. Public sources describe interfaces and
designs, not guaranteed retail-TV privileges or measured Nuvio improvements.

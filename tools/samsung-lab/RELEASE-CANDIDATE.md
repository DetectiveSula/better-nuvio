# Samsung rendering release candidate — 2 December 2026

Nuvio+ Debug 1.0.15 RC1 is prepared for review. It contains the locally validated rendering work and the earlier Samsung artwork, progress, settings and playback performance fixes. It uses the established API11 GLView presentation backend. The package was built and signed locally; it has **not been installed, committed, pushed or released**, and the TV was not contacted.

**Validation is not entirely green.** Rendering, the focused performance checks, playback fixtures and update/recovery fixtures pass. Two older account-sync suites retain failures reproduced in the frozen pre-RC source with the same fixtures. This is an approval-review candidate with recorded exceptions, **not a production sign-off**. No further manual TV work is requested.

## Review artifacts

Artifacts are in `build/samsung-lab/rc1/` in this workspace:

| File | Purpose |
| --- | --- |
| `NuvioPlus-Debug-1.0.15-rc1.tpk` | Signed, isolated Debug package, including the matching host and native library |
| `libnuvio-rc1-arm.so` | Exact packaged ARM core for inspection; use the matching host/package for any future deployment |
| `NuvioPlus-Debug-rc1-source.zip` | Frozen source, resources, build helpers and local test fixtures; no account data or signing credentials |
| `rendering-rc1.patch` | Consolidation diff against the frozen optimized `native-next` source |
| `manifest.json`, `SHA256SUMS` | Source inventory, preserved-file hashes and artifact checksums |
| `validation.json` | Consolidated local results and explicit exceptions |

Package identity remains `NuvioDbg01.NuvioPlusDebug`; version 1.0.15 follows the installed Debug bootstrap 1.0.14. Production identifiers are not used. Accounts, settings and logs remain under the existing Debug identity; no migration or deletion is introduced. The existing signed update bridge, durable journal, health checks and bundled fallback remain. The candidate requires its matching host; the native file is not an instruction to activate it under an older diagnostic host.

## Included improvements and preservation review

| Area | Candidate behavior and evidence |
| --- | --- |
| Unchanged outline layers | Retains up to four exact masks, with a 2 MiB nominal cache cap. Consecutive stationary frames qualify; moving/fractional layouts, transforms, unsupported state, foreign textures and allocation failure use the original rendering path. Text replacement invalidates the cache. |
| Framebuffer/texture reuse | The retained masks reuse their textures and FBOs. Existing reusable profile target stays at its established dimensions. No target ring is compiled. |
| Profile background | Omits the initial transparent clear only when the first operation already clears the full target opaque in the eligible state. Animation, dimensions, capture invalidation and glass passes remain unchanged. |
| Redundant GPU work | Omits only the final submission of wholly clipped draws; material, capture, hash and state side effects still run. Existing glass caching and blur shaders remain. No new general draw batching or atlas architecture is included without sufficient evidence. |
| Artwork scheduling | Retains Samsung queue priorities, bounded decoding, upload budgets, CPU mip generation, memory reservations and background disk work. Normal cache-file queries use the nonblocking index; busy/unready means pending, rather than absent or a synchronous file probe. |
| Animation preparation | Focused animation file reading, mapping and decoder preparation use the existing bounded worker. Obsolete generations cannot publish into a new focus. Animation timing and decoded frames are preserved. This does not prove animation preparation caused the historical Home stall. |
| Progress | Retains received-progress batching, early publication and normal persistence semantics. Actual 164-row fixture: 164 writes becomes one, with identical accepted progress contents. |
| Settings/background work | Retains nonblocking context access, throttled polling, idle-editor avoidance and deferred settings work during navigation. `bnaccount.c`, `sync.c`, `ajustes.c` and `ajustes_better.inc` are byte-identical to the optimized pre-RC source. |
| Video and remote input | Retains asynchronous position polling, direct player disposal, generation guards, aspect/ROI restoration, trailer audio fixes and normal key delivery. Video source cleanup removes timing instrumentation, rather than functional player operations. |
| Frame scheduling | Retains continuous API11 rendering, API9+ swap interval zero and exclusive EGL release → framework handoff → reacquire. Does not insert a limiter, sleep, resolution change or new frame-rate policy. |

`progresso.c`, `syncprog.c`, `bnaccount.c`, `sync.c`, `ajustes.c`, `ajustes_better.inc`, `jpegrapido.c` and `perfiltv.c` are byte-identical to the frozen optimized source. Source hashes are recorded in the manifest. The consolidation was reproduced from that snapshot: 3,827 source/host/fixture files matched exactly. Unrelated application changes being developed in the shared checkout were not folded into this isolated performance candidate.

Visual settings, animation clocks, glass shaders, artwork resolution policies and the user's existing preferences are preserved. This increment adds no autonomous visual-quality governor. The application's existing user-controlled visual policies remain unchanged; adaptive work here concerns resource reuse and background work admission.

## Removed experiments and logging

The direct EGL prototype and render-target ring are absent from the candidate application source and build. They remain separate developer prototypes outside this candidate. GLView remains the fallback and the selected backend.

Removed the S90 experiment modules, artificial frame holds, automated navigation/profile preview, performance control panel/routes, per-operation spans, frame report buffers, input percentile arrays and .NET frame/video timing probes. Promoted the proven worker, index and clipping paths into normal code. The signed Debug update channel remains separate from diagnostic automation.

Suppressed 29 recurring summary log call sites without evaluating their arguments. Removed forced frame tracing and swap profiling clocks. Preserved startup, player, context, update/recovery and error reporting, plus numeric slow-frame/input warnings at most once per 30 seconds. The Debug package excludes stale PDB files and private signing credentials.

## Rendering, workload and memory checks

Final RC checks ran locally on Apple M5/macOS OpenGL, using the actual RC renderer and fresh platform-service fixture objects. These are offscreen tests, not physical display-frame measurements.

| Check | Result |
| --- | --- |
| Outline visuals | 96 frames matched exact RGBA, plus text deletion/replacement invalidation. Includes alpha fades, fractional positions, glass, grouped opacity, transforms, scaling and scissoring. Graphical UBSan passed. |
| Profile/clear visuals | 108 frames matched exact RGBA across opaque, glass, partial-opacity, scissored, moving-glass and video-hole scenes. Capture counts and blur passes matched. |
| Clipping | Five 1920×1080 scenes matched every RGBA byte against a test-only clipping bypass in the same RC source. Each eight-frame candidate run omitted 328 wholly clipped submissions. |
| Cache policy | Actual outline-cache logic passed ASan/UBSan for admission, LRU, revision, unsupported state, allocation failure and the memory cap. |
| Stationary two-line outline benchmark | Draws/frame 18 → 2; texture allocations/frame 2 → 0; FBO binds/frame 8 → 0; median drained batch cost 0.12918 → 0.02059 ms/frame. |
| Glass over stationary outlines | Draws/frame 20 → 4; allocations/frame 2 → 0; median drained batch cost 0.12205 → 0.06499 ms/frame. |
| Moving/group fallback benchmark | Same draw, clear, query, FBO and allocation counts as the original path. No cache benefit is claimed for these scenes. |
| Outline memory | The fixture retains 381,672 nominal RGBA bytes, bounded by 2 MiB in application logic; the original scratch target may also remain allocated. Driver overhead is not measured. |

Benchmarks used five alternating-order paired batches per scene, 240 measured frames per batch, warmup and a GPU drain at each batch end. Times measure saturated local offscreen submission/completion, not GPU timestamp queries, presented FPS or TV performance. See `outline-benchmark-summary.json` and raw samples. The earlier ring benchmark increased target storage by approximately 7.03 MiB with no repeatable advantage; it remains excluded.

Full graphical ASan is **not claimed**: SDL's macOS initializer enters an alert before application execution in that configuration. Graphical UBSan and CPU-only ASan/UBSan cover the applicable paths separately. The CPU preparation fixture excludes only the GL upload frontend, and injects read delay in its temporary test copy. An injected 3,005.5 ms read left preparation polling below 0.003 ms in this run; nine decoded frames and their delays matched, with stale-focus rejection. This demonstrates that worker admission survives a blocked test read, not the cause or resolution of the S90C incident.

## Functional regression, update and package checks

The 20-suite offline matrix has **18 passing suites and two unresolved baseline exceptions**, after the documented fixture corrections. Passing areas include progress/persistence, progress batching, account polling, GIF/WebP decoding, collection animation detection, bounded texture decoding/memory, integer resize, nonblocking artwork pumping, player lifecycle, blocked-position responsiveness, trailer audio, VOD completion, video aspect/ROI and continuous API11 callbacks. Collection parser tests also pass independently.

Additional checks passed:

- 23 lab protocol/report/regression tests.
- 30 actual RC `DebugUpdates.cs` checks covering signatures, replay, expiry, hashes/ABI, staged activation, durable crash fallback, offline fallback, health and pause separation.
- ASan/UBSan for actual RC update transport/token/framing/single-command queue; removed experiment and automation routes are rejected and ordinary logs remain available.
- ASan/UBSan for 1,000 actual native release/handoff/reacquire cycles.
- ASan/UBSan for actual nonblocking index lookup, contention/pending handling, 512/513-byte boundary and eviction.
- Fresh settings fixture: idle editor made zero reads/writes across 120 frames; inactive-profile edits and persistence pass. Throttled polling averaged 0.0048 ms in this local run.
- Local cold artwork-scroll harness: zero reloads, re-downloads, evictions or hot evictions; 96 textures, 60.8 MiB against a 160 MiB budget; main-thread cache p50 0.21 ms, p95 1.00 ms, maximum 9.33 ms over 1,194 frames. These are fixture measurements, not S90C results.
- ARMv7 softfp native build; required update/player/input exports present; glibc requirement at most 2.28; no new linked EGL dependency.
- Clean matching host/package build. All 1,152 bundled resources, including the app icon, match the installed-bootstrap resource payload byte-for-byte. Packaged core and host match the reviewed binaries.
- Existing Samsung certificate reused offline. Both RSA-SHA512 package signatures and all 2,317 signed references verify; leaf certificates are valid through 1 December 2027. Offline validation does not establish TV acceptance.

### Fixture corrections and unresolved baseline exceptions

Corrections are isolated in `rc/fixtures.py` and the candidate test snapshot; they do not alter application behavior:

- The responsiveness fixture now checks confirmed single disposal instead of requiring preliminary Muted/Display writes, which the earlier performance fix deliberately removed because they can block.
- The aspect fixture now waits on a worker FIFO barrier and the new player generation. Its original expected mode/geometry assertions remain intact and pass.
- The memory-history check uses the original repository's read-only Git history while checking current RC source in the isolated directory.
- Added missing collection dependency doubles and routed the mock through the current token-scoped transport entry points.
- Cross-device settings expectations exclude explicitly device-local quality; every sync asserts local quality remains unchanged.

Two failures remain and are **not waived or relabelled as passes**:

| Suite | Same failure in candidate and frozen pre-RC source |
| --- | --- |
| `synccolecoes` | After an explicit empty account collection snapshot, expects `fil_estado_chave("collection_account-group") == -1`; the current row-state policy does not satisfy that assertion. Parsing/empty-snapshot application succeeds. |
| `settings_sync_auto` | The second device edit expects exactly one Better and one official-settings push; `betterPushes==1 && tvPushes==1` fails, after correcting the separate device-local-quality expectation. |

The relevant application files are unchanged by consolidation, and both failures reproduce against the pre-RC source with identical corrected fixtures. Their underlying contracts still need resolution before a full production regression sign-off. Logs are retained alongside the passing results; `validation.json` records these exceptions explicitly. The candidate is not represented as fully validated merely because rendering checks pass.

## Hardware-specific limits and approval boundary

The existing S90C no-draw control recorded approximately 60 framework callbacks/second, so a universal platform-imposed 50 FPS cap was not established. This candidate does not claim to resolve the recurring 20 ms cadence. The historical 2.97-second Home draw stall and 2.95-second input-to-handoff delay remain causally unresolved; nominal animation duration is not evidence of responsibility. The worker/index changes remove demonstrated synchronous hazards from the targeted paths, but not every file operation or possible lock elsewhere in the app.

Actual Samsung driver frame pacing, GPU completion, TV memory usage, end-to-end remote latency, full-screen on-TV pixel equivalence, video-plane interactions and device crash recovery after this RC cannot be verified offline. Earlier explicit bundled rollback was observed on the TV; actual crash recovery remains locally fixture-validated only. No manual installation, TV test or reconnection is requested.

Approval here is review of the isolated Debug candidate and its recorded limits. No deployment, production merge, commit, push or release has occurred. The two local baseline exceptions remain visible blockers to a complete production sign-off.

# Samsung Debug performance lab — first increment

The consolidated Debug review candidate is prepared: see
[release candidate, validation and remaining exceptions](RELEASE-CANDIDATE.md).
The signed package and frozen source are in `build/samsung-lab/rc1/`. Direct EGL
and the render-target ring are excluded. No TV connection or deployment occurred.
Two pre-existing sync-suite failures remain documented; this is not a production
sign-off. The earlier implementation and architecture reviews below are historical.

**Current status, 1 December 2026:** Debug was installed; the first four-scene
baseline, signed native selection and explicit bundled-core rollback were
observed on the S90C. Actual crash recovery and a performance improvement were
not established. The TV is now disconnected at the user's request; no further
manual testing, packages or installations are requested. See
[the offline architecture review](ARCHITECTURE-REVIEW.md) for the separate EGL
prototype, exact layer comparisons, remaining limitations and primary sources.
Older connection/install notes below are historical, not current instructions.

This is a local Mac/TV development tool, separate from production. It automates
repeatable scene tests, numeric report collection and approval-gated debug core
updates. It does **not** autonomously edit source, approve changes, enable a
candidate permanently, commit, push or release. No S90C improvement has yet been
measured with this increment.

## What is implemented

- Home idle/scroll, Settings scroll and a read-only preview of the actual profile
  chooser renderer. The preview never selects a profile, enters a PIN or changes
  accounts. A signed-in, settled Home session is required. These are rendering
  routes, not complete authentication/profile-switch lifecycle tests.
- One candidate at a time: existing GIF preparation, file-index lookup, or fully
  clipped draw omission. Baseline/candidate/baseline (A/B/A), four-second warmup,
  5–60 second measurements; defaults are 12 seconds, one suite. Nothing changes
  resolution, glass, shaders, animation rate or saved quality preferences.
- Raw frame/phase samples, exact nearest-rank percentiles, synthetic input queue
  and handoff latency, peak RSS, artwork queue depth, upload counts and artwork
  completion/decode/upload queue/upload timings. Unknown values remain unknown.
  Reports contain numeric data and opaque IDs, not account details or titles.
- Matched boot/session/viewport/quality checks, baseline drift rejection, bounded
  regression/benefit screening and structured JSON findings. A promising result
  is a lead requiring repetitions and visual evidence, not a causal diagnosis.
- Main-thread test cancellation, timeout and scene/quality guards, candidate
  emergency rollback after a >=2-second frame. Prior session controls are
  restored unless somebody deliberately changed them during a test. A manual
  remote gesture cancels automation; the first gesture is consumed.
- At most three suites / 60 minutes per `watch`, and at most two Debug relaunches
  after repeated HTTP unavailability if SDB is explicitly configured. A running
  test with an unreachable Mac still expires on-device. Tests cannot recover
  an app thread that never returns; process recovery needs SDB or a manual launch.
- Signed, hash-bound, content-addressed native updates on a separate debug channel,
  with explicit approval receipts, private-IP-only transport, anti-replay command
  counters, monotonic manifests, size/ABI/export checks and crash recovery journal.
  No update is published or activated by tests. Download is separate from activation.

The existing runtime panel, detailed Home spans, framework/callback diagnostics,
shader paths and previous performance fixes remain available. CPU wall times
inside GL calls do not measure GPU execution. FPS here counts app frames, not
panel refresh. The automated suite uses summary probes so detailed instrumentation
is not mistaken for a performance improvement. For an unattributed stall, use
Detailed stalls in `/perf`, repeat its route and inspect the existing span log.
There is no attribution of the historical three-second stall to GIF duration.

## Bootstrap boundary

`apply-bootstrap.py` applies these additions to an **isolated consolidated unified
S90C debug source copy**, never a Git checkout. The previous host forces the bundled
core and cannot acquire this bootstrap through a native-only update. One approved
TPK replacement of **Nuvio+ Debug** is needed. Do not uninstall first. Normal Nuvio+
is a different package. The bootstrap uses `NuvioDbg01.NuvioPlusDebug`, API11 GLView
and the existing context ownership, memfd loading and DllImport routing.

Subsequent compatible C library updates restart the process; they are not live
in-process swaps. Host/.NET, permissions, package or ABI changes still require a
TPK. Updates write only `perf-debug` in Debug's app data. Accounts, settings,
artwork caches and existing logs are not deleted. The package is prepared for
review only; installation is a separate approved action.

```sh
python3 tools/samsung-lab/lab.py init
python3 tools/samsung-lab/apply-bootstrap.py /tmp/isolated-unified-copy \
  --public-key build/samsung-lab/public.pem
# Build there using the existing debug SDK workflow; do not build over shared work.
cd /tmp/isolated-unified-copy
NUVIO_CTR=docker NV_TPK_PACOTES=NuvioTpk \
  NUVIO_EXTRA_CFLAGS=-DNV_SEM_ATUALIZACAO bash tools/tpk.sh
```

The trust key is `build/samsung-lab/private/signing.pem` (0600, parent 0700).
Keep it private and back it up securely. Only its public DER is embedded in the
bootstrap. Losing it requires a new bootstrap pairing. The HTTP server never
serves keys or candidate directories. Local HTTP is authenticated by signatures
for updates, not encrypted; use a trusted LAN and stop the server when finished.

## After the approved bootstrap is installed

Enable the app's existing local-network logging service once. Confirm the TV IP
and paired key with `doctor`. Commands below are examples, not previously executed
TV actions; replace addresses and SDB serial with actual values.

```sh
python3 tools/samsung-lab/lab.py doctor --tv http://192.168.0.149:8099
python3 tools/samsung-lab/lab.py run --tv http://192.168.0.149:8099 \
  --variant gif --seconds 12 --cycles 1 --output build/samsung-lab/run-001
python3 tools/samsung-lab/lab.py watch --tv http://192.168.0.149:8099 \
  --variant index --minutes 15 --cycles 1 --output build/samsung-lab/watch-001 \
  --sdb-device TV_SERIAL
python3 tools/samsung-lab/lab.py import-log saved-s90c.log build/samsung-lab/history.json
```

Keep accounts, network, content, temperature, power mode, resolution and quality
stable. No cache purge is performed: A/B/A warmup reduces some transients but does
not prove equal cache state. Cold-start/network experiments need separately
matched trials. Missing artwork/input observations cannot certify those metrics.
`rejected`, `invalid` and `inconclusive` stop the suite; `no_benefit` never enables
anything. Partial evidence and transport failures are retained. No endless loop
or unbounded unattended development daemon is installed.

## Approved native update workflow

First develop a targeted fix in an isolated source copy. Run appropriate existing
regression tests, sanitizers, exact pixel comparisons and repeated S90C trials.
Supply a validation JSON bound to the exact library, for example:

```json
{"library_sha256":"ACTUAL_SHA256","regression":"pass","sanitizers":"pass","visual":"pass","evidence":["paths to actual test reports"]}
```

These fields are attestations, not automatically executed validation or proof of
TV speed. Do not mark missing checks as passing. Present code, evidence, risks and
the candidate manifest hash to the user. **Only after explicit approval**, record
the receipt and publish/activate that exact candidate:

```sh
python3 tools/samsung-lab/lab.py prepare --sequence 1 \
  --library /tmp/isolated/build/tpk/libnuvio.so --validation validation.json
# Stop here for human review. The following commands require that approval.
python3 tools/samsung-lab/lab.py approve --sequence 1 --confirm MANIFEST_SHA256
python3 tools/samsung-lab/lab.py publish --sequence 1
python3 tools/samsung-lab/lab.py serve --bind MAC_LAN_IP --port 8765
# In another terminal:
python3 tools/samsung-lab/lab.py command --tv http://TV_IP:8099 \
  --action configure --server http://MAC_LAN_IP:8765
python3 tools/samsung-lab/lab.py command --tv http://TV_IP:8099 --action check
# /perf/update/state must say staged-awaiting-activation with the exact sequence.
python3 tools/samsung-lab/lab.py command --tv http://TV_IP:8099 --action activate --sequence 1
# Confirm activation-approved via doctor before relaunching. If the app has
# already exited, allow at least one host polling cycle before SDB recovery.
python3 tools/samsung-lab/lab.py doctor --tv http://TV_IP:8099
python3 tools/samsung-lab/lab.py restart-debug --sdb-device TV_SERIAL
```

`command` reports queue acceptance, **not completion**. Inspect `/perf/update/state`
for errors/staging before activation. Restart targets only the fixed Debug app ID.
No app data clear, arbitrary shell command, installation or uninstall is exposed.
The SDB adapter uses [Samsung's documented launch/kill and TV fallback commands](https://github.com/Samsung/tizen-agent-skills/blob/main/tizen-sdk-skills/common/skills/tizen-sdb-helper/SKILL.md).

A pending core is journalled before loading; an unclean subsequent launch rejects
it and falls back offline to a verified prior core or the bundled core. Boot health
requires >=600 active frames and >30 active seconds; it does not certify speed.
The running marker remains until a clean exit, including after health promotion.
A selected core with no active frames for >15 seconds requests rollback/restart;
background pauses reset the timer. Host checks may be delayed during a bounded
30-second download and a frozen UI cannot execute its restart request. Mac/SDB
recovery is therefore required for unattended hangs. Power loss can conservatively
reject a healthy core. Rollback/disable are also signed commands; they need a
process relaunch to take effect. A corrupted state file falls back to bundled code.

## Local checks and remaining increments

`tests/test_lab.py` checks metric, privacy, ABI, approval and signing rules.
`tests/test_protocol.py` exercises the actual client against a loopback TV fixture.
`tests/http_native.c` exercises the actual native HTTP parser and update bridge.
`tests/auto_native.c` runs actual automation code under ASan/UBSan with simulated
SDL time/input. `tests/DebugHostTests.cs` checks actual host verification/staging,
replay/expiry/contract rejection, health, clean exit and offline recovery using a
fake HTTP server and native-loader adapters. ARM libraries are never executed by
those Mac fixtures. See `run-local-tests.sh`.

Still required on the S90C: validate bootstrap and routes, recovery/restart,
report completeness and overhead, visual equivalence and repeated real benefit.
Then add robust cross-build/cold/warm comparisons and adaptive scheduling/cache
policies with hysteresis and automatic metric rollback. Autonomous source fixing,
full visual-screen automation and continuous development are later increments,
not safe conclusions from simulated tests or a single A/B/A. Production deployment
remains separately approved throughout.

## Approved S90C bootstrap acceptance

The user has approved the exact bootstrap whose SHA-256 is
`55de5b8d590031b1063756a00ec64903bb0c205e3fbfc340d6cd4188afd21a46`.
The local `bootstrap-approval.json` receipt records that authorization; it is not
approval for a different package or a future performance-fix core.

`device_validation.py` verifies that immutable hash, package/app identity and native
ABI before installation. It checks that the selected SDB device is connected,
uses only `sdb install` (no uninstall/data clear) and journals the attempt. An
unconfirmed or timed-out installation is never automatically retried.

```sh
python3 tools/samsung-lab/device_validation.py verify-package
python3 tools/samsung-lab/device_validation.py install-bootstrap \
  --sdb-device 192.168.0.149:26101 --output build/samsung-lab/bootstrap-install-001
python3 tools/samsung-lab/lab.py restart-debug --sdb-device 192.168.0.149:26101
python3 tools/samsung-lab/device_validation.py probe --tv http://192.168.0.149:8099
python3 tools/samsung-lab/device_validation.py baseline --tv http://192.168.0.149:8099 \
  --seconds 12 --output build/samsung-lab/baseline-acceptance-001
```

Baseline acceptance requires four complete scene reports, the same boot, the
approved host key and unchanged runtime controls. Its result deliberately keeps
update/rollback/visual acceptance pending and adaptive enablement false. Native
roundtrip validation must separately show staging without activation, selection
of the exact approved core via memfd after restart, repeated report collection,
and return to the bundled core. Crash recovery additionally needs an observed
unclean Debug exit and next-launch fallback; a signed manual rollback alone does
not prove crash recovery. Never label either step passed from a Mac fixture.

Last recorded addresses were Mac `192.168.0.242` and S90C `192.168.0.149`.
These are saved observations, not a live connection check. The local update
server is stopped. Do not reconnect without a new user request.

The repaired navigation harness advances direction per emitted key rather than
wall-clock slot. Terminal failure codes additionally distinguish unexpected
screens (2), invalid frame timing (9), and insufficient samples (10). Variable
16/33-ms callback patterns no longer drift into Home's sidebar in local replays.

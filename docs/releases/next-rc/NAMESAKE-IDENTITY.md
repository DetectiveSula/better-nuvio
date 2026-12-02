# Namesake identification — release candidate integration

Include the namesake identification and AIO response protections together in the next release candidate. These changes are retained in the shared source tree; this is not a published or installed release.

- Use typed content IDs for navigation, metadata matching, caches and episode ownership; preserve provider namespaces and TMDB season/episode coordinates.
- Validate metadata and existing cached responses before publication. Refresh derived caches without resetting watch history.
- Bind AIO results to the immutable requested ID and verified lookup alias. Reject conflicting or unverifiable asserted content IDs and episode coordinates before publishing or caching streams.
- Continue with accepted alternatives. If identity rejection leaves no streams, explain that streams did not match the selected title or episode and suggest another source or reload.
- Preserve legitimate ID-less Stremio streams. Display names, release years, internal AIO stream IDs and filenames cannot replace the selected content identity.

Integration entry point: `bash tests/namesake_identity.sh`. Targeted AIO and parser checks also support `SANITIZE=1`. All checks use offline transports; additional Samsung testing is not required.

Limitation: an unidentified video URL cannot be independently verified against its actual video content. Previously mixed historical records are retained; no speculative reassignment is performed.

The separate pre-existing harness limitations are recorded in `KNOWN-HARNESS-FAILURES.md`.

## BlueStacks live Teen Titans reproduction — 2 December 2026

Initial result, before the follow-up below: **failed; namesake work remained open**. Commit `048a25def` protects explicit response identities, but does not prevent this live provider substitution.

- Installed the Android debug build in BlueStacks and searched for `teen titans go`.
- Opened Teen Titans Go! (2013). Logs confirmed metadata identity `series/tt2771780` and selected episode `tt2771780:3:1`, displayed as S3 E1, Cat's Fancy.
- AIO returned HTTP 200 and 32 sources. Automatic playback visibly showed the older Teen Titans animation while the player retained the Teen Titans Go! title and episode.
- The player detected a duration mismatch: 1,385 seconds returned versus 660 seconds expected, and displayed its different-title warning. Incorrect playback still proceeded. A subsequent source attempt showed the same mismatch.
- Logs recorded a saved pause position of 202.1 / 1,385.3 seconds (15%). Consequently this path also fails to protect progress from a mismatched video. Playback was stopped; existing history was not reset or reassigned.

This is an end-to-end failure, distinct from the two pre-existing harness failures. The provider response identity assertion (or lack thereof) has not yet been captured, so the exact response-level reason it passes the guard remains unconfirmed. A duration warning is insufficient to treat this case as resolved. Do not describe the BlueStacks test as passed or the namesake issue as complete.


## Follow-up fix and verification — 2 December 2026

The reproduction exposed two shared-player gaps: the progress guard only rejected very short videos (and required at least 15 minutes of expected runtime), while the duration warning could skip only one automatic source. A subsequent 23-minute source for an 11-minute episode could keep playing and write progress. Explicit AIO ID validation alone cannot detect video content behind an unidentified URL.

- Stop a source whose measured duration exceeds twice the expected runtime by more than ten minutes. Apply this on every source, including manual choices, late runtime/metadata and old title-wide keep preferences. Ordinary exact-double episodes, multipart playback, missing runtime and compatible ID-less streams retain their existing behavior.
- Block rejected playback at checkpoint, close, statistics, watch-session and next-episode boundaries. Keep existing history records unchanged; do not reassign or delete the earlier test's progress.
- Hide the rejected candidate from the source sheet and its counts, and exclude it from automatic and policy-based resolution. Preserve stable indices and other candidates from the same provider. The rejection flag belongs to the current stream list, not the show's title or another namesake's history.
- Use bounded fallback without reconnecting the rejected URL or transferring its playback position. Preserve a useful mismatch explanation if later alternatives fail, with Open Sources available.

Verification: `bash tests/namesake_identity.sh` passes, including the real shared-player runtime/history test and actual source-sheet visible-count checks. The same-title fixtures retain both histories and prove that a compatible ID-less source still saves legitimate progress. `tests/player_fonte_duracao.sh`, failover policy and multipart regressions pass. The AIO transport and response-identity tests pass with AddressSanitizer/UndefinedBehaviorSanitizer. Android debug builds and webOS/native TPK compile-mode checks pass; the host application build also passed during integration.

BlueStacks: the first patched build stopped the reproduced 1,385-second video against 660 seconds expected and entered fallback. The final source-list build played Teen Titans Go! S3 E1, Cat's Fancy, with the correct animation and a measured duration of 639 seconds (10:39), maintaining `tt2771780:3:1`. Compatible playback recorded progress under that episode. Playback was stopped after verification. The source-sheet hiding behavior is verified by the deterministic shared-core test, rather than claiming every live AIO source was independently verified.

Optional full-player sanitizer runs cannot start on this Mac: the installed Homebrew SDL library aborts in `dllinit` before test `main`. A minimal SDL-only sanitizer executable reproduces the system-service initialization problem. This environment limitation is not a passing sanitizer result and is separate from the two pre-existing harness failures in `KNOWN-HARNESS-FAILURES.md`.

Remaining limitation: unidentified URLs with no contradictory identifiers or runtime evidence cannot be independently verified. No Samsung manual testing is required.

## Sources-menu follow-up — 2 December 2026

The S3 E2 / Leg Day report exposed a remaining response-validation gap: nested AIO release/transport objects were ignored by the earlier explicit-ID guard. The new local negative control confirms that the old guard accepts nested `streamData.parsedFile.type="movie"` for `tt2771780:3:2`; the updated guard rejects it, conflicting nested Hunger Games IDs, and incompatible nested episode coordinates before publication or recommendation. Opaque stream IDs, release titles and filenames are still not used as identity proof. No original payload for the reported live result was retained, so its precise cause is not claimed as confirmed.

See [Sources implementation, actual screenshots and bounded validation](SOURCES-MENU.md). The existing runtime/progress protection remains; legitimate ID-less streams remain supported. No further manual Samsung testing is requested.

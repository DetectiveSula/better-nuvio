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

Status: **failed; namesake work remains open**. Commit `048a25def` protects explicit response identities, but does not prevent this live provider substitution.

- Installed the Android debug build in BlueStacks and searched for `teen titans go`.
- Opened Teen Titans Go! (2013). Logs confirmed metadata identity `series/tt2771780` and selected episode `tt2771780:3:1`, displayed as S3 E1, Cat's Fancy.
- AIO returned HTTP 200 and 32 sources. Automatic playback visibly showed the older Teen Titans animation while the player retained the Teen Titans Go! title and episode.
- The player detected a duration mismatch: 1,385 seconds returned versus 660 seconds expected, and displayed its different-title warning. Incorrect playback still proceeded. A subsequent source attempt showed the same mismatch.
- Logs recorded a saved pause position of 202.1 / 1,385.3 seconds (15%). Consequently this path also fails to protect progress from a mismatched video. Playback was stopped; existing history was not reset or reassigned.

This is an end-to-end failure, distinct from the two pre-existing harness failures. The provider response identity assertion (or lack thereof) has not yet been captured, so the exact response-level reason it passes the guard remains unconfirmed. A duration warning is insufficient to treat this case as resolved. Do not describe the BlueStacks test as passed or the namesake issue as complete.

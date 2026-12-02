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

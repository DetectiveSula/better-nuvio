# Sources menu and episode identity — 2 December 2026

Implemented in the shared source, with local screenshots from the actual renderer. No generated design image is used as validation. No Samsung connection, installation, new TPK, commit or push was made for this increment. The earlier Debug 1.0.16 package does not contain this redesign.

## Sources presentation

- The selected show appears once in the header. Season/episode coordinates come from the requested source-list identity. The episode title is read from the same catalogue identity, with a metadata-version cache; a different detail-page episode cannot supply the name.
- VOD rows lead with resolution and release quality, for example `1080p WEB-DL` or `4K BluRay REMUX`. Release group, declared languages and HDR appear as secondary information. Unknown HDR information is not presented as confirmed SDR. Repeated title names, resolution/HDR group headings and duplicate quality badges are removed.
- The actual eligible automatic recommendation is pinned before the remaining configured order, including addon-order and filtered/sorted lists. Playback-policy ordering, quotas and stable source indices are unchanged. A saved/manual source remains identifiable without displacing the recommendation from the top.
- Verified duplicate routes collapse into one expandable entry. Right or OK expands; Left collapses and returns focus to the parent. Expanded routes remain individually selectable. Info opens the selected route's details; existing hold-OK multipart behavior remains after expansion.
- Grouping requires identical playable URLs and request headers, or matching valid torrent hash and known file index. It also requires compatible declared quality, size, languages/tracks and cache state. Filenames, labels, approximate file sizes and unknown torrent file indices are insufficient. Opaque client-resolve URLs do not establish equality. The source list itself is never deduplicated or mutated.
- A dedicated, keyboard/pointer-accessible Filters surface contains MP4/cache/audio controls and exclusions for resolution, release quality, HDR, audio, channels, codec and language. These use the existing persistent filter configuration. Back returns through submenu levels, then to Sources. Writes are guarded by the profile/session that opened the sheet. SDR recovery remains available where supported, including the original Live TV action.
- Full filenames, raw addon descriptions, audio/subtitle details and connection/StreamFit information remain behind Info. Existing underlying metadata and routes are retained. Non-video and failed-source warnings remain visible. Unknown cache status no longer crowds every VOD provider label; known cache states remain available.
- The existing glass material, panel geometry, focus styling and scroll animation are retained. Unfocused primary/secondary text is brighter; selected filter text follows the configured focus contrast rather than rendering white on a white focus surface.

## Rendering and navigation validation

`bash tests/sources_menu.sh build/sources-menu` renders the actual current and previous Sources implementations against the same synthetic streams. With `SOURCE_MENU_UBSAN=1`, the menu/projection/keyboard code is instrumented with UBSan. Platform-service objects are shared with the existing offline settings fixture, built first with:

```
TPK_SETTINGS_OBJ=/tmp/nuvio-sources-objects bash tests/tpk_settings_perf.sh
SOURCE_MENU_UBSAN=1 bash tests/sources_menu.sh build/sources-menu
```

The fixture verifies the exact `Teen Titans Go! / S3 E2 / Leg Day` header, removal of a conflicting Hunger Games result before recommendation, recommendation promotion from below another addon result, duplicate expansion/collapse and route identity, unchanged row heights across idle frames, cached projection, Info/Back, nested filter navigation, persistent exclusion apply/undo, and preserved Live TV actions. Screenshots cover the main list, expanded group, collapsed group, details, Filters, resolution exclusions and Live TV.

The 1920×1080 before/after comparison preserves all 1,080,000 pixels in the background region outside the Sources panel. Changes to text/layout inside the panel are intentional. The same glass-capture rate was observed in both versions.

Local warm fixture workload over 120 frames:

| Counter | Previous | Redesign |
| --- | ---: | ---: |
| Renderer primitives/frame | 65 | 42 |
| Glass captures/frame | 0.392 | 0.392 |

These are renderer counters from an offscreen Mac fixture, not GPU timestamps, presented FPS or measurements of a Samsung display. The reduction includes both compact rows and collapsed duplicate entries. No Samsung performance gain is asserted without hardware evidence.

The grouping table and layout projection rebuild only when list/settings evidence changes or the user expands/collapses a group. Frame updates retain the previous virtualised visible-row traversal. Duplicate comparisons, hash-table allocation and episode-name searches are excluded from steady frame drawing. Unknown/unmatchable sources bypass the hash table rather than accumulating collision chains. No new render target, image decoder, GPU synchronization or file/network operation is added to the normal draw path.

## Hunger Games versus S3 E2 — Leg Day

The previous fixes reject explicit root/stream content IDs and season/episode coordinates, and stop runtime mismatches before saving progress. They preserve ordinary Stremio streams without asserted content IDs. They did **not** inspect AIO's nested transport/release objects, including `streamData.parsedFile`, `streamData.ids` and `clientResolve.stream.raw`.

A deterministic negative control using the pre-change header accepts this response for request `tt2771780:3:2`:

```
{"streams":[{"url":"https://video.invalid/right",
  "streamData":{"id":"opaque-aio-source",
    "parsedFile":{"type":"movie","title":"The Hunger Games"}}}]}
```

The patched guard rejects it before parsing/publishing/caching the source list. It also rejects a nested Hunger Games IMDb ID (`tt1392170`), incompatible nested season/episode values or arrays, and conflicting metadata in client-resolve/raw objects. Valid episode packs containing the selected episode remain accepted. Plain AIO stream IDs, raw opaque payloads, titles, filenames and release years remain insufficient to establish content identity. Inspectable objects are bounded to eight known wrapper levels.

Tests include the exact selected episode coordinates and both contradictory and compatible nested payloads. The real renderer receives four accepted sources rather than the five-input fixture, so the conflicting movie has no row and cannot become its recommendation. The old header demonstrably fails this new regression (`expected 0, got 1`); the updated parser passes under ASan/UBSan.

**Limit:** no original provider response for the reported Leg Day/Hunger Games result was present in the retained material inspected. The nested-metadata gap is confirmed and reproduced locally, but cannot be certified as the precise cause of that live provider result. A URL with no contradictory identity or runtime evidence cannot be independently identified by its filename, name or quality badges. The implementation preserves legitimate ID-less Stremio sources and does not claim every opaque URL is content-verified. Existing runtime mismatch rejection and history protection remain in place. No additional manual TV testing is requested.

## Regression evidence

Focused passing checks are retained in `build/sources-menu/`:

- `stream_identity.sh` with ASan/UBSan, including the exact S3 E2 fixtures and the pre-change negative control.
- `aio_stream_identity.sh` with ASan/UBSan, using actual addon transport/parser/cache ownership and history fixtures.
- `source_duplicate.c` under ASan/UBSan for strict grouping proof and distinct headers/tokens/tracks/file indices.
- `source_projection.sh`: the actual projection function extracted unchanged, with a simple row-append layout double, under ASan/UBSan. Covers 1,024 sources, stable groups, pinning, expansion, generation reset, track differences, cached allocation, unmatchable-source handling and OOM recovery. Actual drawing is tested separately under UBSan.
- Actual Sources graphical/remote fixture and numerical before/after pixel comparison.
- `player_namesake_runtime.sh`: repeated-source runtime rejection, history preservation and ID-less compatibility.
- `stream_cache_filter.sh`: cache counts, source identity/focus after asynchronous removal, Off/provider/key changes, errors/unknown/direct/live streams, hard limits, sorted autoplay eligibility and zero transport mutations. Only presentation-order expectations were updated to account for recommendation pinning; playback-policy order assertions remain unchanged.
- `fonteauto.sh`, `fontefalha.sh`, `partes.sh`, `streams_idade.sh` and `stream_filter_metadata.sh`.
- Native Samsung compile-mode syntax check of `streams.c` with `NV_TPK` and `NV_SEM_ATUALIZACAO`.

This is focused local validation, not a complete production regression sign-off or device validation. Prior unrelated baseline exceptions remain recorded in the earlier release-candidate notes. Full graphical ASan is not claimed because of the previously documented SDL initializer failure on this Mac; CPU ASan and graphical UBSan are reported separately.

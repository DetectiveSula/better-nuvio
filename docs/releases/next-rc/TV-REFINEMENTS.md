# TV refinements and BlueStacks follow-up

Current state after the user's 2 December 2026 follow-up: **Home and Details use their original text sizes again**, including Home card/tag text and proportional tag/avatar/button geometry. The menu, Search, Family material and logo fixes remain. Other TV screens retain the 12% primary / 17% secondary typography policy; desktop and Android mobile remain unscaled.

## Home and Details typography check

`app_desenhar` selects the original font policy for Home and Details. Font caches reset only when the effective policy changes, rather than on each draw. The direct Home/Details renderer fixtures select that same policy. Synopsis leading, tag padding/height and Family avatar sizing follow it; Home action height is back to its original value.

The real-font UBSan regression checks original Home/Details bodies, TV → mobile → TV restoration, return to the larger policy on other TV screens, and 100 repeated frames without extra text rasterization. The five-target device matrix covers desktop, Android phone/TV, webOS, Samsung native and web host classification. New Episode remains its exact original 21px bold / 34px pill path; the earlier controlled crop compared 26,000 pixels with zero differences.

The earlier enlarged-Home screenshots in `build/tv-refinements/` are historical evidence from before the user's revert, not the final typography.

## Christmas scrolling check

The first promotion-only fix was insufficient. BlueStacks reproduced the user's scrolling report. A temporary, credential-safe trace caught a title changing from an already loaded logo URL/texture to another metadata URL and a zero texture: the existing bitmap was bypassed and fallback text appeared. A single hero-focus snapshot did not protect other cards when metadata/focus changed.

The final policy keeps one successful logo URL per IMDb/type/quality identity in a bounded 64-entry selection table (about 38 KiB). A read-only texture-cache probe preserves the loaded choice through metadata enrichment and focus changes. Actual eviction/failure releases it; explicit artwork choices still take precedence. Different titles/types cannot inherit each other's selection. Details opening uses the same per-title selection. No extra download is needed to maintain the selection.

The shared texture API also retains its existing logo through promotion, requires a genuine 2× promotion jump, includes loaded logos in the existing bounded row residency, and evicts cold artwork before cold logos. Logos remain reclaimable under the same byte/slot budgets. Dark-logo tinting now respects internal luminance variation, avoiding flattening multitone artwork into an opaque white silhouette.

After the per-title fix, the traced scrolling run covered 16 title identities with **zero loaded-title → fallback transitions and zero loaded-title URL switches**. This excludes initial not-yet-loaded logos. Local traces and recordings are under `build/android-tv-preview/`; the temporary tracing code was removed from the final build.

`tests/logo_metadata_stability.sh` passes under ASan/UBSan: metadata refresh, alternating focus, direct Details opening, movie/series isolation, actual eviction and quality changes. The full `artehero` policy fixture passes for native and web builds. The focused texture-cache regression passes UBSan for 300 repeated requests, cancellation, stale-title rejection, bounded residency, multitone tinting and eviction ordering. A cache containing only cold logos remains reclaimable.

## Details menu check

Watched/unwatched and Sources use the existing three-dot menu. Play, Library and three-dot retain their existing materials and focus behavior. Resume-from-start and reminders retain their eligibility/routing. As before, whole-title watched toggling is a movie action; series keep episode controls.

Movie/series renderer fixtures verify remaining action mapping, menu availability, Sources/watched routing and rejection of a watched action after the title changes.

## Search check

People collection, result row, filter category and person-search scheduling/polling were removed. Movie/TV search and Details cast/crew remain. The real Search renderer fixture injects a person provider and verifies zero calls, zero People results, movie/TV filters and restoration of All. Title-selection/Back regression also passes.

## Continue Watching check

The user's Home typography revert restores the original informational tag sizes and padding. Card dimensions, artwork, progress bars and New Episode styling remain original. Bounded neutral-tag rendering prevents long strings from overlapping their cards.

## Family Watching check

The user's Home typography revert restores original profile/status text and avatar sizes. The requested material improvement remains: profile and displayed status tags, including In Progress, use Continue Watching's neutral RGB 0.10/0.11/0.13 at 85% opacity with the same rounded rendering. Profile/status labels reserve each other's space and truncate rather than overlap. Compact layouts retain their existing status-visibility rules. Artwork, cards, progress and focus/live animations retain their existing paths.

## Preview, validation and limits

The user explicitly requested the BlueStacks preview after the original local-only work. The existing `space.nuvio.nativelegacy.strictdebug` package was updated in place with `adb install -r`; accounts/settings were retained. BlueStacks identifies as a phone, so an isolated Debug-only `NV_TV_READABILITY_TEST` flag previews TV sizing in TV mode. The app log confirms `modo=tv`, drawable 3840×2160 and canvas 1920×1080. Home/Details remain exempt even in that preview. The flag is confined to `build/android-tv-preview/nuvio-env.cmake`; release configuration is unchanged.

Final focused tests: `SANITIZE=1 bash tests/tv_refinements.sh` and `SANITIZE=1 bash tests/logo_metadata_stability.sh`. GUI tests use UBSan separately from the known macOS SDL+ASan startup limitation; the URL-policy test uses both sanitizers without SDL startup. Logs are `build/android-tv-preview/final-tests.log`, `logo-metadata-tests.log`, `artehero-regression.log` and `final-build.log`.

Earlier focused checks also pass: `texfila`, `texbruto`, `text_camadas`, `home_hero_layout`, `busca_titulo`, `logofila`, `familia`, and `familia_partilha`. The older `logorapido.sh` omits `epdata.c`/`metaep.c` from its compile list and fails to link unchanged; its actual fixture passes with those dependencies supplied in a temporary runner. Existing account-sync baseline exceptions in `tools/samsung-lab/RELEASE-CANDIDATE.md` remain unresolved and are not counted as passes.

No Sources formatting files were edited in this task. Intentional Family, Sources, identity/autoplay and darker-glass work was preserved. No commits, pushes, releases or production deployment occurred. No Samsung device was contacted or updated. Its frozen Debug package is unchanged. Physical Samsung driver timing, HDR composition and memory behavior remain unverified. Direct EGL and the render-target ring remain disabled; no shader/blur/capture pass or GPU budget increase was added.

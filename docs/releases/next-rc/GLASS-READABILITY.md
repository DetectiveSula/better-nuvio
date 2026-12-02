# Shared glass readability

The shared material now uses a darker neutral charcoal tint, stronger panel and modal density, and a stronger brightness-adaptive scrim. Sources, Settings, player chrome and callers of the shared material inherit the treatment. Hardware-video overlays remain translucent and retain their existing video-plane handling.

The existing opacity preference still varies the material within a readability floor. Density-driven fades remain continuous, and animation alpha, timing, geometry and layout are unchanged. Focus surfaces use stronger existing tint/highlight layers. Settings values and metadata are brighter; its existing modal veil provides stronger background dimming.

## Local validation

`bash tests/glass_readability.sh build/glass-readability/materials` exercises the actual renderer with `NV_TPK` (Samsung's existing reduced-sample shader path), bright, dark and striped backgrounds, actual Sources and Settings captures, and existing video/neutral-glass regression fixtures. `bash tests/glass_density.sh` tests the actual scalar policy under AddressSanitizer and UndefinedBehaviorSanitizer.

For secondary text RGB 214 on the sampled panel interior, the bright-background contrast increases from 3.508:1 to 7.359:1; dark-background contrast increases from 11.851:1 to 13.092:1. These are controlled material samples, not a claim that every label on every screen meets the same ratio.

The 60-frame warmed material scenes retain identical primitive counts (1440 for dark/white; 2160 for stripes), zero captures and zero blur passes. No shader text, texture sampling, framebuffer allocation, blur pass, cache invalidation policy or GPU readback was added. Existing neutral-glass tests retain real blur; video tests retain hardware-plane isolation and governor recovery.

## Boundaries

These are macOS OpenGL simulations using the Samsung shader configuration. Physical S90C brightness, HDR/video composition, viewing-distance readability and device frame times remain unverified. No new TV installation, diagnostic package, deployment or production commit is part of this change. The direct EGL backend and render-target ring remain untouched and disabled.

Actual Sources navigation passes under UBSan, including Filters, Info, duplicate expansion, recommendation order, identity rejection and Back restoration. Its surrounding 1,080,000-pixel region remains unchanged. Actual Settings static/moving captures retain identical counters: static 85 rectangles, moving 100; no captures or blur passes. The existing Settings moving text-raster budget fails equally before/after (0.53/frame against 0.50); no assertion was relaxed. The comparison runner records that baseline failure and separately rejects increased work counters.

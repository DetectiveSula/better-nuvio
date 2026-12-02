# Android HEVC Main10 autoplay compatibility

The 2 December BlueStacks log shows Media3 rejecting a 1916×1076 HEVC Main10 stream (`hvc1.2.4.L120.90`) with `NO_EXCEEDS_CAPABILITIES`, followed by decoder error 4003 from `c2.android.hevc.decoder`. Automatic playback reported its configured three attempts exhausted. This demonstrates an emulator codec limitation; it does not establish Samsung S90C incompatibility.

Android previously reported hardware 4K codec-family support, which cannot describe a 1080p Main10 limitation. It now queries HEVC profile support once per process, including software decoders. A positive Main10/HDR10/HDR10+ profile keeps sources eligible. Missing decoders, empty profiles and failed queries remain unknown. Only a confirmed negative excludes explicitly labelled HEVC 10-bit/Main10 sources from automatic selection, preferred picks and candidate verification. AVC, HEVC 8-bit and unknown-depth sources are retained. The user's retry limit is unchanged.

`tests/decoder409.c` exercises the real selection code: known negative skips a preferred 1080p Main10 source and reaches AVC; supported/unknown capability preserves it, and HEVC 8-bit and unknown-depth sources remain eligible. Existing decoder, audio-error and network-error regressions also pass under UBSan. No successful playback is claimed from these policy tests; the BlueStacks startup probe and a subsequent playback attempt must verify the device-specific result.

The Samsung 1.0.17 frozen Sources/glass package was compiled independently before this Android-specific follow-up. Its GLView backend, updater and renderer policy remain unchanged.

A standalone `app_process` query of the real BlueStacks API confirms both `c2.android.hevc.decoder` and `OMX.google.hevc.decoder` advertise profiles 1 and 4, with no Main10 profile. The same aggregation returns `HEVC_MAIN10=0`. The updated Debug APK was installed in place and launched successfully. Subsequent successful playback is not yet verified.

Follow-up: decoder classification now reads canonical AIO codec tags, and parser classification retains structured bitDepth/bit_depth=10. A parser-to-selector UBSan regression proves that generic image/compact labels do not bypass the compatibility filter. The identity/runtime safeguard was not relaxed: previous live evidence showed the original Teen Titans animation for a Teen Titans Go request. The corrected Android Debug APK was installed in place; successful playback remains unverified.

// Where the seek-bar thumbnails are made on the device itself (miniatura.c)
// instead of coming from the Seekr API (seekr.c): the Samsung .tpk for Tizen
// 6.0+ and Android. LG webOS, the .wgt (WebAssembly), the Tizen 4/5 package
// and the desktop builds keep Seekr.
//
// The engine is Nuvio Legacy 2.0.9's (Namer03/NuvioLN-prebuilds,
// release/2.0.9, src/miniatura*.c, GPL-3.0; motor by Namer03, first engine by
// obadevyh), ported 03/12/2026 without its Android hardware-decoder route.
#ifndef NV_MINIPLAT_H
#define NV_MINIPLAT_H
#if (defined(NV_TPK) && !defined(NV_TPK40)) || defined(NV_ANDROID)
#define NV_MINIATURAS 1
#endif
#endif

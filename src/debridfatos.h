// What regular Nuvio (NuvioTV 1.1.1) reads from one debrid source before it
// applies the account's TorBox stream preferences: DirectDebridStreamFilter's
// StreamFacts, kept as small enums and bit sets so the Stream stays light.
//
// The enum orders are NuvioTV's own (DebridSettings.kt): the preference JSON
// the account stores names them, and the "preferred" defaults follow them.
#ifndef NV_DEBRIDFATOS_H
#define NV_DEBRIDFATOS_H

enum { DR_RES_2160, DR_RES_1440, DR_RES_1080, DR_RES_720, DR_RES_576, DR_RES_480,
       DR_RES_360, DR_RES_UNKNOWN, DR_RES_N };
enum { DR_Q_REMUX, DR_Q_BLURAY, DR_Q_WEBDL, DR_Q_WEBRIP, DR_Q_HDRIP, DR_Q_HCHDRIP,
       DR_Q_DVDRIP, DR_Q_HDTV, DR_Q_CAM, DR_Q_TS, DR_Q_TC, DR_Q_SCR, DR_Q_UNKNOWN, DR_Q_N };
enum { DR_V_HDR_DV, DR_V_DV_ONLY, DR_V_HDR_ONLY, DR_V_HDR10P, DR_V_HDR10, DR_V_DV,
       DR_V_HDR, DR_V_HLG, DR_V_10BIT, DR_V_3D, DR_V_IMAX, DR_V_AI, DR_V_SDR,
       DR_V_HOU, DR_V_HSBS, DR_V_UNKNOWN, DR_V_N };
enum { DR_A_ATMOS, DR_A_DDP, DR_A_DD, DR_A_DTSX, DR_A_DTSHDMA, DR_A_DTSHD, DR_A_DTSES,
       DR_A_DTS, DR_A_TRUEHD, DR_A_OPUS, DR_A_FLAC, DR_A_AAC, DR_A_UNKNOWN, DR_A_N };
enum { DR_C_20, DR_C_51, DR_C_61, DR_C_71, DR_C_UNKNOWN, DR_C_N };
enum { DR_E_AV1, DR_E_HEVC, DR_E_AVC, DR_E_XVID, DR_E_DIVX, DR_E_UNKNOWN, DR_E_N };
enum { DR_L_EN, DR_L_HI, DR_L_IT, DR_L_ES, DR_L_FR, DR_L_DE, DR_L_PT, DR_L_PL, DR_L_CS,
       DR_L_LA, DR_L_JA, DR_L_KO, DR_L_ZH, DR_L_HE, DR_L_MULTI, DR_L_UNKNOWN, DR_L_N };

enum { DR_SERV_NENHUM, DR_SERV_TORBOX, DR_SERV_PREMIUMIZE, DR_SERV_REALDEBRID };

typedef struct {
  unsigned char gerido;   // Stream.isDirectDebrid(): clientResolve debrid, known service, isCached true
  unsigned char servico;  // DR_SERV_*
  unsigned char res, qual, enc;
  unsigned char canais;   // bit per DR_C_*
  unsigned short visual, audio, linguas; // bit per DR_V_* / DR_A_* / DR_L_*
  long long tamanho;      // bytes, -1 when unknown
  char grupo[48];
} DebridFatos;

// clientResolve.service -> DR_SERV_* (DebridProviders.byId: trimmed, any case).
#include <ctype.h>
#include <string.h>
static inline int drServico(const char *s) {
  char b[24];
  size_t k = 0;
  if (!s) return DR_SERV_NENHUM;
  while (*s && isspace((unsigned char)*s)) s++;
  for (; *s && k + 1 < sizeof b; s++) b[k++] = (char)tolower((unsigned char)*s);
  while (k && isspace((unsigned char)b[k - 1])) k--;
  b[k] = 0;
  return !strcmp(b, "torbox") ? DR_SERV_TORBOX : !strcmp(b, "premiumize") ? DR_SERV_PREMIUMIZE :
         !strcmp(b, "realdebrid") ? DR_SERV_REALDEBRID : DR_SERV_NENHUM;
}

#endif

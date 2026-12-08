#include "serializa.h"

#include <stdio.h>
#include <string.h>

int jsonEscapar(const char* entrada, char* saida, size_t cap) {
  if (!saida || cap == 0) return -1;
  size_t n = 0;
  if (!entrada) entrada = "";
  for (const unsigned char* p = (const unsigned char*)entrada; *p; p++) {
    char tmp[8];
    const char* pedaco;
    size_t len;
    switch (*p) {
      case '"':  pedaco = "\\\""; len = 2; break;
      case '\\': pedaco = "\\\\"; len = 2; break;
      case '\n': pedaco = "\\n";  len = 2; break;
      case '\r': pedaco = "\\r";  len = 2; break;
      case '\t': pedaco = "\\t";  len = 2; break;
      default:
        if (*p < 0x20) {
          snprintf(tmp, sizeof(tmp), "\\u%04x", (unsigned)*p);
          pedaco = tmp;
          len = 6;
        } else {
          tmp[0] = (char)*p;
          tmp[1] = '\0';
          pedaco = tmp;
          len = 1;
        }
    }
    if (n + len + 1 > cap) return -1;
    memcpy(saida + n, pedaco, len);
    n += len;
  }
  saida[n] = '\0';
  return (int)n;
}

namespace {
// Escritor que só avança se o pedaço inteiro couber.
struct Escritor {
  char*  buf;
  size_t cap;
  size_t n;
  bool anexar(const char* s, size_t len) {
    if (n + len + 1 > cap) return false;
    memcpy(buf + n, s, len);
    n += len;
    buf[n] = '\0';
    return true;
  }
  bool anexar(const char* s) { return anexar(s, strlen(s)); }
};
}  // namespace

size_t serializarLote(const LoteRtc& lote, uint16_t maxItens, const InfoEnvio& info,
                      char* buf, size_t cap, uint16_t* incluidas) {
  if (incluidas) *incluidas = 0;
  if (!buf || cap == 0) return 0;
  buf[0] = '\0';
  Escritor w{buf, cap, 0};

  char esc[96];
  char tmp[160];

  if (jsonEscapar(info.dispositivo, esc, sizeof(esc)) < 0) return 0;
  if (!w.anexar("{\"dispositivo\":\"") || !w.anexar(esc) || !w.anexar("\"")) return 0;

  if (info.token && info.token[0]) {
    if (jsonEscapar(info.token, esc, sizeof(esc)) < 0) return 0;
    if (!w.anexar(",\"token\":\"") || !w.anexar(esc) || !w.anexar("\"")) return 0;
  }

  int len = snprintf(tmp, sizeof(tmp),
                     ",\"agora_s\":%lu,\"boots\":%lu,\"descartadas\":%lu,"
                     "\"intervalo_s\":%lu,\"rssi\":%d,\"leituras\":[",
                     (unsigned long)info.agoraS, (unsigned long)info.boots,
                     (unsigned long)info.descartadas, (unsigned long)info.intervaloS,
                     (int)info.rssi);
  if (len < 0 || !w.anexar(tmp, (size_t)len)) return 0;

  const char* fecho = "]}";
  const size_t lenFecho = 2;
  uint16_t total = loteTamanho(lote);
  if (maxItens < total) total = maxItens;

  uint16_t k = 0;
  for (; k < total; k++) {
    const Leitura* it = loteObter(lote, k);
    len = snprintf(tmp, sizeof(tmp), "%s{\"seq\":%lu,\"t\":%lu,\"ldr_mv\":%u,\"pot_mv\":%u}",
                   k ? "," : "", (unsigned long)it->seq, (unsigned long)it->t,
                   (unsigned)it->ldrMv, (unsigned)it->potMv);
    if (len < 0) break;
    // Garante espaço para fechar o JSON depois deste item.
    if (w.n + (size_t)len + lenFecho + 1 > cap) break;
    w.anexar(tmp, (size_t)len);
  }
  if (!w.anexar(fecho, lenFecho)) return 0;  // só falha se nem o cabeçalho couber
  if (incluidas) *incluidas = k;
  return w.n;
}

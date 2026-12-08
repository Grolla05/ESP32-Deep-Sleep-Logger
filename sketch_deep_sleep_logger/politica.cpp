#include "politica.h"

#include <string.h>

ModoBoot decidirModo(CausaWake causa, uint32_t msSegurado) {
  // Botão segurado no boot vence qualquer causa: é o jeito de "segurar" a placa
  // acordada para OTA/depuração, inclusive logo após ligar.
  if (msSegurado >= MANUTENCAO_SEGURAR_MS) return ModoBoot::Manutencao;
  if (causa == CausaWake::Botao) return ModoBoot::Resumo;
  return ModoBoot::Ciclo;
}

bool toqueEhLongo(uint32_t duracaoMs) { return duracaoMs >= TOQUE_LONGO_MS; }

void envioIniciar(EstadoEnvio& e) { memset(&e, 0, sizeof(e)); }

void envioNovoCiclo(EstadoEnvio& e) {
  if (e.ciclosDesdeTentativa < 0xFFFFFFFFUL) e.ciclosDesdeTentativa++;
}

uint32_t envioEsperaBackoff(const EstadoEnvio& e, const ConfigEnvio& c) {
  if (e.falhasSeguidas == 0) return 0;
  uint32_t exp = (uint32_t)(e.falhasSeguidas - 1);
  if (exp > c.backoffMaxExp) exp = c.backoffMaxExp;
  if (exp > 31) exp = 31;
  return 1UL << exp;  // 1, 2, 4, 8... ciclos
}

bool deveEnviar(const EstadoEnvio& e, uint16_t tamanhoLote, uint16_t capacidade,
                const ConfigEnvio& c, bool forcar) {
  if (tamanhoLote == 0) return false;
  if (forcar) return true;
  // Com o roteador fora do ar, não gastar Wi-Fi em todo ciclo.
  if (e.ciclosDesdeTentativa < envioEsperaBackoff(e, c)) return false;
  if (tamanhoLote >= c.loteN) return true;
  uint32_t limiteCheio = capacidade > c.margemCheio ? capacidade - c.margemCheio : 0;
  return tamanhoLote >= limiteCheio;
}

void envioRegistrar(EstadoEnvio& e, bool ok, int codigoHttp, uint32_t agoraS) {
  e.ciclosDesdeTentativa = 0;
  if (codigoHttp > 32767) codigoHttp = 32767;
  if (codigoHttp < -32768) codigoHttp = -32768;
  e.ultimoHttp = (int16_t)codigoHttp;
  if (ok) {
    e.enviosOk++;
    e.falhasSeguidas = 0;
    e.ultimoEnvioOkT = agoraS;
  } else {
    e.enviosFalha++;
    if (e.falhasSeguidas < 0xFF) e.falhasSeguidas++;
  }
}

bool httpSucesso(int codigo) { return codigo >= 200 && codigo < 400; }

uint64_t agendarProximoMs(uint64_t agoraMs, uint64_t proximoAnteriorMs, uint32_t intervaloMs) {
  uint64_t novo = proximoAnteriorMs + intervaloMs;
  // Sem agenda, ou ficou para trás (ex.: manutenção longa): recomeça a partir de agora.
  if (proximoAnteriorMs == 0 || novo <= agoraMs) novo = agoraMs + intervaloMs;
  return novo;
}

uint64_t sonoAteProximoUs(uint64_t agoraMs, uint64_t proximoMs, uint32_t minimoMs) {
  uint64_t sonoMs = minimoMs;
  if (proximoMs > agoraMs && proximoMs - agoraMs > minimoMs) sonoMs = proximoMs - agoraMs;
  return sonoMs * 1000ULL;
}

bool wifiCacheValido(const CacheWifi& c) {
  if (c.magica != WIFI_CACHE_MAGICA) return false;
  if (c.canal < 1 || c.canal > 14) return false;
  bool tudoZero = true;
  for (int i = 0; i < 6; i++)
    if (c.bssid[i] != 0) tudoZero = false;
  return !tudoZero;
}

ModoWifi wifiPlanejar(const CacheWifi& c) {
  return wifiCacheValido(c) ? ModoWifi::Rapido : ModoWifi::Completo;
}

bool wifiRegistrar(CacheWifi& c, ModoWifi usado, bool ok, const uint8_t* bssid,
                   uint8_t canal) {
  if (ok) {
    if (bssid && canal >= 1 && canal <= 14) {
      c.magica = WIFI_CACHE_MAGICA;
      memcpy(c.bssid, bssid, 6);
      c.canal = canal;
    }
    return false;
  }
  if (usado == ModoWifi::Rapido) {
    memset(&c, 0, sizeof(c));
    return true;
  }
  return false;
}

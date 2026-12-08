#pragma once
// Decisões do ciclo acorda -> lê -> (envia?) -> dorme.
// C++ puro (sem Arduino.h): testável no host. O .ino só traduz o hardware
// (causa do wake, tempo de botão, código HTTP) para estes tipos.
#include <stdint.h>

// ---------- Causa do wake e modo de operação ----------

enum class CausaWake : uint8_t {
  Energizou,  // cold boot / reset (ESP_SLEEP_WAKEUP_UNDEFINED)
  Timer,      // ESP_SLEEP_WAKEUP_TIMER
  Botao,      // ESP_SLEEP_WAKEUP_EXT0
  Outra,      // qualquer outra fonte
};

enum class ModoBoot : uint8_t {
  Ciclo,       // lê sensores, envia se for a hora, volta a dormir (OLED desligada)
  Resumo,      // liga a OLED com o resumo do lote por alguns segundos, depois dorme
  Manutencao,  // fica acordado (Wi-Fi + OTA + tela ao vivo), não dorme
};

#define MANUTENCAO_SEGURAR_MS 3000UL  // botão segurado no boot por >= 3 s

// msSegurado: por quanto tempo o botão ficou apertado logo após o boot
// (o .ino mede até MANUTENCAO_SEGURAR_MS).
ModoBoot decidirModo(CausaWake causa, uint32_t msSegurado);

// Na manutenção: toque curto = enviar agora; toque longo = sair e dormir.
#define TOQUE_LONGO_MS 2000UL
bool toqueEhLongo(uint32_t duracaoMs);

// ---------- Quando enviar o lote ----------

struct ConfigEnvio {
  uint16_t loteN;          // envia quando houver pelo menos N leituras
  uint16_t margemCheio;    // ...ou quando faltar <= margem para encher o buffer
  uint8_t  backoffMaxExp;  // espera máxima após falhas = 2^exp ciclos
};

// POD: vive em RTC_DATA_ATTR (sem construtor).
struct EstadoEnvio {
  uint32_t ciclosDesdeTentativa;  // ciclos completados desde a última tentativa
  uint32_t enviosOk;
  uint32_t enviosFalha;
  uint32_t ultimoEnvioOkT;        // relógio (s) do último envio bem-sucedido
  int16_t  ultimoHttp;            // último código HTTP (<= 0 = erro de rede)
  uint8_t  falhasSeguidas;
  uint8_t  reservado;
};

void envioIniciar(EstadoEnvio& e);
// Chamar uma vez por ciclo, antes de deveEnviar().
void envioNovoCiclo(EstadoEnvio& e);
// Ciclos de espera exigidos pelo backoff atual (0 = sem falhas pendentes).
uint32_t envioEsperaBackoff(const EstadoEnvio& e, const ConfigEnvio& c);
// forcar = pedido manual (manutenção). Lote vazio nunca envia.
bool deveEnviar(const EstadoEnvio& e, uint16_t tamanhoLote, uint16_t capacidade,
                const ConfigEnvio& c, bool forcar);
void envioRegistrar(EstadoEnvio& e, bool ok, int codigoHttp, uint32_t agoraS);

// Apps Script responde 302 (redirect para o resultado) depois de executar o
// doPost; o firmware não segue o redirect para economizar energia.
bool httpSucesso(int codigo);

// ---------- Duração do sono ----------

// Agenda absoluta no relógio do dispositivo (ms desde o cold boot; o relógio
// RTC continua contando durante o deep sleep). Mantém o período de início a
// início sem acumular deriva, e um wake por botão não atrasa a próxima leitura.
// proximoAnteriorMs = 0 significa "sem agenda" (cold boot).
uint64_t agendarProximoMs(uint64_t agoraMs, uint64_t proximoAnteriorMs, uint32_t intervaloMs);
// Quanto dormir até o horário agendado. Nunca menos que minimoMs.
uint64_t sonoAteProximoUs(uint64_t agoraMs, uint64_t proximoMs, uint32_t minimoMs);

// ---------- Conexão Wi-Fi rápida (BSSID + canal em RTC) ----------

#define WIFI_CACHE_MAGICA 0x57464331UL  // "WFC1"

// POD: vive em RTC_DATA_ATTR.
struct CacheWifi {
  uint32_t magica;
  uint8_t  bssid[6];
  uint8_t  canal;
  uint8_t  reservado;
};

enum class ModoWifi : uint8_t {
  Rapido,    // WiFi.begin(ssid, senha, canal, bssid): pula o scan (< 1 s)
  Completo,  // WiFi.begin(ssid, senha): scan de todos os canais (2-4 s)
};

bool     wifiCacheValido(const CacheWifi& c);
ModoWifi wifiPlanejar(const CacheWifi& c);
// Registra o resultado da tentativa. Em sucesso guarda BSSID/canal.
// Se a tentativa rápida falhar, invalida o cache e retorna true
// ("tente de novo agora em modo completo": o roteador pode ter mudado de canal).
bool wifiRegistrar(CacheWifi& c, ModoWifi usado, bool ok, const uint8_t* bssid,
                   uint8_t canal);

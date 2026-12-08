#pragma once
// Serialização do lote em JSON para o HTTP POST (Apps Script ou webhook).
// C++ puro, sem alocação dinâmica e sem ArduinoJson: escreve direto num
// buffer de tamanho fixo e para antes de estourar (envia o que couber).
//
// Formato:
// {"dispositivo":"logger-01","token":"...","agora_s":3600,"boots":13,
//  "descartadas":0,"intervalo_s":300,"rssi":-61,
//  "leituras":[{"seq":1,"t":0,"ldr_mv":1234,"pot_mv":2010}, ...]}
//
// O ESP32 não sabe a hora real (sem NTP para economizar energia): "t" é o
// relógio do dispositivo em segundos e "agora_s" é esse relógio no momento do
// envio. Quem recebe calcula: data_leitura = data_recebimento - (agora_s - t).
#include <stddef.h>
#include <stdint.h>

#include "lote.h"

struct InfoEnvio {
  const char* dispositivo;  // identificador do logger
  const char* token;        // segredo simples para o Apps Script (nullptr/"" = omite)
  uint32_t    agoraS;
  uint32_t    boots;
  uint32_t    descartadas;
  uint32_t    intervaloS;
  int16_t     rssi;
};

// Escapa uma string para JSON (aspas, barra invertida e controles).
// Retorna o tamanho escrito (sem o '\0') ou -1 se não couber em cap.
int jsonEscapar(const char* entrada, char* saida, size_t cap);

// Serializa até maxItens leituras (as mais antigas primeiro).
// Retorna o tamanho do JSON (sem '\0') ou 0 se nem o cabeçalho couber.
// *incluidas recebe quantas leituras entraram: só essas devem ser
// confirmadas com loteConfirmarEnvio() depois de um envio bem-sucedido.
size_t serializarLote(const LoteRtc& lote, uint16_t maxItens, const InfoEnvio& info,
                      char* buf, size_t cap, uint16_t* incluidas);

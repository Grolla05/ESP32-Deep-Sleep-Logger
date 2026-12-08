#pragma once
// Buffer de leituras que sobrevive ao deep sleep (RTC slow memory).
// C++ puro (sem Arduino.h): testável no host.
//
// IMPORTANTE: LoteRtc é um POD de propósito (sem construtor, sem membros com
// inicializador). Variáveis RTC_DATA_ATTR com construtor não trivial seriam
// reinicializadas a cada wake pelos construtores globais, apagando o lote.
// A validade é conferida pela "mágica" + versão (loteValido / loteGarantir).
#include <stddef.h>
#include <stdint.h>

#ifndef LOTE_CAPACIDADE
#define LOTE_CAPACIDADE 96   // 96 x 5 min = 8 h de leituras guardadas sem Wi-Fi
#endif

#define LOTE_MAGICA 0x4C4F4731UL  // "LOG1"
#define LOTE_VERSAO 1

struct Leitura {
  uint32_t seq;    // número sequencial da leitura (nunca repete desde o cold boot)
  uint32_t t;      // segundos do relógio do dispositivo (RTC, conta durante o sono)
  uint16_t ldrMv;  // tensão no divisor do LDR (mV)
  uint16_t potMv;  // tensão no cursor do potenciômetro (mV)
};

struct LoteRtc {
  uint32_t magica;
  uint16_t versao;
  uint16_t inicio;        // índice da leitura mais antiga
  uint16_t tamanho;       // quantas leituras válidas
  uint16_t reservado;
  uint32_t proximaSeq;    // seq da próxima leitura
  uint32_t descartadas;   // leituras perdidas por overflow (desde o cold boot)
  Leitura  itens[LOTE_CAPACIDADE];
};

enum class ResultadoAdd : uint8_t {
  Ok,               // havia espaço
  DescartouAntiga,  // buffer cheio: a mais antiga foi sobrescrita
};

void     loteIniciar(LoteRtc& l);
bool     loteValido(const LoteRtc& l);
// Se o conteúdo não for válido (cold boot, RTC corrompida, versão nova), zera.
// Retorna true se precisou reiniciar.
bool     loteGarantir(LoteRtc& l);

// Adiciona uma leitura (o seq é atribuído aqui e devolvido em *seqAtribuido).
ResultadoAdd loteAdicionar(LoteRtc& l, uint32_t t, uint16_t ldrMv, uint16_t potMv,
                           uint32_t* seqAtribuido = nullptr);

uint16_t loteTamanho(const LoteRtc& l);
bool     loteCheio(const LoteRtc& l);
uint16_t loteCapacidade();
// i = 0 é a mais antiga. Retorna nullptr fora do intervalo.
const Leitura* loteObter(const LoteRtc& l, uint16_t i);
// Remove as n mais antigas (depois de um envio confirmado). Retorna quantas removeu.
uint16_t loteConfirmarEnvio(LoteRtc& l, uint16_t n);

struct ResumoLote {
  uint16_t quantidade;
  uint16_t ldrMin, ldrMax, ldrMedia;
  uint16_t potMin, potMax, potMedia;
};
// Resumo para a tela OLED (wake por botão). Com lote vazio tudo fica 0.
ResumoLote loteResumo(const LoteRtc& l);

// Converte mV em 0..100 % da escala (fundoMv = tensão máxima esperada, ex. 3300).
uint8_t mvParaPercentual(uint16_t mv, uint16_t fundoMv);

#include "lote.h"

#include <string.h>

void loteIniciar(LoteRtc& l) {
  memset(&l, 0, sizeof(l));
  l.magica     = LOTE_MAGICA;
  l.versao     = LOTE_VERSAO;
  l.proximaSeq = 1;
}

bool loteValido(const LoteRtc& l) {
  return l.magica == LOTE_MAGICA && l.versao == LOTE_VERSAO &&
         l.inicio < LOTE_CAPACIDADE && l.tamanho <= LOTE_CAPACIDADE;
}

bool loteGarantir(LoteRtc& l) {
  if (loteValido(l)) return false;
  loteIniciar(l);
  return true;
}

uint16_t loteCapacidade() { return LOTE_CAPACIDADE; }
uint16_t loteTamanho(const LoteRtc& l) { return l.tamanho; }
bool     loteCheio(const LoteRtc& l) { return l.tamanho >= LOTE_CAPACIDADE; }

ResultadoAdd loteAdicionar(LoteRtc& l, uint32_t t, uint16_t ldrMv, uint16_t potMv,
                           uint32_t* seqAtribuido) {
  ResultadoAdd r = ResultadoAdd::Ok;
  if (l.tamanho >= LOTE_CAPACIDADE) {
    // Política de overflow: descarta a mais antiga (dados recentes valem mais).
    l.inicio = (uint16_t)((l.inicio + 1) % LOTE_CAPACIDADE);
    l.tamanho--;
    l.descartadas++;
    r = ResultadoAdd::DescartouAntiga;
  }
  uint16_t pos = (uint16_t)((l.inicio + l.tamanho) % LOTE_CAPACIDADE);
  Leitura& it = l.itens[pos];
  it.seq   = l.proximaSeq++;
  it.t     = t;
  it.ldrMv = ldrMv;
  it.potMv = potMv;
  l.tamanho++;
  if (seqAtribuido) *seqAtribuido = it.seq;
  return r;
}

const Leitura* loteObter(const LoteRtc& l, uint16_t i) {
  if (i >= l.tamanho) return nullptr;
  return &l.itens[(l.inicio + i) % LOTE_CAPACIDADE];
}

uint16_t loteConfirmarEnvio(LoteRtc& l, uint16_t n) {
  if (n > l.tamanho) n = l.tamanho;
  l.inicio  = (uint16_t)((l.inicio + n) % LOTE_CAPACIDADE);
  l.tamanho = (uint16_t)(l.tamanho - n);
  if (l.tamanho == 0) l.inicio = 0;
  return n;
}

ResumoLote loteResumo(const LoteRtc& l) {
  ResumoLote r;
  memset(&r, 0, sizeof(r));
  if (l.tamanho == 0) return r;
  uint32_t somaLdr = 0, somaPot = 0;
  r.ldrMin = r.potMin = 0xFFFF;
  for (uint16_t i = 0; i < l.tamanho; i++) {
    const Leitura* it = loteObter(l, i);
    if (it->ldrMv < r.ldrMin) r.ldrMin = it->ldrMv;
    if (it->ldrMv > r.ldrMax) r.ldrMax = it->ldrMv;
    if (it->potMv < r.potMin) r.potMin = it->potMv;
    if (it->potMv > r.potMax) r.potMax = it->potMv;
    somaLdr += it->ldrMv;
    somaPot += it->potMv;
  }
  r.quantidade = l.tamanho;
  r.ldrMedia   = (uint16_t)((somaLdr + l.tamanho / 2) / l.tamanho);
  r.potMedia   = (uint16_t)((somaPot + l.tamanho / 2) / l.tamanho);
  return r;
}

uint8_t mvParaPercentual(uint16_t mv, uint16_t fundoMv) {
  if (fundoMv == 0) return 0;
  if (mv >= fundoMv) return 100;
  return (uint8_t)(((uint32_t)mv * 100U + fundoMv / 2) / fundoMv);
}

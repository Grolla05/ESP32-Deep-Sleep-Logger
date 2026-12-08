#include <string.h>

#include "lote.h"
#include "unity.h"

static LoteRtc lote;

void setUp() { loteIniciar(lote); }
void tearDown() {}

static void test_iniciado_vazio_e_valido() {
  TEST_ASSERT_TRUE(loteValido(lote));
  TEST_ASSERT_EQUAL_UINT16(0, loteTamanho(lote));
  TEST_ASSERT_FALSE(loteCheio(lote));
  TEST_ASSERT_NULL(loteObter(lote, 0));
  TEST_ASSERT_EQUAL_UINT32(0, lote.descartadas);
}

static void test_memoria_zerada_do_cold_boot_e_invalida() {
  LoteRtc l;
  memset(&l, 0, sizeof(l));
  TEST_ASSERT_FALSE(loteValido(l));
  TEST_ASSERT_TRUE(loteGarantir(l));
  TEST_ASSERT_TRUE(loteValido(l));
  TEST_ASSERT_EQUAL_UINT32(1, l.proximaSeq);
}

static void test_memoria_lixo_e_reiniciada() {
  LoteRtc l;
  memset(&l, 0xA5, sizeof(l));
  TEST_ASSERT_TRUE(loteGarantir(l));
  TEST_ASSERT_EQUAL_UINT16(0, loteTamanho(l));
}

static void test_mesma_magica_com_indices_fora_do_limite_e_invalida() {
  lote.tamanho = LOTE_CAPACIDADE + 1;
  TEST_ASSERT_FALSE(loteValido(lote));
  loteIniciar(lote);
  lote.inicio = LOTE_CAPACIDADE;
  TEST_ASSERT_FALSE(loteValido(lote));
}

static void test_versao_diferente_reinicia() {
  loteAdicionar(lote, 10, 1, 2);
  lote.versao = LOTE_VERSAO + 1;
  TEST_ASSERT_TRUE(loteGarantir(lote));
  TEST_ASSERT_EQUAL_UINT16(0, loteTamanho(lote));
}

static void test_garantir_preserva_lote_valido() {
  loteAdicionar(lote, 10, 1, 2);
  TEST_ASSERT_FALSE(loteGarantir(lote));
  TEST_ASSERT_EQUAL_UINT16(1, loteTamanho(lote));
}

static void test_adiciona_em_ordem_com_seq_crescente() {
  uint32_t seq = 0;
  TEST_ASSERT_EQUAL(ResultadoAdd::Ok, loteAdicionar(lote, 0, 100, 200, &seq));
  TEST_ASSERT_EQUAL_UINT32(1, seq);
  loteAdicionar(lote, 300, 110, 210, &seq);
  TEST_ASSERT_EQUAL_UINT32(2, seq);
  TEST_ASSERT_EQUAL_UINT16(2, loteTamanho(lote));
  const Leitura* a = loteObter(lote, 0);
  const Leitura* b = loteObter(lote, 1);
  TEST_ASSERT_EQUAL_UINT32(1, a->seq);
  TEST_ASSERT_EQUAL_UINT32(0, a->t);
  TEST_ASSERT_EQUAL_UINT16(100, a->ldrMv);
  TEST_ASSERT_EQUAL_UINT16(200, a->potMv);
  TEST_ASSERT_EQUAL_UINT32(2, b->seq);
  TEST_ASSERT_EQUAL_UINT32(300, b->t);
}

static void test_enche_exatamente_na_capacidade() {
  for (uint16_t i = 0; i < LOTE_CAPACIDADE; i++)
    TEST_ASSERT_EQUAL(ResultadoAdd::Ok, loteAdicionar(lote, i, i, i));
  TEST_ASSERT_TRUE(loteCheio(lote));
  TEST_ASSERT_EQUAL_UINT16(LOTE_CAPACIDADE, loteTamanho(lote));
  TEST_ASSERT_EQUAL_UINT32(0, lote.descartadas);
}

static void test_overflow_descarta_a_mais_antiga() {
  for (uint16_t i = 0; i < LOTE_CAPACIDADE; i++) loteAdicionar(lote, i, i, i);
  TEST_ASSERT_EQUAL(ResultadoAdd::DescartouAntiga, loteAdicionar(lote, 999, 7, 8));
  TEST_ASSERT_EQUAL_UINT16(LOTE_CAPACIDADE, loteTamanho(lote));
  TEST_ASSERT_EQUAL_UINT32(1, lote.descartadas);
  TEST_ASSERT_EQUAL_UINT32(2, loteObter(lote, 0)->seq);  // seq 1 foi descartada
  const Leitura* ultima = loteObter(lote, LOTE_CAPACIDADE - 1);
  TEST_ASSERT_EQUAL_UINT32(LOTE_CAPACIDADE + 1, ultima->seq);
  TEST_ASSERT_EQUAL_UINT32(999, ultima->t);
}

static void test_overflow_varias_voltas_mantem_ordem() {
  const uint16_t total = LOTE_CAPACIDADE * 3 + 5;
  for (uint16_t i = 0; i < total; i++) loteAdicionar(lote, i, i, i);
  TEST_ASSERT_EQUAL_UINT32(total - LOTE_CAPACIDADE, lote.descartadas);
  for (uint16_t i = 0; i < LOTE_CAPACIDADE; i++) {
    const Leitura* it = loteObter(lote, i);
    TEST_ASSERT_EQUAL_UINT32(total - LOTE_CAPACIDADE + i + 1, it->seq);
  }
  TEST_ASSERT_TRUE(loteValido(lote));
}

static void test_confirmar_envio_remove_as_mais_antigas() {
  for (uint16_t i = 0; i < 10; i++) loteAdicionar(lote, i, i, i);
  TEST_ASSERT_EQUAL_UINT16(4, loteConfirmarEnvio(lote, 4));
  TEST_ASSERT_EQUAL_UINT16(6, loteTamanho(lote));
  TEST_ASSERT_EQUAL_UINT32(5, loteObter(lote, 0)->seq);
}

static void test_confirmar_mais_do_que_existe_esvazia() {
  for (uint16_t i = 0; i < 3; i++) loteAdicionar(lote, i, i, i);
  TEST_ASSERT_EQUAL_UINT16(3, loteConfirmarEnvio(lote, 50));
  TEST_ASSERT_EQUAL_UINT16(0, loteTamanho(lote));
  TEST_ASSERT_EQUAL_UINT16(0, lote.inicio);
}

static void test_seq_continua_apos_envio() {
  loteAdicionar(lote, 0, 0, 0);
  loteConfirmarEnvio(lote, 1);
  uint32_t seq = 0;
  loteAdicionar(lote, 5, 0, 0, &seq);
  TEST_ASSERT_EQUAL_UINT32(2, seq);  // não repete seq já enviado
}

static void test_confirmar_apos_dar_a_volta() {
  for (uint16_t i = 0; i < LOTE_CAPACIDADE + 10; i++) loteAdicionar(lote, i, i, i);
  loteConfirmarEnvio(lote, LOTE_CAPACIDADE - 2);
  TEST_ASSERT_EQUAL_UINT16(2, loteTamanho(lote));
  TEST_ASSERT_EQUAL_UINT32(LOTE_CAPACIDADE + 9, loteObter(lote, 0)->seq);
  TEST_ASSERT_EQUAL_UINT32(LOTE_CAPACIDADE + 10, loteObter(lote, 1)->seq);
}

static void test_resumo_vazio_zerado() {
  ResumoLote r = loteResumo(lote);
  TEST_ASSERT_EQUAL_UINT16(0, r.quantidade);
  TEST_ASSERT_EQUAL_UINT16(0, r.ldrMin);
  TEST_ASSERT_EQUAL_UINT16(0, r.ldrMax);
}

static void test_resumo_min_max_media() {
  loteAdicionar(lote, 0, 1000, 3000);
  loteAdicionar(lote, 1, 2000, 100);
  loteAdicionar(lote, 2, 1500, 200);
  ResumoLote r = loteResumo(lote);
  TEST_ASSERT_EQUAL_UINT16(3, r.quantidade);
  TEST_ASSERT_EQUAL_UINT16(1000, r.ldrMin);
  TEST_ASSERT_EQUAL_UINT16(2000, r.ldrMax);
  TEST_ASSERT_EQUAL_UINT16(1500, r.ldrMedia);
  TEST_ASSERT_EQUAL_UINT16(100, r.potMin);
  TEST_ASSERT_EQUAL_UINT16(3000, r.potMax);
  TEST_ASSERT_EQUAL_UINT16(1100, r.potMedia);
}

static void test_mv_para_percentual() {
  TEST_ASSERT_EQUAL_UINT8(0, mvParaPercentual(0, 3300));
  TEST_ASSERT_EQUAL_UINT8(50, mvParaPercentual(1650, 3300));
  TEST_ASSERT_EQUAL_UINT8(100, mvParaPercentual(3300, 3300));
  TEST_ASSERT_EQUAL_UINT8(100, mvParaPercentual(4000, 3300));  // satura
  TEST_ASSERT_EQUAL_UINT8(0, mvParaPercentual(100, 0));        // sem divisão por zero
}

static void test_cabe_na_memoria_rtc() {
  // RTC slow memory do ESP32 = 8 KB, dividida com o resto do estado.
  TEST_ASSERT_TRUE(sizeof(LoteRtc) <= 2048);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_iniciado_vazio_e_valido);
  RUN_TEST(test_memoria_zerada_do_cold_boot_e_invalida);
  RUN_TEST(test_memoria_lixo_e_reiniciada);
  RUN_TEST(test_mesma_magica_com_indices_fora_do_limite_e_invalida);
  RUN_TEST(test_versao_diferente_reinicia);
  RUN_TEST(test_garantir_preserva_lote_valido);
  RUN_TEST(test_adiciona_em_ordem_com_seq_crescente);
  RUN_TEST(test_enche_exatamente_na_capacidade);
  RUN_TEST(test_overflow_descarta_a_mais_antiga);
  RUN_TEST(test_overflow_varias_voltas_mantem_ordem);
  RUN_TEST(test_confirmar_envio_remove_as_mais_antigas);
  RUN_TEST(test_confirmar_mais_do_que_existe_esvazia);
  RUN_TEST(test_seq_continua_apos_envio);
  RUN_TEST(test_confirmar_apos_dar_a_volta);
  RUN_TEST(test_resumo_vazio_zerado);
  RUN_TEST(test_resumo_min_max_media);
  RUN_TEST(test_mv_para_percentual);
  RUN_TEST(test_cabe_na_memoria_rtc);
  return UNITY_END();
}

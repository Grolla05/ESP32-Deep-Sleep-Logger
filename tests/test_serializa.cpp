#include <string.h>

#include "serializa.h"
#include "unity.h"

static LoteRtc lote;
static char buf[4096];

static InfoEnvio info() {
  InfoEnvio i;
  i.dispositivo = "logger-01";
  i.token       = "abc";
  i.agoraS      = 3600;
  i.boots       = 13;
  i.descartadas = 0;
  i.intervaloS  = 300;
  i.rssi        = -61;
  return i;
}

void setUp() {
  loteIniciar(lote);
  memset(buf, 0, sizeof(buf));
}
void tearDown() {}

static void test_escapar_texto_simples() {
  char out[16];
  TEST_ASSERT_EQUAL_INT(5, jsonEscapar("abc12", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("abc12", out);
}

static void test_escapar_aspas_barra_e_controles() {
  char out[64];
  jsonEscapar("a\"b\\c\nd\te\x01", out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c\\nd\\te\\u0001", out);
}

static void test_escapar_nulo_vira_vazio() {
  char out[4];
  TEST_ASSERT_EQUAL_INT(0, jsonEscapar(nullptr, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("", out);
}

static void test_escapar_sem_espaco_falha() {
  char out[4];
  TEST_ASSERT_EQUAL_INT(-1, jsonEscapar("abcd", out, sizeof(out)));  // falta o '\0'
  TEST_ASSERT_EQUAL_INT(-1, jsonEscapar("a\"", out, 3));
}

static void test_lote_vazio_gera_lista_vazia() {
  uint16_t inc = 99;
  InfoEnvio i = info();
  size_t n = serializarLote(lote, 50, i, buf, sizeof(buf), &inc);
  TEST_ASSERT_EQUAL_STRING(
      "{\"dispositivo\":\"logger-01\",\"token\":\"abc\",\"agora_s\":3600,\"boots\":13,"
      "\"descartadas\":0,\"intervalo_s\":300,\"rssi\":-61,\"leituras\":[]}",
      buf);
  TEST_ASSERT_EQUAL(strlen(buf), n);
  TEST_ASSERT_EQUAL_UINT16(0, inc);
}

static void test_duas_leituras_formato_exato() {
  loteAdicionar(lote, 0, 1234, 2010);
  loteAdicionar(lote, 300, 1300, 2000);
  uint16_t inc = 0;
  InfoEnvio i = info();
  i.token = nullptr;  // sem token: campo omitido
  serializarLote(lote, 50, i, buf, sizeof(buf), &inc);
  TEST_ASSERT_EQUAL_STRING(
      "{\"dispositivo\":\"logger-01\",\"agora_s\":3600,\"boots\":13,"
      "\"descartadas\":0,\"intervalo_s\":300,\"rssi\":-61,\"leituras\":["
      "{\"seq\":1,\"t\":0,\"ldr_mv\":1234,\"pot_mv\":2010},"
      "{\"seq\":2,\"t\":300,\"ldr_mv\":1300,\"pot_mv\":2000}]}",
      buf);
  TEST_ASSERT_EQUAL_UINT16(2, inc);
}

static void test_token_vazio_e_omitido() {
  InfoEnvio i = info();
  i.token = "";
  serializarLote(lote, 50, i, buf, sizeof(buf), nullptr);
  TEST_ASSERT_NULL(strstr(buf, "token"));
}

static void test_dispositivo_com_aspas_e_escapado() {
  InfoEnvio i = info();
  i.dispositivo = "sala \"1\"";
  serializarLote(lote, 50, i, buf, sizeof(buf), nullptr);
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"dispositivo\":\"sala \\\"1\\\"\""));
}

static void test_respeita_max_itens() {
  for (int k = 0; k < 10; k++) loteAdicionar(lote, k, 1, 1);
  uint16_t inc = 0;
  serializarLote(lote, 3, info(), buf, sizeof(buf), &inc);
  TEST_ASSERT_EQUAL_UINT16(3, inc);
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"seq\":3,"));
  TEST_ASSERT_NULL(strstr(buf, "\"seq\":4,"));
}

static void test_buffer_pequeno_corta_itens_e_fecha_json() {
  for (int k = 0; k < 20; k++) loteAdicionar(lote, k * 300, 1000, 2000);
  uint16_t inc = 0;
  char pequeno[300];
  size_t n = serializarLote(lote, 50, info(), pequeno, sizeof(pequeno), &inc);
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_TRUE(n < sizeof(pequeno));
  TEST_ASSERT_TRUE(inc > 0 && inc < 20);
  TEST_ASSERT_EQUAL_STRING("]}", pequeno + n - 2);  // JSON sempre fechado
  TEST_ASSERT_EQUAL(strlen(pequeno), n);
}

static void test_buffer_sem_espaco_nem_para_cabecalho() {
  loteAdicionar(lote, 0, 1, 1);
  uint16_t inc = 7;
  char minusculo[20];
  TEST_ASSERT_EQUAL(0, serializarLote(lote, 50, info(), minusculo, sizeof(minusculo), &inc));
  TEST_ASSERT_EQUAL_UINT16(0, inc);
}

static void test_cabecalho_cabe_mas_nenhum_item() {
  loteAdicionar(lote, 0, 1, 1);
  InfoEnvio i = info();
  i.token = nullptr;
  // Tamanho exato do JSON com lista vazia + '\0'.
  char ref[256];
  LoteRtc vazio;
  loteIniciar(vazio);
  size_t nVazio = serializarLote(vazio, 50, i, ref, sizeof(ref), nullptr);
  char justo[256];
  uint16_t inc = 9;
  size_t n = serializarLote(lote, 50, i, justo, nVazio + 1, &inc);
  TEST_ASSERT_EQUAL(nVazio, n);
  TEST_ASSERT_EQUAL_UINT16(0, inc);
  TEST_ASSERT_EQUAL_STRING(ref, justo);
}

static void test_lote_cheio_cabe_no_buffer_do_firmware() {
  // O firmware usa um buffer de 6 KB para o JSON: o lote cheio precisa caber.
  for (uint32_t k = 0; k < LOTE_CAPACIDADE; k++)
    loteAdicionar(lote, 4000000000UL + k, 65535, 65535);
  static char grande[6144];
  uint16_t inc = 0;
  InfoEnvio i = info();
  i.agoraS = 4294967295UL;
  i.descartadas = 4294967295UL;
  size_t n = serializarLote(lote, LOTE_CAPACIDADE, i, grande, sizeof(grande), &inc);
  TEST_ASSERT_EQUAL_UINT16(LOTE_CAPACIDADE, inc);
  TEST_ASSERT_TRUE(n < sizeof(grande));
}

static void test_ordem_apos_overflow_comeca_pela_mais_antiga() {
  for (uint32_t k = 0; k < LOTE_CAPACIDADE + 2; k++) loteAdicionar(lote, k, 1, 1);
  serializarLote(lote, 1, info(), buf, sizeof(buf), nullptr);
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"leituras\":[{\"seq\":3,"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_escapar_texto_simples);
  RUN_TEST(test_escapar_aspas_barra_e_controles);
  RUN_TEST(test_escapar_nulo_vira_vazio);
  RUN_TEST(test_escapar_sem_espaco_falha);
  RUN_TEST(test_lote_vazio_gera_lista_vazia);
  RUN_TEST(test_duas_leituras_formato_exato);
  RUN_TEST(test_token_vazio_e_omitido);
  RUN_TEST(test_dispositivo_com_aspas_e_escapado);
  RUN_TEST(test_respeita_max_itens);
  RUN_TEST(test_buffer_pequeno_corta_itens_e_fecha_json);
  RUN_TEST(test_buffer_sem_espaco_nem_para_cabecalho);
  RUN_TEST(test_cabecalho_cabe_mas_nenhum_item);
  RUN_TEST(test_lote_cheio_cabe_no_buffer_do_firmware);
  RUN_TEST(test_ordem_apos_overflow_comeca_pela_mais_antiga);
  return UNITY_END();
}

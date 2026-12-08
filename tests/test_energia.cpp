#include "energia.h"
#include "unity.h"

void setUp() {}
void tearDown() {}

// Perfis usados na tabela do README (5 min por ciclo, envio a cada 6 ciclos).
static PerfilConsumo moduloNu() {  // ESP32 sem LED/regulador/USB-serial, LDO de baixo Iq
  return {15.0, 40.0, 0.15, 120.0, 2.0, 300, 6};
}
static PerfilConsumo devkit() {  // DevKit comum: AMS1117 + LED de power + conversor USB
  return {8000.0, 48.0, 0.15, 128.0, 2.0, 300, 6};
}

static void test_carga_janela_modulo_nu() {
  // 6 x 40 mA x 0,15 s = 36 | 120 mA x 2 s = 240 | (1800 - 2,9) s x 0,015 mA
  TEST_ASSERT_FLOAT_WITHIN(0.01, 36.0 + 240.0 + 1797.1 * 0.015, cargaJanelaMaS(moduloNu()));
}

static void test_corrente_media_modulo_nu_fica_abaixo_de_200ua() {
  double i = correnteMediaMa(moduloNu());
  TEST_ASSERT_FLOAT_WITHIN(0.001, 0.1683, i);
  TEST_ASSERT_TRUE(i < 0.2);
}

static void test_devkit_e_dominado_pelo_sono() {
  double i = correnteMediaMa(devkit());
  TEST_ASSERT_TRUE(i > 8.0 && i < 8.5);  // LED + regulador mandam no consumo
  TEST_ASSERT_TRUE(i / correnteMediaMa(moduloNu()) > 40.0);
}

static void test_lote_economiza_em_relacao_a_enviar_todo_ciclo() {
  PerfilConsumo semLote = moduloNu();
  semLote.loteN = 1;
  double razao = correnteMediaMa(semLote) / correnteMediaMa(moduloNu());
  TEST_ASSERT_TRUE(razao > 4.0);  // enviar todo ciclo gasta ~5x mais
}

static void test_conexao_rapida_dobra_autonomia() {
  PerfilConsumo lenta = moduloNu();
  lenta.envioS = 5.0;  // scan completo de canais
  double ganho = autonomiaHoras(2000, correnteMediaMa(moduloNu())) /
                 autonomiaHoras(2000, correnteMediaMa(lenta));
  TEST_ASSERT_TRUE(ganho > 2.0);
}

static void test_autonomia() {
  TEST_ASSERT_FLOAT_WITHIN(0.001, 200.0, autonomiaHoras(2000.0, 10.0));
  TEST_ASSERT_FLOAT_WITHIN(0.001, 0.0, autonomiaHoras(2000.0, 0.0));
}

static void test_lote_n_zero_tratado_como_um() {
  PerfilConsumo a = moduloNu();
  PerfilConsumo b = moduloNu();
  a.loteN = 0;
  b.loteN = 1;
  TEST_ASSERT_FLOAT_WITHIN(1e-9, correnteMediaMa(b), correnteMediaMa(a));
}

static void test_acordado_maior_que_janela_nao_gera_sono_negativo() {
  PerfilConsumo p = moduloNu();
  p.intervaloS = 1;
  p.loteN = 1;  // janela 1 s, acordado 2,15 s
  TEST_ASSERT_FLOAT_WITHIN(1e-9, 40.0 * 0.15 + 240.0, cargaJanelaMaS(p));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_carga_janela_modulo_nu);
  RUN_TEST(test_corrente_media_modulo_nu_fica_abaixo_de_200ua);
  RUN_TEST(test_devkit_e_dominado_pelo_sono);
  RUN_TEST(test_lote_economiza_em_relacao_a_enviar_todo_ciclo);
  RUN_TEST(test_conexao_rapida_dobra_autonomia);
  RUN_TEST(test_autonomia);
  RUN_TEST(test_lote_n_zero_tratado_como_um);
  RUN_TEST(test_acordado_maior_que_janela_nao_gera_sono_negativo);
  return UNITY_END();
}

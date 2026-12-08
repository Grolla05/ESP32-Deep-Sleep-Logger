#include <string.h>

#include "politica.h"
#include "unity.h"

static const ConfigEnvio CFG = {6, 4, 4};  // N=6, margem 4, backoff até 16 ciclos
static const uint16_t CAP = 96;
static EstadoEnvio env;

void setUp() { envioIniciar(env); }
void tearDown() {}

// ---------- Modo por causa do wake ----------

static void test_timer_sem_botao_e_ciclo() {
  TEST_ASSERT_EQUAL(ModoBoot::Ciclo, decidirModo(CausaWake::Timer, 0));
}

static void test_energizou_sem_botao_e_ciclo() {
  TEST_ASSERT_EQUAL(ModoBoot::Ciclo, decidirModo(CausaWake::Energizou, 0));
}

static void test_outra_causa_e_ciclo() {
  TEST_ASSERT_EQUAL(ModoBoot::Ciclo, decidirModo(CausaWake::Outra, 100));
}

static void test_wake_por_botao_toque_curto_e_resumo() {
  TEST_ASSERT_EQUAL(ModoBoot::Resumo, decidirModo(CausaWake::Botao, 200));
  TEST_ASSERT_EQUAL(ModoBoot::Resumo,
                    decidirModo(CausaWake::Botao, MANUTENCAO_SEGURAR_MS - 1));
}

static void test_botao_segurado_no_boot_e_manutencao() {
  TEST_ASSERT_EQUAL(ModoBoot::Manutencao,
                    decidirModo(CausaWake::Energizou, MANUTENCAO_SEGURAR_MS));
  TEST_ASSERT_EQUAL(ModoBoot::Manutencao,
                    decidirModo(CausaWake::Botao, MANUTENCAO_SEGURAR_MS + 500));
  TEST_ASSERT_EQUAL(ModoBoot::Manutencao,
                    decidirModo(CausaWake::Timer, MANUTENCAO_SEGURAR_MS));
}

static void test_toque_longo() {
  TEST_ASSERT_FALSE(toqueEhLongo(TOQUE_LONGO_MS - 1));
  TEST_ASSERT_TRUE(toqueEhLongo(TOQUE_LONGO_MS));
}

// ---------- Quando enviar ----------

static void test_lote_vazio_nunca_envia_nem_forcado() {
  envioNovoCiclo(env);
  TEST_ASSERT_FALSE(deveEnviar(env, 0, CAP, CFG, false));
  TEST_ASSERT_FALSE(deveEnviar(env, 0, CAP, CFG, true));
}

static void test_abaixo_de_n_nao_envia() {
  envioNovoCiclo(env);
  TEST_ASSERT_FALSE(deveEnviar(env, CFG.loteN - 1, CAP, CFG, false));
}

static void test_atinge_n_envia() {
  envioNovoCiclo(env);
  TEST_ASSERT_TRUE(deveEnviar(env, CFG.loteN, CAP, CFG, false));
}

static void test_forcado_envia_mesmo_abaixo_de_n() {
  TEST_ASSERT_TRUE(deveEnviar(env, 1, CAP, CFG, true));
}

static void test_perto_de_encher_envia_mesmo_com_n_grande() {
  ConfigEnvio c = {200, 4, 4};  // N maior que a capacidade (config errada)
  envioNovoCiclo(env);
  TEST_ASSERT_FALSE(deveEnviar(env, CAP - 5, CAP, c, false));
  TEST_ASSERT_TRUE(deveEnviar(env, CAP - 4, CAP, c, false));
}

static void test_backoff_cresce_apos_falhas() {
  envioRegistrar(env, false, -1, 0);
  TEST_ASSERT_EQUAL_UINT32(1, envioEsperaBackoff(env, CFG));
  envioRegistrar(env, false, -1, 0);
  TEST_ASSERT_EQUAL_UINT32(2, envioEsperaBackoff(env, CFG));
  envioRegistrar(env, false, 500, 0);
  TEST_ASSERT_EQUAL_UINT32(4, envioEsperaBackoff(env, CFG));
  TEST_ASSERT_EQUAL_UINT8(3, env.falhasSeguidas);
  TEST_ASSERT_EQUAL_UINT32(3, env.enviosFalha);
}

static void test_backoff_tem_teto() {
  for (int i = 0; i < 40; i++) envioRegistrar(env, false, -1, 0);
  TEST_ASSERT_EQUAL_UINT32(1UL << CFG.backoffMaxExp, envioEsperaBackoff(env, CFG));
}

static void test_falhas_seguidas_saturam_em_255() {
  for (int i = 0; i < 300; i++) envioRegistrar(env, false, -1, 0);
  TEST_ASSERT_EQUAL_UINT8(255, env.falhasSeguidas);
}

static void test_respeita_backoff_antes_de_tentar_de_novo() {
  envioRegistrar(env, false, -1, 0);
  envioRegistrar(env, false, -1, 0);  // espera 2 ciclos
  envioNovoCiclo(env);
  TEST_ASSERT_FALSE(deveEnviar(env, 10, CAP, CFG, false));
  envioNovoCiclo(env);
  TEST_ASSERT_TRUE(deveEnviar(env, 10, CAP, CFG, false));
}

static void test_forcado_ignora_backoff() {
  for (int i = 0; i < 5; i++) envioRegistrar(env, false, -1, 0);
  TEST_ASSERT_TRUE(deveEnviar(env, 1, CAP, CFG, true));
}

static void test_sucesso_zera_falhas_e_guarda_hora() {
  envioRegistrar(env, false, -1, 0);
  envioRegistrar(env, true, 302, 1800);
  TEST_ASSERT_EQUAL_UINT8(0, env.falhasSeguidas);
  TEST_ASSERT_EQUAL_UINT32(1, env.enviosOk);
  TEST_ASSERT_EQUAL_UINT32(1800, env.ultimoEnvioOkT);
  TEST_ASSERT_EQUAL_INT16(302, env.ultimoHttp);
  TEST_ASSERT_EQUAL_UINT32(0, envioEsperaBackoff(env, CFG));
}

static void test_registrar_zera_contador_de_ciclos() {
  envioNovoCiclo(env);
  envioNovoCiclo(env);
  TEST_ASSERT_EQUAL_UINT32(2, env.ciclosDesdeTentativa);
  envioRegistrar(env, true, 200, 0);
  TEST_ASSERT_EQUAL_UINT32(0, env.ciclosDesdeTentativa);
}

static void test_codigo_http_e_limitado_a_int16() {
  envioRegistrar(env, false, 100000, 0);
  TEST_ASSERT_EQUAL_INT16(32767, env.ultimoHttp);
}

static void test_http_sucesso() {
  TEST_ASSERT_TRUE(httpSucesso(200));
  TEST_ASSERT_TRUE(httpSucesso(204));
  TEST_ASSERT_TRUE(httpSucesso(302));  // Apps Script redireciona após o doPost
  TEST_ASSERT_FALSE(httpSucesso(400));
  TEST_ASSERT_FALSE(httpSucesso(500));
  TEST_ASSERT_FALSE(httpSucesso(-1));  // erro de conexão do HTTPClient
  TEST_ASSERT_FALSE(httpSucesso(0));
}

// ---------- Sono ----------

static void test_agenda_sem_anterior_comeca_de_agora() {
  TEST_ASSERT_EQUAL_UINT64(300000ULL, agendarProximoMs(0, 0, 300000));
  TEST_ASSERT_EQUAL_UINT64(305000ULL, agendarProximoMs(5000, 0, 300000));
}

static void test_agenda_soma_intervalo_sem_deriva() {
  // Acordou 120 ms depois do agendado: a próxima continua no múltiplo exato.
  TEST_ASSERT_EQUAL_UINT64(600000ULL, agendarProximoMs(300120, 300000, 300000));
}

static void test_agenda_atrasada_recomeca_de_agora() {
  // Ficou 20 min em manutenção: não tenta "recuperar" ciclos perdidos.
  TEST_ASSERT_EQUAL_UINT64(1500000ULL, agendarProximoMs(1200000, 300000, 300000));
}

static void test_sono_ate_proximo() {
  TEST_ASSERT_EQUAL_UINT64(298000000ULL, sonoAteProximoUs(2000, 300000, 1000));
}

static void test_wake_por_botao_dorme_so_o_que_falta() {
  // Botão às 100 s, resumo na tela até 110 s: dorme 190 s até o ciclo de 300 s.
  TEST_ASSERT_EQUAL_UINT64(190000000ULL, sonoAteProximoUs(110000, 300000, 1000));
}

static void test_sono_nunca_abaixo_do_minimo() {
  TEST_ASSERT_EQUAL_UINT64(1000000ULL, sonoAteProximoUs(299500, 300000, 1000));
  TEST_ASSERT_EQUAL_UINT64(1000000ULL, sonoAteProximoUs(400000, 300000, 1000));
}

// ---------- Wi-Fi rápido ----------

static const uint8_t BSSID[6] = {0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03};

static void test_cache_zerado_usa_modo_completo() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  TEST_ASSERT_FALSE(wifiCacheValido(c));
  TEST_ASSERT_EQUAL(ModoWifi::Completo, wifiPlanejar(c));
}

static void test_sucesso_salva_bssid_e_canal() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  TEST_ASSERT_FALSE(wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 6));
  TEST_ASSERT_TRUE(wifiCacheValido(c));
  TEST_ASSERT_EQUAL(ModoWifi::Rapido, wifiPlanejar(c));
  TEST_ASSERT_EQUAL_UINT8(6, c.canal);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(BSSID, c.bssid, 6);
}

static void test_falha_rapida_invalida_e_pede_completo() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 6);
  TEST_ASSERT_TRUE(wifiRegistrar(c, ModoWifi::Rapido, false, nullptr, 0));
  TEST_ASSERT_FALSE(wifiCacheValido(c));
  TEST_ASSERT_EQUAL(ModoWifi::Completo, wifiPlanejar(c));
}

static void test_falha_completa_nao_pede_nova_tentativa() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  TEST_ASSERT_FALSE(wifiRegistrar(c, ModoWifi::Completo, false, nullptr, 0));
}

static void test_canal_invalido_nao_e_salvo() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 0);
  TEST_ASSERT_FALSE(wifiCacheValido(c));
  wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 15);
  TEST_ASSERT_FALSE(wifiCacheValido(c));
}

static void test_cache_com_bssid_zerado_e_invalido() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  c.magica = WIFI_CACHE_MAGICA;
  c.canal = 1;
  TEST_ASSERT_FALSE(wifiCacheValido(c));
}

static void test_roteador_mudou_de_canal_atualiza_cache() {
  CacheWifi c;
  memset(&c, 0, sizeof(c));
  wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 6);
  wifiRegistrar(c, ModoWifi::Rapido, false, nullptr, 0);  // canal antigo falhou
  wifiRegistrar(c, ModoWifi::Completo, true, BSSID, 11);  // scan achou no 11
  TEST_ASSERT_EQUAL_UINT8(11, c.canal);
  TEST_ASSERT_EQUAL(ModoWifi::Rapido, wifiPlanejar(c));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_timer_sem_botao_e_ciclo);
  RUN_TEST(test_energizou_sem_botao_e_ciclo);
  RUN_TEST(test_outra_causa_e_ciclo);
  RUN_TEST(test_wake_por_botao_toque_curto_e_resumo);
  RUN_TEST(test_botao_segurado_no_boot_e_manutencao);
  RUN_TEST(test_toque_longo);
  RUN_TEST(test_lote_vazio_nunca_envia_nem_forcado);
  RUN_TEST(test_abaixo_de_n_nao_envia);
  RUN_TEST(test_atinge_n_envia);
  RUN_TEST(test_forcado_envia_mesmo_abaixo_de_n);
  RUN_TEST(test_perto_de_encher_envia_mesmo_com_n_grande);
  RUN_TEST(test_backoff_cresce_apos_falhas);
  RUN_TEST(test_backoff_tem_teto);
  RUN_TEST(test_falhas_seguidas_saturam_em_255);
  RUN_TEST(test_respeita_backoff_antes_de_tentar_de_novo);
  RUN_TEST(test_forcado_ignora_backoff);
  RUN_TEST(test_sucesso_zera_falhas_e_guarda_hora);
  RUN_TEST(test_registrar_zera_contador_de_ciclos);
  RUN_TEST(test_codigo_http_e_limitado_a_int16);
  RUN_TEST(test_http_sucesso);
  RUN_TEST(test_agenda_sem_anterior_comeca_de_agora);
  RUN_TEST(test_agenda_soma_intervalo_sem_deriva);
  RUN_TEST(test_agenda_atrasada_recomeca_de_agora);
  RUN_TEST(test_sono_ate_proximo);
  RUN_TEST(test_wake_por_botao_dorme_so_o_que_falta);
  RUN_TEST(test_sono_nunca_abaixo_do_minimo);
  RUN_TEST(test_cache_zerado_usa_modo_completo);
  RUN_TEST(test_sucesso_salva_bssid_e_canal);
  RUN_TEST(test_falha_rapida_invalida_e_pede_completo);
  RUN_TEST(test_falha_completa_nao_pede_nova_tentativa);
  RUN_TEST(test_canal_invalido_nao_e_salvo);
  RUN_TEST(test_cache_com_bssid_zerado_e_invalido);
  RUN_TEST(test_roteador_mudou_de_canal_atualiza_cache);
  return UNITY_END();
}

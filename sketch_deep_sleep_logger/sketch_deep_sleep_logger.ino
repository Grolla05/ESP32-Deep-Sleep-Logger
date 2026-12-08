/*
 * Data Logger com Deep Sleep — ESP32 + LDR + potenciômetro + OLED SSD1306
 * Autor: Felipe Grolla
 *
 * Ciclo: acorda pelo timer (5 min) -> lê LDR e potenciômetro -> guarda no lote
 * em RTC memory -> a cada N ciclos conecta no Wi-Fi (BSSID/canal salvos em RTC
 * e IP fixo opcional) e envia o lote por HTTP POST (JSON) -> dorme.
 *
 *   GPIO34 <- divisor LDR (LDR no SENS_VCC, 10k para GND)       [ADC1_CH6]
 *   GPIO35 <- cursor do potenciômetro 10k (pontas em SENS_VCC/GND) [ADC1_CH7]
 *   GPIO26 -> SENS_VCC: alimenta LDR e pot só durante a leitura
 *   GPIO4  <- botão para GND + pull-up 10k externo (RTC GPIO, wake ext0)
 *   GPIO21 -> SDA da OLED         GPIO22 -> SCL da OLED
 *
 * Deep sleep: setup() roda a cada wake e loop() só é usado no modo manutenção.
 *   - wake por timer   -> ciclo de leitura (OLED continua desligada)
 *   - wake por botão   -> OLED mostra o resumo por alguns segundos e volta a dormir
 *   - botão segurado no boot (>= 3 s) -> modo manutenção: fica acordado,
 *     Wi-Fi + OTA + leituras ao vivo; toque curto envia agora, toque longo dorme.
 *
 * Toda a lógica (lote, decisões, agenda, JSON) está em .h/.cpp sem Arduino.h e
 * é testada no PC (tests/). Credenciais: copie secrets_example.h para secrets.h.
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoOTA.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <sys/time.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"

#include "secrets.h"
#include "debounce.h"
#include "lote.h"
#include "politica.h"
#include "serializa.h"

// ---------- Pinos ----------
const uint8_t    PIN_SDA      = 21;
const uint8_t    PIN_SCL      = 22;
const uint8_t    PIN_BOTAO    = 4;      // RTC_GPIO10: pode acordar o chip (ext0)
const gpio_num_t GPIO_BOTAO   = GPIO_NUM_4;
const uint8_t    PIN_LDR      = 34;     // ADC1 (ADC2 não funciona com Wi-Fi)
const uint8_t    PIN_POT      = 35;     // ADC1
const uint8_t    PIN_SENS_VCC = 26;

// ---------- Configuração ----------
#define INTERVALO_MS        (5UL * 60UL * 1000UL)  // período das leituras
#define SONO_MINIMO_MS      1000UL
#define RESUMO_TELA_MS      8000UL                 // tempo da OLED no wake por botão
#define WIFI_RAPIDO_MS      3000UL                 // timeout com BSSID/canal salvos
#define WIFI_COMPLETO_MS    10000UL                // timeout com scan completo
#define HTTP_TIMEOUT_MS     8000UL
#define FUNDO_ESCALA_MV     3300
#define AMOSTRAS_ADC        8
#define WIFI_RETRY_MS       10000UL                // só no modo manutenção
#define TELA_MANUT_MS       500UL

static const ConfigEnvio CFG_ENVIO = {
  6,   // envia a cada 6 leituras (30 min)
  8,   // ...ou quando faltarem 8 vagas no lote
  4,   // backoff: no máximo 16 ciclos entre tentativas com o servidor fora
};

#define OLED_LARGURA   128
#define OLED_ALTURA     64
#define OLED_ENDERECO 0x3C

// ---------- Estado que sobrevive ao deep sleep (RTC slow memory) ----------
// Todos são POD sem construtor: só são zerados no cold boot.
RTC_DATA_ATTR LoteRtc     lote;
RTC_DATA_ATTR EstadoEnvio envio;
RTC_DATA_ATTR CacheWifi   cacheWifi;
RTC_DATA_ATTR uint32_t    boots;
RTC_DATA_ATTR uint64_t    proximoCicloMs;

// ---------- RAM comum (perdida a cada sono) ----------
Adafruit_SSD1306 display(OLED_LARGURA, OLED_ALTURA, &Wire, -1);
bool     oledLigada = false;
ModoBoot modo       = ModoBoot::Ciclo;
CausaWake causa     = CausaWake::Energizou;
static char jsonBuf[6144];  // lote cheio (96 leituras) cabe com folga (testado)

// Manutenção
Debounce botao(40, true);
uint32_t inicioToque         = 0;
uint32_t ultimaTentativaWiFi = 0;
uint32_t ultimaTela          = 0;
uint32_t ultimaLeituraManut  = 0;
uint16_t ldrAoVivo = 0, potAoVivo = 0;

// ---------- Utilidades de hardware ----------

// Relógio do dispositivo: o RTC continua contando durante o deep sleep.
// Sem NTP (economia de energia), começa em 0 no cold boot.
uint64_t relogioMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (uint64_t)tv.tv_sec * 1000ULL + (uint64_t)(tv.tv_usec / 1000);
}
uint32_t relogioS() { return (uint32_t)(relogioMs() / 1000ULL); }

CausaWake lerCausaWake() {
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_UNDEFINED: return CausaWake::Energizou;
    case ESP_SLEEP_WAKEUP_TIMER:     return CausaWake::Timer;
    case ESP_SLEEP_WAKEUP_EXT0:      return CausaWake::Botao;
    default:                         return CausaWake::Outra;
  }
}

const char* nomeCausa(CausaWake c) {
  switch (c) {
    case CausaWake::Energizou: return "energizou";
    case CausaWake::Timer:     return "timer";
    case CausaWake::Botao:     return "botao";
    default:                   return "outra";
  }
}

// Mede por quanto tempo o botão fica apertado logo após o boot (até 3 s).
// Sem rede ativa aqui, então o delay curto não atrapalha nada.
uint32_t medirBotaoSegurado() {
  if (digitalRead(PIN_BOTAO) != LOW) return 0;
  uint32_t t0 = millis();
  while (digitalRead(PIN_BOTAO) == LOW && millis() - t0 < MANUTENCAO_SEGURAR_MS) delay(10);
  return millis() - t0;
}

uint16_t mediaMilliVolts(uint8_t pino) {
  uint32_t soma = 0;
  for (int i = 0; i < AMOSTRAS_ADC; i++) soma += analogReadMilliVolts(pino);
  return (uint16_t)(soma / AMOSTRAS_ADC);
}

// Liga o divisor só durante a leitura: LDR+10k e o pot ligados direto no 3V3
// gastariam ~0,5 mA o tempo todo (50x o consumo do chip dormindo).
void lerSensores(uint16_t& ldrMv, uint16_t& potMv) {
  digitalWrite(PIN_SENS_VCC, HIGH);
  delay(5);  // acomoda a tensão no divisor
  ldrMv = mediaMilliVolts(PIN_LDR);
  potMv = mediaMilliVolts(PIN_POT);
  digitalWrite(PIN_SENS_VCC, LOW);
}

bool ligarOled() {
  if (oledLigada) return true;
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ENDERECO)) {
    Serial.println(F("OLED nao encontrada (confira fios e endereco)."));
    return false;
  }
  display.ssd1306_command(SSD1306_DISPLAYON);
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  oledLigada = true;
  return true;
}

// Painel em modo sleep (~10 µA no SSD1306). Sem isto, a OLED ficaria acesa
// (e gastando ~10-20 mA) durante todo o deep sleep do ESP32.
void desligarOled() {
  if (!oledLigada) return;
  display.clearDisplay();
  display.display();
  display.ssd1306_command(SSD1306_DISPLAYOFF);
  oledLigada = false;
}

// ---------- Wi-Fi ----------

bool tentarConectar(ModoWifi m, uint32_t timeoutMs) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
#if USAR_IP_FIXO
  WiFi.config(IPAddress(IP_FIXO), IPAddress(IP_GATEWAY), IPAddress(IP_MASCARA), IPAddress(IP_DNS));
#endif
  if (m == ModoWifi::Rapido)
    WiFi.begin(WIFI_SSID, WIFI_SENHA, cacheWifi.canal, cacheWifi.bssid, true);
  else
    WiFi.begin(WIFI_SSID, WIFI_SENHA);

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(10);
  bool ok = WiFi.status() == WL_CONNECTED;
  Serial.printf("Wi-Fi %s: %s em %lu ms\n", m == ModoWifi::Rapido ? "rapido" : "completo",
                ok ? "ok" : "falhou", (unsigned long)(millis() - t0));
  return ok;
}

// Conexão do ciclo: rápida com BSSID/canal em RTC; se falhar, scan completo.
bool conectarWiFiCiclo() {
  ModoWifi m = wifiPlanejar(cacheWifi);
  bool ok = tentarConectar(m, m == ModoWifi::Rapido ? WIFI_RAPIDO_MS : WIFI_COMPLETO_MS);
  bool repetir = wifiRegistrar(cacheWifi, m, ok, ok ? WiFi.BSSID() : nullptr,
                               ok ? (uint8_t)WiFi.channel() : 0);
  if (repetir) {
    ok = tentarConectar(ModoWifi::Completo, WIFI_COMPLETO_MS);
    wifiRegistrar(cacheWifi, ModoWifi::Completo, ok, ok ? WiFi.BSSID() : nullptr,
                  ok ? (uint8_t)WiFi.channel() : 0);
  }
  return ok;
}

void desligarWiFi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

// ---------- Envio do lote ----------

int postarJson(const char* corpo, size_t tamanho) {
  WiFiClientSecure clienteTls;  // clientes antes do HTTPClient: destruídos depois dele
  WiFiClient clienteTcp;
  HTTPClient http;
  bool https = strncmp(URL_ENVIO, "https://", 8) == 0;
  bool iniciou;
  if (https) {
    // Sem validar o certificado: simplifica (Apps Script troca de certificado),
    // mas não protege contra interceptação. Ver README > Segurança.
    clienteTls.setInsecure();
    iniciou = http.begin(clienteTls, URL_ENVIO);
  } else {
    iniciou = http.begin(clienteTcp, URL_ENVIO);
  }
  if (!iniciou) return -1;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  // O Apps Script responde 302 depois de rodar o doPost: não seguir economiza
  // uma segunda requisição TLS (o dado já foi gravado).
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.addHeader("Content-Type", "application/json");
  int codigo = http.POST((uint8_t*)corpo, tamanho);
  http.end();
  return codigo;
}

// Envia o que couber no buffer (normalmente o lote todo) e só remove do lote
// as leituras confirmadas pelo servidor.
bool enviarLote() {
  InfoEnvio info;
  info.dispositivo = DISPOSITIVO_ID;
  info.token       = TOKEN_ENVIO;
  info.agoraS      = relogioS();
  info.boots       = boots;
  info.descartadas = lote.descartadas;
  info.intervaloS  = INTERVALO_MS / 1000UL;
  info.rssi        = (int16_t)WiFi.RSSI();

  uint16_t incluidas = 0;
  size_t tamanho = serializarLote(lote, loteTamanho(lote), info, jsonBuf, sizeof(jsonBuf), &incluidas);
  if (tamanho == 0 || incluidas == 0) return false;

  int codigo = postarJson(jsonBuf, tamanho);
  bool ok = httpSucesso(codigo);
  if (ok) loteConfirmarEnvio(lote, incluidas);
  envioRegistrar(envio, ok, codigo, info.agoraS);
  Serial.printf("POST %u leituras (%u bytes): HTTP %d %s\n", incluidas, (unsigned)tamanho,
                codigo, ok ? "ok" : "falhou");
  return ok;
}

// ---------- Telas ----------

void telaResumo() {
  ResumoLote r = loteResumo(lote);
  display.clearDisplay();
  display.setCursor(0, 0);
  display.printf("LOGGER  boot #%lu\n", (unsigned long)boots);
  display.printf("Lote: %u/%u  perd: %lu\n", r.quantidade, loteCapacidade(),
                 (unsigned long)lote.descartadas);
  if (r.quantidade) {
    display.printf("LDR %u%% (%u-%u)\n", mvParaPercentual(r.ldrMedia, FUNDO_ESCALA_MV),
                   mvParaPercentual(r.ldrMin, FUNDO_ESCALA_MV),
                   mvParaPercentual(r.ldrMax, FUNDO_ESCALA_MV));
    display.printf("POT %u%% (%u-%u)\n", mvParaPercentual(r.potMedia, FUNDO_ESCALA_MV),
                   mvParaPercentual(r.potMin, FUNDO_ESCALA_MV),
                   mvParaPercentual(r.potMax, FUNDO_ESCALA_MV));
  } else {
    display.println("Lote vazio");
    display.println();
  }
  display.printf("Envios ok:%lu f:%lu\n", (unsigned long)envio.enviosOk,
                 (unsigned long)envio.enviosFalha);
  display.printf("Ult. HTTP: %d\n", envio.ultimoHttp);
  uint64_t agora = relogioMs();
  uint32_t faltaS = proximoCicloMs > agora ? (uint32_t)((proximoCicloMs - agora) / 1000ULL) : 0;
  display.printf("Prox. leitura: %lus", (unsigned long)faltaS);
  display.display();
}

void telaManutencao() {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("** MANUTENCAO **");
  if (WiFi.status() == WL_CONNECTED) {
    display.printf("%s\n", WiFi.localIP().toString().c_str());
    display.printf("RSSI %d dBm  OTA on\n", WiFi.RSSI());
  } else {
    display.println("conectando Wi-Fi...");
    display.println();
  }
  display.printf("LDR %4umV %3u%%\n", ldrAoVivo, mvParaPercentual(ldrAoVivo, FUNDO_ESCALA_MV));
  display.printf("POT %4umV %3u%%\n", potAoVivo, mvParaPercentual(potAoVivo, FUNDO_ESCALA_MV));
  display.printf("Lote %u  HTTP %d\n", loteTamanho(lote), envio.ultimoHttp);
  display.println("toque:envia 2s:dorme");  // <= 21 colunas
  display.display();
}

// ---------- Dormir ----------

// Não retorna: esp_deep_sleep_start() desliga o chip. (Sem [[noreturn]]: o
// gerador de protótipos do Arduino declararia a função sem o atributo.)
void dormir() {
  // Com o botão ainda apertado, o ext0 (nível baixo) acordaria na hora.
  uint32_t t0 = millis();
  while (digitalRead(PIN_BOTAO) == LOW && millis() - t0 < 5000) delay(10);

  desligarOled();
  desligarWiFi();
  digitalWrite(PIN_SENS_VCC, LOW);

  proximoCicloMs = proximoCicloMs ? proximoCicloMs : relogioMs() + INTERVALO_MS;
  uint64_t sonoUs = sonoAteProximoUs(relogioMs(), proximoCicloMs, SONO_MINIMO_MS);
  esp_sleep_enable_timer_wakeup(sonoUs);
  esp_sleep_enable_ext0_wakeup(GPIO_BOTAO, 0);  // acorda com o botão em LOW
  rtc_gpio_pullup_en(GPIO_BOTAO);               // reforço; o pull-up externo de 10k é o principal
  rtc_gpio_pulldown_dis(GPIO_BOTAO);

  Serial.printf("Dormindo %lu s (acordado %lu ms)\n", (unsigned long)(sonoUs / 1000000ULL),
                (unsigned long)millis());
  Serial.flush();
  esp_deep_sleep_start();
}

// ---------- Modos ----------

void cicloDeLeitura() {
  uint64_t agora = relogioMs();
  proximoCicloMs = agendarProximoMs(agora, proximoCicloMs, INTERVALO_MS);

  uint16_t ldr, pot;
  lerSensores(ldr, pot);
  ResultadoAdd r = loteAdicionar(lote, (uint32_t)(agora / 1000ULL), ldr, pot);
  Serial.printf("Leitura LDR=%umV POT=%umV lote=%u%s\n", ldr, pot, loteTamanho(lote),
                r == ResultadoAdd::DescartouAntiga ? " (descartou a mais antiga)" : "");

  envioNovoCiclo(envio);
  // No cold boot envia já a primeira leitura: confirma a configuração e
  // preenche o cache de BSSID/canal para os próximos envios.
  bool forcar = causa == CausaWake::Energizou;
  if (deveEnviar(envio, loteTamanho(lote), loteCapacidade(), CFG_ENVIO, forcar)) {
    setCpuFrequencyMhz(240);  // handshake TLS mais curto = rádio menos tempo ligado
    if (conectarWiFiCiclo()) {
      enviarLote();
    } else {
      envioRegistrar(envio, false, 0, relogioS());
    }
  }
}

void mostrarResumo() {
  if (!ligarOled()) return;
  uint32_t t0 = millis();
  telaResumo();
  while (millis() - t0 < RESUMO_TELA_MS) {
    // Novo toque estende a exibição.
    if (digitalRead(PIN_BOTAO) == LOW) t0 = millis();
    delay(20);
  }
}

void iniciarManutencao() {
  Serial.println(F("Modo manutencao: Wi-Fi + OTA, sem deep sleep."));
  setCpuFrequencyMhz(240);
  ligarOled();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  ultimaTentativaWiFi = millis();
  ArduinoOTA.setHostname(DISPOSITIVO_ID);
  ArduinoOTA.setPassword(OTA_SENHA);
  ArduinoOTA.onStart([]() {
    if (!oledLigada) return;
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("OTA: gravando...");
    display.display();
  });
  ArduinoOTA.begin();
  // Espera soltar o botão do "segurar no boot" para não contar como toque.
  while (digitalRead(PIN_BOTAO) == LOW) delay(10);
  botao = Debounce(40, true);
  lerSensores(ldrAoVivo, potAoVivo);
  ultimaLeituraManut = millis();
  // Continua registrando no lote no ritmo normal enquanto estiver acordado.
  proximoCicloMs = agendarProximoMs(relogioMs(), 0, INTERVALO_MS);
}

// Wi-Fi não bloqueante: tenta de novo a cada WIFI_RETRY_MS (só na manutenção).
void garantirWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - ultimaTentativaWiFi < WIFI_RETRY_MS) return;
  ultimaTentativaWiFi = millis();
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
}

// ---------- Arduino ----------

void setup() {
  Serial.begin(115200);
  boots++;
  causa = lerCausaWake();

  if (loteGarantir(lote)) {
    // Cold boot (ou RTC inválida): zera todo o estado persistente.
    envioIniciar(envio);
    memset(&cacheWifi, 0, sizeof(cacheWifi));
    proximoCicloMs = 0;
    boots = 1;
  }

  // O ext0 deixa o pino sob controle do RTC IO: devolve para o GPIO comum.
  rtc_gpio_deinit(GPIO_BOTAO);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  pinMode(PIN_SENS_VCC, OUTPUT);
  digitalWrite(PIN_SENS_VCC, LOW);

  uint32_t segurado = medirBotaoSegurado();
  modo = decidirModo(causa, segurado);
  Serial.printf("Boot #%lu causa=%s segurado=%lums\n", (unsigned long)boots, nomeCausa(causa),
                (unsigned long)segurado);

  switch (modo) {
    case ModoBoot::Manutencao:
      iniciarManutencao();
      return;  // segue para loop()
    case ModoBoot::Resumo:
      mostrarResumo();
      dormir();
      break;
    case ModoBoot::Ciclo:
    default:
      setCpuFrequencyMhz(80);  // leitura não precisa de 240 MHz
      cicloDeLeitura();
      dormir();
      break;
  }
}

// Só roda no modo manutenção (nos outros modos o setup() termina dormindo).
void loop() {
  garantirWiFi();
  ArduinoOTA.handle();

  if (botao.atualiza(digitalRead(PIN_BOTAO) == HIGH, millis())) {
    if (botao.pressionou()) {
      inicioToque = millis();
    } else if (botao.estado()) {  // soltou
      if (toqueEhLongo(millis() - inicioToque)) {
        Serial.println(F("Saindo da manutencao."));
        dormir();
      } else if (WiFi.status() == WL_CONNECTED) {
        enviarLote();
      }
    }
  }

  if (millis() - ultimaLeituraManut >= TELA_MANUT_MS) {
    ultimaLeituraManut = millis();
    lerSensores(ldrAoVivo, potAoVivo);
  }

  // Registro periódico também acordado, para não abrir buraco nos dados.
  if (relogioMs() >= proximoCicloMs) {
    uint64_t agora = relogioMs();
    proximoCicloMs = agendarProximoMs(agora, proximoCicloMs, INTERVALO_MS);
    loteAdicionar(lote, (uint32_t)(agora / 1000ULL), ldrAoVivo, potAoVivo);
  }

  if (oledLigada && millis() - ultimaTela >= TELA_MANUT_MS) {
    ultimaTela = millis();
    telaManutencao();
  }
}

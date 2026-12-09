# 04 — Arquitetura do firmware

## Separação: lógica pura × hardware

Toda decisão fica em arquivos `.h/.cpp` em C++ puro, **sem `Arduino.h`**, com o tempo entrando como parâmetro. Assim ela roda no PC e é testada (ver [06](06-testes.md)). O `.ino` só lê pinos, fala com a rede, dorme e desenha.

| Arquivo | Papel |
|---|---|
| `lote.h/.cpp` | Lote circular de 96 leituras em RTC: validade, overflow, confirmação após envio, resumo para a OLED |
| `politica.h/.cpp` | Modo por causa do wake, quando enviar e backoff, código HTTP, agenda do próximo wake, cache do Wi-Fi rápido |
| `serializa.h/.cpp` | JSON do lote num buffer fixo, sem alocação dinâmica |
| `energia.h/.cpp` | Estimativa de corrente média e autonomia |
| `debounce.h/.cpp` | Debounce do botão (modo manutenção) |
| `sketch_deep_sleep_logger.ino` | Pinos, ADC, Wi-Fi, HTTP, OTA, OLED, deep sleep |

## Estado que sobrevive ao sono

```cpp
RTC_DATA_ATTR LoteRtc     lote;            // leituras ainda não enviadas
RTC_DATA_ATTR EstadoEnvio envio;           // falhas seguidas, contadores, último HTTP
RTC_DATA_ATTR CacheWifi   cacheWifi;       // BSSID + canal da última conexão
RTC_DATA_ATTR uint32_t    boots;
RTC_DATA_ATTR uint64_t    proximoCicloMs;  // agenda absoluta
```

Todos são **POD sem construtor** de propósito: variáveis `RTC_DATA_ATTR` com construtor seriam reinicializadas pelos construtores globais a cada wake, apagando o lote. A validade é conferida por um número mágico + versão: cold boot, RTC corrompida ou firmware novo zeram tudo.

## Modos de wake

`decidirModo(causa, msSegurado)`:

* botão segurado ≥ 3 s no boot → **Manutenção** (vale para qualquer causa);
* wake pelo `ext0` (botão) → **Resumo**;
* timer, cold boot ou outra → **Ciclo**.

## Lote em RTC

* 96 leituras de 12 bytes (`seq`, `t`, `ldr_mv`, `pot_mv`): 1,2 KB dos 8 KB da RTC, ou 8 h sem Wi-Fi.
* **Overflow:** com o lote cheio, a leitura mais antiga é descartada e `descartadas` sobe (vai junto no JSON).
* **Confirmação:** as leituras só saem do lote depois de um HTTP 2xx/3xx; se o POST falhar, ficam para a próxima tentativa.

## Quando enviar

`deveEnviar()` envia quando há **N = 6** leituras ou quando faltam 8 vagas no lote. Depois de uma falha entra um **backoff exponencial** (1, 2, 4, 8 até 16 ciclos entre tentativas), para a bateria não se esgotar tentando conectar a cada 5 minutos com o roteador fora do ar. No cold boot o envio é forçado.

## Wi-Fi rápido

1. `wifiPlanejar()` escolhe **rápido** (`WiFi.begin(ssid, senha, canal, bssid)`, sem scan) se houver cache válido, ou **completo**.
2. Se a tentativa rápida falhar (o roteador pode ter mudado de canal), `wifiRegistrar()` invalida o cache e o firmware tenta o modo completo no mesmo ciclo.
3. IP fixo opcional (`USAR_IP_FIXO`) pula o DHCP.
4. A CPU fica a 80 MHz nos ciclos só de leitura e sobe para 240 MHz para transmitir (handshake TLS mais curto).

## Envio HTTP

`POST` com `Content-Type: application/json` para `URL_ENVIO` (`http://` ou `https://`). O redirect **não é seguido**: o Apps Script responde `302` depois de gravar, e seguir custaria um segundo handshake TLS. `httpSucesso()` aceita 200–399.

```json
{"dispositivo":"logger-01","token":"...","agora_s":3600,"boots":13,"descartadas":0,
 "intervalo_s":300,"rssi":-61,
 "leituras":[{"seq":1,"t":0,"ldr_mv":1234,"pot_mv":2010}, ...]}
```

`serializarLote()` escreve num buffer de 6 KB; se não couber tudo, envia o que couber (o JSON sempre sai fechado) e só essas leituras são confirmadas.

## Agenda sem deriva

`agendarProximoMs()` mantém o período de início a início no relógio RTC (que conta durante o sono), sem acumular atraso. `sonoAteProximoUs()` calcula quanto dormir: um wake por botão dorme só o que falta até a próxima leitura.

## Antes de dormir

1. Espera soltar o botão (senão o `ext0`, que acorda em nível baixo, dispararia na hora).
2. `SSD1306_DISPLAYOFF`, Wi-Fi desligado, GPIO26 em nível baixo.
3. `esp_sleep_enable_timer_wakeup()`, `esp_sleep_enable_ext0_wakeup(GPIO4, 0)` e `esp_deep_sleep_start()`.

## Segurança e limitações

* **Credenciais** ficam só em `secrets.h` (no `.gitignore`); o repositório é público.
* **TLS sem validar certificado:** `setInsecure()` no HTTPS é simples e econômico, mas não protege contra interceptação. Para dados sensíveis, fixe o certificado raiz com `setCACert()`.
* **Token errado no Apps Script:** como o redirect não é seguido, o firmware vê o `302` e conta como sucesso mesmo se o script recusar o token. Confira a planilha no primeiro teste.
* **Duplicatas:** se o servidor gravar mas a resposta se perder, o lote é reenviado; use `dispositivo` + `seq` para remover duplicadas.
* **Hora relativa:** religar a placa zera o relógio (`t`), o `seq` e o lote não enviado (até 96 leituras).
* **ADC:** não é linear perto de 0 V e de 3,3 V; o LDR serve como indicador relativo de luz, não como luxímetro.
* **Wi-Fi:** só 2,4 GHz.

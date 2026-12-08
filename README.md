<div align="center">

# 🔋 Data Logger com Deep Sleep

**Um ESP32 que passa quase o tempo todo dormindo: acorda a cada 5 minutos, lê luz e potenciômetro, guarda tudo na memória RTC e só liga o Wi-Fi para mandar o lote de uma vez**

[![Arduino](https://img.shields.io/badge/Arduino-ESP32-00979D?style=for-the-badge&logo=Arduino&logoColor=white)](https://www.arduino.cc/)
[![C++](https://img.shields.io/badge/C%2B%2B-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)](https://isocpp.org/)
[![CI](https://github.com/Grolla05/ESP32-Deep-Sleep-Logger/actions/workflows/ci.yml/badge.svg)](https://github.com/Grolla05/ESP32-Deep-Sleep-Logger/actions/workflows/ci.yml)
[![MIT License](https://img.shields.io/badge/License-MIT-green.svg?style=for-the-badge)](https://choosealicense.com/licenses/mit/)

</div>

---

> **Status:** 🟡 software pronto. Firmware, esquemático, receptor em Apps Script e **78 testes automatizados** da lógica estão prontos, e o CI compila o firmware para ESP32 a cada push. **Falta só** montar o circuito com base no esquemático LTspice e testar na placa (incluindo medir o consumo real com o multímetro). Os pontos a conferir estão em [Limitações](#️-segurança-e-limitações).

## 📋 Descrição

O **Data Logger com Deep Sleep** é um registrador de luminosidade (LDR) e de uma grandeza ajustável (potenciômetro) feito para rodar **em bateria**. Em vez de ficar ligado com o Wi-Fi conectado, o ESP32 entra em **deep sleep** entre as leituras: o processador, a RAM e o rádio desligam e só o relógio RTC e 8 KB de memória RTC continuam acordados.

A cada 5 minutos o timer do RTC acorda a placa, ela lê os sensores, guarda a leitura num **lote em `RTC_DATA_ATTR`** (que sobrevive ao sono) e volta a dormir em poucas dezenas de milissegundos. Só a cada **6 leituras** (30 min) ela liga o Wi-Fi, conecta em menos de 1 s usando o **BSSID e o canal salvos na RTC** (e IP fixo opcional) e manda o lote inteiro num único **HTTP POST com JSON** para uma planilha do Google (Apps Script) ou qualquer webhook.

Um **botão** acorda a placa a qualquer momento (wake `ext0`) e liga a OLED com um resumo do que está guardado; **segurado por 3 s no boot**, ele coloca a placa em **modo manutenção**, que fica acordado com Wi-Fi e OTA, já que OTA não funciona com a placa dormindo.

---

## ⚙️ Componentes Utilizados

| Quantidade | Componente | Especificação |
|:---:|---|---|
| 1x | ESP32 DevKit | ESP32-WROOM-32 (para bateria, ver [Consumo](#-consumo-de-energia)) |
| 1x | LDR | GL5528 (~1 kΩ no claro, ~1 MΩ no escuro) |
| 1x | Resistor 10 kΩ | Divisor do LDR (R4) |
| 1x | Potenciômetro 10 kΩ | Linear (RV1) |
| 1x | Push button | Wake por botão / modo manutenção (GPIO4) |
| 1x | Resistor 10 kΩ | Pull-up do botão (R3), funciona também no deep sleep |
| 1x | Display OLED SSD1306 | 128×64, I2C, endereço `0x3C` |
| — | Jumpers, protoboard, cabo USB | — |
| *opc.* | Bateria 18650 + LDO de baixo Iq (HT7333/MCP1700) | Para rodar fora da tomada |
| *opc.* | Multímetro | Medir o consumo real (escala de mA e µA) |

---

## 🔌 Pinagem

```
ESP32 DevKit
├── GPIO34 ← divisor do LDR        [ADC1_CH6; LDR no GPIO26, 10k para GND]
├── GPIO35 ← cursor do potenciômetro [ADC1_CH7; pontas no GPIO26 e GND]
├── GPIO26 → SVCC: alimenta LDR e pot só durante a leitura
├── GPIO4  ← botão para GND + pull-up 10k ao 3V3  [RTC GPIO: wake ext0]
├── GPIO21 ↔ SDA da OLED
├── GPIO22 → SCL da OLED
├── 3V3    → VCC da OLED, pull-up do botão
└── GND    → GND comum
```

Por que esses pinos:

* **GPIO34/35 (ADC1):** o ADC2 não funciona com o Wi-Fi ligado.
* **GPIO26 como "alimentação dos sensores":** um LDR + 10 kΩ e um pot de 10 kΩ ligados direto no 3V3 gastariam **~0,5 mA o tempo todo**, 50 vezes o consumo do chip dormindo. Com o GPIO26, eles só recebem tensão nos ~10 ms da leitura; no deep sleep o pino fica em alta impedância.
* **GPIO4:** é um pino RTC (só eles acordam o chip pelo `ext0`) e não é strapping pin.

---

## 🖼️ Esquemático

O arquivo `Esquemático/deep_sleep_logger.asc` abre no **LTspice** e traz o circuito dividido em módulos (alimentação, botão, ESP32, OLED, sensores e uma nota de consumo), ligados por rótulos de rede (`BTN`, `LDR`, `POT`, `SVCC`, `SDA`, `SCL`, `V33`: mesmo nome = mesmo fio), com a legenda "COMO MONTAR" na própria folha.

O ESP32, a OLED e o botão são símbolos próprios (`ESP32_LOGGER.asy`, `OLED_I2C.asy`, `BTN.asy`) com modelos simplificados em `modelos_simulacao.lib`; **mantenha todos na mesma pasta**. A simulação (`.op` com `.step param Rldr list 1k 10k 100k 1Meg`) mostra a tensão que chega no GPIO34 do claro ao escuro: de ~3,0 V a ~0,03 V (as `.meas` `vldr` e `vpot` aparecem no log de erros, `Ctrl+L`). O esquema foi validado em batch no LTspice 26 (`.op` convergiu nos 4 passos; V(ldr) = 2,98 V com o LDR em 1 kΩ e V(pot) = 1,64 V).

Fotos e capturas da montagem vão em `circuit_images/`.

---

## 💻 Como Funciona

### Um ciclo inteiro roda no `setup()`

No deep sleep a placa **reinicia a cada wake**: o `setup()` roda de novo e o `loop()` nunca chega a executar (ele só é usado no modo manutenção). O que precisa sobreviver fica em variáveis `RTC_DATA_ATTR`.

```
          ┌──────────── deep sleep (~10 µA no chip) ◄──────────────┐
          ▼                                                        │
  acorda (timer 5 min / botão)                                     │
          │                                                        │
  causa do wake + botão segurado? ──► decidirModo()                │
          │                                                        │
   ┌──────┼──────────────────┬─────────────────────────┐           │
 Ciclo   Resumo           Manutenção                   │           │
   │      │                  │                          │           │
 lê LDR/pot  OLED com resumo  fica acordado:           │           │
 lote += leitura  por 8 s    Wi-Fi + OTA + tela ao vivo │           │
   │      │                  toque = envia, longo = dorme           │
 deveEnviar()? ─sim─► Wi-Fi rápido ─► POST JSON ─► confirma lote   │
   │                                                                │
   └──► OLED DISPLAYOFF, Wi-Fi off, timer + ext0 ─────────────────►┘
```

| Wake | Modo | O que acontece |
|---|---|---|
| Ligou a placa (cold boot) | Ciclo | Zera o estado RTC, lê e **já envia a primeira leitura** (confirma a configuração e preenche o cache de BSSID/canal) |
| Timer (5 min) | Ciclo | Lê, guarda no lote e envia se for a hora |
| Botão (toque) | Resumo | Liga a OLED com lote, médias, envios e tempo até a próxima leitura; volta a dormir **sem atrasar a agenda** |
| Botão segurado ≥ 3 s no boot | Manutenção | Não dorme: Wi-Fi, OTA (`DISPOSITIVO_ID`), leituras ao vivo; toque curto envia o lote, toque longo (≥ 2 s) volta a dormir |

### Lote em RTC memory

`lote.h` é um buffer circular de **96 leituras** (8 h sem Wi-Fi) de 12 bytes cada (`seq`, `t`, `ldr_mv`, `pot_mv`), 1,2 KB dos 8 KB da RTC. Ele é um **POD sem construtor** de propósito: variáveis `RTC_DATA_ATTR` com construtor seriam reinicializadas pelos construtores globais a cada wake, apagando o lote. A validade é conferida por um número mágico + versão (cold boot, RTC corrompida ou firmware novo zeram tudo).

* **Overflow:** com o lote cheio, a leitura mais antiga é descartada e o contador `descartadas` sobe (vai junto no JSON).
* **Confirmação:** as leituras só saem do lote depois de um HTTP 2xx/3xx. Se o POST falhar, ficam para a próxima tentativa.

### Quando enviar

`deveEnviar()` (em `politica.cpp`) envia quando há **N = 6** leituras ou quando faltam 8 vagas para encher o lote. Se o envio falhar (roteador fora do ar, servidor com erro), entra um **backoff exponencial** de 1, 2, 4, 8 até 16 ciclos entre tentativas, para a bateria não se esgotar tentando conectar a cada 5 minutos.

### Wi-Fi em menos de 1 segundo

O Wi-Fi é o maior gasto do projeto (~120 mA médios, picos de 300+ mA), então cada segundo de rádio ligado conta:

* **BSSID + canal em RTC:** depois da primeira conexão, `WiFi.begin(ssid, senha, canal, bssid)` pula o scan de todos os canais. Se a conexão rápida falhar (roteador mudou de canal), o cache é invalidado e o firmware tenta um scan completo no mesmo ciclo.
* **IP fixo (opcional):** pula o DHCP.
* **Sem seguir o redirect:** o Apps Script responde `302` depois de gravar; seguir o redirect custaria um segundo handshake TLS.
* **CPU a 80 MHz** nos ciclos só de leitura e 240 MHz quando vai transmitir (handshake TLS mais curto).

### Hora sem NTP

Para não gastar rádio com NTP, o ESP32 não sabe a hora real. O relógio RTC continua contando durante o deep sleep, então cada leitura leva `t` (segundos desde o cold boot) e o lote leva `agora_s` (o mesmo relógio na hora do envio). O receptor calcula `data = recebido_em - (agora_s - t)`:

```json
{"dispositivo":"logger-01","token":"...","agora_s":3600,"boots":13,"descartadas":0,
 "intervalo_s":300,"rssi":-61,
 "leituras":[{"seq":1,"t":0,"ldr_mv":1234,"pot_mv":2010}, ...]}
```

A agenda das leituras também usa esse relógio (`agendarProximoMs`): o período é mantido de início a início, sem acumular deriva, e um wake por botão dorme só o que falta até a próxima leitura.

---

## 🔋 Consumo de Energia

### Teórico × DevKit

| Parte | Corrente típica | Observação |
|---|---|---|
| Chip ESP32 em deep sleep (timer + `ext0`) | **~10–15 µA** | Valor de datasheet; o `ext0` mantém o domínio RTC_PERIPH ligado |
| LED de power do DevKit | ~1–5 mA | Aceso o tempo todo, inclusive dormindo |
| Regulador AMS1117 do DevKit | ~5 mA (quiescente) | Gasta mesmo sem carga |
| Conversor USB-serial (CP2102/CH340) | dezenas de µA a alguns mA | Depende do chip e de como é alimentado |
| OLED SSD1306 com `DISPLAYOFF` | ~10 µA | Sem o comando, a tela ficaria acesa (~10–20 mA) |
| LDR + pot ligados direto no 3V3 | ~0,5 mA | Evitado: alimentados pelo GPIO26 só na leitura |

Ou seja: **o DevKit dormindo gasta ~5–10 mA, cerca de 500 vezes o chip**. Em bateria, o deep sleep só faz diferença real com um módulo sem LED, sem conversor USB e com um LDO de baixo consumo quiescente (HT7333 ~4 µA, MCP1700 ~1,6 µA), ou removendo o LED de power do DevKit.

### Estimativa de autonomia (bateria 2000 mAh)

Calculada por `energia.cpp` (a mesma função é testada em `tests/test_energia.cpp`), com leitura de 150 ms a ~40 mA e envio de 2 s a ~120 mA (5 s sem o cache de BSSID/canal):

| Cenário | Corrente média | Autonomia |
|---|:---:|:---:|
| Módulo "nu" (15 µA), lote de 6, Wi-Fi rápido | 0,17 mA | **~16 meses** |
| Módulo "nu", lote de 6, scan completo de canais | 0,37 mA | ~7 meses |
| Módulo "nu", **envia todo ciclo** (sem lote) | 0,84 mA | ~3 meses |
| Módulo "nu", envia todo ciclo e scan completo | 2,0 mA | ~41 dias |
| DevKit sem modificação (~8 mA dormindo) | 8,2 mA | **~10 dias** |
| DevKit sem o LED de power (~5 mA) | 5,2 mA | ~16 dias |

Os números ignoram autodescarga da bateria e o corte de tensão do regulador; servem para comparar as decisões de projeto. **O lote multiplica a autonomia por ~5 e o cache de BSSID/canal por ~2.**

### Como medir na placa

1. Multímetro em **série no fio do VIN** (escala de mA; µA só com módulo sem LED/regulador).
2. Anote a corrente **dormindo** (entre os ciclos), **lendo** (pico curto a cada 5 min) e **enviando** (a cada 30 min, 1–3 s). O monitor serial mostra a duração de cada fase (`Wi-Fi rapido: ok em ... ms`, `acordado ... ms`).
3. Substitua os valores do perfil em `energia.h`/README pelos medidos e compare com o teórico.

---

## 📊 Receptor (Google Sheets)

`apps_script/Code.gs` grava cada leitura numa aba `leituras` da planilha, já com a data real calculada:

1. Crie uma planilha → **Extensões → Apps Script** → cole o `Code.gs` e ajuste `TOKEN`.
2. **Implantar → Nova implantação → App da Web** (executar como você, acesso: qualquer pessoa).
3. Copie a URL `/exec` para `URL_ENVIO` em `secrets.h`.

Qualquer outro webhook que aceite `POST` com JSON (Node-RED, n8n, servidor próprio) também serve: `URL_ENVIO` aceita `http://` e `https://`.

---

## 🧪 Testes e CI

Toda a lógica de decisão fica fora do `.ino`, em C++ puro, sem `Arduino.h` e com o tempo entrando como parâmetro. Assim ela roda no PC, sem placa, com o framework **Unity** vendorizado em `tests/vendor/`:

```bash
make -C tests            # Linux / macOS / CI
mingw32-make -C tests    # Windows (MSYS2 UCRT64)
```

| Arquivo | Testes | O que cobre |
|---|:---:|---|
| `tests/test_lote.cpp` | 18 | RTC zerada/lixo/versão nova reinicia o lote, ordem e `seq`, encher exatamente, overflow descartando a mais antiga (inclusive várias voltas), confirmação parcial/total após envio, resumo para a OLED, tamanho na RTC |
| `tests/test_politica.cpp` | 33 | Modo por causa do wake (timer, botão, cold boot, segurado 3 s), quando enviar (N, quase cheio, forçado, lote vazio), backoff exponencial com teto, códigos HTTP (302 do Apps Script), agenda sem deriva e wake por botão, cache de BSSID/canal (salvar, invalidar, roteador mudou de canal) |
| `tests/test_serializa.cpp` | 14 | JSON exato, escape de strings, token omitido, limite de itens, buffer pequeno corta itens mas mantém o JSON fechado, lote cheio cabe no buffer de 6 KB do firmware |
| `tests/test_energia.cpp` | 8 | Carga por janela, corrente média, autonomia, ganho do lote e da conexão rápida |
| `tests/test_debounce.cpp` | 5 | Debounce do botão (modo manutenção) |

O **GitHub Actions** (`.github/workflows/ci.yml`) roda a suíte e compila o firmware com `arduino-cli compile --profile ci` (core ESP32 3.1.1 e bibliotecas com versão fixa em `sketch_deep_sleep_logger/sketch.yaml`) em todo push e pull request.

---

## 🗂️ Estrutura dos Arquivos

```
deep_sleep_logger/
├── README.md                          # Esta documentação
├── post_linkedin.txt                  # Rascunho de post
├── .gitignore                         # Ignora secrets.h e artefatos de teste
├── .github/
│   ├── workflows/ci.yml               # Testes + compilação do firmware
│   └── PULL_REQUEST_TEMPLATE.md
├── apps_script/Code.gs                # Receptor no Google Sheets
├── Esquemático/
│   ├── deep_sleep_logger.asc          # Esquema (LTspice)
│   ├── ESP32_LOGGER.asy, OLED_I2C.asy, BTN.asy
│   └── modelos_simulacao.lib          # Modelos simplificados p/ simulação
├── sketch_deep_sleep_logger/
│   ├── sketch_deep_sleep_logger.ino   # Firmware (hardware, rede, sono e telas)
│   ├── lote.h / .cpp                  # Lote circular em RTC memory (C++ puro)
│   ├── politica.h / .cpp              # Modo do wake, envio, backoff, agenda, Wi-Fi rápido
│   ├── serializa.h / .cpp             # JSON do lote sem alocação dinâmica
│   ├── energia.h / .cpp               # Estimativa de consumo e autonomia
│   ├── debounce.h / .cpp              # Debounce do botão
│   ├── sketch.yaml                    # Core e bibliotecas fixados (CI)
│   ├── secrets_example.h              # Modelo das credenciais (versionado)
│   └── secrets.h                      # Suas credenciais (NÃO versionado)
├── tests/
│   ├── test_lote.cpp, test_politica.cpp, test_serializa.cpp,
│   │   test_energia.cpp, test_debounce.cpp
│   ├── vendor/unity/                  # Unity (single-file)
│   └── Makefile
└── circuit_images/                    # Fotos e capturas da montagem
```

---

## 🚀 Como Usar

1. **Instale o suporte ao ESP32** na Arduino IDE (Gerenciador de Placas → `esp32` da Espressif, 3.x).
2. **Instale as bibliotecas:** `Adafruit GFX Library`, `Adafruit SSD1306` e `Adafruit BusIO` (versões em `sketch.yaml`). `WiFi`, `HTTPClient` e `ArduinoOTA` já vêm com o core.
3. **Publique o receptor** (`apps_script/Code.gs`) ou tenha um webhook pronto.
4. **Monte o circuito** conforme a pinagem/esquemático.
5. **Preencha as credenciais:** copie `secrets_example.h` para `secrets.h` (mesma pasta) e informe Wi-Fi 2,4 GHz, `URL_ENVIO`, `TOKEN_ENVIO`, `DISPOSITIVO_ID`, `OTA_SENHA` e, se quiser, o IP fixo. **Nunca** suba esse arquivo.
6. **Selecione a placa** `ESP32 Dev Module` e faça upload (`Ctrl+U`).
7. **Teste:** no monitor serial (115200) aparecem `Boot #1 causa=energizou`, a leitura, `POST 1 leituras ... HTTP 302 ok` e `Dormindo ... s`. Confira a linha na planilha. Toque no botão para ver o resumo na OLED.
8. **Para regravar:** segure o botão e aperte EN (ou religue a placa) mantendo o botão por 3 s: entra no modo manutenção, com OTA pela rede (`Tools → Port → logger-01`) ou upload pela USB sem a placa dormir no meio.

> Com a placa em deep sleep, a porta USB some e o upload falha. Use o modo manutenção, ou segure **BOOT** e aperte **EN** para entrar no bootloader.

---

## ⚠️ Segurança e Limitações

* **Credenciais:** senha do Wi-Fi, URL do Apps Script, token e senha OTA ficam só em `secrets.h`. O repositório é público.
* **TLS sem validação de certificado:** o firmware usa `setInsecure()` no HTTPS (simples e econômico, mas não protege contra interceptação). Para dados sensíveis, fixe o certificado raiz com `setCACert()`.
* **Token errado no Apps Script:** como o redirect não é seguido, o firmware vê o `302` e considera o envio bem-sucedido mesmo se o script recusar o token. Confira a planilha no primeiro teste.
* **Duplicatas:** se o servidor gravar mas a resposta se perder, o lote é reenviado. Use `seq` + `dispositivo` para remover duplicadas.
* **Hora relativa:** reiniciar a placa zera o relógio (`t`), o `seq` e o lote não enviado (até 96 leituras). A data é calculada no receptor.
* **ADC do ESP32:** `analogReadMilliVolts()` usa a calibração de fábrica, mas o ADC não é linear perto de 0 V e de 3,3 V; o LDR serve como indicador relativo de luz, não como luxímetro.
* **Consumo:** os valores da tabela são teóricos; o real depende da placa. Meça e documente (ver [Como medir](#como-medir-na-placa)).
* **Wi-Fi:** o ESP32 só conecta em 2,4 GHz.

---

## 🔧 Personalização

* **Período:** `INTERVALO_MS` no `.ino` (padrão 5 min).
* **Tamanho do lote enviado:** `CFG_ENVIO` (`loteN`, margem e teto do backoff) no `.ino`.
* **Capacidade do lote em RTC:** `LOTE_CAPACIDADE` em `lote.h` (96 = 8 h; cada leitura ocupa 12 bytes).
* **Tempo da tela de resumo:** `RESUMO_TELA_MS` (padrão 8 s).
* **Tempo para entrar em manutenção:** `MANUTENCAO_SEGURAR_MS` em `politica.h` (padrão 3 s).
* **Timeouts de Wi-Fi/HTTP:** `WIFI_RAPIDO_MS`, `WIFI_COMPLETO_MS`, `HTTP_TIMEOUT_MS`.

---

## 👤 Autor

| [<img src="https://github.com/Grolla05.png" width="80"><br>**Felipe Grolla Freitas**](https://github.com/Grolla05) |
| :---: |

<div align="center">

Projeto #8 da série ESP32 Projects · [Licença MIT](LICENSE)

</div>

# 03 — Hardware e esquemático

O esquemático `Esquemático/deep_sleep_logger.asc` abre no **LTspice**. Ele é dividido em cinco blocos, da esquerda para a direita, ligados por **rótulos de rede**: mesmo nome (`BTN`, `LDR`, `POT`, `SVCC`, `SDA`, `SCL`, `V33`) quer dizer mesmo fio.

![Esquemático](prints/esquematico.png)

## MOD 1 — Fonte

`V1` (5 V) representa o cabo USB e **só existe na simulação**. Para rodar em bateria, a tensão entra no VIN através de um regulador. Para medir o consumo, o multímetro vai **em série no fio do VIN**.

## MOD 2 — Botão (wake)

O botão liga o **GPIO4** ao GND. O **R3 10 kΩ** puxa o pino para 3,3 V quando o botão está solto.

* **Por que GPIO4:** só os pinos RTC conseguem acordar o chip pelo `ext0`, e o GPIO4 é um deles sem ser pino de boot.
* **Por que pull-up externo:** o pull-up interno do pino é desligado no deep sleep, a não ser que o domínio RTC continue ligado. O firmware também liga o pull-up RTC (`rtc_gpio_pullup_en`), mas o R3 garante.
* Com o botão solto, o R3 não gasta nada (não há caminho para o GND).

## MOD 3 — Sensores

**LDR:** forma um divisor com o **R4 10 kΩ**. Mais luz → menor resistência do LDR → mais tensão no GPIO34:

```
V(LDR) = 3,3 V × 10k / (R_LDR + 10k)
  claro  (1 kΩ):  ~3,0 V
  escuro (1 MΩ):  ~0,03 V
```

**Potenciômetro:** desenhado como dois resistores de 5 kΩ (`RV1_A` e `RV1_B`), com o cursor no meio (`POT` = 1,65 V).

**SVCC (GPIO26):** o LDR e o pot são alimentados por um pino do ESP32, não pelo 3V3. Ligados direto, os dois divisores gastariam `3,3/(10k+R_LDR) + 3,3/10k` ≈ **0,5 mA o tempo todo**, 50 vezes o consumo do chip dormindo. O firmware põe o GPIO26 em nível alto só nos ~10 ms da leitura; no deep sleep o pino fica em alta impedância.

**ADC1:** GPIO34 e GPIO35 são do ADC1. O ADC2 não funciona com o Wi-Fi ligado. O firmware usa `analogReadMilliVolts()` (calibração de fábrica) com média de 8 amostras.

## MOD 4 — ESP32

O símbolo mostra só os pinos usados. O regulador da placa gera o 3V3 (`V33`) a partir do VIN.

## MOD 5 — OLED

SSD1306 128×64 I2C no endereço `0x3C` (SDA = GPIO21, SCL = GPIO22, VCC = 3V3; o módulo já traz pull-ups). Antes de dormir o firmware manda `SSD1306_DISPLAYOFF`: o controlador fica em modo de espera (~10 µA). Sem isso a tela continuaria acesa durante o sono, gastando ~10–20 mA.

## Simulação no LTspice

Mantenha na mesma pasta o `.asc`, os símbolos (`ESP32_LOGGER.asy`, `OLED_I2C.asy`, `BTN.asy`) e `modelos_simulacao.lib` (modelos simplificados que só fazem o circuito "fechar").

As diretivas fazem um `.op` (ponto de operação) para quatro valores do LDR (`.step param RLDR list 1k 10k 100k 1Meg`) e medem as tensões com `.meas`. Depois de rodar, abra o log (`Ctrl+L`): `vldr` vai de ~2,98 V (1 kΩ) a ~0,03 V (1 MΩ) e `vpot` fica em 1,64 V. O esquema foi validado em batch no LTspice 26.

---

## Consumo de energia

### Teórico × DevKit

| Parte | Corrente típica | Observação |
|---|---|---|
| Chip ESP32 em deep sleep (timer + `ext0`) | **~10–15 µA** | Datasheet; o `ext0` mantém o domínio RTC_PERIPH ligado |
| LED de power do DevKit | ~1–5 mA | Aceso o tempo todo, inclusive dormindo |
| Regulador AMS1117 do DevKit | ~5 mA (quiescente) | Gasta mesmo sem carga |
| Conversor USB-serial (CP2102/CH340) | dezenas de µA a alguns mA | Depende do chip |
| OLED SSD1306 com `DISPLAYOFF` | ~10 µA | Sem o comando: ~10–20 mA |
| LDR + pot direto no 3V3 | ~0,5 mA | Evitado com o GPIO26 |

**O DevKit dormindo gasta ~5–10 mA, cerca de 500 vezes o chip.** Em bateria, o deep sleep só faz diferença real com um módulo sem LED, sem conversor USB e com um LDO de baixo consumo quiescente (HT7333 ~4 µA, MCP1700 ~1,6 µA), ou removendo o LED de power do DevKit.

### Estimativa de autonomia (bateria 2000 mAh)

Calculada por `energia.cpp` (a mesma função é testada em `tests/test_energia.cpp`), com leitura de 150 ms a ~40 mA e envio de 2 s a ~120 mA (5 s sem o cache de BSSID/canal):

| Cenário | Corrente média | Autonomia |
|---|:---:|:---:|
| Módulo "nu" (15 µA), lote de 6, Wi-Fi rápido | 0,17 mA | **~16 meses** |
| Módulo "nu", lote de 6, scan completo de canais | 0,37 mA | ~7 meses |
| Módulo "nu", envia todo ciclo (sem lote) | 0,84 mA | ~3 meses |
| Módulo "nu", envia todo ciclo e scan completo | 2,0 mA | ~41 dias |
| DevKit sem modificação (~8 mA dormindo) | 8,2 mA | **~10 dias** |
| DevKit sem o LED de power (~5 mA) | 5,2 mA | ~16 dias |

Os números ignoram autodescarga e o corte do regulador; servem para comparar decisões de projeto. **O lote multiplica a autonomia por ~5 e o cache de BSSID/canal por ~2.**

### Como medir na placa

1. Multímetro **em série no fio do VIN** (escala de mA; µA só com módulo sem LED/regulador).
2. Anote a corrente **dormindo**, **lendo** (pico curto a cada 5 min) e **enviando** (a cada 30 min, 1–3 s). O monitor serial mostra a duração de cada fase (`Wi-Fi rapido: ok em ... ms`, `acordado ... ms`).
3. Troque os valores do perfil em `energia.h` pelos medidos e compare com a tabela.

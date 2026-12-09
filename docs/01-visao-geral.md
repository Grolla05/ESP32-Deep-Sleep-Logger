# 01 — Visão geral

## Objetivo

Registrar a luminosidade do ambiente (LDR) e o valor de um potenciômetro **ao longo de dias, em bateria**. Para isso o ESP32 não pode ficar ligado o tempo todo: ele passa quase todo o tempo em **deep sleep** e só acorda para medir e, de vez em quando, transmitir.

## O que é deep sleep

No deep sleep o ESP32 desliga o processador, a RAM comum e o rádio. Só ficam ligados o **relógio RTC** (que conta o tempo e acorda a placa) e **8 KB de memória RTC** (que guardam dados entre um sono e outro). O chip passa a gastar cerca de **10 µA**, contra ~40 mA acordado e ~120 mA com o Wi-Fi.

A consequência mais estranha: **ao acordar, a placa reinicia**. O `setup()` roda de novo a cada wake e o `loop()` nunca chega a executar (ele só é usado no modo manutenção). O que precisa sobreviver fica em variáveis marcadas com `RTC_DATA_ATTR`.

## Como funciona em alto nível

```mermaid
flowchart TD
    S([Deep sleep ~10 µA]) -->|timer 5 min| C{Causa do wake<br/>e botão segurado?}
    S -->|botão ext0| C
    C -->|timer / ligou| L[Lê LDR e pot<br/>guarda no lote RTC]
    C -->|toque no botão| R[OLED mostra resumo<br/>por 8 s]
    C -->|segurou 3 s| M[Modo manutenção<br/>Wi-Fi + OTA, não dorme]
    L --> D{Hora de enviar?<br/>6 leituras ou lote quase cheio}
    D -->|não| Z
    D -->|sim| W[Wi-Fi rápido<br/>BSSID/canal da RTC]
    W --> P[HTTP POST JSON<br/>Apps Script ou webhook]
    P -->|2xx/3xx| OK[Remove do lote]
    P -->|falha| B[Backoff: espera 1, 2, 4... ciclos]
    OK --> Z[OLED off, Wi-Fi off<br/>arma timer + ext0]
    B --> Z
    R --> Z
    M -->|toque longo| Z
    Z --> S
```

| Wake | Modo | O que acontece |
|---|---|---|
| Ligou a placa (cold boot) | Ciclo | Zera o estado RTC, lê e **já envia a primeira leitura** (confirma a configuração e preenche o cache de Wi-Fi) |
| Timer (5 min) | Ciclo | Lê, guarda no lote e envia se for a hora |
| Botão (toque) | Resumo | Liga a OLED com lote, médias, envios e tempo até a próxima leitura; volta a dormir sem atrasar a agenda |
| Botão segurado ≥ 3 s no boot | Manutenção | Não dorme: Wi-Fi, OTA e leituras ao vivo; toque curto envia o lote, toque longo (≥ 2 s) volta a dormir |

## Por que enviar em lote

O Wi-Fi é, de longe, o maior gasto: conectar e fazer um POST HTTPS custa cerca de 2 s a 120 mA. Enviar a cada leitura gastaria ~5 vezes mais energia que juntar 6 leituras e mandar de uma vez (contas em [03 — Consumo](03-hardware-e-esquematico.md#consumo-de-energia)).

## Hora sem relógio da internet

Para não gastar rádio com NTP, o ESP32 não sabe a hora real. Ele usa o relógio RTC, que continua contando durante o sono: cada leitura leva `t` (segundos desde que a placa foi ligada) e o lote leva `agora_s`. O receptor calcula a data real de cada leitura: `data = recebido_em - (agora_s - t)`.

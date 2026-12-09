# 07 — Solução de problemas

| Sintoma | Causa provável | Solução |
|---|---|---|
| Upload falha / porta COM some | A placa está em deep sleep | Segure o botão, aperte EN e mantenha 3 s (modo manutenção); ou BOOT + EN |
| Monitor serial mostra só o boot e para | Normal: a placa dorme logo depois | Espere 5 min ou toque no botão |
| Nunca envia: `Wi-Fi completo: falhou` | SSID/senha errados ou rede 5 GHz | Confira `secrets.h`; use rede 2,4 GHz |
| `Wi-Fi rapido: falhou` toda vez | Roteador muda de canal | Normal ele cair para o completo; se repetir sempre, fixe o canal no roteador |
| `HTTP -1` | Sem DNS/internet, URL errada ou TLS | Confira `URL_ENVIO`; com IP fixo, confira gateway e `IP_DNS` |
| `HTTP 302 ok` mas nada na planilha | Token diferente no Apps Script (o firmware não segue o redirect) | Iguale `TOKEN` do `Code.gs` e `TOKEN_ENVIO` |
| Linhas repetidas na planilha | Resposta perdida, lote reenviado | Remova duplicadas por `dispositivo` + `seq` |
| Acorda sem parar (`causa=botao` em loop) | GPIO4 sem pull-up ou botão preso | Confira o R3 10k ao 3V3 e o botão |
| Botão não acorda a placa | Botão em pino que não é RTC ou sem pull-up | Use o GPIO4 com o R3 |
| LDR sempre ~0 mV | LDR/pot ligado no 3V3 em vez do GPIO26, ou no ADC2 | Siga o [guia](02-guia-de-montagem.md): GPIO26 alimenta, GPIO34/35 leem |
| OLED não liga no wake por botão | Fios SDA/SCL ou endereço | SDA 21, SCL 22, endereço 0x3C |
| Bateria acaba em poucos dias | LED de power + AMS1117 do DevKit | Ver [03 — Consumo](03-hardware-e-esquematico.md#consumo-de-energia) |
| `perd:` subindo no resumo | Lote cheio sem conseguir enviar (8 h) | Resolva a rede; o backoff segura as tentativas |
| Hora errada na planilha após religar | Relógio RTC zera no cold boot | Esperado: a data é calculada pelo receptor a partir de `agora_s` |

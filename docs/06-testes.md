# 06 — Testes

A lógica de decisão roda no PC, sem placa, com o framework **Unity** (vendorizado em `tests/vendor/unity/`). Rede, OLED e sono ficam para o teste manual na placa.

## Como rodar

```bash
make -C tests            # Linux / macOS / CI
mingw32-make -C tests    # Windows (MSYS2 UCRT64)
```

O `Makefile` compila cada `tests/test_*.cpp` junto com todos os `.cpp` do sketch (`-Wall -Wextra -Werror`) e roda os executáveis; qualquer falha interrompe.

## O que é testado (78 testes)

| Arquivo | Testes | O que cobre |
|---|:---:|---|
| `test_lote.cpp` | 18 | RTC zerada/lixo/versão nova reinicia o lote, ordem e `seq`, encher exatamente, overflow descartando a mais antiga (inclusive várias voltas), confirmação parcial/total, resumo para a OLED, tamanho na RTC |
| `test_politica.cpp` | 33 | Modo por causa do wake (timer, botão, cold boot, segurado 3 s), quando enviar (N, quase cheio, forçado, lote vazio), backoff exponencial com teto, códigos HTTP (302 do Apps Script), agenda sem deriva e wake por botão, cache de BSSID/canal (salvar, invalidar, roteador mudou de canal) |
| `test_serializa.cpp` | 14 | JSON exato, escape de strings, token omitido, limite de itens, buffer pequeno corta itens mas mantém o JSON fechado, lote cheio cabe no buffer de 6 KB |
| `test_energia.cpp` | 8 | Carga por janela, corrente média, autonomia, ganho do lote e da conexão rápida |
| `test_debounce.cpp` | 5 | Debounce do botão |

## CI

O GitHub Actions (`.github/workflows/ci.yml`) roda em todo push e pull request:

1. **Testes unitários (host):** `make -C tests`.
2. **Compilar firmware (ESP32):** `arduino-cli compile --profile ci` com o core 3.1.1 e as bibliotecas do `sketch.yaml`.

## Como adicionar um teste

1. Coloque a lógica nova num `.h/.cpp` do sketch, **sem `Arduino.h`** (tempo e leituras como parâmetros).
2. Crie `tests/test_<modulo>.cpp` com `setUp()`, `tearDown()`, funções `static void test_...()` e um `main()` com `UNITY_BEGIN()` / `RUN_TEST(...)` / `UNITY_END()`.
3. Rode `mingw32-make -C tests`; o `Makefile` acha o arquivo novo sozinho.

> Unity vem com `float` habilitado e `double` desligado: use `TEST_ASSERT_FLOAT_WITHIN`.

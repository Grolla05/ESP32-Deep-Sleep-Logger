<div align="center">

<img src="docs/prints/esquematico.png" alt="Esquemático do Data Logger com Deep Sleep" width="720">

# Data Logger com Deep Sleep

**Registrador de luz e potenciômetro para rodar em bateria: o ESP32 dorme em deep sleep, guarda as leituras na memória RTC e só liga o Wi-Fi para enviar o lote de uma vez.**

[![CI](https://github.com/Grolla05/ESP32-Deep-Sleep-Logger/actions/workflows/ci.yml/badge.svg)](https://github.com/Grolla05/ESP32-Deep-Sleep-Logger/actions/workflows/ci.yml)
![ESP32](https://img.shields.io/badge/placa-ESP32-red)
![Arduino](https://img.shields.io/badge/framework-Arduino%20(C%2B%2B)-teal)
![LTspice](https://img.shields.io/badge/esquem%C3%A1tico-LTspice-blue)
[![Licença MIT](https://img.shields.io/badge/licen%C3%A7a-MIT-green)](LICENSE)

[**🔌 Esquemático**](Esquemático/deep_sleep_logger.asc) · [**📖 Documentação**](docs/README.md) · [**🛠️ Guia de montagem**](docs/02-guia-de-montagem.md)

</div>

---

## 👋 Bem-vindo

O **Data Logger com Deep Sleep** lê um LDR e um potenciômetro a cada 5 minutos e passa o resto do tempo em **deep sleep**, com o chip gastando cerca de 10 µA. As leituras ficam num lote na **memória RTC**, que sobrevive ao sono, e a cada 30 minutos o ESP32 liga o Wi-Fi por cerca de 1 s para mandar tudo numa planilha do Google ou num webhook. É o projeto #8 do roadmap **ESP32 Projects**, focado em baixo consumo.

## 📸 Telas

| Esquemático (LTspice) | OLED: resumo (wake por botão) |
| :---: | :---: |
| ![Esquemático](docs/prints/esquematico.png) | ![Resumo na OLED](docs/prints/oled_resumo.png) |
| **OLED: modo manutenção** | |
| ![Modo manutenção na OLED](docs/prints/oled_manutencao.png) | |

> Todos os prints estão em [docs/prints/](docs/prints/). As telas da OLED são ilustrações geradas por `tools/mock_telas.py` com o mesmo texto do firmware. Fotos da montagem real ficam em [circuit_images/](circuit_images/) (pendente).

## ✨ Destaques

- Ciclo **acorda → lê → guarda → dorme** com `esp_sleep_enable_timer_wakeup` e lote circular de 96 leituras em `RTC_DATA_ATTR`
- Envio em lote por **HTTP POST com JSON** a cada 6 leituras, com **backoff exponencial** quando o servidor cai
- Wi-Fi em menos de 1 s: **BSSID e canal salvos na RTC** e IP fixo opcional
- **Wake por botão** (`ext0`) mostra o resumo na OLED; botão segurado no boot entra em **modo manutenção** com OTA
- Consumo documentado: chip ~10 µA × DevKit ~5–10 mA dormindo (LED de power e regulador AMS1117)
- **78 testes automatizados** da lógica (Unity) e CI que compila o firmware a cada push

## 🚀 Começar

**Montar:** siga o esquemático, bloco a bloco, no [guia de montagem](docs/02-guia-de-montagem.md).

**Gravar:** copie `sketch_deep_sleep_logger/secrets_example.h` para `secrets.h`, abra `sketch_deep_sleep_logger/sketch_deep_sleep_logger.ino` no Arduino IDE (placa *ESP32 Dev Module*, core 3.x) e envie. Bibliotecas e versões em [docs/05-build-e-ambiente.md](docs/05-build-e-ambiente.md).

**Testar no PC:** `make -C tests` (Linux/CI) ou `mingw32-make -C tests` (Windows/MSYS2).

## 📚 Documentação

Toda a parte técnica está em [**docs/**](docs/README.md): [visão geral](docs/01-visao-geral.md), [guia de montagem](docs/02-guia-de-montagem.md), [hardware e esquemático](docs/03-hardware-e-esquematico.md), [arquitetura do firmware](docs/04-arquitetura.md), [build e ambiente](docs/05-build-e-ambiente.md), [testes](docs/06-testes.md), [solução de problemas](docs/07-solucao-de-problemas.md) e [como contribuir](docs/09-contribuindo.md).

## 👥 Autor

| [<img src="https://github.com/Grolla05.png" width="80"><br>**Felipe Grolla Freitas**](https://github.com/Grolla05) |
| :---: |

<div align="center">

Parte do portfólio **ESP32 Projects** · [Licença MIT](LICENSE)

</div>

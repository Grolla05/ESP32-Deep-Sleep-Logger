# 05 — Build e ambiente

## Arduino IDE

1. **Placas:** Gerenciador de Placas → `esp32` da Espressif, versão **3.1.1** (a mesma do CI).
2. **Bibliotecas** (Gerenciador de Bibliotecas), versões fixadas em `sketch_deep_sleep_logger/sketch.yaml`:

| Biblioteca | Versão |
|---|---|
| Adafruit GFX Library | 1.11.11 |
| Adafruit SSD1306 | 2.5.13 |
| Adafruit BusIO | 1.16.2 |

`WiFi`, `HTTPClient`, `WiFiClientSecure` e `ArduinoOTA` já vêm com o core.

3. **Placa:** `Tools → Board → ESP32 Dev Module`, partição padrão.

## Credenciais (`secrets.h`)

Copie `sketch_deep_sleep_logger/secrets_example.h` para `secrets.h` (mesma pasta) e preencha:

| Campo | O que é |
|---|---|
| `WIFI_SSID`, `WIFI_SENHA` | Rede 2,4 GHz |
| `USAR_IP_FIXO`, `IP_FIXO`, ... | IP fixo opcional (fora da faixa do DHCP) |
| `URL_ENVIO` | URL `/exec` do Apps Script ou do webhook |
| `TOKEN_ENVIO` | Segredo conferido pelo Apps Script (`""` para não enviar) |
| `DISPOSITIVO_ID` | Nome do logger (também é o hostname do OTA) |
| `OTA_SENHA` | Senha do OTA no modo manutenção |

O `secrets.h` está no `.gitignore`. **Nunca** suba esse arquivo: o repositório é público.

## Receptor no Google Sheets

`apps_script/Code.gs` grava cada leitura numa aba `leituras`, já com a data real calculada:

1. Crie uma planilha → **Extensões → Apps Script** → cole o `Code.gs` e ajuste `TOKEN`.
2. **Implantar → Nova implantação → App da Web** (executar como você; acesso: qualquer pessoa).
3. Copie a URL `/exec` para `URL_ENVIO`.

Qualquer webhook que aceite `POST` JSON (Node-RED, n8n, servidor próprio) também serve.

## Upload

* **Primeira vez:** USB, `Ctrl+U`.
* **Com a placa dormindo** a porta USB some e o upload falha. Segure o botão e aperte **EN**, mantendo o botão por 3 s: a placa entra no **modo manutenção** e fica acordada. Grave pela USB ou por OTA (`Tools → Port → logger-01`).
* Alternativa: segure **BOOT** e aperte **EN** para entrar no bootloader.

## Compilação pela linha de comando (igual ao CI)

```bash
cp sketch_deep_sleep_logger/secrets_example.h sketch_deep_sleep_logger/secrets.h
arduino-cli compile --profile ci sketch_deep_sleep_logger
```

O perfil `ci` do `sketch.yaml` instala o core e as bibliotecas nas versões fixadas.

## Personalização

| Constante | Onde | Padrão |
|---|---|---|
| `INTERVALO_MS` | `.ino` | 5 min |
| `CFG_ENVIO` (N, margem, teto do backoff) | `.ino` | 6, 8, 2⁴ ciclos |
| `LOTE_CAPACIDADE` | `lote.h` | 96 leituras (12 bytes cada) |
| `RESUMO_TELA_MS` | `.ino` | 8 s |
| `MANUTENCAO_SEGURAR_MS` | `politica.h` | 3 s |
| `WIFI_RAPIDO_MS`, `WIFI_COMPLETO_MS`, `HTTP_TIMEOUT_MS` | `.ino` | 3 s, 10 s, 8 s |

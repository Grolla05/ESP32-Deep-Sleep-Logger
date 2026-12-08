#pragma once
// Copie para secrets.h (ignorado pelo Git) e preencha. Nunca versione secrets.h.

// ---- Wi-Fi (2,4 GHz) ----
#define WIFI_SSID  "sua-rede-2.4GHz"
#define WIFI_SENHA "sua-senha"

// ---- IP fixo (opcional, economiza o DHCP: ~0,5-1 s a menos de rádio ligado) ----
// 1 = usa os endereços abaixo; 0 = DHCP. Escolha um IP fora da faixa do DHCP do roteador.
#define USAR_IP_FIXO 0
#define IP_FIXO      192, 168, 0, 50
#define IP_GATEWAY   192, 168, 0, 1
#define IP_MASCARA   255, 255, 255, 0
#define IP_DNS       8, 8, 8, 8

// ---- Destino do lote (HTTP POST com JSON) ----
// Google Apps Script publicado como "App da Web" (ver apps_script/Code.gs)
// ou qualquer webhook que aceite POST JSON (http:// ou https://).
#define URL_ENVIO   "https://script.google.com/macros/s/SEU_ID_DE_IMPLANTACAO/exec"
// Segredo simples conferido pelo Apps Script (deixe "" para não enviar).
#define TOKEN_ENVIO "troque-este-token"

// ---- Identificação e OTA ----
#define DISPOSITIVO_ID "logger-01"
#define OTA_SENHA      "troque-esta-senha"  // usada só no modo manutenção

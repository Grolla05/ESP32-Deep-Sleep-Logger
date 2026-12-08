#!/usr/bin/env python3
"""
mock_telas.py — gera PNGs ilustrativos das telas da OLED para o README,
reproduzindo telaResumo() e telaManutencao() do .ino (texto tamanho 1 do
Adafruit GFX: 21 colunas x 8 linhas de 8 px) com valores de exemplo.
Não é captura real: as fotos da montagem ficam em circuit_images/.

Uso: python tools/mock_telas.py
     (gera docs/prints/oled_resumo.png e docs/prints/oled_manutencao.png)
"""
import os
from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(AQUI, "..", "docs", "prints")

COLUNAS, LINHAS = 21, 8   # 128x64 com fonte 6x8
ESC = 5                   # pixels de tela por pixel da OLED

# Mesmas linhas que o firmware imprime (valores de exemplo).
RESUMO = [
    "LOGGER  boot #137",
    "Lote: 4/96  perd: 0",
    "LDR 62% (41-78)",
    "POT 50% (49-50)",
    "Envios ok:22 f:1",
    "Ult. HTTP: 302",
    "Prox. leitura: 184s",
]
MANUTENCAO = [
    "** MANUTENCAO **",
    "192.168.0.50",
    "RSSI -61 dBm  OTA on",
    "LDR 2046mV  62%",
    "POT 1650mV  50%",
    "Lote 4  HTTP 302",
    "toque:envia 2s:dorme",
]


def fonte_mono(avanco_px):
    """Fonte monoespaçada cujo avanço por caractere ~= avanco_px."""
    for nome in ("consola.ttf", "cour.ttf", "DejaVuSansMono.ttf"):
        try:
            tam = 10
            while True:
                f = ImageFont.truetype(nome, tam + 1)
                if f.getlength("M") > avanco_px:
                    return ImageFont.truetype(nome, tam)
                tam += 1
        except OSError:
            continue
    return ImageFont.load_default()


def tela(linhas, arquivo):
    for ln in linhas:
        assert len(ln) <= COLUNAS, f"linha com {len(ln)} colunas (max {COLUNAS}): {ln!r}"
    assert len(linhas) <= LINHAS
    W, H = 128 * ESC, 64 * ESC
    f = fonte_mono(6 * ESC)
    painel = Image.new("RGB", (W, H), (8, 10, 16))
    d = ImageDraw.Draw(painel)
    for i, ln in enumerate(linhas):
        d.text((0, i * 8 * ESC), ln, font=f, fill=(225, 240, 255))
    # moldura do módulo
    m = 36
    modulo = Image.new("RGB", (W + 2 * m, H + 2 * m), (20, 40, 90))
    ImageDraw.Draw(modulo).rectangle([m - 6, m - 6, m + W + 5, m + H + 5], fill=(0, 0, 0))
    modulo.paste(painel, (m, m))
    os.makedirs(SAIDA, exist_ok=True)
    modulo.save(os.path.join(SAIDA, arquivo))
    print("PNG:", os.path.normpath(os.path.join(SAIDA, arquivo)))


if __name__ == "__main__":
    tela(RESUMO, "oled_resumo.png")
    tela(MANUTENCAO, "oled_manutencao.png")

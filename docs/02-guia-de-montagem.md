# 02 — Guia de montagem

Monte com a placa **desligada da USB**. Siga o esquemático `Esquemático/deep_sleep_logger.asc` ([imagem](prints/esquematico.png)) bloco a bloco.

## Lista de peças

| Qtd | Peça | Referência no esquemático | Observação |
|:---:|---|---|---|
| 1 | ESP32 DevKit (WROOM-32) | XU1 | Para bateria, ver [03 — Consumo](03-hardware-e-esquematico.md#consumo-de-energia) |
| 1 | LDR GL5528 | R_LDR | ~1 kΩ no claro, ~1 MΩ no escuro |
| 1 | Resistor 10 kΩ | R4 | Divisor do LDR |
| 1 | Potenciômetro 10 kΩ linear | RV1 (RV1_A + RV1_B) | Cursor = pino do meio |
| 1 | Push button | SW1 | Wake e modo manutenção |
| 1 | Resistor 10 kΩ | R3 | Pull-up do botão |
| 1 | OLED SSD1306 128×64 I2C | XU2 | Endereço `0x3C` |
| — | Protoboard, jumpers, cabo USB | — | — |
| *opc.* | Bateria 18650 + LDO de baixo Iq (HT7333/MCP1700) | — | Para rodar fora da tomada |
| *opc.* | Multímetro | — | Medir o consumo (mA e µA) |

## Passo a passo

1. **Botão (MOD 2):** um terminal no **GPIO4**, o outro no **GND**. Ligue o **R3 10 kΩ** do GPIO4 ao **3V3**.
2. **LDR (MOD 3):** uma perna no **GPIO26**, a outra numa fileira livre da protoboard (esse é o "nó LDR"). Ligue o **R4 10 kΩ** do nó LDR ao **GND**.
3. **Jumper** do nó LDR ao **GPIO34**.
4. **Potenciômetro (MOD 3):** pontas no **GPIO26** e no **GND**, cursor (pino do meio) no **GPIO35**.
5. **OLED (MOD 5):** VCC no **3V3**, GND no **GND**, SDA no **GPIO21**, SCL no **GPIO22**.
6. **Alimentação (MOD 1):** cabo USB no ESP32 para gravar. Depois, se quiser, bateria no VIN através de um regulador.

## Tabela de ligações

| ESP32 | Componente |
|---|---|
| GPIO4 | Botão (outro lado no GND) + R3 10k ao 3V3 |
| GPIO26 | Uma perna do LDR + uma ponta do pot (alimentação dos sensores) |
| GPIO34 | Nó LDR (entre LDR e R4) |
| GPIO35 | Cursor do pot |
| GPIO21 | SDA da OLED |
| GPIO22 | SCL da OLED |
| 3V3 | VCC da OLED, R3 |
| GND | R4, outra ponta do pot, botão, GND da OLED |

## Checklist antes de ligar

- [ ] O LDR e o pot estão no **GPIO26**, não no 3V3 (senão gastam ~0,5 mA o tempo todo)
- [ ] Nenhum fio no GPIO0, 2, 12 ou 15 (pinos de boot)
- [ ] OLED no **3V3** (não no 5 V)
- [ ] R3 10 kΩ entre GPIO4 e 3V3 (o botão precisa dele para acordar a placa do deep sleep)
- [ ] `secrets.h` criado e preenchido (ver [05](05-build-e-ambiente.md))

## Primeiro teste

Abra o monitor serial (115200). Devem aparecer `Boot #1 causa=energizou`, a leitura (`Leitura LDR=...mV POT=...mV`), `POST 1 leituras ... HTTP 302 ok` e `Dormindo ... s`. Confira a linha na planilha e toque no botão para ver o resumo na OLED.

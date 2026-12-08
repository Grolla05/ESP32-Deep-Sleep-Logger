#pragma once
// Estimativa de consumo médio e autonomia em bateria.
// C++ puro: usado nos testes e para gerar a tabela do README. O firmware não
// depende disto, mas os números da documentação saem daqui (e são testados).
#include <stdint.h>

struct PerfilConsumo {
  double   sonoUa;      // corrente em deep sleep (µA) — módulo nu ~10-15 µA; DevKit ~mA
  double   leituraMa;   // corrente média acordado lendo sensores (mA)
  double   leituraS;    // duração de um ciclo só de leitura (s)
  double   envioMa;     // corrente média com Wi-Fi ligado (mA)
  double   envioS;      // tempo extra para conectar + POST (s)
  uint32_t intervaloS;  // período do ciclo (s), ex. 300
  uint16_t loteN;       // envia a cada N ciclos
};

// Carga (mA·s) gasta em uma janela de N ciclos (um envio).
double cargaJanelaMaS(const PerfilConsumo& p);
// Corrente média (mA) ao longo do tempo.
double correnteMediaMa(const PerfilConsumo& p);
// Horas até esgotar a capacidade (mAh). Ignora autodescarga e corte do regulador.
double autonomiaHoras(double capacidadeMah, double correnteMediaMa);

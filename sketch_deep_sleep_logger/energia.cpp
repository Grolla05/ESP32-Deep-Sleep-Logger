#include "energia.h"

double cargaJanelaMaS(const PerfilConsumo& p) {
  uint16_t n = p.loteN ? p.loteN : 1;
  double janelaS   = (double)n * (double)p.intervaloS;
  double acordadoS = (double)n * p.leituraS + p.envioS;
  double dormindoS = janelaS > acordadoS ? janelaS - acordadoS : 0.0;
  return (double)n * p.leituraMa * p.leituraS  // leituras
         + p.envioMa * p.envioS                // um envio por janela
         + dormindoS * p.sonoUa / 1000.0;      // resto do tempo dormindo
}

double correnteMediaMa(const PerfilConsumo& p) {
  uint16_t n = p.loteN ? p.loteN : 1;
  double janelaS = (double)n * (double)p.intervaloS;
  if (janelaS <= 0.0) return 0.0;
  return cargaJanelaMaS(p) / janelaS;
}

double autonomiaHoras(double capacidadeMah, double correnteMediaMa) {
  if (correnteMediaMa <= 0.0) return 0.0;
  return capacidadeMah / correnteMediaMa;
}

# Documentação do Data Logger com Deep Sleep

Bem-vindo à documentação completa do **Data Logger com Deep Sleep**, um ESP32 que lê um LDR e um potenciômetro a cada 5 minutos, guarda as leituras na memória RTC enquanto dorme e envia tudo em lote pela rede. Ela foi escrita em **módulos**: cada arquivo trata de um assunto e pode ser lido sozinho, mas a ordem numérica conta a história do projeto do começo ao fim.

A documentação foi pensada para **qualquer leitor**, inclusive quem nunca montou um circuito. Sempre que um termo técnico aparece pela primeira vez, ele é explicado em linguagem do dia a dia.

> **Fonte da verdade:** o código em `sketch_deep_sleep_logger/`, os testes em `tests/` e o esquemático em `Esquemático/`. Se algo aqui divergir deles, eles valem, e esta documentação deve ser corrigida.

---

## Por onde começar

A Tabela 1 sugere trilhas de leitura conforme o seu objetivo.

**Tabela 1 — Trilhas de leitura**

| Quem é você | O que quer | Leia, nesta ordem |
| --- | --- | --- |
| Maker / quem vai montar | Montar, gravar e usar o logger | [01](01-visao-geral.md) → [02](02-guia-de-montagem.md) → [05](05-build-e-ambiente.md) → [07](07-solucao-de-problemas.md) |
| Quem quer rodar em bateria | Entender e medir o consumo | [01](01-visao-geral.md) → [03](03-hardware-e-esquematico.md) |
| Desenvolvedor | Alterar o firmware e os testes | [04](04-arquitetura.md) → [05](05-build-e-ambiente.md) → [06](06-testes.md) → [09](09-contribuindo.md) |

---

## Mapa dos módulos

| # | Módulo | Do que trata |
| --- | --- | --- |
| 01 | [Visão geral](01-visao-geral.md) | Objetivo, ciclo de vida do deep sleep e fluxo de dados |
| 02 | [Guia de montagem](02-guia-de-montagem.md) | Lista de peças, passo a passo na protoboard, tabela de ligações e checklist |
| 03 | [Hardware e esquemático](03-hardware-e-esquematico.md) | Cada bloco do esquemático, cálculos, simulação no LTspice e **consumo de energia** |
| 04 | [Arquitetura do firmware](04-arquitetura.md) | Módulos puros × `.ino`, modos de wake, lote RTC, envio, Wi-Fi rápido, formato do JSON |
| 05 | [Build e ambiente](05-build-e-ambiente.md) | Arduino IDE, core, bibliotecas, `secrets.h`, receptor no Google Sheets, upload e OTA |
| 06 | [Testes](06-testes.md) | O que é testado, como rodar, CI e como adicionar testes |
| 07 | [Solução de problemas](07-solucao-de-problemas.md) | Sintoma → causa → solução |
| 09 | [Como contribuir](09-contribuindo.md) | Branches, pull requests e checklist |

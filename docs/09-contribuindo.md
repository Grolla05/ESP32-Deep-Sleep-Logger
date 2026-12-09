# 09 — Como contribuir

## Fluxo

1. Crie uma branch a partir da `main`: `feat/...`, `fix/...`, `docs/...` ou `hardware/...`.
2. Faça a mudança com testes: lógica nova vai para `.h/.cpp` puros com teste em `tests/`.
3. Rode `mingw32-make -C tests` (ou `make -C tests`) até ficar verde.
4. Abra um pull request; o template (`.github/PULL_REQUEST_TEMPLATE.md`) já traz o checklist.
5. O CI precisa passar (testes + compilação do firmware) antes do merge.

## Checklist do pull request

- [ ] `make -C tests` passa
- [ ] O sketch compila (CI verde)
- [ ] Testado na placa real (descreva como)
- [ ] Esquemático `.asc` atualizado se o hardware mudou, e `docs/prints/esquematico.png` gerado de novo com `python tools/asc_render.py "Esquemático/deep_sleep_logger.asc" -o docs/prints/esquematico.png`
- [ ] Telas da OLED mudaram → atualize `tools/mock_telas.py` e rode `python tools/mock_telas.py`
- [ ] README e `docs/` atualizados
- [ ] Nota do projeto no Obsidian atualizada
- [ ] `secrets.h` **não** versionado
- [ ] Fotos em `circuit_images/`, se aplicável

## Estilo

* Código e comentários em pt-BR, como o resto do projeto.
* Nada de `delay()` com a rede em uso fora do ciclo linear do `setup()`.
* Texto do `.asc` em ASCII (o LTspice exibe acentos errado).

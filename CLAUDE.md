# quadra

City builder original na **Unreal Engine 5.8** (C++), criado em 29/10/2026.
Nada de nome, asset, UI ou marca de outro jogo do gênero.

## Estado

Versão 0.1.0: só o plano (`docs/DESIGN.md` e `docs/ROADMAP.md`), esperando a
aprovação dele. Nenhum código ainda.

## Regras do projeto (pedidas por ele)

- **Fluxo por marco:** cada marco do `docs/ROADMAP.md` é uma tarefa. Não
  adiantar feature de marco futuro. No fim de cada marco: compilar sem erro e
  sem warning novo, rodar os testes de automação, entregar um roteiro curto de
  teste manual no editor e **parar até ele confirmar que funcionou**.
- **C++ em tudo.** Blueprint só no mínimo inevitável (subclasse vazia para
  apontar asset). Asset necessário é gerado por script Python do editor, nunca
  editado à mão.
- **Data-driven:** número de jogo vem dos JSON em `Data/`. Nada de número
  mágico no código.
- **Simulação separada da apresentação:** o módulo `QuadraSim` não depende de
  `Engine` e roda nos testes sem renderizar.
- **Passo fixo** independente do framerate, com pausa, 1x, 2x e 4x.
- **Instâncias** (ISM/HISM) para prédios, árvores e props; veículos e
  pedestres **nunca** um Actor por agente (sistema próprio em SoA, justificado
  no `DESIGN.md`, seção 8).
- **Arte placeholder** (malhas básicas da engine, cor sólida) enquanto os
  sistemas são feitos.
- Ferramentas de verificação (log, comandos `quadra.*`, overlay, despejo de
  estado, Automation Spec) crescem junto com cada sistema.

## Herdado do `cata-orbes`

Smart App Control barrando a DLL (checar e recompilar com outro carimbo),
`Fab` e `AndroidFileServer` desligados no `.uproject`, sem `.exe` empacotado,
teste visual só escondido (`-RenderOffscreen -ForceRes`). Detalhes no
`cata-orbes/CLAUDE.md`.

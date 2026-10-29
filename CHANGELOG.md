# Changelog

## 1.0.0 (29/10/2026)

**Novo**
- Primeira versão que abre: mapa plano de 8 x 8 km com grade de 8 m, sol e céu.
- Câmera de cima: anda com teclado e com o mouse na borda, gira com Q/E ou com o botão do meio, zoom pela roda com limites; a inclinação acompanha o zoom.
- Tempo da cidade em passo fixo, com pausa, 1x, 2x e 4x (botões no canto e teclas espaço, = e -).
- Painéis no topo (dinheiro, população, data, velocidade) e barra de ferramentas embaixo, presos nos cantos: funcionam no ultrawide e no monitor em pé.
- Ferramentas selecionar, estrada, zona e demolir (teclas 1 a 4). Por enquanto elas só trocam de modo e mostram a célula sob o mouse; estrada e demolir chegam no M1, zona no M2.
- Painel de números da simulação no F3 e comandos de console `quadra.*` (dinheiro, velocidade, estado, salvar, carregar, recarregar dados).
- Salvar e carregar a partida (por enquanto, data, velocidade e dinheiro).
- Tudo que é número de jogo fica nos arquivos de `Data/`, e erro de digitação neles aparece na tela dizendo o arquivo e o campo.

## 0.1.0 (29/10/2026)

**Novo**
- Plano do jogo: design técnico (`docs/DESIGN.md`) e marcos de M0 a M7 (`docs/ROADMAP.md`), esperando aprovação. Ainda não tem nada jogável.

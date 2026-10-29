# Changelog

## 1.1.0 (29/10/2026)

**Novo**
- Estradas (tecla 2): clique e arraste para desenhar, ou clique no começo e no fim, e a próxima continua de onde a anterior parou. Antes de confirmar aparece a estrada fantasma em azul, com comprimento e custo, ou em vermelho, com o motivo da recusa.
- Dois tipos, rua e avenida (tecla R troca), e curvas (tecla C: clique no começo, no ponto para onde a curva puxa e no fim).
- Cruzamentos automáticos: estrada que cruza ou encosta em outra corta as duas e cria o cruzamento, com o asfalto fechando a esquina. A ponta encaixa em cruzamento ou estrada perto do mouse, e o resto encaixa na grade.
- Regras que recusam com motivo: ângulo fechado demais, trecho curto ou longo demais, cruzamento colado em outro, estrada passando por cima ou colada em outra, falta de dinheiro.
- Demolir (tecla 4): a estrada sob o mouse fica vermelha e mostra quanto volta para o caixa (metade do custo); segurando e arrastando, demole várias. Duas retas iguais que ficam alinhadas viram uma só.
- Selecionar mostra o tipo e o comprimento da estrada sob o mouse.
- Comandos de console `quadra.Estrada`, `quadra.Demolir`, `quadra.ValidarGrafo` e `quadra.DesenharGrafo`, e o painel do F3 mostra nós, trechos e quilômetros de estrada.

**Mudou**
- Botão direito e Esc primeiro cancelam a estrada pela metade; só sem nada pela metade voltam para Selecionar.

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

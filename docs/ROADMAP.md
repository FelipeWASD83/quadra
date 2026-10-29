# Quadra: roadmap

Marcos do jogo, cada um uma tarefa. O porquê das decisões está no `DESIGN.md`.

## Como cada marco fecha

Todo marco termina com, nesta ordem:

1. `Ferramentas\compilar.ps1`: compila **sem erro e sem warning novo** (contra
   `Ferramentas\warnings-base.txt`).
2. `Ferramentas\testar.ps1`: todos os testes de automação passando, com o
   número de testes no relatório.
3. Foto escondida e fps medido em 3440 x 1440 quando o marco muda o que aparece
   na tela (mínimo 60 fps, mediana).
4. Roteiro curto de teste manual para ele: o que fazer no editor e o que deve
   aparecer.
5. Versão, `CHANGELOG.md`, commit, backup e mapa da raiz, como as regras da
   pasta mandam.
6. **Parar** até ele confirmar que funcionou. O marco seguinte não começa antes.

Nada de um marco futuro entra antes da hora. Dívida técnica que aparecer vai
para a seção "Dívida técnica" no fim deste arquivo, com o marco de origem.

Versões: o M0 fecha em `1.0.0` (primeira entrega que roda); cada marco seguinte
é uma subida de Y (`1.1.0`, `1.2.0`...), salvo mudança grande.

---

## M0: Base

**Projeto e ferramentas**
- [ ] `Quadra.uproject` com módulos `QuadraSim` (sem `Engine`) e `Quadra`;
      `Fab` e `AndroidFileServer` desligados; Python do editor só no editor.
- [ ] `Config/` com mapa padrão, game mode, Lumen desligado.
- [ ] `Ferramentas\criar_conteudo.py`: gera `M_Solido`, `M_Chao` e o mapa vazio.
- [ ] `Ferramentas\checar_dll.py` e o laço de recompilar com outro carimbo
      (copiado do `cata-orbes`).
- [ ] `preparar.ps1` (gera conteúdo e compila), `jogar.bat`,
      `Ferramentas\compilar.ps1`, `testar.ps1`, `fotografar.ps1`.
- [ ] Categoria de log `LogCity` e a infraestrutura de comandos `quadra.*`.

**Dados**
- [ ] Carregador de JSON com validação e erro legível; `Data/geral.json`.
- [ ] `quadra.RecarregarDados`.

**Simulação**
- [ ] `FCitySimulation`, `FCityClock` (passo fixo, calendário, velocidades),
      dinheiro, fila de comandos com `Validate`/`Apply`.
- [ ] `UQuadraCitySubsystem` com acumulador, limite de passos por quadro e
      aviso de atraso.

**Apresentação**
- [ ] Câmera RTS: pan por teclado e borda, rotação, zoom com limites,
      inclinação acompanhando o zoom.
- [ ] Entrada criada em C++ a partir do mapa de teclas no JSON.
- [ ] Chão de 8 x 8 km com grade de 8 m visível.
- [ ] HUD em Slate: dinheiro, população (zero por enquanto), data,
      velocidade com botões. Ancorado nos cantos; conferido em 3440 x 1440 e
      em 1080 x 1920.
- [ ] Sistema de ferramentas: troca entre estrada, zona, demolir e selecionar,
      com a ferramenta ativa na tela. No M0 elas só existem como modo (cursor e
      nome); o que cada uma faz chega no marco dela.
- [ ] Overlay de debug (F3): passos/s, tempo de simulação por quadro, data,
      velocidade, dinheiro, fila de comandos.

**Save**
- [ ] Formato com cabeçalho, versão e seções; salva e carrega relógio e
      dinheiro; `quadra.Salvar`, `quadra.Carregar`.

**Testes**
- `Quadra.Sim.Clock`: passos por segundo em cada velocidade, pausa não anda,
  virada de dia, limite de passos por quadro.
- `Quadra.Sim.Data`: JSON válido carrega; campo faltando, faixa errada e id
  repetido são recusados com mensagem.
- `Quadra.Sim.Commands`: comando aplicado no passo seguinte; `Validate` não
  altera estado.
- `Quadra.Sim.Save`: ida e volta dá o mesmo estado; versão desconhecida é
  recusada sem quebrar.
- `Quadra.Sim.Determinism`: mesma semente e comandos, mesmo estado depois de
  N passos.

**Fps:** medir sombra VSM contra cascata e ficar com a que segura 60.

---

## M1: Estradas

**Grafo**
- [ ] `FRoadGraph`: nós, arestas, ids com geração, hash espacial.
- [ ] `Data/estradas.json`: tipos com largura, faixas, velocidade, custo por
      metro, manutenção (a manutenção só é cobrada no M3).
- [ ] Construir: encaixe em nó, encaixe em aresta, arredondamento por célula,
      ângulo mínimo, comprimento mínimo, recusa de sobreposição paralela.
- [ ] Interseção automática quando cruza ou encosta (divide arestas, cria nó).
- [ ] Demolir: remove aresta, funde nó de grau 2 com mesmo tipo, apaga nó
      solto, devolve parte do custo (fração no JSON).
- [ ] `ValidateGraph()` com as invariantes do `DESIGN.md`; `LogRoads`.

**Ferramenta**
- [ ] Clicar e arrastar com preview (fantasma da estrada, verde ou vermelho),
      custo e motivo de recusa antes de confirmar, usando o `Validate`.
- [ ] Demolir com destaque do trecho sob o mouse.

**Apresentação**
- [ ] Malha gerada ao longo da aresta, faixa central, cruzamento como
      polígono; pedaços de 256 m reconstruídos só quando sujos.

**Comandos:** `quadra.Estrada`, `quadra.ValidarGrafo`, `quadra.DesenharGrafo`.

**Testes** (`Quadra.Sim.Roads`): reta simples; cruzamento em X cria um nó e
quatro arestas; T encosta no meio; encaixe em nó; ângulo e comprimento mínimos
recusados; sobreposição recusada; demolir o meio de uma reta; demolir o último
trecho apaga os nós; custo bate com o JSON; `ValidateGraph` limpo depois de
1.000 operações aleatórias com semente fixa.

**Fim do marco, só se o reto estiver sólido:** curva por Bézier quadrática
(ponto de controle no arrasto), interseção curva x reta e curva x curva por
polilinha, malha seguindo a curva, testes de curva.

---

## M2: Zoneamento

- [ ] `FZoneGrid`: faixas de células dos dois lados de cada aresta, até 4 de
      profundidade; sobreposição entre faixas resolvida (primeira fica).
- [ ] Faixas acompanham o grafo: criar, dividir e demolir estrada recalculam
      as células afetadas, preservando a zona pintada que continua válida.
- [ ] `Data/zonas.json` (residencial, comercial, industrial; cores).
- [ ] Ferramenta de pintura (retângulo arrastado) e de apagar zona; células
      desenhadas em ISM com cor por zona.
- [ ] `FBuildingSet` e `Data/predios.json`: prédios de nível 1 com tamanho em
      células e capacidade.
- [ ] Crescimento: prédio surge em células da mesma faixa, com frente para a
      estrada, conforme uma demanda **provisória** por zona (número fixo do
      JSON; a demanda de verdade é do M3).
- [ ] Prédio perde acesso quando a estrada da frente é demolida: some (o
      abandono com prazo é do M4).
- [ ] Prédios em ISM (caixas com altura e cor por tipo); `LogZoning`.

**Comandos:** `quadra.Zona`, `quadra.CrescerPredios`.

**Testes** (`Quadra.Sim.Zoning`): faixa com profundidade certa; cruzamento não
gera célula dupla; pintar e apagar; prédio só em zona certa e com acesso;
demolir a estrada remove o prédio; crescimento determinístico com semente.

---

## M3: População e economia

- [ ] `FPopulation` agregada: moradores por prédio residencial, vagas por
      comercial e industrial, emprego casado de forma global.
- [ ] Demanda R, C e I com fórmulas e coeficientes em `Data/economia.json`;
      substitui a demanda provisória do M2.
- [ ] Indicador RCI no HUD; população de verdade no HUD.
- [ ] Impostos por tipo de zona (ajustáveis no painel de orçamento),
      manutenção de estradas e de prédios, fechamento mensal; `LogEconomy`.
- [ ] Painel de orçamento simples (receitas, despesas, saldo do mês).
- [ ] Falência: dinheiro negativo bloqueia construção; negativo por N meses
      encerra a partida com aviso.

**Comandos:** `quadra.Cidadaos`, `quadra.AvancarDias`.

**Testes** (`Quadra.Sim.Economy`, `Quadra.Sim.Demand`): moradia e emprego
somam certo; desemprego alto puxa demanda C/I e derruba R (e o contrário);
imposto e manutenção batem no mês; falência no prazo certo e não antes;
imposto zero e imposto máximo não geram número absurdo.

---

## M4: Utilidades e serviços

- [ ] `Data/utilidades.json`: usina e estação de água com capacidade e custo.
- [ ] `FUtilityNetwork`: atendimento pelo componente conexo do grafo, do mais
      perto para o mais longe, até a capacidade.
- [ ] `Data/servicos.json`: polícia, bombeiro, saúde e coleta de lixo com raio
      e capacidade; `FServiceCoverage`.
- [ ] Ferramenta de colocar prédio de serviço (com frente para estrada).
- [ ] Abandono: sem energia ou água por N dias, abandonado; abandonado por M
      dias, some. Visual de abandonado (cor apagada).
- [ ] Ícone ou cor no prédio sem energia ou sem água; `LogServices`.

**Comandos:** `quadra.Cobertura`.

**Testes** (`Quadra.Sim.Utilities`, `Quadra.Sim.Services`): ilha de estrada
sem usina fica sem energia; capacidade acaba do mais longe para o mais perto;
religar devolve o serviço; abandono no prazo; raio de serviço cobre e não
cobre na borda certa; capacidade de serviço respeitada.

---

## M5: Tráfego

- [ ] `Data/trafego.json`: veículos por viagem, aceleração, distância mínima,
      vazão de cruzamento, escala de viagens.
- [ ] Geração de viagens casa-trabalho e casa-comércio a partir da população.
- [ ] `FTrafficSystem` em SoA: movimento ao longo da aresta, seguimento,
      filas por aresta e sentido.
- [ ] A\* no grafo com custo por tempo e congestionamento; cache de rotas
      invalidado pela versão do grafo; rota refeita quando a estrada some.
- [ ] Interseção com prioridade por hierarquia e ordem de chegada, vazão por
      passo.
- [ ] Congestionamento afeta a simulação: viagem lenta demais reduz emprego
      efetivo e clientes do comércio.
- [ ] Veículos em ISM com interpolação; `LogTraffic`.
- [ ] Medir: centenas de veículos é o pedido; a meta que eu persigo é 2.000
      com 60 fps em 3440 x 1440 e passo de até 2 ms.

**Comandos:** `quadra.Veiculos`, `quadra.Rota`.

**Testes** (`Quadra.Sim.Pathfinding`, `Quadra.Sim.Traffic`): A\* acha o
caminho mais curto em grade conhecida; sem caminho devolve falha; desvio de
estrada congestionada; cache invalidado depois de demolir; dois veículos não
se atravessam na mesma faixa; cruzamento não deixa passar mais que a vazão;
nada trava para sempre num cruzamento de quatro vias cheio (teste de
impasse); determinismo com 1.000 veículos.

---

## M6: Progressão e informação

- [ ] `Data/progressao.json`: marcos de população que liberam serviços e tipos
      de estrada; HUD mostra o próximo marco; ferramenta esconde o bloqueado.
- [ ] Grades de 64 m: valor do terreno e poluição (industrial emite, espalha
      e decai).
- [ ] Overlays por textura dinâmica no chão: valor do terreno, poluição,
      cobertura de cada serviço, tráfego (cor da estrada por ocupação).
- [ ] Níveis de prédio: sobe quando valor do terreno e serviços passam do
      limite por N dias, cai quando perde; `predios.json` ganha os níveis 2+.

**Comandos:** `quadra.Overlay <mapa>`, `quadra.Populacao`.

**Testes** (`Quadra.Sim.Progression`, `Quadra.Sim.LandValue`): marco libera
exatamente no limite; poluição espalha e decai como a fórmula; valor sobe com
serviço e cai com poluição; prédio sobe e desce de nível nos prazos.

---

## M7: Fechamento

- [ ] Save e load completo (todos os sistemas, migração de versão, teste de
      ida e volta de uma cidade grande gerada por cenário).
- [ ] Menu principal (novo jogo, carregar, configurações, sair) e menu de
      pausa. Direção visual do HUD e dos menus decidida aqui.
- [ ] Configurações: resolução, qualidade, volume, velocidade de câmera,
      teclas; gravadas em arquivo.
- [ ] Passada de otimização com números antes e depois (cidade de teste
      grande, 3440 x 1440).
- [ ] Limpeza da dívida técnica abaixo.

---

## Dívida técnica

Anotada conforme os marcos andam. Cada item: marco de origem, o que é, por que
ficou.

(vazio)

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

Feito em 29/10/2026 (versão 1.0.0), esperando o teste manual dele. 43 testes
de automação passando, compilação limpa sem warning, fps medido escondido.

**Projeto e ferramentas**
- [x] `Quadra.uproject` com módulos `QuadraSim` (sem `Engine`) e `Quadra`;
      `Fab` e `AndroidFileServer` desligados; Python do editor só no editor.
- [x] `Config/` com mapa padrão, game mode, Lumen desligado.
- [x] `Ferramentas\criar_conteudo.py`: gera `M_Solido`, `M_Chao` e o mapa vazio.
- [x] `Ferramentas\checar_dll.py` e o laço de recompilar com outro carimbo
      (copiado do `cata-orbes`).
- [x] `preparar.ps1` (gera conteúdo e compila), `jogar.bat`,
      `Ferramentas\compilar.ps1`, `testar.ps1`, `fotografar.ps1`.
- [x] Categoria de log `LogCity` e a infraestrutura de comandos `quadra.*`.

**Dados**
- [x] Carregador de JSON com validação e erro legível; `Data/geral.json`.
- [x] `quadra.RecarregarDados`.

**Simulação**
- [x] `FCitySimulation`, `FCityClock` (passo fixo, calendário, velocidades),
      dinheiro, fila de comandos com `Validate`/`Apply`.
- [x] `UQuadraCitySubsystem` com acumulador, limite de passos por quadro e
      aviso de atraso.

**Apresentação**
- [x] Câmera RTS: pan por teclado e borda, rotação, zoom com limites,
      inclinação acompanhando o zoom.
- [x] Entrada criada em C++ a partir do mapa de teclas no JSON.
- [x] Chão de 8 x 8 km com grade de 8 m visível.
- [x] HUD em Slate: dinheiro, população (zero por enquanto), data,
      velocidade com botões. Ancorado nos cantos; conferido em 3440 x 1440 e
      em 1080 x 1920.
- [x] Sistema de ferramentas: troca entre estrada, zona, demolir e selecionar,
      com a ferramenta ativa na tela. No M0 elas só existem como modo (cursor e
      nome); o que cada uma faz chega no marco dela.
- [x] Overlay de debug (F3): passos/s, tempo de simulação por quadro, data,
      velocidade, dinheiro, fila de comandos.

**Save**
- [x] Formato com cabeçalho, versão e seções; salva e carrega relógio e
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

**Fps (medido escondido, 3440 x 1440, Wallpaper Engine aberto):** média de 101 a
124 fps, GPU em 8,7 ms; com VSM desligado, 8,0 ms. VSM ficou. Em 1080 x 1920,
183 fps.

---

## M1: Estradas

Feito em 29/10/2026 (versão 1.1.0), com curvas. Ele mandou seguir para o M1
sem testar o M0 antes; o teste manual dos dois fica pendente. 71 testes de
automação passando, compilação limpa sem warning, fotos e fps medidos
escondidos.

**Grafo**
- [x] `FRoadGraph`: nós, arestas, ids com geração, hash espacial.
- [x] `Data/estradas.json`: tipos com largura, faixas, velocidade, custo por
      metro, manutenção (a manutenção só é cobrada no M3).
- [x] Construir: encaixe em nó, encaixe em aresta, arredondamento por célula,
      ângulo mínimo, comprimento mínimo, recusa de sobreposição paralela.
- [x] Interseção automática quando cruza ou encosta (divide arestas, cria nó).
- [x] Demolir: remove aresta, funde nó de grau 2 com mesmo tipo, apaga nó
      solto, devolve parte do custo (fração no JSON).
- [x] `ValidateGraph()` com as invariantes do `DESIGN.md`; `LogRoads`.

**Ferramenta**
- [x] Clicar e arrastar (ou clicar no começo e no fim, em cadeia) com preview
      (fantasma da estrada, azul ou vermelho),
      custo e motivo de recusa antes de confirmar, usando o `Validate`.
- [x] Demolir com destaque do trecho sob o mouse.

**Apresentação**
- [x] Malha gerada ao longo da aresta, faixa central, cruzamento como
      polígono; pedaços de 256 m reconstruídos só quando sujos.

**Comandos:** `quadra.Estrada`, `quadra.Demolir`, `quadra.ValidarGrafo`, `quadra.DesenharGrafo`.

**Testes** (`Quadra.Sim.Roads`): reta simples; cruzamento em X cria um nó e
quatro arestas; T encosta no meio; encaixe em nó; ângulo e comprimento mínimos
recusados; sobreposição recusada; demolir o meio de uma reta; demolir o último
trecho apaga os nós; custo bate com o JSON; `ValidateGraph` limpo depois de
1.000 operações aleatórias com semente fixa.

**Fim do marco, só se o reto estiver sólido (feito):** curva por Bézier quadrática
(três cliques: começo, ponto da curva, fim; tecla C), interseção curva x reta e curva x curva por
polilinha, malha seguindo a curva, testes de curva.

---

**Medido no fim do M1:** pedaço de malha refeito em até 0,18 ms (meta 1 ms);
grade de 441 cruzamentos e 840 trechos a 108 fps de média em 3440 x 1440, GPU
em 8,7 ms, pior 1% dos quadros em 10,7 ms.

## M2: Zoneamento

Feito em 29/10/2026 (versão 1.2.0). Ele rodou o M0 e o M1 ("funcionou, mas
precisa de muito acabamento") e mandou seguir. 83 testes de automação
passando, compilação limpa sem warning, fotos e fps medidos escondidos.

- [x] `FZoneGrid`: faixas de células dos dois lados de cada aresta, até 4 de
      profundidade; sobreposição entre faixas resolvida (primeira fica).
- [x] Faixas acompanham o grafo: criar, dividir e demolir estrada recalculam
      as células afetadas, preservando a zona pintada que continua válida.
- [x] `Data/zonas.json` (residencial, comercial, industrial); cores das
      células e dos prédios no `visual.json`.
- [x] Ferramenta de pintura (retângulo arrastado) e de apagar zona; células
      desenhadas em ISM com cor por zona.
- [x] `FBuildingSet` e `Data/predios.json`: prédios de nível 1 com tamanho em
      células e capacidade.
- [x] Crescimento: prédio surge em células da mesma faixa, com frente para a
      estrada, conforme uma demanda **provisória** por zona (número fixo do
      JSON; a demanda de verdade é do M3).
- [x] Prédio perde acesso quando a estrada da frente é demolida: some (o
      abandono com prazo é do M4).
- [x] Prédios em ISM (caixas com a altura do tipo e a cor da zona, cada um um
      pouco mais claro ou escuro); `LogZoning`.

**Comandos:** `quadra.Zona`, `quadra.CrescerPredios`; `quadra.ValidarGrafo` passou a
conferir zonas e prédios também. Roteiro de fotos `-QuadraTeste=zonas`.

**Testes** (`Quadra.Sim.Zoning`): faixa com profundidade certa; cruzamento não
gera célula dupla; pintar e apagar; prédio só em zona certa e com acesso;
demolir a estrada remove o prédio; crescimento determinístico com semente;
mais: curva com faixa, estrada nova cruzando preserva zona e prédios longe do
cruzamento, mudar a zona derruba o prédio, virada do dia cresce pela demanda
provisória, 300 operações aleatórias com tudo validado.

---

**Medido no fim do M2:** grade de 441 cruzamentos zoneada inteira, 31.232
células e 4.845 prédios: 70 fps de média em 3440 x 1440, GPU em 14 ms, pior 1%
em 17 ms. A GPU já estava 47% ocupada por outro programa antes da medição
(jogo aberto), então o número real deve ser maior; refazer com o PC livre.
Pedaço de zona refeito em até 0,42 ms.

## M3: População e economia

Feito em 29/10/2026 (versão 1.3.0). Ele testou o M2 ("funcionou") e mandou
seguir. 97 testes de automação passando, compilação limpa sem warning, fotos
escondidas. Medição de fps não refeita: a GPU estava 58% ocupada por outro
programa (ver dívida técnica).

- [x] `FPopulation` agregada: moradores por prédio residencial, vagas por
      comercial e industrial, emprego casado de forma global.
- [x] Demanda R, C e I com fórmulas e coeficientes em `Data/economia.json`;
      substitui a demanda provisória do M2.
- [x] Indicador RCI no HUD; população de verdade no HUD.
- [x] Impostos por tipo de zona (ajustáveis no painel de orçamento),
      manutenção de estradas e de prédios, fechamento mensal; `LogEconomy`.
- [x] Painel de orçamento simples (receitas, despesas, saldo do mês).
- [x] Falência: dinheiro negativo bloqueia construção; negativo por N meses
      encerra a partida com aviso.

**Comandos:** `quadra.Cidadaos`, `quadra.AvancarDias`, `quadra.Imposto`. Painel de
orçamento na tecla B. Roteiro de fotos `-QuadraTeste=economia`.

**Testes** (`Quadra.Sim.Economy`, `Quadra.Sim.Demand`): moradia e emprego
somam certo; desemprego alto puxa demanda C/I e derruba R (e o contrário);
imposto e manutenção batem no mês; falência no prazo certo e não antes;
imposto zero e imposto máximo não geram número absurdo; mais: casas enchem aos
poucos, dinheiro negativo bloqueia construção, sair do vermelho zera a
contagem, carregar save depois da falência volta a partida, crescimento segue
a demanda.

---

**Balanço provisório (medido com `quadra.AvancarDias 90` no roteiro):** bairro
de 2,9 km de estrada chega a 1.151 moradores e 633 empregos; o mês fecha com
receita de 11,7 mil e despesa de 1,8 mil. Ainda folgado de propósito: o M4
traz a manutenção dos serviços e é aí que o balanço aperta.

## M4: Utilidades e serviços

Feito em 29/10/2026 (versão 1.4.0). Ele testou o M3 ("tá tudo funcionando"),
pediu imposto negativo e de até 99% (1.3.1) e mandou seguir. 110 testes de
automação passando, compilação limpa sem warning, fotos escondidas. Fps não
medido de novo: o M4 não desenha nada pesado a mais (os prédios públicos são
as mesmas caixas instanciadas) e o Wallpaper Engine estava usando a GPU.

- [x] `Data/utilidades.json`: usina e estação de água com capacidade, custo,
      manutenção, consumo por domicílio e por vaga e os prazos de abandono.
- [x] Rede de energia e água (`FCityServices`): atendimento pelo componente
      conexo do grafo, do mais perto (distância pela estrada, Dijkstra a partir
      de cada usina) para o mais longe, até a capacidade. Prédio novo só cresce
      onde a rede da rua tem energia e água sobrando (o crescimento forçado do
      console ignora isso, de propósito, para testar).
- [x] `Data/servicos.json`: polícia, bombeiro, saúde e coleta de lixo com raio
      e capacidade, cobertura do mais perto para o mais longe (no mesmo
      `FCityServices`; separar em duas classes não ganhava nada).
- [x] Ferramenta Serviços (tecla 5) com frente para a estrada, prévia da área
      e do raio; demolir pega prédio público com reembolso.
- [x] Abandono: sem energia ou água por N dias, abandonado; abandonado por M
      dias, some. Visual de abandonado (cinza-escuro).
- [x] Cor no prédio sem energia (laranja) ou sem água (azul); `LogServices`.

**Comandos:** `quadra.Servico`, `quadra.Cobertura`; `quadra.Demolir` pega
prédio público. Roteiro de fotos `-QuadraTeste=servicos`; o roteiro
`economia` passou a construir usina e estação antes de zonear.

**Testes** (`Quadra.Sim.Utilities`, `Quadra.Sim.Services`): ilha de estrada
sem usina fica sem energia; capacidade acaba do mais longe para o mais perto;
religar devolve o serviço; abandono no prazo; raio de serviço cobre e não
cobre na borda certa; capacidade de serviço respeitada; mais: só cresce onde a
rede tem folga, a distância conta pela estrada e não em linha reta, sumiço no
prazo, dados de utilidade conferidos (falta de estação, serviço no arquivo
errado, id repetido), prédio público precisa de rua e lugar livre, o pincel de
zona não derruba prédio público, manutenção no orçamento e reembolso, atendimento
determinístico. O teste aleatório de 300 operações passou a pôr prédio público
também.

---

**Balanço provisório (roteiro `economia`, 90 dias, duas usinas e duas
estações):** 1.075 moradores e 591 empregos; o mês fecha com receita de 10,9
mil e despesa de 4,8 mil (3 mil delas de usina e estação). Uma usina de 800
pontos atende uns 270 prédios pequenos.

---

## Entre o M4 e o M5: gráficos

Pedido dele junto com a confirmação do M4 (29/10/2026, versão 1.5.0): DLSS,
geração de quadros ("é projeto público, quem baixar pode ter, e eu vou pôr uma
5070") e as outras opções de gráficos. Pesquisa em `docs/pesquisa-dlss.md`.

- [x] Painel de gráficos (F10) com modo de tela, qualidades, suavização,
      resolução, geração de quadros, Reflex, VSync e limite de fps;
      `Data/graficos.json` e `Saved/QuadraGraficos.json`.
- [x] Plugins oficiais da NVIDIA (8.9.0) em `Plugins/`, fora do git; o
      `Quadra.Build.cs` só depende deles quando estão lá (`QUADRA_COM_NVIDIA`).
- [x] Conferido no PC dele: o Smart App Control deixou as DLLs do plugin
      carregarem; DLSS, DLAA e Reflex ligam na RTX 3060; geração de quadros
      aparece travada ("precisa de RTX série 40 ou 50").
- [x] Medido no fim do M5 (cena `fps`, 3440 x 1440, 4.823 prédios, 1.793
      carros, Wallpaper Engine ainda usando uns 20% da GPU): DLAA 65 fps de
      média (GPU 14,6 ms), TSR nativo 48,7 (GPU 20 ms), DLSS Qualidade 87,6
      (GPU 10,3 ms). O TSR nativo na qualidade épica pesa mais que o DLAA na
      3060; o padrão continua DLAA.

## M5: Tráfego

Feito em 29/10/2026 (versão 1.6.0). Ele testou o M4 ("tá tudo funcionando",
150 fps de média) e mandou seguir, junto com o pedido de gráficos (1.5.0,
seção acima). 127 testes de automação passando, compilação limpa sem warning,
fotos escondidas, fps medido.

- [x] `Data/trafego.json`: tamanho do carro, distância mínima, aceleração,
      pessoas por veículo, intervalo entre viagens, fração de compras, fator
      e folga de atraso, espera máxima, limite de veículos, vazão de
      cruzamento, peso do congestionamento.
- [x] Viagens casa-trabalho (pelos empregados) e casa-comércio (pelos
      moradores), origem e destino sorteados pelo peso de moradores e vagas.
- [x] `FTrafficSystem` em SoA: posição ao longo do trecho, faixa, seguimento
      (acelera até a velocidade da via e para antes do da frente), filas por
      trecho, sentido e faixa.
- [x] A\* de nó a nó com custo por tempo e congestionamento (ocupação lida a
      cada 4 s); cache por par de nós zerado pela versão do grafo e a cada
      leitura de ocupação; rota refeita quando a estrada muda; carro em trecho
      demolido sai.
- [x] Cruzamento com vazão por segundo, prioridade pela velocidade da via,
      depois ordem de chegada; quem espera mais de metade da espera máxima
      passa na frente; parado mais que a espera máxima desiste (desfaz
      impasse).
- [x] Congestionamento afeta a simulação: a fração de viagens que chegam a
      tempo (média das últimas 200) multiplica a renda das vagas; no comércio,
      a dos clientes também. Linha "perdido no trânsito" no orçamento.
- [x] Veículos em ISM (uma instância por vaga), interpolados entre o passo
      anterior e o atual; no desenho o carro para antes da via que cruza;
      `LogTraffic`.
- [x] Medido com 2.000 veículos soltos em 3440 x 1440 (1.793 ainda na rua no
      fim da janela, grade de 441 cruzamentos e 4.823 prédios, DLAA, Wallpaper
      Engine usando uns 20% da GPU): 69 fps de média, pior 1% em 15,7 ms,
      passo do tráfego em 0,88 ms (sem tela: 0,34 ms de mediana com 2.000).
      Meta de 2 ms e de 60 fps cumprida.
- [x] A primeira medição mostrou o pior 1% em 65 ms: engasgo do cálculo de
      energia e água do M4 (cada prédio contra cada usina, duas vezes por dia
      do jogo). Corrigido: cada prédio disputa as 4 usinas mais perto, com uma
      segunda passada para quem ficou sem enquanto há sobra na rede; tabelas em
      array; a segunda atualização do dia só roda se algum prédio cresceu. Com
      1.540 prédios e 50 usinas e estações: de 9,2 para 2,3 ms.

**Comandos:** `quadra.Veiculos`, `quadra.Rota`. Roteiro de fotos
`-QuadraTeste=trafego`; o roteiro `fps` agora põe usinas e estações (senão a
grade abandona no meio da medição) e 2.000 veículos.

**Testes** (`Quadra.Sim.Pathfinding`, `Quadra.Sim.Traffic`): A\* acha o
caminho mais curto em grade conhecida; sem caminho devolve falha; desvio de
estrada congestionada; cache invalidado depois de demolir; dois veículos não
se atravessam na mesma faixa; cruzamento não deixa passar mais que a vazão;
nada trava para sempre numa quadra cheia (teste de impasse); determinismo com
1.000 veículos; mais: rota de um trecho só, rota refeita quando a estrada some,
carro em trecho demolido sai, passo com 2.000 veículos, a população gera
viagens, trânsito ruim tira receita, dados do `trafego.json` conferidos.

**Achado fora do escopo (M2):** rua feita depois das transversais fica sem
frente no meio do quarteirão, porque as células fundas das transversais
chegaram antes ("a célula mais antiga fica"). Numa grade montada rua a rua,
a avenida do meio fica quase sem lote. Proposta: célula de frente (fundo 0)
ganhar da célula funda de outra rua.

---

## M6: Progressão e informação

Feito em 29/10/2026 (versão 1.7.0). Ele testou o M5 ("tudo funcionando") e
mandou seguir. 135 testes de automação passando, compilação limpa sem warning,
fotos escondidas, fps medido.

- [x] `Data/progressao.json`: Vila (rua, usina, estação), Povoado 300 (lixo,
      saúde), Bairro 800 (delegacia, bombeiros), Cidade 2.000 (avenida). O
      comando recusa o bloqueado dizendo o marco; as ferramentas pulam o
      bloqueado; o HUD mostra o marco atual, o próximo e um aviso quando chega
      um novo. Marco alcançado não volta (vale a maior população já vista).
- [x] Grade de 64 m (`Data/valor_terreno.json`): poluição por vaga e por papel
      da zona, decai e espalha para os quatro vizinhos uma vez por dia; valor =
      base + serviços de raio que cobrem o lugar - poluição.
- [x] Mapas: textura com um pixel por célula da grade, misturada no material
      do chão (`M_Chao` ganhou o parâmetro `Overlay`); com mapa ligado, as
      células de zona somem para o chão aparecer. O de trânsito repinta as
      ruas pela ocupação, uns pedaços por quadro, a cada 2 s.
- [x] Níveis: `predios.json` ganhou os níveis 2 e 3 de cada tamanho de prédio;
      sobe com valor acima do mínimo do próximo nível, energia e água por 10
      dias seguidos; desce com valor abaixo do mínimo do próprio nível menos
      a folga por 20 dias seguidos.

**Comandos:** `quadra.Overlay <mapa>` (com 0 ou 1 continua ligando o painel
F3), `quadra.Populacao [n]`. Roteiro de fotos `-QuadraTeste=progressao`; a cena
`fps` libera todos os marcos antes de montar a grade (ela usa avenidas).

**Testes** (`Quadra.Sim.Progression`, `Quadra.Sim.LandValue`): marco libera
exatamente no limite; poluição espalha e decai como a fórmula; valor sobe com
serviço e cai com poluição; prédio sobe e desce de nível nos prazos; mais: a
população de verdade alcança o marco e ele não volta, prédio público bloqueado
é recusado, dados do `progressao.json` conferidos, a indústria polui e derruba
o valor ao lado.

**Medido (cena `fps`, 3440 x 1440, DLAA, 1.793 carros, Wallpaper Engine com
34% da GPU antes de começar):** 60,5 fps de média, pior 1% em 21,5 ms, GPU em
16 ms (14,2 no M5). A cidade de teste agora tem prédios de nível 2 e 3, mais
altos e com mais sombra; não separei quanto disso é a sombra. Medir de novo
com a GPU livre.

**Balanço provisório:** com os quatro serviços, o valor chega a 72; o nível 2
pede 50 e o nível 3 pede 70, então o nível 3 exige todos os serviços e quase
nenhuma poluição. A escala do mapa de valor vai até 80.

---

## M7: Fechamento

Feito em parte em 29/10/2026 (versão 1.8.0), antes de ele trocar o plano. 141
testes de automação passando, fotos escondidas em 3440 x 1440 e 1080 x 1920.

- [x] Save e load completo (formato 2, uma seção por sistema, migração do
      formato 1, teste de ida e volta de uma cidade de 9 x 9 ruas).
- [x] Menu principal e menu de pausa, direção visual "prancheta de urbanista"
      (`DESIGN.md` seção 7).
- [x] Configurações: resolução da tela, gráficos, volume, velocidade da
      câmera, teclas; gravadas em arquivo.
- [ ] Passada de otimização com números antes e depois: não medida (a GPU
      estava ocupada com outro jogo). Os dois candidatos ficaram anotados na
      dívida técnica.
- [x] Dívida técnica: profundidade das zonas na recarga, aviso de atraso,
      desfoque de movimento (opção no painel), save só com dinheiro, save sem
      estradas e balanço (teste `Quadra.Sim.Balance` com os dados de verdade).

---

## Dívida técnica

Anotada conforme os marcos andam. Cada item: marco de origem, o que é, por que
ficou.

- **M0, engasgos no modo escondido.** Medindo com `-RenderOffscreen`, uns 3% dos
  quadros levam de 35 a 43 ms, mais ou menos a cada seis quadros, com GPU,
  render e jogo baixos (9,5 / 9 / 1,7 ms): o tempo vai em espera, fora do nosso
  trabalho. Sem nenhum profiler ligado a espera chega a 400 ms. Suspeitos: o
  próprio modo escondido (sem tela de verdade para apresentar) e o Wallpaper
  Engine dividindo a GPU. Não dá para fechar sem janela; o teste manual dele
  diz se aparece jogando. Rever no M7 com Unreal Insights.
- **M2, fps com a GPU dividida.** A medição do fim do M2 rodou com outro jogo
  usando ~47% da GPU; repetir com o PC livre antes de concluir quanto os
  prédios custam (as sombras deles são o suspeito principal).
- **M2/M3, trabalho diário de uma vez só.** A cada dia, mudança, demanda e
  crescimento percorrem todos os prédios e células de uma vez. Hoje é barato;
  quando pesar (M5), espalhar em fatias, como o `DESIGN.md` pede.
- **M3, save só com dinheiro.** Impostos, população por prédio e meses no
  vermelho não vão para o save até o M7; carregar mantém os impostos atuais,
  e a contagem para a falência recomeça.
- **M3, balanço provisório.** Fechar o balanço depois do M4 (serviços), com
  `quadra.AvancarDias` em cenários maiores.
- **M2, profundidade nova só vale para faixa refeita.** Trocar
  `profundidade_max_celulas` e recarregar não refaz as faixas que já existem.
- **M1, save sem estradas.** O save só ganha estradas, zonas e prédios no M7
  (decisão do plano). Até lá, carregar um save devolve data e dinheiro e
  mantém o que está na tela.
- **M1, motion blur.** O borrão padrão da Unreal aparece quando a câmera anda
  rápido. Em city builder costuma ficar desligado; é escolha de estética, então
  fica para ele decidir (mudança de uma linha no `DefaultEngine.ini`).
- **M7, otimização sem medir.** Candidatos: os carros projetam sombra e se
  mexem todo quadro (com sombra virtual, cada carro andando invalida páginas
  de sombra); e um prédio subindo de nível refaz as três camadas de
  instâncias do pedaço inteiro no mesmo quadro (refazer só a camada que mudou
  e espalhar em quadros com orçamento de tempo). Medir antes e depois com a
  GPU livre.
- **M2, rua feita depois das transversais fica sem frente** (achado do M5,
  acima). Continua aberto.

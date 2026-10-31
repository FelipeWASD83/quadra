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
6. **Do M13 ao M19 não para entre marcos** (pedido dele em 30/10/2026, "ja faz
   tudo de uma vez"): cada marco fecha com os passos 1 a 5 e o seguinte começa
   em seguida. O teste manual é um só, no fim do M19, com os roteiros de todos
   os marcos juntos. Até o M12, valia parar até ele confirmar.

**Exceção do M13 ao M19** (pedido dele em 30/10/2026, "já faz tudo de uma
vez"): os marcos vão em sequência sem a parada do item 6. Cada um fecha com
os itens 1 a 5 (compilação, testes, fotos, roteiro, versão, commit e backup) e
o seguinte começa logo; o teste manual dele é um só, no fim do M19, com os
roteiros de todos os marcos juntos.

Nada de um marco futuro entra antes da hora. Dívida técnica que aparecer vai
para a seção "Dívida técnica" no fim deste arquivo, com o marco de origem.

Versões: o M0 fecha em `1.0.0` (primeira entrega que roda); cada marco seguinte
é uma subida de Y (`1.1.0`, `1.2.0`...), salvo mudança grande. Do M6 novo em
diante a regra X.Y.Z da pasta decide (marco de sistema novo de peso, como o
terreno, pode ser X).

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

## Troca de plano (29/10/2026)

Depois do antigo M7 (1.8.0) ele trocou o plano a partir do M6: entram
localização, terreno, fronteiras e recursos, política, transporte externo e um
marco de visual e áudio gerados por código; o fechamento continua por último
(agora M12). O que os antigos M6 e M7 já entregaram fica registrado logo
abaixo e foi encaixado nos marcos novos: marcos de população viram o
desbloqueio de terreno (M8); mapas no chão viram a base dos overlays novos;
menus, configurações e save completo já estão feitos e o M6 novo só os
completa; a otimização que não foi medida vai para o M12.

Em cada item dos marcos novos, a auditoria de 29/10/2026 diz o que já existe:
**já existe** (feito, só conferir), **em parte** (o que falta está escrito) ou
nada (não existe).

**Regras que valem do M6 ao M12** (pedido dele):

- **Assets gerados por código, nunca baixados.** Modelo, textura, som,
  música e ícone saem de gerador versionado no repositório, com semente fixa.
  Se algo não der para gerar, parar e perguntar (o que é, de onde viria, qual
  a licença) antes de baixar. Ferramenta (pacote Python, plugin da engine)
  segue as regras normais da pasta. Blender 5.2 está instalado e pode ser
  usado; o caminho padrão é Geometry Script e Python do editor. Lista viva em
  `docs/ASSETS.md`.
- **Texto da interface em FText** a partir do M6: nada de string literal na
  tela, em nenhum marco seguinte.
- **Desempenho:** mínimo de 60 fps em 3440 x 1440 na qualidade padrão,
  medido com a cidade grande (vários terrenos, trânsito cheio; do M11 em
  diante, chuva e noite também). Ray tracing e path tracing são o "Ultra"
  rotulado e não contam para a meta.

---

## Antigo M6: Progressão e informação (1.7.0)

Feito em 29/10/2026. Ele testou o M5 ("tudo funcionando") e mandou seguir. 135
testes de automação passando, compilação limpa sem warning, fotos escondidas,
fps medido.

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

## Antigo M7: Fechamento, em parte (1.8.0)

Feito em parte em 29/10/2026, antes da troca de plano. 141 testes de automação
passando, fotos escondidas em 3440 x 1440 e 1080 x 1920.

- [x] Save e load completo (formato 2, uma seção por sistema, migração do
      formato 1, teste de ida e volta de uma cidade de 9 x 9 ruas).
- [x] Menu principal e menu de pausa, direção visual "prancheta de urbanista"
      (`DESIGN.md` seção 7).
- [x] Configurações: resolução da tela, gráficos, volume, velocidade da
      câmera, teclas; gravadas em arquivo.
- [ ] Passada de otimização com números antes e depois: não medida (a GPU
      estava ocupada com outro jogo). Foi para o M12.
- [x] Dívida técnica: profundidade das zonas na recarga, aviso de atraso,
      desfoque de movimento (opção no painel), save só com dinheiro, save sem
      estradas e balanço (teste `Quadra.Sim.Balance` com os dados de verdade).

---

## M6: Localização e interface

Feito em 29/10/2026 (versão 1.9.0). Ele aprovou o plano novo ("Aprovado, vai
M6") e depois mandou seguir sem parar ("depois disso já faz todo o resto, vou
ficar fora do PC"): o roteiro manual deste marco fica para quando ele voltar.
146 testes de automação passando, compilação limpa sem warning, fotos
escondidas dos 10 idiomas em 3440 x 1440 e 1080 x 1920.

**Localização**

- [x] Todo texto da tela é `FText` (`LOCTEXT`/`NSLOCTEXT`): HUD, menus,
      ferramentas, motivos de recusa da simulação, erros de save, nomes de
      tecla. A simulação continua sem `Engine` (`QuadraText` no `QuadraSim`).
      Ficam em pt-BR, de propósito, as ferramentas de quem desenvolve: painel
      F3, console, log e o detalhe da lista de erros de dados.
- [x] Textos dos JSON: `Ferramentas/textos_dos_dados.py` gera
      `Content/Localization/QuadraDados.csv` (47 nomes) e o jogo registra com
      `LOCTABLE_FROMFILE_GAME`. Nome mudado no JSON depois da última geração
      aparece como está escrito (nunca o nome velho traduzido).
- [x] Pipeline: `Ferramentas\localizar.ps1` (coleta, importa os `.po` de
      `Localizacao/`, compila os `.locres`, exporta as chaves novas de volta,
      marca cada `.po` como não revisado e roda o conferidor). O
      `preparar.ps1` chama.
- [x] 10 idiomas, 365 textos cada (352 distintos), tradução minha marcada no
      topo de cada `.po` e na aba Idioma.
- [x] Fontes: as da engine, sem baixar nada (conferido no `cmap`).
- [x] Teste de cada idioma: roteiro `-QuadraTeste=idiomas` fotografa HUD
      (orçamento e submenu abertos), controles, vídeo e pausa nos 10 idiomas
      e varre a árvore de widgets procurando texto mais largo que o espaço
      dele; `Ferramentas/conferir_traducoes.py` confere tradução vazia,
      marcador `{0}` perdido, glifo que nenhuma fonte tem e `FText::FromString`
      na interface. Achou e corrigiu: botões de categoria e janela de
      orçamento com largura fixa ("Zoneamento" em pt-BR, palavras longas em
      russo, "Schließen" no monitor em pé).

**Interface por menus**

- [x] Barra de construção embaixo: Selecionar e Demolir fixos, depois as
      categorias do `Data/menus.json` (Estradas, Zoneamento, Utilidades,
      Serviços), cada uma com o submenu dos tipos (ícone, nome, custo).
      Terreno e Transporte externo entram no JSON nos marcos deles.
- [x] Item bloqueado aparece apagado com o marco e a população que libera.
- [x] Ícones desenhados por código (`Ferramentas/desenhar_icones_jogo.py`,
      Pillow, traço único), lidos do disco como textura em tempo de jogo.
- [x] Atalhos continuam (1 a 5, R, C) e nada depende deles.
- [x] Orçamento em janela própria com abas Resumo, Impostos e Políticas
      (Políticas avisa que chega depois).
- [x] Menu principal e pausa (do antigo M7), agora traduzidos.
- [x] Configurações em abas: Vídeo (resolução, janela, qualidade, upscaler),
      Áudio (geral, música, efeitos, ambiente, interface), Idioma (o do
      Windows ou um dos dez, cada um escrito na própria língua, troca na hora),
      Câmera, Controles.
- [x] Câmera com inclinação própria de 12° a 88° (botão do meio na vertical,
      Page Up e Page Down), o zoom não mexe mais nela, e colisão com o chão
      (plano por enquanto; o M7 liga ao relevo).

**Medido (cena `fps`, 3440 x 1440, DLAA, 1.793 carros, Wallpaper Engine com
18% da GPU):** 67,5 fps de média, pior 1% em 18,4 ms, GPU em 13,9 ms.

**Roteiro de teste manual (para quando ele voltar):**

1. `preparar.ps1` e `jogar.bat`. O jogo abre no menu principal em pt-BR.
2. Cidade nova. Na barra de baixo, clicar em Estradas: o submenu mostra Rua,
   Avenida (apagada, com "Cidade, 2.000 hab.") e Curva. Clicar em Rua e
   desenhar; clicar em Curva e desenhar uma curva.
3. Zoneamento → Residencial; Utilidades → Usina; Serviços: os bloqueados
   aparecem apagados com o requisito.
4. B abre o Orçamento: abas Resumo, Impostos (− e + mudam o imposto) e
   Políticas.
5. Botão do meio arrastando para cima e para baixo inclina a câmera; Page Up
   e Page Down também. Chegar bem perto do chão: a câmera não entra nele.
6. Esc → Configurações → Idioma → Deutsch: tudo vira alemão na hora. Passar
   por 日本語, 한국어, 简体中文 e Русский: nada de quadradinho. Voltar para o do
   Windows.
7. Fechar e abrir o jogo: o idioma escolhido continua.

---

## M7: Terreno

**Feito em 29/10/2026 (versão 2.0.0); verificado na tela em 30/10/2026**
(versão 4.1.1). Cena `-QuadraTeste=terreno` nas duas resoluções, todas as
conferências passando (ponte de 76 m sobre o rio, 256 pedaços e 2,1 milhões
de triângulos de relevo, câmera rasante 22,7 m acima do morro). A foto
mostrou a água em ladrilhos (um tom por célula): agora cada canto tem o nível
e a cor da profundidade dele, e a superfície fica contínua, com espuma no
raso. **Fps da cidade grande com relevo** (cena `fps`, 1.802 carros, 5.437
prédios, Wallpaper Engine dividindo a GPU): 71,9 de média em 3440 x 1440 (pior
1% em 20,3 ms, GPU em 13,2 ms) e 131 em 1080 x 1920.

- [x] Relevo procedural por semente (`Data/terreno.json`): ruído em camadas
      com cristas, queda suave para a borda, planalto no meio na altura do
      anel em volta, erosão térmica e por gotas, inundação por prioridade
      para a direção da água, lagos nas depressões fundas ou por onde passa
      rio, rios pela vazão acumulada. A partida nova do menu sorteia a
      semente; a grade inteira vai no save (seção `TERR`, comprimida).
- [x] O relevo e a água moram na simulação (`FTerrain`, sem `Engine`):
      alturas na grade de 8 m com interpolação por triângulo igual à malha,
      água por célula com nível e tipo, umidade, raio contra o relevo para o
      cursor e a régua. Desenho em pedaços de 64 x 64 células, sem nível de
      detalhe por enquanto (M12, se a medição pedir).
- [x] Estradas seguem o relevo (`FRoadProfile`): nó num platô, tabuleiro que
      segue o chão suavizado sem nunca ficar abaixo dele na largura toda,
      rampa máxima por tipo (`estradas.json`, rua 10%, avenida 7%), prévia
      recusada com o motivo ("íngreme demais", "a ponta cairia na água",
      "ponte longa demais", "vale fundo demais"). Aterro com parede visível;
      corte não existe (o tabuleiro sobe em vez de cortar).
- [x] Pontes automáticas sobre água e sobre vale: custo por metro vezes 6,
      até 400 m de comprimento e 40 m de altura, tabuleiro com fundo e
      pilares a cada 24 m. A prévia mostra os metros de ponte.
      **Túnel não entrou** (vai para a lista de adiados, abaixo).
- [x] Zonas e prédios em declive: célula acima de 10° ou com canto na água
      não nasce; o prédio vai do canto mais baixo ao mais alto (base como
      fundação). Prédio público usa as mesmas células.
- [x] Água própria (`M_Agua`): cor por profundidade, ondas pela posição e
      pelo tempo na normal, espuma em faixas no raso, brilho do céu.
- [x] Chão: cor por vértice (grama seca, grama, grama úmida, terra, rocha,
      areia na margem, variação por vértice) e `M_Terreno` com a grade de
      8 m, manchas de poucos metros e o mapa no chão. Neve ficou de fora: o
      relevo de hoje não passa de uns 270 m.
- [x] Camadas de aptidão (fertilidade, madeira, minério, petróleo, água
      subterrânea) na grade de 64 m, no ciclo de mapas (M), uma cor cada.
- [ ] Terraplanagem no menu Terreno: **adiada** (lista abaixo). O save já
      guarda a grade inteira, então terraplanar depois não muda o formato.
- [x] Câmera: o pivô acompanha o chão (suavizado) e a colisão do M6 usa o
      relevo.

**Testes (todos passando):** mesma semente dá o mesmo mapa e outra semente
outro; em cinco sementes o mapa tem desnível, tem água, o planalto não tem
água e 95% do centro dá para construir; o rio desce; o save guarda o relevo
(carregar por cima de outra semente dá o mesmo mapa, umidade e recurso);
rampa forte recusada e curva de nível aceita; rampa suave sem ponte e com o
custo do plano; rio atravessado com ponte mais cara, tabuleiro acima da água
com folga, ponta na água recusada; vale fundo e ponte longa recusados; o
carro acha rota pela ponte e não acha sem ela; célula íngreme e na água não
nasce; o raio acha o chão do morro e a água. A sonda de balanço do bairro
inicial roda no mapa de verdade (semente 42) e continua no azul.

**Adiados do M7** (entram no M12, depois do resto):

- Terraplanagem (subir, descer, nivelar com custo) no menu Terreno.
- Túnel.
- Nível de detalhe por distância nos pedaços do relevo, se a medição pedir.

**Roteiro de teste manual (para quando ele voltar):**

1. `preparar.ps1` e `jogar.bat`. Cidade nova: o mapa tem morros, rios e
   lagos, e o centro é um planalto seco.
2. Afastar o zoom até ver o mapa inteiro: a borda é uma parede de terra até
   o plano de fora; nada de buraco.
3. Desenhar uma rua morro acima: a prévia fica vermelha com "íngreme demais
   (rampa máxima 10%)". Desenhar pela encosta, de lado: passa.
4. Achar um rio (fora do planalto) e atravessar com uma rua: a prévia diz os
   metros de ponte; a ponte sai com pilares e fica acima da água. Tentar
   começar a rua dentro do rio: recusada.
5. Zonear numa encosta: as células íngremes não aparecem; os prédios do
   declive têm base do lado da descida.
6. Os carros passam pela ponte na altura dela, sem afundar nem flutuar.
7. Câmera: Page Down até deitar e encostar num morro; a câmera não entra
   nele. O cursor de célula acompanha o chão em morro.
8. M até os mapas novos (Fertilidade, Madeira, Minério, Petróleo, Água
   subterrânea): cada um pinta o mapa todo com a cor dele.
9. Salvar, sair para o menu, carregar: o mesmo relevo.

---

## M8: Fronteiras, recursos e comércio

**Feito em 29/10/2026 (versão 3.0.0); verificado na tela em 30/10/2026**
(foto do mapa de terrenos e da rodovia na cena `terreno`, fps acima, a 4.1.1).
Desenho do porquê: `DESIGN.md` seção 18.

- [x] Mapa em 5 x 5 terrenos de 1,6 km (`Data/terrenos.json`). Começa com o do
      meio; compra os vizinhos pela ferramenta Terrenos (barra de baixo), com
      preço que cresce a cada compra (15 mil, vezes 1,4) e o limite de
      terrenos por marco (`terrenos` no `progressao.json`, com quatro marcos
      novos até 60 mil habitantes). Estrada fora do que é seu é recusada com o
      motivo; a faixa de zona para na divisa e cresce sozinha quando o terreno
      é comprado.
- [x] Perfil por terreno pela semente (misto, planície fértil, serra, mata,
      bacia de petróleo): multiplica relevo e recursos na geração do M7. Cada
      terreno tem um vilarejo plano e seco no meio.
- [x] Recursos: minério e petróleo acabam, madeira volta devagar, fertilidade
      não acaba mas cai com a poluição; água subterrânea fica de base (ninguém
      usa ainda). Números no `comercio.json`.
- [x] Indústria extrativa (fazenda, madeireira, mina, poço de petróleo): a
      indústria que nasce onde a camada passa de 0,35 vira a extrativa daquele
      recurso e tira do estoque; esgotada há 30 dias, é abandonada.
- [x] Produção local cobre o insumo da indústria comum; o que falta é
      importado (rende 30% menos), o que sobra é exportado (30% do valor vira
      receita), tudo pela rodovia de fora até a capacidade dela (3 mil por
      dia); o excesso fica parado e aparece no orçamento.
- [x] Rodovia de fora criada na partida nova, do terreno do meio até a borda
      (não se constrói nem se demole, sem lote dos lados).
- [x] Mapas: Terrenos (seus, compráveis agora, os outros; abre sozinho com a
      ferramenta) e os cinco de recurso do M7.

**Testes (todos passando):** compra respeita vizinhança, marco e preço que
cresce; estrada e zona só dentro do que é seu, e a zona cresce para o terreno
comprado; minério acaba exatamente em estoque / produção dias e a mina é
abandonada; madeira cortada volta parada; produção local derruba a
importação; exportação para na capacidade e sem rodovia nada sai; o mês leva a
receita de exportação; save guarda terrenos, estoques e comércio e segue igual
depois; no mapa de verdade a rodovia vai do terreno do meio à borda, não tem
lote, e todo vilarejo é construível. A sonda de balanço liga o bairro na
rodovia (insumo 100% atendido por importação) e continua no azul.

**Roteiro de teste manual (para quando ele voltar):**

1. Cidade nova. A rodovia de fora sai do terreno do meio até a borda do mapa.
2. Barra de baixo → Terrenos → Comprar terreno: o mapa dos terrenos aparece
   (verde o seu, amarelo os vizinhos, cinza o resto). Apontar um vizinho: a
   linha embaixo diz "Terreno 3-2 (Serra)..." e o motivo de não dar (o marco
   ainda não deixa). `quadra.Populacao 300` e tentar de novo: dá, pelo preço
   mostrado; o próximo custa mais.
3. Desenhar uma rua saindo do terreno do meio para um terreno que não é seu:
   recusada, "fora dos seus terrenos".
4. Ligar a cidade na rodovia e pintar indústria. B → Resumo: aparecem as
   linhas Exportação e Perdido por falta de insumo, e a linha da rodovia (o
   que entra, sai e fica parado). Desligar a ligação: o orçamento avisa que a
   indústria não está ligada.
5. M até Minério (ou Petróleo, Madeira, Fertilidade): pintar indústria em cima
   da mancha forte. Nascem minas (ou poços, madeireiras, fazendas). A
   exportação sobe e a importação cai.
6. `quadra.Estado`: as partes "terrenos" e "comercio" mostram os números.
7. Salvar, carregar: os terrenos comprados e os estoques continuam.

---

## M9: Política e população

**Feito em 29/10/2026 (versão 4.0.0); verificado na tela em 30/10/2026** pela
cena nova `-QuadraTeste=politica` (abas Impostos e Políticas, aviso de
protesto, revolta e tela de fim de jogo) nas duas resoluções, e pela cena de
idiomas (nada cortado). As fotos mostraram três coisas, corrigidas na 4.1.1:
a lista de políticas passava da altura da tela (agora rola dentro de uma
altura máxima); o aviso dizia "em uns 1 dias" (agora "amanhã"); e um bairro
só de casas, sem emprego, ficava com felicidade 0% e caminhava para a
revolta em semanas. Agora o desemprego pesa no máximo até 50% e a agitação só
anda a partir de mil moradores (`politica.json`). Desenho: `DESIGN.md` seção 19.

- [x] Felicidade agregada por casa e da cidade (serviços, energia e água,
      emprego, imposto, poluição, políticas).
- [x] Aprovação do governo, separada, andando para um equilíbrio.
- [x] Impostos novos na aba Impostos: faixa de renda (nível da casa), tarifa
      de importação e imposto de exportação.
- [x] Políticas na aba Políticas, com custo no orçamento e efeito real.
- [x] Governo: república e ditadura, cada um com as políticas, a reação da
      aprovação e a revolta próprias; trocar custa e derruba a aprovação.
- [x] Revolta: protesto, greve, revolta e tela de fim de jogo, com alerta e
      estimativa de dias em cada degrau.
- [x] Exército por nível de verba: reprime (mais na ditadura, custando
      aprovação); mal pago, risco de golpe com aviso e fim de jogo.
- [x] Mapas de felicidade e aprovação no M.

**Testes (todos passando):** felicidade da casa segue a fórmula; política faz
o que promete (poluição menor de verdade, demanda, custo no mês) e a troca de
governo desliga o que não é permitido; imposto alto derruba o equilíbrio e a
aprovação desce aos poucos; a revolta passa por protesto e greve, com avisos,
antes do fim, e a greve derruba a receita do comércio; golpe só com exército
mal pago, com aviso antes, e bem pago nunca; faixa de renda, tarifa e
exportação entram no mês; save guarda tudo e segue igual. A sonda de balanço
continua no azul com a política ligada.

**Roteiro de teste manual (para quando ele voltar):**

1. Cidade nova: no canto de cima, embaixo do marco, "Felicidade · Aprovação".
2. B → Políticas: situação, governo (República marcada), exército e as nove
   políticas; as da ditadura aparecem travadas. Ligar Incentivo verde: o
   Resumo ganha o custo dela.
3. B → Impostos: as faixas de renda e os impostos de importação e exportação
   andam com − e +.
4. M até Felicidade e Aprovação: o chão pinta só onde mora gente.
5. `quadra.Politica aprovacao 0.05`: em alguns dias aparece o aviso de
   protesto (com som), depois o de greve, com os dias estimados; deixar correr
   (4x) até a tela "A cidade se revoltou", com Cidade nova, Carregar e Menu.
6. Trocar para Ditadura, exército no nível 0: aparece o aviso de golpe e,
   depois, a tela "Golpe militar". Com o exército no nível 2 ou mais, nada.
7. Salvar e carregar no meio: governo, políticas, exército e aprovação voltam.

---

## M10: Transporte externo e migração

**Feito em 29/10/2026 (versão 4.1.0); verificado na tela em 30/10/2026.**
Todas as cenas de roteiro rodaram de novo com os dados de verdade e passam.
As que falharam eram dos roteiros, não do jogo: `economia` e `servicos` não
ligavam o bairro na rodovia (sem migração, ninguém chegava; e a rodovia
contava como uma segunda rede); `economia`, `servicos`, `trafego` e
`estradas` pediam avenida e prédio de serviço sem liberar o marco, o que
falhava desde o M6; `progressao` esperava o último marco em 2.000 habitantes;
`fps` e `estradas` contavam os trechos da rodovia junto com os da grade. A
barra de construção não cabia no monitor em pé com as duas categorias novas:
agora quebra em duas fileiras, e a régua sobe a altura dela.
Desenho: `DESIGN.md` seção 20.

- [x] Conexões externas: heliporto (Bairro), estação de trem (Cidade), porto
      (Cidade média, só na beira da água) e aeroporto (Cidade grande), na
      categoria Transporte externo da barra. Cada uma soma pessoas e carga por
      dia; a rodovia do M8 soma 40 pessoas por dia quando chega nas casas.
- [x] Migração no lugar da mudança automática: vem gente quando há casa,
      emprego e felicidade, sai quando não há, tudo até a capacidade das
      conexões. O HUD mostra quem chegou e quem saiu no dia, e avisa quando
      ninguém chega por falta de conexão.

**Testes (todos passando):** sem conexão ninguém chega; a vazão para no
limite (sete por dia dão 7, depois 28); o heliporto soma exatamente a
capacidade dele e liga o comércio; o porto longe da água é recusado; cidade
infeliz perde gente e para de receber; a sonda de balanço de dois anos passa
com a migração nova (e cresce mais: 425 moradores, mês no azul).

**Roteiro de teste manual (para quando ele voltar):**

1. Cidade nova, casas e energia e água sem ligar na rodovia: o HUD diz
   "Ninguém chega" e as casas ficam vazias.
2. Ligar o bairro na rodovia: começam a chegar até 40 por dia ("Hoje chegaram
   ... as conexões levam até 40 por dia").
3. `quadra.Populacao 800` e construir o heliporto (Transporte externo): a
   capacidade sobe 15. Tentar o porto longe da água: recusado com o motivo.
4. `quadra.Politica aprovacao 0.05` não mexe na migração; subir muito o
   imposto até a felicidade cair abaixo de 30%: começa a sair gente.

---

## M11: Visual e áudio

**Feito em 30/10/2026 (versão 5.0.0); falta o teste manual dele.** Tudo
gerado por código, nada baixado. Desenho e os desvios do plano, com o porquê:
`DESIGN.md` seção 21. Cenas de roteiro novas: `noite`, `arvores`, `gente`,
`clima` e `ultra`; as 18 passam em 3440x1440 e em 1080x1920.

- [x] Dia e noite: Sky Atmosphere com sol andando e lua; postes por trecho de
      rua com mancha de luz no asfalto e janelas acesas à noite (só com
      energia); menos trânsito e menos gente de madrugada (`trafego.json`,
      `por_hora`).
- [x] Clima: limpo, nublado, chuva, tempestade (raio e trovão), neblina e
      neve, no save; chão molhado e nevado nos materiais; trânsito mais lento
      na neve e na chuva forte. **Sem Niagara**, como o risco previa: a chuva e
      a neve são partícula própria em instâncias com a queda no material.
- [x] Nuvens volumétricas (escurecem o sol com o tempo fechado).
- [x] Árvores: gerador procedural com quatro espécies (ipê, mangueira,
      pinheiro, palmeira), folhas em cartões com atlas desenhado em Python,
      três LODs com impostor de cartões cruzados, em HISM por pedaço. **L-system,
      não space colonization**, e o impostor não é captura em octaedro (pedia
      render no editor).
- [x] Prédios por gramática de formas em 15 estilos (térreo, andares,
      janelas, varandas, telhados, toldo, chaminé, silo...), com variação por
      semente, zona e nível. **Sem Nanite**: são peças de 12 triângulos, e a
      medição não pediu.
- [x] Janelas com interior mapping e emissivo à noite.
- [x] Veículos (três carrocerias, picape, moto, caminhão, ônibus) com rodas,
      vidro, farol e lanterna; pedestres low-poly com roupa e pele variadas.
      Animação por textura de vértices gerada (giro de roda, passo); zero
      skeletal mesh.
- [x] Ultra nas configurações: reflexos com Lumen em ray tracing de hardware;
      foto em path tracing no F9, com o mundo pausado e o denoiser
      OpenImageDenoise.
- [x] Áudio: seis camadas de ambiente que mudam com zoom, entorno, hora e
      tempo; trovão atrasado do clarão; oito faixas de música compostas e
      sintetizadas pelo jogo, em playlist por momento, com fade cruzado;
      volumes do M6.
- [x] `Data/assets.json` com uma vaga por tipo de veículo, pedestre, árvore,
      prédio e faixa de música; trocar não mexe em código.

**Testes (todos passando, 203 no total):** a mesma semente dá a mesma malha
(hash) para prédio, árvore, veículo e pedestre, e semente diferente dá outra;
o clima sorteia igual com a mesma semente, respeita o mês, mistura suave e
volta igual do save; o trânsito segue a hora e anda mais devagar na neve; as
vagas do `assets.json` recusam tipo sobrando ou faltando. No roteiro `gente`,
nenhuma skeletal mesh no mundo.

**Fps (escondido, cidade grande no relevo com árvores, carros e pedestres):**
3440x1440 de dia 64,2 e de noite com tempestade 84,5; 1080x1920 de dia 144,3 e
de noite com tempestade 167,9. A oclusão de ambiente com um nível tirou uns
3 ms em 3440x1440 sem mudar a imagem.

**Roteiro de teste manual (para quando ele voltar):**

1. Cidade nova, 4x por alguns minutos: o sol anda, a noite chega, as janelas
   e os postes acendem; prédio sem energia fica escuro.
2. Chegar perto de um prédio de noite: dentro da janela aparece a sala, e ela
   muda conforme o ângulo.
3. Olhar as florestas e as árvores soltas; fazer uma estrada no meio delas:
   só as do caminho somem, sem piscar o resto.
4. Zoom perto da rua: carros, motos, caminhões e ônibus com as rodas girando;
   pedestres andando nas calçadas das ruas com prédio.
5. `quadra.Clima chuva`, `tempestade`, `neblina` e `neve` (e `limpo`): o chão
   molha, o raio clareia e o trovão vem depois, a neblina fecha, a neve cobre
   chão e telhado; a música troca suave.
6. Zoom de perto e de longe, perto de indústria e de campo: o som ambiente
   muda.
7. Configurações, Gráficos: ligar o Ultra e ver os reflexos no vidro; F9 tira
   a foto (o jogo pausa um pouco e volta), o arquivo aparece no aviso.

---

## Auditoria antes dos marcos novos (30/10/2026)

O que a versão 5.1.1 já tem, para os marcos M12 em diante não refazerem o que
funciona. "Em parte" diz o que falta.

| Sistema | Estado | O que existe | O que falta para o plano novo |
|---|---|---|---|
| Grafo de estradas | em parte | `FRoadGraph`: nós e trechos com id de geração, reta e curva, índice espacial, registro de mudanças, relevo, aterro, ponte e platô de cruzamento; três tipos (rua, avenida, rodovia de fora) com faixas por sentido e rampa máxima em dados | sentido único, conexões de faixa nos cruzamentos, controle de cruzamento, tipos novos, restrição por veículo, cruzamento em desnível |
| Tráfego | em parte | `FTrafficSystem` em arrays: cada veículo é um grupo de viagens, anda numa faixa, segue o da frente, troca de faixa ao entrar, cruzamento com vazão por segundo e prioridade pela via e pela ordem de chegada, A* com congestionamento e cache, curva por hora do dia, clima | rota respeitando sentido e conversão, custo generalizado (tempo e dinheiro), sinal, pare, preferência, rotatória, veículo de serviço público, ônibus |
| Pedestres | em parte | só desenho (M11): `AQuadraPedestrianRenderer` anda gente nas calçadas perto da câmera, sem viagem nem efeito na simulação | agentes na simulação, calçada, faixa de pedestres, viagens a pé |
| Zoneamento | existe | faixas de até 4 células dos dois lados da rua, pintura e apagar, três zonas (residencial, comercial, industrial) com papel em dados | zona de escritório |
| Demanda | em parte | uma demanda por zona, pela relação entre moradia, emprego e comércio, com imposto e política | demanda residencial por classe, escritório, comércio por tipo |
| Prédios | em parte | 25 tipos em 3 níveis, retângulo de células numa faixa só (1x2 a 3x4), nascem no nível 1, sobem e descem de nível pelo valor do terreno trocando o tipo no mesmo lugar (mesmo tamanho), abandono, extrativas | níveis 1 a 5, tipos por classe, lote que cresce juntando células, lotação de clientes, subir demolindo e reconstruindo maior |
| População | em parte | agregada: moradores por prédio, vagas por prédio, emprego e desemprego da cidade inteira, felicidade por casa (M9) | classes, idade e educação (coortes), emprego por classe e por educação |
| Migração | existe | chega e sai gente pelas conexões até a capacidade delas, pela moradia, pelo emprego e pela felicidade (M10) | motivo por classe, educação de quem chega, fuga de cérebros |
| Impostos | em parte | por zona, por faixa de renda (pelo nível da casa), tarifa de importação e imposto de exportação | imposto de renda por educação (substitui a faixa pelo nível da casa), mensalidade de condomínio, pedágio |
| Política | existe | república e ditadura, nove políticas com efeito e custo, exército, revolta e golpe (M9) | requisito por prédio (prefeitura, quartel), aprovação por classe |
| Desbloqueios | em parte | marcos por população liberam estradas, prédios públicos e número de terrenos (o maior marco fica gravado); o governo libera políticas | requisito por prédio funcionando, num sistema só junto com população e governo |
| Serviços | em parte | usina e estação de água em rede; delegacia, bombeiros, posto de saúde e coleta de lixo por raio em linha reta com capacidade; quatro conexões externas | alcance por caminho, hospital, cadeia, usinas de tipos diferentes, esgoto, aterro e reciclagem, cemitério, parques, correios, biblioteca, escolas |
| Transporte público | não existe | o ônibus aparece só como carroceria do trânsito (M11) | linhas, pontos, garagem, escolha de modo |
| Educação | não existe | nada | tudo do M17 |
| Comércio | em parte | zona comercial genérica, exportação e insumo da indústria (M8) | tipos de comércio por classe de cliente |

Observação sobre "DataAssets": desde o M0 os dados do Quadra moram nos
`Data/*.json`, com validação e recarga a quente (`quadra.RecarregarDados`), e
é isso que "em dados" quer dizer aqui. Os marcos novos seguem assim.

## Ordem dos marcos novos

Pedida por ele: M12 ajustes, M13 Estradas 2, M14 zonas, classes, níveis,
comércio e serviços, M15 educação, M16 prédios públicos, pedágio e
condomínio, M17 fechamento. Proponho três mudanças, cada uma com o motivo:

1. **O M14 pedido vira dois marcos** (M14 classes, escritório, níveis e lotes;
   M15 comércio e serviços). Sozinho ele seria do tamanho do M7 ao M10 juntos:
   classes, zona nova, cinco níveis com lote que cresce, sete tipos de
   comércio e uns doze serviços, cada um com gerador de asset. Um marco desse
   tamanho chega no teste manual com coisa demais para conferir de uma vez.
2. **Transporte público em marco próprio (M16), antes da educação.** A classe
   baixa sem carro depende dele (M14 dá carro por classe) e a escola gera
   viagem de ônibus (educação). Ele precisa de pedestre e de faixa (M13).
   Dentro do comércio e serviços ele seria o maior item do marco.
3. **O motor de desbloqueio unificado entra no M14**, não no marco dos
   prédios públicos. O M14 e o M15 trazem dezenas de prédios com requisito, e a
   educação libera faculdade e universidade por ele; escrever esses requisitos
   no sistema velho e migrar depois seria fazer duas vezes. O marco dos
   prédios públicos traz o conteúdo (prefeitura, banco, quartel) em cima do
   motor pronto.

Ficaria:

| Marco | Conteúdo | Tamanho |
|---|---|---|
| M12 | Ajustes, atalho e exceção do atualizador | pequeno |
| M13 | Estradas 2 | grande |
| M14 | Classes, escritório, níveis, lotes e o motor de desbloqueio | grande |
| M15 | Comércio e serviços (alcance por caminho) | grande |
| M16 | Transporte público (ônibus) | médio |
| M17 | Educação (coortes, escolas, imposto por educação, cemitério) | grande |
| M18 | Prédios públicos que liberam, pedágio e condomínio | médio |
| M19 | Fechamento (o antigo M12) | médio |

Se ele preferir a ordem pedida, os itens voltam para dentro do M14 e do M16 e
o resto não muda: as decisões de desenho (`DESIGN.md`, seções 22 a 29) valem
para as duas ordens.

**Versões:** M12 sobe Y (5.2.0); M13, M14, M15 e M17 são sistema novo de peso
e sobem X (6.0.0, 7.0.0...); M16 e M18 sobem Y; M19 decide pelo que mudar.

**Vale para todos os marcos novos** (pedido dele, igual em todos):

- Item novo entra nos menus pelos JSON (`menus.json`, tipos), sem mexer no
  HUD; item bloqueado mostra o requisito.
- Texto novo é `FText` e entra nos `.po` dos 9 idiomas
  (`Ferramentas\conferir_traducoes.py` sem nada faltando).
- Asset gerado por código, semente fixa, nada baixado (se algo não der,
  pergunto antes), registrado no `docs/ASSETS.md`, com os sistemas visuais
  que já existem (janela à noite, clima, LOD; Nanite onde a medição pedir).
- Save e load cobrem o estado novo; saves antigos continuam abrindo (formato
  com número de versão e migração na leitura, como desde o M7).
- Comandos de console de debug para cada sistema novo.
- Testes de automação para toda lógica nova; roteiro escondido para o que
  aparece na tela, incluindo o `clique` quando o HUD ganha botão.
- Fps: regra da pasta (60 no mínimo em 3440 x 1440, mediana), medido na
  cidade grande com trânsito cheio, pedestres, chuva e noite. Nada que custe
  por cidadão: agentes e coortes em arrays, trabalho diário em fatias.

---

## M12: Ajustes, atalho e exceção do atualizador

**Feito em 30/10/2026 (versão 5.2.0); falta o teste manual dele.** Desenho:
`DESIGN.md` seção 22.

- [x] Atalho no Menu Iniciar apontando para o `jogar.bat`, com ícone desenhado
      (a marca dos quatro quarteirões), pelo processo de atalhos da pasta
      (`_organizacao\atalhos`).
- [x] Exceção do atualizador anotada no `CLAUDE.md` do projeto: o Quadra fica
      fora da regra enquanto rodar pelo editor, sem build empacotado; quando
      existir build empacotado, o assunto volta para ele.
- [x] Categoria por clique e por tecla com o mesmo comportamento: os dois abrem
      o submenu com o último item usado daquela categoria já escolhido.
- [x] Velocidade honesta: quando o orçamento de tempo segura a simulação, o HUD
      mostra a velocidade de verdade ("50x (real 23x)"), medida em passos por
      segundo da última janela.
- [x] Monitor em pé (1080 x 1920): a barra não quebra em duas linhas com um
      botão sozinho. Os botões encolhem por igual para caber numa fileira, com
      o rótulo em até duas linhas; se ainda não couber (alemão, russo), só o
      ícone com o nome na dica. Conferido também em 3440 x 1440.

**Testes (todos passando, 205 no total):** roteiro `clique` com clique em
categoria (pega o último item usado, reabrir volta nele, clicar na aberta
fecha sem trocar a ferramenta, a tecla 4 abre o mesmo submenu) nas duas
telas; roteiro `idiomas` sem texto cortado nos 10 idiomas nas duas telas
(alemão e russo no monitor em pé ficam só com ícones); conta e formato da
velocidade efetiva; cena `fps` em 50x (`-Velocidade 50x`): pedida 50x, de
verdade 18,3x, o botão mostra "50x (real 18x)", 70,2 fps em 3440x1440.

**Roteiro de teste manual:**

1. Menu Iniciar, "Quadra": o jogo abre com o ícone dos quatro quarteirões.
2. Cidade nova. Clicar em Zoneamento: o submenu abre e a ferramenta já é
   Residencial. Escolher Industrial, clicar em Selecionar e de novo em
   Zoneamento: volta em Industrial. Clicar outra vez em Zoneamento: o submenu
   fecha e a ferramenta continua a zona. A tecla 4 faz o mesmo.
3. `quadra.Populacao 100000` e uma cidade grande (ou um save grande), 50x: em
   uns dois segundos o botão vira "50x (real ...x)"; voltar para 4x, o "real"
   some.
4. No monitor em pé: a barra numa fileira só, com "Transporte externo" em
   duas linhas. Configurações, Idioma, Deutsch: só os ícones, com o nome ao
   parar o mouse em cima.

---

## M13: Estradas 2

**Feito em 30/10/2026 (versão 6.0.0); o teste manual fica para o fim do M19.**
Tudo no relevo e com as pontes atuais. Desenho: `DESIGN.md` seção 23.

- [x] **Faixas e conversões:** o grafo de trechos continua sendo a fonte da
      verdade; cada trecho ganhou sentido (duplo, A para B, B para A) e a rota
      virou A* sobre trecho com sentido, com o custo da conversão (espera
      típica do controle do nó). Meia-volta só em ponta sem saída e em
      rotatória. Os testes antigos de grafo, relevo e ponte passam sem mudar.
- [x] **Tipos de via em dados** (`estradas.json`): rua, rua de mão única (com
      a ferramenta Inverter sentido), avenida, avenida larga (3 faixas e
      canteiro), rodovia urbana (`expressa`, só por rampa), rampa, via de
      serviço e calçadão (só pedestre e serviço público). A rodovia de fora
      virou o tipo rodovia: liga só por rampa no meio, e na ponta dela pode
      chegar rua comum.
- [x] **Faixa de pedestres:** ferramenta de pôr e tirar, no braço do
      cruzamento ou no meio do trecho. O carro para antes da faixa ocupada.
- [x] **Controle de cruzamento:** automático pelo tipo das vias, sinal (duas
      fases, ciclo de Webster pelo fluxo medido, amarelo de 3 s), pare, dê a
      preferência, rotatória em três tamanhos e cruzamento sem controle com a
      regra da direita (CTB art. 29). Trocável pela ferramenta Trânsito.
- [x] **Pedestres na simulação**, em arrays como o trânsito (4 pessoas por
      agente, teto em `trafego.json`): calçada da direita, atravessam na faixa,
      no sinal ou em rua local; viagens curtas a pé. O desenho do M11 lê as
      posições deles.
- [x] **Veículos de serviço público** (ambulância, viatura, caminhão de lixo,
      bombeiro) saindo dos prédios públicos, na proporção do uso, só como
      viagem e carga no trânsito; o efeito continua pelo raio até o M15.
- [x] **Custo de rota generalizado:** segundos + pedágio x 3600 / valor do
      tempo (`rotas.valor_do_tempo_por_hora`), já com o pedágio por trecho no
      trânsito (o M18 dá a ferramenta). Respeita sentido, tipo e veículo.
- [x] **Bairro inteiro:** retângulo arrastado, cinco moldes (grade,
      quarteirões longos, radial, orgânico, ruas sem saída), quarteirão, via
      principal, via local e giro no painel; prévia ao vivo com custo e
      trechos recusados em vermelho; soltar constrói; desfazer o último devolve
      o dinheiro; zonear junto opcional.
- [x] Assets: marcações (linha do meio, tracejado entre faixas, setas da mão
      única, canteiro com meio-fio, faixa de pedestres), postes de sinal com
      a luz que troca de cor, placas de pare e preferência, rotatória com ilha,
      veículos de serviço, 21 ícones novos (`docs/ASSETS.md`).
- [x] Console: `quadra.Faixas`, `quadra.Pedestres <n>`, `quadra.Sentido`,
      `quadra.Controle`, `quadra.Sinal` (fixa ciclo e divisão), `quadra.Faixa`,
      `quadra.Bairro`, `quadra.DesfazerBairro`.
- [ ] Condicional, **não feito: viaduto e trevo.** Foi para o M19, como item
      opcional (o resto do M13 fechou, mas o tempo foi para os acertos da
      rotatória no relevo e da barra no monitor em pé).

**Testes (todos passando, 226 no total):** 21 na `Quadra.Sim.Estradas2`:
mão única (rota não anda contra, inverter inverte), conversão proibida (sem
meia-volta no cruzamento), rodovia só por rampa, calçadão recusa carro e
aceita serviço, controle automático, sinal alternando, tempo do sinal
fixado e de volta ao automático, regra da direita,
ninguém preso numa grade com sinal, pare e rotatória, carro espera o
pedestre, pedestre só atravessa avenida com faixa, pedestre bloqueia o braço,
pedágio caro desvia, bairro em grade com desfazer, os outros quatro moldes,
rotatória tirando as células de zona de cima do anel, braço da rotatória
começando dentro do anel com os dados de verdade, viatura saindo do prédio de
serviço, save com tudo isso e save de antes do M13 abrindo com sentido duplo
e controle automático. Roteiro escondido `estradas2` (fotos `e2-*` nas duas
telas, grafo são, sinal, rotatória, rampa, bairro, pedestres atravessando,
viaturas na rua) e os roteiros antigos de regressão.

**Fps:** a cena `fps` agora mede o que o plano novo pede, a cidade grande com
trânsito, pedestres (3000 grupos), chuva e noite juntos, e a grade dela
contorna a rodovia de fora (que no M13 deixou de aceitar cruzamento no meio).
A primeira medição foi com o Among Us aberto dividindo a GPU e deu de 53 a
60 (42,9 de dia), sem valor. Medida de novo com a GPU livre, já com o M14:
**91,2 fps à noite com chuva e 70,2 de dia com chuva** (`-Sem noite`), 3440 x
1440.

**Achados no caminho:** item de menu sem `tipo` (Sentido e Faixa) fazia os
dados serem recusados e a partida não começar, e o roteiro ficava esperando
para sempre (agora falha em 20 s). O disco da rotatória plano sumia debaixo
do chão no relevo; agora acompanha o terreno. A barra com dez botões passava
da tela no monitor em pé por causa da borda dos botões.

**Roteiro de teste manual (fica para o fim do M19):**

1. Cidade nova, `quadra.Populacao 100000`. Estradas: fazer uma avenida e
   cruzar com outra avenida; o cruzamento ganha sinal sozinho (postes com
   luz verde, amarela e vermelha trocando).
2. Trânsito, Rotatória M, clicar num cruzamento: vira rotatória com ilha de
   grama; as células de zona em volta somem do anel. Trânsito, Automático,
   clicar de novo: volta ao normal.
3. Estradas, Rua de mão única: setas na pista. Trânsito, Inverter sentido,
   clicar nela: as setas viram.
4. Trânsito, Faixa de pedestres, clicar no meio de uma avenida: aparece a
   faixa, e os pedestres passam a atravessar ali.
5. Estradas, Calçadão: pista clara, sem faixa de carro; carro comum não
   entra, ambulância entra.
6. Estradas, Rodovia urbana e Rampa: a rodovia só aceita ligação por rampa
   no meio.
7. Bairro, Orgânico, arrastar um retângulo: prévia com custo; soltar
   constrói; "Desfazer o último bairro" devolve o dinheiro. Com "Zonear
   junto", as principais saem comerciais e as locais residenciais (no molde
   grade metade das vias é principal; dizer se ficou comércio demais).
8. Abrir um save antigo (de antes desta versão): abre, tudo de mão dupla.
9. No monitor em pé: a barra de baixo com os dez botões cabe inteira.

---

## M14: Classes, escritório, níveis, lotes e o motor de desbloqueio

**Feito em 30/10/2026 (versão 7.0.0); o teste manual fica para o fim do M19.**
Desenho: `DESIGN.md` seções 24 e 28.

- [x] **Zona de escritório** (`zonas.json`, papel `escritorio`): vagas de
      classe média e alta, demanda pelos trabalhadores de média e alta sem
      vaga. Liberada no marco Cidade pelo motor de desbloqueio.
- [x] **Três classes** de morador. Cada prédio de moradia é de uma classe
      (decidida quando nasce); demanda de moradia por classe.
- [x] **Emprego com classe mínima**, de cima para baixo: ninguém pega vaga
      acima da classe; desemprego por classe.
- [x] **Felicidade, imposto e migração por classe:** a faixa de imposto (M9)
      passou a ser a classe de quem mora; a felicidade usa o desemprego da
      classe; cada classe vem pela cidade só enquanto tem vaga para ela.
- [x] **Onde cada classe mora, emergente:** nota de cada classe para o lugar
      (valor, poluição, ruído, indústria, comércio e serviço perto, e uma
      parte fixa), pesos no `economia.json`; a classe sorteada é proporcional
      à demanda dela vezes e^nota. **Camada nova de ruído** (trânsito,
      indústria, comércio), acumulando e espalhando como a poluição.
- [x] **Níveis 1 a 5 com tipos por classe** (19 tipos novos no fim do
      `predios.json`, porque o save guarda o índice do tipo), nível de nascer
      por marco (`nivel_de_nascer`) e nível máximo por marco (`nivel_maximo`
      no `progressao.json`). Serviços exigidos por nível no
      `valor_terreno.json`.
- [x] **Lote de N x M células**: o nível de cima pode pedir lote maior; o
      prédio junta as células vizinhas livres da mesma faixa e zona.
      Profundidade máxima continua 4.
- [x] **Subir de nível reconstruindo**: com valor, serviços, demanda da classe
      e marco, por 10 dias; outro tamanho demole e reconstrói; quem morava
      procura casa da classe ou vai embora. Arranha-céu só com valor alto;
      senão, mansão.
- [x] **Carro por classe** (`fracao_com_carro`): guardado e no painel.
- [x] **Motor de desbloqueio unificado** (`Unlocks`): requisito por marco,
      população, prédio funcionando (trava liberado) e governo (ao vivo). Os
      marcos e as políticas viram requisitos dele sem mudar o que liberam; o
      `desbloqueios.json` acrescenta (o escritório pede o marco Cidade). Save
      antigo mantém o que o marco liberou.
- [x] Mapas: classe de quem mora, nível dos prédios e ruído (o de valor do
      terreno já existia).
- [x] Assets: quatro estilos novos na gramática (cabana, mansão com piscina e
      jardim, conjunto habitacional, arranha-céu em degraus), cores e paredes
      do escritório, ícone do escritório.
- [x] Console: `quadra.Classe x y [classe]` (sem classe, mostra a nota de cada
      uma no lugar), `quadra.SubirNivel x y`, `quadra.Liberar tipo:id` e
      `quadra.Predio x y tipo` (põe um tipo escolhido, para ver os estilos).

**Testes (todos passando, 234 no total):** `Quadra.Sim.Classes` (8): vaga só
para a classe igual ou acima e a demanda da classe com vaga, a baixa perto da
indústria e a alta perto dos serviços com os dados de verdade (sorteio de 600
lugares: alta 63 contra 176), subida que junta células num lote maior,
desaloja e realoja na casa da classe, lote ocupado não sobe, nível de nascer
pelo marco, desbloqueio por prédio (trava), por população e por governo (ao
vivo), save com o liberado à mão e save de antes do M14, save com a classe e
o ruído. Sonda de balanço de dois anos com classes (`Quadra.Sim.Balance`:
150 da baixa, 152 da média, 8 da alta, mês no azul). Roteiro escondido
`classes` (mapas de classe, nível e ruído; vitrine com um prédio de cada
tipo novo; escritório bloqueado até o marco).

**Fps:** a cidade grande com trânsito, pedestres, chuva e noite, 3440 x 1440,
GPU livre: 91,2 à noite e 70,2 de dia.

**Ajustes de balanço:** a cabana tem 2 domicílios (com 1, a cidade inicial
parava em 181 moradores); a alta tem nota fixa de -1,2 (rara onde não há
nada); o valor mínimo dos níveis ficou `[0, 50, 66, 69, 71]` (o máximo de
valor com os quatro serviços é 72).

**Achado no caminho:** com o M14 a moradia só sobe com demanda da classe
dela; numa cidade só de casa, sem emprego, nada sobe (o teste antigo de
nível ganhou essa nota).

**Roteiro de teste manual (fica para o fim do M19):**

1. Cidade nova: o Zoneamento tem Escritório com cadeado ("Cidade, 2.000
   hab."). `quadra.Populacao 2000`: o cadeado sai.
2. Faça um bairro grande com indústria num lado e os quatro serviços do
   outro. Mapas, Classe de quem mora: amarelo (baixa) perto da indústria,
   roxo (alta) perto dos serviços.
3. O painel de cima mostra "Baixa · média · alta · com carro".
4. `quadra.AvancarDias 40`: Mapas, Nível dos prédios fica mais verde; casas
   viram prédios maiores juntando os lotes do lado.
5. `quadra.Predio x y arranha_ceu` (e `mansao`, `conjunto_grande`,
   `cabana`) numa rua zoneada vazia: os estilos novos.
6. Mapas, Ruído: aparece perto das avenidas e da indústria.
7. Abrir um save da 6.0.0: abre, e o que estava liberado continua.

---

## M15: Comércio e serviços (feito, 8.0.0)

Desenho: `DESIGN.md` seção 25 (com o "como ficou").

- [x] **Tipos de comércio** que a zona comercial faz nascer pela demanda das
      classes em volta: mercadinho, mercado, farmácia, restaurante, academia,
      posto de gasolina, supermercado, shopping. Cada um com classe de
      cliente, lotação, empregos e tráfego; shopping e supermercado pedem
      frente para avenida.
- [x] **Alcance por caminho:** serviço atende quem está até a distância dele
      andando pela rede (não mais em linha reta), o mesmo cálculo que a escola
      usa no M17.
- [x] **Serviços novos:** hospital (o posto fica), cadeia (aumenta a
      capacidade da polícia), usinas de tipos diferentes (carvão, gás, solar,
      eólica) com poluição e custo diferentes, tratamento de esgoto (rede como
      a água; sem ele, poluição e saúde pior), aterro e reciclagem (o lixo
      tem para onde ir; aterro enche), parques e praças (felicidade e valor
      do terreno), correios, biblioteca. Cemitério vai para o M17, com a
      idade e a morte.
- [x] Assets: comércio novo, serviços novos, ícones. Dez estilos novos na
      gramática (usina a gás e a carvão, solar, eólica, tratamento de esgoto,
      hospital, aterro, parque, praça e posto de gasolina), estilos do
      comércio novo e 12 ícones (62 no total).
- [x] Console: `quadra.Comercio x y` (o peso de cada tipo na célula) e
      `quadra.Comercio tipo` (resumo), `quadra.Alcance x y` ou
      `quadra.Alcance prédio` (quantos alcança e atende) e `quadra.Alcance`
      sozinho (o caminho do lixo de ontem).
- [x] Mapas novos: esgoto, parques e praças, correio e biblioteca.

**Testes:** comércio nasce pelo cliente certo; alcance por caminho (rio sem
ponte corta o atendimento); cada serviço novo faz o que promete; aterro enche;
save; sonda de balanço.

**Feito (todos passando, 244 no total):** `Quadra.Sim.Services2` (10): o
alcance anda pela rede (rua sem ligação não é atendida a 80 m em linha reta,
e é depois de ligar, só até 400 m pela rede), a cadeia soma o reforço às
delegacias, carvão polui e faz barulho e solar não, sem esgoto a casa polui e
com tratamento para, o lixo vai para fora e custa, o aterro enche e a
reciclagem tira uma parte (e o save guarda o aterro), parque cobre e
valoriza, escritório só passa do nível 2 com correio, biblioteca e correio
cobrem, o peso de cada tipo de comércio pelas classes em volta, a avenida e a
concorrência, e o save de antes do M15 (prédios v3, economia v4). A sonda de
balanço de dois anos continua no azul com o esgoto cobrado desde o começo.
Roteiro escondido `servicos2` (mapas de esgoto, lazer e poluição; vitrine
com os 13 prédios públicos e os 10 tipos de comércio; o lixo chegando ao
aterro; pelo menos quatro tipos de comércio nascendo sozinhos).

**Fotos e fps (feitos já com o M16 no código):** a cena `servicos2` passa nas
duas resoluções (a primeira rodada achou dois erros só dela, pontos de teste
dentro do asfalto da avenida, e a eólica com as pás no eixo errado, corrigida
na 9.0.0). Na hora de fechar o marco ele estava jogando, e por isso as fotos
ficaram para depois.

**Achado no caminho:** a rotina antiga dos serviços tratava o transporte
(estação, porto) como serviço de alcance; agora ele fica fora do cálculo de
alcance, como já era no trânsito.

**Roteiro de teste manual (fica para o fim do M19):**

1. `quadra.Populacao 100000` e um bairro com casas e comércio: o comércio
   novo aparece sozinho (mercadinho, farmácia, restaurante, academia) e o
   posto e o shopping só na avenida.
2. `quadra.Comercio x y` numa célula comercial: o peso de cada tipo.
3. Serviços, Saúde: Hospital; Polícia: Cadeia. Ponha uma delegacia numa rua
   sem ligação com o bairro: Mapas, Polícia não pinta o bairro. Ligue as
   ruas: pinta até onde dá pelo caminho.
4. Utilidades: as quatro usinas. Mapas, Poluição: a de carvão suja tudo em
   volta, a solar não.
5. Mapas, Esgoto: vermelho. Ponha um Tratamento de esgoto: fica verde e a
   poluição das casas some aos poucos.
6. Ponha a coleta de lixo sem aterro: o orçamento mostra "Lixo levado para
   fora". Ponha um Aterro: a despesa some, e `quadra.Alcance` mostra o aterro
   enchendo; uma Reciclagem diminui o que entra nele.
7. Parque e praça: Mapas, Parques e praças pinta em volta, e o valor do
   terreno sobe.
8. Escritório parado no nível 2 até ter Correios perto.
9. Abrir um save da 7.0.0: abre, e o esgoto e o lixo começam do zero.

---

## M16: Transporte público (ônibus) (feito, 9.0.0)

Desenho: `DESIGN.md` seção 26 (com o "como ficou").

- [x] **Linhas e pontos:** o jogador põe pontos na calçada e desenha a linha
      (sequência de pontos), com garagem; ônibus é veículo do trânsito, com
      lotação, frequência pela quantidade de ônibus, tarifa e custo.
- [x] **Escolha de modo:** quem não tem carro vai a pé até o ponto (até uma
      distância em dados) e pega o ônibus; quem tem escolhe pelo custo
      generalizado. Sem ônibus ao alcance, quem não tem carro não chega e
      conta como emprego perdido.
- [ ] Faixa exclusiva de ônibus como opção de via, se couber. **Não coube:**
      mexe na escolha e na troca de faixa do trânsito inteiro; foi para os
      opcionais do M19.
- [x] Painel de linhas: passageiros, lotação, receita e custo (embaixo do menu
      Transporte, com menos e mais ônibus e apagar). Mapa dos pontos de ônibus.
- [x] Assets: ponto (abrigo, poste e placa da cor da linha), garagem (estilo
      novo na gramática), ônibus com a cor da linha, ícones (ponto, linha,
      garagem). Carro comum não sorteia mais a forma de ônibus com o ônibus
      ligado.
- [x] Console: `quadra.Ponto x y`, `quadra.Linha x1 y1 x2 y2 ... [onibus]`,
      `quadra.Onibus linha n` e `quadra.Linhas`.

**Testes:** passageiro sem carro usa o ônibus; ônibus cheio deixa gente no
ponto; tarifa entra no orçamento; rota respeita sentido e faixa; save.

**Feito (todos passando, 250 no total):** `Quadra.Sim.Transit` (6): sem carro e
sem ônibus a viagem longa se perde e com a linha a pessoa vai de ônibus e
chega (a eficiência volta a subir; tarifa cobrada igual a quem embarcou e o
mês projeta a média), ônibus cheio deixa gente no ponto e quem espera demais
desiste, a rota nunca pega a contramão da mão única nem o calçadão e volta
pela rua de cima, save com ônibus andando e gente esperando volta igual e
segue igual por 600 passos, tirar ponto encurta a linha e com um ponto só ela
some (sem ônibus sobrando na rua), trânsito v2 abre, e linha sem garagem, com
ponto repetido ou ônibus demais é recusada. A sonda de balanço de dois anos
continua no azul com o ônibus ligado. Roteiro escondido `onibus` (11 pontos,
duas linhas, 7 ônibus, mapa dos pontos, ônibus na avenida e no ponto, garagem
e o painel das linhas).

**Regressão e fps:** todas as cenas nas duas resoluções passam. Duas cenas
antigas foram atualizadas: a `servicos` escolhe a delegacia pelo id (desde o
M15 há usinas antes dela na lista) e a `gente` não exige mais carro com cara
de ônibus. Fps da cidade grande (trânsito, pedestres, chuva e noite), 3440 x
1440, RTX 3060 livre: média 84,1, pior 1% em 32,5 ms.

**Fotos na GPU integrada (pedido dele no meio do M16):** cena só de imagem
roda no vídeo integrado do processador (`fotografar.ps1 -Placa auto`), com
teto de 8 fps, qualidade baixa e metade da resolução de render
(`-QuadraLeve`), medida de 44% de uso médio e uns 2 GB de RAM; a RTX 3060 só
mede fps, e só livre. A compilação passou a usar no máximo 6 compiladores.

**Achado no caminho:** a usina eólica do M15 tinha as pás girando no eixo
errado (apareciam em pé ao lado da torre). Corrigido.

**Roteiro de teste manual (fica para o fim do M19):**

1. Cidade nova até o marco Povoado: o menu Transporte ganha Ponto de ônibus,
   Linha de ônibus e Garagem de ônibus.
2. Ponha a garagem, depois pontos nas calçadas (clique de novo num ponto
   tira). O abrigo aparece com a placa cinza.
3. Linha de ônibus: clique nos pontos na ordem e de novo no último. A placa
   ganha a cor da linha e os ônibus saem da garagem com essa cor.
4. Embaixo do menu Transporte, o painel mostra a linha: ônibus, intervalo,
   passageiros, receita, custo, lotação e quem espera. "Mais ônibus" e
   "Menos ônibus" mudam a frota; "Apagar" tira a linha.
5. Mapas, Pontos de ônibus: azul onde dá para ir a pé até um ponto com linha.
6. Orçamento (B): linhas novas de tarifa e de ônibus no mês.
7. Abrir um save da 8.0.0: abre, sem pontos nem linhas.

---

## M17: Educação (feito, 10.0.0)

Substitui qualquer escola ou exigência de educação anterior (hoje não há
nenhuma). Desenho: `DESIGN.md` seção 27.

- [x] **Coortes:** cada prédio residencial guarda quantos moradores tem por
      faixa de idade e nível de educação (nenhuma, fundamental, médio,
      superior, pós). Nascimento, envelhecimento e morte em ritmo de jogo em
      dados; cemitério.
- [x] **Imigrante chega com educação** sorteada por classe e oferta da cidade,
      na migração que já existe (sem segundo sistema). **A conexão de origem
      não entrou:** a migração do M10 não sabe por qual conexão cada um chega.
- [x] **Escolas:** fundamental, médio, faculdade e universidade (só ela forma
      pós), com capacidade, alcance por caminho, custo, manutenção, empregos e
      tráfego. Públicas (o jogador constrói, gratuitas) e privadas (nascem
      sozinhas onde há demanda sem vaga e renda para pagar, cobram
      mensalidade). Matrícula na mais perto com vaga dentro do alcance; a
      viagem é a pé ou de ônibus.
- [x] **Vaga com educação mínima** além da classe mínima; vaga sem gente
      qualificada fica aberta e custa produtividade; produtividade de
      escritório e indústria sobe com a educação média; educado sem vaga
      emigra com o tempo.
- [x] **Imposto de renda por nível de educação** no Orçamento, substituindo a
      faixa de renda pelo nível da casa. Decisão de estudar pelo ganho líquido
      esperado contra o custo e o tempo, só com vaga ao alcance.
- [x] Overlays: educação predominante, cobertura de cada tipo de escola, vagas
      livres. Painel de educação (população por nível, matrícula, vagas,
      empregos abertos por nível, emigração de educados).
- [x] Assets: escolas por nível, públicas e privadas, cemitério, ícones.
- [x] Console: `quadra.Educacao x y faixa nivel n` (sem nada, o resumo; com
      x y, a coorte da casa), `quadra.EscolaPrivada x y [etapa | desapropriar]`
      e `quadra.AnosDeMatricula n`.

**Testes:** alcance por caminho; capacidade e matrícula; envelhecimento e
formatura nos números certos; decisão de estudar com elasticidade ao imposto
(baixar o imposto do superior em relação ao do fundamental aumenta a procura
e, com o tempo, a educação média e a receita; imposto alto demais ou falta de
vaga derrubam); escola privada nasce só com demanda e renda; fuga de cérebros;
save; fps com coortes na cidade grande.

**Feito (todos passando, 259 no total):** `Quadra.Sim.Education` (9): o
alcance da escola anda pela rede, a matrícula para na capacidade,
envelhecer e formar dão os números certos (conta fechada de um dia e de um
ano), a decisão de estudar responde ao imposto (chance de 0,82 neutra, 0,89
com -10 e 0,59 com +20 no superior; em quatro anos, 94 formados contra 70),
sem escola ninguém forma e a privada só nasce com demanda e renda (e
desapropriar paga a indenização e tira o prédio), fuga de cérebros, a vaga
pede educação, cemitério (cheio volta a faltar) e save com coortes e
matrícula volta igual e segue igual. Sonda de balanço de dois anos com
educação: no azul (+1.489 no começo, +250 no fim; a cidade de teste só tem
escola fundamental, então a geração com médio vai rareando). Roteiro
escondido `educacao` (escolas de cada etapa, privada, cemitério, mapas de
educação, escola e vagas, vitrine e o painel).

**Regressão e fps:** todas as cenas nas duas resoluções passam. Fps da cidade
grande com coortes (trânsito, pedestres, chuva e noite), 3440 x 1440, RTX
3060 livre: média 88,8, pior 1% em 39 ms.

**O que mudou no balanço:** a renda da casa é relativa ao salário do
fundamental e a produtividade conta acima do fundamental (relativo ao médio,
toda cidade começava perdendo); a vaga que aceita qualquer um não puxa
imigrante sem estudo.

**Roteiro de teste manual (fica para o fim do M19):**

1. Cidade nova: o menu Educação tem Escola fundamental e Cemitério; médio no
   Povoado; faculdade com Cidade e uma biblioteca; universidade com Cidade
   grande e uma faculdade.
2. Com o menu Educação aberto, o painel mostra crianças, jovens, adultos e
   idosos, os adultos por estudo, as vagas abertas por educação, quem foi
   embora e o cemitério; e cada etapa com quem estuda, quem quer e as vagas.
3. Mapas: Educação de quem mora, Escola fundamental, Ensino médio, Faculdade
   e universidade, Pós-graduação e Vagas abertas.
4. Sem cemitério, o painel avisa "falta lugar" e a felicidade cai; com ele,
   some.
5. Orçamento (B), Impostos: as três faixas de renda viraram cinco faixas por
   educação. Imposto baixo no superior: no painel, "seguem estudando" do
   superior sobe.
6. `quadra.AnosDeMatricula 10`: a educação dos adultos sobe onde há escola.
7. Bairro de classe média com muita criança e sem escola: em uns dias nasce
   uma escola particular sozinha; no painel, "Desapropriar" paga e tira.
8. Abrir um save da 9.0.0: abre; a idade e a educação de cada casa saem da
   chegada no primeiro dia.

---

## M18: Prédios públicos que liberam, pedágio e condomínio (feito, 11.0.0)

Desenho: `DESIGN.md` seções 28 e 29.

- [x] **Prédios que liberam**, em cima do motor do M14: prefeitura (impostos
      avançados, políticas, troca de governo), banco (empréstimos e juros,
      sistema novo), quartel (exército); tabela completa no `DESIGN.md`. O
      orçamento básico continua livre; o que um save antigo já tinha
      continua liberado.
- [x] **Pedágio:** cabine em trecho de via, tarifa por tipo de veículo, receita
      no orçamento, capacidade e fila (pode engarrafar); o motorista escolhe
      pagar pelo custo generalizado, com valor do tempo por classe.
- [x] **Condomínio:** distrito desenhado com muro, portaria e vias internas
      privadas; só média e alta; mensalidade definida no distrito, imposto
      sobre ela no Orçamento; segurança e coleta próprias (o lote conta como
      coberto), custo saindo da mensalidade. Sem escola própria (motivo no
      `DESIGN.md`).
- [x] Assets: prefeitura, banco, quartel, cabine, muro e portaria, ícones.

**Testes:** liberação por prédio; empréstimo e juros; rota paga só quando
compensa e com valor do tempo por classe; fila na cabine; condomínio só com
média e alta, coberto sem delegacia, mensalidade e imposto no mês; save;
encaixe da borda do condomínio na calçada (`CivicSpec`, 6 testes). Total:
265 testes passando. Cena de fotos `governo`.

**Onde ficou diferente do desenho:**

- O condomínio é um retângulo, não um polígono, e a borda **encaixa na
  calçada** da rua paralela mais perto (até um lote de distância). Desenhado
  por cima dos lotes, o muro passava por dentro das casas e ficava invisível.
- A cobertura do condomínio é tudo ou nada: com mensalidade a partir do custo
  por domicílio (`economia.json`, `condominio.custo_por_domicilio`) o lote é
  coberto de polícia e lixo; abaixo, não. O desenho pedia cobertura
  proporcional.
- A cabine cobra na posição dela no trecho (o veículo para, paga e espera a
  vez), não na entrada do trecho. A rota conta a tarifa só se passa pela
  cabine, inclusive no começo e no fim da viagem.
- Valor do tempo: 30 por hora (`trafego.json`), vezes 0,5 / 1 / 2,5 pela
  classe. A tarifa de 3 vale uns 6 minutos para a classe média: numa grade de
  ruas ninguém paga, todo mundo desvia. Pedágio rende onde não há desvio
  (ponte, rodovia, a única ligação de um bairro).
- Escola de condomínio não entrou (motivo no `DESIGN.md`).
- Achado no caminho: quando nenhum tipo da classe sorteada cabia no valor do
  lugar, o crescimento caía em qualquer classe; agora tenta a mesma classe
  ignorando o valor mínimo antes (sem isso, casa da classe baixa nascia dentro
  do condomínio).

**Regressão e fps:** as 26 cenas em 3440 x 1440 e as de interface (hud, menus, idiomas, clique, governo) em 1080 x 1920 passam, na RTX 3060. A regressão achou a cadeia faltando na vitrine do `servicos2` (agora pede tribunal) e, nos logs, dois roteiros antigos com comando recusado (`zonas` sem a avenida, `politica` sem usina): os três corrigidos. Fps da cidade grande (trânsito, pedestres, chuva e noite), 3440 x 1440: média 89,0, pior 1% em 38 ms.

**Achado no save:** abrir um save de versão antiga por cima de uma partida herdava dela a tarifa de ônibus (desde o M16), as faixas de imposto por educação (desde o M17) e o imposto do condomínio; os `else` da leitura estavam na ordem errada e não rodavam. Corrigido, com teste no `CivicSpec`.

**Roteiro de teste manual (fica para o fim do M19):**

1. Cidade nova: Orçamento (B), aba Políticas avisa "Ainda travado" com o que
   falta (prefeitura, quartel); a aba Banco diz que o banco não abriu; os
   impostos extras (faixas, importação, exportação) aparecem travados.
2. Menu Governo: prefeitura no Povoado; com ela funcionando (energia e água),
   governo, políticas e impostos extras liberam. Quartel no Bairro (pede a
   prefeitura); banco e tribunal na Cidade; a cadeia pede o tribunal.
3. Banco funcionando: aba Banco do Orçamento com três ofertas; "Pegar" põe o
   dinheiro no caixa; a parcela aparece no Resumo ("Parcelas de empréstimo") e
   sai todo mês; "Quitar" paga o resto de uma vez.
4. Trânsito, Pedágio: clicar numa rua põe a cabine (5.000); clicar de novo
   tira. Numa ligação sem desvio, os carros param na cabine, pagam e fazem
   fila; o Resumo mostra "Pedágios".
5. Zoneamento, Condomínio: arrastar por cima de um quarteirão de casas; a
   prévia encosta nas calçadas; soltar constrói o muro com portaria onde a
   rua entra. Dentro só nasce casa média e alta. O painel embaixo do menu
   mostra o tamanho, os domicílios, a mensalidade e se ela paga a segurança;
   "Mensalidade −" até abaixo de 15 tira a cobertura.
6. Impostos: "Imposto sobre a mensalidade dos condomínios"; o Resumo mostra
   "Imposto sobre condomínios".
7. Abrir um save da 10.0.0: governo, políticas e impostos continuam
   liberados (quem já tinha continua tendo).

---

## Ajustes de jogabilidade (pedido dele em 31/10/2026)

Depois de jogar a 11.1.0 ele mandou sete itens. Plano aprovado em três
entregas, nesta ordem, cada uma com commit e backup: **A** (itens 1, 2, 3 e 7:
trava, avenida, subida de nível e dia e noite, 11.2.0), **B** (itens 4 e 5:
dificuldade e sandbox, 11.3.0) e **C** (item 6: tela de criação do mundo,
12.0.0). O M19 (fechamento) fica para depois delas.

### Diagnóstico da trava (item 1)

A sonda `QuadraDiag.Trava` (`Tests/DiagnosticSpec.cpp`, fora da suíte normal;
`testar.ps1 -Filtro QuadraDiag`) monta 6 x 6 quarteirões com os dados de
verdade e roda quatro anos, gravando o dia a dia em
`Saved/QuadraDebug/diagnostico-*.csv`. Como na partida dele (uma usina, uma
estação de água, sem esgoto, os serviços do bairro de uma vez): no dia 90, 157
prédios subiram no mesmo dia, a energia foi de 622 para 984 (capacidade 800),
181 prédios foram abandonados e a população caiu de 1181 para 593, parando em
uns 1300. O log da partida dele mostra o mesmo (113 subidas num dia, depois 96 e
36 abandonos). O escritório travado mostrava demanda 1,00 o tempo todo, mas a
trava era energia e água. Vagas livres em zero em toda classe e nível, como ele
viu. Também: 35 extrativas esgotaram em uns 5 minutos de jogo, e nenhum aviso
na tela dizia que a energia estava no limite.

### A: 11.2.0

- [x] Subida de nível só com folga de energia e água na rede para o consumo
      novo; prédio novo também (o vai e vem de abandonos sumiu).
- [x] Freio: um nível por vez, 40 dias em cada nível, um por quadrado de 128 m
      a cada 15 dias, 2% da cidade por dia; nível máximo por marco (Povoado e
      Bairro 2, Cidade 3, Cidade média e grande 4, Metrópole 5); a Torre virou
      nível 4.
- [x] Valor do serviço cheio até 40% do alcance e caindo suave até a borda.
- [x] Desalojado procura casa antes da migração, de qualquer classe se não
      houver da dele.
- [x] Lote com peso (área densa atrai menos) e casa baixa na borda rala.
- [x] Zona travada sem demanda, o escritório travado passa as vagas ao comércio
      e à indústria, e a HUD mostra o que falta para liberar. Escritório no
      Bairro (800).
- [x] Avenida com 1000 habitantes (aviso quando libera).
- [x] Avisos de energia, água e esgoto, e de zona com demanda e sem lote livre.
- [x] Extrativas com estoque dez vezes maior.
- [x] Ciclo de luz dobrado, noite com um terço, chance de chuva e neve pela
      metade (peso recalculado mês a mês).
- [x] Testes (`Quadra.Sim.Jogabilidade`): a trava da partida dele (uma usina,
      escritório travado perto de 1000, serviços de uma vez: a população não cai,
      nenhum abandono, energia dentro da capacidade, nenhum desalojado vai
      embora), a demanda do escritório travado, a subida um nível por vez com
      prazo e freio por quadrado, e o desalojado achando casa de outra classe.
- [x] Sonda depois: como na partida dele, 0 abandonos e a energia em 800 de
      800 (o aviso de energia no limite aparece); com o jogador atento a cidade
      cresce até encher a área pintada (2463 moradores em 6 x 4 quarteirões de
      moradia), e o aviso de falta de lote aparece.
- [x] Regressão: 271 testes; as 26 cenas em 3440 x 1440 e as de interface em 1080 x 1920 na 3060; fps da cidade
      grande 82,9 de média à noite fechada (pior 1% em 28,7 ms), igual à 11.1.0 (82,2). A cena ps media às 21h, que era noite com o pôr do sol às 18 e agora é o crepúsculo (sol no horizonte e luzes acesas, 63 fps); ela passou a medir duas horas depois do pôr do sol do isual.json. O crepúsculo fica acima dos 60 e entra na passada de otimização do M19.

**Roteiro de teste manual da 11.2.0** (o dele):
1. Cidade nova, uma usina e uma estação de água, bairro grande pintado. Perto
   dos 800 moradores, a barra de avisos diz "Energia no limite" e nada mais
   nasce até pôr outra usina; nenhum prédio é abandonado.
2. Embaixo das barras de demanda, "Escritório: liberado no marco Bairro";
   no Bairro o aviso de marco cita a zona escritório.
3. Com 1000 habitantes, aviso "Avenida com 1000 habitantes".
4. Pôr delegacia, bombeiros, saúde e lixo de uma vez num bairro cheio: as
   casas sobem aos poucos, uma por quarteirão de cada vez, sem demolir a área.
5. Pintar só um pedaço de moradia e esperar encher: aviso "Residencial tem
   demanda e nenhum lote livre".
6. O dia dura uns 16 minutos em 1x, a noite um terço, e chove bem menos.

### B: 11.3.0

- [x] `dificuldade.json` com Fácil, Normal e Difícil; os dez multiplicadores
      em `FWorldOptions::ApplyTo`, sobre uma cópia dos dados.
- [x] Sandbox com cinco chaves (dinheiro infinito, tudo liberado, todos os
      terrenos, sem fim de jogo, clima e hora); sandbox não vira carreira nem o
      contrário (DESIGN seção 31).
- [x] Seção `MUND` no save; save antigo abre Normal e carreira.
- [x] Pausa com nome, dificuldade, modo e semente; painel de clima e hora;
      `quadra.Mundo`.
- [x] Testes (`Quadra.Sim.Mundo`): os multiplicadores sobre os dados, a
      receita do mês em dobro e o dinheiro em triplo, o sandbox (caixa parado,
      obra de graça, tudo liberado, todos os terrenos, sem falência depois de
      meses no vermelho, clima e hora), e as opções no save e no save antigo.
- [x] Cena `mundo` (difícil, sandbox, neve, painel aberto, pausa); menus e
      idiomas em 1080 x 1920 sem texto cortado; 275 testes.

**Roteiro de teste manual da 11.3.0:** no console, `quadra.Mundo dificil`: a
rua custa mais, o caixa começa menor, a pausa diz "dificuldade Difícil, modo
carreira". Depois `quadra.Mundo sandbox`: caixa "infinito", tudo liberado,
todos os terrenos, e o botão "Clima e hora" muda o tempo e a hora. Salvar e
carregar mantém tudo. (A tela de criação do mundo, na parte C, troca o console.)

### C: 12.0.0

- [x] Tela de criação do mundo no lugar do "novo jogo direto": nome, semente
      (sortear, copiar), tamanho do mapa (3, 5 ou 7 terrenos por lado), relevo
      (normal, planície, montanhoso, com rio, com lagos; litoral e ilhas
      ficaram de fora porque o gerador não tem mar), recursos, clima (duração
      do ciclo, parte da noite, chuva, neve), dificuldade com Personalizado e
      modo com as chaves do sandbox.
- [x] Prévia do mapa gerada em segundo plano (o mapa inteiro em uns 0,4 s) e
      atualizada quando as opções mudam; clique escolhe o terreno inicial.
- [x] Terreno inicial em qualquer lugar da grade: planalto, área seca,
      rodovia de fora e câmera vão com ele; vai no save pelas opções.
- [x] Lado a lado na tela larga, empilhada no monitor em pé; alemão sem corte.
- [x] Testes: mapa 3 x 3 com o terreno do canto (planalto, rodovia, save);
      cena `criacao` (prévia, alemão com Personalizado e sandbox abertos,
      mapa pequeno, a cidade começando no canto). 276 testes; menus, clique e
      idiomas nas duas telas; fps da cidade grande 81,5.

**Roteiro de teste manual da 12.0.0:** menu principal, "Cidade nova". Mudar a
semente e ver a prévia trocar; "Copiar" e colar em outro lugar; mapa pequeno e
grande; relevo montanhoso e planície; clicar num terreno do canto da prévia e
"Começar": a câmera abre nele e a rodovia de fora chega nele. Dificuldade
Personalizado e mudar o dinheiro inicial; modo Sandbox e desligar uma chave.
Salvar, carregar e ver a pausa dizer o nome, a dificuldade e o modo.

---

## M19: Fechamento

O antigo M12, com o estado de todos os marcos.

- [ ] Save e load final de todo o estado (relevo, terraplanagem, terrenos,
      recursos, comércio, felicidade, governo, migração, hora, clima, faixas,
      sentido, sinais, lotes, classes, níveis, coortes, matrículas, escolas
      privadas, linhas, condomínios, pedágios, desbloqueios), com o teste de
      ida e volta da cidade grande e os formatos antigos abrindo. **Na
      11.1.0:** a cidade grande do `SaveSpec` ganhou condomínio, duas cabines
      e um empréstimo; e o `CivicSpec` confere que a economia de um save das
      versões 5, 6 e 7 não herda nada da partida aberta.
- [ ] Passada de otimização com números antes e depois, na cidade grande
      (vários terrenos, trânsito e pedestres cheios, ônibus, chuva, noite),
      3440 x 1440. Entram os dois candidatos do antigo M7 (sombra dos carros,
      reconstrução de pedaço por camada com orçamento de tempo).
- [ ] Limpeza da dívida técnica abaixo.
- [ ] Adiados do M7: terraplanagem no menu Terreno, túnel e nível de detalhe
      no relevo (se a medição pedir).
- [x] Painel do cruzamento na tela (tempo do sinal: ciclo e divisão). No M13
      isso existe só pelo console (`quadra.Sinal`). **Feito na 11.1.0:** o
      controle de cruzamento lembra o último cruzamento clicado (anel na
      tela), e embaixo do menu Trânsito o painel mostra ciclo, verde de cada
      fase e se é automático, com botões de ciclo ±5 s, verde ±5% e
      Automático. Foto e conferência na cena `estradas2`.
      **Regressão da 11.1.0:** as 26 cenas em 3440 x 1440 e as de interface
      em 1080 x 1920 passam; fps da cidade grande 88,2 de média (pior 1% em
      38,5 ms). Ela pegou dois problemas do conserto da grade antes do
      commit: buraco na profundidade quando a célula tomada tinha prédio
      atrás (agora é tudo ou nada) e a cena `onibus` com viagens de menos
      para a conta (roda em 10x durante as fotos).
- [ ] Opcional, adiado do M16: **faixa exclusiva de ônibus** como opção de
      via (avenida e avenida larga), se o resto do M19 fechar medido.
- [ ] Opcional, adiado do M13: **viaduto e trevo** (cruzar em desnível, sem
      nó, reaproveitando o perfil da ponte; trevo como molde de rampas), se o
      resto do M19 fechar medido.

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
- ~~**M2, rua feita depois das transversais fica sem frente**~~ (achado do
  M5, acima). **Resolvido na 11.1.0:** a célula mais rasa (mais perto da rua
  dela) ganha da mais funda e vazia de outra rua (`FZoneGrid::TakeFromDeeper`),
  levando a zona; a coluna funda sai dali para trás. Cada pedaço do quarteirão
  fica com a rua mais perto. Célula com prédio e célula de fundo igual não
  mudam (frente contra frente, a mais antiga fica: as esquinas). Na grade
  inicial do `BalanceSpec` (4 x 4 ruas feitas uma a uma): 125 prédios em vez
  de 96 e 369 moradores em vez de 353. Teste no `ZoningSpec`.

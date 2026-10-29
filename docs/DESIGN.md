# Quadra: design técnico

City builder original na **Unreal Engine 5.8** (C++). Este arquivo diz como o
jogo é montado e por quê. O que entra em cada marco está no `ROADMAP.md`.

Escrito em 29/10/2026 e aprovado no mesmo dia. O M0 está feito; onde a
implementação mudou alguma coisa do plano, o texto abaixo já diz como ficou.

---

## 1. Ambiente conferido

Conferido no PC dele em 29/10/2026, não suposto:

| Item | Valor | Onde |
|---|---|---|
| Unreal Engine | **5.8.4** (CL 58902052, build da Epic) | `C:\Program Files\Epic Games\UE_5.8` |
| Compilador | Visual Studio **Build Tools 2022 17.14.39**, workload VCTools | `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` |
| Windows SDK | 10.0.26100.0 | `Windows Kits\10` |
| SDK do .NET Framework 4.8 | instalado (o `cata-orbes` precisou dele para compilar) | Build Tools |

Lições do `cata-orbes` (primeiro projeto Unreal da pasta, mesmo dia) que este
projeto herda sem redescobrir:

- **Smart App Control:** a DLL do jogo às vezes é barrada (erro 4551). O
  `cata-orbes` resolveu com `checar_dll.py` + recompilar com outro carimbo. O
  Quadra copia esse mecanismo no M0.
- **Plugin `Fab` desligado no `.uproject`** (as regras pré-compiladas da 5.8
  não têm o `FabToolset` e a compilação morre) e `AndroidFileServer` desligado.
- **Sem `.exe` empacotado:** o SAC barra executável novo. O jogo roda por
  `UnrealEditor.exe Quadra.uproject -game`.
- **Teste visual só escondido:** `-RenderOffscreen -ForceRes` (sem `-ForceRes`
  a Unreal baixa a resolução sozinha).

---

## 2. Princípios

1. **Tudo em C++.** Blueprint e `.uasset` são binários; eu não leio nem edito
   com confiança. O que precisar existir como asset (material, mapa vazio) é
   **gerado por script Python do editor** (`pythonscript` commandlet), que é
   texto, versionado e reproduzível. Nenhum asset é editado à mão.
2. **Simulação separada da apresentação**, em módulos diferentes (seção 3). A
   simulação não inclui nada de renderização e roda em teste sem mundo, sem
   GPU e sem `UObject` de cena.
3. **Data-driven por JSON**, não por DataAsset (seção 6).
4. **Determinismo:** mesmo estado + mesmos comandos + mesma semente = mesmo
   resultado. É isso que torna a simulação testável.
5. **Tudo verificável sem eu ver a tela:** log, comando de console, despejo de
   estado em arquivo, teste de automação e foto escondida (seção 11).

---

## 3. Módulos

```
quadra/
  Quadra.uproject
  Config/               DefaultEngine.ini, DefaultGame.ini, DefaultInput.ini
  Data/                 JSON de jogo (estradas, zonas, prédios, economia...)
  Source/
    QuadraSim/          simulação pura (só Core e Json)
      Public/ Private/ Private/Tests/
    Quadra/             apresentação e jogo (Engine, Slate, InputCore,
                        EnhancedInput, ProceduralMeshComponent)
  Ferramentas/          compilar, testar, fotografar, gerar conteúdo
  Content/              GERADO pelo script, fora do git
  docs/
```

**`QuadraSim`** não depende de `Engine`. Contém o estado da cidade em structs e
classes C++ comuns (`F...`), sem `AActor`, sem componente, sem mundo. Os
testes ficam dentro dele e rodam com `-nullrhi`.

**`Quadra`** depende de `QuadraSim`. Contém o subsystem dono da simulação,
a câmera, as ferramentas, os renderizadores, o HUD e os comandos de console.

A regra que mantém a separação: **`QuadraSim` não pode incluir header de
`Engine`**. Se uma tarefa precisar disso, a lógica está no módulo errado. O
`Build.cs` dele não lista `Engine`, então o erro aparece na compilação, não na
revisão.

Nomes no código em inglês (convenção da Unreal e as categorias de log que ele
pediu, `LogCity`, `LogTraffic`); comentários e documentação em português.
Prefixo de classe `Quadra` só onde colide com a engine (`AQuadraGameMode`,
`UQuadraCitySubsystem`); dentro do `QuadraSim` os nomes são curtos
(`FRoadGraph`, `FZoneGrid`).

---

## 4. Simulação

### 4.1 Dono do estado

`UQuadraCitySubsystem : UTickableWorldSubsystem` é dono de um
`FCitySimulation` (C++ puro). O subsystem só faz três coisas: avança o relógio,
entrega comandos à simulação e expõe o estado para leitura. Toda regra de jogo
mora no `FCitySimulation` e nos sistemas dele:

```
FCitySimulation
  FCityClock        data, velocidade, passo
  FCityData         tudo que veio dos JSON (somente leitura)
  FRoadGraph        M1
  FZoneGrid         M2
  FBuildingSet      M2
  FPopulation       M3
  FEconomy          M3 (o dinheiro existe desde o M0)
  FCityServices     M4 (energia e água pela rede, serviços por raio)
  FTrafficSystem    M5
  FProgression      M6 (marcos)
  FLandValueGrid    M6 (poluição, valor do terreno, níveis)
```

Cada sistema nasce no marco dele. No M0 só existem relógio, dados e dinheiro.

### 4.2 Passo fixo

- **Passo de simulação:** 50 ms de tempo simulado (20 passos/s em 1x).
  Velocidades **pausa, 1x, 2x, 4x** = 0, 20, 40, 80 passos por segundo real.
- **Acumulador** no `Tick` do subsystem: soma `DeltaTime x velocidade`, roda
  quantos passos couberem. Limite de passos por quadro (padrão 8, no JSON):
  se a simulação não der conta, o acumulador é cortado e o overlay mostra
  "simulação atrasada" em vez de travar o jogo (espiral da morte).
- **Dois relógios:** o passo move o que é contínuo (veículos, M5); o
  **calendário** anda em dias, e um dia vale N passos (padrão 60 = 3 s em 1x,
  no JSON). Economia, demanda, crescimento e abandono rodam por dia. É o mesmo
  descolamento que todo city builder faz: carro em velocidade crível, data
  correndo rápido.
- **Trabalho diário espalhado:** o que roda por dia não roda de uma vez num
  passo só. Os prédios são processados em fatias (um N avos por passo), para
  o tempo de quadro não ter pico a cada virada de dia.
- **Interpolação:** a apresentação recebe `alpha = acumulador / passo` e
  interpola posição de veículo entre o passo anterior e o atual.

### 4.3 Comandos

Toda ação do jogador vira um `FCityCommand` (construir estrada, demolir,
pintar zona, mudar imposto...). A ferramenta não mexe no estado: enfileira o
comando, que é aplicado na próxima fronteira de passo: no começo de cada
quadro, antes dos passos daquele quadro. Pausado também, porque dá para
construir com o jogo parado.

Cada comando tem `Validate()` (devolve custo e motivo de recusa, sem alterar
nada) e `Apply()`. **O preview da ferramenta chama o mesmo `Validate()`**, então
o custo e o erro que aparecem na tela são os mesmos que valem na hora de
confirmar. Ganhos de brinde: teste fácil (fila de comandos num cenário) e
comando de console que reaproveita a mesma porta de entrada.

### 4.4 Estado para a apresentação

A simulação não chama a apresentação. Cada sistema mantém um **número de
versão** e uma **lista do que mudou** desde a última leitura (estradas
criadas/removidas, prédios que surgiram ou mudaram de nível). Os renderizadores
leem isso uma vez por quadro e atualizam só o que mudou. Sem delegate da
simulação para actor: a simulação continua sem saber que existe tela.

### 4.5 Aleatoriedade

Um `FRandomStream` por sistema, com semente derivada da semente da partida.
Proibido `FMath::Rand` dentro do `QuadraSim`.

---

## 5. Sistemas (visão geral; o detalhe fecha no marco de cada um)

**Grade e unidades.** Célula de **8 m** (800 uu). Mapa plano de **8 x 8 km**
(1000 x 1000 células, no JSON). A grade não é guardada inteira: células de
zona só existem ao longo das estradas.

**Estradas (M1).** Grafo de nós e arestas como fonte da verdade. Aresta guarda
tipo de estrada (do JSON), nós das pontas e, a partir do fim do M1, um ponto de
controle de curva (Bézier quadrática). Ids com geração (`índice + geração`),
para um id velho nunca apontar para outra estrada depois de demolição. Busca
espacial por hash de grade. Ao construir: encaixe em nó existente (raio),
encaixe em aresta existente (projeção), comprimento arredondado para múltiplo
de célula, ângulo mínimo de cruzamento e comprimento mínimo de trecho (todos
no JSON). Cruzamento divide as arestas e cria o nó. Demolir remove a aresta e
funde ou apaga nó que ficou com grau 2 ou 0. `ValidateGraph()` confere
invariantes (aresta aponta para nó vivo, nó sem aresta solta, sem reta
duplicada, sem cruzamento sem nó) e é usado nos testes e no comando de console.

Como ficou no M1 (`QuadraSim`: `RoadGraph`, `RoadPlanner`, `RoadGeometry`,
`RoadCommands`):

- Toda aresta é uma polilinha (reta = 2 pontos; curva = Bézier amostrada
  uniforme em T), então cruzamento, distância e corte são sempre conta de
  polilinha, para reta e curva igual. Cortar uma curva gera duas curvas com o
  controle calculado (blossom), sem mudar a forma.
- O `FRoadPlanner::Plan` é puro e é a única regra de colocação: o preview da
  ferramenta, o `Validate` do comando e o `quadra.Estrada` chamam a mesma
  função. Encaixe na ordem: nó perto, trecho perto (perto demais da ponta
  encaixa no nó da ponta), grade.
- Dois trechos podem ligar o mesmo par de nós (uma reta e uma curva fazendo um
  "olho"); duas retas não. Na demolição só retas do mesmo tipo e alinhadas se
  fundem.
- O grafo guarda um registro de mudanças (área + versão). A apresentação lê
  dele o que refazer; quando o histórico não alcança, refaz tudo.
- O grafo entra no hash de estado (determinismo) e no save (seção `ROAD`,
  desde o M7).

**Zonas (M2).** Cada lado de cada aresta tem uma faixa de células com
profundidade até 4. Onde faixas de estradas diferentes se sobrepõem, a célula
fica com quem chegou primeiro e as outras são invalidadas. Prédio ocupa um
retângulo de células de uma faixa só, com frente para a estrada.

Como ficou no M2 (`QuadraSim`: `ZoneGrid`, `BuildingSet`, `ZoneCommands`):

- Célula = quadrado do tamanho da célula, de frente para o trecho, com coluna
  e profundidade; segue a estrada também em curva. As colunas começam depois
  da meia largura das outras estradas do nó, e a célula só existe se não
  encostar em estrada nem em célula mais antiga; a profundidade é contínua.
- Quando o grafo muda, as faixas dos trechos em volta da mudança são refeitas.
  A zona pintada passa para a célula nova que cai no mesmo lugar (centro a
  menos de 0,3 célula), e o prédio tenta achar todas as suas células de novo;
  sem elas (ou sem a frente na estrada), some.
- Pintar é por retângulo no mundo: muda as células com o centro dentro. Prédio
  em célula que muda de zona some. Zonear é de graça.
- Prédio de nível 1 nasce numa célula da frente (profundidade 0) livre e cabe
  inteiro na mesma faixa; célula e tipo sorteados pelo sorteio da simulação
  (determinístico). Demanda provisória: `predios_por_dia` de cada zona, na
  virada do dia.
- Zonas e prédios entram no hash de estado e no save (seções `ZONE` e `BLDG`).
- Desenho (`AQuadraZoneRenderer`): instâncias por pedaço do mapa, cor por
  dado de instância no `M_Solido`; células sem zona só com a ferramenta de
  zona na mão.

**População e economia (M3).** Agregada: prédio residencial tem domicílios,
comercial e industrial têm vagas. Emprego é casado de forma global (sem
viagem). Demanda R, C e I por fórmulas com coeficientes no JSON. Orçamento
mensal: impostos por tipo de zona menos manutenção. Dinheiro negativo por
tempo demais (no JSON) = falência.

Como ficou no M3 (`QuadraSim`: `Economy`, `EconomyCommands`):

- Cada zona tem um papel no `zonas.json` (moradia, comércio, indústria); as
  fórmulas trabalham por papel. A demanda provisória do M2 saiu.
- Prédio residencial guarda os moradores e enche um pouco por dia
  (`mudanca_por_dia` da vaga que sobra). Força de trabalho = moradores vezes
  `fracao_que_trabalha`; empregados = mínimo entre força de trabalho e vagas.
- Demanda, de -1 a 1: moradia sobe com vaga livre e cai com desemprego;
  comércio sobe com falta de loja para os moradores e com desemprego;
  indústria sobe com a parte das vagas que a força de trabalho quer na
  indústria e com desemprego. Imposto acima do padrão tira demanda por ponto.
  Divisores têm mínimo (`escala_minima`) para cidade pequena não oscilar.
- Crescimento por dia = demanda positiva vezes
  `predios_por_dia_com_demanda_cheia`, com a fração guardada para o dia
  seguinte.
- Receita do mês: domicílio ocupado e vaga preenchida (na proporção de
  empregados por vaga) vezes a renda tributável vezes o imposto da zona.
  Despesa: manutenção por metro de estrada e por prédio. O saldo entra no
  caixa na virada do mês.
- Falência: caixa negativo no fechamento conta um mês no vermelho; com
  `meses_no_vermelho` seguidos, o tempo para e só comando de depuração passa
  até carregar um save. Caixa negativo já bloqueia qualquer construção (o
  custo não cabe).

**Utilidades e serviços (M4).** Energia e água **pela rede de estradas**:
usina e estação de água atendem os prédios do mesmo componente conexo do
grafo, até a capacidade, do mais perto (BFS) para o mais longe. Escolhi isso
por ser o modelo mais simples que ainda tem jogo (não precisa de ferramenta de
fio ou cano, e estrada desligada da usina fica sem luz). A alternativa, raio
fixo em volta da usina, foi descartada porque deixa o jogador cobrir a cidade
com usinas soltas sem ligação nenhuma. Serviços (polícia, bombeiro, saúde,
lixo) por **raio em linha reta** com capacidade, como ele pediu. Prédio sem
utilidade por N dias é abandonado; abandonado por M dias some.

Como ficou no M4:
- Prédio público é um `FBuilding` com `PublicType`: ocupa células de zona na
  beira da rua (a frente encosta na estrada), e elas perdem a zona. O pincel
  passa por cima sem mexer nele; estrada demolida debaixo dele o derruba como
  derruba qualquer prédio.
- Consumo: `domicílios x consumo_por_domicilio + vagas x consumo_por_vaga`, do
  tipo do prédio (cheio ou vazio, consome igual). Atendimento é tudo ou nada:
  prédio que não cabe na sobra de uma usina tenta a próxima mais longe.
- Distância pela estrada: Dijkstra a partir das pontas do trecho da usina, mais
  a reta do nó até o prédio; no mesmo trecho, reta entre os dois. Empate
  desfeito pelos índices (determinístico).
- **Mudou no M5 (desempenho):** cada prédio disputa só as 4 usinas mais perto
  dele, do mais perto para o mais longe; quem fica sem, numa rede que ainda
  tem sobra, tenta numa segunda passada todas as usinas com espaço. Antes era
  cada prédio contra cada usina, numa ordenação só, e engasgava a cidade
  grande.
- O cálculo inteiro roda no começo e no fim de cada dia e depois de cada lote
  de comandos. O dia: atendimento, prazos de abandono, crescimento (só onde o
  componente da rua tem energia e água sobrando), atendimento de novo.
- Abandonado não mora, não emprega, não paga imposto nem custa manutenção, e
  não volta se o serviço voltar (some no prazo). Prédio público não é moradia
  nem emprego; a manutenção dele é uma linha própria do orçamento.
- A cobertura dos serviços de raio fica gravada no prédio (um bit por
  serviço), mas ainda não muda nada na simulação: é o que o M6 usa.

**Tráfego (M5).** Ver seção 8.

**Progressão e informação (M6).** Marcos de população no JSON liberam tipos
de estrada e serviços. Grades grossas (64 m) de valor do terreno e poluição.
Overlays desenhados como textura dinâmica projetada no chão. Prédio sobe de
nível quando valor do terreno e serviços passam do limite por N dias.

Como ficou no M6:
- `FProgression` guarda o marco alcançado e a maior população já vista; o
  marco não volta. Os comandos de estrada e de prédio público recusam o tipo
  bloqueado com o nome e a população do marco; as ferramentas pulam o
  bloqueado ao trocar de tipo.
- `FLandValueGrid`: a grade cobre o mapa inteiro (125 x 125 no mapa de 8 km).
  Poluição: emissão do dia (vagas vezes a taxa do papel da zona) na célula do
  prédio, depois decai e cada célula fica com (1 - s) do que tem mais s vezes
  a média dos quatro vizinhos (na borda, o vizinho que falta conta como a
  própria célula, então espalhar não cria nem some poluição). Valor da célula
  (para o mapa): base + serviços cujo raio alcança o centro dela - poluição.
  Valor do prédio (para o nível): o mesmo, mas com a cobertura de verdade do
  prédio, que respeita a capacidade do serviço.
- Nível: o prédio troca de tipo no mesmo lugar, para um tipo da mesma zona e
  do mesmo tamanho (`predios.json` confere que todo nível acima do 1 tem o de
  baixo). Ao descer, quem não cabe no prédio menor se muda.
- O dia agora roda: atendimento de serviço, prazos de abandono, poluição,
  valor e níveis, crescimento, marcos.
- Mapas: `AQuadraMapRenderer` monta uma textura (um pixel por célula) e o
  `M_Chao` mistura pela força; o de trânsito usa a cor por trecho da malha
  das estradas (`QuadraRoadMesh::BuildChunk` aceita uma cor por trecho).

---

## 6. Dados (data-driven)

**Formato: JSON em `Data/`, carregado em C++ na inicialização.** O pedido
aceitava DataAsset, DataTable ou texto; escolhi texto porque DataAsset e
DataTable são `.uasset`, e o projeto inteiro parte de eu não editar `.uasset`
com confiança. JSON eu escrevo, ele lê e o git mostra a diferença.

- Um arquivo por domínio: `geral.json` (célula, mapa, passo, velocidades,
  dinheiro inicial), `estradas.json`, `zonas.json`, `predios.json`,
  `economia.json`, `utilidades.json`, `servicos.json`, `trafego.json`,
  `progressao.json`. Cada arquivo nasce no marco que usa ele.
- Lidos campo a campo pelo `FDataReader` (`QuadraSim`) para structs C++
  comuns. O plano dizia `FJsonObjectConverter`, mas ele preenche campo que
  falta com zero, calado, e isso fura a validação abaixo. Com o leitor próprio
  o `QuadraSim` também não precisa de `CoreUObject`.
- **Validação na carga:** campo faltando, número fora da faixa, id repetido ou
  referência a id inexistente vira erro em `LogCity` com arquivo e campo. Dado
  inválido não sobe a simulação.
- Comando `quadra.RecarregarDados` relê os JSON sem fechar o jogo.
- Os testes usam JSON próprios em `Source/QuadraSim/Private/Tests/Dados/`, para
  um ajuste de balanço não quebrar teste de lógica.
- Regra no código: número de jogo só vem do `FCityData`. Constante no código só
  quando é matemática (epsilon, tamanho de buffer), nunca balanço.

---

## 7. Apresentação

**Câmera.** `AQuadraCameraPawn` com pivô no chão: pan por teclado e borda de
tela, rotação, zoom com distância e inclinação limitadas. Velocidade de pan
proporcional à altura. Limites e velocidades no JSON.

**Entrada.** Enhanced Input, mas com `UInputAction` e `UInputMappingContext`
**criados em C++ na inicialização** a partir de um mapa de teclas no JSON, em
vez de assets. Mesma razão do item 1 dos princípios.

**Seleção e mira.** Sem colisão física em estrada ou prédio: o raio do mouse
cruza o plano do chão em matemática pura e a consulta vai para a busca
espacial da simulação. Mais rápido, e a resposta é a mesma que o teste usa.

**Instâncias.** Prédios, árvores e props com **Instanced Static Mesh**, um
componente por malha, cor por **custom data por instância** (um material só
para tudo). Árvores e props parados em grande quantidade vão para
**Hierarchical ISM** se a medição mostrar ganho; não afirmo antes de medir qual
dos dois rende mais na 5.8. Veículos sempre em ISM comum (HISM reconstrói a
árvore quando instância se move).

**Malha de estrada.** `UProceduralMeshComponent`, **um por pedaço do mapa**
(256 x 256 m), com as estradas daquele pedaço juntas. Mexeu numa estrada,
reconstrói só os pedaços que ela toca. Um componente por estrada seria mais
simples, mas vira milhares de draw calls numa cidade média. No M1: o trecho
pertence ao pedaço do seu ponto do meio e o cruzamento ao pedaço do nó; nos
cruzamentos os trechos recuam (`meia largura / tan(menor ângulo / 2)`) e um
polígono fecha o buraco. Material `M_Vertice` (cor por vértice, dos dois
lados); triângulos em ordem anti-horária vista de cima, porque na ordem
contrária a face fica de costas e o material dos dois lados escurece tudo
(aconteceu no M1). Cores dos tipos em `visual.json` (`estradas.tipos`),
conferidas contra os ids do `estradas.json` na carga.

**Arte placeholder.** Malhas básicas da engine (`/Engine/BasicShapes/Cube`,
`Cylinder`, `Cone`), referenciadas, não copiadas. Cores sólidas por tipo, do
JSON. Dois materiais gerados por script: `M_Solido` (cor por custom data de
instância; em malha comum, o parâmetro `Cor`) e `M_Chao` (grade de 8 m com
linha forte a cada 8 células, espessura medida em pixels para não serrilhar, e
some quando fica densa demais na tela; fora do mapa, uma cor lisa; no M6 ganha
a textura de overlay).

**Luz.** Uma luz direcional, sky light e céu simples, **Lumen desligado**
(iluminação global e reflexo), porque visão de cima com cor sólida não ganha
nada com ele e o `cata-orbes` mostrou que a RTX 3060 já fica no limite dos
60 fps em 3440 x 1440 com uma arena simples. Sombra: Virtual Shadow Maps
ficou. Medido no M0: GPU em 8,7 ms com VSM e 8,0 ms sem, os dois muito acima
dos 60 fps; revejo quando houver prédio fazendo sombra.

**HUD e menus em Slate puro** (C++), não UMG: UMG precisa de Widget Blueprint.
Ancoragem por canto (caixa e população à esquerda, data e velocidade à
direita, ferramentas embaixo no centro, régua de escala embaixo à esquerda),
nada esticado no meio. Em 3440 x 1440 os cantos ficam nos cantos e o centro
fica livre; abaixo de 1.400 unidades de largura (o monitor em pé) a data desce
para baixo do caixa e a régua sobe acima das ferramentas.

**Direção visual (M7): "prancheta de urbanista".** Papel claro (`#F4F1E8`),
tinta escura (`#1E2226`), borda fina de 1 px a 18%, raio de 3 px, sem sombra;
azul (`#1F5FAD`) só onde se age (botão principal, item ativo); rótulos em mono
pequeno e maiúsculo, como legenda de planta. O elemento que só existe aqui é a
**régua de escala** (0 · meio · total em metros), que acompanha o zoom: dois
raios do meio da tela até o chão, 100 px um do outro, dão os metros por pixel,
e a régua escolhe 1, 2 ou 5 vezes uma potência de 10 que caiba entre 90 e 220
unidades. Escalas: espaço 4/8/12/16/24/32, texto 22/15/13 e mono 11. Tudo no
`visual.json` (seção `hud`); os pincéis e os botões moram no `FQuadraUi`, que
o HUD e os menus dividem. Descartadas: painel escuro translúcido no estilo
Linear (perto demais do HUD que já havia, e escuro por reflexo) e fichas
arredondadas no estilo Apple (pediriam ícones, que o projeto não tem).

**Menus.** `SQuadraMenus` por cima do HUD: principal (o jogo abre nele; os
roteiros de teste e os testes de automação vão direto para a cidade), pausa
(Esc sem nada pela metade), configurações em abas, carregar e salvar. A tela
aberta mora no subsistema (`EQuadraMenu`); com qualquer uma aberta o tempo
para e o controle ignora câmera, cursor e teclas do jogo. Salvar pelo menu
grava a velocidade de antes do menu, não a pausa; carregar pelo menu fecha o
menu e volta na velocidade em que o jogador estava. Ação que perde coisa (sair,
cidade nova com partida em andamento, apagar save) pede o segundo clique.

**Configurações do jogador.** Gráficos em `Saved/QuadraGraficos.json`
(`FQuadraGraphics`); volume, velocidade da câmera e teclas trocadas em
`Saved/QuadraConfiguracoes.json` (`FQuadraUserSettings`), por cima do padrão do
`Data/configuracoes.json`. Teclas trocadas valem por ação (id do
`controles.json`); Esc fica fixo, porque é ele que cancela a troca e fecha o
menu. Arquivo gravado com erro é ignorado com aviso no log, nunca trava o jogo.

**Som.** Sons placeholder sintetizados pelo `Ferramentas/gerar_sons.py` (só
biblioteca padrão do Python, mesma semente, mesmos bytes) e importados pelo
`criar_conteudo.py` em `/Game/Quadra/Sons`. `AQuadraAudio` toca o ambiente em
laço e os tiros únicos olhando os contadores da simulação (comando aceito,
recusado, marco novo), sem mudar nada nela; a recusa de prévia vermelha, que
não vira comando, sai da própria ferramenta. Volume efetivo = geral x grupo
(efeitos, ambiente, interface).

---

## 8. Tráfego e agentes: sistema próprio, não Mass

Ele pediu Mass Entity **ou** sistema próprio, com justificativa. **Decisão:
sistema próprio leve**, estrutura de arrays (SoA) dentro do `FTrafficSystem`.

Por quê:

1. **Os módulos de Mass que fariam o trabalho estão experimentais na 5.8.**
   Conferido nos `.uplugin` da instalação: `MassGameplay`, `MassAI` e
   `ZoneGraph` com `IsExperimentalVersion: true`. Só o núcleo `MassEntity`
   está no runtime. API experimental muda de versão para versão, e o tráfego é
   o sistema mais caro de refazer.
2. **Mass se configura por asset.** O jeito normal de montar uma entidade é um
   `MassEntityConfigAsset` com traits, editado no editor. É exatamente o tipo de
   arquivo que eu não edito com confiança. Dá para montar tudo em C++, mas aí
   perde-se a metade do que o Mass oferece.
3. **Testabilidade.** Processador de Mass roda dentro das fases do mundo. O
   sistema próprio é um struct com `Step(dt)` que o teste chama mil vezes sem
   mundo, o que casa com o princípio 2.
4. **A escala não pede Mass.** A meta é de centenas a poucos milhares de
   veículos. Arrays contíguos com posição ao longo da aresta, faixa e
   velocidade passam disso com folga num núcleo só. Mass compensa com dezenas
   de milhares e lógica variada por entidade, que não é o caso.

Como ficou no M5 (o que mudou do plano está marcado):

- Veículo = índice em arrays: aresta atual, sentido, distância percorrida,
  velocidade, rota (índice num pool de rotas), origem e destino.
- Cada aresta e sentido tem uma fila ordenada de veículos. Seguimento simples:
  acelera até a velocidade da via, freia para manter distância do da frente.
- Interseção: o veículo pede passagem ao nó. Prioridade por hierarquia de via,
  depois ordem de chegada, com vazão por segundo (no JSON, com crédito de no
  máximo um carro guardado). Quem espera mais que metade da espera máxima
  passa na frente; parado mais que ela, desiste. **Mudou:** o carro atravessa
  o cruzamento num passo (do fim de um trecho ao começo do outro); o desenho
  esconde isso parando o carro antes da via que cruza.
- Rota por **A\*** no grafo, heurística distância / velocidade máxima, custo da
  aresta = tempo de travessia com o fator de congestionamento. **Mudou:** o
  cache é por par de nós (o A* vai do nó da frente do carro até a ponta do
  trecho de destino; a rota completa testa os dois sentidos de saída e as
  duas pontas de chegada) e zera também a cada leitura de ocupação. Sem
  `ParallelFor`: com o cache, 2.000 veículos cabem em 0,34 ms por passo.
- Um veículo representa um grupo de viagens (escala no JSON), como todo city
  builder faz para não simular cada pessoa.
- Apresentação: um ISM por tipo de veículo, transformações atualizadas em lote
  uma vez por quadro, interpoladas.
- O tempo dos carros é o do passo (0,05 s), não o do calendário: um dia do
  jogo passa em 3 s a 1x, e uma viagem leva dezenas de segundos. Por isso o
  ritmo das viagens é por segundo (`intervalo_entre_viagens_s`) e o efeito na
  economia vem da fração de viagens que chegam a tempo, não de horário.
- O tráfego tem sorte própria (semente da partida com outro sal) para ligar o
  tráfego não mudar o crescimento dos prédios.

**Quando rever:** se o M5 mostrar que preciso de dezenas de milhares de agentes
ou de pedestres com comportamento rico. Como o estado já é SoA, migrar para
fragmentos de Mass é tradução, não reescrita.

---

## 9. Save e load

Arquivo binário próprio em `Saved/SaveGames/<slot>.quadra`, escrito com
`FArchive`: cabeçalho (assinatura, versão do formato, versão do jogo, data da
partida), depois uma seção por sistema com tamanho e versão própria. Seção
desconhecida é pulada, seção de versão velha passa por migração. Binário
porque cidade grande em JSON fica lenta e enorme; para depurar, o comando
`quadra.Estado arquivo` despeja o estado legível em JSON.

M0 entregou o esqueleto; o M7 completou (formato 2). Seções: `CLCK` relógio,
`ECON` dinheiro e economia (versão 1 = só dinheiro, a migração do formato 1),
`RAND` semente, `ROAD`, `ZONE`, `BLDG` (estradas, zonas e prédios vêm juntos ou
nenhum), `TRAF` trânsito, `LAND` poluição e valor, `PROG` marcos. Cada sistema
tem `SerializeSave(FArchive&)`.

A leitura monta tudo num `FLoadedCity` à parte e só troca a cidade quando tudo
passou: tipos que ainda existem nos dados, mesmo tamanho de mapa, mesmo número
de zonas. Com qualquer erro a partida em andamento fica como estava. Depois de
trocar, as versões dos sistemas sobem e os registros de mudança zeram (a
apresentação refaz tudo), zonas e trânsito ficam marcados como já sincronizados
com as estradas, e só o derivado é recalculado (resumo da economia e grade de
valor); o valor de cada prédio e a ligação de energia e água vêm do arquivo.
Teste: uma cidade de 9 x 9 ruas montada por roteiro grava, lê, grava de novo
byte a byte igual e segue com o mesmo hash por mais 10 dias.

A lista de saves do menu lê só o cabeçalho, o relógio e o dinheiro
(`QuadraSave::ReadSummary`), sem montar a cidade.

---

## 10. Desempenho

Metas (regra da pasta): **pelo menos 60 fps em 3440 x 1440**, qualidade
padrão, medido (mediana de alguns segundos), não estimado.

Orçamentos que eu me dou, para medir contra (são estimativas de partida, não
medições):

| O quê | Meta |
|---|---|
| Passo de simulação com 2.000 veículos | até 2 ms |
| Simulação por quadro em 4x | até 6 ms |
| Reconstrução de um pedaço de estrada | até 1 ms |
| Prédios na tela | 20.000 instâncias sem cair de 60 fps |

O overlay mostra o tempo de simulação por quadro e passos por segundo, para
cada marco ter número, não impressão.

---

## 11. Como eu verifico o que não vejo

| Ferramenta | Nasce no | O que faz |
|---|---|---|
| Categorias de log | M0 (cada marco cria a sua) | `LogCity`, `LogRoads`, `LogZoning`, `LogEconomy`, `LogServices`, `LogTraffic`, `LogCitySave` |
| Comandos `quadra.*` | M0 a infraestrutura; cada comando no marco do sistema dele | ver lista abaixo |
| Overlay de debug | M0 | painel de texto com números da simulação, liga e desliga por tecla (F3) e comando |
| Despejo de estado | M0 | `quadra.Estado` no log; `quadra.Estado arquivo` grava JSON em `Saved/QuadraDebug/` |
| Automation Spec | M0 | `Quadra.Sim.*` para lógica, `Quadra.Jogo.*` para o que precisa de mundo |
| `Ferramentas\testar.ps1` | M0 | roda os testes sem tela (`-nullrhi`), lê o relatório JSON, sai com erro se algo falhou |
| `Ferramentas\compilar.ps1` | M0 | compila, conta warnings do nosso código e compara com `Ferramentas\warnings-base.txt` (regra "sem warnings novos"; `-Limpo` recompila todos os arquivos dos módulos), e contorna o Smart App Control (seção 12) |
| `Ferramentas\fotografar.ps1` | M0 | abre o jogo escondido (`-RenderOffscreen -ForceRes`) com `-QuadraTeste=hud\|camera\|fps\|estradas\|zonas\|economia\|servicos\|trafego\|progressao`, tira fotos, confere o roteiro e mede fps; `-Comandos` passa comandos de console para testar hipótese sem recompilar |

Comandos, cada um no marco em que o sistema existe:

- M0: `quadra.Dinheiro <n>`, `quadra.Velocidade <pausa|1x|2x|4x>`, `quadra.Estado`,
  `quadra.Overlay`, `quadra.Salvar <slot>`, `quadra.Carregar <slot>`,
  `quadra.RecarregarDados`
- M1: `quadra.Estrada x1 y1 x2 y2 [tipo] [cx cy]`, `quadra.Demolir x y`,
  `quadra.ValidarGrafo`, `quadra.DesenharGrafo`; roteiro de fotos
  `-QuadraTeste=estradas`
- M2: `quadra.Zona <zona|apagar> x1 y1 x2 y2`, `quadra.CrescerPredios <n> [zona]`;
  roteiro de fotos `-QuadraTeste=zonas`
- M3: `quadra.Cidadaos <n>` (agregados), `quadra.AvancarDias <n>`,
  `quadra.Imposto <zona> <percentual>`; roteiro de fotos `-QuadraTeste=economia`
- M4: `quadra.Servico <id> x y`, `quadra.Cobertura [servico]`; roteiro de fotos
  `-QuadraTeste=servicos`
- M5: `quadra.Veiculos <n>`, `quadra.Rota x1 y1 x2 y2`; roteiro de fotos
  `-QuadraTeste=trafego`
- M6: `quadra.Overlay <mapa>`, `quadra.Populacao [n]`; roteiro de fotos
  `-QuadraTeste=progressao`

Testes e fotos rodam **escondidos**, nunca em janela (regra dele). Com ele
usando o PC, uma coisa pesada por vez.

---

## 12. Riscos conhecidos

- **Smart App Control barrando as DLLs.** Pior do que o `cata-orbes` contava:
  no M0 ele barrou a DLL do jogo até 12 vezes seguidas e barrou também a DLL
  que a UBT compila dos `Build.cs`. O que funciona: o `compilar.ps1` confere
  cada DLL e, se barrou, reescreve um header de carimbo (gerado, fora do git)
  com um bloco de letras de tamanho sorteado, o que obriga a recompilar e
  religar só aquele módulo com bytes diferentes. Para a DLL das regras, um
  módulo vazio gerado (`Source/QuadraCarimbo`) cumpre o mesmo papel. Duas
  coisas que **não** funcionam: trocar variável de ambiente (a UBT não percebe e
  responde "Target is up to date") e bloco de bytes aleatórios (entropia alta,
  e o SAC barrou mais). Até 10 tentativas; depois disso paro e aviso.
- **Slate puro dá mais trabalho que UMG.** Aceito: é o único caminho de UI que
  eu escrevo inteiro.
- **API da 5.8 que eu não conheço de memória** (ISM, Enhanced Input sem asset,
  Python do editor). Antes de usar uma API pela primeira vez, confiro no header
  da própria instalação, não de memória.
- **Interseção de curvas** (fim do M1) é a parte mais traiçoeira do grafo. Por
  isso ela fica por último e só entra se o reto estiver sólido, como ele pediu.
- **Balanço** de demanda e economia não se acerta em teste unitário. Para isso
  o despejo de estado e o `AvancarDias` existem: rodo cenário de centenas de
  dias e leio os números.

---

## 13. Pontos para você decidir

1. **Save por marco ou só no M7?** O pedido diz save completo no M7 e "não
   adiantar feature". Sigo isso por padrão. A alternativa é cada marco já salvar
   o próprio estado (custa pouco no marco e evita um M7 gigante, além de deixar
   você testar com cidade salva). Recomendo a alternativa, mas só faço se você
   disser.
2. **Atualizador e atalho no Menu Iniciar.** As regras da pasta pedem as duas
   coisas em app instalado, mas o Quadra não terá `.exe` (Smart App Control) e
   roda pelo editor, como o `cata-orbes`. Ficou como o `cata-orbes`: sem
   atualizador e sem atalho; o `jogar.bat` abre o jogo. Atalho, se ele quiser,
   é um pedido à parte.
3. **Repositório no GitHub privado ou público?** O conteúdo é todo nosso (as
   malhas da engine são referenciadas, não copiadas), então público é possível.

## 14. O que eu acrescentaria (só com o seu sim)

Coisas fora da lista dele que eu acho que pagam o custo:

- **Rodador de cenário sem tela:** `quadra.Cenario <arquivo.json>` carrega um
  cenário (estradas, zonas, N dias) e grava as métricas. Serve para balanço e
  para teste de regressão de tráfego. Entraria no M3.
- **Gravação de comandos:** a fila de comandos (4.3) gravada em arquivo e
  reproduzível. Bug que ele achar jogando vira caso de teste. Entraria no M1.

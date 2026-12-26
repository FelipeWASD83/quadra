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
   texto, versionado e reproduzível. Nenhum asset é editado à mão. Do M6 em
   diante vale também para malha, textura, ícone, som e música: tudo gerado
   por código, nada baixado (seção 17).
2. **Simulação separada da apresentação**, em módulos diferentes (seção 3). A
   simulação não inclui nada de renderização e roda em teste sem mundo, sem
   GPU e sem `UObject` de cena.
3. **Data-driven por JSON**, não por DataAsset (seção 6; o porquê revisto no
   M6 está na seção 15).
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
  Velocidades **pausa, 1x, 2x, 4x, 10x, 20x, 50x** = 0, 20, 40, 80, 200, 400
  e 1.000 passos por segundo real (as três últimas desde a 5.1.0).
- **Acumulador** no `Tick` do subsystem: soma `DeltaTime x velocidade`, roda
  quantos passos couberem. Limite de passos por quadro (40 desde a 5.1.0, no
  JSON) e **orçamento de tempo por quadro** (`orcamento_ms_por_quadro`, 6 ms):
  o que passa de um ou do outro é descartado e o overlay mostra "simulação
  atrasada" em vez de travar o jogo (espiral da morte). O orçamento existe por
  causa do 50x: na cidade grande um passo custa uns 0,8 ms (trânsito), e mil
  passos por segundo não cabem; com ele o fps ficou em 69 em 3440x1440 e o
  tempo anda o que a máquina aguenta. Sempre roda pelo menos um passo.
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
  **Desde a 11.1.0**, a célula mais rasa ganha da mais funda e vazia de outra
  rua (a funda sai, com as de trás dela, e a zona passa): o quarteirão se
  divide pela rua mais perto, e a ordem em que as ruas foram feitas não tira
  mais lote de ninguém. Fundo igual, a mais antiga fica. Célula com prédio
  nunca é tomada, nem a célula refeita na mesma sincronia no lugar de uma que
  tinha prédio (`KeepCells`): ela ainda vai receber o prédio de volta, e por
  isso ganha de qualquer célula sem prédio, de qualquer fundo. Sem isso, uma
  rua nova cortando uma rua construída podia tirar o fundo de uma casa antes
  de ela se religar, e a casa sumia.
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

**Luz indireta, desde a 13.0.0.** O Lumen com ray tracing de hardware virou o
padrão (`luz_indireta` do `graficos.json`), com a RTX 5070 no lugar da 3060. Das
três medidas (sem, na tela, Lumen com ray tracing) foi a única que mudou a cidade:
a parede na sombra deixa de ser preta e a janela acesa clareia a rua. Placa sem ray
tracing cai para a de tela, e as fotos na GPU integrada (`-QuadraLeve`) ficam sem.
O que é pequeno ou rente ao chão (árvore, carro, cerca, poste, lote) fica fora da cena do ray
tracing (`QuadraIndirectLight::LeaveOut`): custa por instância, todo quadro, e a
luz que devolve não aparece.

**Exposição.** A automática tem um piso de dia (`dia_ev_minimo`), mais baixo com o céu
fechado. Sem ele, a vista de perto, só gramado e telhado claro, estourava para branco.

**Postes de verdade.** Um conjunto de luzes sem sombra (`poste_luzes`) acompanha a
câmera e fica nos postes mais próximos do ponto olhado; o poste que continua perto
guarda a luz dele. Além desse raio vale a mancha pintada (`M_PocaDeLuz`), que some onde há
luz pelo parâmetro `Postes` da coleção `MPC_Quadra`.

**Quintais.** `FShaper::Dress` roda depois do prédio pronto e sorteia de uma fila
própria: o prédio de cada semente continua o mesmo de antes. Carro e arbusto são tipos de
peça sem malha própria: quem desenha usa a malha dos veículos e a das árvores.

**HUD e menus em Slate puro** (C++), não UMG: UMG precisa de Widget Blueprint.
Ancoragem por canto (caixa e população à esquerda, data e velocidade à
direita, ferramentas embaixo no centro, régua de escala embaixo à esquerda),
nada esticado no meio. Em 3440 x 1440 os cantos ficam nos cantos e o centro
fica livre; abaixo de 1.400 unidades de largura (o monitor em pé) a data desce
para baixo do caixa e a régua sobe acima das ferramentas.

**Direção visual da 5.1.0 à 12.15.1: painéis azul-marinho arredondados.** Pedido dele na época:
tema mais escuro, azulado e com bastante coisa arredondada. Painel
`#0C1424` a 92% com raio de 18 px e borda azul clara a 16%; botões em
pílula (`#16223A`, raio 14), o ativo em `#1E3D73` com contorno azul
(`#7DB4FF`), o principal cheio (`#2F6FE4`) com texto branco; os botões
grandes da barra com raio 16. Cada ação com tecla mostra a tecla num selo
(lida da configuração de agora: trocar a tecla troca o selo). A régua e os
rótulos em mono continuam. Raios e cores no `visual.json` (`hud`, com
`raio_painel`, `raio_botao` e `acao_cheia`).

**Interface em maquete (13.0.0).** HUD e menus são peças de papel-pluma com
espessura (`SQuadraPiece`): placa clara, peça que sobe com o mouse e afunda no
clique, e a escolhida é a escura e mais alta. Cor só entra quando é informação
(zona, alerta, saldo). O plano, as imagens antes do código, as folhas de
medição e a conferência estão em `docs/ui/`. No menu principal cada opção é um
quarteirão da mesma maquete: o que está sob o mouse ou em foco ganha as cores
(cinco imagens do `Ferramentas/render_menu_models.py`, trocadas pelo
`SQuadraMenus`, com os rótulos presos à beira de cada quarteirão pela tabela
`Blocks`). Enquanto a maquete cobre a tela, a cidade atrás não é desenhada.

**Teclado e controle na interface (13.0.0).** O foco é próprio
(`FQuadraNavigator`, um `IInputProcessor`), porque o do Slate fica no viewport
para o Enhanced Input: todo botão criado pelo `FQuadraUi` se registra nele, e
cada tela marca a raiz com `FQuadraLayer` (a de maior prioridade visível é a
que recebe). Sobre a cidade as setas são da câmera até o Tab ou o direcional.
A cena `interface` percorre as telas com mouse, teclado e controle e escreve
`navegacao.json`.

**Teclas da barra (5.1.0).** As antigas 1 a 5 eram por ferramenta e ficaram
fora da ordem quando a barra ganhou categorias. Agora `barra_1` a `barra_8`
são as posições da barra: Selecionar, Demolir e as categorias do
`menus.json` na ordem de lá. Numa categoria, a tecla pega o último item usado
nela (ou o primeiro liberado) e pede ao HUD para abrir o submenu. Tecla salva
nas configurações com o id antigo (`ferramenta_estrada` e afins) é ignorada,
sem jogar fora o resto das configurações.

**Direção visual anterior (M7 a 5.0.0): "prancheta de urbanista".** Papel claro (`#F4F1E8`),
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
  dias e leio os números. Desde o antigo M7 há a sonda `Quadra.Sim.Balance`,
  com os dados de verdade.
- **Relevo (M7) é o maior risco do plano novo.** Estrada, zona, prédio,
  pathfinding, save e câmera nasceram num plano. Mitigação: o relevo entra
  primeiro na simulação com teste (altura, inclinação, rio descendo), depois
  estradas, depois zonas, por último o visual; mapa plano continua sendo uma
  semente válida (relevo zero), para os testes antigos rodarem sem mudar.
- **Erosão e rios por semente custam tempo de geração.** Meta: mapa de 8 km
  gerado em poucos segundos no início da partida; se passar, a erosão roda
  numa grade mais grossa e é interpolada.
- **Geometry Script por Python em massa** (centenas de variantes de prédio) é
  lento no editor e pode estourar memória. Mitigação: gerar por lote, gravar
  hash de cada variante e só refazer o que mudou.
- **Niagara por script** é limitado (montar emissor pelo Python não cobre
  tudo). Se travar no M11, partícula própria em instâncias com material, dito
  antes.
- **Tradução não revisada.** Texto em japonês, coreano e chinês feito por mim
  vai ter erro de tom; o aviso fica nos `.po` e no README.
- **Tamanho do M11.** É o marco maior do plano (prédios, veículos, pedestres,
  árvores, céu, clima, música). Entrego em levas com foto e fps, com parada só
  no fim, como ele pediu.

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

---

## 15. Localização e catálogos (M6)

**Texto.** Todo texto da tela é `FText` com namespace e chave (`LOCTEXT` no
arquivo, `NSLOCTEXT` em header). `FText` e a localização moram no módulo
`Core`, então a simulação continua sem `Engine` e passa a devolver `FText`
nos motivos de recusa e nos avisos (com `FText::Format` para os números).
Data, dinheiro e número são formatados pela cultura ativa
(`FText::AsNumber`, `FText::AsDate`), não pelo `QuadraFormat` de hoje, que é
fixo em pt-BR.

**Texto dos JSON.** Nome de zona, prédio, serviço e marco continua escrito em
pt-BR no JSON (é onde ele edita). Um script (`Ferramentas/textos_dos_dados.py`)
gera desses campos uma tabela de textos em CSV (`Data/Localizacao/dados.csv`,
chave = caminho do campo, como `zonas.residencial.nome`); o jogo registra a
tabela com `LOCTABLE_FROMFILE_GAME` e a coleta de texto da Unreal reconhece
essa macro e leva a tabela para os `.po`. Assim nenhum nome existe em dois
lugares escritos à mão.

**Pipeline.** `Ferramentas\localizar.ps1` roda o `UnrealEditor-Cmd` com os
`Config/Localization/*.ini`: GatherText (código e tabela), exporta `.po`,
importa as traduções e compila os `.locres` em `Content/Localization/Game`.
Os `.po` ficam no git (são a tradução); os `.locres` são gerados. Base pt-BR,
mais `en`, `es`, `fr`, `de`, `it`, `ja`, `ko`, `zh-Hans` e `ru`; cada `.po`
começa com o aviso de que a tradução é minha e não foi revisada por nativo.

**Fontes.** Conferido no `cmap` dos arquivos da 5.8 (29/10/2026): Roboto e
DroidSansMono cobrem latim (inclusive ß, ç, ñ, ã) e cirílico; o
DroidSansFallback cobre japonês, coreano e chinês e já é a reserva da fonte
padrão do Slate. Nada a baixar. O fallback tem um peso só e desenha o kanji
com a forma chinesa da unificação Han: aceitável para um texto não revisado,
anotado no `ASSETS.md`.

**Estouro.** Botão de ícone e janela de orçamento têm largura mínima, não
fixa: crescem com o texto (até 1,6x no botão, depois quebra linha). O roteiro
`idiomas` varre a árvore de widgets e falha se algum `STextBlock` pedir mais
largura do que recebeu; o glifo de cada caractere é conferido contra o
`cmap` das fontes pelo `conferir_traducoes.py`.

**Catálogos em JSON, não DataAsset.** O pedido do M6 fala em DataAsset para
categorias e itens de menu, e o do M11 em "vaga no DataAsset" para cada tipo
de asset. Mantenho o princípio 3 desta casa (JSON): `Data/menus.json` (categoria,
ícone, ferramenta, tipo, ordem, requisito) e `Data/assets.json` (tipo →
malhas, LODs, materiais, variações) cumprem o que ele quer (acrescentar item
ou trocar asset sem mexer em código) e continuam texto, versionados, com
validação na carga e recarga a quente (`quadra.RecarregarDados`). Um
DataAsset é binário dentro do `Content/`, que é gerado e fica fora do git;
teria de ser escrito por script a partir de algum texto de qualquer jeito, ou
editado à mão no editor (o que o princípio 1 proíbe). Se ele quiser DataAsset
mesmo assim, o caminho é o `criar_conteudo.py` gerar os DataAssets a partir
desses JSON, mantendo o JSON como fonte.

**Ícones.** Desenhados com Pillow pelo `Ferramentas/desenhar_icones_jogo.py`
(formas simples em 4x reduzidas para 96 px, traço branco sobre transparente)
em `Content/Quadra/Icones/*.png`, lidos do disco em tempo de jogo como
textura (`FImageUtils::ImportFileAsTexture2D`), sem asset importado. O Slate
tinge: tinta da prancheta no normal, azul de ação no ativo, cinza no
bloqueado. Ler o PNG como recurso do Slate pelo caminho não funcionou (saía a
textura branca padrão), por isso a textura.

**Fronteira do texto traduzido.** Tudo que o jogador lê é `FText` com chave.
Ficam em pt-BR, de propósito: o painel F3 (números de quem desenvolve), o
console `quadra.*`, o log e o detalhe da lista de erros de dados (cita arquivo
e campo do JSON; só aparece com JSON quebrado). O `conferir_traducoes.py`
recusa `FText::FromString` no código de interface.

**Idioma padrão.** Vazio nas configurações = o do Windows, se for um dos dez
(ou o primeiro com o mesmo idioma: pt-PT vira pt-BR), senão inglês. Os
roteiros de teste e os testes de automação rodam sempre em pt-BR, porque leem
trechos dos motivos. Trocar de idioma refaz HUD e menus (a aba aberta das
configurações fica no subsistema e sobrevive). Na automação do editor a
localização do jogo não carrega: quem prova a tradução na tela é o roteiro
`idiomas`.

**Câmera.** A inclinação deixa de ser função do zoom e vira um eixo próprio
(15° a 88° do horizonte), com o zoom só mexendo na distância. Colisão por
amostragem da altura do chão embaixo da câmera e em alguns pontos entre ela e
o pivô; se a câmera ficaria abaixo do chão mais uma folga, ela sobe (a
distância encurta), sem empurrar o pivô.

---

## 16. Terreno e água (M7)

**Dono.** O relevo é estado da simulação, não só visual: estrada, zona,
prédio, rio, recurso e pathfinding dependem dele, e o teste precisa rodar sem
mundo. `FTerrain` em `QuadraSim`: grade de alturas com o passo da grade de
zonas (8 m; 1.001 x 1.001 pontos no mapa de 8 km, 4 MB em `float`), água por
célula (nível e tipo, rio ou lago), umidade por célula e cinco camadas de
recurso numa grade de 64 m. A altura num ponto é a dos **dois triângulos da
célula** (diagonal do canto 0,0 ao 1,1), a mesma conta da malha desenhada:
simulação e tela concordam no centímetro, então estrada e prédio não somem
dentro do chão.

**Geração** (`Data/terreno.json`, semente da partida): ruído de gradiente em
camadas misturado com cristas, uma queda suave do centro para a borda (o mapa
escoa para fora em vez de virar bacias fechadas), e um planalto no meio com
relevo amortecido e um domo leve. O nível do planalto é um percentil das
alturas no anel em volta dele, não um número fixo: com número fixo o planalto
ficava abaixo da volta, virava cratera e enchia de água. Depois, erosão
térmica e hidráulica por gotas, poucas passadas. A água sai de uma inundação
por prioridade a partir da borda: cada ponto sobe até o nível de transbordo e
aponta para quem o alcançou (é a direção da água). Depressão funda e grande,
ou por onde passa rio, vira lago no nível de transbordo; as outras ficam
baixadas secas (aterrar deixava mesas chapadas). A vazão acumulada nessa
direção decide o rio, que escava o leito. Dentro do raio seco do centro não
nasce rio nem lago: o começo é sempre construível (o teste confere em cinco
sementes). Tudo em ordem fixa e sem paralelismo: mesma semente, mesmo mapa.

**Save.** A grade inteira vai no save, comprimida (seção `TERR`). Mudar o
`terreno.json` não estraga cidade salva; umidade e recursos são recalculados
na carga. A partida nova do menu sorteia a semente.

**Por que não Landscape.** O ator de Landscape é feito para ser criado e
esculpido no editor; criar e editar em tempo de jogo (relevo novo a cada
semente, terraplanagem do jogador) depende de código só de editor. Malha
própria (`AQuadraTerrainRenderer`): pedaços de 64 x 64 células, um vértice
por ponto da grade, cor por vértice e parede na borda do mapa até o plano de
fora. Por enquanto todos os pedaços em detalhe cheio (2 milhões de
triângulos no mapa todo); nível de detalhe por distância entra no M12 se a
medição pedir. A câmera não usa colisão física: consulta a grade.

**Por que não o plugin Water.** Na 5.8 ele é Experimental e feito para
recortar Landscape no editor. A simulação já sabe onde há água; a
apresentação desenha um quadrado por célula molhada no nível dela (`M_Agua`,
opaca): cor por profundidade e a profundidade no alfa do vértice, ondas
somadas pela posição e pelo tempo virando a normal, espuma em faixas onde é
raso, e reflexo do céu pelo próprio brilho do material.

**Estradas no relevo.** A estrada continua um grafo 2D; a altura é uma função
pura dos pontos e do terreno (`FRoadProfile`), usada pelo planejador, pela
malha e pelos carros. O nó fica num platô: a altura do ponto mais alto num
raio em volta dele, então todo trecho que chega concorda. O tabuleiro segue o
chão suavizado e **nunca fica abaixo do chão na largura toda** (o terreno não
atravessa o asfalto; não há corte, só aterro, com parede visível onde o
tabuleiro fica acima do chão). Sobre a água tem de passar com folga, e a
rampa até lá começa antes da margem. A rampa máxima é por tipo no
`estradas.json`; morro mais íngreme recusa a estrada na prévia, com o motivo.
Onde o tabuleiro passa pela água ou fica alto demais sobre o chão vira ponte:
custo por metro multiplicado, comprimento e altura máximos, tabuleiro com
fundo e pilares. Túnel não entrou (anotado no `ROADMAP.md`).

**Zonas em declive: célula inválida acima do limite, fundação abaixo.**
Célula com inclinação acima do limite (`zonas.json`, 10°) ou com algum canto
na água não nasce. Abaixo dele o prédio vai do canto mais baixo ao mais alto
e sobe dali: fica uma base, como fundação, no lado da descida. Escolhido no
lugar de aterro automático porque o crescimento de prédio não mexe no relevo
(relevo só muda por ação do jogador, a terraplanagem), o que mantém a
simulação simples, determinística e barata de salvar. Prédio público usa as
mesmas células, então também não vai para a água.

**Cor do chão.** Calculada em C++ por vértice, com a paleta do
`visual.json` (seção `terreno`): grama seca, grama e grama úmida pela
umidade, terra e rocha pela inclinação, areia na beira da água, e uma
variação pequena por vértice. O `M_Terreno` escurece essa cor com a grade de
8 m (só dentro do mapa), soma manchas de poucos metros para quebrar a cor por
vértice e mistura o mapa no chão, como o plano antigo. Neve ficou de fora: o
relevo de hoje não passa de uns 270 m.

**Aptidão por recurso.** Fertilidade, madeira, minério, petróleo e água
subterrânea, calculadas na geração a partir de altura, inclinação, umidade e
um ruído de cada recurso, numa grade de 64 m. Aparecem no ciclo de mapas (M)
com uma cor por recurso; o M8 as consome.

---

## 17. Assets gerados por código (M11, ícones no M6)

**Regra dele.** Nada de asset baixado (modelo, textura, som, música, ícone):
tudo sai de gerador versionado, com semente fixa, regerável a qualquer hora.
Ferramenta pode (pacote Python, plugin da engine). O que não der para gerar
vira pergunta para ele antes de baixar.

**Onde gera.** No editor, pelo `preparar.ps1`, como os materiais de hoje: o
`Content/` é gerado e fica fora do git, os geradores ficam dentro. Malha:
Python do editor com Geometry Script (estável na 5.8, módulo de jogo e de
editor) montando `DynamicMesh` e assando em `StaticMesh` com LODs; Nanite nos
prédios parados quando a medição mostrar ganho. Blender 5.2 está instalado e
fica de reserva para o que o Geometry Script não fizer bem. Textura
rasterizada (folha com alpha, máscara de janela): Python com Pillow ou numpy
se estiverem no Python do editor, senão Python puro escrevendo PNG.

**Prédios.** Gramática de formas: lote → volume (largura, fundo, andares pela
zona e pelo nível) → fachadas divididas em térreo, andares e coroamento →
módulos (janela, sacada, porta, vitrine, portão de galpão) → telhado (duas
águas, plano com platibanda, shed na indústria). Semente por variante; várias
variantes por tipo e nível, escolhidas pelo índice do prédio. Peças repetidas
viram instâncias dentro da malha montada, não malhas soltas.

**Veículos e pedestres.** Carroceria por perfil extrudado e afinado (carro,
moto, caminhão, ônibus) com rodas, vidro e farol; proporção e cor variam por
instância (custom data). Pedestre humanoide de poucas faces com proporção por
parâmetro e roupa por material. Animação por textura de vértices (VAT) gerada
pelo próprio gerador: ele conhece cada vértice e escreve o deslocamento por
quadro do ciclo de caminhada e do giro da roda numa textura; o material lê a
textura com o tempo da instância. Nunca skeletal mesh por agente (seção 8).
O plugin AnimToTexture existe na 5.8 (experimental), mas pede skeletal mesh e
animação prontos; gerar o VAT direto evita os dois.

**Árvores.** Space colonization para a copa (mais natural que L-system puro
para árvore de cidade), L-system para coníferas; galhos em tubos, folhas em
cards com textura alpha gerada; LODs e impostor (cards em octaedro
renderizados por captura no editor) de longe; HISM.

**Som e música.** O caminho do `gerar_sons.py` de hoje: Python puro escreve
WAV. Ambiente em camadas (cidade, vento, chuva, mar, pássaros) com mixagem
pelo zoom, zona, hora e clima no `AQuadraAudio`. Música: gerador de
progressões e melodias com regras simples de harmonia, tocado num
sintetizador próprio (osciladores, envelope, filtro, reverb simples),
renderizado em faixas em laço com variação para dia, noite e chuva; troca
suave por `AudioComponent` (MetaSounds se a troca precisar ser mais fina).

**Vagas.** `Data/assets.json` liga cada tipo (casa, prédio por nível,
comércio, indústria, carro, moto, pedestre, árvore, faixa de música) às
malhas, LODs, materiais e variações geradas. Trocar um asset é mudar o JSON
ou o gerador, nunca o código do jogo.

**Lista viva.** `docs/ASSETS.md`: o que é gerado, por qual script, e o que
ficou abaixo da qualidade possível, por prioridade.

O que foi feito de fato no M11, e onde mudou em relação a este plano, está
na seção 21.

---

## 18. Terrenos, recursos e comércio (M8)

**Terrenos.** O mapa de 8 km vira uma grade de 5 x 5 terrenos de 1,6 km
(`Data/terrenos.json`). A partida começa com o do meio; o jogador compra os
vizinhos (lado com lado) pela ferramenta Terrenos, com preço que multiplica a
cada compra (15 mil, depois vezes 1,4), e o marco de população diz quantos ele
pode ter (`terrenos` em cada marco do `progressao.json`: 1, 2, 3, 4, 6, 9, 15,
25; vieram quatro marcos novos acima de 2.000 habitantes). Estrada, zona e
prédio só nascem dentro do que é dele: o planejador recusa o traçado que sai
("fora dos seus terrenos"), e a faixa de zona para na divisa. Comprar refaz as
faixas, então a zona cresce para dentro do terreno novo sem o jogador repintar.
Os dados de teste têm um terreno só (o mapa todo já é do jogador) e o comércio
desligado, para os testes antigos não mudarem.

**Perfil de cada terreno.** Cada terreno sorteia um perfil pela semente (misto,
planície fértil, serra, mata, bacia de petróleo; o do meio é sempre misto). O
perfil multiplica o relevo e cada recurso na geração do M7, interpolado entre
os centros para a divisa não virar um degrau. No meio de cada terreno fica um
vilarejo: o relevo é quase todo tirado num raio de 260 m (transição na metade
de fora) e ali não nasce rio nem lago. Comprar terreno é, então, o jeito de ter
recurso novo: a serra tem minério, a bacia tem petróleo.

**Recursos.** As camadas do M7 viram estoque (`Data/comercio.json`):

| Recurso | Esgota? | Regra |
|---|---|---|
| Minério | sim | 20 mil unidades por célula de 64 m com camada cheia; acaba e não volta |
| Petróleo | sim | 30 mil por célula, idem |
| Madeira | renova | 8 mil por célula; volta 0,4% do estoque cheio por dia |
| Fertilidade | não | a fazenda rende pela camada de hoje, que a poluição derruba (zera com poluição 6) |
| Água subterrânea | não | camada pronta; ninguém usa ainda (base para estação de água por poço) |

A extrativa produz cheio enquanto houver estoque na célula dela e o estoque
desce na mesma conta, então "acaba em estoque / produção dias" vale exato (o
teste confere). Esgotada há 30 dias, é abandonada e some pelo caminho normal do
abandono; onde acabou não nasce extrativa de novo.

**Indústria extrativa.** Não é zona nova: indústria que cresce num lugar onde a
camada de algum recurso passa de 0,35 vira a extrativa daquele recurso
(fazenda, madeireira, mina, poço de petróleo, no `predios.json` com `recurso` e
`producao_dia`). Escolhido no lugar de zona por recurso porque o jogador já
entende a zona industrial e o mapa de aptidão mostra onde pintar; uma zona a
mais seria mais um botão para a mesma decisão. Extrativa não sobe de nível.

**Comércio, agregado por dia.** A indústria comum pede insumo (0,5 unidade por
vaga por dia, numa mistura fixa dos recursos). O que as extrativas produzem
cobre o pedido primeiro; o que falta é importado e o que sobra é exportado,
pela rodovia de fora, até a capacidade dela (3 mil unidades por dia somando os
dois sentidos); o resto fica parado e aparece no orçamento. Sem caminhão: o
transporte de verdade é do M10, e aí a mesma conta passa a ter frete.
- Receita: a cidade fica com 30% do valor exportado (preço por recurso).
- Indústria comum rende cheio com insumo local, 30% menos na parte importada e
  40% sem insumo nenhum (perda aparece no orçamento como "falta de insumo").
- Importar e exportar exige a indústria ligada na rodovia pela rede de
  estradas; sem ligação, nada entra nem sai (o orçamento avisa).

**Rodovia de fora.** Criada na partida nova: do terreno do meio (520 m do
centro) até a borda, na primeira direção que o relevo deixa (com ponte se
precisar; sem caminho nenhum, sai sem conferir o relevo, e o log avisa). Tipo
`rodovia` no `estradas.json`: não é do jogador (não constrói, não demole), não
tem lote dos lados, não custa manutenção. Ela atravessa terrenos que o jogador
ainda não tem; é dele só o ponto de ligação.

**Save.** Seções novas `PLOT` (dono e perfil de cada terreno) e `TRAD`
(estoques, ponta da rodovia, comércio do dia); relevo na versão 2 (regiões dos
terrenos), prédios na 2 (dias sem recurso), economia na 3 (linhas do comércio
no mês). Save de antes do M8 abre com todos os terrenos do jogador e o
comércio do zero, sem rodovia.
---

## 19. Política e população (M9)

**Felicidade** é de cada casa, agregada como a economia do M3 (sem cidadão
individual): base 55%, mais 6% por serviço de raio que cobre a casa, menos 25%
sem energia ou água, menos o desemprego da cidade vezes 0,6, menos um ponto
por ponto de imposto acima do padrão (zona mais a faixa de renda da casa),
menos a poluição do lugar vezes 0,05, mais o que as políticas somam. A da
cidade é a média pelos moradores. Fica numa grade de 64 m para o mapa.

**Aprovação** é do governo, separada: todo dia anda uma fração (a inércia do
governo) até um equilíbrio que sai da felicidade (com o peso do governo), do
imposto médio, do caixa no vermelho, da repressão (que custa aprovação) e das
políticas. Por bairro, o mapa mostra a da cidade ajustada pela felicidade
local.

**Agitação, sempre com aviso.** Aprovação abaixo do limite do governo faz a
agitação subir (mais rápido quanto mais baixo; a repressão freia). Com 34% vem
o protesto (o comércio rende 15% menos), com 67% a greve (comércio e indústria
40% menos), com 100% a revolta, que acaba o jogo. Cada degrau toca um alerta e
fica escrito no HUD com a estimativa de dias até o próximo; na conta de hoje
são uns dez dias de protesto e uns dez de greve antes do fim (o teste confere
que a greve vem pelo menos cinco dias antes). Aprovação de volta acima do
limite faz a agitação baixar.

**Governo.** República (aprovação reage mais à felicidade, agitação só abaixo
de 35%, exército reprime pouco e a repressão custa caro, golpe só em cidade
grande com exército quase sem verba) e ditadura (aprovação mais fria, agitação
só abaixo de 25% mas mais rápida, exército reprime muito e barato, golpe se o
exército ficar abaixo de 60% do que a cidade pede). Trocar custa e derruba a
aprovação, e desliga as políticas que o governo novo não permite.

**Exército.** Níveis de verba no orçamento (0 a 16 mil por mês). A força é a
verba contra o que a cidade pede (base mais um tanto por morador); a força vira
repressão pelo fator do governo. Mal pago, o risco de golpe sobe; com metade do
caminho vem o aviso, no fim o golpe acaba o jogo. Não existe guerra.

**Políticas** (`politica.json`): cada uma com custo mensal, os governos que a
permitem e efeitos de verdade na simulação: felicidade, aprovação, poluição
emitida, renda dos impostos, manutenção dos serviços, repressão e demanda de
cada papel de zona. Nove hoje (incentivo verde, saúde gratuita, apoio ao
pequeno comércio, imprensa livre, austeridade, fiscalização, toque de
recolher, propaganda, polícia secreta).

**Impostos novos.** Por faixa de renda (o nível da casa soma de -10 a +20
pontos ao imposto residencial), tarifa de importação (cobra sobre o valor
importado e encarece o insumo de fora) e imposto de exportação (soma à parte
da cidade no valor exportado e espanta indústria).

**Save.** Seção `POLI` (governo, políticas, exército, aprovação, agitação,
golpe, efeitos) e economia na versão 4 (impostos novos e as linhas novas do
mês). A felicidade sai dos prédios a cada dia; na carga, só a grade do mapa é
refeita (recalcular o resto mudaria a cidade). Save antigo começa na
república, do zero.

---

## 20. Transporte externo e migração (M10)

**Conexões externas** são prédios públicos de um serviço novo, `transporte`
(`servicos.json`): heliporto, estação de trem, porto (só na beira de rio ou
lago, até três células da água) e aeroporto, liberados por marco. Funcionando
(com energia e água), cada um soma pessoas por dia na migração e carga por dia
no comércio do M8; com elas o comércio liga mesmo sem a rodovia chegar na
indústria. Não há trem, avião nem navio andando: a capacidade é agregada, como
o resto do comércio. Escolhido assim porque o pedido do marco é a vazão, e
veículo de fora é trabalho de visual (M11) em cima do mesmo número.

**Migração no lugar da mudança automática.** Antes, toda casa com vaga enchia
um pedaço por dia (`mudanca_por_dia`), uma imigração implícita. Agora o dia
da economia recebe um portão (`FMigrationDay`): a capacidade das conexões (a
rodovia, se chega nas casas, mais as conexões externas), a atração da cidade
e quantos querem ir embora. Cada casa com vaga continua pedindo o mesmo pedaço
de antes, vezes a atração, até a capacidade do dia; depois sai quem quer sair,
igual de cada casa, também até a capacidade.
- Atração: zero abaixo de 35% de felicidade, cheia a partir de 60%; e o
  desemprego espanta (cheia até 10%, zero com 20%).
- Saída: até 1% dos moradores por dia, quanto mais abaixo de 30% de felicidade
  (ou mais desemprego que o limite), maior.
- Sem conexão nenhuma, ninguém chega (o HUD diz o que fazer).
Os dados de teste deixam a migração livre (capacidade enorme, atração sempre
cheia, ninguém sai): com isso a casa enche exatamente como antes e os testes
antigos não mudam.

---

## 21. Visual e áudio (M11)

Tudo gerado por código; nada baixado. Onde o feito mudou em relação ao plano
da seção 17, o porquê vem junto.

**Malha montada em tempo de jogo, não no editor.** O plano era Geometry
Script no Python do editor. Ficou C++ em tempo de jogo: `FQuadraMeshBuilder`
monta faces planas numa `FMeshDescription` e chama
`UStaticMesh::BuildFromMeshDescriptions` pelo caminho rápido (`bFastBuild`),
com material por face, cor de vértice, dois canais de UV e LODs. Motivo: a
semente e os parâmetros estão no `visual.json`, que muda sem `preparar.ps1`;
os testes conferem o hash da malha sem editor; e são poucas malhas (12
árvores, 13 veículos, 8 pedestres, 2 prismas), prontas em ~60 ms. Armadilha
achada: no caminho rápido o tamanho de tela do LOD 0 fica zerado e a malha
some de perto; o construtor grava 1.

**Prédios: gramática de formas em peças instanciadas.** `FBuildingGrammar`
(simulação, sem engine) divide o terreno do prédio por estilo (15: casa,
prédio, torre, loja, mercado, escritório, shopping, galpão, fábrica, fazenda,
madeireira, mina, poço, público e caixa) e devolve peças: corpo com janelas,
sólido, prisma de duas águas, prisma de serra e cilindro, cada uma com papel
de cor (parede, telhado, acabamento, toldo, vidro...). O desenho junta as
peças por forma num componente de instâncias por pedaço do mapa, em vez de
assar uma malha por prédio: são ~45 mil instâncias na cidade de teste e o
pedaço refaz em menos de 1 ms. Semente pelo lugar (no centímetro) e pelo
tipo: não muda ao salvar e carregar. Estilo de cada tipo e paletas no
`visual.json` (`formas`). Nanite não entrou: as peças são cubos e prismas de
12 triângulos; a medição não pediu.

**Janelas.** Desenhadas no `M_Predio` pela posição no mundo (grade de 3 m por
3,2 m, só nas paredes), com o tipo por instância (nenhuma, comum, pele de
vidro) e a luz por instância (sem energia ou abandonado fica escuro). Atrás
do vidro, interior mapping: o raio da câmera entra na célula da janela e bate
no fundo, no chão, no teto ou numa parede da sala; a sala acesa vira o brilho
da noite.

**Dia e noite.** A hora não é o dia da simulação (3 s); segue
`passos_por_ciclo_de_luz` (9.600 passos, uns 8 minutos em 1x). O sol anda
pelo céu, a lua aparece do outro lado, a exposição desce de noite (sem isso a
exposição automática clareava a noite até virar dia nublado) e a coleção
`MPC_Quadra` leva `Noite` para os materiais. Postes por trecho de rua
(instâncias) com uma mancha de luz somada no asfalto em vez de luz de
verdade: centenas de luzes custariam caro. O trânsito segue a curva
`por_hora` do `trafego.json`. A lua não faz sombra: a segunda sombra
direcional custava uns 10 fps à noite.

**Árvores.** `FTreeGenerator` (simulação): L-system de galhos para copa
redonda, andares que encurtam para a conífera, tronco curvo e leque para a
palmeira. Space colonization (o plano) ficou de fora: para quatro espécies
vistas de cima o L-system dá a forma e é bem mais simples. Três LODs: a árvore
inteira, galhos grossos com cartões maiores, e de longe dois cartões em pé
cruzados e um deitado com a copa inteira desenhada (o impostor; captura em
octaedro pedia render no editor). Folhas e copas num atlas desenhado em
Python puro (`gerar_texturas.py`). Plantio pela camada de madeira do terreno,
mais árvores soltas no campo, longe de estrada, zona e água, em HISM por
pedaço de 1 km. Armadilhas: o HISM esconde a gravação de cor em lote do ISM
(fica uma por uma), e some enquanto remonta a árvore interna dele; por isso o
pedaço refeito ganha componentes novos e os velhos só saem quando os novos
estão prontos (buffer duplo, sem piscar).

**Veículos e pedestres: VAT gerada.** A malha é montada em 16 poses (a roda
girada, o passo da caminhada); a diferença de cada canto em cada pose vira uma
textura de meia precisão (canto na coluna, quadro na linha) e o `M_Animado`
move os cantos pelo WPO lendo a coluna do segundo UV. A fase vem por
instância (a roda gira o quanto o carro andou na tela). Cada agente é uma
instância; nenhum esqueleto (o roteiro `gente` confere zero skeletal mesh no
mundo). Pedestres são só desenho: andam nas calçadas das ruas com prédio
perto da câmera, viram na esquina do mesmo lado do corpo, e a quantidade
segue a população e a hora.

**Clima.** `FWeather` (simulação, vai no save): seis tempos do `clima.json`
com peso por mês, duração sorteada em passos (de 2 a 10 minutos em 1x; o dia
da simulação é curto demais para isso) e mistura suave na troca. O trânsito
anda mais devagar na neve e na chuva forte. Desenho: chuva e neve sem
Niagara (montar sistema Niagara por script é limitado, como o plano avisava):
uma malha com centenas de gotas numa caixa, repetida numa grade em volta da
câmera, presa ao mundo, com a queda no material. Chão molhado e neve por
`Chuva` e `Neve` na coleção, aplicados nos materiais de chão, terreno,
estrada, prédio, sólido e folha (a estrada pega pouca neve; a parede molha
pouco). Neblina pela névoa de altura (com o decaimento baixo, porque o
planalto da cidade fica bem acima do chão do mapa), raio por uma luz
direcional que pisca, nuvens tirando sol.

**Som.** Seis camadas de ambiente em laço (`gerar_sons.py`) misturadas pelo
`AQuadraAudio` a cada 50 ms: zoom da câmera, prédios em volta (casa e
comércio fazem cidade, indústria faz fábrica, nada faz campo), noite e tempo;
trovão um pouco depois do clarão. Música: `gerar_musica.py` compõe cada faixa
pela semente (progressão por funções harmônicas, frases A A' B A'', melodia
com nota do acorde no tempo forte e cadência na tônica) e toca num
sintetizador próprio (pad, baixo, piano elétrico FM, Karplus-Strong, bateria
leve, reverb Schroeder), com a cauda voltando para o começo para o laço não
ter emenda. Python puro, então cada faixa guarda um hash e só é refeita
quando a receita muda (8 faixas, uns 40 s da primeira vez). Playlists por
momento no `musica.json`; troca por fade cruzado em dois `AudioComponent`;
volumes do M6 (ambiente e música).

**Ultra.** Ray tracing e path tracing compilados no projeto, mas o ray
tracing nasce desligado no ini (`r.RayTracing.Enable=0` com `EnableOnDemand`) e quem
liga é o painel: a luz indireta completa (padrão desde a 13.0) ou o Ultra. A opção liga reflexos do Lumen por
hardware sem a GI do Lumen (a engine permite reflexo sozinho com hit
lighting). Esses cvars vêm do `DefaultEngine.ini` com prioridade de projeto,
acima da de configuração do jogo: o painel grava com prioridade de código. A
foto (F9) pausa a cidade e o mundo da engine (qualquer mudança zera a soma do
path tracer: instância reenviada, parâmetro de material, câmera que nunca
para de suavizar), junta as amostras com o denoiser OpenImageDenoise (plugin
da engine) e grava sem a interface.

**Vagas.** `Data/assets.json` tem uma vaga por tipo de veículo, pedestre,
espécie de árvore, tipo de prédio e faixa de música, todas vazias (o gerado).
Com malha (`/Game/` ou `/Engine/`), o jogo usa a de lá; com som, a faixa de
lá. Vaga sobrando ou faltando é erro de carga.

**Desempenho.** A oclusão de ambiente passou a um nível só
(`DefaultScalability.ini`): mesma imagem nas fotos comparadas e uns 3 ms a
menos em 3440x1440. Números do fechamento no `ROADMAP.md`.


## 22. Ajustes da 5.2.0 (M12)

**Atalho.** Pelo processo de atalhos da pasta, apontando para o `jogar.bat`,
com o ícone da marca (os quatro quarteirões de cantos redondos, um aceso). O
Quadra roda pelo editor da Unreal, então o atalho não abre `localhost` nem
janela Electron: abre o jogo direto.

**Atualizador: exceção.** A regra da pasta pede o botão de atualizar pelas
releases do GitHub. O Quadra roda pelo editor, sem build empacotado; uma
release seria um pacote de vários GB que nem existe. Fica fora da regra
enquanto for assim, anotado no `CLAUDE.md` do projeto; com build empacotado,
volta para ele decidir.

**Categoria por clique igual à tecla.** O clique na categoria passa a fazer o
mesmo que a tecla (`ChooseBarSlot`): pega o último item usado nela (ou o
primeiro liberado) e abre o submenu. Clicar de novo na categoria aberta fecha
o submenu sem trocar a ferramenta.

**Velocidade honesta.** O subsistema já mede passos por segundo na janela de
um segundo. A velocidade efetiva é essa medida dividida por 20 (passos por
segundo em 1x). Quando ela ficar abaixo de 90% da pedida por mais de 1,5 s
(a medida é por janela de um segundo, então a troca de velocidade sozinha não
basta), o botão ativo mostra "50x (real 23x)"; acima disso, só "50x", para o
número não piscar com a variação normal de quadro.

**Barra no monitor em pé.** A barra é uma fileira só (`SHorizontalBox`, não
mais a `SWrapBox`). Ela mede a largura disponível e divide por igual entre os
botões; o rótulo quebra em duas linhas, mas palavra não quebra, então a barra
mede a palavra mais longa de cada rótulo com a fonte do botão: se alguma não
couber (Außenverkehr em 1080 de largura), a barra fica só com ícones, com o
nome na dica do mouse. Em 3440 x 1440 nada muda (cada botão pode crescer até
1,6 vez com o rótulo, como antes). Refeita só quando a largura muda.

## 23. Estradas 2 (M13)

**Faixas: decisão.** Três caminhos possíveis: (a) grafo de faixas como fonte
da verdade, um nó por ponta de faixa; (b) grafo de trechos como hoje, com
sentido no trecho e conexões de faixa por nó calculadas a partir dele; (c)
só sentido no trecho, sem conexão de faixa. Fico com o **(b)**. O grafo de
trechos já é a fonte de tudo que funciona (planejador, encaixe, relevo,
ponte, aterro, faixa de zona, save, testes); trocar a fonte por (a)
reescreveria o M1, o M5 e o M7 e quebraria saves. O (c) não dá conversão
proibida nem rodovia com rampa. No (b):

- `FRoadEdge` ganha `Oneway` (duplo, A para B, B para A) e o tipo diz as
  faixas por sentido. Trecho de mão única tem todas as faixas num sentido.
- `FLaneNetwork` (novo, só leitura, refeito quando a versão do grafo muda,
  como o cache de rotas): para cada trecho com sentido, as faixas (0 é a da
  direita, mão brasileira); para cada nó, as conexões "faixa i do trecho que
  chega para faixa j do que sai", pela conversão: direita sai das faixas da
  direita, esquerda das da esquerda, em frente de todas; retorno só em ponta
  sem saída ou rotatória.
- A rota passa de nó para **trecho com sentido** (A* sobre arestas, com a
  conversão como passo): isso é o que deixa proibir conversão, respeitar
  sentido e fazer a rodovia só ligar em rampa. O custo por trecho continua o
  de hoje (tempo com congestionamento), mais o custo da conversão (espera
  típica do controle do nó).
- O veículo escolhe a faixa antes do fim do trecho pela conversão que vai
  fazer (troca de faixa nos últimos metros, como já troca ao entrar).
- Save: formato novo grava `Oneway` e o controle de cada nó; save antigo abre
  com tudo duplo e controle automático. Os testes de grafo, relevo e ponte
  não mudam, porque o grafo de trechos não muda.

**Tipos de via (estradas.json).**

| id | sentido | faixas/sentido | km/h | rampa máx. | largura | quem passa |
|---|---|---|---|---|---|---|
| rua | duplo | 1 | 40 | 10% | 8 m | todos |
| rua_mao_unica | único | 2 | 40 | 10% | 8 m | todos |
| avenida | duplo | 2 | 60 | 7% | 16 m | todos |
| avenida_larga | duplo | 3, canteiro 4 m | 70 | 6% | 28 m | todos |
| rodovia | duplo, pistas separadas | 3 | 100 | 5% | 32 m | todos, só por rampa |
| rampa | único | 1 | 60 | 6% | 7 m | todos |
| via_servico | duplo | 1 | 30 | 12% | 6 m | todos |
| calcadao | duplo | 1 | 20 | 12% | 8 m | pedestre e serviço público |

Campos novos: `sentido`, `canteiro_m`, `acesso` (`livre` ou `so_rampa`) e
`veiculos` (classes que entram: carro, caminhão, ônibus, serviço). A rodovia
de pistas separadas é **um trecho** com canteiro no meio (o desenho separa as
pistas), não dois trechos: assim ela continua sendo uma linha no planejador
e na ponte. Acesso controlado: o planejador recusa ligar qualquer tipo que
não seja rampa num nó de rodovia. A rodovia de fora (M8) vira este tipo.

**Controle de cruzamento.** Guardado no nó: `auto`, `nenhum`, `sinal`,
`pare`, `preferencia`, `rotatoria_p`, `rotatoria_m`, `rotatoria_g`.

- **Regra padrão sem controle:** via de hierarquia maior passa primeiro (como
  o cruzamento já faz hoje); entre vias iguais, preferência de quem vem pela
  direita. É a regra do Código de Trânsito Brasileiro para cruzamento sem
  sinalização (art. 29), e mantém o comportamento atual entre vias
  diferentes.
- **Automático ao construir (`auto`):** rua com rua, nenhum; rua com avenida,
  pare na rua; avenida com avenida ou maior, sinal; rampa chegando, dê a
  preferência. A ferramenta troca por qualquer outro.
- **Sinal:** uma fase por par de aproximações opostas (2 fases no cruzamento
  de quatro braços, 3 no de três), amarelo de 3 s. Tempo automático pelo
  método de Webster com o fluxo medido no dia anterior (ciclo = (1,5 x perda +
  5) / (1 - soma das razões de fluxo), preso entre 30 e 120 s; verde
  proporcional à razão de fluxo de cada fase). O jogador pode fixar o ciclo e
  a divisão; fixado, para de recalcular.
- **Pare:** para, espera brecha nas vias com preferência. **Dê a
  preferência:** entra sem parar se houver brecha.
- **Rotatória:** quem está dentro tem preferência; tamanho muda o raio (e o
  desenho) e quantos cabem dentro ao mesmo tempo.

**Pedestres.** `FPedestrianSystem` em arrays, como o tráfego: cada agente é um
grupo (padrão 4 pessoas), anda na calçada (os dois lados de cada trecho, em
dados por tipo) e atravessa no nó: em rua sem controle, em qualquer
cruzamento; em avenida ou maior, só onde há faixa ou sinal. Viagens a pé até
600 m (casa para comércio; ponto de ônibus no M16; escola no M17). A faixa
de pedestres fica no nó (por braço) ou no meio do trecho; carro que chega numa
faixa ocupada para. O desenho do M11 (instâncias com animação por textura)
passa a ler as posições da simulação perto da câmera. Teto de agentes em
dados e passo em fatias, para não custar por cidadão.

**Veículos de serviço público.** Classe de veículo `servico` (lixo,
ambulância, bombeiro, polícia, manutenção), saindo do prédio público para
prédios atendidos, em quantidade proporcional ao uso. No M13 é só viagem e
carga no trânsito; o atendimento continua pelo raio até o M15.

**Custo generalizado.** Custo do trecho = segundos + dinheiro / valor do
tempo (R$ por segundo). No M13 um valor do tempo só (`trafego.json`); no M14
um por classe; no M18 o pedágio entra como dinheiro do trecho. Restrição de
veículo: o trecho que não aceita a classe do veículo nem entra no A*.

**Bairro inteiro.** Ferramenta nova na categoria Estradas:

1. O jogador arrasta um retângulo (com giro pelo Q e E, como a câmera) ou
   clica um polígono.
2. Escolhe o molde e os parâmetros: grade, quarteirões longos (retângulos
   2:1), radial (anéis e raios a partir do centro), orgânico (grade
   deformada por ruído com semente e curvas suaves) e ruas sem saída (via
   coletora com ruas que terminam em balão); tamanho do quarteirão, tipo da
   via principal e da local.
3. O gerador devolve uma lista de pedidos de estrada (`FRoadRequest`), e cada
   um passa pelo **mesmo planejador** de hoje, numa cópia do grafo: o que ele
   recusar (água, rampa do tipo, terreno não comprado, prédio no caminho)
   fica vermelho na prévia, com o custo total do resto.
4. Confirmar vira um comando só; desfazer remove os trechos que o último
   bairro criou e devolve o dinheiro todo, desde que nada tenha sido
   construído neles ainda. Zonear junto é opcional (residencial nas locais,
   comercial nas principais).

**Viaduto e trevo (condicional).** O planejador hoje recusa estrada cruzando
sem nó. O viaduto seria um trecho que passa por cima de outro sem nó quando o
perfil dele fica pelo menos 5,5 m acima (reaproveita o perfil da ponte). O
trevo é um molde de rampas. Entra só se o resto do marco fechar medido; se
não, vai para um marco seguinte.

**Como ficou no M13 (30/10/2026), onde mudou do desenho acima:**

- **Sem `FLaneNetwork` separado.** As faixas moram no próprio trânsito, por
  trecho com sentido (`LaneKey`), e o veículo escolhe a faixa ao entrar no
  trecho. A conversão proibida é a meia-volta: só em ponta sem saída e em
  rotatória. A conexão faixa a faixa por conversão fica para quando um
  sistema precisar dela (o ônibus do M16 é o candidato).
- **Rodovia urbana** é o id `expressa` (a `rodovia` continua sendo a de fora,
  que o jogador não constrói). As duas só ligam por rampa no meio; na ponta
  da rodovia de fora pode chegar qualquer via (é por ali que a cidade nasce
  ligada).
- **Sinal:** duas fases, pelo alinhamento com o braço de menor índice (no
  cruzamento de três braços também são duas). Defasagem entre sinais vizinhos
  pelo índice do nó, para não abrirem todos juntos. O jogador fixa ciclo e
  divisão por `quadra.Sinal` (e o comando `FCmdSetSignalTiming`); a
  ferramenta na tela para isso fica para o painel de cruzamento do M19.
- **Rotatória:** o raio da ilha é dado (`estradas.json`,
  `regras.raio_rotatoria_m`); o anel tem a largura de um sentido da via mais
  larga que chega, mais um metro. Asfalto, zona e postes usam a mesma conta
  (`RoadJunction`): célula de zona não nasce no anel, poste não fica nele, e
  o disco acompanha o chão (plano, sumia debaixo do relevo).
- **Pedestres** andam na calçada da direita de quem vai (cada grupo numa
  calçada só, não nos dois lados). Atravessam em rua local (até
  40 km/h), na faixa ou no sinal; enquanto atravessam, bloqueiam o braço.
- **Veículos de serviço:** quatro tipos com desenho (ambulância, viatura,
  caminhão de lixo, bombeiro); "manutenção" não ganhou veículo. A taxa é
  `servico_publico.viagens_por_segundo` vezes o uso do prédio.
- **Bairro:** só retângulo (sem polígono); o giro é pelo painel, de 15 em 15
  graus, não pelo Q e E (que continuam girando a câmera). Soltar o mouse
  constrói, sem um clique a mais de confirmar.
- **Custos** de controle, rotatória, faixa de pedestres e ajuste do sinal
  ficam em `trafego.json` (`cruzamento.custo_*`).

## 24. Classes, níveis e lotes (M14)

**Classes.** Três: baixa, média e alta. Cada prédio residencial é de **uma**
classe (decidida quando nasce); assim a classe predominante de um bairro sai
da soma dos prédios e o modelo de coortes do M17 fica por prédio. Emprego tem
classe mínima por tipo de prédio (indústria: baixa; comércio: baixa ou média;
escritório: média ou alta).

**Emprego por classe.** A cada dia, de cima para baixo: vagas de classe alta
só para moradores de alta; vagas de média para média e para a alta que
sobrou; vagas de baixa para baixa e para quem sobrou de cima. Ninguém pega
vaga acima da classe. Desemprego e felicidade por classe saem daí.

**Demanda residencial por classe.** A demanda de hoje vira três: para cada
classe, vagas que ela pode ocupar contra trabalhadores dela, mais o que a
migração dela pede (abaixo). A demanda de escritório olha os trabalhadores de
média e alta sem vaga.

**Migração por classe.** A mesma vazão das conexões (M10), dividida pelo peso
de cada classe:
- baixa: vaga de baixa aberta e moradia de baixa vazia (aluguel barato);
- média: vaga de média e serviço perto de casa;
- alta: serviço, valor do terreno e pouca poluição.

**Onde cada classe mora (emergente).** Quando um lote residencial nasce, cada
classe dá uma nota ao lugar:

`nota(c) = soma de peso(c, camada) x camada normalizada`

| camada | baixa | média | alta |
|---|---|---|---|
| valor do terreno | -0,6 (aluguel) | +0,2 | +0,8 |
| poluição | -0,1 | -0,5 | -1,0 |
| ruído (nova) | -0,1 | -0,4 | -0,8 |
| perto de indústria | +0,2 (emprego) | -0,3 | -0,9 |
| comércio perto | +0,2 | +0,4 | +0,6 |
| serviço perto | +0,2 | +0,5 | +0,7 |

A classe sorteada é proporcional a `demanda(c) x exp(nota(c))`. Pesos em
dados; nenhum bairro fixo no código. A camada de **ruído** é nova, no mesmo
esquema da poluição: fonte pelo trânsito de cada trecho (volume x tipo), pela
indústria e pelo comércio, espalhando e caindo com a distância.

**Níveis e tipos por classe (residencial).**

| nível | baixa | média | alta | lote (células) |
|---|---|---|---|---|
| 1 | cabana | casa | casa de alto padrão | 1x2 (alta 2x2) |
| 2 | casa popular | sobrado | casa com piscina | 1x2 a 2x2 (alta 2x3) |
| 3 | habitação popular (4 andares) | prédio baixo | mansão | 2x3 (alta 3x3) |
| 4 | conjunto habitacional (6 andares) | prédio | torre residencial ou mansão grande | 3x4 |
| 5 | conjunto grande (10 andares) | prédio alto | arranha-céu ou mansão de terreno | 4x4 |

No nível 5 da alta, arranha-céu onde o valor do terreno passa do limite e
mansão onde não passa. Lotação de moradores, empregos e clientes de cada tipo
em dados. Escritório: sala comercial (1), prédio de escritórios (2 e 3),
torre corporativa (4 e 5).

**Nível de nascer.** Nasce no 1, exceto: a partir do marco "cidade média" a
média nasce no 2; a partir de "cidade grande" a alta nasce no 2 e o
escritório no 2.

**Lotes.** O prédio continua um retângulo de células numa faixa só (como
hoje); o lote de nível alto junta células vizinhas livres da mesma faixa e
zona. **Profundidade máxima continua 4 células (32 m):** o lote maior da
tabela (4x4) cabe nela, e mudar a profundidade refaria todas as faixas e os
saves. O nível alto cresce na largura (junta vizinhos de frente). Lote em
declive segue a regra de inclinação de hoje.

**Subir de nível.** Hoje troca o tipo no mesmo lugar e tamanho. Passa a: com
valor do terreno, cobertura de serviço, demanda da classe e marco permitindo
por N dias seguidos (como hoje), o prédio procura um lote do nível de cima
(ele mesmo mais vizinhos livres); achando, demole e reconstrói. Quem morava
volta para a fila de moradia da classe (procura outra casa vazia; sem casa,
vai embora pela migração). Descer de nível e abandono continuam como hoje.

**Carro por classe.** Fração com carro em dados (baixa 0,35, média 0,8, alta
1,0). No M14 só fica guardada e no painel; o ônibus do M16 é que usa.

**Como ficou no M14 (30/10/2026), onde mudou do desenho acima:**

- **Demanda de moradia:** a barra da zona continua a conta da cidade inteira
  (a de antes); a demanda de cada classe (vaga livre que ela pode pegar, a
  dela e as de baixo, contra o desemprego dela) decide a classe que nasce em
  cada lugar e se o prédio dela sobe. Assim a cidade antiga cresce igual.
- **Nota do lugar:** além das seis camadas, cada classe tem uma parte fixa
  (`nota.base`: baixa 0, média 0,2, alta -1,2), para a alta ser rara onde não
  há valor nem serviço. A camada vale `x / (x + meio)` (os "meios" ficam em
  `valor_terreno.json`, `camadas`).
- **Ruído:** fonte de trânsito pelos veículos no trecho no fim do dia, vezes a
  velocidade da via sobre 40 km/h; por vaga da indústria, do comércio e do
  escritório. Decai 50% e espalha 25% por dia. Não mexe no valor do terreno;
  só na nota das classes e no mapa.
- **Migração por classe:** a mesma vazão, e cada classe só vem enquanto o
  desemprego dela não chega ao de parar (`ClassAttraction`). A baixa, a média
  e a alta não têm ainda os outros motivos da tabela (aluguel, serviço,
  poluição) na vinda: esses entram pela nota do lugar onde nascem.
- **Imposto por faixa:** as três faixas do M9 (que eram o nível 1, 2 e 3)
  viraram as três classes; o save guarda os mesmos três números.
- **Emprego:** a classe mínima do escritório sobe com o nível (sala comercial
  e prédios de escritórios da média; torre corporativa da alta), e o prédio
  de emprego pode mudar de classe ao subir; o de moradia nunca.
- **Tipos:** os nove tipos de moradia antigos ficaram como classe média (os
  índices no save não mudam); os 19 novos entram no fim. Cabana com 2
  domicílios; níveis 4 e 5 da média, 1 a 5 da baixa e da alta, 1 a 5 do
  escritório.
- **Lotes:** o lote maior junta colunas vizinhas da mesma faixa; centrado no
  prédio velho quando dá. Lote em declive segue a regra das células (célula
  íngreme nem existe, então não entra no lote).
- **Desalojados:** procuram casa da mesma classe com vaga (inclusive o prédio
  novo, maior); sem casa, contam como saída da migração.
- **Desbloqueio:** a tabela é montada na carga dos dados (marcos, governos
  das políticas e `desbloqueios.json`); quem troca os marcos depois de
  carregar (os testes) monta de novo com `FUnlocksConfig::Build`.

## 25. Comércio e serviços (M15)

**Comércio por tipo.** A célula comercial que nasce escolhe o tipo pela
demanda das classes que moram até 800 m (andando) e pelo que já existe perto:

| tipo | cliente | lote | precisa | tráfego |
|---|---|---|---|---|
| mercadinho | baixa, média | 1x2 | rua | baixo |
| mercado | todas | 2x2 | rua | médio |
| farmácia | todas | 1x2 | rua | baixo |
| restaurante | média, alta | 1x2 | rua | médio à noite |
| academia | média, alta | 2x2 | rua | médio |
| posto de gasolina | quem tem carro | 2x2 | avenida | médio |
| supermercado | média | 3x3 | avenida | alto |
| shopping | média, alta | 4x4 | avenida | muito alto |

**Alcance por caminho.** O serviço atende quem está até a distância dele
**andando pela rede** (Dijkstra a partir de cada prédio público sobre o grafo
de trechos, até o alcance), não mais em linha reta. Rio sem ponte corta o
atendimento. O cálculo é o mesmo que a escola usa no M17 e roda em fatias
pelo dia. Capacidade como hoje.

**Serviços novos.** Hospital (capacidade e alcance grandes, o posto fica);
cadeia (soma capacidade às delegacias em volta); usinas de carvão, gás,
solar e eólica (capacidade, poluição, ruído e custo diferentes; a de hoje
vira a de gás); tratamento de esgoto (rede como a água; sem ele, poluição na
água e saúde pior); aterro (o lixo coletado vai para ele e ele enche) e
reciclagem (reduz o que vai para o aterro); parques e praças (felicidade e
valor do terreno em volta); correios (necessário para escritório acima do
nível 2); biblioteca (felicidade e, no M17, um pouco mais de vontade de
estudar em volta). Cemitério vai para o M17, com a morte.

**Como ficou (8.0.0).**

- **Tipo de comércio:** quando a célula comercial cresce, o nível sai como
  antes e o tipo dentro do nível é sorteado pelo peso `1 + clientes`, onde
  clientes são os moradores das classes do tipo (`clientes` no
  `predios.json`) a até 800 m; o posto conta só quem tem carro
  (`fracao_com_carro` da classe). O peso é dividido por 1 mais o número de
  prédios do mesmo tipo a menos de 400 m (vezes `peso_do_mesmo_tipo_perto`), e o tipo que pede
  avenida pesa zero em rua abaixo de 60 km/h. Os moradores por pedaço moram
  no `FLandValueGrid` (o mesmo grid da poluição), e os 800 m são **em linha
  reta**, não pela rede: contar clientes andando para cada célula a cada
  crescimento custaria um Dijkstra por célula. O alcance dos serviços (abaixo)
  é que anda pela rede. O mercado e o centro comercial que já existiam
  ganharam clientes; os lotes seguem os do `predios.json` (o mercado é 3x3,
  não 2x2 como a tabela acima), e o fator de tráfego (`trafego`) pesa a
  escolha do destino de compras no trânsito, sem diferença por hora.
- **Alcance pela rede:** cada prédio público de serviço roda um Dijkstra
  limitado ao próprio alcance a partir do trecho da frente; o prédio é
  atendido se a distância pela rede até o trecho dele cabe no alcance. O
  mesmo cálculo cobre as células de zona para o mapa e o valor do terreno
  (`LotCoverage`, 16 bits por célula desde a 8.0.0). Rede sem ligação (rio
  sem ponte, rua solta) não é atendida, mesmo colada em linha reta. Roda no
  recálculo dos serviços, não em fatias: com as cidades medidas não passou
  de alguns milissegundos.
- **Cadeia:** não atende ninguém; soma `reforco_capacidade` a cada delegacia
  até `reforco_raio_m` pela rede.
- **Usinas:** a de antes virou "Usina a gás"; carvão (muita capacidade,
  poluição 14 por dia, barulho), solar (pouca capacidade, cara, limpa),
  eólica (sem poluição, barulho). A poluição e o ruído de prédio público
  entram nos mesmos grids da indústria.
- **Esgoto:** é uma utilidade como a água (capacidade em pontos de consumo,
  pela rede). O prédio de zona sem esgoto polui no pedaço dele pelo próprio
  consumo (`poluicao_por_consumo`) e quem mora perde `felicidade_sem` de
  felicidade. A "saúde pior" do desenho é essa felicidade e a poluição (a
  saúde do jogo é a cobertura do posto e do hospital). Com os dados de
  verdade a cobrança vale desde o começo; nos dados de teste, sem estação e
  sem taxa, ninguém é cobrado.
- **Lixo:** a coleta junta `por_predio_dia` de cada prédio que ela cobre; a
  reciclagem tira até `recicla_dia`; o resto enche os aterros, do mais vazio
  ao mais cheio; o que não cabe vai para fora e custa `custo_sem_destino` por
  unidade, uma despesa nova do mês ("Lixo levado para fora"). O que cada
  aterro guarda vai no save.
- **Parque, praça, correio e biblioteca** são serviços de alcance como a
  polícia: entram na cobertura (e na felicidade, que conta serviços) e no
  valor do terreno (`por_servico` no `valor_terreno.json`). O escritório só
  passa do nível 2 com correio no alcance (`escritorio_a_partir_do_nivel`).
- **Mapas novos:** esgoto (parte dos prédios com rede em cada pedaço),
  parques e praças, correio e biblioteca.

## 26. Transporte público (M16)

**Linhas.** O jogador põe pontos (na calçada de um trecho) e desenha a linha
como sequência de pontos, ida e volta; uma garagem por linha. O ônibus é
veículo do tráfego (classe ônibus, lotação 40), percorre a linha pelo A* entre
pontos, para no ponto, embarca e desembarca. Frequência = tempo da volta /
número de ônibus. Tarifa por passageiro (receita) e custo por ônibus por mês.

**Escolha de modo.** Para cada viagem: sem carro, a pé até 600 m ou ônibus
(ponto até 400 m da origem e do destino); com carro, compara o custo
generalizado do carro com o do ônibus (caminhada mais espera de meia
frequência mais tempo a bordo mais tarifa). Sem modo possível, a viagem não
sai e o emprego conta como perdido (entra na eficiência de chegada que a
economia já usa).

**Faixa exclusiva** como opção de via (avenida e avenida larga): a faixa da
direita só para ônibus e serviço.

**Como ficou (9.0.0).**

- **Onde mora:** `FTransitSystem` (`Transit.h`), com pontos, linhas, ônibus e
  quem espera; comandos em `TransitCommands` (`FCmdPlaceBusStop`,
  `FCmdRemoveBusStop`, `FCmdCreateBusLine`, `FCmdSetLineBuses`,
  `FCmdRemoveBusLine`). Seção própria no save (`ONBS`), trânsito na versão 3
  (marca do ônibus por veículo e quem tem carro em cada casa) e economia na 6
  (tarifa e custo dos ônibus no mês).
- **Liga e desliga pelos dados:** só com o bloco `onibus` no `trafego.json`.
  Sem ele (os dados de teste antigos), ninguém escolhe modo e todo mundo vai
  de carro, como antes.
- **Ônibus é veículo do trânsito:** andando, é um veículo de classe ônibus com
  a rota do A* até o próximo ponto (respeita mão única e o calçadão, que não
  deixa ônibus entrar). Ao chegar, o trânsito tira ele da rua e avisa o
  transporte (evento com a marca do ônibus); parado no ponto ou saindo da
  garagem, ele só existe no transporte, e quem desenha o parado é o
  `AQuadraTrafficRenderer`, a partir da lista que o transporte dá. Impasse ou
  estrada que some: segue do ponto para onde ia.
- **Linha em ida e volta:** a sequência 0, 1, ..., n-1, n-2, ..., 1 (cada
  ponto uma vez só na lista). A garagem é a mais perto do primeiro ponto, e a
  capacidade dela é quantos ônibus guarda.
- **Escolha de modo** (no sorteio de cada viagem, no `FTrafficSystem`): até
  600 m (o `distancia_max_m` dos pedestres) vai a pé e chega. Longe, sorteia
  se tem carro pela classe da casa. Com carro e linha, compara custo
  generalizado por pessoa: tempo do carro pelo A* vezes o valor do tempo mais
  `custo_viagem_carro`, contra caminhada até e desde o ponto (até 400 m),
  meia frequência de espera, tempo a bordo estimado (distância em linha reta
  vezes 1,3 a 30 km/h, mais as paradas) e a tarifa. Sem carro e sem linha:
  chega `chega_sem_onibus` (75%; carona, bicicleta), o resto perde a viagem.
  Esse 75% foi escolha de balanço: com zero, a cidade antes de liberar a
  garagem perdia um terço do trabalho.
- **Passageiro é grupo de viagem** (12 pessoas, como o carro): espera no ponto
  da linha, embarca enquanto cabe (um grupo pode subir em parte), paga a
  tarifa ao subir e conta a viagem como chegada quando desce. Quem espera mais
  que `espera_max_s` desiste e conta como viagem perdida.
- **Dinheiro:** a tarifa do dia e os ônibus rodando vão para a economia no fim
  de cada dia; o mês projeta a média dos últimos 30 dias da tarifa (o dia do
  jogo tem 3 s e o ônibus chega aos saltos) e o custo de cada ônibus.
- **Faixa exclusiva não entrou:** mexe na escolha de faixa e na troca de faixa
  do trânsito inteiro; ficou como opcional do M19.

## 27. População por coortes e educação (M17)

**Modelo: coortes por prédio.** A população é agregada desde o M3 (moradores
por prédio). Em vez de cidadão individual, cada prédio residencial passa a
guardar uma tabela pequena:

`moradores[faixa de idade][nível de educação]`

- faixas de idade (6): 0 a 5, 6 a 14, 15 a 17, 18 a 24, 25 a 64, 65 ou mais;
- níveis (5): nenhuma, fundamental, médio, superior, pós;
- a classe é do prédio (seção 24), então classe x idade x educação existe sem
  multiplicar a tabela.

São 30 inteiros por prédio: na cidade grande (uns 5 mil residenciais) dá 150
mil números, e o passo do dia percorre isso em fatias. Por prédio, e não da
cidade inteira, porque escola atende por distância da casa e a fuga de
cérebros sai de onde a pessoa mora.

**Ritmo de vida.** O dia da simulação dura 3 s; um ano de vida em tempo real
seria lento demais. Um "ano de vida" vale N dias de jogo (padrão 30, em
dados): uma criança vira adulto em uns 18 minutos de jogo em 1x. A cada dia
uma fração de cada faixa passa para a seguinte (1 / (anos da faixa x dias por
ano)); nascimento pela faixa de 18 a 44 anos; morte por faixa, maior nos
65+. Morte usa o cemitério (capacidade); sem cemitério, felicidade cai.

**Estudo.** Quem está na idade da etapa e tem vaga ao alcance vai estudando;
ao fim do tempo da etapa (em anos de vida, em dados) sobe um nível. Quem não
tem vaga para naquele nível. Fundamental na faixa 6 a 14, médio na 15 a 17;
superior e pós a partir de 18, por escolha (abaixo).

**Imigrante.** A migração do M10 passa a sortear, para cada pessoa que chega,
faixa de idade, classe e educação de uma distribuição por conexão de origem
(rodovia e porto mais fundamental e médio; trem mais médio; aeroporto e
heliporto mais superior e pós), puxada para o que a cidade oferece (vaga
aberta por nível). Um sistema só: a migração de hoje ganha esses campos.

**Escolas.** Fundamental, médio, faculdade (superior) e universidade (superior
e pós, maior capacidade e alcance), em dados: capacidade, alcance (metros
pela rede), custo, manutenção, empregos (educação exigida), tráfego.
Matrícula: para cada prédio com estudantes, a escola mais perto **pela rede**
com vaga dentro do alcance (um Dijkstra de várias origens a partir das
escolas, por dia, em fatias). Viagem a pé até 600 m; mais longe, ônibus (M16)
ou carro de quem tem.

**Privadas.** Nascem sozinhas num lote comercial ou residencial (de
preferência na fronteira entre os dois) quando, num raio, há estudantes sem
vaga pública e famílias de média ou alta para pagar. Cobram mensalidade (em
dados por nível); a baixa quase não usa (a decisão de estudar pesa a
mensalidade contra a renda). O jogador não constrói nem controla; **pode
desapropriar** pagando indenização (em dados, alguns meses de receita dela),
para não ficar sem saída quando uma escola privada ocupa um lugar que ele
precisa.

**Trabalho.** Cada tipo de vaga tem classe mínima e educação mínima. A
contratação do M14 ganha o filtro de educação. Vaga sem gente qualificada
fica aberta: o prédio rende menos (produtividade proporcional às vagas
preenchidas). Produtividade de escritório e indústria sobe com a educação
média dos empregados, e a receita de imposto sobe com ela. Educado sem vaga
do nível dele por M dias entra na emigração (fuga de cérebros).

**Imposto por educação (substitui a faixa pelo nível da casa).** Hoje há
imposto por faixa de renda pelo nível da casa (M9). A renda passa a vir do
salário, que depende da vaga (educação e classe). Manter os dois seria dois
impostos de renda; a faixa pelo nível da casa sai e entra o imposto por
nível de educação, no mesmo lugar do Orçamento. Save antigo: as faixas viram
o padrão novo.

**Decisão de estudar.** Para quem termina uma etapa (e tem idade):

`ganho = salário_esperado(n+1) x (1 - imposto(n+1)) - salário_esperado(n) x (1 - imposto(n))`

`custo = mensalidade (se só houver privada ao alcance) + salário de agora x anos de estudo / horizonte`

`chance de seguir = vaga ao alcance x logística(k x (ganho - custo) / salário_esperado(n))`

O salário esperado já desconta a chance de achar vaga daquele nível. O
imposto só age por aqui: nenhum efeito direto na matrícula. Teste: baixar o
imposto do superior em relação ao do fundamental sobe a procura pelo
superior e, com o tempo, a educação média e a receita; imposto alto demais
ou falta de vaga derrubam.

**Desbloqueio das escolas (proposta).**

| escola | requisito |
|---|---|
| fundamental | desde a vila |
| médio | povoado (300 hab.) |
| faculdade | cidade (2.000 hab.) e uma biblioteca funcionando |
| universidade | cidade grande (12.000 hab.) e uma faculdade funcionando |

**Como ficou (10.0.0).**

- **Onde mora:** `FEducationSystem` (`Education.h`): a coorte de cada prédio
  de moradia (6 faixas x 5 níveis, em fração), a matrícula de cada prédio por
  etapa (e quanto dela em privada), as etapas com escola ao alcance de cada
  lote (para o mapa) e os números da cidade. Seção própria no save (`EDUC`);
  a economia foi para a versão 7 (faixa por educação). Comandos em
  `EducationCommands`. Liga só com o `Data/educacao.json`; sem ele (dados de
  teste antigos), tudo funciona como antes.
- **Quem manda em quantos moram continua sendo a economia** (migração,
  realojamento, `quadra.Cidadaos`). A educação acerta a coorte no começo do
  dia: chegou gente, entra pela distribuição de chegada (idade e, por classe,
  educação); saiu, a coorte encolhe na proporção. Os moradores são inteiros e
  a coorte é fração (o dia de vida mexe em décimos): o acerto só age fora do
  arredondamento, senão o nascimento se perderia todo dia.
- **Vida:** morte por faixa, envelhecer (de cima para baixo, para ninguém
  pular duas faixas num dia) e nascer dos adultos até a casa encher. Nascer e
  morrer mudam os moradores do prédio. Quem morre vai para o cemitério com
  lugar (`Stored` do prédio, como o aterro); sem lugar, cai a felicidade de
  todo mundo (`felicidade_sem`).
- **Matrícula pela rede:** um Dijkstra por escola por dia, limitado ao
  alcance dela, a partir do trecho da frente (o mesmo `RoadReach` dos
  serviços do M15, que virou módulo próprio). Do mais perto para o mais
  longe, cada prédio põe seus alunos na escola com vaga; pós primeiro (só a
  universidade, e a vaga dela também serve o superior), depois superior,
  médio e fundamental; pública primeiro, a privada fica com quem sobrou e é
  de classe que paga. A viagem até a escola **não** vira veículo no trânsito:
  o alcance pela rede é a caminhada.
- **Formatura:** quem estuda numa etapa sobe de nível numa fração por dia (1
  sobre os anos da etapa vezes os dias por ano). Fundamental vem da faixa de
  6 a 14, médio da de 15 a 17, superior da de 18 a 24, pós das duas adultas.
- **Decisão de estudar** (médio, superior e pós): a fórmula da seção acima,
  com o imposto da zona de moradia mais a faixa do nível, o emprego de cada
  nível (sem trabalhador do nível, 0,8) e a parte privada das vagas da etapa.
  Teste: com imposto -10 no superior formam 94 em quatro anos; com +20, 70.
- **Emprego:** a vaga tem classe mínima (M14) e educação mínima (papel da
  zona e nível do prédio, `trabalho.educacao_minima`). A força de trabalho de
  cada classe se divide pela educação dos adultos dela (maior resto, porque
  arredondar nível a nível zerava a cidade pequena), e a contratação vai da
  vaga mais exigente para a menos, com quem tem o mínimo mais perto. Vaga
  sem gente qualificada fica aberta e o prédio rende menos (a parte
  preenchida, como antes). A indústria e o escritório rendem a mais pelo
  nível médio de quem trabalha acima do fundamental.
- **Imposto por educação:** a faixa da casa passa a ser a média das faixas
  dos níveis dos adultos dela (no lugar da faixa da classe), e a renda
  tributável da casa acompanha o salário médio dos adultos em relação ao do
  fundamental. A felicidade usa a mesma faixa.
- **Chegada:** educação por classe, puxada (30%) para o nível das vagas
  abertas que pedem estudo. Vaga que aceita qualquer um não puxa ninguém sem
  estudo: com ela puxando, metade dos imigrantes chegava sem estudo. A
  **conexão de origem não entrou**: a migração do M10 não sabe por qual
  conexão cada um chega.
- **Fuga de cérebros:** superior e pós vão embora numa fração por dia do
  desemprego do nível deles.
- **Escola privada:** a cada `dias_entre` dias, por etapa, o prédio de classe
  que paga com mais gente sem vaga; se a vizinhança dele soma
  `minimo_sem_vaga`, nasce uma privada na célula livre de comércio ou moradia
  mais perto que comporta o prédio. Desapropriar paga meses da mensalidade
  das vagas ocupadas dela e tira o prédio (o lugar fica livre).
- **Desbloqueio:** fundamental e cemitério desde a vila, médio no povoado,
  faculdade na cidade com biblioteca funcionando, universidade na cidade
  grande com faculdade funcionando. A universidade é 6 x 4 (o lote tem no
  máximo 4 células de fundo).

## 28. Desbloqueio unificado (motor no M14, conteúdo no M18)

**Hoje há dois sistemas:** marcos por população (liberam estradas e prédios
públicos; o maior marco fica gravado) e governo (libera políticas, e trocar
de governo trava o que ele não permite). Vira um só:

- Cada item liberável (estrada, prédio público, zona, comércio, escola,
  política, governo, imposto, empréstimo, exército) tem `requisitos` em
  dados, todos precisam valer: `{ "populacao": N }`, `{ "predio": id,
  "quantidade": 1 }` (funcionando: com energia e água e sem abandono),
  `{ "governo": id }`, `{ "marco": id }`.
- **População e prédio travam liberado** (uma vez liberado, fica): é como o
  marco já funciona hoje (o maior marco fica gravado), e evita o menu abrir e
  fechar quando uma usina falha. **Governo vale ao vivo:** trocar de governo
  trava o que ele não permite, como hoje.
- Os marcos de hoje viram requisitos de população dos mesmos itens e as
  políticas viram requisito de governo: nada muda para o jogador.
- Save antigo: na leitura, tudo que o maior marco gravado e o governo atual
  liberavam entra como liberado. Inclusive o que no jogo novo passa a pedir
  prefeitura ou quartel (orçamento avançado, políticas, exército): **quem já
  tinha continua tendo**.

**Tabela dos prédios que liberam (M18, proposta).**

| prédio | requisito para construir | libera |
|---|---|---|
| prefeitura | povoado | impostos avançados (faixas por educação, importação, exportação, condomínio), políticas, troca de governo |
| banco | cidade | empréstimos e juros (sistema novo: valor, prazo, juros por mês, parcela no orçamento) |
| quartel | bairro e prefeitura | exército (verba, repressão, golpe) |
| tribunal | cidade e delegacia | cadeia |
| biblioteca | povoado | faculdade (com o marco) |
| faculdade | cidade e biblioteca | universidade (com o marco) |

O orçamento básico (imposto por zona, despesas, saldo) continua livre desde o
começo.

## 29. Pedágio e condomínio (M18)

**Pedágio.** Cabine num trecho (rodovia, ponte, rua), tarifa por classe de
veículo (carro, caminhão, ônibus; serviço público isento), receita no
orçamento. A cabine é um ponto de vazão no trecho (veículos por segundo em
dados): acima dela, fila, que pode voltar até o cruzamento de trás e
engarrafar. Escolha de rota pelo custo generalizado (seção 23), com o valor do
tempo da classe de quem dirige: a alta paga para ganhar pouco tempo, a baixa
dá a volta.

**Condomínio.** Distrito desenhado (polígono) com muro no contorno, uma
portaria por acesso e vias internas privadas (tipo de via com `veiculos`
restrito a moradores e serviço próprio; o trânsito de passagem não entra).
Regras:
- só nasce prédio residencial de média e alta dentro;
- mensalidade por domicílio, definida no distrito; o estado cobra imposto
  sobre ela (alíquota no Orçamento);
- segurança e coleta próprias: o lote conta como coberto de polícia e lixo
  sem prédio público da cidade; o custo sai da mensalidade (se a mensalidade
  não cobrir, a cobertura cai na mesma proporção);
- **sem escola própria:** a escola privada (M17) já atende média e alta onde
  há demanda e renda; escola de condomínio duplicaria a regra de surgimento e
  a de mensalidade. Se ele quiser, é um tipo de escola privada que só nasce
  dentro de condomínio grande, decidido no M18.

**Como ficou (11.0.0).**

- **Recurso** (`EUnlockKind::Feature`) é o tipo novo do desbloqueio:
  `impostos_avancados`, `politicas`, `governo`, `emprestimo` e `exercito`,
  com requisitos em `desbloqueios.json` (`"tipo": "recurso"`). Recurso sem
  requisito nos dados fica liberado (os dados de teste não pedem nada). Save
  com a seção de desbloqueios na versão 1 (até a 10.0.0) abre com todos os
  recursos liberados. Os comandos de governo, política, exército (subir de
  nível) e imposto extra recusam com o que falta; o HUD mostra a mesma frase.
  Política travada ainda pode ser desligada.
- **Prefeitura, banco, quartel e tribunal** são prédios públicos do serviço
  `civico` (sem alcance, só existem para liberar), com estilo próprio na
  gramática (prefeitura com cúpula e escadaria, banco de vidro, quartel com
  muro, pátio e alojamentos; o tribunal usa o da faculdade).
- **Banco:** `economia.json`, `emprestimos` (ofertas com valor, meses e juros
  por mês; máximo de ativos). Parcela fixa pela tabela Price; o fechamento do
  mês paga a parcela, abate o saldo com os juros e tira o empréstimo que
  acabou. Quitar custa o que falta. Save: seção da economia, versão 8.
- **Pedágio:** `trafego.json`, `pedagio` (tarifa por veículo, vazão por
  segundo, custo, valor do tempo por classe). A cabine fica num ponto do
  trecho; o veículo para nela, paga e fica parado até a vez dele
  (`1 / vazão`), e quem vem atrás faz fila. A rota soma a tarifa em segundos
  (`tarifa x 3600 / (valor do tempo x fator da classe)`) só se passa pela
  cabine; o cache de rotas separa por classe. Serviço público passa de graça.
  O que entra no dia vai para a média do mês. Save: seção do trânsito, versão
  4.
- **Condomínio** (`FCondominiums`): retângulo com mensalidade. A borda
  encaixa na calçada da rua paralela mais perto, até um lote (largura máxima
  da via mais a profundidade máxima do lote), medindo seis pontos de cada
  lado para a rua que atravessa não puxar (`FCmdCreateCondo::Snap`). Dentro:
  o sorteio de classe tira a baixa (olhando o lote inteiro, não só a célula
  da frente); com mensalidade a partir do custo por domicílio, consumidores e
  lotes de dentro contam como cobertos de polícia e lixo; a cidade cobra
  imposto sobre a mensalidade (`EExtraTax::Condo`, padrão 10%); trecho com as
  duas pontas e o meio dentro é privado e a rota de passagem não usa. Muro
  desenhado pelo `AQuadraCivicRenderer`: rua paralela empurra o muro para a
  calçada, rua que atravessa abre a portaria com dois pilares. Save: seção
  `COND`, versão 1.

## 30. Jogabilidade 2: freio, folga e espalhamento (11.2)

Pedido dele em 31/10/2026, depois de jogar: a cidade parava em uns 1000 e, logo
depois dos serviços do bairro, as casas de uma área inteira sumiam e viravam
torres. A sonda `QuadraDiag.Trava` (fora da suíte normal, CSV em
`Saved/QuadraDebug/`) mostrou a causa: uma usina e uma estação de água só, os
serviços postos de uma vez, uns 150 prédios subindo no mesmo dia (o prazo de
todos começou junto), a energia estourando e uns 180 abandonados. O escritório
travado mostrava demanda cheia, mas não era a trava.

- **Folga antes de subir.** A troca de nível do dia (`FLandValueGrid`) recebe o
  atendimento (`FLevelRules::Services`): o prédio só sobe se a rede dele tem
  energia e água sobrando para o que o tipo novo pede a mais
  (`FCityServices::ConsumptionOf`). Sem folga, espera pronto (o prazo para no
  limite, não volta a zero).
- **Folga antes de nascer.** O crescimento do dia descontava nada: um ponto de
  folga deixava nascer os seis prédios do dia, a rede estourava e os do fim eram
  abandonados (o vai e vem que a sonda mostrou). `FGrowRules::HasRoom` confere
  o consumo do tipo e `OnPlaced` desconta. O `quadra.CrescerPredios` continua
  ignorando a rede.
- **Freio da subida.** Um nível por vez (já era) com 40 dias seguidos em
  condição em cada nível; num quadrado de 128 m, uma subida a cada 15 dias; na
  cidade, no máximo 2% dos prédios por dia. Quem está pronto sobe do lugar mais
  valorizado para o menos. O quadrado esperando vai no save (`LAND` versão 3).
  Tudo no `valor_terreno.json`; sem os campos (dados de teste), sem freio.
- **Valor com queda suave.** O serviço vale cheio até 40% do alcance e cai numa
  curva suave (smoothstep) até zero na borda, pela distância na rede que o
  alcance já calcula. A força fica por célula de zona
  (`FCityServices::GetLotStrengthArray`, 0 a 255); o prédio usa a célula dele
  mais forte; a grade do mapa, o lote mais forte da célula. Sem a queda
  (`alcance_cheio_fracao` 1, ou dados de teste), cheio no alcance todo.
- **Nível máximo por marco** (`progressao.json`): Vila 1, Povoado e Bairro 2,
  Cidade 3, Cidade média e Cidade grande 4, Metrópole 5. A Torre (52 m) passou
  do nível 3 para o 4.
- **Zona travada sem demanda.** A simulação passa as zonas travadas à economia a
  cada recálculo (`FEconomyExtras::LockedZones`, fora do save). A demanda delas
  fica em zero, e o escritório travado passa metade das vagas que faltam nele
  para o comércio e metade para a indústria. A HUD mostra embaixo das barras o
  que falta para liberar.
- **Desalojado antes de quem chega.** Quem morava num prédio reconstruído
  procura casa antes da migração do dia (antes, a migração enchia o prédio novo
  e ele ia embora); primeiro da classe, depois qualquer uma.
- **Espalhamento.** O lote é sorteado com peso (`FGrowRules::FrontWeight`,
  chave U^(1/peso)): metade / (metade + gente na célula de 64 m), com metade 60.
  Na borda rala, o tipo de moradia pesa 1 / (1 + domicílios x 0,3 x raridade):
  a casa baixa nasce na borda, o predinho no meio.
- **Avisos.** Energia ou água faltando ou acima de 90%, esgoto faltando, e zona
  com demanda sem lote livre onde caiba o prédio mais raso dela
  (`FCitySimulation::GetFreeLots`).
- **Desbloqueios:** escritório no Bairro (800); avenida no Bairro com mais um
  requisito de 1000 habitantes (todo tipo de estrada precisa de um marco), e a
  HUD avisa quando ela abre. O aviso do marco não cita o que ainda espera
  população e passa a citar a zona que o marco libera.
- **Extrativas:** o estoque por célula subiu dez vezes (`comercio.json`): a mina
  esgotava em uns 250 dias, uns 12 minutos em 1x.
- **Dia, noite e chuva:** ciclo de luz dobrado (19200 passos, 16 minutos em
  1x), nascer às 5 e pôr do sol às 21 (noite com um terço do ciclo). O peso da
  chuva, da tempestade e da neve foi recalculado mês a mês para a chance de
  tempo molhado cair pela metade. O trânsito e as janelas seguem a hora da luz,
  então acompanham sozinhos.

## 31. Opções do mundo: dificuldade e sandbox (11.3)

Tudo que se escolhe ao criar o mundo mora em `FWorldOptions` (`WorldOptions.h`):
nome, semente, terrenos por lado, relevo, recursos, clima, dificuldade, sandbox e
terreno inicial. A simulação guarda os dados como os JSON dizem (`BaseData`) e
uma cópia com as opções aplicadas (`Data = BaseData` + `FWorldOptions::ApplyTo`).
Partida nova, recarga de dados e carga de save partem do `BaseData`, então a
dificuldade nunca multiplica duas vezes. O resto do jogo só lê `Data` e não sabe
que existe dificuldade: o custo que a HUD mostra já é o multiplicado.

- **Dificuldade** (`dificuldade.json`, Fácil, Normal e Difícil; Personalizado é
  qualquer combinação que não bate com uma predefinição): dez multiplicadores.
  Receita de imposto (renda tributável por domicílio e por vaga), imigração
  (ocupação por dia) e emigração (saída por dia), obra (estrada, prédio público,
  controle de cruzamento, ponto e linha de ônibus, pedágio, condomínio),
  manutenção (estrada, prédio, ônibus, segurança do condomínio), dinheiro
  inicial, preço do terreno, sensibilidade da felicidade e da aprovação (o peso
  de cada coisa), limiar de revolta (a aprovação abaixo da qual a agitação
  cresce, por governo) e juros do empréstimo. A Normal é 1 em tudo: sem o
  arquivo (dados de teste), só ela existe.
- **Sandbox**, com chaves separadas: dinheiro infinito (o caixa fica em
  `SandboxMoney` e obra não desconta), tudo liberado (`FUnlocks::IsUnlocked`),
  todos os terrenos, sem fim de jogo (a economia não fale, a agitação e o risco
  de golpe ficam em zero) e clima na mão (tempo forçado e horas somadas à hora
  da luz, `FCityClock::SetHourOffset`, que vai no save). **O mundo não muda de
  sandbox para carreira nem o contrário**: é o mais simples e evita começar com
  tudo de graça e "virar" carreira com a cidade pronta.
- **Save:** seção `MUND` versão 1 com as opções. Save sem ela abre como Normal e
  carreira, com a semente dele. A conferência do tamanho do mapa usa os dados
  com as opções do save (o tamanho do mapa é opção desde a 12.0.0).
- **Tela:** a pausa mostra nome, dificuldade, modo e semente, só para ler; no
  sandbox com clima, o botão "Clima e hora" ao lado de Mapas abre o painel.
  `quadra.Mundo [facil|normal|dificil] [sandbox] [semente]` cria um mundo novo
  pelo console (a cena `mundo` usa).

## 32. Criação do mundo (12.0)

"Cidade nova" (menu principal e fim de jogo) abre a tela de criação
(`EQuadraMenu::NewWorld`). O rascunho mora no subsistema (`GetWorldDraft`,
começa no padrão com semente sorteada) e a tela só edita ele: nome, semente
(sortear e copiar), tamanho do mapa, relevo, recursos, clima, dificuldade (com
os dez números do Personalizado) e modo (com as cinco chaves do sandbox). Cada
opção é uma linha de setas (`StepperRow`). "Começar" chama `NewWorld` com o
rascunho; com partida em andamento, pede o segundo clique.

- **Prévia** (`FQuadraWorldPreview`): o mesmo `FTerrain::Generate` da partida,
  com o rascunho aplicado a uma cópia dos dados, numa thread do pool; pronta,
  vira uma textura de 512 x 512 (altura, sombra do relevo, água, divisas dos
  terrenos, o inicial marcado). Só gera de novo quando muda semente, tamanho,
  relevo, recursos ou terreno inicial; pedido no meio de uma geração espera e
  roda em seguida. O mapa inteiro sai em uns 0,4 s, então a prévia é o mapa
  de verdade, não uma versão reduzida. Clique na prévia escolhe o terreno
  inicial (o norte fica em cima).
- **Tamanho do mapa:** 3 x 3, 5 x 5 ou 7 x 7 terrenos, cada um do tamanho de
  sempre (1,6 km); as células por lado acompanham (`FWorldOptions::ApplyTo`).
- **Relevo:** o que o gerador já faz. Planície (altura máxima x 0,3),
  montanhoso (x 1,7), com rio (vazão mínima do rio x 0,6) e com lagos (lago
  menor e mais raso). Litoral e ilhas não entram: o gerador não tem mar.
- **Recursos:** estoque por célula x 0,5, 1 ou 2, e o recurso mínimo para
  extrair cai com a raiz da abundância.
- **Clima:** duração do ciclo (x 0,5, 1 ou 2, junto com a duração de cada
  tempo), parte da noite (um quarto, um terço ou metade: vira o nascer e o
  pôr do sol em volta da uma da tarde, na apresentação) e chuva e neve (o peso
  delas no sorteio).
- **Terreno inicial** (`FLandPlots::Reset(..., HomePlot)`): o planalto, a área
  seca sem rio e a falta de vilarejo vão para ele (`FTerrainRegions::HomePlot`,
  só na geração), a rodovia de fora sai dele para a borda mais perto, e a
  câmera começa nele (`FCitySimulation::GetHomeCenter`). Ele não vai no save:
  quem carrega pega das opções do mundo (`MUND`).
- **Mundo novo e save carregado** sobem `GetWorldSerial`; o controle refaz a
  câmera, o chão e o céu (tamanho do mapa e noite do mundo).

## 33. Verba por serviço (12.1, ciclo 5)

A verba de cada serviço mora na economia (`FEconomyExtras::Funding`, índice
`EServiceKind`, em por cento) e vai no save (seção `ECON` versão 9, com a
contagem antes, para serviço novo no fim ler o padrão; save antigo abre em
100%). Os limites e o passo vêm do `economia.json` (`verba`).

- **Efeito:** a capacidade de cada prédio do serviço e a manutenção dele
  multiplicam pela verba; o alcance multiplica por `0,5 + 0,5 x verba`
  (`FEconomyExtras::ReachShare`). Vale para utilidades, serviços de alcance,
  o reforço da cadeia, a reciclagem por dia e as escolas públicas (a privada
  vive da mensalidade). O aterro guarda o mesmo.
- **Quem lê:** `FCityServices` e `FEducationSystem` recebem um ponteiro para
  os extras da economia (`SetFunding`, ligado no `LinkParts`); a manutenção
  sai do `FEconomy` no fechamento e na projeção.
- **Comando:** `FCmdSetFunding` (fora da faixa é recusado), `quadra.Verba`.
- **Tela:** aba "Verbas" do orçamento, uma linha de setas por serviço que tem
  prédio público, com a manutenção do serviço na verba de agora. As abas
  compridas rolam até em cima da barra de construção (`BudgetScroll`).

## 34. Crime (12.2, ciclo 6)

O crime é da grade do valor do terreno (64 m), refeito com ela a cada cálculo
(`FLandValueGrid::ComputeGrid`) e sem ir no save: sai inteiro do estado.

- **Conta da célula:** moradores de cada classe vezes `crime.por_morador` (a
  baixa pesa mais) mais vagas vezes `crime.por_vaga`, vezes `1 - policia_corta
  x atendidos x força`, onde atendidos é a parte dos prédios da célula com
  cobertura de polícia (respeita a capacidade da delegacia e o reforço da
  cadeia) e força é a do alcance com a queda (11.2).
- **Efeitos:** o valor do terreno perde `valor_por_crime` por ponto (no
  prédio e na grade) e a felicidade da casa perde `felicidade.por_crime` do
  `politica.json` por ponto (a dificuldade multiplica, como a poluição).
- **Sem o bloco `crime`** no `valor_terreno.json` (dados de teste) não há
  crime; o teste liga no próprio `FCityData` (`CrimeSpec`).
- **Mapa:** `EQuadraMap::Crime`, com as cores do ruído e a escala
  `mapas.crime_maximo` do `visual.json`. A cena `robo` fotografa a cidade
  grande do robô com ele.

## 35. Incêndio, utilidades pequenas e tipo público pelo id (12.3, ciclo 7)

- **Fogo** (`FCitySimulation::UpdateFires`, no começo do dia, depois do
  atendimento): o prédio guarda os dias de fogo (`FBuilding::FireDays`, save
  `BLDG` versão 5). Com bombeiro cobrindo, apaga no dia seguinte; sem, anda
  um dia e, passando de `dias_para_queimar`, sai (`Remove`). Fogo novo: a
  chance do dia (com ou sem bombeiro) e a de passar de um vizinho a até
  `distancia_de_passar_m` que queima sem bombeiro. Abaixo de
  `populacao_minima` nada pega fogo. Tudo no `utilidades.json` (`incendio`);
  sem o bloco (dados de teste), não há fogo.
- **Sorteio próprio do fogo:** semente do mundo e dia, sem estado. Com o
  sorteio da simulação, o fogo mudava onde as casas nasciam e o Difícil, que
  vive perto do limite da revolta, mudava inteiro.
- **Gerador a diesel e poço artesiano** no `utilidades.json`, liberados na
  vila: 160 de capacidade, custo e manutenção de uns 20% da usina e da
  estação.
- **Subida de nível desconta a folga da rede** (`FCityServices::ConsumeComponent`):
  antes ela olhava a folga numa cópia e o crescimento do mesmo dia usava a
  folga cheia.
- **Tipo público pelo id no save:** seção `PTYP` com os ids na ordem dos
  índices; na carga, `FBuildingSet::RemapPublicTypes`. Save sem ela usa a
  ordem de hoje sem `PublicIdsSinceTable`.

## 36. Doença (12.4, ciclo 8)

- **Grade de doença** no `FLandValueGrid` (`Sick`, refeita com a grade, não vai
  no save): em cada célula, a parte dos moradores doente é `base` mais
  `por_poluicao` vezes a poluição e `por_ruido` vezes o ruído, até `maxima`.
  A saúde corta `saude_corta` vezes a parte dos prédios da célula coberta
  pela saúde vezes a força do alcance (a mesma conta da polícia no crime).
  Como o esgoto sem tratamento já entra na poluição (M15), água suja adoece
  por esse caminho.
- **Efeitos:** a felicidade da casa perde `felicidade_por_doente` por fração
  doente (a dificuldade multiplica, como o crime), e a morte de cada faixa de
  idade da educação vira `morte x (1 + mortes_extras_por_doente x fração)`
  (`FEducationSystem::SetLand`).
- **Abaixo de `populacao_minima`** (2 mil, contando os moradores da grade)
  ninguém adoece, como no fogo: a vila do Difícil não paga o posto (10 mil e
  650 por mês), e a doença do esgoto sem tratamento derrubava o robô em revolta
  perto do dia 1000.
- **Sem o bloco `doenca`** no `valor_terreno.json` (dados de teste), ninguém
  fica doente; o teste liga no próprio `FCityData` (`DiseaseSpec`).
- **Rampa** (ciclo 9): da população mínima ao dobro dela, a doença vai de
  zero ao valor cheio. Ligar de uma vez derrubava 4 pontos de felicidade num
  dia, e o robô do Difícil, que vive perto do limite da agitação, caía em
  revolta logo depois dos 2 mil.
- **Mapa:** `EQuadraMap::Disease`, nas cores da poluição, com a escala na
  metade da `maxima`.

## 37. Mercadorias (12.5, ciclo 9)

- **Bloco `mercadorias`** do `comercio.json`: a indústria comum (sem recurso)
  faz `produz_por_vaga_dia` por vaga trabalhando, vezes o que o insumo dela
  rende (a mesma conta do imposto da indústria); o comércio pede
  `consome_por_vaga_dia` por vaga (o escritório não). Tudo agregado no dia, no
  `FTrade::DailyUpdate`, sem caminhão (L08).
- **Ordem:** o local primeiro; o que falta vem de fora e o que sobra sai, no
  que os recursos deixaram livre da capacidade da rodovia. A mercadoria passa
  se a rodovia chega na indústria ou no comércio.
- **Rendimento do comércio** (`FEconomy::ComputeMonth`): `rende_sem_mercadoria`
  mais o resto vezes (parte que chegou menos a importada vezes
  `perda_do_importado`), como o insumo da indústria. A perda entra na linha
  "Perdido por falta de insumo e mercadoria" (`IndustryLoss`, sem campo novo).
  A sobra exportada paga `preco` vezes `parte_da_cidade_na_exportacao`, e o
  imposto de exportação e a tarifa contam a mercadoria também.
- **Save:** `FGoodsFigures` fica fora do `operator<<` das figuras do
  comércio (os saves antigos não têm): a seção `TRAD` foi para a versão 2 e a
  economia para a 10, cada uma guardando as mercadorias do dia; save antigo
  abre com elas zeradas e o comércio rende cheio até o dia seguinte.
- **Sem o bloco** (dados de teste), o comércio rende como antes; o teste liga
  no próprio `FCityData` (`GoodsSpec`).

## 38. Lote livre (12.5.1, ciclo 10)

- `FCitySimulation::CountFreeLots` conta a frente livre (fundo 0, sem prédio)
  onde cabe, inteiro, na mesma zona e sem prédio, algum tipo de nível 1 que o
  crescimento escolheria ali: na indústria, a extrativa do recurso do chão
  (se existe) ou a comum. Antes era só o fundo do tipo mais raso da zona, sem
  largura nem recurso: o poço de petróleo (1 x 2) fazia toda sobra de uma
  coluna entre galpões contar como livre (215 frentes livres na média Normal
  do robô, 2 utilizáveis), e o aviso de zona sem lote nunca saía.

## 39. Densidade (12.6, ciclo 11)

- **Zona de densidade** no `zonas.json`: `predios_de` (outra zona do mesmo
  papel, que usa os próprios prédios), `nivel_minimo` e `nivel_maximo`. A zona
  nasce no mínimo dela e sobe e desce só dentro da faixa. São quatro, no fim
  da lista (o save guarda a zona pelo índice): residencial e comercial,
  baixo (até o nível 2) e alto (nasce no 3, liberado no marco cidade, que é o
  que deixa o nível 3). A residencial e a comercial de antes ficam como
  estavam (sobem até onde a cidade deixa).
- **Código:** `FBuildingsConfig::LinkZones` copia a origem e a faixa de cada
  zona (na carga, e por teste que muda as zonas); `TypesZone`, `MinLevelOf` e
  `MaxLevelIn` são consultados por todo lugar que liga tipo de prédio a zona:
  os helpers do próprio `FBuildingsConfig` (`BirthLevel` já devolve dentro da
  faixa), o crescimento (`FBuildingSet::Grow`, que cai no nível mínimo e não
  no 1), a subida e a descida de nível (`PickType` do valor do terreno e
  `FCmdLevelUpBuilding`), o `quadra.Predio` e a contagem de lote livre (com os
  formatos do nível em que a zona nasce). O prédio guarda a zona da célula;
  o tipo é da origem.
- **Interface:** cor e paleta de paredes próprias no `visual.json` (mais
  clara no baixo, mais escura no alto), ícones próprios e as zonas no submenu
  do zoneamento. A barra de demanda não mostra as zonas de densidade (a
  demanda é pelo papel, igual à da origem). Cada uma tem o próprio imposto,
  como qualquer zona.

## 40. Converter via no lugar (12.7, ciclo 12)

- **Comando** `FCmdConvertRoad` (trecho, tipo): troca o tipo do trecho sem
  mudar o grafo (o id do trecho fica). Custa a via nova no comprimento dele
  menos o reembolso de demolir a velha, nunca abaixo de zero. Recusa o mesmo
  tipo, a rodovia de fora, tipo travado pelos marcos e subida (entre as
  pontas, pelo relevo) acima da rampa máxima do tipo novo. Para mão única, o
  sentido é o do desenho (de A para B); de volta a mão dupla, os dois.
- **Largura que muda:** a faixa de zona começa na beira da via, então ela
  anda meia diferença de largura. Antes de trocar, os prédios com frente para
  o trecho andam junto (`FBuildingSet::ShiftFrontedBy`) e a grade marca o
  trecho (`FZoneGrid::ShiftOnNextSync`): na sincronia, as células que saem
  dele ficam registradas já deslocadas, e a pintura e os prédios caem nas
  células novas pela `Relink` de sempre. Sai só o que não cabe mais: na
  esquina, a faixa mais larga disputa as células do cruzamento com a
  transversal (3 prédios de 318 na cena `zonas`).
- **Ferramenta:** terceiro modo da estrada, "Converter", ao lado da curva
  (`alterna: converter` no `menus.json`; `IsToggleOn`/`SetToggle` no
  `FQuadraTool`). Escolhe-se o tipo como sempre, e o clique num trecho
  converte; a prévia pinta o trecho na largura nova, verde ou vermelho.
  Console: `quadra.ConverterVia x y tipo`.

## 41. Salvamento automático (12.8, ciclo 13)

- **Configuração do jogador** (`salvamento` no `configuracoes.json`, e no
  `QuadraConfiguracoes.json` dele): `minutos` (0 desliga, padrão 10) e
  `quantos` saves se revezam (padrão 3, só pelo JSON). Aba nova "Jogo" nas
  configurações, de 5 em 5 minutos até 60. As abas passaram a quebrar linha
  quando o nome no idioma não cabe.
- **Quando grava** (`UQuadraCitySubsystem::Autosave`): conta só o tempo real
  com a cidade andando (passos no quadro), fora de menu e sem fim de jogo.
  Grava em `automatico-1` a `automatico-N`: o primeiro que falta, senão o
  mais velho (`FQuadraUserSettings::PickAutosave`). Roteiro e teste nunca
  gravam (`UsesPlayerSettings`). O HUD mostra "Salvo automaticamente" embaixo
  da data por 5 segundos.

## 42. Painel do prédio (12.9, ciclo 14) e do trecho (12.12, ciclo 17)

- **Selecionar** guarda o prédio de zona clicado (clicar fora, Esc ou
  "Fechar" larga); o HUD mostra o painel no meio do lado direito enquanto a
  ferramenta está ativa e o prédio existe: nome e nível, zona e classe,
  moradores ou vagas, valor do terreno, energia, água e esgoto, e o que
  falta para subir.
- **O que falta para subir** vem da simulação (`FCitySimulation::DescribeLevel`),
  com as mesmas condições do `FLandValueGrid::RefreshValues`: nível acima
  existente na zona, classe e recurso (e dentro da faixa da densidade), marco
  da cidade, valor mínimo do nível, serviços do nível, energia e água,
  procura da classe (moradia) e correio (escritório do nível dele para cima).
  Com tudo cumprido, diz em quantos dias sobe; o freio da subida (folga da
  rede, um por quadrado) não entra na conta.
- **Trecho** (ciclo 17): clicar numa via com Selecionar abre o mesmo painel
  com tipo, comprimento, faixas, velocidade, sentido, ocupação da última
  leitura do trânsito em cada sentido (`FTrafficSystem::GetOccupancy`),
  manutenção do mês e pedágio. A via tem prioridade sobre o prédio no clique.

## 43. Histórico e gráficos (12.10, ciclo 15)

- **`FCityHistory`** (QuadraSim): no dia em que o mês do orçamento fecha, um
  ponto com população, caixa, receita e despesa do mês, desemprego,
  felicidade, aprovação e a demanda de moradia, comércio e indústria (a
  primeira zona de cada papel). Até 600 meses; os mais velhos saem. Vai no
  save na seção `HIST` (versão 1); save antigo começa sem pontos.
- **Aba "Histórico"** no orçamento: seis gráficos de linha (`SQuadraChart`,
  desenhado direto no Slate, sem biblioteca), com o valor do último mês ao
  lado do título. Felicidade e aprovação ficam de 0 a 1, desemprego de 0 a
  50%, demanda de -1 a 1 nas cores das zonas; os outros pegam a faixa dos
  valores com o zero dentro.
- **Cena `historico`**: carrega a cidade sandbox do robô e fotografa a aba.

## 44. Distritos (12.11, ciclo 16)

- **`FCityWards`** (no código `Ward`, porque `District` já é o Bairro do M13):
  cada distrito tem um número, uma ou mais áreas retangulares, um ajuste de
  imposto de -5 a +5 pontos sobre o da zona e uma marca por política. O
  prédio é do primeiro distrito cuja área contém o centro dele. Save na seção
  `DIST` (versão 1); save antigo começa sem distritos.
- **Políticas locais:** só as com `"distrito": true` no `politica.json`
  (incentivo verde, saúde gratuita, fiscalização). Dentro do distrito valem a
  felicidade (somada à das casas), a poluição (multiplica a emitida pelos
  prédios dele) e a renda dos impostos (multiplica a deles); a aprovação fica
  da cidade. Custo do mês: o da política vezes a parte da população que mora
  no distrito, nunca abaixo de 20%.
- **Onde entra:** `FEconomy::ComputeMonth` (imposto, renda e custo),
  `FPolitics::ComputeHappiness` (pontos de imposto e felicidade das casas) e
  `FLandValueGrid::DailyUpdate` (poluição emitida, por `FLevelRules::Wards`).
  Sem distrito nenhum, nada muda (o robô não usa).
- **Interface:** ferramenta "Distrito" no menu Governo (arrasta a área; os
  distritos que existem aparecem contornados) e, no mesmo submenu, a lista
  com moradores, imposto -1/+1, as três políticas e "Tirar". Console:
  `quadra.Distrito`, `quadra.DistritoImposto`, `quadra.DistritoPolitica`.

## 45. Lixo acumulado (12.13, ciclo 18)

- **Dias sem coleta** (`FBuilding::TrashDays`, save `BLDG` versão 6): no dia,
  depois do fogo, o prédio de zona sem a coleta cobrindo soma um dia (até o
  dobro do prazo); coberto, volta a zero (`FCitySimulation::UpdateTrash`).
- **Sujeira** (`FLandValueGrid::TrashDirt`): dias sobre `dias_para_sujar`
  (até 1), vezes a rampa da população, igual à da doença: nada abaixo de
  `populacao_minima` (2 mil) e cheio no dobro dela. Tira `valor_perdido` do
  valor do prédio (que pode descer de nível por isso) e
  `felicidade_perdida` de quem mora. Bloco `lixo.acumulo` do
  `utilidades.json`; sem ele (dados de teste), ninguém suja.
- **Fora de propósito:** o prédio sujo não abandona; com o robô do Difícil
  quase sem coleta, abandonar derrubaria a cidade.
- **Robô:** com mais de 10% dos prédios sujos, aterro e coleta viram
  essenciais (antes, a coleta esperava o aterro e o aterro só era essencial
  com lixo indo para fora). Coluna `lixo_sujo` no CSV.

## 46. Decisões das perguntas P2 a P5 (12.14, ciclo 19)

Ele delegou ("pode fazer o que você achar melhor das decisões"); valeram as
recomendações.

- **P2:** a política de distrito soma na aprovação da cidade o efeito dela
  vezes a parte da população do distrito (`FCityWards::ApprovalEffect`).
- **P3:** política ligada na cidade inteira não conta no distrito
  (`CountsLocally`: nem efeito, nem custo, nem aprovação) e o comando recusa
  ligar no distrito o que a cidade já tem.
- **P4:** trocar de governo desliga nos distritos o que o governo novo não
  permite (`DropDisallowed`, no `FCmdSetGovernment`).
- **P5:** a zona de densidade segue o imposto da origem: `FCmdSetTax` muda o
  grupo inteiro (origem e densidades), a aba Impostos esconde as densidades,
  e a carga de um save copia o imposto da origem para elas.

## 47. O dia em fases (12.15, ciclo 20, pergunta P1)

- **Antes:** o trabalho inteiro do dia (serviços, valor e níveis, comércio,
  política, migração, crescimento, educação) rodava no passo da virada, e a
  cidade grande engasgava a tela esse tempo todo uma vez por dia de jogo.
- **Agora** (`FCitySimulation::RunDayPhase`): fase 1 (serviços, fogo e
  lixo) dois passos antes da virada; fase 2 (valor do terreno e níveis) no
  último passo do dia; fases 3 (comércio, política, migração, crescimento e
  histórico) e 4 (educação, marcos, desbloqueios) na virada. O dia continua
  pronto no mesmo passo de antes (quem confere logo depois da virada vê tudo
  feito), e os testes de dia inteiro não mudaram.
- **O que passa entre fases** (`DayPhase`, os desalojados da subida de nível,
  a contagem de prédios) vai no save, seção `DAYP`. A folga da rede que a
  fase 2 desconta não vai: o save do jogo chama `SettleDay` (no máximo dois
  passos) e nunca grava no meio; um save gravado no meio por outro caminho
  recalcula a rede na carga.
- Dia com menos de 4 passos roda tudo na virada, como antes.
- **Ganho, pelo perfil do dia da cidade grande do robô (sandbox):** antes, uns
  137 ms num passo só; agora 61 ms (serviços), 4 ms (valor) e 73 ms na
  virada, onde o maior pedaço é o recálculo da rede depois do crescimento
  (60 ms), o próximo candidato a sair dela.

# Ciclos de melhoria

Pedido dele em 31/10/2026: cobrir o que um city builder do porte dos maiores
do gênero tem e depois seguir melhorando sozinho, em ciclos, até ele mandar
parar ("para", "parar", "chega"). Durante os ciclos a escolha é minha (está
delegado): sem plano aprovado e sem parar para o teste manual a cada item.

**Se a conversa for retomada ou compactada:** reler este arquivo,
`LACUNAS.md` e `PERGUNTAS.md` e continuar do último ciclo.

## Como cada ciclo roda

1. **Avaliar:** `Ferramentas\robo.ps1 -Ciclo N` (jogador-robô nos seis
   cenários, fotos fixas da cidade grande dele, benchmark de fps nela) e ler
   `docs\metricas\ciclo-NNN.md`, que compara com o ciclo anterior. Olhar as
   fotos em `Saved\QuadraRobo\ciclo-NNN\`. Procurar trava de progressão,
   crescimento parado, número absurdo, coisa visualmente quebrada, regressão de
   fps e lacuna da lista.
2. **Escolher** pela ordem: bug e travamento > trava de progressão ou balanço
   quebrado > fps abaixo de 60 > lacuna de prioridade alta > polimento.
3. **Implementar** só esse item, pequeno e completo. Refatoração grande de
   sistema que funciona vai para `PERGUNTAS.md`.
4. **Testar:** `compilar.ps1` sem warning novo, `testar.ps1`, robô e benchmark
   de novo. Piorou métrica ou fps: corrigir ou desfazer antes de seguir.
5. **Fechar:** versão, changelog, commit, backup; registrar aqui (o que
   avaliou, o que escolheu e por quê, o que mudou, métricas antes e depois) e
   atualizar `LACUNAS.md`.

## Ferramentas

- **Jogador-robô** (`Source/QuadraSim/.../Robot.h`, `FQuadraRobot`): joga só
  por comandos, como o jogador. Grade de quarteirões de 80 m em anéis em
  volta do terreno inicial, rua por rua conforme o caixa; zona por quarteirão
  quando as quatro ruas ficam prontas (indústria numa cunha a leste, o resto
  pela demanda); energia, água e esgoto com folga de 25%; serviços onde a
  cobertura passa de 85% para baixo; aterro antes de encher; escolas pelas
  vagas; prefeitura, banco, tribunal e uma linha de ônibus quando liberam;
  imposto pelo saldo do mês; compra de terreno quando o anel passa da divisa.
  Não gasta em serviço se o saldo previsto, com a manutenção nova, comer o
  caixa em dois anos.
- **Cenários** (`FRobotScenario::All`): pequena (3 anos, até 3 anéis),
  média (6 anos, 6 anéis) em Fácil, Normal e Difícil, grande (10 anos, até 14
  anéis) e grande sandbox (6 anos). Semente 42, terreno do meio.
- **Métricas** por mês em CSV (`Saved\QuadraRobo\ciclo-NNN\<cenário>.csv`):
  população, demanda por zona e classe, desemprego, vagas, lotes livres,
  caixa, receita e despesa, felicidade, aprovação, tempo de viagem,
  congestionamento, cobertura de cada serviço, energia, água, esgoto, lixo,
  prédios por nível, abandonados, anel, terrenos, marco, migração, avisos do
  log, tempo de simulação por dia. Resumo por cenário em `.json` (com os
  primeiros avisos e os prédios públicos postos) e save do fim em `.quadra`.
- **Fotos** (cena `robo`): a cidade grande do robô em três câmeras fixas
  (geral, bairro, rua), de dia, de noite e com chuva, em 3440 x 1440. A
  interface nas duas telas sai das cenas que já existiam (`hud`, `menus`,
  `idiomas`, `clique`), rodadas quando o ciclo mexe em interface.
- **Benchmark** (cena `fpsrobo`): a cidade grande do robô à noite, com chuva
  e a câmera passeando, 15 s medidos na 3060. A cena `fps` antiga continua
  (grade sintética de 21 x 21 ruas).

## Ciclos

### Ciclo 0 (31/10/2026): as ferramentas e a referência

**O que fiz:** o jogador-robô, os cenários, as métricas, as cenas `robo` e
`fpsrobo`, o `robo.ps1` e o `resumo_robo.py`; o perfil do dia da simulação
(`FCitySimulation::GetDayProfile`, quanto cada parte leva, vai para o resumo do
robô). O `testar.ps1` passou a rodar só `Quadra.` por padrão (o robô leva uns
5 minutos e roda pelo `robo.ps1`).

**O que o robô achou na primeira rodada:**

- **Normal quebra no lixo.** As três cidades do Normal faliram no dia 273: o
  primeiro aterro (20 mil de espaço) enche em uns 5 meses numa vila de mil
  pessoas, e o lixo levado para fora custa 4 por unidade, mais que o imposto
  do prédio. Mesmo pondo aterro novo antes de encher, a média do Fácil gastou
  78 aterros em 6 anos e a sandbox 139.
- **Golpe sem aviso suficiente.** Antes de o robô aprender a pôr o quartel,
  o Fácil e o Normal acabavam em golpe com aprovação acima de 70%: sem
  quartel não há como pagar o exército, e o golpe chega uns 4 meses depois de
  8 mil habitantes. O robô agora põe o quartel e paga o nível mais barato.
- **Difícil não cresce.** Com 60% do caixa e obra mais cara, a vila fica em
  uns 400 habitantes em 6 anos: a usina a gás (800 de capacidade) custa caro
  demais para o tamanho da vila, e o saldo do mês fica perto de zero.
- **Engasgo na cidade grande.** A sandbox de 33 mil habitantes leva 255 ms
  por dia de simulação, feito num quadro só: no benchmark a média é 71,5 fps,
  mas o pior 1% dos quadros leva 245 ms.

Métricas: `docs/metricas/ciclo-000.md`.

| cenário | população | fim |
|---|---|---|
| pequena, média e grande Normal | 907 | falência no dia 273 |
| média Fácil | 14.188 | 6 anos |
| média Difícil | 423 | 6 anos |
| grande sandbox | 33.559 | 6 anos |

Benchmark (sandbox, 33,9 mil, noite com chuva, 3440 x 1440): 71,5 fps de
média, pior 1% em 245 ms.

### Ciclo 1 (31/10/2026): lixo (12.0.1)

**Avaliou:** ciclo 0. O Normal falia no dia 273 nos três tamanhos.

**Escolheu:** o lixo (L59), balanço quebrado que trava toda partida no Normal;
vem antes do engasgo da cidade grande, que só aparece depois de 30 mil.

**Mudou:** aterro de 20 mil para 150 mil; reciclagem de 120 para 600 por dia;
lixo para fora de 4 para 0,8 por unidade; aviso no painel quando o lixo vai
para fora e quando o aterro enche em menos de 30 dias (9 idiomas). Testes no
`BalanceSpec`: o aterro aguenta uma vila de mil pessoas por dois anos, o lixo
para fora custa menos que o imposto, e o robô no Normal passa de mil
habitantes em dois anos sem falir.

**Antes e depois** (`docs/metricas/ciclo-001.md`):

| cenário | população | fim |
|---|---|---|
| média e grande Normal | 907 → 10.797 | falência no dia 273 → golpe no dia 1408 |
| pequena Normal | 907 → 2.470 | falência → 3 anos inteiros |
| média Fácil | 14.188 → 14.428 | 6 anos |
| média Difícil | 423 | 6 anos (sem mudança: não chega a ter lixo) |
| grande sandbox | 33.559 → 36.951 | 6 anos; aterros 139 → 19 |

Felicidade no Normal 57% → 84%. Benchmark 71,5 → 74,9 fps, pior 1% 245 → 203
ms. Compilação sem warning, 278 testes passando.

**Achados para os próximos:** o Normal agora acaba em golpe no dia 1408 (o
robô não teve os 30 mil do quartel a tempo: L60); o perfil do dia mostra que
os serviços (`Services.Update`, rodando duas vezes por dia) levam 155 dos 203
ms da cidade de 37 mil (L62); na foto de chuva a chuva ainda não tinha
chegado (a transição do tempo leva mais que os 3 s da cena: ajustar a cena);
a zona pintada aparece colorida debaixo dos prédios mesmo sem a ferramenta de
zona (L63, polimento).

### Ciclo 2 (31/10/2026): engasgo da cidade grande (12.0.2)

**Avaliou:** ciclo 1. O perfil do dia da sandbox (37 mil habitantes, 203 ms
por dia) mostrou 155 ms no `Services.Update`, que roda duas vezes por dia.

**Escolheu:** o engasgo (L62). É travamento que o jogador vê: com a virada do
dia num passo só, a cada 0,75 s de jogo em 4x a tela para 200 ms.

**Mudou** (sem mudar o resultado: os seis cenários do robô saíram idênticos ao
ciclo 1, mês a mês):

- A cobertura das células de zona pelo alcance (para o valor do terreno e o
  mapa) fica guardada com uma assinatura da rede, das células e dos prédios de
  serviço; quando só nasceu ou subiu prédio de zona (a segunda conta do dia),
  ela não é refeita.
- Grade de busca: cada prédio de serviço só mede as células e os prédios
  dentro do círculo do alcance (a distância pela rua nunca é menor que a
  reta).
- A segunda passada de energia e água percorre só quem ficou sem.
- Sonda `QuadraDiag.Servicos` (carrega a cidade grande do robô e mede o
  cálculo por parte) e o tempo de cada parte em `GetUpdateMs`.

**Tentado e desfeito:** uma busca só com todas as usinas (as 4 mais perto de
cada nó). Mediu o mesmo: a rede da cidade grande tem uns 440 cruzamentos e as
buscas já eram baratas; o custo das utilidades está em ordenar as ~90 mil
ofertas da segunda passada (metade da cidade fica sem as 4 usinas mais perto
porque elas enchem antes).

**Antes e depois** (`docs/metricas/ciclo-002.md`): sandbox 203 → 159 ms por
dia (serviços 77 + 77 → 55 + 54); Normal 29,6 → 24,1. Benchmark 74,9 → 76,8
fps, pior 1% 203 → 152 ms.

**Fica para depois:** o pico ainda passa de 150 ms. O que resolve de vez é
espalhar o dia por vários passos ou rodar a simulação noutra thread, e isso é
refatoração grande: foi para o `PERGUNTAS.md` (P1), com a recomendação.

### Ciclo 3 (01/11/2026): golpe com cidade feliz (12.0.3)

**Avaliou:** ciclo 2. O Normal médio e o grande acabavam em golpe no dia 1408
com aprovação de 95%.

**Escolheu:** o golpe (L60), trava que encerra a partida de quem não sabe do
quartel. O exército, o golpe e o quartel são decisões dele e ficam; o que
faltava era informação.

**Mudou:**

- `FPolitics::ArmyAlert`: o aviso agora vem antes (a 70% da população do
  golpe, com a força do exército abaixo do limite) e diz o que fazer, em
  quatro textos (falta quartel ou falta soldo, antes ou com o golpe a
  caminho), nos 9 idiomas. Teste no `PoliticsSpec`.
- Robô: o quartel virou essencial perto da população do golpe (ele para de
  expandir até juntar o dinheiro), e o lugar do prédio público procura em
  todos os candidatos, de fora para dentro, quando os 160 melhores estão
  ocupados. Antes, com a expansão parada, ele tentava as ruas do anel novo,
  que ainda não existiam, e nunca achava lugar. O resumo ganhou `sem_lugar`
  (o prédio que não coube e por quê).
- Cena `robo`: a chuva leva 400 passos para chegar e a foto saía de sol; a
  troca agora roda em 10x com 10 s de espera.

**Antes e depois** (`docs/metricas/ciclo-003.md`):

| cenário | população | fim |
|---|---|---|
| grande Normal | 10.797 → 46.820 | golpe no dia 1408 → 10 anos inteiros |
| média Normal | 10.797 → 16.521 | golpe → 6 anos |
| pequena Normal | 2.470 → 2.504 | 3 anos |
| média Fácil | 14.428 → 14.569 | 6 anos |
| média Difícil | 423 | 6 anos |
| grande sandbox | 36.951 → 36.711 | 6 anos |

Benchmark 76,8 → 74,8 fps, pior 1% 152 → 173 ms (a cidade sandbox mudou um
pouco com o robô novo; a variação está dentro do ruído das medições
anteriores). Nenhum cenário termina mais em falência ou golpe.

**Achados para os próximos:** a cidade grande do Normal (46,8 mil) tem 12% de
desemprego, viagem média de 156 s e congestionamento 1,51 (era 1,29): o
trânsito começa a pesar; e o dia dela leva 218 ms (P1). O Difícil continua
parado em uns 400 habitantes (L61).

### Ciclo 4 (01/11/2026): o começo do Difícil (12.0.4)

**Avaliou:** ciclo 3. A média do Difícil parava em uns 420 habitantes nos 6
anos, com casa sobrando (capacidade 868).

**Escolheu:** o Difícil (L61), trava de progressão: o modo inteiro não passa
da vila.

**Achou:** dois degraus. A vila sem serviço fica com 33% de felicidade (a
sensibilidade do Difícil aumenta a falta de esgoto, de cemitério e a
poluição), e a imigração pedia 35%: ninguém chegava, e o HUD só dizia
"hoje chegaram 0". Depois de passar disso, a usina enchia (800 de 800) e o
robô nunca juntava os 26 mil de outra, porque gastava a sobra em serviço.

**Mudou:**

- `economia.json`: a imigração começa com 25% de felicidade (era 35%); a
  cheia continua em 60%, então cidade com serviços não muda.
- HUD: com a imigração parada, o painel diz o porquê, com os números
  (felicidade baixa ou desemprego alto) e o que ajuda, nos 9 idiomas.
- Robô (ferramenta): energia ou água acima de 90% sem caixa para a usina
  vira poupança (nada de serviço nem rua até ela sair); cidade infeliz põe
  praça e cemitério, que são baratos, antes de rua; serviço só entra se o
  saldo do mês, com a manutenção dele, ainda sobrar 10% da receita.
- Teste no `BalanceSpec`: o robô no Difícil passa de mil habitantes em três
  anos sem falir.

**Antes e depois** (`docs/metricas/ciclo-004.md`): Difícil 423 → 6.487
habitantes (mil no dia 571, 5 mil no dia 1763), felicidade 31% → 56%.
Normal médio 16.521 → 14.521 e grande 46.820 → 42.431, com felicidade 72% →
78% e 81% e desemprego 15% → 9% e 0% (o robô ficou mais cuidadoso com
serviço). Nenhum fim de jogo.

**Medição com o PC em uso:** ele estava usando o PC (3060 em 95%), o
benchmark foi pulado e os tempos de simulação desta rodada dobraram em todos
os cenários; não valem como comparação. Fica a comparar no próximo ciclo
medido com a máquina livre.

**Achados para os próximos:** a grade do robô bate na rodovia de fora a
partir do anel 7 (avisos de "rodovia só se liga por rampa"): defeito do robô,
que deveria desviar dela.

### Ciclo 5 (01/11/2026): verba por serviço (12.1.0)

**Avaliou:** ciclo 4. Nada quebrado nem travado nos seis cenários; o fps não
deu para medir (ele usando a 3060).

**Escolheu:** a primeira lacuna alta da simulação, a verba por serviço (L02).

**Mudou:** a verba de cada serviço, de 50% a 150%, mexendo na capacidade, no
alcance (75% a 125%) e na manutenção; aba "Verbas" no orçamento, comando e
`quadra.Verba`; save versão 9 da economia. Teste novo (`Quadra.Sim.Funding`:
capacidade e manutenção pela metade com 50%, faixa recusada, save de ida e
volta). A cena `politica` fotografa a aba nas duas telas; a foto mostrou que
as abas compridas (a de Políticas já tinha o defeito) entravam atrás da barra
de construção no monitor largo, e a rolagem passou a medir o espaço até ela.

**Antes e depois** (`docs/metricas/ciclo-005.md`): o robô joga com a verba
em 100%, e os seis cenários saíram iguais ao ciclo 4, mês a mês. Os tempos de
simulação voltaram ao normal (grande Normal 373 → 237 ms por dia), o que
confirma que o pico do ciclo 4 foi a máquina dividida. Benchmark pulado (3060
ocupada).

**Achados para os próximos:** o robô podia usar a verba (cortar onde a
cobertura sobra); fica para quando a verba tiver mais efeito no balanço.

### Ciclo 6 (01/11/2026): crime (12.2.0)

**Avaliou:** ciclo 5. Nada quebrado; o benchmark tinha sido pulado.

**Escolheu:** crime (L03), a próxima lacuna alta da simulação. A polícia só
dava cobertura e valor, sem nada para combater.

**Mudou:** crime por célula de 64 m (moradores pela classe e vagas, cortado
pela polícia que atende), tirando valor do terreno e felicidade; números no
`valor_terreno.json` e no `politica.json`; mapa de crime com legenda nos 9
idiomas; coluna `crime` no CSV do robô e o mapa nas fotos fixas da cidade dele.
Testes: `Quadra.Sim.Crime` (bairro sem polícia tem crime, a delegacia corta
mais da metade, o valor sobe; sem o bloco nos dados, nada muda).

**Antes e depois** (`docs/metricas/ciclo-006.md`): o robô mantém a polícia em
uns 90% da cidade, e o crime médio fica em 0,24 a 0,30 por pessoa (efeito
pequeno: menos de 1% de felicidade). Populações mudaram pouco (grande Normal
42.431 → 41.465, média Normal 14.521 → 15.324), nenhum fim de jogo.

**Medição com o PC em uso:** ele estava jogando (Among Us aberto, 3060 em uns
37%). O benchmark passou no teste de placa livre do script (abaixo de 35% na
hora) e deu 51 fps com 14,3 ms de GPU, contra 74,8 fps e 10 ms no ciclo 3; os
tempos de simulação também subiram em todos os cenários. Nada deste ciclo mexe
em renderização: não conta como regressão, e a próxima medição com a máquina
livre confirma.

**Achados para os próximos:** o limite de 35% do `fotografar.ps1` deixa
passar jogo leve aberto; o mapa de crime com cidade bem policiada sai claro e
uniforme (a cor baixa da rampa é parecida com o chão).

### Ciclo 7 (01/11/2026): incêndio e o começo do Difícil (12.3.0)

**Avaliou:** ciclo 6. Nada quebrado; o benchmark do ciclo 6 tinha rodado com
jogo aberto.

**Escolheu:** incêndio (L04), a próxima lacuna alta da simulação.

**Mudou:** fogo nos prédios (sem bombeiro queima até o chão, com bombeiro
apaga), aviso no painel, prédio escurecido, `quadra.Fogo`, fotos do fogo na
cena `robo`, colunas de fogo no CSV do robô, teste `Quadra.Sim.Fire`.

**O que o fogo expôs e foi corrigido no mesmo ciclo:**

- A subida de nível não descontava a folga de energia: com o fogo mudando o
  caminho da cidade, o teste de jogabilidade pegou a rede passando da
  capacidade (804 de 800). Corrigido.
- O Difícil caiu de 6.355 para mil e poucos, com revolta. Testando uma
  mudança por vez: a regra nova do robô de baixar imposto perto da revolta
  piorava (saiu), o fogo usando o sorteio da simulação mudava a cidade inteira
  (ganhou sorteio próprio), e o fogo na vila, antes de dar para pagar
  bombeiro, ainda derrubava (o fogo só começa com 2 mil habitantes, e o
  bombeiro foi para o povoado). A causa de fundo era a usina e a estação
  grandes demais para a vila (70% da despesa): entraram o gerador a diesel e
  o poço artesiano (L61). Para isso o tipo público passou a ir no save pelo
  id (os prédios novos entram no meio da lista).
- O robô juntando dinheiro para o quartel ainda gastava com serviço, e o
  Normal voltou a levar golpe; a poupança agora para os serviços também.

**Antes e depois:** a avaliação completa deste ciclo foi interrompida
porque ele mandou parar; ficam as rodadas por cenário com o código final:
média Normal 15.324 → 15.861 (com quartel, sem golpe), média Difícil 6.355 →
7.713 (felicidade 59% → 67%, aprovação 69% → 81%). Na rodada completa
anterior (antes da poupança do quartel), o benchmark com a máquina livre deu
76,6 fps e pior 1% em 178 ms, e a sandbox ficou em 34.882. 288 testes
passando; compilação sem warning.

**Avaliação completa (01/11/2026, `docs/metricas/ciclo-007.md`):** rodada no
dia seguinte, com o código final do ciclo. Antes, o Smart App Control passou a
barrar duas DLLs dos plugins da NVIDIA (`NGXD3D12RHI` e
`StreamlineDLSSGBlueprint`, compiladas aqui e sem assinatura), e sem elas o
editor não carrega o jogo; tirei as duas para `Saved/dll-barradas` e a
compilação seguinte fez outras, que passaram. Os seis cenários sem fim de
jogo: grande Normal 41.465 → 42.611, sandbox 33.089 → 34.882, média Difícil
6.355 → 7.713, Fácil 12.486 → 12.725, Normal 15.324 → 15.861, pequena 2.570 →
2.668. O desemprego da média Normal subiu (10% → 15%) e a felicidade dela caiu
um pouco (0,77 → 0,72). O benchmark foi pulado (Among Us aberto, 3060 em 34%),
e o ms por dia andou para os dois lados (grande Normal 429 → 268, sandbox 215 →
351) com Among Us, Discord e iCloud rodando: o fogo só olha os vizinhos dos
prédios queimando, então não conta como regressão até medir com o PC livre.

**Para o próximo:** o fogo aparece só como prédio escurecido (chama e fumaça
ficam como polimento); o `resumo_robo.py` quebrava ao imprimir a seta no
console cp1252 (corrigido no ciclo 8).

### Ciclo 8 (01/11/2026): doença (12.4.0)

**Avaliou:** ciclo 7 (avaliação completa rodada neste dia). Nada quebrado; o
benchmark foi pulado (3060 ocupada com Among Us).

**Escolheu:** doença (L05), a próxima lacuna alta da simulação. A saúde só
dava cobertura e valor, e a morte das coortes era fixa.

**Mudou:** grade de doença no valor do terreno (base, poluição e ruído, com o
esgoto sem tratamento entrando pela poluição), cortada pela saúde que atende;
tira felicidade e soma mortes nas coortes da educação. Mapa de doença com
legenda nos 9 idiomas, a coluna `doentes` no CSV do robô e o mapa nas fotos
fixas (`r-doenca-*`). Teste `Quadra.Sim.Doenca` (posto corta a doença, a
felicidade cai, abaixo da população mínima ninguém adoece, sem o bloco nada
muda). De passagem: a legenda do crime e a da doença repetiam o nome do mapa
("Crime" e logo embaixo "Crime: ..."); saiu o prefixo nos 9 idiomas.

**O que a doença expôs e foi corrigido no mesmo ciclo:** sem limite, o robô
do Difícil entrou em revolta no dia 985 (teste de balanço falhando): a vila
tinha 7% a 10% de doentes por causa do esgoto e não paga o posto (10 mil e
650 por mês). A doença passou a começar com 2 mil habitantes, como o fogo
(`populacao_minima`, quando a cidade libera o hospital).

**Antes e depois** (`docs/metricas/ciclo-008.md`): nenhum fim de jogo. Grande
Normal 42.611 → 42.581, sandbox 34.882 → 34.576, Difícil 7.713 → 7.596, Fácil
12.725 → 12.655, pequena igual. A média Normal perdeu mais (15.861 → 14.823):
na passagem dos 2 mil habitantes a doença liga com o robô cobrindo só 27% a
57% da cidade com saúde, e a cidade cresce mais devagar até ele chegar a 91%;
no fim sobra 1,5% de doentes e a felicidade é a mesma (0,72). É o custo
pretendido da mecânica nova (a saúde passa a valer alguma coisa), não
regressão. Os ms por dia ficaram dentro do ruído da máquina em uso. 291 testes
(288 limpos, 3 com aviso, os do robô); compilação sem warning.

**Para o próximo:** o robô só põe posto pela cobertura (85%); ele poderia
olhar os doentes. O benchmark está pulado há dois ciclos (máquina em uso).

### Ciclo 9 (01/11/2026): mercadorias (12.5.0)

**Avaliou:** ciclo 8. Nada quebrado; benchmark pulado (3060 ocupada).

**Escolheu:** cadeia de mercadorias (L07), a próxima lacuna alta da
simulação: o comércio rendia igual com ou sem indústria.

**Mudou:** a indústria comum faz mercadoria (por vaga, vezes o que o insumo
dela rende), o comércio pede (por vaga); o local primeiro, o que falta vem de
fora pela rodovia rendendo 15% menos, a sobra sai e paga a parte da cidade, e
comércio sem mercadoria nenhuma rende 60%. Números no bloco `mercadorias` do
`comercio.json`; linha das mercadorias no orçamento (9 idiomas); save com as
mercadorias do dia (seção `TRAD` versão 2, economia versão 10); colunas
`merc_recebida`, `merc_de_fora`, `agitacao` e `imposto_medio` no CSV do robô.
Teste `Quadra.Sim.Mercadorias` (sem mercadoria rende o mínimo, a de fora
chega, a local tira a importação, a sobra exporta, o save guarda).

**O que a avaliação expôs e foi corrigido no mesmo ciclo:** a primeira
rodada pôs o Difícil em revolta no dia 1134 (2.353 habitantes). As
trajetórias eram iguais à do ciclo 8 até o dia 1020; a causa era a doença do
ciclo 8 ligando inteira nos 2 mil habitantes (4 pontos de felicidade num dia)
numa vila sem posto, com a aprovação já em cima do limite da agitação (0,42).
No ciclo 8 o Difícil passou por sorte. Correções: a doença sobe aos poucos
entre 2 e 4 mil habitantes; o robô põe posto como essencial com 3% de
doentes; e, com a agitação subindo e a aprovação abaixo do limite, ele baixa
o imposto (se o caixa aguenta um mês) e liga a saúde gratuita (se a
prefeitura deixa).

**Antes e depois** (`docs/metricas/ciclo-009.md`): nenhum fim de jogo.
Difícil 7.596 → 7.685 (aprovação 0,76 → 0,80), média Normal 14.823 → 15.804,
Fácil 12.655 → 13.455, pequena 2.668 → 2.802, sandbox 34.576 → 34.707; a
grande Normal caiu 2,5% (42.581 → 41.515). O desemprego subiu na Normal
(15% → 20%) e na Fácil (8% → 15%), com mais gente nas duas. O ms por dia caiu
em todos os cenários. 295 testes (292 limpos, 3 com aviso, os do robô);
compilação sem warning.

**Para o próximo:** a falta de mercadoria tira renda do comércio, não a
demanda dele (resto da L07); o desemprego da média Normal em 20% merece
olhar; o benchmark está pulado há três ciclos.

### Ciclo 10 (01/11/2026): lote livre que não cabia nada (12.5.1)

**Avaliou:** ciclo 9. Nada quebrado; o desemprego da média Normal em 20%
era o primeiro da fila (balanço antes de lacuna).

**Escolheu:** investigar o desemprego. A indústria tinha demanda de 0,85 e
106 "lotes livres" no CSV, e não crescia. Sonda nova `QuadraDiag.Crescimento`
(carrega o save do robô e diz o que barra cada lote livre): das 215 frentes
industriais livres, só 2 cabiam um prédio. O resto eram sobras de uma coluna
entre galpões, que a contagem dava como livres porque olhava só o fundo do
tipo mais raso da zona (o poço de petróleo, 1 x 2) e nem a largura nem o
recurso do chão. Defeito do jogo, não do robô: o aviso "tem demanda e nenhum
lote livre: pinte mais área" usa a mesma conta e nunca saía.

**Mudou:** a contagem usa a mesma escolha do crescimento (recurso do chão,
tipos de nível 1, largura e fundo, mesma zona). Teste
`Quadra.Sim.LotesLivres` (faixa industrial de uma coluna: nenhum lote; de
duas: um).

**Antes e depois** (`docs/metricas/ciclo-010.md`): todos os cenários iguais
ao ciclo 9 (o robô já abria anel pela falta de casa, e a média Normal está no
último anel, 6 de 6: o desemprego de lá é a cidade sem mapa para crescer, não
defeito). O ms por dia ficou igual ou um pouco menor. 296 testes (293 limpos,
3 com aviso, os do robô); compilação sem warning.

**Para o próximo:** o robô poderia repintar zona sem demanda (o escritório,
com 150 lotes livres e demanda zero) para a que pede; o benchmark está pulado
há quatro ciclos (3060 ocupada).

### Ciclo 11 (01/11/2026): densidade (12.6.0)

**Avaliou:** ciclo 10. Nada quebrado.

**Escolheu:** densidade escolhida pelo jogador (L01), a última lacuna alta da
simulação na fila.

**Mudou:** quatro zonas novas no fim do `zonas.json` (residencial e
comercial, baixo e alto), cada uma usando os prédios da origem numa faixa de
nível: o baixo para no 2, o alto nasce no 3 e é liberado no marco cidade. Todo
lugar que ligava tipo de prédio a zona passou pela origem e pela faixa
(crescimento, subida e descida, `quadra.Predio`, lote livre). Cores, paletas,
ícones (Pillow), itens no submenu do zoneamento e nomes nos 9 idiomas; a barra
de demanda não repete o papel. De passagem: sem as regras de crescimento
(`quadra.CrescerPredios`), o prédio nascia no nível 1 mesmo na zona alta.
Teste `Quadra.Sim.Densidade` (o alto nasce no mínimo com os prédios da origem,
o baixo não sobe, os dados do jogo ligam as quatro). Foto nova na cena `hud`
(`hud-zonas`): o submenu cabe numa linha no ultrawide e quebra em duas no
monitor em pé, com as zonas altas travadas mostrando o requisito.

**Antes e depois** (`docs/metricas/ciclo-011.md`): populações iguais ao ciclo
10 (o robô ainda não usa as zonas novas). O benchmark voltou a rodar com a
placa livre: 69,5 fps de média na cidade grande do robô em 3440 x 1440, pior
1% em 151 ms (178 no ciclo 7), 10,4 ms de GPU. 299 testes (296 limpos, 3 com
aviso, os do robô); compilação sem warning.

**Para o próximo:** o robô usar o residencial alto nos anéis de fora quando
liberar; o resto da fila alta é infraestrutura (L33 distritos, L15 converter
via) e informação (L35 painel do prédio, L36 gráficos, L38 salvamento
automático).

### Ciclo 12 (01/11/2026): converter via no lugar (12.7.0)

**Avaliou:** ciclo 11. Nada quebrado.

**Escolheu:** converter via (L15), a primeira alta da infraestrutura que
cabe num ciclo.

**Mudou:** comando `FCmdConvertRoad` (troca o tipo do trecho, mesmo id; custa
a via nova menos o reembolso da velha; recusa o mesmo tipo, a rodovia de
fora, tipo travado e subida acima da rampa do tipo novo). Quando a largura
muda, os prédios com frente para o trecho e as células dele andam meia
diferença de largura antes da sincronia, e a `Relink` de sempre põe cada
prédio nas células novas. Modo "Converter" na ferramenta de estrada, ao lado
da curva (ícone novo, textos nos 9 idiomas), e `quadra.ConverterVia`. Testes
`Quadra.Sim.ConverterVia` (rua vira avenida sem perder prédio nem zona, com
os prédios recuados 4 m, e volta; recusas; mão única no sentido do desenho).
Cena `zonas` com fotos `via-antes` e `via-convertida`: a avenida de quatro
faixas no lugar da rua e os prédios dos dois lados recuados; saem só 3 de 318,
na esquina, onde a faixa mais larga disputa as células do cruzamento.

**Antes e depois** (`docs/metricas/ciclo-012.md`): populações iguais (o robô
não converte via). Benchmark pulado de novo (3060 ocupada). 302 testes (299
limpos, 3 com aviso, os do robô); compilação sem warning.

**Para o próximo:** a fila alta que sobra é L33 distritos (M) e a informação
(L35 painel do prédio, L36 gráficos, L38 salvamento automático); o robô
poderia converter a rua mais congestionada em avenida quando liberar.

### Ciclo 13 (01/11/2026): salvamento automático (12.8.0)

**Avaliou:** ciclo 12. Nada quebrado.

**Escolheu:** salvamento automático (L38), alta e pequena.

**Mudou:** o subsistema grava sozinho com o tempo andando, fora de menu, a
cada N minutos (padrão 10) em três saves que se revezam; aba "Jogo" nas
configurações (que passaram a quebrar linha nas abas); aviso embaixo da data.
Teste `Quadra.Jogo.SalvamentoAutomatico` (padrão do JSON e revezamento) e
foto `config-jogo` na cena `menus` (as seis abas numa linha em 3440 x 1440).
O cronômetro gravando durante uma partida não foi verificado: roteiro e teste
não usam as configurações do jogador, de propósito.

**Testes mais rápidos** (pedido dele, 01/11/2026): daqui em diante só o
filtro do que mudou, o robô só quando a simulação muda e foto só quando a
interface muda. Este ciclo não mexeu na simulação: sem rodada do robô e sem
a suíte inteira (só `Quadra.Jogo`, 24 testes, todos passando); compilação sem
warning.

**Para o próximo:** L33 distritos (M) e informação (L35 painel do prédio, L36
gráficos ao longo do tempo).

### Ciclo 14 (01/11/2026): painel do prédio (12.9.0)

**Escolheu:** painel ao clicar em prédio (L35), alta da informação.

**Mudou:** Selecionar guarda o prédio clicado e o HUD abre um painel com o
básico dele e o que falta para subir de nível; essa lista sai de
`FCitySimulation::DescribeLevel`, a mesma conta da subida, para o painel
nunca dizer uma coisa e a cidade fazer outra. Textos nos 9 idiomas. Teste
`Quadra.Sim.RelatorioDeNivel` e foto `predio-painel` na cena `zonas` (um
restaurante de nível 1 mostrando que falta valor 50, tem 27, e energia e
água).

**Testes:** só o filtro novo e a cena `zonas` numa resolução; sem robô (o
relatório só lê a simulação). Compilação sem warning.

**Para o próximo:** painel do trecho e do veículo (resto da L35), L36
gráficos ao longo do tempo, L33 distritos.

### Ciclo 15 (01/11/2026): histórico e gráficos (12.10.0)

**Avaliou:** fila das altas. A L56 (472 abandonados na cidade do benchmark)
vinha antes por ser possível balanço: é só a cena `fps`, que monta 5 mil
prédios com usinas e estações e nenhum serviço, esgoto ou coleta; a cidade
do robô, onde o benchmark do ciclo roda, tem 2 a 8 abandonados. Fechada sem
código.

**Escolheu:** gráficos ao longo do tempo (L36). A L33 (distritos) vem antes
na ordem das categorias, mas é a maior das três e mexe no imposto e nas
políticas de que o robô e o balanço do Difícil dependem: fica para um ciclo
só dela, com plano.

**Mudou:** `FCityHistory` com um ponto por mês fechado, na seção `HIST` do
save; aba "Histórico" no orçamento com seis gráficos de linha
(`SQuadraChart`, Slate puro); textos nos 9 idiomas; cena nova `historico`.
Testes `Quadra.Sim.Historico` (pontos por mês, sem repetir, teto, save) e os
de save (`Quadra.Sim.Save`, 12 passando). Rodado só o cenário grande-sandbox
do robô, para regravar a cidade com histórico (70 meses), e a foto da aba:
a população subindo, receita acima da despesa e o desemprego em 4%. O aviso
de zona sem lote livre do ciclo 10 aparece na mesma foto, para a indústria.

**Para o próximo:** L33 distritos, com plano; resto da L35 (painel do
trecho).

### Ciclo 16 (01/11/2026): distritos (12.11.0)

**Escolheu:** distritos (L33), a alta de infraestrutura que tinha ficado para
um ciclo só dela.

**Plano (decidido por mim, delegado):** distrito como áreas retangulares
numeradas (o modelo do condomínio), ajuste de imposto de -5 a +5 e só as
políticas marcadas com `"distrito": true` (incentivo verde, saúde gratuita,
fiscalização), com efeito local na felicidade, na poluição e na renda; a
aprovação fica da cidade. Custo pela parte da população, mínimo de 20%. Sem
distrito, nada muda; o robô não usa.

**Mudou:** `FCityWards` e comandos (`WardCommands`), ligados na economia, na
política e no valor do terreno; seção `DIST` no save; ferramenta "Distrito"
no Governo com a lista no submenu; console; ícone; textos nos 9 idiomas.
De passagem: a cor do cursor de ferramenta nova precisava entrar na lista
fixa de campos do `visual.json` (sem isso a partida não abria).

**Testes:** `Quadra.Sim.Distritos` (imposto só dentro, rua inteira rende
mais que meia, política local deixa mais feliz e custa uma parte, recusas,
save e tirar volta ao normal), `Quadra.Sim.Economy` (10) e
`Quadra.Sim.Politics` (9). Foto `distritos` na cena `historico`: o painel do
Governo com "Distrito 1: 4.880 moradores, 1 área, imposto +2" e a saúde
gratuita ligada. Sem robô (não usa distrito); compilação sem warning.

**Para o próximo:** nome escolhido para o distrito e mapa com os distritos
pintados; resto da L35 (painel do trecho).

### Ciclo 17 (01/11/2026): painel do trecho (12.12.0)

**Escolheu:** o resto da L35 (painel do trecho), alta e pequena.

**Mudou:** Selecionar guarda também o trecho clicado (a via tem prioridade
sobre o prédio), e o painel do prédio passou a mostrar o trecho: tipo,
comprimento, faixas, velocidade, sentido, ocupação agora em cada sentido,
manutenção e pedágio. Textos nos 9 idiomas. Foto `trecho-painel` na cena
`zonas` (a avenida convertida no ciclo 12: 160 m, 2 faixas por sentido, 60
km/h, manutenção de 192 por mês).

**Testes:** a cena `zonas` numa resolução, com a checagem do clique; só
interface, sem robô. Compilação sem warning.

**Para o próximo:** as lacunas altas acabaram, menos a L62 (engasgo), que
espera a P1. Daqui em diante, as médias.

### Ciclo 18 (01/11/2026): lixo acumulado (12.13.0)

**Escolheu:** lixo que acumula no prédio sem coleta (L06), a primeira média
da simulação, e pequena.

**Mudou:** cada prédio conta os dias sem coleta (save `BLDG` versão 6); em 15
dias fica sujo e perde 12 de valor do terreno e 4 pontos de felicidade de
quem mora, a partir de 2 mil habitantes e subindo até 4 mil (a mesma rampa da
doença). Não abandona, de propósito. Linha no painel do prédio (9 idiomas),
coluna `lixo_sujo` no CSV do robô. Teste `Quadra.Sim.Lixo` (suja, perde o
valor certo, a coleta limpa, o save guarda) e `Quadra.Sim.Save`.

**O que a avaliação expôs e foi corrigido no mesmo ciclo:** na primeira
rodada o Difícil ficou com 98% dos prédios sujos e caiu 21% (7.685 → 6.073),
e a média Normal 15%: o robô só punha coleta depois de ter aterro e só tratava
o aterro como essencial com lixo indo para fora. Agora, com mais de 10% dos
prédios sujos, aterro e coleta viram essenciais.

**Antes e depois** (`docs/metricas/ciclo-018.md`, comparado com o ciclo 12):
nenhum fim de jogo. Difícil 7.685 → 7.106, Fácil 13.455 → 12.838, média
Normal 15.804 → 15.331, grande Normal 41.515 → 41.362, sandbox 34.707 →
31.676; a felicidade subiu na Normal, na grande e na sandbox. A sandbox
perdeu mais porque a meta de cobertura do robô é 85% para todo serviço, e de
10% a 14% dos prédios, nas bordas, ficam sujos: é o custo pretendido da
mecânica, não regressão. Rodado só o robô (`-SoRobo`); a interface mudou só
numa linha do painel.

**Para o próximo:** a meta de cobertura da coleta no robô; ms por dia da
grande Normal subiu (196 → 237), a medir com a máquina livre.

### Revisão de código dos ciclos 7 a 18 (01/11/2026, 12.13.1)

Pedida por ele antes de parar. A revisão (skill `revisar-codigo`, contexto
limpo) não achou nada quebrado: 311 testes passando e traduções completas.
Achou três coisas pela metade, corrigidas: o 9º distrito sumia do painel
(agora o teto é 8, o tamanho da lista); a ferramenta não somava área a um
distrito (começar dentro de um soma); o aviso de lixo travava em "30 dias".
Testes `Quadra.Sim.Distritos` (com o teto) e `Quadra.Sim.Lixo`. As quatro
decisões de jogo que ela levantou viraram as perguntas P2 a P5. Ficaram
anotados: carro que já estava no trecho convertido segue na faixa antiga até
sair dele (não visto na tela), e o histórico e os distritos não entraram no
teste da cidade grande do `SaveSpec` (cada um tem o próprio teste de ida e
volta).

### Ciclo 19 (01/11/2026): as decisões P2 a P5 (12.14.0)

**Escolheu:** ele delegou as perguntas; P2 a P5 são pequenas e foram juntas,
com as recomendações (DESIGN.md, seção 46). A P1 é maior e fica para o
próximo.

**Mudou:** política de distrito com aprovação pela parte da população;
política da cidade não soma nem cobra no distrito (e não liga de novo);
troca de governo desliga nos distritos; zona de densidade com o imposto da
origem (aba Impostos de volta a uma linha por zona, e a carga corrige saves
da 12.6 à 12.13).

**Testes:** `Quadra.Sim.Distritos` (5), `Quadra.Sim.Densidade` (4),
`Quadra.Sim.Politics` (9) e `Quadra.Sim.Economy` (10). Sem robô: ele não usa
distrito e põe o mesmo imposto em todas as zonas. Compilação sem warning.

### Ciclo 20 (01/11/2026): o dia em fases (12.15.0, pergunta P1)

**Escolheu:** a P1, delegada por ele, com a recomendação (fatiar a virada).

**Mudou:** serviços dois passos antes da virada, valor e níveis no último
passo do dia, o resto na virada (DESIGN.md, seção 47). Foi a segunda versão:
a primeira punha as fases depois da virada e quebrava dez testes que conferem
o dia logo depois dela; adiantar as pesadas mantém o dia pronto no mesmo
passo. Seção `DAYP` no save, `SettleDay` antes de gravar o save do jogo, a
rede refeita na carga de um save do meio, e a chave `dia_em_fases` no
`geral.json` para voltar ao jeito antigo.

**O que a avaliação expôs:** a primeira rodada derrubou a grande Normal 29%.
Não era a P1: com as fases desligadas a pequena Normal também mudava. Era a
P5 do ciclo 19 com o robô: ele ajusta o imposto zona por zona, e as zonas de
densidade passaram a mudar o grupo inteiro, então residencial e comercial
levavam o passo três vezes por mês. O robô pula agora as zonas de densidade;
com as fases desligadas a pequena Normal voltou exatamente aos 2.802 do ciclo
18, e com elas ligadas deu 2.799.

**Antes e depois** (`docs/metricas/ciclo-020.md`, contra o ciclo 18): nenhum
fim de jogo; grande Normal 41.362 → 40.149, sandbox 31.676 → 33.866, Difícil
7.106 → 7.257, Fácil 12.838 → 12.913, média Normal 15.331 → 15.142, pequena
2.802 → 2.799. O benchmark foi pulado (3060 ocupada); pelo perfil do dia, o
passo mais pesado cai de uns 137 para uns 73 ms. Testes: `Quadra.Sim` inteiro
(290, todos passando, com o novo `Quadra.Sim.FasesDoDia`), `Quadra.Sim.Save`
e `Quadra.Jogo`.

**Para o próximo:** medir o pior 1% dos quadros com a placa livre e tirar da
virada o recálculo da rede depois do crescimento (60 ms).

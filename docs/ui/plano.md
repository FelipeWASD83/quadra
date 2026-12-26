# Interface do Quadra: plano da refeita de 26/12/2026

Direção em uma frase: **a interface é a maquete do arquiteto**. Peças brancas recortadas em papel-pluma, com
espessura, em cima da cidade; cor só aparece quando é informação (zona ou alerta).

## HUD

Unidades de 1080p. O jogador decide uma coisa por vez: onde construir, o que falta e quanto custa.

| Informação | Decisão que ela serve | Quando aparece |
|---|---|---|
| Caixa e saldo do mês | dá para construir agora? | fixo, alto à esquerda, o maior número da tela |
| Moradores e quanto falta para o próximo marco | o que vou liberar | fixo, barra de progresso |
| Felicidade e aprovação | mexo em imposto ou serviço? | fixo |
| Demanda das quatro zonas | que zona pinto agora | fixo, quatro prédios que crescem; buraco tracejado quando sobra |
| Data, hora e tempo | referência | fixo, alto à direita |
| Velocidade | acelerar ou pausar | fixo |
| Falta de energia, água, área, serviço | o que consertar já | só quando existe, no alto e no meio, clicável |
| Ferramentas | o que construir | fixo, bandeja vertical à esquerda |
| Peças da categoria | qual peça e por quanto | só com a categoria aberta, ao lado da bandeja |
| Ferramenta na mão e custo | clico ou não? | só com ferramenta ativa, embaixo e no meio |
| Prédio selecionado | subir de nível, demolir, entender | só com clique, à direita |
| Legenda do mapa | ler as cores | só com mapa ligado |
| Régua | noção de tamanho | fixo, pequena, embaixo à direita |
| Empregos, classes, migração, comércio | ajuste fino | só ao pedir, no quadro do orçamento |

Saíram da HUD: coordenada, célula, "fora do mapa", botão F3 e botão F10. O F3 continua na tecla.

## Telas

Principal, pausa, configurações (vídeo, áudio, idioma, câmera, controles, jogo), carregar, salvar, cidade nova,
fim de jogo, orçamento (impostos, verbas, políticas, banco), mapas. **Voltar é sempre Esc, ou B no controle.**

| Ação repetida | Toques |
|---|---|
| Trocar de ferramenta | 1 tecla e 1 clique |
| Pausar ou mudar a velocidade | 1 |
| Abrir o orçamento e mexer num imposto | 2 |
| Resolver um alerta | 1 (o clique abre a categoria que resolve) |
| Continuar a cidade a partir do menu | 1 |

## Ideias

### 1. Maquete de arquiteto (fechada)
Objeto: papel-pluma branco cortado, com a lateral aparecendo. Forma: peças extrudadas, a selecionada é a mais alta.
Claridade: clara e fria. A cidade colorida fica embaixo como o único lugar com cor, e o que é zona usa a cor dela.

### 2. Calçada portuguesa
Objeto: pedra preta e branca em mosaico. Forma: faixas com desenho. Claridade: escura. Ficou de fora porque a textura
briga com o número, e gestão tem número em todo canto.

### 3. Sem painel, tudo no mapa
Objeto: linha e ponto sobre a cidade, como mapa de metrô. Forma: aberta. Claridade: a da cena. Ficou de fora porque a
cidade muda de manhã para noite e o texto solto perde contraste.

## Menu

| Composição | Como é | Decisão |
|---|---|---|
| a) coluna à esquerda | título em cima, lista embaixo, foto da cidade atrás | recusada: é a de sempre |
| b) a quadra é o menu | uma maquete branca ocupa a tela inteira, o nome do jogo está de pé num lote e cada opção é um quarteirão em volta do mesmo cruzamento; o escolhido ganha cor | **fechada** |
| c) lotes numa rua | uma faixa de lotes embaixo, cidade em cima | recusada: sobra tela vazia no ultrawide |

Motivo da fechada: é a marca do jogo (quatro quarteirões) virando lugar, e só serve num jogo de cidade.

ESPALHADO PORQUE: cada opção é um quarteirão da maquete em volta do mesmo cruzamento, e o rótulo fica preso ao quarteirão dele, então a distância entre os botões é a planta da cidade.

## Sistema

Letra: **Atkinson Hyperlegible Next** (licença OFL, já estava no disco), feita para não confundir 0 com O nem 1 com l.
Algarismos com a mesma largura. Russo, japonês, coreano e chinês usam a fonte da Unreal, porque a Atkinson só tem latim.
Tamanhos em pontos do Slate (1 pt = 1,333 px em 1080p): 16,5, 21,5, 28,5 e 39.

| Papel | Cor | Uso |
|---|---|---|
| Placa | #EEF1F2 | fundo de painel |
| Peça | #FFFFFF | botão |
| Lateral | #D5DBDE com fio #9AA5AB | espessura da peça e da placa |
| Tinta | #20282D | texto, e o fundo da peça **selecionada** (só isso) |
| Tinta fraca | #4F5B63 | texto de apoio |
| Bloqueado | #DDE2E5 | peça afundada, com o motivo escrito |
| Alerta | #B3261E | falta e erro, sempre com ícone |
| Positivo | #2F6B2A | saldo acima de zero |
| Residencial, comercial, industrial, escritório | #5E9C45, #3F7FC1, #DE9A1E, #7F64BC | só a zona correspondente |

Peça: normal tem 5 px de espessura, com o ponteiro sobe para 7, apertada afunda para 2, selecionada fica escura com 9.
Foco de teclado e controle: contorno grosso escuro com folga clara em volta da peça.

## Defeitos

Achados na primeira volta e corrigidos na segunda.

**HUD**
1. "Zoneamento 6" saía da peça: bandeja mais larga.
2. A demanda não dizia o que era cada prédio: ícone da zona embaixo de cada um.
3. Doze ferramentas com o mesmo peso: cinco grupos com espaço entre eles.
4. Letra com 17 px na foto: subiu de 15 para 16,5 pt.
5. A fila de botões da direita não alinhava com a placa do tempo: mesma largura.

**Menu principal**
1. O rótulo de Configurações caía em cima da torre azul de Continuar: prédios do fundo do quarteirão mais baixos.
2. Azul demais na quadra acesa: as quatro cores de zona alternam.
3. Rótulo no meio do quarteirão tapava os prédios: foi para a borda da frente.
4. A versão tinha placa de botão sem ser botão: texto direto na rua.
5. Sair do jogo flutuava num quarteirão qualquer: canto, separado das outras.

**Orçamento**
1. Um vão de 440 px entre o nome da zona e o botão dela: a barra do imposto ocupa o caminho.
2. Barras do saldo com 150 px, sem comparação possível: usam a coluna toda.
3. A placa do alto perdia a felicidade e a demanda quando se abria: fica igual à do jogo.
4. Faixa vazia embaixo: linhas mais altas.
5. A cor da zona aparecia numa tarja e numa barra: só na barra.

## Conferência

Em 26/12/2026, nas fotos do jogo rodando em 3440 x 1440 (`Saved/QuadraTeste/3440x1440`).

1. **Borrada, o que aparece primeiro:** o caixa ("sem limite", ou o valor, em 39 pt) no canto de cima à esquerda, com o saldo do mês em verde embaixo. É o que decide se dá para construir.
2. **Segunda coisa:** a peça escura da ferramenta em uso. Nenhuma outra disputa: só ela, a velocidade e o mapa ligado são escuros.
3. **Sem o título:** um jogo de cidade. A demanda são quatro prédios que crescem, as zonas têm casa, loja, fábrica e torre como ícone, e o menu é um cruzamento de quarteirões.
4. **Qual jogo da pasta parece com este:** nenhum. A maquete de papel-pluma não está na tabela de peles.
5. **Caixas:** seis placas na HUD cheia (caixa, tempo, ferramentas, itens, legenda, escala) e o balão da ferramenta. Cada uma dá fundo liso ao texto sobre a cidade, e os quatro botões da direita ficam soltos, sem placa.
6. **Frase que podia virar número:** as linhas de texto do orçamento (empregos, classes, rodovia, mercadorias). Ficam porque só aparecem em tela cheia, a pedido.
7. **Botão e rótulo:** botão é branco e tem espessura embaixo; rótulo é texto direto na placa.
8. **Ultrawide:** as placas ficam nas pontas e a cidade no meio. O alerta fica no centro do alto (a 57% da largura), dentro dos 75% centrais.
9. **Depuração na tela:** nenhuma. A coordenada e os botões Info e Gráficos saíram; F3 e F10 continuam na tecla.
10. **Os 27 vícios:** o 26 fica com motivo (as opções do menu estão espalhadas, "ESPALHADO PORQUE" acima). O 1 foi tratado com cinco grupos na lista de doze ferramentas. Os outros não apareceram.
11. **Folha:** HUD 488 passaram, menu 12 passaram e 1 aviso (o espalhado), orçamento 190 passaram. Nenhuma falha e nada sem medir.
12. **Pior contraste da HUD:** 5,68 nas três cenas (o saldo verde na placa). É o mesmo na clara, na escura e na cheia, porque nenhum texto fica direto na cidade.
13. **1920 x 1080 em 100% e em 200%:** a cena `interface` percorre as telas e não acusa texto cortado nem peça por cima de peça. Em 200% a HUD troca para a forma pequena: ferramentas só com ícone e velocidade num botão.
14. **Texto mais longo:** cabe em português. Os outros nove idiomas são conferidos pela cena `idiomas`.
15. **Mouse, teclado e controle:** 20 telas com cada um, nenhum problema (`navegacao.json`). O teste mexe o ponteiro, aperta e solta de verdade pelo Slate. Controle físico não foi testado.
16. **Voltar:** o foco cai no item de onde saiu; se ele sumiu, no vizinho.
17. **Direcional segurado:** espera 0,4 s e anda a cada 0,11 s. Aperto no meio da animação vale na hora. Trocar para o mouse apaga o contorno, e tocar o direcional volta ao último item.
18. **Opções obrigatórias:** há tamanho da interface, informação na tela, mapas em azul e laranja, teclas, volume por grupo, idioma, inverter câmera e salvamento automático. Legenda e vibração não existem porque o jogo não tem fala nem vibração.

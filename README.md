# Quadra

City builder original feito na Unreal Engine 5.8, em C++. Prontos: a base (M0),
as estradas (M1), o zoneamento (M2) e a população e economia (M3); energia,
água e serviços chegam no M4. O plano inteiro fica em
[`docs/ROADMAP.md`](docs/ROADMAP.md).

## Preparar e abrir

```powershell
powershell -ExecutionPolicy Bypass -File .\preparar.ps1
```

Depois, `jogar.bat` abre direto no jogo. Para o editor, abra `Quadra.uproject`
e aperte Play.

## Controles

| Tecla | O que faz |
|---|---|
| W A S D ou setas, mouse na borda da tela | anda com a câmera |
| Q / E, ou botão do meio arrastando | gira |
| roda do mouse | zoom |
| 1 2 3 4 | ferramenta: selecionar, estrada, zona, demolir |
| botão esquerdo | estrada: clique e arraste, ou clique no começo e no fim (continua dali); demolir: clique ou segure e arraste |
| botão esquerdo (zona) | clique e arraste pinta um retângulo de células; um clique pinta uma célula |
| R | próximo tipo: rua ou avenida na estrada; residencial, comercial, industrial ou apagar na zona |
| C | alterna estrada reta e curva (curva: começo, ponto da curva, fim) |
| botão direito ou Esc | cancela a estrada pela metade; sem nada pela metade, volta para selecionar |
| espaço | pausa e volta |
| = e - (ou + e - do teclado numérico) | acelera e desacelera |
| B | orçamento: receita, imposto de cada zona (botões − e +), despesas e saldo |
| F3 | painel de números da simulação |
| ' (ou ~) | console |

As teclas ficam em `Data/controles.json`; a câmera em `Data/camera.json`; as
cores em `Data/visual.json`; tempo, mapa e dinheiro inicial em
`Data/geral.json`; tipos de estrada, custos e regras de encaixe em
`Data/estradas.json`; zonas em `Data/zonas.json`; tipos de prédio em
`Data/predios.json`; população, demanda, impostos e falência em
`Data/economia.json`. Mudou um JSON? No console, `quadra.RecarregarDados`.

## Comandos de console

| Comando | O que faz |
|---|---|
| `quadra.Dinheiro 5000` | põe (ou tira, se negativo) dinheiro |
| `quadra.Velocidade 4x` | muda a velocidade (`pausa`, `1x`, `2x`, `4x`) |
| `quadra.Estado` / `quadra.Estado arquivo` | mostra o estado da simulação; com `arquivo`, grava em `Saved/QuadraDebug` |
| `quadra.Overlay` | liga ou desliga o painel do F3 |
| `quadra.Salvar nome` / `quadra.Carregar nome` | salva e carrega em `Saved/SaveGames` |
| `quadra.RecarregarDados` | relê os JSON sem fechar o jogo |
| `quadra.Estrada -200 0 200 0 avenida` | constrói uma estrada (metros; `cx cy` no fim faz curva) pelas mesmas regras da ferramenta |
| `quadra.Demolir 0 0` | demole o trecho mais perto do ponto |
| `quadra.ValidarGrafo` | confere o grafo de estradas e lista qualquer problema |
| `quadra.DesenharGrafo` | desenha o grafo cru por cima (pontas em vermelho, cruzamentos em ciano) |
| `quadra.Zona residencial -200 -200 200 200` | pinta (ou `apagar`) as células com o centro no retângulo |
| `quadra.CrescerPredios 100 comercial` | força até 100 prédios em cada zona (ou só na zona dada) |
| `quadra.Cidadaos 500` | põe até 500 moradores de uma vez nas casas com vaga |
| `quadra.AvancarDias 30` | roda 30 dias de simulação na hora |
| `quadra.Imposto residencial 12` | muda o imposto de uma zona |

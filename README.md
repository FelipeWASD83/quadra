# Quadra

City builder original feito na Unreal Engine 5.8, em C++. Prontos: a base (M0),
as estradas (M1), o zoneamento (M2), a população e economia (M3) e energia,
água e serviços (M4), o trânsito (M5) e a progressão com mapas (M6); falta o
fechamento (M7: save completo, menus, configurações). O plano inteiro fica em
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
| 1 2 3 4 5 | ferramenta: selecionar, estrada, zona, demolir, serviços |
| botão esquerdo | estrada: clique e arraste, ou clique no começo e no fim (continua dali); demolir: clique ou segure e arraste |
| botão esquerdo (zona) | clique e arraste pinta um retângulo de células; um clique pinta uma célula |
| botão esquerdo (serviços) | constrói o prédio público na célula ao lado da rua (a prévia diz se dá) |
| R | próximo tipo: rua ou avenida na estrada; residencial, comercial, industrial ou apagar na zona; usina, estação de água, delegacia, bombeiros, posto de saúde ou coleta de lixo nos serviços |
| C | alterna estrada reta e curva (curva: começo, ponto da curva, fim) |
| botão direito ou Esc | cancela a estrada pela metade; sem nada pela metade, volta para selecionar |
| espaço | pausa e volta |
| = e - (ou + e - do teclado numérico) | acelera e desacelera |
| B | orçamento: receita, imposto de cada zona (botões − e +), despesas e saldo |
| M | troca o mapa no chão: valor do terreno, poluição, polícia, bombeiros, saúde, lixo, energia, água, trânsito, nenhum |
| F3 | painel de números da simulação |
| F10 | painel de gráficos |
| ' (ou ~) | console |

As teclas ficam em `Data/controles.json`; a câmera em `Data/camera.json`; as
cores em `Data/visual.json`; tempo, mapa e dinheiro inicial em
`Data/geral.json`; tipos de estrada, custos e regras de encaixe em
`Data/estradas.json`; zonas em `Data/zonas.json`; tipos de prédio em
`Data/predios.json`; população, demanda, impostos e falência em
`Data/economia.json`; usina, estação de água, consumo e prazos de abandono em
`Data/utilidades.json`; polícia, bombeiros, saúde e lixo em
`Data/servicos.json`; carros, viagens, cruzamentos e rotas em
`Data/trafego.json`; marcos de população em `Data/progressao.json`; poluição,
valor do terreno e níveis em `Data/valor_terreno.json`. Mudou um JSON? No console, `quadra.RecarregarDados`.

## Gráficos

F10 (ou o botão ao lado da data) abre o painel: modo de tela, qualidade,
suavização (TSR ou NVIDIA DLSS), resolução, geração de quadros, Reflex, VSync
e limite de fps. A escolha fica em `Saved/QuadraGraficos.json`; o padrão de
quem abre pela primeira vez está em `Data/graficos.json`.

DLSS, geração de quadros e Reflex usam os plugins oficiais da NVIDIA, que não
estão no repositório (licença da NVIDIA e 1 GB). Para ter:

1. Baixe o **DLSS 4.5 Plugin for Unreal Engine 5.8** em
   [developer.nvidia.com/rtx/dlss](https://developer.nvidia.com/rtx/dlss).
2. Do zip, copie `DLSS`, `StreamlineCore`, `StreamlineDLSSG`,
   `StreamlineNGXCommon` e `StreamlineReflex` (pasta `Plugins/` do zip) para
   `Plugins/` aqui.
3. Rode o `preparar.ps1` de novo.

Sem os plugins o jogo compila e roda igual, só com TSR. Na placa sem suporte,
a opção aparece travada com o motivo: DLSS precisa de RTX; geração de quadros,
de RTX 40 (2x) ou RTX 50 (até 6x e dinâmica) e do agendamento de GPU acelerado
por hardware ligado no Windows.

## Comandos de console

| Comando | O que faz |
|---|---|
| `quadra.Dinheiro 5000` | põe (ou tira, se negativo) dinheiro |
| `quadra.Velocidade 4x` | muda a velocidade (`pausa`, `1x`, `2x`, `4x`) |
| `quadra.Estado` / `quadra.Estado arquivo` | mostra o estado da simulação; com `arquivo`, grava em `Saved/QuadraDebug` |
| `quadra.Overlay` / `quadra.Overlay valor` | sem nada (ou 0/1) liga o painel do F3; com um mapa (`valor`, `poluicao`, `policia`, `bombeiro`, `saude`, `lixo`, `energia`, `agua`, `trafego`, `nenhum`) pinta o chão |
| `quadra.Populacao` / `quadra.Populacao 2000` | mostra os marcos; com número, conta como se a cidade já tivesse chegado lá (libera o que vem até ali) |
| `quadra.Salvar nome` / `quadra.Carregar nome` | salva e carrega em `Saved/SaveGames` |
| `quadra.RecarregarDados` | relê os JSON sem fechar o jogo |
| `quadra.Estrada -200 0 200 0 avenida` | constrói uma estrada (metros; `cx cy` no fim faz curva) pelas mesmas regras da ferramenta |
| `quadra.Demolir 0 0` | demole o prédio público no ponto ou, se não houver, o trecho mais perto |
| `quadra.ValidarGrafo` | confere o grafo de estradas e lista qualquer problema |
| `quadra.DesenharGrafo` | desenha o grafo cru por cima (pontas em vermelho, cruzamentos em ciano) |
| `quadra.Zona residencial -200 -200 200 200` | pinta (ou `apagar`) as células com o centro no retângulo |
| `quadra.CrescerPredios 100 comercial` | força até 100 prédios em cada zona (ou só na zona dada) |
| `quadra.Cidadaos 500` | põe até 500 moradores de uma vez nas casas com vaga |
| `quadra.AvancarDias 30` | roda 30 dias de simulação na hora |
| `quadra.Imposto residencial 12` | muda o imposto de uma zona |
| `quadra.Servico usina -200 6` | constrói um prédio público (`usina`, `estacao_agua`, `delegacia`, `bombeiros`, `posto_saude`, `coleta_lixo`) numa célula ao lado da rua |
| `quadra.Veiculos 500` | solta 500 carros de teste entre pontos sorteados da malha (não contam para a economia) |
| `quadra.Rota -150 -160 150 160` | calcula a rota entre dois pontos com o trânsito de agora e desenha por 10 s |
| `quadra.Graficos` / `quadra.Graficos suavizacao` | mostra o que está aplicado; com uma opção, passa para o próximo valor (`-` no fim volta) |
| `quadra.Cobertura` / `quadra.Cobertura energia` | capacidade, uso e prédios atendidos de cada serviço, redes de estrada e abandonados |

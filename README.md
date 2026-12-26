# Quadra

City builder original feito na Unreal Engine 5.8, em C++. Prontos: a base, as
estradas, o zoneamento, a população e economia, energia, água e serviços, o
trânsito, a progressão com mapas, o save da cidade inteira com menus e
configurações, a localização em dez idiomas com a interface por menus (M6) e
o terreno com morros, rios, lagos, pontes e mapas de recurso (M7), e os
terrenos compráveis com indústria extrativa e comércio pela rodovia de fora
(M8), e a política com felicidade, aprovação, governo, revolta e exército
(M9), o transporte externo com migração (M10) e o visual e o áudio gerados
por código (M11): dia e noite, clima, prédios por gramática de formas,
árvores, carros e pedestres animados, ambiente em camadas e música composta
pelo próprio jogo, e os ajustes da barra e do atalho (M12), e as estradas 2
(M13): mão única, avenida larga, rodovia com rampa, calçadão, sinal, pare,
rotatória, faixa de pedestres, pedestres de verdade, veículos de serviço e o
bairro inteiro de uma vez, e as classes e níveis (M14): baixa, média e alta
morando onde o lugar as atrai, escritório, prédios do nível 1 ao 5 com lote
maior, mapas de classe, nível e ruído, e o desbloqueio por marco, prédio e
governo. Depois vieram comércio e serviços (M15), ônibus (M16), educação
(M17) e prédios públicos que liberam (prefeitura, banco com empréstimos,
quartel, tribunal), pedágio e condomínio (M18). Falta o fechamento (M19). O plano inteiro fica em
[`docs/ROADMAP.md`](docs/ROADMAP.md).

Idiomas: português do Brasil, inglês, espanhol, francês, alemão, italiano,
japonês, coreano, chinês simplificado e russo. As traduções foram feitas por
IA e não foram revisadas por falantes nativos.

## Preparar e abrir

```powershell
powershell -ExecutionPolicy Bypass -File .\preparar.ps1
```

Depois, `jogar.bat` abre o jogo no menu principal (cidade nova, carregar,
configurações, sair). Para o editor, abra `Quadra.uproject` e aperte Play.

## Controles

| Tecla | O que faz |
|---|---|
| W A S D ou setas, mouse na borda da tela | anda com a câmera |
| Q / E, ou botão do meio arrastando na horizontal | gira |
| Page Up / Page Down, ou botão do meio arrastando na vertical | inclina |
| roda do mouse | zoom |
| barra de baixo | Selecionar, Demolir e as categorias (Estradas, Trânsito, Bairro, Zoneamento, Utilidades, Transporte externo, Terrenos, Serviços), cada uma com o submenu dos tipos |
| 1 a 9 e 0 | os botões da barra, na ordem da tela (o número aparece no canto de cada botão); numa categoria, pega o último tipo usado nela e abre o submenu. Clicar na categoria faz o mesmo; clicar na categoria aberta fecha o submenu |
| botão esquerdo | estrada: clique e arraste, ou clique no começo e no fim (continua dali); demolir: clique ou segure e arraste |
| botão esquerdo (zona) | clique e arraste pinta um retângulo de células; um clique pinta uma célula |
| botão esquerdo (serviços) | constrói o prédio público na célula ao lado da rua (a prévia diz se dá) |
| R | próximo tipo: rua ou avenida na estrada; residencial, comercial, industrial ou apagar na zona; usina, estação de água, delegacia, bombeiros, posto de saúde ou coleta de lixo nos serviços |
| C | alterna estrada reta e curva (curva: começo, ponto da curva, fim) |
| botão direito | cancela a estrada pela metade; sem nada pela metade, volta para selecionar |
| Esc | cancela o que estiver pela metade, depois volta para selecionar, fecha o painel de gráficos e, sem mais nada, abre a pausa (salvar, carregar, configurações, menu principal, sair); nos menus, volta |
| espaço | pausa e volta |
| = e - (ou + e - do teclado numérico) | acelera e desacelera (pausa, 1x, 2x, 4x, 10x, 20x, 50x) |
| B | orçamento: receita, imposto de cada zona (botões − e +), despesas e saldo |
| M | troca o mapa no chão (o botão Mapas abre a lista para escolher direto): valor do terreno, poluição, polícia, bombeiros, saúde, lixo, energia, água, felicidade, aprovação, terrenos, fertilidade, madeira, minério, petróleo, água subterrânea, trânsito, nenhum |
| F3 | painel de números da simulação |
| F10 | painel de gráficos |
| F9 | foto em path tracing (Ultra): pausa, junta a luz por uns segundos e grava a cidade sem a interface em `Saved/Fotos` |
| ' (ou ~) | console |

Tudo que tem tecla tem botão na tela, com a tecla escrita ao lado: as
ferramentas numa bandeja à esquerda; Orçamento, Mapas, Foto (F9) e Menu (Esc)
embaixo da data. O F3 (números da simulação) e o F10 (gráficos) ficam só na
tecla; os gráficos também estão no Menu, Configurações, Vídeo.

**Controle:** o direcional anda pelos botões, A confirma, B volta. Sobre a
cidade os analógicos mexem a câmera, e o selo de cada botão troca sozinho para
o do controle. No teclado, Tab leva o foco para a interface e as setas andam
por ela.

Em Configurações, Jogo dá para mudar o tamanho da interface, a informação na
tela (completa, mínima, nenhuma) e a cor dos mapas (azul e laranja, para quem
não separa verde de vermelho). Nas velocidades altas a cidade grande pode não caber no quadro:
a simulação usa até 6 ms por quadro (`orcamento_ms_por_quadro` no
`Data/geral.json`) e, passando disso, o tempo do jogo anda mais devagar que o
pedido em vez de derrubar o fps; o botão mostra a velocidade de verdade
("50x (real 18x)").

Atalho no Menu Iniciar: "Quadra" (abre pelo `jogar.bat`). O Quadra fica fora
da regra do botão de atualizar enquanto rodar pelo editor, sem build
empacotado (`CLAUDE.md`).

O menu principal é uma maquete feita no Blender por código
(`Ferramentas\render_menu_models.py`): cada opção é um quarteirão. O
`preparar.ps1` já roda quando falta imagem; sem o Blender o fundo fica liso.

Teclas, volume e velocidade da câmera se trocam pelo menu (Esc, Configurações)
e ficam em `Saved/QuadraConfiguracoes.json`; o padrão de quem abre pela
primeira vez fica em `Data/controles.json` e `Data/configuracoes.json`. A
câmera em `Data/camera.json`; as
cores em `Data/visual.json`; tempo, mapa e dinheiro inicial em
`Data/geral.json`; tipos de estrada, custos e regras de encaixe em
`Data/estradas.json`; zonas em `Data/zonas.json`; tipos de prédio em
`Data/predios.json`; população, demanda, impostos e falência em
`Data/economia.json`; usina, estação de água, consumo e prazos de abandono em
`Data/utilidades.json`; polícia, bombeiros, saúde e lixo em
`Data/servicos.json`; carros, viagens, cruzamentos e rotas em
`Data/trafego.json`; marcos de população em `Data/progressao.json`; poluição,
valor do terreno e níveis em `Data/valor_terreno.json`; relevo, rios, lagos e
recursos do mapa em `Data/terreno.json` (rampa e pontes no `estradas.json`,
inclinação máxima das zonas no `zonas.json`); terrenos, perfis e preço em
`Data/terrenos.json`; recursos, extrativas, insumo e rodovia de fora em
`Data/comercio.json`; governos, políticas, exército, revolta e impostos novos
em `Data/politica.json`; os tempos (chuva, neve, neblina, tempestade), quanto
cada um dura e o peso de cada mês em `Data/clima.json`; as camadas do som
ambiente em `Data/audio.json`; as faixas de música e as playlists em
`Data/musica.json`; as vagas para trocar um asset gerado por um de fora em
`Data/assets.json`. No `visual.json` também ficam o dia e a noite, os
estilos e as cores dos prédios (`formas`), as espécies de árvore, os tipos de
veículo, os pedestres e o desenho do clima. Mudou um JSON? No console,
`quadra.RecarregarDados`.

## Gráficos

F10 (ou a aba Vídeo das configurações) abre o
painel: modo de tela, resolução da tela, qualidade, desfoque de movimento,
suavização (TSR ou NVIDIA DLSS), escala de renderização, geração de quadros,
Reflex, luz indireta, reflexos com ray tracing (Ultra), VSync e limite de fps. A escolha fica em `Saved/QuadraGraficos.json`; o padrão de
quem abre pela primeira vez está em `Data/graficos.json`.

**Ultra** (rotulado assim de propósito: fica fora da meta de 60 fps) liga os
reflexos do Lumen por ray tracing de hardware; aparecem no vidro das janelas
e no chão molhado. O F9 tira uma foto em path tracing com denoiser (o
OpenImageDenoise que vem com a engine), sempre com o jogo pausado; as
amostras por pixel ficam no `graficos.json` (`foto_amostras`). Os dois
precisam de placa com ray tracing (RTX ou equivalente); sem ela, a opção
aparece travada com o motivo.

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
| `quadra.Velocidade 4x` | muda a velocidade (`pausa`, `1x`, `2x`, `4x`, `10x`, `20x`, `50x`) |
| `quadra.Estado` / `quadra.Estado arquivo` | mostra o estado da simulação; com `arquivo`, grava em `Saved/QuadraDebug` |
| `quadra.Overlay` / `quadra.Overlay valor` | sem nada (ou 0/1) liga o painel do F3; com um mapa (`valor`, `poluicao`, `policia`, `bombeiro`, `saude`, `lixo`, `energia`, `agua`, `trafego`, `nenhum`) pinta o chão |
| `quadra.Populacao` / `quadra.Populacao 2000` | mostra os marcos; com número, conta como se a cidade já tivesse chegado lá (libera o que vem até ali) |
| `quadra.Salvar nome` / `quadra.Carregar nome` | salva e carrega em `Saved/SaveGames` (o mesmo que o menu faz) |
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
| `quadra.Pedestres 300` | solta 300 grupos de pedestres de teste e mostra quantos andam, chegaram e atravessaram |
| `quadra.Sentido 100 0` | inverte o sentido da rua de mão única perto do ponto |
| `quadra.Controle 0 0 sinal` | troca o controle do cruzamento perto (`auto`, `nenhum`, `sinal`, `pare`, `preferencia`, `rotatoria_p`, `rotatoria_m`, `rotatoria_g`) |
| `quadra.Sinal 0 0 90 0.6` | fixa o ciclo (s) e a parte do verde da primeira fase do sinal perto; `0 0` volta ao automático |
| `quadra.Faixa 80 0` | põe ou tira a faixa de pedestres no ponto (perto do cruzamento, vai no braço) |
| `quadra.Faixas 80 0` | mostra o trecho perto (sentido, faixas, faixas de pedestres) e o cruzamento perto (controle, braços, tempo do sinal) |
| `quadra.Bairro 300 -300 700 300 organico 80 1` | constrói um bairro inteiro (`grade`, `quarteiroes_longos`, `radial`, `organico`, `sem_saida`), com quarteirão em metros e zonear junto (1) |
| `quadra.DesfazerBairro` | desfaz o último bairro e devolve o dinheiro, se nada foi construído nele |
| `quadra.Classe 0 40` / `quadra.Classe 0 40 alta` | sem classe, mostra a nota de cada classe e o ruído no ponto; com classe, troca a classe da casa ali |
| `quadra.SubirNivel 0 40` | sobe agora o prédio no ponto, juntando os lotes do lado se o nível de cima for maior |
| `quadra.Predio 0 40 arranha_ceu` | põe um prédio do tipo escolhido (id do `predios.json`) na zona dele, para ver os estilos |
| `quadra.Comercio 0 -6` / `quadra.Comercio shopping` | o peso de cada tipo de comércio na célula comercial perto do ponto, ou o resumo de um tipo (clientes, avenida, quantos há) |
| `quadra.Alcance -200 166` / `quadra.Alcance` | quantos prédios o prédio público perto do ponto (ou de índice dado) alcança pela rede e atende; sem nada, o caminho do lixo de ontem |
| `quadra.Educacao` / `quadra.Educacao 0 40` / `quadra.Educacao 0 40 1 0 30` | resumo da educação; a idade e o estudo da casa no ponto; ou põe 30 pessoas da faixa 1 (6 a 14) sem estudo nela |
| `quadra.EscolaPrivada 0 40 2` / `quadra.EscolaPrivada 0 40 desapropriar` | abre uma escola particular da etapa perto do ponto, ou desapropria a particular perto |
| `quadra.AnosDeMatricula 10` | passa dez anos de vida só na educação (nascer, envelhecer, estudar, formar) |
| `quadra.Ponto -160 6` | põe um ponto de ônibus na calçada perto (num ponto que já existe, tira) |
| `quadra.Linha -160 6 160 6 3` | cria a linha pelos pontos perto de cada par, na ordem; o último número sozinho é quantos ônibus |
| `quadra.Onibus 0 5` / `quadra.Linhas` | muda quantos ônibus a linha tem (0 apaga); lista pontos, linhas e como as viagens foram |
| `quadra.Liberar zona:escritorio` | libera à mão uma zona, estrada (`estrada:avenida`), prédio público (`predio:aeroporto`) ou política (`politica:propaganda`) |
| `quadra.Rota -150 -160 150 160` | calcula a rota entre dois pontos com o trânsito de agora e desenha por 10 s |
| `quadra.Graficos` / `quadra.Graficos suavizacao` | mostra o que está aplicado; com uma opção, passa para o próximo valor (`-` no fim volta) |
| `quadra.Cobertura` / `quadra.Cobertura energia` | capacidade, uso e prédios atendidos de cada serviço, redes de estrada e abandonados |
| `quadra.Hora 22` / `quadra.Hora` | para a luz na hora dada (só o visual; a simulação segue); sem número, volta a seguir o relógio |
| `quadra.Clima chuva` / `quadra.Clima` | troca o tempo agora (`limpo`, `nublado`, `chuva`, `tempestade`, `neblina`, `neve`), com a mistura de sempre; sem nada, mostra o tempo de agora |
| `quadra.Arvores 0` / `quadra.Arvores 1` | esconde ou mostra as árvores (para medir o custo); sem nada, conta |

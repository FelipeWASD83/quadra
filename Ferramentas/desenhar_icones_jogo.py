"""Ícones da barra de construção do Quadra, desenhados por código (Pillow).

Cada ícone é traço branco sobre fundo transparente; o jogo tinge com a cor da
tinta da prancheta ou com o azul de ação. Desenha em 4x e reduz, para a borda
sair lisa. Saída: Content/Quadra/Icones/<id>.png (96 x 96), gerado pelo
preparar.ps1 e fora do git.
    python Ferramentas\\desenhar_icones_jogo.py
"""
import math
import os

from PIL import Image, ImageDraw

LADO = 96
ESCALA = 4
G = LADO * ESCALA          # tela de desenho
T = 6 * ESCALA             # traço (6 px no ícone final de 96, 2 px quando mostrado a 32)
BRANCO = (255, 255, 255, 255)


def tela():
    img = Image.new("RGBA", (G, G), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def p(x, y):
    """Coordenadas em 0..96 viram pixels da tela grande."""
    return (x * ESCALA, y * ESCALA)


def linha(d, pontos, largura=T):
    d.line([p(*q) for q in pontos], fill=BRANCO, width=largura, joint="curve")
    for q in (pontos[0], pontos[-1]):
        x, y = p(*q)
        r = largura / 2
        d.ellipse((x - r, y - r, x + r, y + r), fill=BRANCO)


def caixa(d, x0, y0, x1, y1, largura=T):
    d.rectangle((*p(x0, y0), *p(x1, y1)), outline=BRANCO, width=largura)


def cheio(d, pontos):
    d.polygon([p(*q) for q in pontos], fill=BRANCO)


def circulo(d, cx, cy, r, largura=T, preenchido=False):
    box = (*p(cx - r, cy - r), *p(cx + r, cy + r))
    if preenchido:
        d.ellipse(box, fill=BRANCO)
    else:
        d.ellipse(box, outline=BRANCO, width=largura)


def arco(d, cx, cy, r, inicio, fim, largura=T):
    d.arc((*p(cx - r, cy - r), *p(cx + r, cy + r)), inicio, fim, fill=BRANCO, width=largura)


def tracejado(d, a, b, partes=4):
    for i in range(partes):
        t0 = i / partes + 0.05
        t1 = (i + 0.5) / partes
        linha(d, [(a[0] + (b[0] - a[0]) * t0, a[1] + (b[1] - a[1]) * t0), (a[0] + (b[0] - a[0]) * t1, a[1] + (b[1] - a[1]) * t1)], T * 2 // 3)


# ---------------------------------------------------------------- ícones

def selecionar(d):
    cheio(d, [(30, 16), (30, 74), (44, 61), (54, 82), (63, 78), (53, 57), (72, 57)])


def demolir(d):
    # lixeira com tampa e alça
    linha(d, [(22, 28), (74, 28)])
    linha(d, [(40, 28), (42, 18), (54, 18), (56, 28)])
    linha(d, [(28, 30), (32, 80), (64, 80), (68, 30)])
    linha(d, [(42, 40), (42, 70)])
    linha(d, [(54, 40), (54, 70)])


def estradas(d):
    linha(d, [(18, 84), (38, 12)])
    linha(d, [(78, 84), (58, 12)])
    tracejado(d, (48, 84), (48, 12), 4)


def rua(d):
    linha(d, [(30, 84), (30, 12)])
    linha(d, [(66, 84), (66, 12)])
    tracejado(d, (48, 84), (48, 12), 4)


def avenida(d):
    linha(d, [(14, 84), (14, 12)])
    linha(d, [(82, 84), (82, 12)])
    linha(d, [(45, 84), (45, 12)], T // 2)
    linha(d, [(51, 84), (51, 12)], T // 2)
    tracejado(d, (30, 84), (30, 12), 4)
    tracejado(d, (66, 84), (66, 12), 4)


def curva(d):
    arco(d, 84, 84, 62, 180, 270)
    arco(d, 84, 84, 30, 180, 270)
    for ang in (200, 225, 250):
        a = math.radians(ang)
        x0, y0 = 84 + 44 * math.cos(a), 84 + 44 * math.sin(a)
        x1, y1 = 84 + 48 * math.cos(a), 84 + 48 * math.sin(a)
        linha(d, [(x0, y0), (x1, y1)], T * 2 // 3)


def zoneamento(d):
    for x, y in ((16, 16), (52, 16), (16, 52), (52, 52)):
        caixa(d, x, y, x + 28, y + 28)
    cheio(d, [(55, 55), (77, 55), (77, 77), (55, 77)])


def residencial(d):
    linha(d, [(14, 46), (48, 16), (82, 46)])
    linha(d, [(24, 40), (24, 82), (72, 82), (72, 40)])
    caixa(d, 40, 56, 56, 82)


def comercial(d):
    linha(d, [(16, 34), (80, 34)])
    for i in range(4):
        x = 16 + i * 16
        arco(d, x + 8, 34, 8, 0, 180)
    linha(d, [(22, 44), (22, 82), (74, 82), (74, 44)])
    caixa(d, 32, 54, 50, 82)
    caixa(d, 58, 54, 68, 66)
    linha(d, [(16, 34), (24, 14), (72, 14), (80, 34)])


def residencial_baixo(d):
    # Duas casinhas térreas lado a lado: baixa densidade.
    for ox in (0, 40):
        linha(d, [(10 + ox, 58), (28 + ox, 42), (46 + ox, 58)])
        linha(d, [(16 + ox, 54), (16 + ox, 82), (40 + ox, 82), (40 + ox, 54)])
    linha(d, [(8, 82), (88, 82)])


def residencial_alto(d):
    # Prédio alto de apartamentos com telhado de duas águas: alta densidade.
    linha(d, [(26, 26), (48, 10), (70, 26)])
    caixa(d, 30, 24, 66, 84)
    for y in (34, 48, 62):
        for x in (38, 52):
            cheio(d, [(x, y), (x + 6, y), (x + 6, y + 6), (x, y + 6)])


def comercial_baixo(d):
    # Lojinha térrea com toldo baixo.
    linha(d, [(14, 48), (82, 48)])
    for i in range(4):
        arco(d, 22 + i * 17, 48, 8, 0, 180)
    linha(d, [(20, 56), (20, 82), (76, 82), (76, 56)])
    caixa(d, 30, 64, 46, 82)
    caixa(d, 56, 64, 68, 74)


def comercial_alto(d):
    # Torre comercial com toldo na base.
    caixa(d, 30, 10, 66, 60)
    for y in (20, 34, 48):
        linha(d, [(38, y), (58, y)])
    linha(d, [(18, 64), (78, 64)])
    for i in range(3):
        arco(d, 28 + i * 20, 64, 9, 0, 180)
    linha(d, [(24, 72), (24, 86), (72, 86), (72, 72)])


def converter(d):
    # Duas setas em círculo sobre um trecho de rua: trocar o tipo no lugar.
    linha(d, [(10, 84), (86, 84)])
    tracejado(d, (14, 74), (82, 74), 4)
    arco(d, 48, 38, 24, 200, 340)
    arco(d, 48, 38, 24, 20, 160)
    cheio(d, [(70, 22), (80, 34), (66, 36)])
    cheio(d, [(26, 54), (16, 42), (30, 40)])


def distrito(d):
    # Mapa com duas áreas tracejadas e um marcador: um pedaço da cidade com regras próprias.
    tracejado(d, (12, 14), (84, 14), 5)
    tracejado(d, (84, 14), (84, 82), 5)
    tracejado(d, (84, 82), (12, 82), 5)
    tracejado(d, (12, 82), (12, 14), 5)
    linha(d, [(48, 14), (48, 82)])
    circulo(d, 30, 40, 8)
    linha(d, [(30, 48), (30, 64)])
    caixa(d, 58, 50, 74, 66)


def escritorio(d):
    # Torre de escritórios com a grade de janelas e a porta de vidro (M14).
    linha(d, [(28, 84), (28, 14), (68, 14), (68, 84)])
    linha(d, [(14, 84), (82, 84)])
    for y in (26, 40, 54):
        for x in (36, 52):
            caixa(d, x, y, x + 8, y + 8, T // 2)
    caixa(d, 42, 68, 54, 84, T // 2)


def industrial(d):
    linha(d, [(12, 82), (12, 44), (32, 30), (32, 44), (52, 30), (52, 44), (72, 30), (72, 82), (12, 82)])
    linha(d, [(72, 82), (84, 82), (84, 18), (74, 18), (74, 30)])
    for x in (22, 42, 62):
        caixa(d, x - 4, 58, x + 4, 68, T // 2)


def apagar_zona(d):
    caixa(d, 14, 14, 58, 58)
    linha(d, [(52, 80), (80, 52)])
    linha(d, [(58, 86), (86, 58)])
    linha(d, [(52, 80), (58, 86)])
    linha(d, [(80, 52), (86, 58)])
    linha(d, [(66, 66), (72, 72)])


def raio(d, ox=0, oy=0, s=1.0):
    pts = [(54, 10), (24, 54), (46, 54), (38, 88), (72, 40), (50, 40), (58, 10)]
    cheio(d, [(ox + x * s, oy + y * s) for x, y in pts])


def gota(d, cx, cy, r, preenchida=True):
    topo = (cx, cy - r * 1.9)
    pts = [topo]
    for i in range(0, 181, 10):
        a = math.radians(i)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    pts.append(topo)
    if preenchida:
        cheio(d, pts[1:] + [(cx - r, cy)])
        cheio(d, [topo, (cx + r * 0.96, cy - r * 0.3), (cx - r * 0.96, cy - r * 0.3)])
        circulo(d, cx, cy, r, preenchido=True)
    else:
        linha(d, pts)


def utilidades(d):
    raio(d, -12, 4, 0.75)
    gota(d, 68, 62, 15)


def usina(d):
    raio(d)


def estacao_agua(d):
    gota(d, 48, 60, 26)


def servicos(d):
    # prédio com bandeira: serviço público
    linha(d, [(18, 82), (78, 82)])
    caixa(d, 26, 44, 70, 82)
    linha(d, [(20, 44), (48, 26), (76, 44)])
    linha(d, [(48, 26), (48, 8)])
    cheio(d, [(48, 8), (66, 13), (48, 18)])
    for x in (36, 48, 60):
        linha(d, [(x, 54), (x, 74)], T * 2 // 3)


def delegacia(d):
    # distintivo
    pts = []
    for i in range(10):
        a = math.radians(-90 + i * 36)
        r = 36 if i % 2 == 0 else 16
        pts.append((48 + r * math.cos(a), 52 + r * math.sin(a)))
    linha(d, pts + [pts[0]])


def bombeiros(d):
    pts = [(48, 10), (60, 34), (66, 26), (76, 50), (74, 70), (62, 84), (34, 84), (22, 70), (20, 50), (30, 32), (36, 42)]
    linha(d, pts + [pts[0]])
    linha(d, [(48, 84), (40, 70), (44, 56), (52, 62), (56, 74), (48, 84)], T * 2 // 3)


def posto_saude(d):
    cheio(d, [(38, 14), (58, 14), (58, 38), (82, 38), (82, 58), (58, 58), (58, 82), (38, 82), (38, 58), (14, 58), (14, 38), (38, 38)])


def coleta_lixo(d):
    # caminhão de lixo de lado
    linha(d, [(10, 70), (10, 34), (56, 34), (56, 70)])
    linha(d, [(56, 46), (74, 46), (86, 58), (86, 70), (10, 70)])
    circulo(d, 26, 74, 8)
    circulo(d, 70, 74, 8)
    for x in (22, 34, 46):
        linha(d, [(x, 42), (x, 62)], T // 2)


def transporte(d):
    # seta saindo de uma caixa: o que vai e vem de fora
    caixa(d, 14, 34, 54, 80)
    linha(d, [(40, 48), (84, 48)])
    linha(d, [(70, 34), (84, 48), (70, 62)])


def heliporto(d):
    circulo(d, 48, 48, 34)
    linha(d, [(34, 30), (34, 66)])
    linha(d, [(62, 30), (62, 66)])
    linha(d, [(34, 48), (62, 48)])


def estacao_trem(d):
    # frente de locomotiva sobre trilhos
    caixa(d, 26, 16, 70, 66)
    caixa(d, 34, 24, 62, 42, T * 2 // 3)
    circulo(d, 36, 54, 4, preenchido=True)
    circulo(d, 60, 54, 4, preenchido=True)
    linha(d, [(30, 66), (18, 86)])
    linha(d, [(66, 66), (78, 86)])
    linha(d, [(24, 78), (72, 78)], T * 2 // 3)


def porto(d):
    # âncora
    circulo(d, 48, 16, 7)
    linha(d, [(48, 23), (48, 82)])
    linha(d, [(32, 34), (64, 34)])
    arco(d, 48, 56, 28, 0, 180)
    linha(d, [(20, 56), (14, 48)])
    linha(d, [(76, 56), (82, 48)])


def aeroporto(d):
    # avião visto de cima
    linha(d, [(48, 10), (48, 86)])
    cheio(d, [(48, 34), (12, 56), (12, 62), (48, 50), (84, 62), (84, 56)])
    cheio(d, [(48, 72), (34, 84), (34, 88), (48, 82), (62, 88), (62, 84)])


def terrenos(d):
    # mapa dobrado em três painéis
    linha(d, [(12, 22), (36, 12), (60, 22), (84, 12), (84, 74), (60, 84), (36, 74), (12, 84), (12, 22)])
    linha(d, [(36, 12), (36, 74)], T * 2 // 3)
    linha(d, [(60, 22), (60, 84)], T * 2 // 3)


def comprar_terreno(d):
    # lote cercado com estaca e bandeira
    tracejado(d, (14, 80), (82, 80))
    tracejado(d, (14, 40), (14, 80))
    tracejado(d, (82, 40), (82, 80))
    tracejado(d, (14, 40), (82, 40))
    linha(d, [(48, 66), (48, 12)])
    cheio(d, [(48, 12), (72, 19), (48, 26)])


# ---------------------------------------------------------------- M13: vias, trânsito e bairro

def seta(d, x, y0, y1, largura=T):
    """Seta vertical de y0 para y1 (y1 é a ponta)."""
    linha(d, [(x, y0), (x, y1)], largura)
    s = 1 if y1 > y0 else -1
    cheio(d, [(x - 9, y1 - s * 10), (x + 9, y1 - s * 10), (x, y1 + s * 4)])


def rua_mao_unica(d):
    linha(d, [(26, 84), (26, 12)])
    linha(d, [(70, 84), (70, 12)])
    seta(d, 48, 76, 22)


def avenida_larga(d):
    linha(d, [(10, 84), (10, 12)])
    linha(d, [(86, 84), (86, 12)])
    caixa(d, 42, 12, 54, 84, T // 2)
    tracejado(d, (26, 84), (26, 12), 4)
    tracejado(d, (70, 84), (70, 12), 4)


def rodovia_urbana(d):
    linha(d, [(8, 84), (8, 12)])
    linha(d, [(88, 84), (88, 12)])
    linha(d, [(42, 84), (42, 12)], T // 2)
    linha(d, [(54, 84), (54, 12)], T // 2)
    seta(d, 25, 76, 26, T // 2)
    seta(d, 71, 20, 70, T // 2)


def rampa(d):
    linha(d, [(22, 84), (22, 12)])
    linha(d, [(40, 84), (40, 12)])
    arco(d, 84, 84, 44, 180, 270)
    arco(d, 84, 84, 26, 180, 270)


def via_servico(d):
    linha(d, [(34, 84), (34, 12)])
    linha(d, [(62, 84), (62, 12)])
    # chave de boca no meio
    circulo(d, 48, 36, 8)
    linha(d, [(48, 44), (48, 70)])


def calcadao(d):
    linha(d, [(24, 84), (24, 12)])
    linha(d, [(72, 84), (72, 12)])
    # pessoa andando
    circulo(d, 48, 28, 6, preenchido=True)
    linha(d, [(48, 36), (48, 58)])
    linha(d, [(48, 58), (40, 76)])
    linha(d, [(48, 58), (56, 76)])
    linha(d, [(40, 46), (56, 46)])


def transito(d):
    # semáforo
    caixa(d, 34, 10, 62, 74)
    circulo(d, 48, 24, 7, preenchido=True)
    circulo(d, 48, 42, 7)
    circulo(d, 48, 60, 7)
    linha(d, [(48, 74), (48, 88)])


def sentido(d):
    seta(d, 34, 80, 18)
    seta(d, 62, 18, 80)


def faixa_pedestre(d):
    for x in (18, 34, 50, 66, 82):
        cheio(d, [(x - 5, 20), (x + 5, 20), (x + 5, 76), (x - 5, 76)])


def sinal(d):
    transito(d)


def pare(d):
    pontos = []
    for i in range(8):
        a = math.radians(22.5 + 45 * i)
        pontos.append((48 + 34 * math.cos(a), 48 + 34 * math.sin(a)))
    linha(d, pontos + [pontos[0]])
    linha(d, [(36, 48), (60, 48)])


def preferencia(d):
    linha(d, [(14, 18), (82, 18), (48, 80), (14, 18)])
    linha(d, [(32, 30), (64, 30), (48, 58), (32, 30)], T // 2)


def rotatoria(d):
    circulo(d, 48, 48, 30)
    circulo(d, 48, 48, 12, preenchido=True)
    for ang in (0, 90, 180, 270):
        a = math.radians(ang)
        linha(d, [(48 + 30 * math.cos(a), 48 + 30 * math.sin(a)), (48 + 46 * math.cos(a), 48 + 46 * math.sin(a))])


def rotatoria_p(d):
    circulo(d, 48, 48, 22)
    circulo(d, 48, 48, 6, preenchido=True)
    for ang in (0, 90, 180, 270):
        a = math.radians(ang)
        linha(d, [(48 + 22 * math.cos(a), 48 + 22 * math.sin(a)), (48 + 44 * math.cos(a), 48 + 44 * math.sin(a))])


def rotatoria_g(d):
    circulo(d, 48, 48, 36)
    circulo(d, 48, 48, 20, preenchido=True)
    for ang in (0, 90, 180, 270):
        a = math.radians(ang)
        linha(d, [(48 + 36 * math.cos(a), 48 + 36 * math.sin(a)), (48 + 46 * math.cos(a), 48 + 46 * math.sin(a))])


def sem_controle(d):
    linha(d, [(48, 10), (48, 86)])
    linha(d, [(10, 48), (86, 48)])
    circulo(d, 48, 48, 14)


def controle_auto(d):
    linha(d, [(48, 10), (48, 86)])
    linha(d, [(10, 48), (86, 48)])
    # faísca de "automático"
    cheio(d, [(66, 14), (58, 32), (68, 32), (60, 50), (80, 26), (70, 26), (78, 14)])


def bairro(d):
    for x in (14, 48, 82):
        linha(d, [(x, 12), (x, 84)])
    for y in (12, 48, 84):
        linha(d, [(14, y), (82, y)])


def grade(d):
    bairro(d)


def quarteiroes_longos(d):
    for x in (14, 82):
        linha(d, [(x, 12), (x, 84)])
    for y in (12, 36, 60, 84):
        linha(d, [(14, y), (82, y)])


def radial(d):
    circulo(d, 48, 48, 34)
    circulo(d, 48, 48, 16)
    for i in range(8):
        a = math.radians(45 * i)
        linha(d, [(48, 48), (48 + 40 * math.cos(a), 48 + 40 * math.sin(a))], T // 2)


def organico(d):
    arco(d, 20, 48, 40, 300, 60)
    arco(d, 76, 48, 40, 120, 240)
    linha(d, [(10, 30), (40, 40), (60, 30), (86, 40)])
    linha(d, [(10, 66), (36, 58), (62, 68), (86, 60)])


def sem_saida(d):
    linha(d, [(10, 48), (86, 48)])
    for x in (28, 68):
        linha(d, [(x, 48), (x, 20)])
        circulo(d, x, 16, 7)
        linha(d, [(x, 48), (x, 76)])
        circulo(d, x, 80, 7)



# ---------------------------------------------------------------- M15: serviços novos

def usina_carvao(d):
    # Fábrica com duas chaminés e fumaça.
    linha(d, [(12, 84), (12, 50), (52, 50), (52, 84), (12, 84)])
    for x in (60, 76):
        linha(d, [(x, 84), (x, 26), (x + 8, 26), (x + 8, 84)])
    arco(d, 70, 18, 8, 180, 360)
    arco(d, 84, 12, 6, 180, 360)
    caixa(d, 22, 62, 32, 72, T // 2)


def usina_solar(d):
    # Sol pequeno e um painel inclinado em grade.
    circulo(d, 74, 22, 9)
    cheio(d, [(14, 70), (30, 46), (66, 46), (50, 70)])
    for t in (0.33, 0.66):
        linha(d, [(14 + 16 * t, 70 - 24 * t), (50 + 16 * t, 70 - 24 * t)], T // 2)
    linha(d, [(40, 70), (40, 86)])


def usina_eolica(d):
    # Torre e três pás.
    linha(d, [(48, 88), (48, 44)])
    for a in (90, 210, 330):
        r = math.radians(a)
        linha(d, [(48, 40), (48 + 30 * math.cos(r), 40 - 30 * math.sin(r))])
    circulo(d, 48, 40, 5, preenchido=True)


def tratamento_esgoto(d):
    # Tanque redondo visto de cima com a seta da volta da água.
    circulo(d, 48, 50, 30)
    circulo(d, 48, 50, 14)
    linha(d, [(48, 20), (48, 36)])
    linha(d, [(48, 64), (48, 80)])


def hospital(d):
    # Cruz grossa dentro do quadrado.
    caixa(d, 16, 16, 80, 80)
    cheio(d, [(40, 26), (56, 26), (56, 40), (70, 40), (70, 56), (56, 56), (56, 70), (40, 70), (40, 56), (26, 56), (26, 40), (40, 40)])


def cadeia(d):
    # Grade de cela.
    caixa(d, 18, 18, 78, 80)
    for x in (32, 48, 64):
        linha(d, [(x, 18), (x, 80)])
    linha(d, [(18, 48), (78, 48)], T // 2)


def aterro(d):
    # Monte em degraus.
    linha(d, [(10, 80), (22, 64), (36, 64), (46, 48), (60, 48), (70, 32), (80, 32), (88, 80), (10, 80)])
    linha(d, [(30, 80), (30, 72)], T // 2)


def reciclagem(d):
    # Três setas em triângulo.
    for i in range(3):
        a0 = math.radians(90 + i * 120)
        a1 = math.radians(90 + i * 120 + 95)
        x0, y0 = 48 + 30 * math.cos(a0), 52 - 30 * math.sin(a0)
        x1, y1 = 48 + 30 * math.cos(a1), 52 - 30 * math.sin(a1)
        linha(d, [(x0, y0), (x1, y1)])
        ang = math.atan2(y1 - y0, x1 - x0)
        for da in (2.6, -2.6):
            linha(d, [(x1, y1), (x1 + 9 * math.cos(ang + da), y1 + 9 * math.sin(ang + da))])


def parque(d):
    # Duas árvores e o chão.
    linha(d, [(10, 82), (86, 82)])
    for x, r in ((34, 18), (64, 13)):
        circulo(d, x, 50 - (r - 13), r)
        linha(d, [(x, 50 + r - (r - 13)), (x, 82)])


def praca(d):
    # Chafariz: bacia e jato.
    linha(d, [(18, 70), (78, 70)])
    arco(d, 48, 70, 30, 0, 180)
    linha(d, [(48, 70), (48, 30)])
    arco(d, 40, 34, 8, 180, 300)
    arco(d, 56, 34, 8, 240, 360)


def correios(d):
    # Envelope.
    caixa(d, 14, 26, 82, 74)
    linha(d, [(14, 26), (48, 54), (82, 26)])


def biblioteca(d):
    # Três livros em pé, um inclinado.
    for x in (18, 32, 46):
        caixa(d, x, 26, x + 10, 80, T // 2)
    linha(d, [(60, 80), (72, 28), (82, 30), (70, 82), (60, 80)])



# ---------------------------------------------------------------- M16: ônibus

def ponto_onibus(d):
    # Abrigo visto de lado: teto, fundo e a placa no poste.
    linha(d, [(14, 34), (62, 34)])
    linha(d, [(18, 34), (18, 80)])
    linha(d, [(58, 34), (58, 80)])
    linha(d, [(24, 62), (52, 62)], T // 2)
    linha(d, [(78, 82), (78, 26)])
    caixa(d, 70, 14, 88, 30)


def linha_onibus(d):
    # Três pontos ligados por uma linha que dobra.
    linha(d, [(16, 76), (40, 40), (80, 52)])
    for x, y in ((16, 76), (40, 40), (80, 52)):
        circulo(d, x, y, 8, preenchido=True)


def garagem_onibus(d):
    # Galpão com telhado em dentes de serra e o portão.
    linha(d, [(10, 84), (10, 40), (30, 26), (30, 40), (50, 26), (50, 40), (70, 26), (70, 40), (86, 40), (86, 84), (10, 84)])
    caixa(d, 30, 56, 66, 84, T // 2)



# ---------------------------------------------------------------- M17: educação

def educacao(d):
    # Capelo de formatura.
    cheio(d, [(48, 22), (88, 40), (48, 58), (8, 40)])
    linha(d, [(26, 50), (26, 70), (48, 80), (70, 70), (70, 50)])
    linha(d, [(84, 42), (84, 66)], T // 2)


def escola_fundamental(d):
    # Casinha da escola com o sino no telhado.
    linha(d, [(14, 86), (14, 46), (48, 22), (82, 46), (82, 86), (14, 86)])
    caixa(d, 40, 62, 56, 86, T // 2)
    circulo(d, 48, 40, 5)


def escola_media(d):
    # Livro aberto.
    linha(d, [(48, 30), (48, 80)])
    linha(d, [(48, 30), (14, 24), (14, 74), (48, 80), (82, 74), (82, 24), (48, 30)])
    for y in (40, 52):
        linha(d, [(22, y - 6), (40, y)], T // 2)
        linha(d, [(56, y), (74, y - 6)], T // 2)


def faculdade(d):
    # Frontão com colunas.
    linha(d, [(12, 34), (48, 14), (84, 34), (12, 34)])
    for x in (22, 38, 58, 74):
        linha(d, [(x, 38), (x, 74)])
    linha(d, [(10, 80), (86, 80)])


def universidade(d):
    # Torre do relógio entre dois prédios.
    caixa(d, 36, 18, 60, 84)
    circulo(d, 48, 34, 7)
    caixa(d, 10, 46, 32, 84, T // 2)
    caixa(d, 64, 46, 86, 84, T // 2)


def cemiterio(d):
    # Lápide com cruz e o chão.
    linha(d, [(26, 84), (26, 38), (34, 26), (62, 26), (70, 38), (70, 84)])
    linha(d, [(48, 40), (48, 70)])
    linha(d, [(38, 50), (58, 50)])
    linha(d, [(10, 84), (86, 84)])


# ---------------------------------------------------------------- M18: governo, pedágio e condomínio

def governo(d):
    # Bandeira no mastro sobre o degrau.
    linha(d, [(26, 84), (26, 14)])
    cheio(d, [(26, 16), (80, 26), (26, 40)])
    linha(d, [(12, 84), (52, 84)])


def prefeitura(d):
    # Prédio com cúpula, colunas e a escada.
    arco(d, 48, 34, 14, 180, 360)
    linha(d, [(14, 40), (82, 40)])
    for x in (24, 40, 56, 72):
        linha(d, [(x, 46), (x, 74)], T // 2)
    linha(d, [(14, 78), (82, 78)])
    linha(d, [(48, 20), (48, 10)], T // 2)


def banco(d):
    # Cédula com o cifrão no meio.
    caixa(d, 10, 28, 86, 72)
    circulo(d, 48, 50, 13)
    linha(d, [(48, 32), (48, 68)], T // 2)


def quartel(d):
    # Escudo com a estrela.
    linha(d, [(48, 12), (82, 24), (78, 58), (48, 86), (18, 58), (14, 24), (48, 12)])
    pontos = []
    for i in range(10):
        a = math.pi / 2 + i * math.pi / 5
        r = 18 if i % 2 == 0 else 8
        pontos.append((48 + r * math.cos(a), 48 - r * math.sin(a)))
    cheio(d, pontos)


def tribunal(d):
    # Balança: travessão, o eixo e os dois pratos.
    linha(d, [(48, 14), (48, 80)])
    linha(d, [(18, 26), (78, 26)])
    for x in (18, 78):
        linha(d, [(x, 26), (x - 10, 54)], T // 2)
        linha(d, [(x, 26), (x + 10, 54)], T // 2)
        arco(d, x, 54, 12, 0, 180)
    linha(d, [(30, 82), (66, 82)])


def pedagio(d):
    # Cobertura da praça de pedágio com a cancela abaixada.
    linha(d, [(8, 22), (88, 22)])
    linha(d, [(16, 22), (16, 84)])
    linha(d, [(80, 22), (80, 84)])
    caixa(d, 40, 48, 56, 84, T // 2)
    tracejado(d, (56, 62), (78, 62), 3)


def condominio(d):
    # Muro com as duas casas dentro e a portaria aberta.
    linha(d, [(36, 84), (10, 84), (10, 20), (86, 20), (86, 84), (60, 84)])
    linha(d, [(22, 58), (32, 48), (42, 58), (42, 72), (22, 72), (22, 58)], T // 2)
    linha(d, [(54, 50), (64, 40), (74, 50), (74, 72), (54, 72), (54, 50)], T // 2)


ICONES = {
    "selecionar": selecionar, "demolir": demolir,
    "rua_mao_unica": rua_mao_unica, "avenida_larga": avenida_larga, "rodovia_urbana": rodovia_urbana, "rampa": rampa,
    "via_servico": via_servico, "calcadao": calcadao,
    "transito": transito, "sentido": sentido, "faixa_pedestre": faixa_pedestre, "sinal": sinal, "pare": pare, "preferencia": preferencia,
    "rotatoria_p": rotatoria_p, "rotatoria": rotatoria, "rotatoria_g": rotatoria_g, "sem_controle": sem_controle, "controle_auto": controle_auto,
    "bairro": bairro, "grade": grade, "quarteiroes_longos": quarteiroes_longos, "radial": radial, "organico": organico, "sem_saida": sem_saida,
    "estradas": estradas, "rua": rua, "avenida": avenida, "curva": curva, "converter": converter,
    "zoneamento": zoneamento, "residencial": residencial, "residencial_baixo": residencial_baixo, "residencial_alto": residencial_alto, "comercial": comercial, "comercial_baixo": comercial_baixo, "comercial_alto": comercial_alto, "industrial": industrial, "escritorio": escritorio, "apagar_zona": apagar_zona,
    "utilidades": utilidades, "usina": usina, "estacao_agua": estacao_agua, "usina_carvao": usina_carvao, "usina_solar": usina_solar, "usina_eolica": usina_eolica, "tratamento_esgoto": tratamento_esgoto,
    "servicos": servicos, "delegacia": delegacia, "bombeiros": bombeiros, "posto_saude": posto_saude, "coleta_lixo": coleta_lixo, "hospital": hospital, "cadeia": cadeia, "aterro": aterro, "reciclagem": reciclagem, "parque": parque, "praca": praca, "correios": correios, "biblioteca": biblioteca, "ponto_onibus": ponto_onibus, "linha_onibus": linha_onibus, "garagem_onibus": garagem_onibus, "educacao": educacao, "escola_fundamental": escola_fundamental, "escola_media": escola_media, "faculdade": faculdade, "universidade": universidade, "cemiterio": cemiterio, "governo": governo, "prefeitura": prefeitura, "banco": banco, "quartel": quartel, "tribunal": tribunal, "pedagio": pedagio, "condominio": condominio, "distrito": distrito,
    "terrenos": terrenos, "comprar_terreno": comprar_terreno,
    "transporte": transporte, "heliporto": heliporto, "estacao_trem": estacao_trem, "porto": porto, "aeroporto": aeroporto,
}


def pasta_padrao():
    return os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Quadra", "Icones"))


def gerar(pasta=None):
    pasta = pasta or pasta_padrao()
    os.makedirs(pasta, exist_ok=True)
    for nome, desenho in ICONES.items():
        img, d = tela()
        desenho(d)
        img.resize((LADO, LADO), Image.LANCZOS).save(os.path.join(pasta, nome + ".png"))
    return pasta


if __name__ == "__main__":
    print(f"{len(ICONES)} ícones em {gerar()}")

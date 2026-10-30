"""Texturas do Quadra desenhadas por código (sem arquivo de fora, sem licença de ninguém).

T_VatVazia: a textura de animação parada, padrão do material dos veículos e pedestres.
T_Folhas: o atlas das árvores (M11), quatro quadrados lado a lado:
  0 tufo de folhas (os cartões da copa de perto)
  1 copa redonda inteira (o cartão cruzado de longe)
  2 copa em cone (conífera de longe)
  3 folha de palmeira
Cinza-esverdeado claro: a cor de verdade vem da instância (cada árvore um tom).
Só biblioteca padrão (roda no Python de dentro da Unreal, que não tem Pillow).
O criar_conteudo.py chama gerar() e importa; rodar sozinho grava o PNG para olhar:
    python Ferramentas\\gerar_texturas.py
Mesma semente, mesmos bytes.
"""
import math
import os
import random
import struct
import zlib

LADO = 512
REGIOES = 4


class Tela:
    def __init__(self, largura, altura):
        self.largura = largura
        self.altura = altura
        # Fundo transparente com a cor média das folhas: o mipmap não escurece a borda.
        self.rgba = bytearray(bytes((150, 170, 120, 0)) * (largura * altura))

    def folha(self, cx, cy, comprimento, largura, angulo, tom):
        """Elipse girada com nervura: o desenho de uma folha."""
        c, s = math.cos(angulo), math.sin(angulo)
        raio = max(comprimento, largura)
        x0, x1 = max(0, int(cx - raio)), min(self.largura - 1, int(cx + raio) + 1)
        y0, y1 = max(0, int(cy - raio)), min(self.altura - 1, int(cy + raio) + 1)
        for y in range(y0, y1 + 1):
            dy = y - cy
            linha = y * self.largura
            for x in range(x0, x1 + 1):
                dx = x - cx
                u = (dx * c + dy * s) / comprimento
                v = (-dx * s + dy * c) / largura
                d = u * u + v * v
                if d > 1.0:
                    continue
                valor = tom * (0.78 + 0.22 * (1.0 - abs(v)))
                if abs(v) < 0.09:
                    valor *= 0.82
                i = (linha + x) * 4
                self.rgba[i] = min(255, int(valor * 205))
                self.rgba[i + 1] = min(255, int(valor * 240))
                self.rgba[i + 2] = min(255, int(valor * 165))
                self.rgba[i + 3] = 255

    def png(self):
        linhas = b"".join(b"\x00" + bytes(self.rgba[y * self.largura * 4:(y + 1) * self.largura * 4]) for y in range(self.altura))

        def bloco(tipo, dados):
            return struct.pack(">I", len(dados)) + tipo + dados + struct.pack(">I", zlib.crc32(tipo + dados) & 0xFFFFFFFF)

        cabeca = struct.pack(">IIBBBBB", self.largura, self.altura, 8, 6, 0, 0, 0)
        return b"\x89PNG\r\n\x1a\n" + bloco(b"IHDR", cabeca) + bloco(b"IDAT", zlib.compress(linhas, 9)) + bloco(b"IEND", b"")


def tufo(tela, ox, sorteio):
    for _ in range(170):
        r = LADO * 0.42 * math.sqrt(sorteio.random())
        a = sorteio.uniform(0, 2 * math.pi)
        cx, cy = ox + LADO / 2 + r * math.cos(a), LADO / 2 + r * math.sin(a)
        tela.folha(cx, cy, sorteio.uniform(26, 46), sorteio.uniform(10, 17), sorteio.uniform(0, math.pi), sorteio.uniform(0.6, 1.0))


def copa_redonda(tela, ox, sorteio):
    # Muitas folhas pequenas dentro de um círculo de borda irregular; mais escuras embaixo (sombra da própria copa).
    for _ in range(1500):
        r = LADO * 0.47 * math.sqrt(sorteio.random())
        a = sorteio.uniform(0, 2 * math.pi)
        r *= 0.93 + 0.04 * math.sin(a * 5 + 1.3) + 0.03 * math.sin(a * 11 + 0.4)
        cx, cy = ox + LADO / 2 + r * math.cos(a), LADO / 2 + r * math.sin(a)
        sombra = 1.0 - 0.35 * (cy / LADO)
        tela.folha(cx, cy, sorteio.uniform(12, 22), sorteio.uniform(5, 9), sorteio.uniform(0, math.pi), sorteio.uniform(0.6, 1.0) * sombra)


def copa_cone(tela, ox, sorteio):
    for _ in range(1300):
        t = math.sqrt(sorteio.random())
        cy = 8 + t * (LADO - 16)
        meia = t * LADO * 0.46 * (0.85 + 0.15 * math.sin(cy * 0.08))
        cx = ox + LADO / 2 + sorteio.uniform(-meia, meia)
        sombra = 1.0 - 0.3 * t
        tela.folha(cx, cy, sorteio.uniform(12, 20), sorteio.uniform(3, 6), sorteio.uniform(0.3, 0.9) * (1 if cx > ox + LADO / 2 else -1) + math.pi / 2,
                   sorteio.uniform(0.45, 0.75) * sombra)


def palmeira(tela, ox, sorteio):
    # Nervura do pé (embaixo) até a ponta (em cima) e os folíolos dos dois lados, maiores no meio.
    passos = 34
    for k in range(passos):
        t = k / (passos - 1)
        cy = LADO - 10 - t * (LADO - 20)
        cx = ox + LADO / 2
        tela.folha(cx, cy, 6, 4, 0, 0.55)
        comprimento = 18 + 105 * math.sin(math.pi * min(1.0, t * 1.1))
        for lado in (-1, 1):
            a = -math.pi / 2 + lado * math.radians(55)
            tela.folha(cx + lado * comprimento * 0.5 * math.cos(math.radians(35)), cy - comprimento * 0.5 * math.sin(math.radians(35)),
                       comprimento * 0.5, 3.6, a + (lado * 0.0), sorteio.uniform(0.65, 0.95))


def desenhar():
    sorteio = random.Random(20261029)
    tela = Tela(LADO * REGIOES, LADO)
    tufo(tela, 0, sorteio)
    copa_redonda(tela, LADO, sorteio)
    copa_cone(tela, LADO * 2, sorteio)
    palmeira(tela, LADO * 3, sorteio)
    return tela


def pasta_padrao():
    return os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "TexturasGeradas")


def vat_vazia():
    """Textura de animação parada (tudo zero): o padrão do M_Animado; o jogo troca pela de cada malha."""
    tela = Tela(4, 4)
    tela.rgba = bytearray(bytes((0, 0, 0, 255)) * 16)
    return tela


def gerar(pasta=None):
    """Grava os PNG e devolve {nome: caminho}."""
    pasta = pasta or pasta_padrao()
    os.makedirs(pasta, exist_ok=True)
    feitos = {}
    for nome, tela in (("T_Folhas", desenhar()), ("T_VatVazia", vat_vazia())):
        caminho = os.path.join(pasta, nome + ".png")
        with open(caminho, "wb") as arquivo:
            arquivo.write(tela.png())
        feitos[nome] = caminho
    return feitos


if __name__ == "__main__":
    for nome, caminho in gerar().items():
        print(nome, caminho)

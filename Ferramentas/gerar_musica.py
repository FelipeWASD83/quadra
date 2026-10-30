"""Música do Quadra (M11), composta e tocada por código: sem arquivo de fora, sem licença de ninguém.

Cada faixa do Data/musica.json sai de uma semente: um gerador de progressões
(cadeia de funções harmônicas, frases de quatro compassos na forma A A' B A'')
e de melodias (motivo rítmico, notas do acorde nos tempos fortes, passo pela
escala nos fracos, cadência na tônica), tocado num sintetizador próprio: pad de
triângulos desafinados, baixo, piano elétrico FM, dedilhado Karplus-Strong,
percussão leve e reverb Schroeder. A cauda do fim volta para o começo, então a
faixa toca em laço sem emenda.

Só biblioteca padrão (roda no Python de dentro da Unreal). Renderizar demora:
cada faixa guarda um .hash ao lado do WAV e só é refeita quando a receita dela
ou este arquivo mudam. Rodar sozinho grava os WAV para ouvir:
    python Ferramentas\\gerar_musica.py
"""
import hashlib
import json
import math
import os
import random
import struct
import wave

PASTA_PROJETO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARQUIVO_DADOS = os.path.join(PASTA_PROJETO, "Data", "musica.json")

MODOS = {
    "maior": [0, 2, 4, 5, 7, 9, 11],
    "menor": [0, 2, 3, 5, 7, 8, 10],
    "dorico": [0, 2, 3, 5, 7, 9, 10],
    "lidio": [0, 2, 4, 6, 7, 9, 11],
    "mixolidio": [0, 2, 4, 5, 7, 9, 10],
}
TONS = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}

# Para onde cada grau costuma ir (função harmônica): tônica, subdominante, dominante.
CAMINHOS = {
    0: [(3, 3), (5, 3), (4, 2), (1, 2), (2, 1)],
    1: [(4, 5), (6, 1), (3, 1)],
    2: [(5, 3), (3, 2)],
    3: [(4, 4), (0, 2), (1, 2)],
    4: [(0, 5), (5, 2)],
    5: [(3, 3), (1, 3), (4, 2)],
    6: [(0, 3), (5, 1)],
}

# Ritmos de um compasso em colcheias: 1 toca, 0 segura ou pausa.
RITMOS = [
    [1, 0, 1, 0, 1, 0, 0, 0],
    [1, 0, 0, 1, 0, 0, 1, 0],
    [1, 1, 0, 1, 0, 0, 1, 0],
    [1, 0, 0, 0, 1, 0, 1, 1],
    [0, 0, 1, 0, 1, 0, 1, 0],
    [1, 0, 1, 1, 0, 0, 0, 0],
]


def freq(midi):
    return 440.0 * 2 ** ((midi - 69) / 12.0)


# ---------------------------------------------------------------- composição

def escolher(sorteio, opcoes):
    total = sum(p for _, p in opcoes)
    x = sorteio.random() * total
    for valor, peso in opcoes:
        x -= peso
        if x <= 0:
            return valor
    return opcoes[-1][0]


def frase_de_acordes(sorteio, inicio, fim):
    """Quatro graus: começa em inicio, anda pelos caminhos e chega em fim no último."""
    graus = [inicio]
    for _ in range(2):
        graus.append(escolher(sorteio, CAMINHOS[graus[-1]]))
    graus.append(fim)
    return graus


def progressao(sorteio):
    a = frase_de_acordes(sorteio, 0, 4)
    a2 = a[:3] + [escolher(sorteio, [(4, 1), (0, 1)])]
    b = frase_de_acordes(sorteio, escolher(sorteio, [(3, 1), (5, 1)]), 4)
    final = a[:2] + [escolher(sorteio, [(1, 1), (3, 1)]), 0]
    return a + a2 + b + final


def acorde(escala, raiz, grau, oitava, setima=False):
    notas = []
    for passo in ([0, 2, 4, 6] if setima else [0, 2, 4]):
        g = grau + passo
        notas.append(raiz + 12 * oitava + escala[g % 7] + 12 * (g // 7))
    return notas


def motivo(sorteio, compassos):
    return [sorteio.choice(RITMOS) for _ in range(compassos)]


def melodia(sorteio, escala, raiz, graus, ritmo_frase, oitava, final):
    """Notas (colcheia de início, duração em colcheias, midi) de uma frase de quatro compassos."""
    notas = []
    passo = sorteio.randint(0, 6)
    for c, grau in enumerate(graus):
        ritmo = ritmo_frase[c]
        tons_do_acorde = [(grau + k) % 7 for k in (0, 2, 4)]
        inicios = [i for i, x in enumerate(ritmo) if x]
        for j, i in enumerate(inicios):
            forte = i in (0, 4)
            if forte:
                # Tempo forte: a nota do acorde mais perto de onde a melodia está.
                passo = min((t + 7 * o for t in tons_do_acorde for o in (-1, 0, 1)), key=lambda x: abs(x - passo))
            else:
                passo += sorteio.choice([-2, -1, -1, 1, 1, 2])
            passo = max(-3, min(10, passo))
            fim_nota = inicios[j + 1] if j + 1 < len(inicios) else 8
            notas.append((c * 8 + i, fim_nota - i, raiz + 12 * oitava + escala[passo % 7] + 12 * (passo // 7)))
    if final and notas:
        # Cadência: a última nota da última frase cai na tônica e segura.
        ini, _, _ = notas[-1]
        notas[-1] = (ini, 32 - ini, raiz + 12 * oitava)
    return notas


# ---------------------------------------------------------------- sintetizador

class Mix:
    def __init__(self, segundos, taxa):
        self.taxa = taxa
        self.dados = [0.0] * int(segundos * taxa)

    def soma(self, inicio_s, amostras, ganho):
        i0 = int(inicio_s * self.taxa)
        d = self.dados
        n = len(d)
        for k, x in enumerate(amostras):
            i = i0 + k
            if i >= n:
                i -= n  # A cauda dá a volta: a faixa toca em laço sem emenda.
            d[i] += x * ganho


def envelope(n, taxa, ataque, soltura, sustentar_ate):
    a = max(1, int(ataque * taxa))
    s = max(a, int(sustentar_ate * taxa))
    r = max(1, int(soltura * taxa))
    out = []
    for i in range(n):
        if i < a:
            out.append(i / a)
        elif i < s:
            out.append(1.0)
        else:
            out.append(max(0.0, 1.0 - (i - s) / r))
    return out


def pad(f, duracao, taxa, brilho):
    n = int((duracao + 1.2) * taxa)
    env = envelope(n, taxa, 0.5, 1.2, duracao)
    out = []
    y = 0.0
    corte = 1.0 - math.exp(-2.0 * math.pi * (600 + 1400 * brilho) / taxa)
    for i in range(n):
        t = i / taxa
        s = 0.0
        for desafino in (0.997, 1.003):
            fase = (f * desafino * t) % 1.0
            s += 4.0 * abs(fase - 0.5) - 1.0
        y += corte * (s * 0.5 - y)
        out.append(y * env[i])
    return out


def baixo(f, duracao, taxa):
    n = int((duracao + 0.15) * taxa)
    out = []
    for i in range(n):
        t = i / taxa
        a = math.exp(-t * 2.5) if t < duracao else math.exp(-duracao * 2.5) * max(0.0, 1.0 - (t - duracao) / 0.15)
        a *= min(1.0, t / 0.008)
        out.append((math.sin(2 * math.pi * f * t) + 0.25 * math.sin(4 * math.pi * f * t)) * a)
    return out


def piano(f, duracao, taxa):
    """Piano elétrico em FM: o índice da modulação cai junto com o som (ataque brilhante, cauda redonda)."""
    n = int((duracao + 0.6) * taxa)
    out = []
    for i in range(n):
        t = i / taxa
        a = math.exp(-t * 1.6) * min(1.0, t / 0.004)
        if t > duracao:
            a *= max(0.0, 1.0 - (t - duracao) / 0.6)
        indice = 2.2 * math.exp(-t * 6.0)
        out.append(math.sin(2 * math.pi * f * t + indice * math.sin(2 * math.pi * f * t)) * a)
    return out


def dedilhado(f, duracao, taxa, sorteio):
    """Corda de Karplus-Strong: ruído num laço que vai perdendo os agudos."""
    periodo = max(2, int(taxa / f))
    linha = [sorteio.uniform(-1, 1) for _ in range(periodo)]
    n = int((duracao + 0.4) * taxa)
    out = []
    for i in range(n):
        j = i % periodo
        x = linha[j]
        linha[j] = 0.496 * (x + linha[(j + 1) % periodo])
        out.append(x)
    return out


def bumbo(taxa):
    n = int(0.3 * taxa)
    out = []
    fase = 0.0
    for i in range(n):
        t = i / taxa
        fase += 2 * math.pi * (45 + 80 * math.exp(-t * 30)) / taxa
        out.append(math.sin(fase) * math.exp(-t * 11))
    return out


def chimbal(taxa, sorteio, duracao=0.05):
    n = int(duracao * taxa)
    out = []
    anterior = 0.0
    for i in range(n):
        x = sorteio.uniform(-1, 1)
        out.append((x - anterior) * math.exp(-i / taxa * 70))
        anterior = x
    return out


def reverb(dados, taxa, molhado):
    """Schroeder: quatro pentes em paralelo e dois passa-tudo em série."""
    escala = taxa / 44100.0
    pentes = [int(d * escala) for d in (1557, 1617, 1491, 1422)]
    n = len(dados)
    saida = [0.0] * n
    for atraso in pentes:
        buf = [0.0] * atraso
        k = 0
        for i in range(n):
            y = buf[k]
            buf[k] = dados[i] + y * 0.8
            saida[i] += y
            k += 1
            if k == atraso:
                k = 0
    for atraso in (int(225 * escala), int(556 * escala)):
        buf = [0.0] * atraso
        k = 0
        for i in range(n):
            y = buf[k]
            x = saida[i]
            buf[k] = x + y * 0.5
            saida[i] = y - x * 0.5
            k += 1
            if k == atraso:
                k = 0
    return [d + s * molhado * 0.25 for d, s in zip(dados, saida)]


# ---------------------------------------------------------------- faixa

def compor(faixa, taxa):
    sorteio = random.Random(faixa["semente"])
    escala = MODOS[faixa["modo"]]
    raiz = TONS[faixa["tom"]]
    bpm = faixa["bpm"]
    colcheia = 60.0 / bpm / 2
    compasso = colcheia * 8
    graus = progressao(sorteio)
    duracao = compasso * len(graus)
    mix = Mix(duracao, taxa)
    instrumentos = faixa["instrumentos"]
    brilho = faixa.get("brilho", 0.6)

    for c, grau in enumerate(graus):
        t0 = c * compasso
        notas = acorde(escala, raiz, grau, 4, setima=faixa.get("setimas", False))
        if "pad" in instrumentos:
            for nota in notas:
                mix.soma(t0, pad(freq(nota), compasso, taxa, brilho), 0.07)
        if "baixo" in instrumentos:
            mix.soma(t0, baixo(freq(notas[0] - 24), colcheia * 3.5, taxa), 0.32)
            if faixa.get("bateria"):
                mix.soma(t0 + colcheia * 4, baixo(freq(notas[0] - 24 + 7), colcheia * 3.5, taxa), 0.24)
        if "dedilhado" in instrumentos:
            ordem = notas + [notas[1] + 12]
            for k in range(8):
                if sorteio.random() < 0.85:
                    mix.soma(t0 + k * colcheia, dedilhado(freq(ordem[k % len(ordem)] + 12), colcheia * 1.5, taxa, sorteio), 0.09)
        if faixa.get("bateria"):
            for k in range(8):
                if k in (0, 4):
                    mix.soma(t0 + k * colcheia, bumbo(taxa), 0.35)
                mix.soma(t0 + k * colcheia, chimbal(taxa, sorteio), 0.05 if k % 2 else 0.08)

    if "piano" in instrumentos:
        frases = [graus[i:i + 4] for i in range(0, len(graus), 4)]
        ritmo_a = motivo(sorteio, 4)
        ritmo_b = motivo(sorteio, 4)
        for f, graus_frase in enumerate(frases):
            if f == 2:
                ritmo = ritmo_b
            else:
                # A' e A'' repetem o motivo e mudam o último compasso.
                ritmo = ritmo_a[:3] + [sorteio.choice(RITMOS)] if f > 0 else ritmo_a
            for ini, dur, nota in melodia(sorteio, escala, raiz, graus_frase, ritmo, 5, f == len(frases) - 1):
                mix.soma(f * 4 * compasso + ini * colcheia, piano(freq(nota), dur * colcheia, taxa), 0.16)

    # O reverb roda em duas voltas seguidas e fica a segunda: ela já tem a cauda da volta anterior, como no laço.
    n = len(mix.dados)
    dados = reverb(mix.dados + mix.dados, taxa, faixa.get("reverb", 0.6))[n:]
    pico = max(1e-6, max(abs(x) for x in dados))
    return [x / pico * 0.8 for x in dados]


def gravar(caminho, amostras, taxa):
    with wave.open(caminho, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(taxa)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, x)) * 32767)) for x in amostras))


def ler_dados():
    with open(ARQUIVO_DADOS, encoding="utf-8") as arquivo:
        return json.load(arquivo)


def pasta_padrao():
    return os.path.join(PASTA_PROJETO, "Saved", "MusicaGerada")


def gerar(pasta=None):
    """Grava os WAV das faixas (só as que mudaram) e devolve {nome: caminho}."""
    pasta = pasta or pasta_padrao()
    os.makedirs(pasta, exist_ok=True)
    dados = ler_dados()
    taxa = dados["taxa"]
    with open(os.path.abspath(__file__), "rb") as fonte:
        codigo = hashlib.sha256(fonte.read()).hexdigest()
    feitos = {}
    for faixa in dados["faixas"]:
        nome = faixa["id"]
        caminho = os.path.join(pasta, nome + ".wav")
        marca = hashlib.sha256((codigo + json.dumps(faixa, sort_keys=True) + str(taxa)).encode("utf-8")).hexdigest()
        arquivo_marca = caminho + ".hash"
        if os.path.exists(caminho) and os.path.exists(arquivo_marca):
            with open(arquivo_marca, encoding="utf-8") as m:
                if m.read().strip() == marca:
                    feitos[nome] = caminho
                    continue
        gravar(caminho, compor(faixa, taxa), taxa)
        with open(arquivo_marca, "w", encoding="utf-8") as m:
            m.write(marca)
        feitos[nome] = caminho
    return feitos


if __name__ == "__main__":
    import time
    inicio = time.time()
    for nome, caminho in gerar().items():
        print(f"{nome}: {caminho} ({os.path.getsize(caminho) // 1024} KB)")
    print(f"{time.time() - inicio:.1f} s")

"""Sons do Quadra, sintetizados (sem arquivo de fora, sem licença de ninguém).

Desde o M11 o ambiente é em camadas, cada uma num laço de 24 s que o jogo mistura
pelo zoom, pelas zonas em volta, pela hora e pelo clima: A_Cidade (o S_Ambiente
de antes), A_Industria, A_Natureza, A_Noite, A_Chuva e A_Vento; e o S_Trovao,
tiro único da tempestade. A música fica no gerar_musica.py.

Gera WAV mono 16 bits em Saved/SonsGerados. O criar_conteudo.py chama gerar() e
importa os arquivos para /Game/Quadra/Sons; rodar sozinho serve para ouvir:
    python Ferramentas\\gerar_sons.py
Mesma semente, mesmos bytes: rodar de novo não muda nada no Content.
"""
import math
import os
import random
import struct
import wave

TAXA = 48000


def _env_exp(t, ataque, queda):
    if t < ataque:
        return t / ataque
    return math.exp(-(t - ataque) / queda)


def _passa_baixa(amostras, corte_hz):
    a = 1.0 - math.exp(-2.0 * math.pi * corte_hz / TAXA)
    y = 0.0
    saida = []
    for x in amostras:
        y += a * (x - y)
        saida.append(y)
    return saida


def _normalizar(amostras, pico):
    maior = max(1e-9, max(abs(x) for x in amostras))
    return [x * pico / maior for x in amostras]


def _sino(freq, t, queda):
    # Parcial inarmônico a 2,76x dá cara de sino pequeno em vez de beep.
    return (math.sin(2 * math.pi * freq * t) * math.exp(-t / queda)
            + 0.35 * math.sin(2 * math.pi * freq * 2.76 * t) * math.exp(-t / (queda * 0.35)))


def clique():
    n = int(0.05 * TAXA)
    rng = random.Random(11)
    out = []
    for i in range(n):
        t = i / TAXA
        tom = math.sin(2 * math.pi * 1750 * t) * _env_exp(t, 0.0015, 0.012)
        ruido = (rng.random() * 2 - 1) * _env_exp(t, 0.0005, 0.003) * 0.4
        out.append(tom + ruido)
    return _normalizar(out, 0.5)


def construir():
    n = int(0.45 * TAXA)
    out = []
    for i in range(n):
        t = i / TAXA
        baque = math.sin(2 * math.pi * (150 - 60 * t) * t) * _env_exp(t, 0.003, 0.07)
        sino = _sino(660, t, 0.18) * 0.5 + _sino(990, max(0.0, t - 0.06), 0.15) * 0.4 * (t > 0.06)
        out.append(baque + sino)
    return _normalizar(out, 0.6)


def demolir():
    n = int(0.7 * TAXA)
    rng = random.Random(23)
    ruido = [rng.random() * 2 - 1 for _ in range(n)]
    ruido = _passa_baixa(_passa_baixa(ruido, 900), 900)
    out = []
    for i in range(n):
        t = i / TAXA
        # Três pancadas de entulho caindo, a primeira mais forte.
        env = (_env_exp(t, 0.004, 0.12) + 0.6 * _env_exp(max(0.0, t - 0.13), 0.004, 0.1) * (t > 0.13)
               + 0.4 * _env_exp(max(0.0, t - 0.27), 0.004, 0.16) * (t > 0.27))
        baque = math.sin(2 * math.pi * 65 * t) * _env_exp(t, 0.002, 0.09)
        out.append(ruido[i] * env + baque * 0.8)
    return _normalizar(out, 0.6)


def recusado():
    n = int(0.26 * TAXA)
    out = []
    for i in range(n):
        t = i / TAXA
        freq, t0 = (330.0, 0.0) if t < 0.11 else (247.0, 0.11)
        tl = t - t0
        env = min(1.0, tl / 0.004) * math.exp(-tl / 0.06)
        # Só os primeiros harmônicos ímpares: áspero o bastante para soar "não", sem doer.
        onda = sum(math.sin(2 * math.pi * freq * k * tl) / k for k in (1, 3, 5))
        out.append(onda * env)
    return _normalizar(out, 0.45)


def marco():
    notas = [523.25, 659.25, 783.99, 1046.5]
    n = int(2.0 * TAXA)
    out = []
    for i in range(n):
        t = i / TAXA
        s = 0.0
        for k, f in enumerate(notas):
            tk = t - k * 0.12
            if tk >= 0:
                s += _sino(f, tk, 0.55 if k < 3 else 0.9) * min(1.0, tk / 0.004)
        out.append(s)
    return _normalizar(out, 0.6)


def ambiente():
    """Cidade ao longe em laço de 24 s: ronco grave, trânsito que vem e vai, um pássaro de vez em quando."""
    duracao = 24.0
    emenda = 2.0
    n = int((duracao + emenda) * TAXA)
    rng = random.Random(47)
    branco = [rng.random() * 2 - 1 for _ in range(n)]
    ronco = _passa_baixa(_passa_baixa(branco, 120), 120)
    transito = _passa_baixa(branco, 700)
    transito = [x - y for x, y in zip(transito, _passa_baixa(transito, 180))]
    ronco = _normalizar(ronco, 1.0)
    transito = _normalizar(transito, 1.0)
    passaros = [0.0] * n
    for inicio, freq in [(3.1, 3400), (3.35, 3600), (11.7, 3100), (17.2, 3800), (17.4, 3500), (17.6, 3900)]:
        i0 = int(inicio * TAXA)
        for j in range(int(0.09 * TAXA)):
            t = j / TAXA
            f = freq + 900 * t / 0.09
            passaros[i0 + j] += math.sin(2 * math.pi * f * t) * math.sin(math.pi * t / 0.09)
    out = []
    for i in range(n):
        t = i / TAXA
        # Períodos que dividem 24 s, para o laço não ter degrau de volume.
        onda = 0.55 + 0.25 * math.sin(2 * math.pi * t / 8.0) + 0.2 * math.sin(2 * math.pi * t / 6.0 + 1.3)
        out.append(ronco[i] * 0.55 + transito[i] * 0.22 * onda + passaros[i] * 0.05)
    # Emenda: o fim (24 a 26 s) entra por cima do começo com potência constante.
    m = int(emenda * TAXA)
    base = int(duracao * TAXA)
    laco = out[:base]
    for j in range(m):
        x = j / m
        laco[j] = laco[j] * math.sin(0.5 * math.pi * x) + out[base + j] * math.cos(0.5 * math.pi * x)
    return _normalizar(laco, 0.5)


DURACAO_LACO = 24.0
EMENDA_LACO = 2.0


def _laco(out):
    """O fim (24 a 26 s) entra por cima do começo com potência constante: o laço não tem emenda."""
    m = int(EMENDA_LACO * TAXA)
    base = int(DURACAO_LACO * TAXA)
    laco = out[:base]
    for j in range(m):
        x = j / m
        laco[j] = laco[j] * math.sin(0.5 * math.pi * x) + out[base + j] * math.cos(0.5 * math.pi * x)
    return laco


def _ruido(n, semente):
    rng = random.Random(semente)
    return [rng.random() * 2 - 1 for _ in range(n)]


def _passa_alta(amostras, corte_hz):
    baixa = _passa_baixa(amostras, corte_hz)
    return [x - y for x, y in zip(amostras, baixa)]


def _amostras_laco():
    return int((DURACAO_LACO + EMENDA_LACO) * TAXA)


def natureza():
    """Campo de dia: vento leve nas folhas, passarinhos de três jeitos, um farfalhar de vez em quando."""
    n = _amostras_laco()
    rng = random.Random(61)
    folhas = _normalizar(_passa_alta(_passa_baixa(_ruido(n, 62), 2500), 400), 1.0)
    out = []
    for i in range(n):
        t = i / TAXA
        onda = 0.5 + 0.3 * math.sin(2 * math.pi * t / 6.0) + 0.2 * math.sin(2 * math.pi * t / 4.0 + 0.7)
        out.append(folhas[i] * 0.12 * onda)
    # Passarinhos: trinado (notas curtas repetidas), assobio que sobe e um que desce.
    t0 = 0.5
    while t0 < DURACAO_LACO:
        tipo = rng.randint(0, 2)
        base = rng.uniform(2600, 4200)
        notas = rng.randint(3, 7) if tipo == 0 else 1
        for k in range(notas):
            ini = t0 + k * 0.08
            dur = 0.05 if tipo == 0 else rng.uniform(0.15, 0.3)
            i0 = int(ini * TAXA)
            for j in range(int(dur * TAXA)):
                t = j / TAXA
                f = base + (900 * t / dur if tipo == 1 else -700 * t / dur if tipo == 2 else 0)
                if i0 + j < n:
                    out[i0 + j] += math.sin(2 * math.pi * f * t) * math.sin(math.pi * t / dur) * 0.09
        t0 += rng.uniform(0.8, 3.5)
    return _normalizar(_laco(out), 0.5)


def noite():
    """Noite: grilos em ritmos diferentes, um ronco bem baixo da cidade dormindo."""
    n = _amostras_laco()
    out = _normalizar(_passa_baixa(_passa_baixa(_ruido(n, 71), 90), 90), 0.15)
    for grilo, (f, periodo, fase) in enumerate([(4400, 0.9, 0.0), (4700, 1.15, 0.3), (5100, 0.75, 0.55), (4200, 1.4, 0.8)]):
        ganho = 0.12 / (1 + grilo * 0.4)
        t = fase
        while t < DURACAO_LACO + EMENDA_LACO:
            # Um cri: três pulsos de 30 ms.
            for k in range(3):
                i0 = int((t + k * 0.045) * TAXA)
                for j in range(int(0.03 * TAXA)):
                    if i0 + j < n:
                        tt = j / TAXA
                        out[i0 + j] += math.sin(2 * math.pi * f * tt) * math.sin(math.pi * tt / 0.03) * ganho
            t += periodo
    return _normalizar(_laco(out), 0.45)


def chuva():
    """Chuva: chiado das gotas, ronco grave da água no chão e pingos soltos."""
    n = _amostras_laco()
    rng = random.Random(81)
    chiado = _normalizar(_passa_baixa(_passa_alta(_ruido(n, 82), 900), 6000), 1.0)
    ronco = _normalizar(_passa_baixa(_ruido(n, 83), 250), 1.0)
    out = [chiado[i] * 0.45 + ronco[i] * 0.35 for i in range(n)]
    for _ in range(int(DURACAO_LACO * 25)):
        i0 = rng.randint(0, n - 1)
        f = rng.uniform(1800, 4000)
        for j in range(int(0.012 * TAXA)):
            if i0 + j < n:
                t = j / TAXA
                out[i0 + j] += math.sin(2 * math.pi * f * t) * math.exp(-t * 400) * 0.25
    return _normalizar(_laco(out), 0.55)


def vento():
    """Vento: ruído com o corte e o volume subindo e descendo em rajadas."""
    n = _amostras_laco()
    branco = _ruido(n, 91)
    out = []
    y = 0.0
    for i in range(n):
        t = i / TAXA
        rajada = 0.5 + 0.3 * math.sin(2 * math.pi * t / 8.0) + 0.2 * math.sin(2 * math.pi * t / 3.0 + 1.1)
        corte = 300 + 900 * rajada
        a = 1.0 - math.exp(-2.0 * math.pi * corte / TAXA)
        y += a * (branco[i] - y)
        out.append(y * rajada)
    return _normalizar(_laco(_passa_alta(out, 120)), 0.55)


def industria():
    """Fábrica: zumbido de 50 Hz com harmônicos, batida de prensa a cada 2 s e um chiado de vapor."""
    n = _amostras_laco()
    rng = random.Random(101)
    vapor = _normalizar(_passa_alta(_ruido(n, 102), 2000), 1.0)
    out = []
    for i in range(n):
        t = i / TAXA
        zumbido = math.sin(2 * math.pi * 50 * t) * 0.3 + math.sin(2 * math.pi * 100 * t) * 0.2 + math.sin(2 * math.pi * 150 * t) * 0.08
        ciclo = t % 6.0
        chiado = vapor[i] * (0.25 * math.exp(-(ciclo - 3.0) * 3) if ciclo > 3.0 else 0.0)
        out.append(zumbido * 0.4 + chiado)
    for k in range(int((DURACAO_LACO + EMENDA_LACO) / 2.0)):
        i0 = int((k * 2.0 + 0.3) * TAXA)
        parciais = [(rng.uniform(180, 260), 1.0), (rng.uniform(430, 520), 0.6), (rng.uniform(900, 1300), 0.35)]
        for j in range(int(0.5 * TAXA)):
            if i0 + j < n:
                t = j / TAXA
                out[i0 + j] += sum(math.sin(2 * math.pi * f * t) * g for f, g in parciais) * math.exp(-t * 9) * 0.35
    return _normalizar(_laco(out), 0.5)


def trovao():
    """Trovão: estalo seco e um ronco grave que rola e some em 6 s."""
    n = int(6.0 * TAXA)
    branco = _ruido(n, 111)
    estalo = _passa_alta(branco, 1500)
    ronco = _passa_baixa(_passa_baixa(branco, 140), 140)
    ronco = _normalizar(ronco, 1.0)
    out = []
    for i in range(n):
        t = i / TAXA
        rola = (0.6 + 0.4 * math.sin(2 * math.pi * t * 1.7)) * math.exp(-t * 0.7)
        out.append(estalo[i] * math.exp(-t * 25) * 0.6 + ronco[i] * rola * min(1.0, t / 0.05))
    return _normalizar(out, 0.9)


SONS = {
    "S_Clique": clique,
    "S_Construir": construir,
    "S_Demolir": demolir,
    "S_Recusado": recusado,
    "S_Marco": marco,
    "S_Ambiente": ambiente,
    "S_Trovao": trovao,
    "A_Industria": industria,
    "A_Natureza": natureza,
    "A_Noite": noite,
    "A_Chuva": chuva,
    "A_Vento": vento,
}


def gravar(caminho, amostras):
    with wave.open(caminho, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(TAXA)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, x)) * 32767)) for x in amostras))


def pasta_padrao():
    return os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "SonsGerados"))


def gerar(pasta=None):
    """Grava os WAV e devolve {nome: caminho}."""
    pasta = pasta or pasta_padrao()
    os.makedirs(pasta, exist_ok=True)
    feitos = {}
    for nome, funcao in SONS.items():
        caminho = os.path.join(pasta, nome + ".wav")
        gravar(caminho, funcao())
        feitos[nome] = caminho
    return feitos


if __name__ == "__main__":
    for nome, caminho in gerar().items():
        print(f"{nome}: {caminho} ({os.path.getsize(caminho) // 1024} KB)")

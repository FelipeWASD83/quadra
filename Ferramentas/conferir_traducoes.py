"""Confere as traduções de Localizacao/*.po antes de compilar.

Falha (código 1) se algum idioma tiver:
- texto sem tradução;
- marcador diferente do original ({0}, {Nome}...): o FText::Format quebraria;
- quebra de linha (\\n) a mais ou a menos;
- caractere que nenhuma fonte da Unreal 5.8 tem (Roboto, DroidSansMono e o
  DroidSansFallback, que o Slate usa como reserva): sairia um quadradinho.
    python Ferramentas\\conferir_traducoes.py
"""
import os
import re
import struct
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
FONTES = "C:/Program Files/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/"
BASE = "pt-BR"


def cmap(caminho):
    """Pontos de código que a fonte TrueType cobre (tabela cmap, formatos 4 e 12)."""
    dados = open(caminho, "rb").read()
    tabelas = struct.unpack(">H", dados[4:6])[0]
    inicio = None
    for i in range(tabelas):
        tag, _, deslocamento, _ = struct.unpack(">4sIII", dados[12 + 16 * i:28 + 16 * i])
        if tag == b"cmap":
            inicio = deslocamento
    total = struct.unpack(">H", dados[inicio + 2:inicio + 4])[0]
    cobertos = set()
    for i in range(total):
        _, _, sub = struct.unpack(">HHI", dados[inicio + 4 + 8 * i:inicio + 12 + 8 * i])
        t = inicio + sub
        formato = struct.unpack(">H", dados[t:t + 2])[0]
        if formato == 4:
            dobro = struct.unpack(">H", dados[t + 6:t + 8])[0]
            fins = struct.unpack(">%dH" % (dobro // 2), dados[t + 14:t + 14 + dobro])
            comecos = struct.unpack(">%dH" % (dobro // 2), dados[t + 16 + dobro:t + 16 + 2 * dobro])
            for c, f in zip(comecos, fins):
                cobertos.update(range(c, f + 1))
        elif formato == 12:
            grupos = struct.unpack(">I", dados[t + 12:t + 16])[0]
            for g in range(grupos):
                c, f, _ = struct.unpack(">III", dados[t + 16 + 12 * g:t + 28 + 12 * g])
                cobertos.update(range(c, f + 1))
    return cobertos


def entradas(caminho):
    texto = open(caminho, encoding="utf-8-sig").read()
    return re.findall(r'^msgctxt "(.*)"\nmsgid "(.*)"\nmsgstr "(.*)"$', texto, re.M)


def main():
    pasta = os.path.join(RAIZ, "Localizacao")
    cobertura = set()
    for nome in ("Roboto-Regular.ttf", "Roboto-Bold.ttf", "DroidSansMono.ttf", "DroidSansFallback.ttf"):
        if os.path.exists(FONTES + nome):
            cobertura |= cmap(FONTES + nome)
    problemas = []
    totais = {}
    for arquivo in sorted(os.listdir(pasta)):
        if not arquivo.endswith(".po"):
            continue
        cultura = arquivo[:-3]
        lista = entradas(os.path.join(pasta, arquivo))
        totais[cultura] = len(lista)
        for contexto, original, traducao in lista:
            if cultura == BASE:
                continue
            onde = f"{cultura} {contexto}"
            if not traducao:
                problemas.append(f"{onde}: sem tradução ({original[:50]})")
                continue
            if set(re.findall(r"\{[^}]*\}", original)) != set(re.findall(r"\{[^}]*\}", traducao)):
                problemas.append(f"{onde}: marcadores diferentes ({traducao[:60]})")
            if original.count("\\n") != traducao.count("\\n"):
                problemas.append(f"{onde}: quebra de linha diferente")
            sem_glifo = sorted({c for c in traducao if cobertura and ord(c) not in cobertura and c not in "\n\t"})
            if sem_glifo:
                problemas.append(f"{onde}: sem glifo nas fontes da engine: {ascii(''.join(sem_glifo))}")
    # Texto de tela sem chave de localização: FText::FromString na interface é proibido (vale o LOCTEXT).
    for raiz, _, arquivos in os.walk(os.path.join(RAIZ, "Source", "Quadra")):
        for arquivo in arquivos:
            if not arquivo.endswith((".cpp", ".h")) or arquivo.startswith(("QuadraTestRunner", "QuadraConsole")):
                continue
            for numero, linha in enumerate(open(os.path.join(raiz, arquivo), encoding="utf-8"), 1):
                if "FText::FromString(" in linha:
                    problemas.append(f"{arquivo}:{numero}: FText::FromString na interface (use LOCTEXT ou AsCultureInvariant)")
    for cultura, total in totais.items():
        print(f"{cultura}: {total} textos")
    if problemas:
        for linha in problemas[:60]:
            print(linha.encode("ascii", "backslashreplace").decode())
        print(f"{len(problemas)} problema(s)")
        sys.exit(1)
    print("Traduções conferidas: nada faltando, marcadores e glifos ok.")


if __name__ == "__main__":
    main()

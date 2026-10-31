"""Tabela de textos dos JSON de Data/ para a localização da Unreal.

Os nomes que o jogador lê e que moram nos JSON (zona, prédio, marco, serviço,
escala de renderização, categoria de menu) continuam escritos só lá, em
pt-BR. Este script junta todos numa tabela CSV (chave = "<arquivo>.<id>.nome")
que o jogo registra com LOCTABLE_FROMFILE_GAME e que a coleta de texto leva
para os .po. O C++ procura o nome pela mesma chave (QuadraText::Name).

Saída: Content/Localization/QuadraDados.csv (gerado, fora do git). O
localizar.ps1 e o preparar.ps1 rodam este script antes da coleta.
    python Ferramentas\\textos_dos_dados.py
"""
import csv
import io
import json
import os

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

# (arquivo, lista dentro dele, prefixo da chave). O prefixo é lógico: usina e
# estação de água vêm do utilidades.json mas são "servicos" no jogo, como no C++.
LISTAS = [
    ("estradas.json", "tipos", "estradas"),
    ("zonas.json", "zonas", "zonas"),
    ("predios.json", "tipos", "predios"),
    ("servicos.json", "predios", "servicos"),
    ("utilidades.json", "predios", "servicos"),
    ("progressao.json", "marcos", "progressao"),
    ("graficos.json", "escalas", "graficos"),
    ("terrenos.json", "perfis", "terrenos"),
    ("politica.json", "governos", "governos"),
    ("politica.json", "politicas", "politicas"),
    ("dificuldade.json", "predefinicoes", "dificuldades"),
]


def carregar(nome):
    with open(os.path.join(RAIZ, "Data", nome), encoding="utf-8") as f:
        return json.load(f)


def linhas():
    vistos = {}
    for arquivo, lista, prefixo in LISTAS:
        for item in carregar(arquivo)[lista]:
            if "nome" in item:
                yield f"{prefixo}.{item['id']}.nome", item["nome"], arquivo
    for categoria in carregar("menus.json")["categorias"]:
        yield f"menus.{categoria['id']}.nome", categoria["nome"], "menus.json"
        for item in categoria["itens"]:
            if "nome" in item:
                yield f"menus.{categoria['id']}.{item['id']}.nome", item["nome"], "menus.json"


def gerar(destino=None):
    destino = destino or os.path.join(RAIZ, "Content", "Localization", "QuadraDados.csv")
    os.makedirs(os.path.dirname(destino), exist_ok=True)
    chaves = {}
    saida = io.StringIO()
    escritor = csv.writer(saida, lineterminator="\n")
    escritor.writerow(["Key", "SourceString", "Comment"])
    for chave, texto, arquivo in linhas():
        if chave in chaves and chaves[chave] != texto:
            raise SystemExit(f"chave {chave} com dois textos diferentes ({chaves[chave]!r} e {texto!r})")
        if chave in chaves:
            continue
        chaves[chave] = texto
        escritor.writerow([chave, texto, f"Data/{arquivo}"])
    # Com BOM: o leitor de CSV da Unreal reconhece o UTF-8 por ele.
    with open(destino, "w", encoding="utf-8-sig", newline="") as f:
        f.write(saida.getvalue())
    return destino, len(chaves)


if __name__ == "__main__":
    caminho, total = gerar()
    print(f"{total} textos em {caminho}")

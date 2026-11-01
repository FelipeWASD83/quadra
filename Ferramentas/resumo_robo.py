"""Junta os resumos do jogador-robô de um ciclo em docs/metricas/ciclo-NNN.json e compara com o ciclo anterior.

Uso: python Ferramentas/resumo_robo.py --ciclo 3 [--origem Saved/QuadraRobo/atual] [--fps Saved/QuadraTeste/3440x1440/fpsrobo.txt]
Escreve também docs/metricas/ciclo-NNN.md com a tabela de comparação (é o que vai no CICLOS.md).
"""
import argparse
import json
import sys
import re
from pathlib import Path

PROJETO = Path(__file__).resolve().parent.parent
METRICAS = PROJETO / 'docs' / 'metricas'

# Coluna, rótulo e se mais é melhor (None = só informativo).
CAMPOS = [
    ('populacao', 'população', True),
    ('pico', 'pico', True),
    ('dia_1000', 'dia 1 mil', False),
    ('dia_5000', 'dia 5 mil', False),
    ('maior_estagnacao_dias', 'estagnação (dias)', False),
    ('caixa', 'caixa', True),
    ('felicidade', 'felicidade', True),
    ('aprovacao', 'aprovação', True),
    ('desemprego', 'desemprego', False),
    ('abandonados', 'abandonados', False),
    ('viagem_s', 'viagem (s)', False),
    ('congestionamento', 'congestionamento', False),
    ('cobertura_media', 'cobertura média', True),
    ('avisos', 'avisos', False),
    ('erros', 'erros', False),
    ('ms_por_dia', 'ms por dia', False),
    ('fim_de_jogo', 'fim de jogo', False),
]


def carregar_ciclo(origem: Path, fps: Path | None) -> dict:
    cenarios = {}
    for arquivo in sorted(origem.glob('*.json')):
        dados = json.loads(arquivo.read_text(encoding='utf-8'))
        cobertura = dados.get('cobertura', {})
        dados['cobertura_media'] = round(sum(cobertura.values()) / len(cobertura), 3) if cobertura else 0
        cenarios[dados['cenario']] = dados
    resultado = {'cenarios': cenarios}
    if fps and fps.is_file():
        texto = fps.read_text(encoding='utf-8')
        resultado['fps_robo'] = {k: _numero(v) for k, v in re.findall(r'(\w+)=([^\s]+)', texto)}
    return resultado


def _numero(texto: str):
    try:
        return float(texto.rstrip('%'))
    except ValueError:
        return texto


def _fmt(valor) -> str:
    if isinstance(valor, bool):
        return 'sim' if valor else 'não'
    if isinstance(valor, float):
        return f'{valor:.2f}' if abs(valor) < 100 else f'{valor:.0f}'
    return str(valor)


def tabela(atual: dict, anterior: dict | None) -> str:
    linhas = []
    nomes = list(atual['cenarios'])
    linhas.append('| métrica | ' + ' | '.join(nomes) + ' |')
    linhas.append('|---|' + '---|' * len(nomes))
    for campo, rotulo, _melhor in CAMPOS:
        celulas = []
        for nome in nomes:
            agora = atual['cenarios'][nome].get(campo, '')
            antes = (anterior or {}).get('cenarios', {}).get(nome, {}).get(campo) if anterior else None
            if antes is not None and antes != agora:
                celulas.append(f'{_fmt(antes)} → {_fmt(agora)}')
            else:
                celulas.append(_fmt(agora))
        linhas.append(f'| {rotulo} | ' + ' | '.join(celulas) + ' |')
    fps = atual.get('fps_robo')
    if fps:
        antes = (anterior or {}).get('fps_robo', {})
        partes = []
        for chave in ('fps_media', 'ms_pior1', 'ms_gpu', 'ms_jogo', 'ms_simulacao', 'populacao', 'predios'):
            if chave in fps:
                valor = _fmt(fps[chave])
                if chave in antes and antes[chave] != fps[chave]:
                    valor = f'{_fmt(antes[chave])} → {valor}'
                partes.append(f'{chave} {valor}')
        linhas.append('')
        linhas.append('Benchmark na cidade grande do robô (3440 x 1440, noite com chuva): ' + ', '.join(partes) + '.')
    return '\n'.join(linhas)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--ciclo', type=int, required=True)
    p.add_argument('--origem', default=str(PROJETO / 'Saved' / 'QuadraRobo' / 'atual'))
    p.add_argument('--fps', default=str(PROJETO / 'Saved' / 'QuadraTeste' / '3440x1440' / 'fpsrobo.txt'))
    a = p.parse_args()
    METRICAS.mkdir(parents=True, exist_ok=True)
    atual = carregar_ciclo(Path(a.origem), Path(a.fps))
    atual['ciclo'] = a.ciclo
    anteriores = sorted(n for n in METRICAS.glob('ciclo-*.json') if int(n.stem.split('-')[1]) < a.ciclo)
    anterior = json.loads(anteriores[-1].read_text(encoding='utf-8')) if anteriores else None
    destino = METRICAS / f'ciclo-{a.ciclo:03d}.json'
    destino.write_text(json.dumps(atual, ensure_ascii=False, indent=1), encoding='utf-8')
    texto = tabela(atual, anterior)
    cabecalho = f'Ciclo {a.ciclo}' + (f' (comparado com o ciclo {anterior["ciclo"]})' if anterior else '')
    (METRICAS / f'ciclo-{a.ciclo:03d}.md').write_text(cabecalho + '\n\n' + texto + '\n', encoding='utf-8')
    # O console do PowerShell é cp1252 e não tem a seta da tabela.
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    print(cabecalho)
    print(texto)


if __name__ == '__main__':
    main()

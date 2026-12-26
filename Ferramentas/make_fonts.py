"""Static weights of the interface font, cut from the variable file kept in Ferramentas/fontes (OFL).

Slate reads .ttf straight from Content/Slate. The font has Latin only: Russian and the Asian
languages fall back to the engine fonts (FQuadraUi::Font).
"""
from pathlib import Path

from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Ferramentas" / "fontes" / "AtkinsonHyperlegibleNext.ttf"
WEIGHTS = {"Regular": 450, "Bold": 720}

out = ROOT / "Content" / "Slate"
out.mkdir(parents=True, exist_ok=True)
for name, weight in WEIGHTS.items():
    font = instantiateVariableFont(TTFont(SOURCE), {"wght": weight})
    # Digits with the same width, so a changing number does not shake.
    metrics, cmap, glyf = font["hmtx"].metrics, font.getBestCmap(), font["glyf"]
    digits = [cmap[ord(d)] for d in "0123456789"]
    width = max(metrics[g][0] for g in digits)
    for g in digits:
        shift = (width - metrics[g][0]) // 2
        glyf[g].coordinates.translate((shift, 0))
        glyf[g].recalcBounds(glyf)
        metrics[g] = (width, metrics[g][1] + shift)
    font.save(out / f"Quadra-{name}.ttf")
    print(f"QUADRA Quadra-{name}.ttf  digit width {width}")

"""Roda dentro do editor da Unreal (commandlet pythonscript) e gera os assets do Quadra.

Os materiais são remontados do zero a cada execução, para o .uasset nunca ficar
diferente do que está escrito aqui. O mapa é um mundo vazio (tudo que aparece
nele é montado em C++) e só é criado se ainda não existir. Os sons saem do
gerar_sons.py (sintetizados) e as texturas do gerar_texturas.py (desenhadas por
código); os dois são reimportados a cada execução.
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gerar_sons  # noqa: E402
import gerar_texturas  # noqa: E402
import gerar_musica  # noqa: E402

PASTA_MATERIAIS = "/Game/Quadra/Materiais"
PASTA_MAPAS = "/Game/Quadra/Mapas"
PASTA_SONS = "/Game/Quadra/Sons"
PASTA_TEXTURAS = "/Game/Quadra/Texturas"
CAMINHO_FOLHAS = f"{PASTA_TEXTURAS}/T_Folhas"
CAMINHO_VAT_VAZIA = f"{PASTA_TEXTURAS}/T_VatVazia"
# Sons que tocam em laço (o resto é tiro único).
SONS_EM_LACO = {"S_Ambiente", "A_Industria", "A_Natureza", "A_Noite", "A_Chuva", "A_Vento"}
PASTA_MUSICA = "/Game/Quadra/Musica"

ferramentas = unreal.AssetToolsHelpers.get_asset_tools()
biblioteca = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# Grade antisserrilhada: a espessura da linha é medida em pixels (fwidth), e a
# grade fina some quando a célula fica menor que uns 5 px na tela, e a forte
# quando a quadra de 8 células fica menor que uns 11 px.
CODIGO_GRADE = """
float2 p = (UV - 0.5) * TamanhoPlano;
float2 g = p / TamanhoCelula;
float2 fw = max(fwidth(g), 1e-5);
float2 a = abs(frac(g + 0.5) - 0.5) / fw;
float fina = 1.0 - saturate(min(a.x, a.y) - EspessuraPx * 0.5 + 0.5);
fina *= saturate(1.0 - (max(fw.x, fw.y) - 0.08) / 0.12);

float2 gf = g / CelulasLinhaForte;
float2 fwf = max(fwidth(gf), 1e-5);
float2 af = abs(frac(gf + 0.5) - 0.5) / fwf;
float forte = 1.0 - saturate(min(af.x, af.y) - EspessuraPx * 0.75 + 0.5);
forte *= saturate(1.0 - (max(fwf.x, fwf.y) - 0.03) / 0.06);

float3 c = lerp(CorChao.rgb, CorLinha.rgb, fina);
c = lerp(c, CorLinhaForte.rgb, forte);
float dentro = step(max(abs(p.x), abs(p.y)), MeioMapa);
return lerp(CorFora.rgb, c, dentro);
"""

# Mapa no chão (M6): a posição no mundo vira coordenada da textura da grade de 64 m.
CODIGO_UV_MAPA = """
return W.xy / (2.0 * MeioOverlay) + 0.5;
"""

# Relevo (M7): a cor vem do vértice (inclinação, umidade, beira da água, calculadas em C++) e a
# grade escurece essa cor, medida pela posição no mundo, só dentro do mapa.
CODIGO_GRADE_TERRENO = """
float2 p = W.xy;
float2 g = p / TamanhoCelula;
float2 fw = max(fwidth(g), 1e-5);
float2 a = abs(frac(g + 0.5) - 0.5) / fw;
float fina = 1.0 - saturate(min(a.x, a.y) - EspessuraPx * 0.5 + 0.5);
fina *= saturate(1.0 - (max(fw.x, fw.y) - 0.08) / 0.12);

float2 gf = g / CelulasLinhaForte;
float2 fwf = max(fwidth(gf), 1e-5);
float2 af = abs(frac(gf + 0.5) - 0.5) / fwf;
float forte = 1.0 - saturate(min(af.x, af.y) - EspessuraPx * 0.75 + 0.5);
forte *= saturate(1.0 - (max(fwf.x, fwf.y) - 0.03) / 0.06);

float dentro = step(max(abs(p.x), abs(p.y)), MeioMapa);
float escurece = max(fina * 0.18, forte * 0.32) * ForcaGrade * dentro;
// Manchas de poucos metros: quebram a cor por vértice (8 m) sem textura nenhuma.
float m = sin(p.x * 0.0131 + sin(p.y * 0.0071) * 2.0) * sin(p.y * 0.0113 + sin(p.x * 0.0053) * 2.0);
m += 0.5 * sin((p.x + p.y) * 0.031) * sin((p.x - p.y) * 0.027);
return Base.rgb * (1.0 - escurece) * (1.0 + m * 0.035);
"""

# Value noise shared by every surface (13.0). A custom node cannot declare functions, but it can declare a
# struct with methods. Everything is measured in meters and fades out before it gets smaller than a pixel.
NOISE = """
struct FNoise
{
    float Hash(float2 p) { float3 q = frac(float3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
    float Value(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
    }
    float Fbm(float2 p) { return Value(p) * 0.55 + Value(p * 2.13 + 17.0) * 0.29 + Value(p * 4.31 + 41.0) * 0.16; }
};
FNoise R;
"""

GROUND_LOOK = """
float2 m = W.xy / 100.0;
float px = max(length(ddx(m)), length(ddy(m)));
float nearK = saturate(1.0 - px / 0.22), midK = saturate(1.0 - px / 1.6);
float big = R.Fbm(m / 170.0), mid = R.Fbm(m / 27.0 + 9.0), tuft = R.Fbm(m / 2.4), blade = R.Value(m / 0.22);
float3 c = Base.rgb;
float grass = saturate((c.g - c.r) * 14.0 + 0.35);
// Meadow: darker clumps of taller grass and paler worn spots of a few meters, seen from the usual camera height.
float clump = R.Fbm(m / 5.5 + 23.0), worn = R.Fbm(m / 11.0 + 71.0);
c = lerp(c, c * float3(0.52, 0.72, 0.50), smoothstep(0.50, 0.68, clump) * 0.62 * grass * midK);
c = lerp(c, c * float3(1.42, 1.18, 0.92), smoothstep(0.56, 0.76, worn) * 0.55 * grass * midK);
c = lerp(c, c * float3(1.30, 1.06, 0.72), smoothstep(0.46, 0.72, big) * 0.6);
c = lerp(c, c * float3(0.62, 0.86, 0.58), smoothstep(0.50, 0.74, mid) * 0.55 * grass);
c *= 1.0 + (tuft - 0.5) * 0.8 * midK + (blade - 0.5) * 0.6 * nearK;
"""

# Ground: dry and lush patches, tufts and a small relief for the light, over the vertex colour. The build grid
# only shows while a build tool is in hand (Obra).
CODIGO_GRADE_TERRENO = NOISE + CODIGO_GRADE_TERRENO.split("// Manchas")[0].replace("ForcaGrade * dentro", "ForcaGrade * dentro * Obra") + """
""" + GROUND_LOOK + """
float e = 0.35;
float2 slope = float2(R.Fbm((m + float2(e, 0)) / 2.4) - tuft, R.Fbm((m + float2(0, e)) / 2.4) - tuft) / e;
Relevo = normalize(normalize(N) - float3(slope * 0.42 * midK, 0.0));
return c * (1.0 - escurece);
"""

# Lots (13.0): what the zone cell looks like. K: 0 wild grass (empty lot), 1 lawn, 2 paved, 3 yard of packed
# gravel. With a build tool in hand the zone colour comes over it, with the seam between cells.
CODIGO_LOTE = NOISE + """
float4 Base = float4(0.127, 0.178, 0.063, 1.0);
""" + GROUND_LOOK + """
float3 wild = c;
float2 q = UV * 8.0;
mid = R.Fbm(m / 9.0 + 3.0);
float grain = (tuft - 0.5) * 0.45 * midK + (blade - 0.5) * 0.4 * nearK;
float3 lawn = lerp(float3(0.066, 0.112, 0.032), float3(0.104, 0.146, 0.046), mid) * (1.0 + grain);
float2 slab = abs(frac(q / 2.0) - 0.5) * 2.0;
float joint = smoothstep(0.955, 0.985, max(slab.x, slab.y)) * saturate(1.0 - px / 0.35);
float3 paved = float3(0.335, 0.318, 0.290) * (0.86 + 0.28 * mid) * (1.0 + grain * 0.35) * (1.0 - joint * 0.42);
float3 yard = lerp(float3(0.185, 0.165, 0.140), float3(0.118, 0.112, 0.108), smoothstep(0.35, 0.7, mid)) * (1.0 + grain * 0.8);
c = K < 0.5 ? wild : (K < 1.5 ? lawn : (K < 2.5 ? paved : yard));
float2 rim = abs(UV - 0.5) * 2.0;
float seam = smoothstep(0.88, 0.93, max(rim.x, rim.y));
float top = saturate(normalize(N).z * 4.0 - 2.0);
return lerp(c, C * (1.0 - seam * 0.45), Obra * 0.86 * top);
"""

# Walls of the zone buildings: slab line per floor, light frame around the common window, stains, and a grey
# roof deck instead of a roof with the colour of the wall.
CODIGO_PAREDE = NOISE + """
float3 n = normalize(N);
float parede = 1.0 - saturate(abs(n.z) * 4.0);
float3 t = normalize(float3(-n.y, n.x, 0.0) + 1e-5);
float u = dot(W.xy, t.xy) / 100.0, v = W.z / 100.0;
float2 p = float2(u, v);
float px = max(length(ddx(W)), length(ddy(W))) / 100.0;
float midK = saturate(1.0 - px / 0.6);
float3 c = C;
float2 f = frac(float2(u / Largura, v / Andar));
float janelas = step(0.5, J) * step(J, 1.5) * parede;
float laje = smoothstep(0.045, 0.03, abs(f.y - 0.06)) * saturate(1.0 - px / 0.5);
c = lerp(c, c * 0.70, laje * janelas);
float2 d = max(float2(0.18 - f.x, 0.30 - f.y), float2(f.x - 0.82, f.y - 0.85));
float moldura = step(max(d.x * Largura, d.y * Andar), 0.14) * saturate(1.0 - px / 0.25);
c = lerp(c, lerp(c, float3(0.78, 0.76, 0.72), 0.65), moldura * janelas);
// Walls without windows: brick when the paint is reddish, ribbed metal sheet or concrete panels on the others.
float cega = step(J, 0.5) * parede;
float tijolo = cega * step(1.45, C.r / max(C.b, 0.01));
float2 b = float2(u / 0.42 + floor(v / 0.16) * 0.5, v / 0.16);
float2 bf = frac(b);
float junta = max(smoothstep(0.86, 0.94, bf.y), smoothstep(0.93, 0.97, bf.x));
float perto = saturate(1.0 - px / 0.11);
c *= 1.0 + tijolo * ((R.Hash(floor(b)) - 0.5) * 0.34 * saturate(1.0 - px / 0.2) - junta * 0.30 * perto);
float chapa = cega * (1.0 - tijolo) * step(0.5, frac(dot(C, float3(37.1, 17.3, 53.9))));
float onda = sin(u * 6.2832 / 0.7);
c *= 1.0 + chapa * (onda * 0.17 * saturate(1.0 - px / 0.28) - 0.28 * smoothstep(0.975, 0.99, frac(u / 5.6)) - 0.22 * smoothstep(0.96, 0.985, frac(v / 3.2)));
float painel = cega * (1.0 - tijolo) * (1.0 - chapa);
float2 pf = abs(frac(p / float2(4.0, 2.6)) - 0.5) * 2.0;
c *= 1.0 - painel * 0.32 * max(smoothstep(0.965, 0.985, pf.x), smoothstep(0.95, 0.975, pf.y)) * saturate(1.0 - px / 0.4);
c *= 1.0 + painel * (R.Hash(floor(p / float2(4.0, 2.6))) - 0.5) * 0.12;
c *= 1.0 + (R.Fbm(p / float2(1.4, 5.0)) - 0.5) * 0.20 * parede + (R.Value(p / 0.12) - 0.5) * 0.10 * midK * parede;
float2 g = W.xy / 100.0;
float laje2 = R.Fbm(g / 2.2);
float3 deck = lerp(float3(0.235, 0.228, 0.215), C * 0.55, 0.35) * (0.78 + 0.44 * laje2) * (1.0 + (R.Value(g / 0.15) - 0.5) * 0.25 * midK);
return lerp(c, deck, saturate(n.z * 4.0 - 3.0));
"""

# Everything else of one colour (roofs, trims, props): tile rows on slopes, grit on flat tops, stains on sides.
CODIGO_SOLIDO = NOISE + """
float3 n = normalize(N);
float3 m = W / 100.0;
float px = max(length(ddx(m)), length(ddy(m)));
float midK = saturate(1.0 - px / 0.6);
float3 c = C;
float slope = step(0.25, n.z) * step(n.z, 0.985);
float run = m.z / max(0.2, sqrt(saturate(1.0 - n.z * n.z)));
float across = dot(m.xy, normalize(float2(-n.y, n.x) + 1e-5));
float row = frac(run / 0.38), col = frac(across / 0.30 + floor(run / 0.38) * 0.5);
float tileK = saturate(1.0 - px / 0.22);
c *= 1.0 - slope * tileK * (smoothstep(0.72, 1.0, row) * 0.42 + smoothstep(0.82, 1.0, col) * 0.20);
c *= 1.0 + slope * (R.Hash(float2(floor(run / 0.38), floor(across / 0.30))) - 0.5) * 0.30 * tileK;
c *= 1.0 + (R.Fbm(m.xy / 1.7 + m.z * 0.3) - 0.5) * 0.26 + (R.Value(m.xy / 0.13 + m.z * 3.1) - 0.5) * 0.14 * midK;
return c;
"""

# Roads, sidewalks and bark: patches of older asphalt and grit over the vertex colour.
CODIGO_VIA = NOISE + """
float2 m = W.xy / 100.0;
float px = max(length(ddx(m)), length(ddy(m)));
float midK = saturate(1.0 - px / 0.5);
float patches = R.Fbm(m / 7.0), wear = R.Fbm(m / float2(1.6, 1.6) + 5.0), grit = R.Value(m / 0.07);
return C.rgb * (0.84 + 0.32 * patches) * (1.0 + (wear - 0.5) * 0.22 * midK + (grit - 0.5) * 0.34 * saturate(1.0 - px / 0.09));
"""

# Água (M7): ondas somadas pela posição e pelo tempo viram a normal (no espaço do mundo), e a
# espuma aparece onde o alfa do vértice (profundidade) é pequeno, em faixas que andam.
CODIGO_AGUA_NORMAL = NOISE + """
float2 m = W.xy / 100.0;
float px = max(length(ddx(m)), length(ddy(m)));
float e = 0.25;
float2 a = m / 7.0 + float2(T * 0.09, T * 0.05), b = m / 2.6 - float2(T * 0.13, -T * 0.10);
float h = R.Fbm(a), k = R.Fbm(b);
float2 s = float2(R.Fbm(a + float2(e / 7.0, 0)) - h, R.Fbm(a + float2(0, e / 7.0)) - h) * 1.5;
s += float2(R.Fbm(b + float2(e / 2.6, 0)) - k, R.Fbm(b + float2(0, e / 2.6)) - k) * 0.7 * saturate(1.0 - px / 1.2);
return normalize(float3(-s / e * 0.55, 1.0));
"""

CODIGO_AGUA_COR = """
float2 p = W.xy * 0.01;
float margem = 1.0 - saturate(D * 10.0);
float faixas = 0.5 + 0.5 * sin(p.x * 1.7 + p.y * 1.3 + T * 1.2) * sin(p.y * 2.1 - p.x * 0.7 - T * 0.9);
float espuma = saturate(margem * (0.55 + 0.45 * faixas));
return lerp(C.rgb, float3(0.86, 0.90, 0.90), espuma * 0.75);
"""

PARAMETROS_TERRENO = {
    "TamanhoCelula": 800.0,
    "CelulasLinhaForte": 8.0,
    "MeioMapa": 400000.0,
    "EspessuraPx": 1.2,
    "ForcaGrade": 0.55,
}

PARAMETROS_COR = ["CorChao", "CorLinha", "CorLinhaForte", "CorFora"]
PARAMETROS_NUMERO = {
    "TamanhoPlano": 2400000.0,
    "TamanhoCelula": 800.0,
    "CelulasLinhaForte": 8.0,
    "MeioMapa": 400000.0,
    "EspessuraPx": 1.2,
}


def material_novo(nome):
    """Material vazio: o que já existe perde todos os nós (apagar o asset gera aviso da engine)."""
    caminho = f"{PASTA_MATERIAIS}/{nome}"
    if biblioteca.does_asset_exist(caminho):
        material = biblioteca.load_asset(caminho)
        mel.delete_all_material_expressions(material)
        return material, caminho
    return ferramentas.create_asset(nome, PASTA_MATERIAIS, unreal.Material, unreal.MaterialFactoryNew()), caminho


def custom_node(material, code, description, inputs, x, y, outputs=(), output=None):
    """Custom node with its inputs already wired: {name: node} or {name: (node, pin)}."""
    node = mel.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", output or unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("description", description)
    entradas_custom(node, list(inputs))
    extra = []
    for name, kind in outputs:
        item = unreal.CustomOutput()
        item.set_editor_property("output_name", name)
        item.set_editor_property("output_type", kind)
        extra.append(item)
    if extra:
        node.set_editor_property("additional_outputs", extra)
    for name, source in inputs.items():
        origin, pin = source if isinstance(source, tuple) else (source, "")
        mel.connect_material_expressions(origin, pin, node, name)
    return node


def expression(material, kind, x, y, **props):
    node = mel.create_material_expression(material, getattr(unreal, "MaterialExpression" + kind), x, y)
    for name, value in props.items():
        node.set_editor_property(name, value)
    return node


def aspereza(material, valor, x, y):
    constante = mel.create_material_expression(material, unreal.MaterialExpressionConstant, x, y)
    constante.set_editor_property("r", valor)
    mel.connect_material_property(constante, "", unreal.MaterialProperty.MP_ROUGHNESS)


def criar_material_chao():
    material, caminho = material_novo("M_Chao")

    uv = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, -400)
    grade = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    grade.set_editor_property("code", CODIGO_GRADE)
    grade.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    grade.set_editor_property("description", "Grade")

    nomes = ["UV"] + PARAMETROS_COR + list(PARAMETROS_NUMERO)
    entradas = []
    for nome in nomes:
        entrada = unreal.CustomInput()
        entrada.set_editor_property("input_name", nome)
        entradas.append(entrada)
    grade.set_editor_property("inputs", entradas)

    mel.connect_material_expressions(uv, "", grade, "UV")
    y = -250
    for nome in PARAMETROS_COR:
        cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, y)
        cor.set_editor_property("parameter_name", nome)
        cor.set_editor_property("default_value", unreal.LinearColor(0.3, 0.35, 0.25, 1.0))
        mel.connect_material_expressions(cor, "", grade, nome)
        y += 150
    for nome, padrao in PARAMETROS_NUMERO.items():
        numero = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, y)
        numero.set_editor_property("parameter_name", nome)
        numero.set_editor_property("default_value", padrao)
        mel.connect_material_expressions(numero, "", grade, nome)
        y += 120

    # Textura do mapa (valor, poluição, cobertura...), posta pelo C++ e misturada pela força.
    posicao = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1200, 800)
    meio = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1200, 950)
    meio.set_editor_property("parameter_name", "MeioOverlay")
    meio.set_editor_property("default_value", 400000.0)
    uv_mapa = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -900, 850)
    uv_mapa.set_editor_property("code", CODIGO_UV_MAPA)
    uv_mapa.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    uv_mapa.set_editor_property("description", "UV do mapa")
    entradas_uv = []
    for nome in ["W", "MeioOverlay"]:
        entrada = unreal.CustomInput()
        entrada.set_editor_property("input_name", nome)
        entradas_uv.append(entrada)
    uv_mapa.set_editor_property("inputs", entradas_uv)
    mel.connect_material_expressions(posicao, "", uv_mapa, "W")
    mel.connect_material_expressions(meio, "", uv_mapa, "MeioOverlay")

    textura = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -600, 850)
    textura.set_editor_property("parameter_name", "Overlay")
    textura.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
    mel.connect_material_expressions(uv_mapa, "", textura, "UVs")

    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 1100)
    forca.set_editor_property("parameter_name", "OverlayForca")
    forca.set_editor_property("default_value", 0.0)
    multiplica = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 950)
    mel.connect_material_expressions(textura, "A", multiplica, "A")
    mel.connect_material_expressions(forca, "", multiplica, "B")

    mistura = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -100, 300)
    mel.connect_material_expressions(grade, "", mistura, "A")
    mel.connect_material_expressions(textura, "RGB", mistura, "B")
    mel.connect_material_expressions(multiplica, "", mistura, "Alpha")

    cor_com_clima(material, mistura, "", 0.95, -150, 300)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Chao criado")


def entradas_custom(no, nomes):
    entradas = []
    for nome in nomes:
        entrada = unreal.CustomInput()
        entrada.set_editor_property("input_name", nome)
        entradas.append(entrada)
    no.set_editor_property("inputs", entradas)


def mapa_no_chao(material, y):
    """Textura do mapa (valor, poluição...) pela posição no mundo; devolve o nó da textura e o da força."""
    posicao = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1200, y)
    meio = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1200, y + 150)
    meio.set_editor_property("parameter_name", "MeioOverlay")
    meio.set_editor_property("default_value", 400000.0)
    uv_mapa = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -900, y + 50)
    uv_mapa.set_editor_property("code", CODIGO_UV_MAPA)
    uv_mapa.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    uv_mapa.set_editor_property("description", "UV do mapa")
    entradas_custom(uv_mapa, ["W", "MeioOverlay"])
    mel.connect_material_expressions(posicao, "", uv_mapa, "W")
    mel.connect_material_expressions(meio, "", uv_mapa, "MeioOverlay")
    textura = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -600, y + 50)
    textura.set_editor_property("parameter_name", "Overlay")
    textura.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
    mel.connect_material_expressions(uv_mapa, "", textura, "UVs")
    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, y + 300)
    forca.set_editor_property("parameter_name", "OverlayForca")
    forca.set_editor_property("default_value", 0.0)
    multiplica = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, y + 150)
    mel.connect_material_expressions(textura, "A", multiplica, "A")
    mel.connect_material_expressions(forca, "", multiplica, "B")
    return textura, multiplica


def criar_material_terreno():
    material, caminho = material_novo("M_Terreno")
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -900, -400)
    posicao = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -900, -550)
    grade = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    grade.set_editor_property("code", CODIGO_GRADE_TERRENO)
    grade.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    grade.set_editor_property("description", "Grade no relevo")
    entradas_custom(grade, ["W", "Base", "N", "Obra"] + list(PARAMETROS_TERRENO))
    relevo = unreal.CustomOutput()
    relevo.set_editor_property("output_name", "Relevo")
    relevo.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    grade.set_editor_property("additional_outputs", [relevo])
    material.set_editor_property("tangent_space_normal", False)
    mel.connect_material_expressions(expression(material, "VertexNormalWS", -900, -650), "", grade, "N")
    mel.connect_material_expressions(noite_no_material(material, -900, -750, "Obra"), "", grade, "Obra")
    mel.connect_material_property(grade, "Relevo", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_expressions(posicao, "", grade, "W")
    mel.connect_material_expressions(cor, "", grade, "Base")
    y = -250
    for nome, padrao in PARAMETROS_TERRENO.items():
        numero = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, y)
        numero.set_editor_property("parameter_name", nome)
        numero.set_editor_property("default_value", padrao)
        mel.connect_material_expressions(numero, "", grade, nome)
        y += 120

    textura, multiplica = mapa_no_chao(material, 800)
    mistura = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -100, 300)
    mel.connect_material_expressions(grade, "", mistura, "A")
    mel.connect_material_expressions(textura, "RGB", mistura, "B")
    mel.connect_material_expressions(multiplica, "", mistura, "Alpha")
    cor_com_clima(material, mistura, "", 0.92, -150, 300)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Terreno criado")


def criar_material_agua():
    material, caminho = material_novo("M_Agua")
    # Opaca: a cor do vértice já vem mais escura onde é fundo. Lisa e brilhante, reflete o céu;
    # a normal das ondas vem pronta no espaço do mundo (a malha não tem tangente).
    material.set_editor_property("tangent_space_normal", False)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -900, 0)
    posicao = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -900, 200)
    tempo = mel.create_material_expression(material, unreal.MaterialExpressionTime, -900, 400)

    agua_cor = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -500, 0)
    agua_cor.set_editor_property("code", CODIGO_AGUA_COR)
    agua_cor.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    agua_cor.set_editor_property("description", "Cor e espuma")
    entradas_custom(agua_cor, ["C", "D", "W", "T"])
    mel.connect_material_expressions(cor, "", agua_cor, "C")
    mel.connect_material_expressions(cor, "A", agua_cor, "D")
    mel.connect_material_expressions(posicao, "", agua_cor, "W")
    mel.connect_material_expressions(tempo, "", agua_cor, "T")
    mel.connect_material_property(agua_cor, "", unreal.MaterialProperty.MP_BASE_COLOR)

    ondas = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -500, 300)
    ondas.set_editor_property("code", CODIGO_AGUA_NORMAL)
    ondas.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ondas.set_editor_property("description", "Ondas")
    entradas_custom(ondas, ["W", "T"])
    mel.connect_material_expressions(posicao, "", ondas, "W")
    mel.connect_material_expressions(tempo, "", ondas, "T")
    mel.connect_material_property(ondas, "", unreal.MaterialProperty.MP_NORMAL)
    especular = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -350, 150)
    especular.set_editor_property("r", 0.8)
    mel.connect_material_property(especular, "", unreal.MaterialProperty.MP_SPECULAR)
    aspereza(material, 0.06, -350, 250)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Agua criado")


# Dia e noite (M11): um parâmetro global que o C++ muda conforme o sol.
CAMINHO_MPC = f"{PASTA_MATERIAIS}/MPC_Quadra"


def criar_colecao():
    if biblioteca.does_asset_exist(CAMINHO_MPC):
        colecao = biblioteca.load_asset(CAMINHO_MPC)
    else:
        colecao = ferramentas.create_asset("MPC_Quadra", PASTA_MATERIAIS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    parametros = []
    # Noite (dia e noite), Chuva (o quanto está molhado), Neve (o quanto está coberto) e Obra (ferramenta de
    # construção na mão: aparecem a grade e a cor das zonas), todos de 0 a 1.
    for nome in ("Noite", "Chuva", "Neve", "Obra"):
        parametro = unreal.CollectionScalarParameter()
        parametro.set_editor_property("parameter_name", nome)
        parametro.set_editor_property("default_value", 0.0)
        parametros.append(parametro)
    colecao.set_editor_property("scalar_parameters", parametros)
    # Where the lamps have real lights (13.0): x, y and radius, in Unreal units; the painted pools fade out there.
    postes = unreal.CollectionVectorParameter()
    postes.set_editor_property("parameter_name", "Postes")
    postes.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    colecao.set_editor_property("vector_parameters", [postes])
    biblioteca.save_asset(CAMINHO_MPC)
    unreal.log("QUADRA: colecao MPC_Quadra criada")
    return colecao


def noite_no_material(material, x, y, nome="Noite"):
    no = mel.create_material_expression(material, unreal.MaterialExpressionCollectionParameter, x, y)
    no.set_editor_property("collection", unreal.load_asset(CAMINHO_MPC))
    no.set_editor_property("parameter_name", nome)
    return no


# Clima (M11): chão molhado escurece e brilha; neve cobre o que olha para cima. Molha e Cobre dizem o quanto
# cada material sente (a estrada some menos na neve, que é limpa).
CODIGO_CLIMA = """
float3 n = normalize(N);
float cima = saturate((n.z - 0.2) / 0.35);
float molhado = saturate(Chuva) * Molha;
float3 c = Base * lerp(1.0, 0.6, molhado);
float r = lerp(R, 0.15, molhado * cima);
float neve = saturate(Neve * Cobre) * cima;
c = lerp(c, float3(0.9, 0.92, 0.95), neve);
r = lerp(r, 0.75, neve);
Aspereza = r;
return c;
"""


def cor_com_clima(material, origem, pino, aspereza_valor, x, y, molha=1.0, cobre=1.0, aspereza_no=None):
    """Liga a cor de base e a aspereza passando pelo clima (no lugar de ligar a cor e chamar aspereza)."""
    clima = mel.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    clima.set_editor_property("code", CODIGO_CLIMA)
    clima.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    clima.set_editor_property("description", "Clima")
    entradas_custom(clima, ["Base", "N", "Chuva", "Neve", "R", "Molha", "Cobre"])
    saida = unreal.CustomOutput()
    saida.set_editor_property("output_name", "Aspereza")
    saida.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    clima.set_editor_property("additional_outputs", [saida])
    mel.connect_material_expressions(origem, pino, clima, "Base")
    normal = mel.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, x - 300, y + 100)
    mel.connect_material_expressions(normal, "", clima, "N")
    mel.connect_material_expressions(noite_no_material(material, x - 300, y + 200, "Chuva"), "", clima, "Chuva")
    mel.connect_material_expressions(noite_no_material(material, x - 300, y + 300, "Neve"), "", clima, "Neve")
    for nome, valor, dy in (("R", aspereza_valor, 400), ("Molha", molha, 480), ("Cobre", cobre, 560)):
        if nome == "R" and aspereza_no is not None:
            mel.connect_material_expressions(aspereza_no, "", clima, "R")
            continue
        constante = mel.create_material_expression(material, unreal.MaterialExpressionConstant, x - 300, y + dy)
        constante.set_editor_property("r", valor)
        mel.connect_material_expressions(constante, "", clima, nome)
    mel.connect_material_property(clima, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(clima, "Aspereza", unreal.MaterialProperty.MP_ROUGHNESS)


# Fachada (M11): janelas por andar desenhadas pela posição no mundo, só nas paredes; à noite uma parte
# delas acende (sorteio por janela). Sem textura: a grade sai da conta. Cada peça diz o tipo de janela
# (J: 0 nenhuma, 1 comum, 2 pele de vidro) e se tem luz (L: prédio sem energia ou abandonado fica escuro).
# Atrás do vidro tem uma sala falsa (interior mapping): o raio da câmera entra na célula da janela e
# bate no fundo, no chão, no teto ou numa parede da sala, cada um num tom; a sala acesa vira o brilho.
CODIGO_FACHADA = """
float3 n = normalize(N);
float parede = 1.0 - saturate(abs(n.z) * 4.0);
float3 t = normalize(float3(-n.y, n.x, 0.0) + 1e-5);
float u = dot(W.xy, t.xy) / 100.0;
float v = W.z / 100.0;
float2 cel = float2(u / Largura, v / Andar);
float2 f = frac(cel);
float cortina = step(1.5, J);
float x0 = lerp(0.18, 0.04, cortina);
float y0 = lerp(0.3, 0.06, cortina);
float y1 = lerp(0.85, 0.96, cortina);
float janela = step(x0, f.x) * step(f.x, 1.0 - x0) * step(y0, f.y) * step(f.y, y1) * parede * step(0.5, J);
float2 id = floor(cel) + floor(O.xy / 731.0);
float sorte = frac(sin(dot(id, float2(12.9898, 78.233))) * 43758.5453);
float acesa = step(sorte, Acesas) * janela * L;

float3 V = normalize(W - C);
float3 d = float3(dot(V, t), V.z, -dot(V, n));
d.z = max(d.z, 1e-3);
float2 tam = float2(Largura, Andar);
float2 p = f * tam;
float tx = d.x > 0.0 ? (tam.x - p.x) / d.x : -p.x / min(d.x, -1e-4);
float ty = d.y > 0.0 ? (tam.y - p.y) / d.y : -p.y / min(d.y, -1e-4);
float tz = Fundo / d.z;
float tmin = min(tx, min(ty, tz));
float3 tom = lerp(float3(0.9, 0.8, 0.66), float3(0.66, 0.74, 0.84), frac(sorte * 7.31));
float3 sala = tom * 0.5;
if (tmin == tz)
{
    float2 h = p + d.xy * tz;
    sala = tom * (h.y < 0.9 ? 0.42 : 0.66);
}
else if (tmin == ty)
{
    sala = d.y < 0.0 ? tom * 0.3 : tom * 0.95;
}
sala *= lerp(1.0, 0.6, saturate(tmin / Fundo));
// Blinds and curtains (13.0): some windows have them down to a different height, so the facade is not one pattern.
float quem = frac(sorte * 53.17);
float px = max(length(ddx(W)), length(ddy(W))) / 100.0;
float desce = lerp(y1, y0, frac(sorte * 17.9) * 0.9);
float persiana = step(0.5, quem) * step(desce, f.y) * (1.0 - cortina);
float ripa = 1.0 - 0.22 * step(0.5, frac(v / 0.09)) * saturate(1.0 - px / 0.05);
sala = lerp(sala, lerp(float3(0.82, 0.78, 0.70), float3(0.55, 0.60, 0.66), step(0.8, quem)) * ripa, persiana);
// The glass sits back in the wall: the lintel and one jamb throw a shadow on it.
float fundo = saturate(1.0 - px / 0.25);
float sombra = 1.0 - 0.55 * fundo * (1.0 - cortina) * max(smoothstep(y1 - 0.10, y1, f.y), smoothstep(x0 + 0.07, x0, f.x));
sala *= sombra;
Interior = sala;
Vidro = janela;
float tipo = frac(sorte * 91.7);
float3 lampada = tipo < 0.68 ? float3(1.0, 0.70, 0.38) : (tipo < 0.90 ? float3(1.0, 0.88, 0.70) : float3(0.62, 0.80, 1.0));
return acesa * sala * lampada * lerp(0.45, 1.9, frac(sorte * 37.3));
"""


def criar_material_predio():
    material, caminho = material_novo("M_Predio")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -1100, 0)
    cor.set_editor_property("parameter_name", "Cor")
    cor.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.8, 1.0))
    por_instancia = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -800, 0)
    por_instancia.set_editor_property("data_index", 0)
    mel.connect_material_expressions(cor, "", por_instancia, "DefaultValue")

    posicao = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1100, 200)
    normal = mel.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -1100, 300)
    objeto = mel.create_material_expression(material, unreal.MaterialExpressionObjectPositionWS, -1100, 400)
    fachada = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -700, 250)
    fachada.set_editor_property("code", CODIGO_FACHADA)
    fachada.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    fachada.set_editor_property("description", "Janelas")
    entradas_custom(fachada, ["W", "N", "O", "Largura", "Andar", "Acesas", "J", "L", "C", "Fundo"])
    saidas = []
    for nome, tipo in (("Vidro", unreal.CustomMaterialOutputType.CMOT_FLOAT1), ("Interior", unreal.CustomMaterialOutputType.CMOT_FLOAT3)):
        saida = unreal.CustomOutput()
        saida.set_editor_property("output_name", nome)
        saida.set_editor_property("output_type", tipo)
        saidas.append(saida)
    fachada.set_editor_property("additional_outputs", saidas)
    camera = mel.create_material_expression(material, unreal.MaterialExpressionCameraPositionWS, -1100, 470)
    mel.connect_material_expressions(camera, "", fachada, "C")
    mel.connect_material_expressions(posicao, "", fachada, "W")
    mel.connect_material_expressions(normal, "", fachada, "N")
    mel.connect_material_expressions(objeto, "", fachada, "O")
    for nome, indice, y in (("J", 3, 900), ("L", 4, 1000)):
        dado = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData, -1100, y)
        dado.set_editor_property("data_index", indice)
        um = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -1300, y)
        um.set_editor_property("r", 1.0)
        mel.connect_material_expressions(um, "", dado, "DefaultValue")
        mel.connect_material_expressions(dado, "", fachada, nome)
    y = 550
    for nome, padrao in (("Largura", 3.0), ("Andar", 3.2), ("Acesas", 0.4), ("Fundo", 4.0)):
        numero = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1100, y)
        numero.set_editor_property("parameter_name", nome)
        numero.set_editor_property("default_value", padrao)
        mel.connect_material_expressions(numero, "", fachada, nome)
        y += 110

    # Cor: a parede, e o vidro mais escuro e azulado.
    vidro_cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, -150)
    vidro_cor.set_editor_property("parameter_name", "CorVidro")
    vidro_cor.set_editor_property("default_value", unreal.LinearColor(0.16, 0.2, 0.26, 1.0))
    # De dia a sala aparece apagada atrás do vidro.
    sala_dia = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -500, -250)
    mel.connect_material_expressions(fachada, "Interior", sala_dia, "A")
    escurece = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -700, -300)
    escurece.set_editor_property("r", 0.4)
    mel.connect_material_expressions(escurece, "", sala_dia, "B")
    vidro_final = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -450, -150)
    mel.connect_material_expressions(vidro_cor, "", vidro_final, "A")
    mel.connect_material_expressions(sala_dia, "", vidro_final, "B")
    meio = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -650, -100)
    meio.set_editor_property("r", 0.5)
    mel.connect_material_expressions(meio, "", vidro_final, "Alpha")
    mistura = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -350, 0)
    largura = expression(material, "ScalarParameter", -1100, -500, parameter_name="Largura", default_value=3.0)
    andar = expression(material, "ScalarParameter", -1100, -600, parameter_name="Andar", default_value=3.2)
    tipo_janela = expression(material, "PerInstanceCustomData", -1100, -700, data_index=3)
    mel.connect_material_expressions(expression(material, "Constant", -1300, -700, r=1.0), "", tipo_janela, "DefaultValue")
    parede = custom_node(material, CODIGO_PAREDE, "Parede", {"C": por_instancia, "W": posicao, "N": normal, "J": tipo_janela,
                                                             "Largura": largura, "Andar": andar}, -600, -500)
    mel.connect_material_expressions(parede, "", mistura, "A")
    mel.connect_material_expressions(vidro_final, "", mistura, "B")
    mel.connect_material_expressions(fachada, "Vidro", mistura, "Alpha")
    # Vidro liso, parede fosca: com os reflexos Ultra a janela reflete a rua.
    aspera = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -450, 1350)
    for pino, valor in (("A", 0.75), ("B", 0.08)):
        constante = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -650, 1300 + (0 if pino == "A" else 80))
        constante.set_editor_property("r", valor)
        mel.connect_material_expressions(constante, "", aspera, pino)
    mel.connect_material_expressions(fachada, "Vidro", aspera, "Alpha")
    cor_com_clima(material, mistura, "", 0.75, -150, 1200, molha=0.5, aspereza_no=aspera)

    # Brilho à noite: janela acesa vezes a cor da luz vezes a força vezes o quanto é noite.
    luz = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 700)
    luz.set_editor_property("parameter_name", "CorLuz")
    luz.set_editor_property("default_value", unreal.LinearColor(1.0, 0.72, 0.42, 1.0))
    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, 850)
    forca.set_editor_property("parameter_name", "ForcaLuz")
    forca.set_editor_property("default_value", 2.4)
    noite = noite_no_material(material, -700, 950)
    m1 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -450, 700)
    mel.connect_material_expressions(fachada, "", m1, "A")
    mel.connect_material_expressions(luz, "", m1, "B")
    m2 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 800)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(forca, "", m2, "B")
    m3 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -150, 850)
    mel.connect_material_expressions(m2, "", m3, "A")
    mel.connect_material_expressions(noite, "", m3, "B")
    mel.connect_material_property(m3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Predio criado")


def criar_material_lampada():
    material, caminho = material_novo("M_Lampada")
    # Cabeça do poste de luz: brilha à noite (o corpo usa o M_Solido).
    material.set_editor_property("used_with_instanced_static_meshes", True)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 0)
    cor.set_editor_property("parameter_name", "Cor")
    cor.set_editor_property("default_value", unreal.LinearColor(0.3, 0.3, 0.32, 1.0))
    mel.connect_material_property(cor, "", unreal.MaterialProperty.MP_BASE_COLOR)
    luz = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 200)
    luz.set_editor_property("parameter_name", "CorLuz")
    luz.set_editor_property("default_value", unreal.LinearColor(1.0, 0.85, 0.6, 1.0))
    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 350)
    forca.set_editor_property("parameter_name", "ForcaLuz")
    forca.set_editor_property("default_value", 30.0)
    noite = noite_no_material(material, -600, 450)
    m1 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -350, 250)
    mel.connect_material_expressions(luz, "", m1, "A")
    mel.connect_material_expressions(forca, "", m1, "B")
    m2 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 300)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(noite, "", m2, "B")
    mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    aspereza(material, 0.6, -350, 450)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Lampada criado")


def criar_material_poca_de_luz():
    """Mancha de luz do poste no asfalto: somada por cima, sem luz de verdade (centenas de luzes custam caro)."""
    material, caminho = material_novo("M_PocaDeLuz")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    uv = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    queda = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -650, 0)
    queda.set_editor_property("code", "float d = saturate(1.0 - length(UV - 0.5) * 2.0);\nfloat far = saturate((length(W.xy - Postes.xy) - Postes.z * 0.7) / max(Postes.z * 0.3, 1.0));\nreturn d * d * (Postes.z > 1.0 ? far : 1.0);")
    queda.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    queda.set_editor_property("description", "Queda")
    entradas_custom(queda, ["UV", "W", "Postes"])
    mel.connect_material_expressions(expression(material, "WorldPosition", -900, 120), "", queda, "W")
    mel.connect_material_expressions(noite_no_material(material, -900, 220, "Postes"), "", queda, "Postes")
    mel.connect_material_expressions(uv, "", queda, "UV")
    luz = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -650, 200)
    luz.set_editor_property("parameter_name", "CorLuz")
    luz.set_editor_property("default_value", unreal.LinearColor(1.0, 0.78, 0.5, 1.0))
    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -650, 350)
    forca.set_editor_property("parameter_name", "ForcaLuz")
    forca.set_editor_property("default_value", 0.35)
    noite = noite_no_material(material, -650, 450)
    m1 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -400, 100)
    mel.connect_material_expressions(queda, "", m1, "A")
    mel.connect_material_expressions(luz, "", m1, "B")
    m2 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -250, 200)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(forca, "", m2, "B")
    m3 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 250)
    mel.connect_material_expressions(m2, "", m3, "A")
    mel.connect_material_expressions(noite, "", m3, "B")
    mel.connect_material_property(m3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_PocaDeLuz criado")


def criar_material_sinal():
    material, caminho = material_novo("M_Sinal")
    # Luz de semáforo (M13): a cor vem por instância (vermelho, amarelo, verde) e brilha de dia e de noite.
    material.set_editor_property("used_with_instanced_static_meshes", True)
    por_instancia = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -500, 0)
    por_instancia.set_editor_property("data_index", 0)
    mel.connect_material_property(por_instancia, "", unreal.MaterialProperty.MP_BASE_COLOR)
    forca = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -500, 200)
    forca.set_editor_property("parameter_name", "ForcaLuz")
    forca.set_editor_property("default_value", 12.0)
    m = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -250, 150)
    mel.connect_material_expressions(por_instancia, "", m, "A")
    mel.connect_material_expressions(forca, "", m, "B")
    mel.connect_material_property(m, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    aspereza(material, 0.4, -250, 350)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Sinal criado")


def criar_material_solido():
    material, caminho = material_novo("M_Solido")
    # Prédios e props (M2 em diante) usam a cor por instância; mesh comum usa o parâmetro Cor.
    material.set_editor_property("used_with_instanced_static_meshes", True)

    cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 0)
    cor.set_editor_property("parameter_name", "Cor")
    cor.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.8, 1.0))

    por_instancia = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -350, 0)
    por_instancia.set_editor_property("data_index", 0)
    mel.connect_material_expressions(cor, "", por_instancia, "DefaultValue")

    solido = custom_node(material, CODIGO_SOLIDO, "Superficie", {"C": por_instancia, "W": expression(material, "WorldPosition", -700, 200),
                                                                 "N": expression(material, "VertexNormalWS", -700, 300)}, -300, 100)
    cor_com_clima(material, solido, "", 0.8, -50, 250, molha=0.7)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Solido criado")


def criar_material_vertice():
    material, caminho = material_novo("M_Vertice")
    # Estradas e prévias: a cor vem de cada vértice da malha gerada em C++. Dos dois
    # lados, para a ordem dos triângulos não esconder nada. Também é a casca das árvores (M11).
    material.set_editor_property("two_sided", True)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -350, 0)
    via = custom_node(material, CODIGO_VIA, "Via", {"C": cor, "W": expression(material, "WorldPosition", -500, 150)}, -250, 0)
    cor_com_clima(material, via, "", 0.82, -50, 250, cobre=0.35)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Vertice criado")


def create_lot_material():
    """Zone cells (13.0): grass, lawn, paving or yard; the zone colour only with a build tool in hand."""
    material, path = material_novo("M_Lote")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    colour = expression(material, "PerInstanceCustomData3Vector", -700, 0, data_index=0)
    kind = expression(material, "PerInstanceCustomData", -700, 150, data_index=3)
    lot = custom_node(material, CODIGO_LOTE, "Lote", {
        "C": colour, "K": kind, "UV": expression(material, "TextureCoordinate", -700, 250), "W": expression(material, "WorldPosition", -700, 350),
        "N": expression(material, "VertexNormalWS", -700, 450), "Obra": noite_no_material(material, -700, 550, "Obra")}, -350, 100)
    cor_com_clima(material, lot, "", 0.9, -50, 250)
    # Always lit as flat ground: on a slope the tile is a box and its sides would draw a dark line around each cell.
    material.set_editor_property("tangent_space_normal", False)
    mel.connect_material_property(expression(material, "Constant3Vector", -50, 500, constant=unreal.LinearColor(0, 0, 1, 0)), "", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(material)
    biblioteca.save_asset(path)
    unreal.log("QUADRA: material M_Lote criado")


def importar_texturas():
    tarefas = []
    for nome, caminho in gerar_texturas.gerar().items():
        tarefa = unreal.AssetImportTask()
        tarefa.set_editor_property("filename", caminho)
        tarefa.set_editor_property("destination_path", PASTA_TEXTURAS)
        tarefa.set_editor_property("destination_name", nome)
        tarefa.set_editor_property("automated", True)
        tarefa.set_editor_property("replace_existing", True)
        tarefa.set_editor_property("save", False)
        tarefas.append(tarefa)
    ferramentas.import_asset_tasks(tarefas)
    textura = biblioteca.load_asset(CAMINHO_FOLHAS)
    if not isinstance(textura, unreal.Texture2D):
        unreal.log_error("QUADRA: textura T_Folhas nao importou")
        return
    textura.set_editor_property("srgb", True)
    textura.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    textura.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    biblioteca.save_asset(CAMINHO_FOLHAS)
    vazia = biblioteca.load_asset(CAMINHO_VAT_VAZIA)
    if isinstance(vazia, unreal.Texture2D):
        # Dado, não cor: sem sRGB, sem mipmap, sem filtro.
        vazia.set_editor_property("srgb", False)
        vazia.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        vazia.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        vazia.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        biblioteca.save_asset(CAMINHO_VAT_VAZIA)
    else:
        unreal.log_error("QUADRA: textura T_VatVazia nao importou")
    unreal.log("QUADRA: texturas importadas")


def criar_material_folha():
    """Folhas das árvores (M11): recorte pela textura, dos dois lados; o tom vem da instância e do vértice."""
    material, caminho = material_novo("M_Folha")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("opacity_mask_clip_value", 0.4)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    material.set_editor_property("tangent_space_normal", False)
    textura = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0)
    textura.set_editor_property("parameter_name", "Folhas")
    textura.set_editor_property("texture", unreal.load_asset(CAMINHO_FOLHAS))
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, 300)
    cor.set_editor_property("parameter_name", "Cor")
    cor.set_editor_property("default_value", unreal.LinearColor(0.32, 0.5, 0.22, 1.0))
    por_instancia = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -650, 300)
    por_instancia.set_editor_property("data_index", 0)
    mel.connect_material_expressions(cor, "", por_instancia, "DefaultValue")
    vertice = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -650, 450)
    m1 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -450, 100)
    mel.connect_material_expressions(textura, "RGB", m1, "A")
    mel.connect_material_expressions(por_instancia, "", m1, "B")
    m2 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -250, 200)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(vertice, "RGB", m2, "B")
    # The texture is light (about 0.8): this brings back the colour written in visual.json without the lime edge the sun gave it.
    m3 = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -100, 200)
    mel.connect_material_expressions(m2, "", m3, "A")
    dois = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -250, 350)
    dois.set_editor_property("r", 1.2)
    mel.connect_material_expressions(dois, "", m3, "B")
    cor_com_clima(material, m3, "", 0.85, 0, 200, molha=0.4, cobre=0.8)
    # Foot of this tree in the world: the object position of an instance is the one of the whole batch.
    zero = expression(material, "Constant3Vector", -850, 800, constant=unreal.LinearColor(0, 0, 0, 0))
    tronco = expression(material, "TransformPosition", -650, 800,
                        transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE,
                        transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    mel.connect_material_expressions(zero, "", tronco, "")
    copa = custom_node(material, "return normalize(normalize(W - O - float3(0, 0, 420)) + float3(0, 0, 0.55) + normalize(N) * 0.25);", "Copa",
                       {"W": expression(material, "WorldPosition", -650, 700), "O": tronco,
                        "N": expression(material, "VertexNormalWS", -650, 900)}, -350, 750)
    mel.connect_material_property(copa, "", unreal.MaterialProperty.MP_NORMAL)
    passa = custom_node(material, "return C * float3(1.0, 0.9, 0.45) * 0.38;", "Luz que passa", {"C": m3}, -50, 450)
    mel.connect_material_property(passa, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    mel.connect_material_property(textura, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Folha criado")


# Veículos e pedestres (M11): a textura de animação (VAT) diz quanto cada canto anda em cada quadro;
# a coluna é o número do canto (segundo UV, X) e a linha é o quadro. Entre dois quadros, mistura.
CODIGO_ANIMA = """
float q = max(Quadros, 1.0);
float f = frac(Fase) * q;
float f0 = floor(f);
float f1 = f0 + 1.0;
if (f1 >= q) f1 = 0.0;
float a = f - f0;
float3 o0 = Texture2DSampleLevel(VAT, VATSampler, float2(U.x, (f0 + 0.5) / q), 0).rgb;
float3 o1 = Texture2DSampleLevel(VAT, VATSampler, float2(U.x, (f1 + 0.5) / q), 0).rgb;
return lerp(o0, o1, a);
"""

# Cor do canto: alfa 1 pinta com a cor 1 da instância, alfa 0,5 com a cor 2, alfa 0 fica com a cor escrita.
CODIGO_PINTURA = """
if (A > 0.75) return P1;
if (A > 0.25) return P2;
return VC;
"""

# Faróis (marca 1) e lanternas (marca 2) acendem de noite; vidro (marca 3) brilha mais.
CODIGO_LUZES = """
float3 e = 0;
if (abs(U.y - 1.0) < 0.3) e = float3(1.0, 0.92, 0.78) * (0.2 + Noite * 18.0);
else if (abs(U.y - 2.0) < 0.3) e = float3(1.0, 0.05, 0.03) * (0.3 + Noite * 5.0);
return e * Farol;
"""


def criar_material_animado():
    material, caminho = material_novo("M_Animado")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    uv1 = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -1300, 600)
    uv1.set_editor_property("coordinate_index", 1)
    vat = mel.create_material_expression(material, unreal.MaterialExpressionTextureObjectParameter, -1300, 450)
    vat.set_editor_property("parameter_name", "VAT")
    vat.set_editor_property("texture", unreal.load_asset(CAMINHO_VAT_VAZIA))
    vat.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    quadros = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1300, 750)
    quadros.set_editor_property("parameter_name", "Quadros")
    quadros.set_editor_property("default_value", 16.0)
    fase = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData, -1300, 850)
    fase.set_editor_property("data_index", 3)
    anima = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -950, 600)
    anima.set_editor_property("code", CODIGO_ANIMA)
    anima.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    anima.set_editor_property("description", "Anima")
    entradas_custom(anima, ["VAT", "U", "Fase", "Quadros"])
    mel.connect_material_expressions(vat, "", anima, "VAT")
    mel.connect_material_expressions(uv1, "", anima, "U")
    mel.connect_material_expressions(fase, "", anima, "Fase")
    mel.connect_material_expressions(quadros, "", anima, "Quadros")
    para_mundo = mel.create_material_expression(material, unreal.MaterialExpressionTransform, -650, 600)
    para_mundo.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    para_mundo.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    mel.connect_material_expressions(anima, "", para_mundo, "")
    mel.connect_material_property(para_mundo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    vertice = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -1300, 0)
    cor1 = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -1300, 150)
    cor1.set_editor_property("data_index", 0)
    cor2 = mel.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -1300, 300)
    cor2.set_editor_property("data_index", 4)
    pintura = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -950, 100)
    pintura.set_editor_property("code", CODIGO_PINTURA)
    pintura.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pintura.set_editor_property("description", "Pintura")
    entradas_custom(pintura, ["VC", "A", "P1", "P2"])
    mel.connect_material_expressions(vertice, "", pintura, "VC")
    mel.connect_material_expressions(vertice, "A", pintura, "A")
    mel.connect_material_expressions(cor1, "", pintura, "P1")
    mel.connect_material_expressions(cor2, "", pintura, "P2")
    mel.connect_material_property(pintura, "", unreal.MaterialProperty.MP_BASE_COLOR)

    noite = noite_no_material(material, -1300, 1000)
    luzes = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -950, 950)
    luzes.set_editor_property("code", CODIGO_LUZES)
    luzes.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    luzes.set_editor_property("description", "Luzes")
    entradas_custom(luzes, ["U", "Noite", "Farol"])
    mel.connect_material_expressions(expression(material, "ScalarParameter", -1300, 1100, parameter_name="Farol", default_value=1.0), "", luzes, "Farol")
    mel.connect_material_expressions(uv1, "", luzes, "U")
    mel.connect_material_expressions(noite, "", luzes, "Noite")
    mel.connect_material_property(luzes, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    aspereza_vidro = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -950, 350)
    aspereza_vidro.set_editor_property("code", "return abs(U.y - 3.0) < 0.3 ? 0.12 : 0.55;")
    aspereza_vidro.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    aspereza_vidro.set_editor_property("description", "Aspereza")
    entradas_custom(aspereza_vidro, ["U"])
    mel.connect_material_expressions(uv1, "", aspereza_vidro, "U")
    mel.connect_material_property(aspereza_vidro, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Animado criado")


CODIGO_QUEDA = """
float c = VC.g;
float nc = frac(c - T * Velocidade / max(Altura, 1.0));
float dz = (nc - c) * Altura;
float2 balanco = Balanco * float2(sin(T * 1.3 + VC.b * 6.283), cos(T * 1.1 + VC.b * 6.283));
return float3(-dz * Inclinacao + balanco.x, balanco.y, dz);
"""


def criar_material_precipitacao():
    material, caminho = material_novo("M_Precipitacao")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    vertice = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -1000, 0)
    tempo = mel.create_material_expression(material, unreal.MaterialExpressionTime, -1000, 150)
    parametros = {}
    y = 250
    for nome, padrao in (("Velocidade", 900.0), ("Altura", 2400.0), ("Inclinacao", 0.0), ("Balanco", 0.0), ("Intensidade", 1.0), ("Opacidade", 0.4)):
        no = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -1000, y)
        no.set_editor_property("parameter_name", nome)
        no.set_editor_property("default_value", padrao)
        parametros[nome] = no
        y += 90
    queda = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -650, 200)
    queda.set_editor_property("code", CODIGO_QUEDA)
    queda.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    queda.set_editor_property("description", "Queda")
    entradas_custom(queda, ["VC", "T", "Velocidade", "Altura", "Inclinacao", "Balanco"])
    mel.connect_material_expressions(vertice, "", queda, "VC")
    mel.connect_material_expressions(tempo, "", queda, "T")
    for nome in ("Velocidade", "Altura", "Inclinacao", "Balanco"):
        mel.connect_material_expressions(parametros[nome], "", queda, nome)
    mel.connect_material_property(queda, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    # Pouca chuva: só aparecem as gotas com o sorteio (vermelho) abaixo da intensidade.
    mostra = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -650, 600)
    mostra.set_editor_property("code", "return step(VC.r, Intensidade) * Opacidade;")
    mostra.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    mostra.set_editor_property("description", "Mostra")
    entradas_custom(mostra, ["VC", "Intensidade", "Opacidade"])
    mel.connect_material_expressions(vertice, "", mostra, "VC")
    mel.connect_material_expressions(parametros["Intensidade"], "", mostra, "Intensidade")
    mel.connect_material_expressions(parametros["Opacidade"], "", mostra, "Opacidade")
    mel.connect_material_property(mostra, "", unreal.MaterialProperty.MP_OPACITY)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -650, 800)
    cor.set_editor_property("parameter_name", "Cor")
    cor.set_editor_property("default_value", unreal.LinearColor(0.8, 0.85, 0.9, 1.0))
    # De noite a gota só aparece de leve.
    noite = noite_no_material(material, -650, 950)
    escurece = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -350, 850)
    escurece.set_editor_property("code", "return C * lerp(1.0, 0.18, Noite);")
    escurece.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    entradas_custom(escurece, ["C", "Noite"])
    mel.connect_material_expressions(cor, "", escurece, "C")
    mel.connect_material_expressions(noite, "", escurece, "Noite")
    mel.connect_material_property(escurece, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Precipitacao criado")


def criar_mapa():
    caminho = f"{PASTA_MAPAS}/Cidade"
    if biblioteca.does_asset_exist(caminho):
        unreal.log("QUADRA: mapa Cidade ja existe")
        return
    ferramentas.create_asset("Cidade", PASTA_MAPAS, unreal.World, unreal.WorldFactory())
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: mapa Cidade criado")


def importar_sons():
    tarefas = []
    for nome, caminho in gerar_sons.gerar().items():
        tarefa = unreal.AssetImportTask()
        tarefa.set_editor_property("filename", caminho)
        tarefa.set_editor_property("destination_path", PASTA_SONS)
        tarefa.set_editor_property("destination_name", nome)
        tarefa.set_editor_property("automated", True)
        tarefa.set_editor_property("replace_existing", True)
        tarefa.set_editor_property("save", False)
        tarefas.append(tarefa)
    ferramentas.import_asset_tasks(tarefas)
    for nome in gerar_sons.SONS:
        caminho = f"{PASTA_SONS}/{nome}"
        som = biblioteca.load_asset(caminho)
        if not isinstance(som, unreal.SoundWave):
            unreal.log_error(f"QUADRA: som {nome} nao importou")
            continue
        som.set_editor_property("looping", nome in SONS_EM_LACO)
        biblioteca.save_asset(caminho)
    unreal.log(f"QUADRA: {len(gerar_sons.SONS)} sons importados")


def importar_musica():
    """Faixas do gerar_musica.py (só as que mudaram são renderizadas de novo). Tocam em laço (a cauda da faixa volta para o começo); quem conta as voltas e troca de faixa é o jogo."""
    tarefas = []
    faixas = gerar_musica.gerar()
    for nome, caminho in faixas.items():
        tarefa = unreal.AssetImportTask()
        tarefa.set_editor_property("filename", caminho)
        tarefa.set_editor_property("destination_path", PASTA_MUSICA)
        tarefa.set_editor_property("destination_name", nome)
        tarefa.set_editor_property("automated", True)
        tarefa.set_editor_property("replace_existing", True)
        tarefa.set_editor_property("save", False)
        tarefas.append(tarefa)
    ferramentas.import_asset_tasks(tarefas)
    for nome in faixas:
        caminho = f"{PASTA_MUSICA}/{nome}"
        som = biblioteca.load_asset(caminho)
        if not isinstance(som, unreal.SoundWave):
            unreal.log_error(f"QUADRA: faixa {nome} nao importou")
            continue
        som.set_editor_property("looping", True)
        biblioteca.save_asset(caminho)
    unreal.log(f"QUADRA: {len(faixas)} faixas de musica importadas")


importar_texturas()
criar_colecao()
criar_material_chao()
criar_material_solido()
criar_material_predio()
criar_material_lampada()
criar_material_sinal()
criar_material_poca_de_luz()
criar_material_vertice()
create_lot_material()
criar_material_folha()
criar_material_animado()
criar_material_precipitacao()
criar_material_terreno()
criar_material_agua()
criar_mapa()
if not os.environ.get("QUADRA_ONLY_MATERIALS"):  # quick pass while tuning a look
    importar_sons()
    importar_musica()
unreal.log("QUADRA: conteudo pronto")

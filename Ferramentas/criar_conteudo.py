"""Roda dentro do editor da Unreal (commandlet pythonscript) e gera os assets do Quadra.

Os materiais são remontados do zero a cada execução, para o .uasset nunca ficar
diferente do que está escrito aqui. O mapa é um mundo vazio (tudo que aparece
nele é montado em C++) e só é criado se ainda não existir. Os sons saem do
gerar_sons.py (sintetizados) e são reimportados a cada execução.
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gerar_sons  # noqa: E402

PASTA_MATERIAIS = "/Game/Quadra/Materiais"
PASTA_MAPAS = "/Game/Quadra/Mapas"
PASTA_SONS = "/Game/Quadra/Sons"
# Sons que tocam em laço (o resto é tiro único).
SONS_EM_LACO = {"S_Ambiente"}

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

    mel.connect_material_property(mistura, "", unreal.MaterialProperty.MP_BASE_COLOR)
    aspereza(material, 0.95, -300, 300)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Chao criado")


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

    mel.connect_material_property(por_instancia, "", unreal.MaterialProperty.MP_BASE_COLOR)
    aspereza(material, 0.8, -350, 250)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Solido criado")


def criar_material_vertice():
    material, caminho = material_novo("M_Vertice")
    # Estradas e prévias: a cor vem de cada vértice da malha gerada em C++. Dos dois
    # lados, para a ordem dos triângulos não esconder nada.
    material.set_editor_property("two_sided", True)
    cor = mel.create_material_expression(material, unreal.MaterialExpressionVertexColor, -350, 0)
    mel.connect_material_property(cor, "", unreal.MaterialProperty.MP_BASE_COLOR)
    aspereza(material, 0.9, -350, 250)
    mel.recompile_material(material)
    biblioteca.save_asset(caminho)
    unreal.log("QUADRA: material M_Vertice criado")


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


criar_material_chao()
criar_material_solido()
criar_material_vertice()
criar_mapa()
importar_sons()
unreal.log("QUADRA: conteudo pronto")

# BimKernel (`BimKernel.apx`) — v4.1.0

[![Release](https://img.shields.io/badge/Release-v4.1.0-brightgreen?style=for-the-badge&logo=github)](https://github.com/yan-fab/bim-kernel/releases/tag/v4.1.0)
[![Archicad 30 & 29](https://img.shields.io/badge/Archicad-30%20%7C%2029-0066CC?style=for-the-badge&logo=archicad)](https://graphisoft.com/downloads/archicad)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%20%7C%20ACAPI%20DevKit%2030%20%26%2029-00599C?style=for-the-badge&logo=cplusplus)](https://archicadapi.graphisoft.com/)
[![Python SDK](https://img.shields.io/badge/Python%20SDK-v4.1.0-3776AB?style=for-the-badge&logo=python)](./python/bim_kernel.py)
[![Commands](https://img.shields.io/badge/Native%20Commands-39-2EA44F?style=for-the-badge)](./Src/AddOnMain.cpp)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg?style=for-the-badge)](./LICENSE.md)

**BimKernel v4.1.0** (`BimKernel.apx`) é um Kernel Nativo C++20 e SDK Python de automação total para **Graphisoft Archicad 30 e Archicad 29**. Expõe **39 comandos nativos ACAPI** diretamente sob o namespace `"BimKernel"` via `ACAPI_AddOnAddOnCommunication_InstallAddOnCommandHandler`, superando todas as limitações da API JSON nativa do Archicad.

---

## O Que Há de Novo na v4.1.0

- **Segurança GDL Anti-Crash (`ApplyGDLParamUpdates` / `GetSetGDLParameters`)**: Bloqueio de escrita escalar em parâmetros `API_ParArray` e separadores, normalização automática de `APIParT_Boolean` (`0/1`), resolução de superfícies por nome (`valueStr`) em `APIParT_Mater` e retorno dos campos `type` e `isArray` na inspeção.
- **Layers Novos Sempre Visíveis nas Combinações de Vegetais**: `FindOrCreateLayerByName` registra automaticamente camadas criadas via API como visíveis em todas as `API_LayerCombID` existentes (`MakeLayerVisibleInAllCombinations`), eliminando viewports vazios em pranchas.
- **Sincronização 3D de Portas e Janelas + Aliases de Schema**: `CreateNativeElements` sincroniza automaticamente `A`, `B`, `ac_wallhole_*`, `ac_reveal_*` e `ac_unit_*` com `width`/`height` e aceita aliases (`layer`/`layerName`, `wallGuid`/`ownerGuid`, `roomNo`/`roomNoStr`).
- **Validação de Superfícies GDL (`CreateEmbeddedObject`)**: Verifica todos os `MATERIAL "..."` do `script3D` contra o projeto ativo e retorna `missingSurfaces` para evitar geometria verde neon.
- **`DetectClashes` C++ Aprimorado**: Ignora falsos positivos de `Door`/`Window` contra sua própria parede hospedeira (`ignoreHosted=true`), deduplica pares simétricos (`W×W`, `C×C`) e suporta `toleranceXY` / `toleranceZ` independentes.
- **`DirectExport` Seguro**: Valida o código de retorno de `ACAPI_View_GoToView` antes de salvar.

---

## O Que Há de Novo na v4.0.0

### 1. Correção Integral de Bugs, Vazamentos de Memória e Conflitos `.apx`
- **Correção de Máscara `API_SlabType`**: Corrigido bug em `ModifyElementsGeometry` onde `modelElemStructureType` usava máscara `API_WallType` ao atribuir composições a lajes (`API_SlabID`).
- **Zero Memory Leaks**: Eliminados todos os vazamentos de `IO::Location*` em `ManageHotlinks` e de `modelViewOpt` / `dimPrefs` em `ManageNavigatorViews` (`DisposeNavigatorViewPtrs`).
- **UTF-16 Nativo Sem Corrupção de Acentos**: Substituídas conversões `GS::snuprintf` em buffers `GS::uchar_t[]` por `CopyUniToUCharBuf` (suporte perfeito a `Ç, Ã, É, Ô, Ø` em pranchas, cortes e zonas) e gerenciamento RAII de bancos de dados (`DatabaseSwitcher`).
- **Timeouts Configuráveis no Python SDK**: Removido o limite global rígido de `15s` em `bim_kernel.py` (`120s` padrão e `300s` para exportações IFC/PDF/STL/OBJ pesadas) e unificado `superquadra_kernel.py` como shim compatível.
- **Instalador Anti-Colisão de MDID**: `instalar_extensao.bat` agora limpa automaticamente cópias legadas (`SuperquadraAutomation.apx` e pastas antigas em `ProgramData`) garantindo instância única sem conflito de `MDID`.

### 2. Expansão Paramétrica dos Comandos Existentes (#1–#23)
- **Pilares e Vigas (`Column` & `Beam`)**: Suporte completo a seção transversal (`width`, `depth`, `isCircular`), `buildingMaterial` e Perfis Complexos (`profileName`) via `API_AssemblySegmentData`.
- **Esquadrias, Objetos e Luminárias (`Door`, `Window`, `Object`, `Lamp`)**: Seleção direta de item da biblioteca por nome (`libPartName`) com recarga automática de parâmetros default e injeção inline de `gdlParams` na criação.
- **Polígonos com Furos e Arcos Curvos**: `Slab`, `Roof`, `Mesh`, `Zone` e `Hatch` suportam múltiplos contornos internos (`holes` — pátios, shafts, vazios de escada) e arestas curvas (`arcs` / `arcAngleDeg`).
- **Layout Book Avançado**: Criação de pastas/subconjuntos (`createSubset`), atualização forçada de desenhos (`updateDrawings`) e recorte poligonal (`cropPolygon`) em `PlaceDrawingOnLayout` / `ManageLayouts`.

### 3. 16 Novos Domínios de Comandos Nativos C++ (#24–#39)
Cobertura completa de Cortes/Elevações, Detalhes/Worksheets, Desenho 2D + Imagens PNG/JPG, Cotas Associativas, Rótulos/Autotextos do Carimbo, Criação de `.gsm` na Biblioteca Embutida, `API_OpeningID`, `CurtainWall`/`Stair`/`Railing`/`Shell` (Abóbadas e Cúpulas)/`Morph`/`Skylight`/`PolyRoof`, Perfis Complexos, Câmera 3D/Sol, Exportador Nativo `.OBJ` + `.MTL` / `.STL` Binário, Padrões Gráficos, Renovação/Sobreposições, Seleção/Grupos, Quantitativos QTO e Detecção de Clashes 3D!

---

## Catálogo Completo — 39 Comandos C++ Nativos (`BimKernel.*`)

| # | Comando (`BimKernel.*`) | Domínio | Descrição |
| :-: | :--- | :--- | :--- |
| **1** | `Ping` | Diagnóstico | Versão (`4.1.0`), build do Archicad, janela ativa e lista dos 39 comandos. |
| **2** | `ChangeElementsLayer` | Camadas | Move elementos para camada alvo (cria automaticamente se não existir). |
| **3** | `ManageHotlinks` | Hotlinks | `list`, `import` (`.mod`/`.pln`/`.ifc` com translação + rotação), `break`, `delete`. |
| **4** | `DeleteElements` | Edição | Exclusão em lote transacional em qualquer banco de dados (Planta, Corte, Detalhe, Layout). |
| **5** | `ListLayers` | Camadas | Lista todas as camadas com índice, GUID, `locked` e `hidden`. |
| **6** | `ModifyLayersState` | Camadas | Cria, bloqueia/desbloqueia, exibe/oculta ou exclui camadas em lote. |
| **7** | `PublishSet` | Publicação | Dispara exportação nativa de conjuntos do Publisher (PDF, DWG, IFC, BIMx). |
| **8** | `ListLayoutDatabases` | Layouts | Lista rápida de todas as pranchas do Layout Book. |
| **9** | `PlaceDrawingOnLayout` | Layouts | Posiciona vistas nas pranchas com escala, âncora, rotação, nome e `cropPolygon`. |
| **10** | `ManageLayouts` | Layouts | Ciclo completo: `list`, `listMasters`, `get`, `create`, `createSubset`, `modify`, `delete`, `goTo`, `listDrawings`, `modifyDrawing`, `deleteDrawing`, `updateDrawings`. |
| **11** | `SetFloorPlanCutPlane` | Vistas | Define plano de corte global da planta (`currCutLevel`, `topCutLevel`, `bottomCutLevel`). |
| **12** | `SolidElementOperations` | Booleano 3D | Vínculos SEO (`substract`, `substract_upward`, `substract_downward`, `intersect`, `add`). |
| **13** | `ModifyElementsGeometry` | Geometria | Transformações (`drag`, `elevate`, `rotate`, `mirror`, `scale`) e edição paramétrica de seções/polígonos/materiais. |
| **14** | `CreateNativeElements` | Modelagem BIM | Criação em lote de `Wall`, `Column`, `Beam`, `Door`, `Window`, `Object`, `Lamp`, `Slab`, `Roof`, `Mesh`, `Zone`, `Text` com furos, arcos, seções e GDL inline. |
| **15** | `GetSetGDLParameters` | GDL | Lê/altera parâmetros `API_AddParType` e scripts 2D/3D em Objetos, Portas, Janelas, Zenitais e Luminárias. |
| **16** | `DatabaseAndViewControl` | Kernel | `rebuild`, `redraw`, `save`, `saveAs` e `switchDatabase`. |
| **17** | `ModifyBuildingMaterials` | Atributos | Lista, cria e edita Materiais de Construção (`connPriority`, `cutFill`, penas e superfície). |
| **18** | `ManageComposites` | Atributos | Lista, cria e edita Composições multicamada (`API_CompWallID`). |
| **19** | `ManageSurfaces` | Atributos | Lista, cria e edita Superfícies 3D (`API_MaterialID`: RGB, transparência, brilho, trama vetorial). |
| **20** | `ManageStories` | Pavimentos | `list`, `goTo`, `insAbove`, `insBelow`, `setHeight`, `setElevation`, `rename`, `delete`. |
| **21** | `InspectElements` | Telemetria | Inspeção em lote de 38 tipos com Bounding Box 3D, seções de pilares/vigas, `libPartName` e `includePolygons`. |
| **22** | `ManageNavigatorViews` | Navegador | Lista vistas públicas, navega (`goTo`) e configura combinação de vegetais, MVO, conjunto de penas e escala. |
| **23** | `DirectExport` | Exportação | Exporta diretamente `ifc`, `pdf`, `pla`, `pln`, `png`, `jpg`, `tiff`, `bmp`, `saf` (com `viewGuid` opcional). |
| **24** | `ManageSectionsAndElevations` | Documentação | Lista, cria marcadores/bancos de Corte (`Section`) e Fachada (`Elevation`), navega e exclui. |
| **25** | `ManageDetailsAndWorksheets` | Documentação | Cria, lista, renomeia, navega e exclui Detalhes (`Detail`) e Folhas de Trabalho (`Worksheet`) independentes. |
| **26** | `Manage2DDrafting` | Desenho 2D | Cria `Line`, `PolyLine`, `Arc`, `Circle`, `Spline`, `Hatch` (com furos), `Text` e imagens embutidas `Picture` (PNG/JPG) em qualquer vista/prancha! |
| **27** | `ManageDimensions` | Cotagem | Cria cadeias de cotas lineares (`API_DimensionID`, estáticas ou associativas) e cotas de nível (`API_LevelDimensionID`). |
| **28** | `ManageLabelsAndAutotext` | Anotação | Cria Rótulos (`API_LabelID` com linha de chamada) e lê/preenche Autotextos do Projeto/Carimbo (`listAutoTexts`, `setAutoTexts`). |
| **29** | `ManageLibraryParts` | Biblioteca GDL | Busca peças `.gsm` carregadas, inspeciona parâmetros default e **compila novos objetos `.gsm` direto na Biblioteca Embutida** (`createEmbeddedObject`). |
| **30** | `ManageOpenings` | Aberturas BIM | Cria furos estruturais/MEP nativos (`ACAPI::Element::OpeningDefault`: retangulares, circulares ou poligonais) em paredes, lajes e vigas. |
| **31** | `ManageAdvancedBIMElements` | BIM Avançado | Cria `CurtainWall` (pele de vidro/muxarabi), `Stair`, `Railing`, `Shell` (arcos/abóbadas extrudadas e cúpulas), `Morph` sólido (`vertices` + `faces`), `Skylight` e `PolyRoof`. |
| **32** | `ManageComplexProfiles` | Perfis | Lista Perfis Complexos (`API_ProfileID`) e aplica perfis metálicos/molduras a Paredes, Vigas e Pilares. |
| **33** | `Manage3DViewAndCamera` | Câmera 3D | Lê/define câmera perspectiva (3 pontos ou 2 pontos), projeção isométrica/axonométrica, ângulo solar (`sunAzimuthDeg`/`sunAltitudeDeg`) e Marquee 3D. |
| **34** | `Export3DMeshGeometry` | Malha 3D / Maquete | Exportador C++ ultrarrápido direto do `3D Manager` para **`.obj` + `.mtl`** ou **`.stl` binário** com fator de escala (ex.: impressão 3D 1:200 / 1:500 ou Rhino). |
| **35** | `ManageGraphicStandards` | Padrões Gráficos | Lista e cria Combinações de Vegetais (`createLayerCombination`) e consulta Tramas, Tipos de Linha, Tabelas de Penas e MVOs. |
| **36** | `ManageRenovationAndOverrides` | Renovação | Define status de renovação (`Existing`, `ToBeDemolished`, `New`) e lista Combinações de Sobreposição Gráfica. |
| **37** | `ManageSelectionAndGroups` | Seleção / Grupos | Lê/altera seleção ativa, aplica Zoom em elementos (`zoomToElements`) e cria/suspende Grupos (`ACAPI_Grouping_CreateGroup`). |
| **38** | `QueryQuantitiesAndProperties` | Orçamento / QTO | Extrai volumes líquidos/brutos, áreas, perímetros e comprimentos (`ACAPI_Element_GetQuantities`) e propriedades BIM avaliadas. |
| **39** | `DetectClashes` | Coordenação | Detector C++ de interferências geométricas 3D (AABB + `toleranceXY`/`toleranceZ`, `clearanceZ`, `ignoreHosted=true` e deduplicação de pares). |

---

## Quick Start (Python SDK v4.1.0)

```python
import bim_kernel as bk

# 1. Verificar conexão com Archicad 30 / 29
print(bk.ping())  # -> version: "4.1.0", 39 commands active

# 2. Detectar clashes 3D (ignorando aberturas na própria parede hospedeira)
res = bk.detect_clashes(
    types_a=["Wall", "Column", "Beam"],
    types_b=["Wall", "Column", "Beam", "Slab"],
    tolerance_xy=0.003,
    tolerance_z=0.003,
    ignore_hosted=True,
)
print("Clashes:", res["clashCount"])
```

---

## Download, Compilação e Instalação

### Download dos Binários Prontos (Release `v4.1.0`)
Baixe diretamente em [Releases — v4.1.0](https://github.com/yan-fab/bim-kernel/releases/tag/v4.1.0):
- `BimKernel_AC30.apx` — Archicad 30 (Release x64)
- `BimKernel_AC29.apx` — Archicad 29 (Release x64)

### Compilar Binários Release (Archicad 30 e Archicad 29)
```powershell
python Tools/BuildAddOn.py -c config.json -v 30 29 -b Release
```

### Instalar sem Conflitos
Feche o Archicad e execute `instalar_extensao.bat` — remove automaticamente instalações duplicadas antigas e instala o `BimKernel.apx` (`v4.1.0`) no Archicad 30 e/ou Archicad 29.

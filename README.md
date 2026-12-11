# BimKernel (`BimKernel.apx`) — v4.1.0

[![Release](https://img.shields.io/badge/Release-v4.1.0-brightgreen?style=for-the-badge&logo=github)](https://github.com/yan-fab/bim-kernel/releases/tag/v4.1.0)
[![Archicad 30 & 29](https://img.shields.io/badge/Archicad-30%20%7C%2029-0066CC?style=for-the-badge&logo=archicad)](https://graphisoft.com/downloads/archicad)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%20%7C%20ACAPI%20DevKit%2030%20%26%2029-00599C?style=for-the-badge&logo=cplusplus)](https://archicadapi.graphisoft.com/)
[![Python SDK](https://img.shields.io/badge/Python%20SDK-v4.1.0-3776AB?style=for-the-badge&logo=python)](./python/bim_kernel.py)
[![Commands](https://img.shields.io/badge/Native%20Commands-39-2EA44F?style=for-the-badge)](./Src/AddOnMain.cpp)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg?style=for-the-badge)](./LICENSE.md)

**BimKernel v4.1.0** (`BimKernel.apx`) is a native C++20 Kernel Extension and Python SDK for full headless BIM automation in **Graphisoft Archicad 30 and Archicad 29**. It exposes **39 native ACAPI commands** under the `"BimKernel"` namespace via `ACAPI_AddOnAddOnCommunication_InstallAddOnCommandHandler`, overcoming the limitations of Archicad's built-in JSON API.

---

## What's New in v4.1.0

- **Crash-Safe GDL Parameter Updates (`ApplyGDLParamUpdates` / `GetSetGDLParameters`)**: Guards against scalar writes to `API_ParArray` and separator parameters, normalizes `APIParT_Boolean` values (`0/1`), resolves surface names (`valueStr`) directly for `APIParT_Mater`, and returns human-readable `type` and `isArray` metadata.
- **Auto-Visible Layers Across All Layer Combinations**: `FindOrCreateLayerByName` automatically registers newly created layers as visible in every existing `API_LayerCombID` (`MakeLayerVisibleInAllCombinations`), preventing empty layout viewports.
- **3D Opening Dimension Sync & Schema Aliases**: `CreateNativeElements` automatically syncs `A`, `B`, `ac_wallhole_*`, `ac_reveal_*`, and `ac_unit_*` with `width`/`height` on Doors and Windows, and accepts aliases (`layer`/`layerName`, `wallGuid`/`ownerGuid`, `roomNo`/`roomNoStr`).
- **GDL Surface Validation (`CreateEmbeddedObject`)**: Scans `MATERIAL "..."` statements in `script3D` against the active project's surface catalog and returns `missingSurfaces` warnings to prevent neon-green fallback geometry.
- **Enhanced C++ `DetectClashes`**: Automatically skips false positives between `Door`/`Window` and their host wall (`ignoreHosted=true`), deduplicates symmetric pairs (`Wall×Wall`, `Column×Column`), and supports independent `toleranceXY` and `toleranceZ`.
- **Safer `DirectExport`**: Validates the return code of `ACAPI_View_GoToView` before triggering save operations.

---

## What's New in v4.0.0

### 1. Core Bug Fixes, Zero Memory Leaks & Anti-Collision Installer
- **`API_SlabType` Mask Fix**: Fixed `ModifyElementsGeometry` using an `API_WallType` mask when assigning composites to slabs (`API_SlabID`).
- **Zero Memory Leaks**: Eliminated `IO::Location*` leaks in `ManageHotlinks` and `modelViewOpt`/`dimPrefs` leaks in `ManageNavigatorViews` (`DisposeNavigatorViewPtrs`).
- **Native UTF-16 Support & RAII Database Switching**: Replaced `GS::snuprintf` on `GS::uchar_t[]` buffers with `CopyUniToUCharBuf` for full Unicode support, and added RAII database restoration (`DatabaseSwitcher`).
- **Configurable Python SDK Timeouts**: Removed the hardcoded 15s timeout (`120s` default, `300s` for heavy IFC/PDF/STL/OBJ exports).
- **Anti-Collision MDID Installer**: `install_extension.bat` automatically cleans up legacy copies (`SuperquadraAutomation.apx` and stale `ProgramData` folders) to guarantee a single active instance with zero MDID conflicts.

### 2. Parametric Expansion of Existing Commands (#1–#23)
- **Columns & Beams**: Full cross-section support (`width`, `depth`, `isCircular`), `buildingMaterial`, and Complex Profiles (`profileName`) via `API_AssemblySegmentData`.
- **Doors, Windows, Objects & Lamps**: Library part lookup by name (`libPartName`) with automatic default parameter reload and inline `gdlParams` injection on creation.
- **Polygons with Holes & Curved Arcs**: `Slab`, `Roof`, `Mesh`, `Zone`, and `Hatch` support multiple inner cutouts (`holes`) and curved edges (`arcs` / `arcAngleDeg`).
- **Advanced Layout Book**: Subset creation (`createSubset`), forced drawing updates (`updateDrawings`), and polygonal cropping (`cropPolygon`).

### 3. 16 New Native C++ Command Domains (#24–#39)
Full coverage of Sections/Elevations, Details/Worksheets, 2D Drafting + embedded PNG/JPG images, associative Dimensions, Labels/Autotexts, Embedded Library `.gsm` compilation, `API_OpeningID`, `CurtainWall`/`Stair`/`Railing`/`Shell`/`Morph`/`Skylight`/`PolyRoof`, Complex Profiles, 3D Camera/Sun, native `.OBJ`+`.MTL`/binary `.STL` mesh export, Graphic Standards, Renovation/Overrides, Selection/Groups, QTO Quantities, and C++ 3D Clash Detection.

---

## Complete Command Catalog — 39 Native C++ Commands (`BimKernel.*`)

| # | Command (`BimKernel.*`) | Domain | Description |
| :-: | :--- | :--- | :--- |
| **1** | `Ping` | Diagnostics | Version (`4.1.0`), Archicad build info, active window, and full command list. |
| **2** | `ChangeElementsLayer` | Layers | Moves elements to a target layer (auto-creates if missing). |
| **3** | `ManageHotlinks` | Hotlinks | `list`, `import` (`.mod`/`.pln`/`.ifc` with offset + rotation), `break`, `delete`. |
| **4** | `DeleteElements` | Editing | Transactional batch deletion across any database (FloorPlan, Section, Detail, Layout). |
| **5** | `ListLayers` | Layers | Lists all layers with index, GUID, `locked`, and `hidden` state. |
| **6** | `ModifyLayersState` | Layers | Batch create, lock/unlock, show/hide, or delete layers. |
| **7** | `PublishSet` | Publishing | Triggers native Publisher Set export (PDF, DWG, IFC, BIMx). |
| **8** | `ListLayoutDatabases` | Layouts | Lists all layouts in the Layout Book. |
| **9** | `PlaceDrawingOnLayout` | Layouts | Places views on layouts with scale, anchor, rotation, name, and `cropPolygon`. |
| **10** | `ManageLayouts` | Layouts | Full lifecycle: `list`, `listMasters`, `get`, `create`, `createSubset`, `modify`, `delete`, `goTo`, `listDrawings`, `modifyDrawing`, `deleteDrawing`, `updateDrawings`. |
| **11** | `SetFloorPlanCutPlane` | Views | Sets global Floor Plan Cut Plane (`currCutLevel`, `topCutLevel`, `bottomCutLevel`). |
| **12** | `SolidElementOperations` | 3D Boolean | SEO links (`substract`, `substract_upward`, `substract_downward`, `intersect`, `add`). |
| **13** | `ModifyElementsGeometry` | Geometry | Transforms (`drag`, `elevate`, `rotate`, `mirror`, `scale`) and parametric section/polygon/material edits. |
| **14** | `CreateNativeElements` | BIM Modeling | Batch creation of `Wall`, `Column`, `Beam`, `Door`, `Window`, `Object`, `Lamp`, `Slab`, `Roof`, `Mesh`, `Zone`, `Text` with holes, arcs, sections, and inline GDL params. |
| **15** | `GetSetGDLParameters` | GDL | Reads/updates `API_AddParType` parameters (type-safe) and 2D/3D scripts on Objects, Doors, Windows, Skylights, and Lamps. |
| **16** | `DatabaseAndViewControl` | Kernel | `rebuild`, `redraw`, `save`, `saveAs`, and `switchDatabase`. |
| **17** | `ModifyBuildingMaterials` | Attributes | Lists, creates, and edits Building Materials (`connPriority`, `cutFill`, pens, surface). |
| **18** | `ManageComposites` | Attributes | Lists, creates, and edits multi-skin Composites (`API_CompWallID`). |
| **19** | `ManageSurfaces` | Attributes | Lists, creates, and edits 3D Surfaces (`API_MaterialID`: RGB, transparency, shininess, fill). |
| **20** | `ManageStories` | Stories | `list`, `goTo`, `insAbove`, `insBelow`, `setHeight`, `setElevation`, `rename`, `delete`. |
| **21** | `InspectElements` | Telemetry | Batch inspection of 38 element types with 3D Bounding Box, column/beam sections, `libPartName`, and `includePolygons`. |
| **22** | `ManageNavigatorViews` | Navigator | Lists public views, navigates (`goTo`), and configures Layer Combination, MVO, Pen Set, and drawing scale. |
| **23** | `DirectExport` | Export | Direct export to `ifc`, `pdf`, `pla`, `pln`, `png`, `jpg`, `tiff`, `bmp`, `saf` (with optional `viewGuid`). |
| **24** | `ManageSectionsAndElevations` | Documentation | Lists, creates, navigates, and deletes `Section` and `Elevation` markers/databases. |
| **25** | `ManageDetailsAndWorksheets` | Documentation | Creates, lists, renames, navigates, and deletes independent `Detail` and `Worksheet` viewpoints. |
| **26** | `Manage2DDrafting` | 2D Drafting | Creates `Line`, `PolyLine`, `Arc`, `Circle`, `Spline`, `Hatch` (with holes), `Text`, and embedded `Picture` (PNG/JPG) in any view or layout. |
| **27** | `ManageDimensions` | Dimensions | Creates linear dimension chains (`API_DimensionID`, static or associative) and level dimensions (`API_LevelDimensionID`). |
| **28** | `ManageLabelsAndAutotext` | Annotation | Creates Labels (`API_LabelID`) and reads/writes Project Autotexts (`listAutoTexts`, `setAutoTexts`). |
| **29** | `ManageLibraryParts` | GDL Library | Searches loaded `.gsm` parts, inspects default parameters, and compiles new `.gsm` objects directly into the Embedded Library (`createEmbeddedObject`) with surface validation. |
| **30** | `ManageOpenings` | BIM Openings | Creates native structural/MEP openings (`ACAPI::Element::OpeningDefault`: rectangular, circular, or polygonal) in walls, slabs, and beams. |
| **31** | `ManageAdvancedBIMElements` | Advanced BIM | Creates `CurtainWall`, `Stair`, `Railing`, `Shell` (extruded vaults & domes), solid `Morph` (`vertices` + `faces`), `Skylight`, and `PolyRoof`. |
| **32** | `ManageComplexProfiles` | Profiles | Lists Complex Profiles (`API_ProfileID`) and applies profiles to Walls, Beams, and Columns. |
| **33** | `Manage3DViewAndCamera` | 3D Camera | Reads/sets perspective camera (2-point or 3-point), axonometric/isometric projection, sun angles (`sunAzimuthDeg`/`sunAltitudeDeg`), and 3D Marquee. |
| **34** | `Export3DMeshGeometry` | 3D Mesh / Print | High-speed C++ exporter from Archicad's `3D Manager` to `.obj` + `.mtl` or binary `.stl` with scale factor (e.g., 1:200 / 1:500 3D printing or Rhino). |
| **35** | `ManageGraphicStandards` | Graphic Standards | Lists and creates Layer Combinations (`createLayerCombination`) and queries Fills, Line Types, Pen Tables, and MVOs. |
| **36** | `ManageRenovationAndOverrides` | Renovation | Sets Renovation Status (`Existing`, `ToBeDemolished`, `New`) and lists Graphic Override Combinations. |
| **37** | `ManageSelectionAndGroups` | Selection / Groups | Reads/modifies active selection, zooms to elements (`zoomToElements`), and creates/suspends Groups (`ACAPI_Grouping_CreateGroup`). |
| **38** | `QueryQuantitiesAndProperties` | QTO / Costing | Extracts net/gross volumes, areas, perimeters, and lengths (`ACAPI_Element_GetQuantities`) plus evaluated BIM properties. |
| **39** | `DetectClashes` | Coordination | Fast C++ 3D AABB collision & headroom detector (`toleranceXY`/`toleranceZ`, `clearanceZ`, `ignoreHosted=true`, symmetric pair deduplication). |

---

## Quick Start (Python SDK v4.1.0)

```python
import bim_kernel as bk

# 1. Verify live connection to Archicad 30 / 29
print(bk.ping())  # -> version: "4.1.0", 39 commands active

# 2. Run 3D clash detection (ignoring openings against their own host wall)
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

## Download, Build & Installation

### Prebuilt Release Binaries (`v4.1.0`)
Download directly from [Releases — v4.1.0](https://github.com/yan-fab/bim-kernel/releases/tag/v4.1.0):
- `BimKernel_AC30.apx` — Graphisoft Archicad 30 (Release x64)
- `BimKernel_AC29.apx` — Graphisoft Archicad 29 (Release x64)

### Build from Source (Archicad 30 & Archicad 29)
```powershell
python Tools/BuildAddOn.py -c config.json -v 30 29 -b Release
```

### Conflict-Free Installation
Close Archicad and run `install_extension.bat` — it automatically removes legacy/duplicate installations and installs `BimKernel.apx` (`v4.1.0`) into Archicad 30 and/or Archicad 29.

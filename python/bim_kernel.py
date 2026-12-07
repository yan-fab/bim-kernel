"""
BimKernel Native Archicad 30 / 29 C++ Kernel SDK (v4.1.0)
=========================================================
Python wrapper for the `BimKernel.apx` native C++20 Add-On.
Exposes 39 kernel-level commands under the `"BimKernel"` namespace via
`ACAPI_AddOnAddOnCommunication_InstallAddOnCommandHandler`.
"""

import socket
from typing import Any, Dict, List, Optional, Union
from archicad import ACConnection

NAMESPACE = "BimKernel"
SDK_VERSION = "4.1.0"
DEFAULT_TIMEOUT = 120.0


def _to_guid_str(g: Union[str, Any]) -> str:
    return str(g.guid) if hasattr(g, "guid") else str(g)


def _to_guid_list(guids: List[Union[str, Any]]) -> List[str]:
    return [_to_guid_str(g) for g in guids]


def _get_connection(
    conn: Optional[ACConnection] = None,
    timeout: float = DEFAULT_TIMEOUT,
) -> ACConnection:
    prev_timeout = socket.getdefaulttimeout()
    if timeout is not None and timeout > 0:
        socket.setdefaulttimeout(float(timeout))
    if conn is None:
        try:
            conn = ACConnection.connect(19723)
        except Exception:
            conn = None
        if not conn:
            conn = ACConnection.connect()
        if not conn:
            if prev_timeout is not None:
                socket.setdefaulttimeout(prev_timeout)
            raise RuntimeError(
                "Could not connect to Archicad. Ensure Archicad 30 or 29 is open."
            )
    return conn


def _exec(
    command_name: str,
    params: Optional[Dict[str, Any]] = None,
    conn: Optional[ACConnection] = None,
    timeout: float = DEFAULT_TIMEOUT,
) -> Dict[str, Any]:
    prev_timeout = socket.getdefaulttimeout()
    try:
        conn = _get_connection(conn, timeout=timeout)
        cmd_id = conn.types.AddOnCommandId(NAMESPACE, command_name)
        return conn.commands.ExecuteAddOnCommand(cmd_id, params or {})
    finally:
        socket.setdefaulttimeout(prev_timeout)


# =============================================================================
# 1. Ping & Diagnostics
# =============================================================================

def ping(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Verify connection to the BimKernel C++ Kernel v4.0.0 and list all 39 registered commands."""
    return _exec("Ping", {}, conn, timeout=15.0)


# =============================================================================
# 2. Layer Management (List, Move Elements, Lock/Unlock, Show/Hide, Delete, Create)
# =============================================================================

def list_layers(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all layers in the project with index, name, GUID, locked, and hidden states."""
    return _exec("ListLayers", {}, conn)


def change_elements_layer(
    element_guids: List[Union[str, Any]],
    layer_name: str,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Move elements to the specified layer (automatically creates the layer if missing)."""
    return _exec(
        "ChangeElementsLayer",
        {"layerName": layer_name, "elements": _to_guid_list(element_guids)},
        conn,
    )


def modify_layers_state(
    layer_names: List[str],
    locked: Optional[bool] = None,
    hidden: Optional[bool] = None,
    delete_layer: bool = False,
    create_if_missing: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Batch create, lock/unlock, show/hide, or delete layers in the Archicad kernel."""
    params: Dict[str, Any] = {
        "layers": layer_names,
        "deleteLayer": bool(delete_layer),
        "createIfMissing": bool(create_if_missing),
    }
    if locked is not None:
        params["locked"] = bool(locked)
    if hidden is not None:
        params["hidden"] = bool(hidden)
    return _exec("ModifyLayersState", params, conn)


# =============================================================================
# 3. Hotlink & Module Lifecycle (List, Import, Break, Delete)
# =============================================================================

def list_hotlinks(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Hotlink nodes in the current Archicad project."""
    return _exec("ManageHotlinks", {"action": "list"}, conn)


def import_hotlink_module(
    file_path: str,
    name: str = "BimKernelHotlink",
    layer_name: str = "",
    x: float = 0.0,
    y: float = 0.0,
    z: float = 0.0,
    angle_deg: float = 0.0,
    floor_ind: int = 0,
    break_link: bool = False,
    single_story: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Create a Hotlink Node from an external file (.mod, .pln, .ifc), place an instance
    at (x, y, z) with rotation `angle_deg` on `floor_ind`, and optionally break the link.
    """
    return _exec(
        "ManageHotlinks",
        {
            "action": "import",
            "filePath": str(file_path),
            "name": str(name),
            "layerName": str(layer_name),
            "x": float(x),
            "y": float(y),
            "z": float(z),
            "angleDeg": float(angle_deg),
            "floorInd": int(floor_ind),
            "breakLink": bool(break_link),
            "singleStory": bool(single_story),
        },
        conn,
        timeout=300.0,
    )


def break_hotlinks(
    node_guid: Optional[str] = None, conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Break a specific hotlink node (or all hotlinks if node_guid is None) into native elements."""
    params: Dict[str, Any] = {"action": "break"}
    if node_guid:
        params["nodeGuid"] = str(node_guid)
    return _exec("ManageHotlinks", params, conn)


def delete_hotlinks(
    node_guid: Optional[str] = None, conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Delete a specific hotlink node (or all hotlinks if node_guid is None)."""
    params: Dict[str, Any] = {"action": "delete"}
    if node_guid:
        params["nodeGuid"] = str(node_guid)
    return _exec("ManageHotlinks", params, conn)


# =============================================================================
# 4. Element Deletion, Transformation & Parametric Geometry Modification
# =============================================================================

def delete_elements(
    element_guids: List[Union[str, Any]],
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Delete elements by GUID in a single undoable kernel transaction."""
    params: Dict[str, Any] = {"elements": _to_guid_list(element_guids)}
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("DeleteElements", params, conn)


def transform_elements(
    element_guids: List[Union[str, Any]],
    edit_action: str = "drag",
    dx: float = 0.0,
    dy: float = 0.0,
    dz: float = 0.0,
    origin_x: float = 0.0,
    origin_y: float = 0.0,
    angle_deg: float = 0.0,
    axis_beg_x: float = 0.0,
    axis_beg_y: float = 0.0,
    axis_end_x: float = 0.0,
    axis_end_y: float = 1.0,
    scale_factor: float = 1.0,
    copy: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Transform elements using ACAPI_Element_Edit (`drag`, `elevate`, `rotate`, `mirror`, `scale`).
    Automatically preserves groups, associative dimensions, and wall openings.
    """
    return _exec(
        "ModifyElementsGeometry",
        {
            "editAction": edit_action,
            "elements": _to_guid_list(element_guids),
            "dx": float(dx),
            "dy": float(dy),
            "dz": float(dz),
            "originX": float(origin_x),
            "originY": float(origin_y),
            "angleDeg": float(angle_deg),
            "axisBegX": float(axis_beg_x),
            "axisBegY": float(axis_beg_y),
            "axisEndX": float(axis_end_x),
            "axisEndY": float(axis_end_y),
            "scaleFactor": float(scale_factor),
            "copy": bool(copy),
        },
        conn,
    )


def modify_elements_geometry(
    modifications: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """
    Modify element coordinates, heights, offsets, thicknesses, Column/Beam cross-sections (`width`, `depth`,
    `isCircular`, `profileName`), Slab polygons + `holes`, story index, layer, materials, composites, or Element ID.
    """
    return _exec("ModifyElementsGeometry", {"modifications": modifications}, conn)


# =============================================================================
# 5. Solid Element Operations (SEO Boolean Link / Unlink)
# =============================================================================

def solid_element_operations(
    targets: List[Union[str, Any]],
    operators: List[Union[str, Any]],
    operation: str = "substract_upward",
    action: str = "link",
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Create or remove native Solid Element Operations (SEO) boolean links between targets and operators.
    `operation`: `'substract'`, `'substract_upward'`, `'substract_downward'`, `'intersect'`, or `'add'`.
    `action`: `'link'` or `'unlink'`.
    """
    return _exec(
        "SolidElementOperations",
        {
            "action": action,
            "operation": operation,
            "targets": _to_guid_list(targets),
            "operators": _to_guid_list(operators),
        },
        conn,
    )


# =============================================================================
# 6. Native Parametric Element Creation
#    (Wall, Column, Beam, Door, Window, Object, Lamp, Slab, Roof, Mesh, Zone, Text)
# =============================================================================

def create_native_elements(
    elements: List[Dict[str, Any]],
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Batch create native Archicad elements in a single undoable transaction.
    Upgrades in v4.0.0:
      - `Column` & `Beam`: supports `"width"`, `"depth"`, `"isCircular"`, `"buildingMaterial"`, `"profileName"`.
      - `Wall`: supports curved `"arcAngleDeg"`, `"profileName"`, `"referenceLineLocation"`.
      - `Door`, `Window`, `Object`, `Lamp`: supports `"libPartName"` lookup + inline `"gdlParams"`.
      - `Slab`, `Roof`, `Mesh`, `Zone`: supports `"polygon"`, `"holes"` (multi-contour cutouts), and `"arcs"`.
    """
    params: Dict[str, Any] = {"elements": elements}
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("CreateNativeElements", params, conn)


# =============================================================================
# 7. GDL Parameters & Live Script Injection
# =============================================================================

def get_gdl_parameters(
    element_guid: Union[str, Any], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Retrieve all GDL parameters (`API_AddParType`), library part name, and 2D/3D GDL scripts from an element."""
    return _exec(
        "GetSetGDLParameters",
        {"guid": _to_guid_str(element_guid), "action": "get"},
        conn,
    )


def set_gdl_parameters(
    element_guid: Union[str, Any],
    updates: List[Dict[str, Any]],
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Modify GDL parameters on an element's `API_ElementMemo` (Object, Lamp, Door, Window, Skylight, Zone).
    Each item in `updates`: `{"name": "<paramName>", "valueNum": 1.23}` or `{"name": "<paramName>", "valueStr": "text"}`.
    """
    return _exec(
        "GetSetGDLParameters",
        {"guid": _to_guid_str(element_guid), "action": "set", "updates": updates},
        conn,
    )


def set_gdl_scripts(
    element_guid: Union[str, Any],
    script_3d: Optional[str] = None,
    script_2d: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Live-update the 3D and/or 2D GDL script of an Object/Lamp's Library Part."""
    params: Dict[str, Any] = {"guid": _to_guid_str(element_guid), "action": "setScript"}
    if script_3d is not None:
        params["script3D"] = script_3d
    if script_2d is not None:
        params["script2D"] = script_2d
    return _exec("GetSetGDLParameters", params, conn)


# =============================================================================
# 8. Building Materials, Composites & 3D Surfaces
# =============================================================================

def list_building_materials(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Building Materials with connection priority, cut fill, pens, and surface material."""
    return _exec("ModifyBuildingMaterials", {"action": "list"}, conn)


def modify_building_materials(
    materials: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Modify or create Archicad Building Materials (`connPriority`, `cutFill`, `cutFillPen`, `cutFillBackgroundPen`, `cutMaterial`)."""
    return _exec(
        "ModifyBuildingMaterials", {"action": "modify", "materials": materials}, conn
    )


def list_composites(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Composite structures (`API_CompWallID`) and their exact multi-skin definitions."""
    return _exec("ManageComposites", {"action": "list"}, conn)


def create_or_modify_composite(
    name: str,
    skins: List[Dict[str, Any]],
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Create or modify a multi-skin Composite structure (`API_CompWallID`)."""
    return _exec(
        "ManageComposites",
        {"action": "modify", "name": name, "skins": skins},
        conn,
    )


def list_surfaces(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all 3D Surface Materials (`API_MaterialID`) with RGB colors, transparency, and shininess."""
    return _exec("ManageSurfaces", {"action": "list"}, conn)


def modify_surfaces(
    surfaces: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Create or modify 3D Surface Materials (`API_MaterialID`)."""
    return _exec("ManageSurfaces", {"action": "modify", "surfaces": surfaces}, conn)


# =============================================================================
# 9. Story Settings & Building Levels
# =============================================================================

def list_stories(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all building stories (`API_StoryInfo`) with index, name, elevation level, and story height."""
    return _exec("ManageStories", {"action": "list"}, conn)


def manage_story(
    action: str,
    index: int = 0,
    name: Optional[str] = None,
    height: Optional[float] = None,
    elevation: Optional[float] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Execute story operations (`'goTo'`, `'setHeight'`, `'setElevation'`, `'rename'`, `'insAbove'`, `'insBelow'`, `'delete'`)."""
    params: Dict[str, Any] = {"action": action, "index": int(index)}
    if name is not None:
        params["name"] = name
    if height is not None:
        params["height"] = float(height)
    if elevation is not None:
        params["elevation"] = float(elevation)
    return _exec("ManageStories", params, conn)


# =============================================================================
# 10. Batch Kernel Element Telemetry & 3D Bounding Box Inspector
# =============================================================================

def inspect_elements(
    element_guids: Optional[List[Union[str, Any]]] = None,
    types: Optional[List[str]] = None,
    floor_ind: Optional[int] = None,
    include_polygons: bool = False,
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    High-speed C++ kernel telemetry across all 38 element types: returns 3D bounding boxes (`xMin..zMax`),
    story, layer, renovation status, Element ID, Column/Beam cross-sections, Library Part names,
    and optional `polygon` + `holes` contours (`include_polygons=True`).
    """
    params: Dict[str, Any] = {"includePolygons": bool(include_polygons)}
    if element_guids:
        params["elements"] = _to_guid_list(element_guids)
    if types:
        params["types"] = types
    if floor_ind is not None:
        params["floorInd"] = int(floor_ind)
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("InspectElements", params, conn)


# =============================================================================
# 11. Navigator View Map, Layout Book, Cut Plane, Publisher & Direct Export
# =============================================================================

def list_navigator_views(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Views in the Public View Map with layer combination, MVO, pen set, and scale."""
    return _exec("ManageNavigatorViews", {"action": "list"}, conn)


def modify_navigator_view(
    view_guid: str,
    name: Optional[str] = None,
    layer_combination: Optional[str] = None,
    model_view_opt_name: Optional[str] = None,
    pen_set_name: Optional[str] = None,
    drawing_scale: Optional[int] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Modify a Navigator View's name, layer combination, Model View Options, Pen Set, or drawing scale."""
    params: Dict[str, Any] = {"action": "modify", "viewGuid": str(view_guid)}
    if name is not None:
        params["name"] = name
    if layer_combination is not None:
        params["layerCombination"] = layer_combination
    if model_view_opt_name is not None:
        params["modelViewOptName"] = model_view_opt_name
    if pen_set_name is not None:
        params["penSetName"] = pen_set_name
    if drawing_scale is not None:
        params["drawingScale"] = int(drawing_scale)
    return _exec("ManageNavigatorViews", params, conn)


def go_to_navigator_view(
    view_guid: str, conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Activate and navigate to the specified Navigator View GUID."""
    return _exec(
        "ManageNavigatorViews", {"action": "goTo", "viewGuid": str(view_guid)}, conn
    )


def direct_export(
    file_path: str,
    format: str = "ifc",
    view_2d: bool = True,
    view_guid: Optional[str] = None,
    visible_only: bool = False,
    timeout: float = 300.0,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Export the active project or view directly to disk
    (`'ifc'`, `'pdf'`, `'pla'`, `'pln'`, `'png'`, `'jpg'`, `'tiff'`, `'bmp'`, `'saf'`).
    """
    params: Dict[str, Any] = {
        "filePath": str(file_path),
        "format": format,
        "view2D": bool(view_2d),
        "visibleOnly": bool(visible_only),
    }
    if view_guid:
        params["viewGuid"] = str(view_guid)
    return _exec("DirectExport", params, conn, timeout=timeout)


def manage_layouts(
    action: str = "list",
    conn: Optional[ACConnection] = None,
    **kwargs: Any,
) -> Dict[str, Any]:
    """
    Unified manager for Archicad Layout Book sheets, subsets, and placed drawings.
    Supported actions: `'list'`, `'listMasters'`, `'get'`, `'create'`, `'createSubset'`,
    `'modify'`, `'delete'`, `'goTo'`, `'listDrawings'`, `'deleteDrawing'`, `'modifyDrawing'`, `'updateDrawings'`.
    """
    params: Dict[str, Any] = {"action": action}
    params.update(kwargs)
    return _exec("ManageLayouts", params, conn)


def list_layouts(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Layout databases in the project's Layout Book with paper dimensions, margins, and custom numbers."""
    return manage_layouts(action="list", conn=conn)


def list_master_layouts(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Master Layout templates in the project with paper dimensions and margins."""
    return manage_layouts(action="listMasters", conn=conn)


def create_layout_subset(
    name: str,
    prefix: Optional[str] = None,
    parent_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Create a folder/subset in the Layout Book."""
    params: Dict[str, Any] = {"name": str(name)}
    if prefix:
        params["prefix"] = str(prefix)
    if parent_guid:
        params["parentGuid"] = str(parent_guid)
    return manage_layouts(action="createSubset", conn=conn, **params)


def update_layout_drawings(
    drawing_guids: Optional[List[Union[str, Any]]] = None,
    layout_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Force manual regeneration/update of placed drawings (`ACAPI_Drawing_Update_Drawings`)."""
    params: Dict[str, Any] = {}
    if drawing_guids:
        params["drawingGuids"] = _to_guid_list(drawing_guids)
    if layout_guid:
        params["layoutGuid"] = str(layout_guid)
    return manage_layouts(action="updateDrawings", conn=conn, **params)


def get_layout(
    guid: Optional[str] = None,
    name: Optional[str] = None,
    custom_number: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Get full details of a specific layout sheet and the drawings placed on it."""
    params: Dict[str, Any] = {}
    if guid:
        params["guid"] = str(guid)
    if name:
        params["name"] = str(name)
    if custom_number:
        params["customNumber"] = str(custom_number)
    return manage_layouts(action="get", conn=conn, **params)


def create_layout(
    name: str,
    custom_number: Optional[str] = None,
    master_guid: Optional[str] = None,
    master_name: Optional[str] = None,
    size_x: Optional[float] = None,
    size_y: Optional[float] = None,
    left_margin: Optional[float] = None,
    top_margin: Optional[float] = None,
    right_margin: Optional[float] = None,
    bottom_margin: Optional[float] = None,
    bottomMargin: Optional[float] = None,
    show_master_below: Optional[bool] = None,
    go_to: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Programmatically create a new Layout Sheet in Archicad's Layout Book."""
    params: Dict[str, Any] = {"name": str(name)}
    if custom_number is not None:
        params["customNumber"] = str(custom_number)
    if master_guid is not None:
        params["masterGuid"] = str(master_guid)
    if master_name is not None:
        params["masterName"] = str(master_name)
    if size_x is not None:
        params["sizeX"] = float(size_x)
    if size_y is not None:
        params["sizeY"] = float(size_y)
    if left_margin is not None:
        params["leftMargin"] = float(left_margin)
    if top_margin is not None:
        params["topMargin"] = float(top_margin)
    if right_margin is not None:
        params["rightMargin"] = float(right_margin)
    b_m = bottom_margin if bottom_margin is not None else bottomMargin
    if b_m is not None:
        params["bottomMargin"] = float(b_m)
    if show_master_below is not None:
        params["showMasterBelow"] = bool(show_master_below)
    if go_to:
        params["goTo"] = True
    return manage_layouts(action="create", conn=conn, **params)


def modify_layout(
    guid: str,
    name: Optional[str] = None,
    custom_number: Optional[str] = None,
    master_guid: Optional[str] = None,
    size_x: Optional[float] = None,
    size_y: Optional[float] = None,
    left_margin: Optional[float] = None,
    top_margin: Optional[float] = None,
    right_margin: Optional[float] = None,
    bottom_margin: Optional[float] = None,
    bottomMargin: Optional[float] = None,
    show_master_below: Optional[bool] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Modify properties of an existing Layout Sheet."""
    params: Dict[str, Any] = {"guid": str(guid)}
    if name is not None:
        params["name"] = str(name)
    if custom_number is not None:
        params["customNumber"] = str(custom_number)
    if master_guid is not None:
        params["masterGuid"] = str(master_guid)
    if size_x is not None:
        params["sizeX"] = float(size_x)
    if size_y is not None:
        params["sizeY"] = float(size_y)
    if left_margin is not None:
        params["leftMargin"] = float(left_margin)
    if top_margin is not None:
        params["topMargin"] = float(top_margin)
    if right_margin is not None:
        params["rightMargin"] = float(right_margin)
    b_m = bottom_margin if bottom_margin is not None else bottomMargin
    if b_m is not None:
        params["bottomMargin"] = float(b_m)
    if show_master_below is not None:
        params["showMasterBelow"] = bool(show_master_below)
    return manage_layouts(action="modify", conn=conn, **params)


def delete_layout(guid: str, conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Delete a Layout Sheet database from the project."""
    return manage_layouts(action="delete", guid=str(guid), conn=conn)


def go_to_layout(guid: str, conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Navigate / switch active window in Archicad to the specified Layout Sheet."""
    return manage_layouts(action="goTo", guid=str(guid), conn=conn)


def list_layout_drawings(
    layout_guid: str, conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """List all drawings placed on a specific layout sheet with coordinates, scale, and bounding box."""
    return manage_layouts(action="listDrawings", guid=str(layout_guid), conn=conn)


def delete_drawing_from_layout(
    drawing_guid: Union[str, List[str]],
    layout_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Delete one or more placed drawings from a layout sheet."""
    params: Dict[str, Any] = {}
    if isinstance(drawing_guid, list):
        params["drawingGuids"] = [str(g) for g in drawing_guid]
    else:
        params["drawingGuid"] = str(drawing_guid)
    if layout_guid:
        params["layoutGuid"] = str(layout_guid)
    return manage_layouts(action="deleteDrawing", conn=conn, **params)


def modify_drawing_on_layout(
    drawing_guid: str,
    layout_guid: Optional[str] = None,
    pos_x: Optional[float] = None,
    pos_y: Optional[float] = None,
    ratio: Optional[float] = None,
    angle: Optional[float] = None,
    anchor_point: Optional[int] = None,
    name: Optional[str] = None,
    custom_number: Optional[str] = None,
    crop_polygon: Optional[List[Dict[str, float]]] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Move, rescale, rotate, rename, or polygon-crop a placed drawing on a layout sheet."""
    params: Dict[str, Any] = {"drawingGuid": str(drawing_guid)}
    if layout_guid is not None:
        params["layoutGuid"] = str(layout_guid)
    if pos_x is not None:
        params["posX"] = float(pos_x)
    if pos_y is not None:
        params["posY"] = float(pos_y)
    if ratio is not None:
        params["ratio"] = float(ratio)
    if angle is not None:
        params["angle"] = float(angle)
    if anchor_point is not None:
        params["anchorPoint"] = int(anchor_point)
    if name is not None:
        params["name"] = str(name)
    if custom_number is not None:
        params["customNumber"] = str(custom_number)
    if crop_polygon is not None:
        params["cropPolygon"] = crop_polygon
    return manage_layouts(action="modifyDrawing", conn=conn, **params)


def place_drawing_on_layout(
    layout_guid: str,
    view_guid: str,
    pos_x: float = 0.21,
    pos_y: float = 0.1485,
    ratio: float = 1.0,
    anchor_point: Optional[int] = None,
    angle_deg: Optional[float] = None,
    name: Optional[str] = None,
    custom_number: Optional[str] = None,
    crop_polygon: Optional[List[Dict[str, float]]] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Place a Navigator View onto a Layout sheet as an `API_DrawingID` element."""
    params: Dict[str, Any] = {
        "layoutGuid": str(layout_guid),
        "viewGuid": str(view_guid),
        "posX": float(pos_x),
        "posY": float(pos_y),
        "ratio": float(ratio),
    }
    if anchor_point is not None:
        params["anchorPoint"] = int(anchor_point)
    if angle_deg is not None:
        params["angleDeg"] = float(angle_deg)
    if name is not None:
        params["name"] = str(name)
    if custom_number is not None:
        params["customNumber"] = str(custom_number)
    if crop_polygon is not None:
        params["cropPolygon"] = crop_polygon
    return _exec("PlaceDrawingOnLayout", params, conn)


def place_drawings_batch(
    placements: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Batch place multiple Navigator Views onto Layout sheets in one transaction."""
    return _exec("PlaceDrawingOnLayout", {"placements": placements}, conn)


def set_cut_plane(
    cut_level: float = 1.50,
    top_cut_level: Optional[float] = None,
    bottom_cut_level: Optional[float] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Set the global Floor Plan Cut Plane elevation (`currCutLevel`)."""
    params: Dict[str, Any] = {"cutLevel": float(cut_level)}
    if top_cut_level is not None:
        params["topCutLevel"] = float(top_cut_level)
    if bottom_cut_level is not None:
        params["bottomCutLevel"] = float(bottom_cut_level)
    return _exec("SetFloorPlanCutPlane", params, conn)


def publish_set(
    set_name: str = "",
    output_path: str = "",
    timeout: float = 300.0,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Trigger native Archicad Publisher Set export."""
    return _exec(
        "PublishSet",
        {"setName": set_name, "outputPath": output_path},
        conn,
        timeout=timeout,
    )


def database_and_view_control(
    action: str = "rebuild",
    regenerate: bool = True,
    path: str = "",
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Execute `'rebuild'`, `'redraw'`, `'save'`, `'saveAs'`, or `'switchDatabase'` on the active Archicad project."""
    params: Dict[str, Any] = {"action": action, "regenerate": bool(regenerate)}
    if path:
        params["path"] = str(path)
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("DatabaseAndViewControl", params, conn)


# =============================================================================
# 12. Sections, Elevations, Details & Worksheets (v4.0.0 — Commands #24–#25)
# =============================================================================

def list_sections_and_elevations(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Section, Elevation, and Interior Elevation databases in the project."""
    return _exec("ManageSectionsAndElevations", {"action": "list"}, conn)


def create_section_or_elevation(
    beg_x: float,
    beg_y: float,
    end_x: float,
    end_y: float,
    kind: str = "Section",
    name: str = "Corte Automático",
    marker_id: str = "C-01",
    depth: float = 25.0,
    look_x: Optional[float] = None,
    look_y: Optional[float] = None,
    min_z: Optional[float] = None,
    max_z: Optional[float] = None,
    floor_ind: int = 0,
    layer_name: str = "",
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Create a native Section (`kind='Section'`) or Elevation (`kind='Elevation'`) cut line and database."""
    params: Dict[str, Any] = {
        "action": "create",
        "type": kind,
        "begX": float(beg_x),
        "begY": float(beg_y),
        "endX": float(end_x),
        "endY": float(end_y),
        "name": str(name),
        "markerId": str(marker_id),
        "depth": float(depth),
        "floorInd": int(floor_ind),
    }
    if look_x is not None and look_y is not None:
        params["lookX"] = float(look_x)
        params["lookY"] = float(look_y)
    if min_z is not None and max_z is not None:
        params["minZ"] = float(min_z)
        params["maxZ"] = float(max_z)
    if layer_name:
        params["layerName"] = layer_name
    return _exec("ManageSectionsAndElevations", params, conn)


def list_details_and_worksheets(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Detail and Worksheet databases in the project."""
    return _exec("ManageDetailsAndWorksheets", {"action": "list"}, conn)


def create_detail_or_worksheet(
    name: str = "Detalhe Construtivo",
    ref_id: str = "DET-01",
    kind: str = "Detail",
    go_to: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Create an independent Detail (`kind='Detail'`) or Worksheet (`kind='Worksheet'`) 2D database."""
    return _exec(
        "ManageDetailsAndWorksheets",
        {
            "action": "create",
            "type": kind,
            "name": str(name),
            "ref": str(ref_id),
            "goTo": bool(go_to),
        },
        conn,
    )


# =============================================================================
# 13. 2D Drafting, Dimensions, Labels, Autotext & Library Parts (Commands #26–#29)
# =============================================================================

def create_2d_drafting(
    elements: List[Dict[str, Any]],
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Batch create 2D drafting primitives (`Line`, `PolyLine`, `Arc`, `Circle`, `Spline`,
    `Hatch`/`Fill`, `Text`, and embedded `Picture`/PNG/JPG) on FloorPlan, Section, Detail, Worksheet, or Layout.
    """
    params: Dict[str, Any] = {"action": "create", "elements": elements}
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("Manage2DDrafting", params, conn)


def create_dimensions(
    dimensions: List[Dict[str, Any]],
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Batch create Linear (`type='Linear'`) chain dimensions (static or associative via `guid`)
    and Level (`type='Level'`) elevation markers.
    """
    params: Dict[str, Any] = {"action": "create", "dimensions": dimensions}
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("ManageDimensions", params, conn)


def create_labels(
    labels: List[Dict[str, Any]],
    database_type: Optional[str] = None,
    database_guid: Optional[str] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Create associative (`parentGuid`) or independent leader-line text/symbol Labels."""
    params: Dict[str, Any] = {"action": "createLabels", "labels": labels}
    if database_type:
        params["databaseType"] = database_type
    if database_guid:
        params["databaseGuid"] = str(database_guid)
    return _exec("ManageLabelsAndAutotext", params, conn)


def list_project_autotexts(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Project Info / Autotext entries (client, architect, project name, site, custom fields)."""
    return _exec("ManageLabelsAndAutotext", {"action": "listAutoTexts"}, conn)


def set_project_autotexts(
    entries: List[Dict[str, str]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Set Project Info / Titleblock Autotext keys (`[{"key": "...", "value": "..."}]`)."""
    return _exec(
        "ManageLabelsAndAutotext",
        {"action": "setAutoTexts", "entries": entries},
        conn,
    )


def search_library_parts(
    query: str = "",
    limit: int = 100,
    placeable_only: bool = True,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Search loaded Archicad Library Parts (`.gsm` Doors, Windows, Objects, Lamps, Labels) by name."""
    return _exec(
        "ManageLibraryParts",
        {
            "action": "search",
            "query": str(query),
            "limit": int(limit),
            "placeableOnly": bool(placeable_only),
        },
        conn,
    )


def get_library_part_default_params(
    name: Optional[str] = None,
    index: Optional[int] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Inspect default GDL parameters (`A`, `B`, `API_AddParType[]`) of a loaded Library Part."""
    params: Dict[str, Any] = {"action": "getDefaultParams"}
    if name:
        params["name"] = str(name)
    if index is not None:
        params["index"] = int(index)
    return _exec("ManageLibraryParts", params, conn)


def create_embedded_gdl_object(
    name: str,
    script_3d: str,
    script_2d: str = "PROJECT2 3, 270, 2",
    width_a: float = 1.0,
    depth_b: float = 1.0,
    parameters: Optional[List[Dict[str, Any]]] = None,
    overwrite: bool = True,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Dynamically compile and register a custom `.gsm` GDL Object directly in the Embedded Library."""
    params: Dict[str, Any] = {
        "action": "createEmbeddedObject",
        "name": str(name),
        "script3D": str(script_3d),
        "script2D": str(script_2d),
        "width": float(width_a),
        "depth": float(depth_b),
        "overwrite": bool(overwrite),
    }
    if parameters:
        params["parameters"] = parameters
    return _exec("ManageLibraryParts", params, conn)


# =============================================================================
# 14. Openings, Advanced BIM Elements & Complex Profiles (Commands #30–#32)
# =============================================================================

def list_openings(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all `API_OpeningID` structural/MEP openings in the project."""
    return _exec("ManageOpenings", {"action": "list"}, conn)


def create_openings(
    openings: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """
    Create native Archicad Openings (`ACAPI::Element::OpeningDefault`) in Walls, Slabs, Beams, or Roofs.
    Each dict supports `"parentGuid"`, `"x"`, `"y"`, `"z"`, `"shape"` (`'Rectangular'`, `'Circular'`, `'Polygonal'`),
    `"width"`, `"height"`, `"polygon"`, `"constraint"`, `"limitType"`, `"length"`, `"additionalCutGuids"`.
    """
    return _exec("ManageOpenings", {"action": "create", "openings": openings}, conn)


def create_advanced_bim_elements(
    elements: List[Dict[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """
    Batch create advanced BIM elements:
      - `'CurtainWall'` (`points` or `begX..endY`, `height`, `columnPitch`, `rowPitch`)
      - `'Stair'` (`points` or `begX..endY`, `width`, `height`, `treadDepth`)
      - `'Railing'` (`points` with optional `z`, `bottomOffset`)
      - `'Shell'` (`shellClass='Extruded'` arch/vault with `span`, `rise`, `length`, `springHeight` or `shellClass='Revolved'` dome)
      - `'Morph'` (solid 3D mesh from `vertices` + `faces`, or box shorthand `x, y, z, dx, dy, dz`)
      - `'Skylight'` (`ownerGuid`, `x`, `y`, `z`, `width`, `height`)
      - `'PolyRoof'` (multi-plane hip roof from `polygon`, `angleDeg`, `eavesOverHang`)
    """
    return _exec("ManageAdvancedBIMElements", {"elements": elements}, conn)


def list_complex_profiles(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Complex Profile attributes (`API_ProfileID`) available for Walls, Beams, and Columns."""
    return _exec("ManageComplexProfiles", {"action": "list"}, conn)


def apply_complex_profile(
    element_guids: List[Union[str, Any]],
    profile_name: str,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Apply a Complex Profile attribute (e.g. W250 steel beam or cornice molding) to Walls, Columns, or Beams."""
    return _exec(
        "ManageComplexProfiles",
        {
            "action": "apply",
            "profileName": str(profile_name),
            "guids": _to_guid_list(element_guids),
        },
        conn,
    )


# =============================================================================
# 15. 3D Camera, Mesh Exporter (OBJ/STL), Graphic Standards & Overrides (#33–#36)
# =============================================================================

def get_3d_projection(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Read current 3D Window camera/projection and sun settings."""
    return _exec("Manage3DViewAndCamera", {"action": "getProjection"}, conn)


def set_3d_perspective(
    camera_x: float,
    camera_y: float,
    camera_z: float,
    target_x: float,
    target_y: float,
    target_z: float,
    view_cone_deg: float = 60.0,
    two_point: bool = False,
    sun_azimuth_deg: Optional[float] = None,
    sun_altitude_deg: Optional[float] = None,
    open_3d_window: bool = True,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Set 3D perspective camera position, target, FOV, two-point mode, and sun angles."""
    params: Dict[str, Any] = {
        "action": "setPerspective",
        "cameraX": float(camera_x),
        "cameraY": float(camera_y),
        "cameraZ": float(camera_z),
        "targetX": float(target_x),
        "targetY": float(target_y),
        "targetZ": float(target_z),
        "viewConeDeg": float(view_cone_deg),
        "isTwoPointPersp": bool(two_point),
        "open3DWindow": bool(open_3d_window),
    }
    if sun_azimuth_deg is not None:
        params["sunAzimuthDeg"] = float(sun_azimuth_deg)
    if sun_altitude_deg is not None:
        params["sunAltitudeDeg"] = float(sun_altitude_deg)
    return _exec("Manage3DViewAndCamera", params, conn)


def set_3d_axonometry(
    azimuth_deg: float = 45.0,
    sun_azimuth_deg: Optional[float] = None,
    sun_altitude_deg: Optional[float] = None,
    open_3d_window: bool = True,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Switch 3D Window to parallel/isometric projection."""
    params: Dict[str, Any] = {
        "action": "setAxonometry",
        "azimuthDeg": float(azimuth_deg),
        "open3DWindow": bool(open_3d_window),
    }
    if sun_azimuth_deg is not None:
        params["sunAzimuthDeg"] = float(sun_azimuth_deg)
    if sun_altitude_deg is not None:
        params["sunAltitudeDeg"] = float(sun_altitude_deg)
    return _exec("Manage3DViewAndCamera", params, conn)


def export_3d_mesh_geometry(
    output_path: str,
    format: str = "obj",
    scale_factor: float = 1.0,
    timeout: float = 300.0,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Export the live Archicad 3D model directly from C++ `3D Manager` to Wavefront `.obj` (+ `.mtl`)
    or binary `.stl` (for Rhino, Blender, or 3D printing). Use `scale_factor=5.0` for 1:200 in mm, etc.
    """
    return _exec(
        "Export3DMeshGeometry",
        {
            "outputPath": str(output_path),
            "format": str(format),
            "scaleFactor": float(scale_factor),
        },
        conn,
        timeout=timeout,
    )


def manage_graphic_standards(
    action: str = "listAll",
    conn: Optional[ACConnection] = None,
    **kwargs: Any,
) -> Dict[str, Any]:
    """
    Inspect or create Graphic Standards (`listAll`, `listLayerCombinations`, `createLayerCombination`,
    `listFillTypes`, `listLineTypes`, `listPenTables`, `listMVOs`).
    """
    params: Dict[str, Any] = {"action": action}
    params.update(kwargs)
    return _exec("ManageGraphicStandards", params, conn)


def set_renovation_status(
    element_guids: List[Union[str, Any]],
    status: str = "New",
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Assign Renovation Status (`'Existing'`, `'ToBeDemolished'`, `'New'`) to elements."""
    return _exec(
        "ManageRenovationAndOverrides",
        {
            "action": "setRenovationStatus",
            "status": str(status),
            "guids": _to_guid_list(element_guids),
        },
        conn,
    )


def list_override_combinations(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """List all Graphical Override Combinations in the project."""
    return _exec(
        "ManageRenovationAndOverrides", {"action": "listOverrideCombinations"}, conn
    )


# =============================================================================
# 16. Selection, Groups, Quantities/QTO & Clash Detection (Commands #37–#39)
# =============================================================================

def get_selection(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Return currently selected elements in Archicad."""
    return _exec("ManageSelectionAndGroups", {"action": "getSelection"}, conn)


def set_selection(
    element_guids: List[Union[str, Any]],
    add: bool = False,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Programmatically select elements in Archicad."""
    return _exec(
        "ManageSelectionAndGroups",
        {"action": "setSelection", "guids": _to_guid_list(element_guids), "add": bool(add)},
        conn,
    )


def clear_selection(conn: Optional[ACConnection] = None) -> Dict[str, Any]:
    """Deselect all elements in Archicad."""
    return _exec("ManageSelectionAndGroups", {"action": "clearSelection"}, conn)


def zoom_to_elements(
    element_guids: Optional[List[Union[str, Any]]] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Zoom active viewport to specified elements (or current selection if omitted)."""
    if not element_guids:
        return _exec("ManageSelectionAndGroups", {"action": "zoomToSelected"}, conn)
    return _exec(
        "ManageSelectionAndGroups",
        {"action": "zoomToElements", "guids": _to_guid_list(element_guids)},
        conn,
    )


def create_element_group(
    element_guids: List[Union[str, Any]], conn: Optional[ACConnection] = None
) -> Dict[str, Any]:
    """Group elements on the same story into a native Archicad Element Group."""
    return _exec(
        "ManageSelectionAndGroups",
        {"action": "createGroup", "guids": _to_guid_list(element_guids)},
        conn,
    )


def query_quantities(
    element_guids: Optional[List[Union[str, Any]]] = None,
    element_type: str = "All",
    floor_ind: Optional[int] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Compute exact net/gross volumes, surfaces, areas, lengths, and perimeters (`ACAPI_Element_GetQuantities`)."""
    params: Dict[str, Any] = {"action": "quantities", "elementType": element_type}
    if element_guids:
        params["guids"] = _to_guid_list(element_guids)
    if floor_ind is not None:
        params["floorInd"] = int(floor_ind)
    return _exec("QueryQuantitiesAndProperties", params, conn)


def get_element_properties(
    element_guids: Optional[List[Union[str, Any]]] = None,
    element_type: str = "All",
    filter_type: str = "UserDefined",
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """Evaluate BIM Property values (`UserDefined`, `BuiltIn`, or `All`) formatted as strings."""
    params: Dict[str, Any] = {
        "action": "getProperties",
        "elementType": element_type,
        "filter": filter_type,
    }
    if element_guids:
        params["guids"] = _to_guid_list(element_guids)
    return _exec("QueryQuantitiesAndProperties", params, conn)


def detect_clashes(
    types_a: Optional[List[str]] = None,
    types_b: Optional[List[str]] = None,
    guids_a: Optional[List[Union[str, Any]]] = None,
    guids_b: Optional[List[Union[str, Any]]] = None,
    tolerance: float = 0.01,
    tolerance_xy: Optional[float] = None,
    tolerance_z: Optional[float] = None,
    clearance_z: float = 0.0,
    ignore_hosted: bool = True,
    floor_ind: Optional[int] = None,
    conn: Optional[ACConnection] = None,
) -> Dict[str, Any]:
    """
    Fast C++ 3D AABB collision & headroom clearance detector between `groupA` and `groupB`.
    Defaults to checking `['Beam', 'Column']` against `['Door', 'Window', 'Stair']`.
    Automatically deduplicates symmetric pairs and ignores Door/Window vs its host Wall (`ignore_hosted=True`).
    """
    params: Dict[str, Any] = {
        "tolerance": float(tolerance),
        "clearanceZ": float(clearance_z),
        "ignoreHosted": bool(ignore_hosted),
    }
    if tolerance_xy is not None:
        params["toleranceXY"] = float(tolerance_xy)
    if tolerance_z is not None:
        params["toleranceZ"] = float(tolerance_z)
    if types_a:
        params["typesA"] = types_a
    if types_b:
        params["typesB"] = types_b
    if guids_a:
        params["guidsA"] = _to_guid_list(guids_a)
    if guids_b:
        params["guidsB"] = _to_guid_list(guids_b)
    if floor_ind is not None:
        params["floorInd"] = int(floor_ind)
    return _exec("DetectClashes", params, conn)


if __name__ == "__main__":
    print(f"Testing BimKernel SDK v{SDK_VERSION}...")
    print(ping())

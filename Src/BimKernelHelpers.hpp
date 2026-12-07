#ifndef BIMKERNEL_HELPERS_HPP
#define BIMKERNEL_HELPERS_HPP

#include "APIEnvir.h"
#include "ACAPinc.h"

#include "RS.hpp"
#include "DGModule.hpp"
#include "UniString.hpp"
#include "ObjectState.hpp"
#include "StringConversion.hpp"
#include "API_Guid.hpp"
#include "APIdefs_AttributeIndex.hpp"
#include "Owner.hpp"
#include "File.hpp"
#include "GXImageBase.h"
#include "Spline2DData.h"
#include "Polygon2D.hpp"
#include "ACAPI/Element/Opening/OpeningDefault.hpp"
#include "ACAPI/Element/Opening/Opening.hpp"
#include "ACAPI/Element/Opening/OpeningExtrusionParameters.hpp"

#include <cmath>
#include <cstring>
#include <cstdio>

static constexpr double BK_PI = 3.14159265358979323846;

// =============================================================================
// Safe String Copy Helpers (UTF-16 & UTF-8)
// =============================================================================

template <size_t N>
static inline void CopyUniToUCharBuf (GS::uchar_t (&dst)[N], const GS::UniString& src)
{
	std::memset (dst, 0, sizeof (dst));
	if (!src.IsEmpty ()) {
		GS::ucsncpy (dst, src.ToUStr (), (UInt32) (N - 1));
	}
}

template <size_t N>
static inline void CopyUniToCharBuf (char (&dst)[N], const GS::UniString& src)
{
	std::memset (dst, 0, sizeof (dst));
	if (!src.IsEmpty ()) {
		std::strncpy (dst, src.ToCStr ().Get (), N - 1);
	}
}

// =============================================================================
// RAII Database Switcher (Guarantees original database restoration)
// =============================================================================

class DatabaseSwitcher {
public:
	DatabaseSwitcher ()
	{
		ACAPI_Database_GetCurrentDatabase (&origDb);
	}

	bool SwitchTo (API_WindowTypeID typeID, const API_Guid& elemSetId = APINULLGuid)
	{
		if (origDb.typeID == typeID && (elemSetId == APINULLGuid || origDb.databaseUnId.elemSetId == elemSetId)) {
			return true;
		}
		API_DatabaseInfo targetDb {};
		targetDb.typeID = typeID;
		if (elemSetId != APINULLGuid) {
			targetDb.databaseUnId.elemSetId = elemSetId;
		}
		if (ACAPI_Database_ChangeCurrentDatabase (&targetDb) == NoError) {
			switched = true;
			return true;
		}
		return false;
	}

	bool SwitchToByParams (const GS::ObjectState& parameters)
	{
		GS::UniString dbTypeStr;
		parameters.Get ("databaseType", dbTypeStr);
		GS::UniString dbGuidStr;
		parameters.Get ("databaseGuid", dbGuidStr);

		if (dbTypeStr.IsEmpty () && dbGuidStr.IsEmpty ()) {
			return true;
		}

		API_Guid dbGuid = dbGuidStr.IsEmpty () ? APINULLGuid : APIGuidFromString (dbGuidStr.ToCStr ());
		API_WindowTypeID winType = APIWind_FloorPlanID;
		if (dbTypeStr == "FloorPlan") winType = APIWind_FloorPlanID;
		else if (dbTypeStr == "Section") winType = APIWind_SectionID;
		else if (dbTypeStr == "Elevation") winType = APIWind_ElevationID;
		else if (dbTypeStr == "InteriorElevation") winType = APIWind_InteriorElevationID;
		else if (dbTypeStr == "Detail") winType = APIWind_DetailID;
		else if (dbTypeStr == "Worksheet") winType = APIWind_WorksheetID;
		else if (dbTypeStr == "Layout") winType = APIWind_LayoutID;
		else if (dbTypeStr == "MasterLayout") winType = APIWind_MasterLayoutID;
		else if (dbGuid != APINULLGuid) winType = APIWind_LayoutID;

		return SwitchTo (winType, dbGuid);
	}

	void CancelRestore ()
	{
		switched = false;
	}

	~DatabaseSwitcher ()
	{
		if (switched && origDb.typeID != API_ZombieWindowID) {
			ACAPI_Database_ChangeCurrentDatabase (&origDb);
		}
	}

private:
	API_DatabaseInfo origDb {};
	bool switched = false;
};

// =============================================================================
// Attribute & Library Part Lookup Utilities
// =============================================================================

static inline API_AttributeIndex FindAttributeByNameOrGuid (API_AttrTypeID typeID, const GS::UniString& identifier)
{
	if (identifier.IsEmpty ()) {
		return APIInvalidAttributeIndex;
	}

	API_Guid guid = APIGuidFromString (identifier.ToCStr ());
	if (guid != APINULLGuid) {
		API_Attr_Head attrHead {};
		attrHead.typeID = typeID;
		attrHead.guid = guid;
		if (ACAPI_Attribute_Search (&attrHead) == NoError) {
			return attrHead.index;
		}
	}

	API_Attr_Head attrHead {};
	attrHead.typeID = typeID;
	GS::UniString searchName = identifier;
	attrHead.uniStringNamePtr = &searchName;
	if (ACAPI_Attribute_Search (&attrHead) == NoError) {
		return attrHead.index;
	}

	return APIInvalidAttributeIndex;
}

static inline void MakeLayerVisibleInAllCombinations (API_AttributeIndex layerIndex)
{
	if (layerIndex == APIInvalidAttributeIndex) {
		return;
	}
	ACAPI_Attribute_EnumerateAttributesByType (API_LayerCombID, [&] (API_Attribute& combAttr) {
		API_AttributeDef defs {};
		if (ACAPI_Attribute_GetDef (API_LayerCombID, combAttr.header.index, &defs) == NoError && defs.layer_statItems != nullptr) {
			API_LayerStat ls {};
			ls.lFlags = 0; // Visible & unlocked
			ls.conClassId = 1;
			if (defs.layer_statItems->ContainsKey (layerIndex)) {
				defs.layer_statItems->Get (layerIndex).lFlags &= ~APILay_Hidden;
			} else {
				defs.layer_statItems->Add (layerIndex, ls);
			}
			combAttr.layerComb.lNumb = (Int32) defs.layer_statItems->GetSize ();
			ACAPI_Attribute_Modify (&combAttr, &defs);
		}
		ACAPI_DisposeAttrDefsHdls (&defs);
	});
}

static inline API_AttributeIndex FindOrCreateLayerByName (const GS::UniString& layerName, bool visibleInAllCombs = true)
{
	if (layerName.IsEmpty ()) {
		return APIApplicationLayerAttributeIndex;
	}

	API_AttributeIndex found = FindAttributeByNameOrGuid (API_LayerID, layerName);
	if (found != APIInvalidAttributeIndex) {
		return found;
	}

	API_Attribute attrib {};
	attrib.header.typeID = API_LayerID;
	GS::UniString searchName = layerName;
	attrib.header.uniStringNamePtr = &searchName;
	if (ACAPI_Attribute_Create (&attrib, nullptr) == NoError) {
		if (visibleInAllCombs) {
			MakeLayerVisibleInAllCombinations (attrib.header.index);
		}
		return attrib.header.index;
	}

	return APIInvalidAttributeIndex;
}

static inline API_AttributeIndex FindBuildingMaterial (const GS::UniString& id) { return FindAttributeByNameOrGuid (API_BuildingMaterialID, id); }
static inline API_AttributeIndex FindComposite (const GS::UniString& id)        { return FindAttributeByNameOrGuid (API_CompWallID, id); }
static inline API_AttributeIndex FindSurfaceMaterial (const GS::UniString& id)  { return FindAttributeByNameOrGuid (API_MaterialID, id); }
static inline API_AttributeIndex FindFillType (const GS::UniString& id)         { return FindAttributeByNameOrGuid (API_FilltypeID, id); }
static inline API_AttributeIndex FindLineType (const GS::UniString& id)         { return FindAttributeByNameOrGuid (API_LinetypeID, id); }
static inline API_AttributeIndex FindComplexProfile (const GS::UniString& id)   { return FindAttributeByNameOrGuid (API_ProfileID, id); }

static inline GS::UniString GetAttributeNameByIndex (API_AttrTypeID typeID, API_AttributeIndex index)
{
	if (index == APIInvalidAttributeIndex) {
		return "";
	}
	API_Attribute attr {};
	attr.header.typeID = typeID;
	attr.header.index = index;
	if (ACAPI_Attribute_Get (&attr) == NoError) {
		if (typeID == API_MaterialID && attr.material.texture.fileLoc != nullptr) {
			delete attr.material.texture.fileLoc;
			attr.material.texture.fileLoc = nullptr;
		}
		return GS::UniString (attr.header.name);
	}
	return "";
}

static inline Int32 FindLibraryPartByName (const GS::UniString& nameOrUnId)
{
	if (nameOrUnId.IsEmpty ()) {
		return 0;
	}

	// 1. Direct search by docu_UName
	API_LibPart lp {};
	CopyUniToUCharBuf (lp.docu_UName, nameOrUnId);
	if (ACAPI_LibraryPart_Search (&lp, false, true) == NoError && lp.index > 0) {
		if (lp.location != nullptr) {
			delete lp.location;
		}
		return lp.index;
	}
	if (lp.location != nullptr) {
		delete lp.location;
		lp.location = nullptr;
	}

	// 2. Fallback: case-insensitive substring scan across loaded library parts
	Int32 count = 0;
	if (ACAPI_LibraryPart_GetNum (&count) == NoError && count > 0) {
		GS::UniString needle = nameOrUnId;
		needle.SetToLowerCase ();
		for (Int32 i = 1; i <= count; ++i) {
			API_LibPart item {};
			item.index = i;
			if (ACAPI_LibraryPart_Get (&item) == NoError) {
				if (item.location != nullptr) {
					delete item.location;
					item.location = nullptr;
				}
				if (!item.isPlaceable) {
					continue;
				}
				GS::UniString dName (item.docu_UName);
				GS::UniString dLow = dName;
				dLow.SetToLowerCase ();
				if (dLow == needle || dLow.Contains (needle) || GS::UniString (item.ownUnID).Contains (nameOrUnId)) {
					return item.index;
				}
			}
		}
	}
	return 0;
}

static inline GS::UniString GetLibraryPartNameByIndex (Int32 libInd)
{
	if (libInd <= 0) {
		return "";
	}
	API_LibPart item {};
	item.index = libInd;
	if (ACAPI_LibraryPart_Get (&item) == NoError) {
		if (item.location != nullptr) {
			delete item.location;
			item.location = nullptr;
		}
		return GS::UniString (item.docu_UName);
	}
	return "";
}

// =============================================================================
// Element Type & Renovation Status String Mappers
// =============================================================================

static inline API_ElemTypeID ElemTypeFromString (const GS::UniString& s)
{
	if (s == "Wall") return API_WallID;
	if (s == "Column") return API_ColumnID;
	if (s == "Beam") return API_BeamID;
	if (s == "Window") return API_WindowID;
	if (s == "Door") return API_DoorID;
	if (s == "Object") return API_ObjectID;
	if (s == "Lamp") return API_LampID;
	if (s == "Slab") return API_SlabID;
	if (s == "Roof") return API_RoofID;
	if (s == "Mesh") return API_MeshID;
	if (s == "Zone") return API_ZoneID;
	if (s == "CurtainWall") return API_CurtainWallID;
	if (s == "Shell") return API_ShellID;
	if (s == "Skylight") return API_SkylightID;
	if (s == "Morph") return API_MorphID;
	if (s == "Stair") return API_StairID;
	if (s == "Railing") return API_RailingID;
	if (s == "Opening") return API_OpeningID;
	if (s == "Text") return API_TextID;
	if (s == "Label") return API_LabelID;
	if (s == "Dimension") return API_DimensionID;
	if (s == "LevelDimension") return API_LevelDimensionID;
	if (s == "RadialDimension") return API_RadialDimensionID;
	if (s == "AngleDimension") return API_AngleDimensionID;
	if (s == "Line") return API_LineID;
	if (s == "PolyLine" || s == "Polyline") return API_PolyLineID;
	if (s == "Arc") return API_ArcID;
	if (s == "Circle") return API_CircleID;
	if (s == "Spline") return API_SplineID;
	if (s == "Hatch" || s == "Fill") return API_HatchID;
	if (s == "Picture" || s == "Figure") return API_PictureID;
	if (s == "CutPlane" || s == "Section") return API_CutPlaneID;
	if (s == "Elevation") return API_ElevationID;
	if (s == "InteriorElevation") return API_InteriorElevationID;
	if (s == "Detail") return API_DetailID;
	if (s == "Worksheet") return API_WorksheetID;
	if (s == "Drawing") return API_DrawingID;
	if (s == "Hotlink") return API_HotlinkID;
	return API_ZombieElemID;
}

static inline GS::UniString ElemTypeToString (const API_ElemType& type)
{
	switch (type.typeID) {
		case API_WallID: return "Wall";
		case API_ColumnID: return "Column";
		case API_BeamID: return "Beam";
		case API_WindowID: return "Window";
		case API_DoorID: return "Door";
		case API_ObjectID: return "Object";
		case API_LampID: return "Lamp";
		case API_SlabID: return "Slab";
		case API_RoofID: return "Roof";
		case API_MeshID: return "Mesh";
		case API_ZoneID: return "Zone";
		case API_CurtainWallID: return "CurtainWall";
		case API_ShellID: return "Shell";
		case API_SkylightID: return "Skylight";
		case API_MorphID: return "Morph";
		case API_StairID: return "Stair";
		case API_RailingID: return "Railing";
		case API_OpeningID: return "Opening";
		case API_TextID: return "Text";
		case API_LabelID: return "Label";
		case API_DimensionID: return "Dimension";
		case API_LevelDimensionID: return "LevelDimension";
		case API_RadialDimensionID: return "RadialDimension";
		case API_AngleDimensionID: return "AngleDimension";
		case API_LineID: return "Line";
		case API_PolyLineID: return "PolyLine";
		case API_ArcID: return "Arc";
		case API_CircleID: return "Circle";
		case API_SplineID: return "Spline";
		case API_HatchID: return "Hatch";
		case API_PictureID: return "Picture";
		case API_CutPlaneID: return "Section";
		case API_ElevationID: return "Elevation";
		case API_InteriorElevationID: return "InteriorElevation";
		case API_DetailID: return "Detail";
		case API_WorksheetID: return "Worksheet";
		case API_DrawingID: return "Drawing";
		case API_HotlinkID: return "Hotlink";
		default: return "Other";
	}
}

static inline API_RenovationStatusType RenovationStatusFromString (const GS::UniString& s)
{
	if (s == "Existing" || s == "existing") return API_ExistingStatus;
	if (s == "ToBeDemolished" || s == "Demolish" || s == "demolish") return API_DemolishedStatus;
	if (s == "New" || s == "new") return API_NewStatus;
	return API_UndefinedStatus;
}

static inline GS::UniString RenovationStatusToString (API_RenovationStatusType st)
{
	switch (st) {
		case API_ExistingStatus: return "Existing";
		case API_DemolishedStatus: return "ToBeDemolished";
		case API_NewStatus: return "New";
		default: return "Undefined";
	}
}

// =============================================================================
// Multi-Contour Polygon + Holes + Arcs Builder & Extractor
// =============================================================================

static inline bool PopulatePolygonInMemo (
	const GS::Array<GS::ObjectState>& outerNodes,
	API_Polygon& outPoly,
	API_ElementMemo& memo,
	const GS::Array<GS::Array<GS::ObjectState>>* holeContours = nullptr,
	const GS::Array<GS::ObjectState>* explicitArcs = nullptr,
	bool closePolygon = true)
{
	if (outerNodes.GetSize () < (closePolygon ? 3U : 2U)) {
		return false;
	}

	GS::Array<API_Coord> allCoords;
	GS::Array<Int32> pendsList;
	GS::Array<API_PolyArc> arcsList;
	pendsList.Push (0);

	auto appendContour = [&] (const GS::Array<GS::ObjectState>& nodes, bool forceClose) {
		if (nodes.GetSize () < (forceClose ? 3U : 2U)) {
			return;
		}
		Int32 startOneBased = (Int32) allCoords.GetSize () + 1;
		GS::Array<API_Coord> cPts;
		GS::Array<double> inlineArcAngles;
		for (UIndex p = 0; p < nodes.GetSize (); ++p) {
			API_Coord c { 0.0, 0.0 };
			nodes[p].Get ("x", c.x);
			nodes[p].Get ("y", c.y);
			cPts.Push (c);
			double arcAng = 0.0;
			if (nodes[p].Get ("arcAngle", arcAng)) {
				inlineArcAngles.Push (arcAng);
			} else if (nodes[p].Get ("arcAngleDeg", arcAng)) {
				inlineArcAngles.Push (arcAng * BK_PI / 180.0);
			} else {
				inlineArcAngles.Push (0.0);
			}
		}

		if (forceClose) {
			if (std::fabs (cPts[0].x - cPts[cPts.GetSize () - 1].x) > 1e-6 ||
				std::fabs (cPts[0].y - cPts[cPts.GetSize () - 1].y) > 1e-6) {
				cPts.Push (cPts[0]);
				inlineArcAngles.Push (0.0);
			}
		}

		for (UIndex k = 0; k < cPts.GetSize (); ++k) {
			allCoords.Push (cPts[k]);
			if (k + 1 < cPts.GetSize () && std::fabs (inlineArcAngles[k]) > 1e-6) {
				API_PolyArc pa {};
				pa.begIndex = startOneBased + (Int32) k;
				pa.endIndex = startOneBased + (Int32) k + 1;
				pa.arcAngle = inlineArcAngles[k];
				arcsList.Push (pa);
			}
		}
		pendsList.Push ((Int32) allCoords.GetSize ());
	};

	appendContour (outerNodes, closePolygon);

	if (closePolygon && holeContours != nullptr) {
		for (UIndex h = 0; h < holeContours->GetSize (); ++h) {
			appendContour ((*holeContours)[h], true);
		}
	}

	if (explicitArcs != nullptr) {
		for (UIndex a = 0; a < explicitArcs->GetSize (); ++a) {
			API_PolyArc pa {};
			(*explicitArcs)[a].Get ("begIndex", pa.begIndex);
			(*explicitArcs)[a].Get ("endIndex", pa.endIndex);
			if (!(*explicitArcs)[a].Get ("arcAngle", pa.arcAngle)) {
				double deg = 0.0;
				if ((*explicitArcs)[a].Get ("arcAngleDeg", deg)) {
					pa.arcAngle = deg * BK_PI / 180.0;
				}
			}
			if (pa.begIndex >= 1 && pa.endIndex > pa.begIndex && std::fabs (pa.arcAngle) > 1e-6) {
				arcsList.Push (pa);
			}
		}
	}

	Int32 nCoords = (Int32) allCoords.GetSize ();
	Int32 nSubPolys = (Int32) pendsList.GetSize () - 1;
	Int32 nArcs = (Int32) arcsList.GetSize ();

	outPoly.nCoords = nCoords;
	outPoly.nSubPolys = nSubPolys;
	outPoly.nArcs = nArcs;

	if (memo.coords != nullptr) BMKillHandle ((GSHandle*) &memo.coords);
	if (memo.pends != nullptr) BMKillHandle ((GSHandle*) &memo.pends);
	if (memo.parcs != nullptr) BMKillHandle ((GSHandle*) &memo.parcs);
	if (memo.vertexIDs != nullptr) BMKillHandle ((GSHandle*) &memo.vertexIDs);
	if (memo.edgeIDs != nullptr) BMKillHandle ((GSHandle*) &memo.edgeIDs);
	if (memo.contourIDs != nullptr) BMKillHandle ((GSHandle*) &memo.contourIDs);

	memo.coords = (API_Coord**) BMAllocateHandle ((nCoords + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
	memo.pends  = (Int32**) BMAllocateHandle ((nSubPolys + 1) * sizeof (Int32), ALLOCATE_CLEAR, 0);
	if (memo.coords == nullptr || memo.pends == nullptr) {
		return false;
	}

	(*memo.coords)[0] = { 0.0, 0.0 };
	for (Int32 k = 0; k < nCoords; ++k) {
		(*memo.coords)[k + 1] = allCoords[k];
	}
	for (Int32 s = 0; s <= nSubPolys; ++s) {
		(*memo.pends)[s] = pendsList[s];
	}

	if (nArcs > 0) {
		memo.parcs = (API_PolyArc**) BMAllocateHandle (nArcs * sizeof (API_PolyArc), ALLOCATE_CLEAR, 0);
		if (memo.parcs != nullptr) {
			for (Int32 a = 0; a < nArcs; ++a) {
				(*memo.parcs)[a] = arcsList[a];
			}
		}
	}

	return true;
}

static inline bool PopulatePolygonFromSpec (const GS::ObjectState& spec, API_Polygon& outPoly, API_ElementMemo& memo, bool closePolygon = true)
{
	GS::Array<GS::ObjectState> outerNodes;
	if (!spec.Get ("polygon", outerNodes)) {
		spec.Get ("points", outerNodes);
	}
	if (outerNodes.IsEmpty ()) {
		return false;
	}

	GS::Array<GS::Array<GS::ObjectState>> holes;
	spec.Get ("holes", holes);

	GS::Array<GS::ObjectState> arcs;
	spec.Get ("arcs", arcs);

	return PopulatePolygonInMemo (
		outerNodes,
		outPoly,
		memo,
		holes.IsEmpty () ? nullptr : &holes,
		arcs.IsEmpty () ? nullptr : &arcs,
		closePolygon
	);
}

static inline void ExtractPolygonFromMemo (const API_Guid& guid, GS::ObjectState& outItem)
{
	API_ElementMemo memo {};
	if (ACAPI_Element_GetMemo (guid, &memo, APIMemoMask_Polygon) == NoError && memo.coords != nullptr && memo.pends != nullptr) {
		Int32 nSub = (Int32) (BMGetHandleSize ((GSHandle) memo.pends) / sizeof (Int32)) - 1;
		Int32 nTotalCoords = (Int32) (BMGetHandleSize ((GSHandle) memo.coords) / sizeof (API_Coord)) - 1;
		if (nSub >= 1 && nTotalCoords >= 2) {
			GS::Array<GS::ObjectState> outerPts;
			Int32 end1 = (*memo.pends)[1];
			for (Int32 k = 1; k <= end1 && k <= nTotalCoords; ++k) {
				GS::ObjectState pt;
				pt.Add ("x", (*memo.coords)[k].x);
				pt.Add ("y", (*memo.coords)[k].y);
				outerPts.Push (pt);
			}
			outItem.Add ("polygon", outerPts);

			if (nSub > 1) {
				GS::Array<GS::Array<GS::ObjectState>> holesArr;
				for (Int32 s = 2; s <= nSub; ++s) {
					GS::Array<GS::ObjectState> hPts;
					Int32 begIdx = (*memo.pends)[s - 1] + 1;
					Int32 endIdx = (*memo.pends)[s];
					for (Int32 k = begIdx; k <= endIdx && k <= nTotalCoords; ++k) {
						GS::ObjectState pt;
						pt.Add ("x", (*memo.coords)[k].x);
						pt.Add ("y", (*memo.coords)[k].y);
						hPts.Push (pt);
					}
					holesArr.Push (hPts);
				}
				outItem.Add ("holes", holesArr);
			}
		}
	}
	ACAPI_DisposeElemMemoHdls (&memo);
}

// =============================================================================
// GDL Parameter & Assembly Segment Helpers
// =============================================================================

static inline GS::UniString GdlParamTypeToString (API_AddParID typeID, short typeMod)
{
	if (typeMod == API_ParArray) return "Array";
	switch (typeID) {
		case APIParT_Integer:      return "Integer";
		case APIParT_Length:       return "Length";
		case APIParT_Angle:        return "Angle";
		case APIParT_RealNum:      return "Real";
		case APIParT_LightSw:      return "LightSwitch";
		case APIParT_ColRGB:       return "ColorRGB";
		case APIParT_Intens:       return "Intensity";
		case APIParT_LineTyp:      return "LineType";
		case APIParT_Mater:        return "Material";
		case APIParT_FillPat:      return "Fill";
		case APIParT_PenCol:       return "Pen";
		case APIParT_CString:      return "String";
		case APIParT_Boolean:      return "Boolean";
		case APIParT_Separator:    return "Separator";
		case APIParT_Title:        return "Title";
		case APIParT_BuildingMaterial: return "BuildingMaterial";
		case APIParT_Profile:      return "Profile";
		default:                   return "Other";
	}
}

static inline GS::Array<GS::UniString> ValidateGdlMaterials (const GS::UniString& script3D)
{
	GS::Array<GS::UniString> missing;
	if (script3D.IsEmpty ()) {
		return missing;
	}
	GS::UniString upper = script3D;
	upper.SetToUpperCase ();
	UIndex pos = 0;
	const UIndex len = script3D.GetLength ();
	while (pos < len) {
		UIndex found = upper.FindFirst ("MATERIAL", pos);
		if (found == MaxUIndex) break;
		pos = found + 8;
		// Skip whitespace
		while (pos < len && (script3D[pos] == ' ' || script3D[pos] == '\t')) ++pos;
		if (pos < len && script3D[pos] == '"') {
			++pos;
			UIndex closeQ = script3D.FindFirst ('"', pos);
			if (closeQ == MaxUIndex) break;
			GS::UniString matName = script3D.GetSubstring (pos, closeQ - pos);
			pos = closeQ + 1;
			if (!matName.IsEmpty () && FindSurfaceMaterial (matName) == APIInvalidAttributeIndex) {
				bool dup = false;
				for (UIndex m = 0; m < missing.GetSize (); ++m) {
					if (missing[m] == matName) { dup = true; break; }
				}
				if (!dup) missing.Push (matName);
			}
		}
	}
	return missing;
}

static inline Int32 ApplyGDLParamUpdates (API_AddParType** paramsHdl, const GS::Array<GS::ObjectState>& updates)
{
	if (paramsHdl == nullptr || updates.IsEmpty ()) {
		return 0;
	}
	GSSize numParams = BMGetHandleSize ((GSHandle) paramsHdl) / sizeof (API_AddParType);
	Int32 updatedCount = 0;

	for (UIndex u = 0; u < updates.GetSize (); ++u) {
		GS::UniString targetName;
		if (!updates[u].Get ("name", targetName) || targetName.IsEmpty ()) {
			continue;
		}
		for (GSSize i = 0; i < numParams; ++i) {
			API_AddParType& par = (*paramsHdl)[i];
			if (GS::UniString (par.name) == targetName) {
				// CRITICAL SAFETY: Never overwrite array handles or separator/zombie params as scalar reals!
				if (par.typeMod == API_ParArray || par.typeID == API_ZombieParT || par.typeID == APIParT_Separator) {
					break;
				}
				if (par.typeID == APIParT_CString || par.typeID == APIParT_Title) {
					GS::UniString newStr;
					if (updates[u].Get ("valueStr", newStr)) {
						CopyUniToUCharBuf (par.value.uStr, newStr);
						updatedCount++;
					}
				} else if (par.typeID == APIParT_Boolean) {
					bool bVal = false;
					double newNum = 0.0;
					if (updates[u].Get ("valueBool", bVal)) {
						par.value.real = bVal ? 1.0 : 0.0;
						updatedCount++;
					} else if (updates[u].Get ("valueNum", newNum)) {
						par.value.real = (std::fabs (newNum) > 1e-6) ? 1.0 : 0.0;
						updatedCount++;
					}
				} else if (par.typeID == APIParT_Mater) {
					GS::UniString surfName;
					double newNum = 0.0;
					if (updates[u].Get ("valueStr", surfName) && !surfName.IsEmpty ()) {
						API_AttributeIndex sIdx = FindSurfaceMaterial (surfName);
						if (sIdx != APIInvalidAttributeIndex) {
							par.value.real = (double) sIdx.ToInt32_Deprecated ();
							updatedCount++;
						}
					} else if (updates[u].Get ("valueNum", newNum)) {
						par.value.real = newNum;
						updatedCount++;
					}
				} else {
					double newNum = 0.0;
					if (updates[u].Get ("valueNum", newNum)) {
						par.value.real = newNum;
						updatedCount++;
					}
				}
				break;
			}
		}
	}
	return updatedCount;
}

static inline bool ApplyAssemblySegmentSpec (const GS::ObjectState& spec, API_AssemblySegmentData& segData)
{
	bool changed = false;

	bool isCirc = false;
	if (spec.Get ("isCircular", isCirc)) {
		segData.circleBased = isCirc;
		changed = true;
	}

	double w = 0.0;
	if (spec.Get ("width", w) && w > 1e-4) {
		segData.isWidthAndHeightLinked = false;
		segData.nominalWidth = w;
		segData.endWidth = w;
		changed = true;
	}

	double d = 0.0;
	if ((spec.Get ("depth", d) || spec.Get ("segmentHeight", d)) && d > 1e-4) {
		segData.isWidthAndHeightLinked = false;
		segData.nominalHeight = d;
		segData.endHeight = d;
		changed = true;
	}

	if (isCirc && w > 1e-4 && !spec.Contains ("depth") && !spec.Contains ("segmentHeight")) {
		segData.nominalHeight = w;
		segData.endHeight = w;
	}

	GS::UniString bmatStr;
	if (spec.Get ("buildingMaterial", bmatStr) && !bmatStr.IsEmpty ()) {
		API_AttributeIndex bmIdx = FindBuildingMaterial (bmatStr);
		if (bmIdx != APIInvalidAttributeIndex) {
			segData.modelElemStructureType = API_BasicStructure;
			segData.buildingMaterial = bmIdx;
			changed = true;
		}
	}

	GS::UniString profStr;
	if (spec.Get ("profileName", profStr) && !profStr.IsEmpty ()) {
		API_AttributeIndex pIdx = FindComplexProfile (profStr);
		if (pIdx != APIInvalidAttributeIndex) {
			segData.modelElemStructureType = API_ProfileStructure;
			segData.profileAttr = pIdx;
			changed = true;
		}
	}

	return changed;
}

// =============================================================================
// BimKernel Base Command
// =============================================================================

class BimKernelBaseCommand : public API_AddOnCommand {
public:
	virtual GS::String GetNamespace () const override
	{
		return "BimKernel";
	}

	virtual GS::Optional<GS::UniString> GetSchemaDefinitions () const override
	{
		return GS::NoValue;
	}

	virtual GS::Optional<GS::UniString> GetInputParametersSchema () const override
	{
		return GS::NoValue;
	}

	virtual GS::Optional<GS::UniString> GetResponseSchema () const override
	{
		return GS::NoValue;
	}

	virtual API_AddOnCommandExecutionPolicy GetExecutionPolicy () const override
	{
		return API_AddOnCommandExecutionPolicy::ScheduleForExecutionOnMainThread;
	}

	virtual bool IsProcessWindowVisible () const override
	{
		return false;
	}

	virtual void OnResponseValidationFailed (const GS::ObjectState& /*response*/) const override
	{
	}
};

#endif // BIMKERNEL_HELPERS_HPP

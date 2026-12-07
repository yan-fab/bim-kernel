#ifndef BIMKERNEL_DOC_COMMANDS_HPP
#define BIMKERNEL_DOC_COMMANDS_HPP

#include "BimKernelHelpers.hpp"
#include "FileSystem.hpp"

// =============================================================================
// 24. ManageSectionsAndElevations Command (list, create, goTo, delete)
// =============================================================================

class ManageSectionsAndElevationsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageSectionsAndElevations";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "list";
		parameters.Get ("action", action);

		if (action == "list") {
			GS::Array<GS::ObjectState> items;

			auto collectDbs = [&] (API_WindowTypeID wType, const char* typeLabel) {
				GS::Array<API_DatabaseUnId> dbs = ACAPI_Database_GetDatabasesForType (wType);
				for (UIndex i = 0; i < dbs.GetSize (); ++i) {
					API_DatabaseInfo dbInfo {};
					dbInfo.typeID = wType;
					dbInfo.databaseUnId = dbs[i];
					if (ACAPI_Window_GetDatabaseInfo (&dbInfo) == NoError) {
						GS::ObjectState st;
						st.Add ("type", typeLabel);
						st.Add ("databaseGuid", APIGuidToString (dbInfo.databaseUnId.elemSetId));
						st.Add ("linkedElementGuid", APIGuidToString (dbInfo.linkedElement));
						st.Add ("name", GS::UniString (dbInfo.name));
						st.Add ("title", GS::UniString (dbInfo.title));
						st.Add ("ref", GS::UniString (dbInfo.ref));
						items.Push (st);
					}
				}
			};

			collectDbs (APIWind_SectionID, "Section");
			collectDbs (APIWind_ElevationID, "Elevation");
			collectDbs (APIWind_InteriorElevationID, "InteriorElevation");

			res.Add ("success", true);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("items", items);
			return res;
		}

		if (action == "goTo") {
			GS::UniString guidStr;
			if (!parameters.Get ("databaseGuid", guidStr) || guidStr.IsEmpty ()) {
				parameters.Get ("guid", guidStr);
			}
			if (guidStr.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "databaseGuid parameter is required");
				return res;
			}
			GS::UniString kind = "Section";
			parameters.Get ("type", kind);
			API_WindowTypeID wType = APIWind_SectionID;
			if (kind == "Elevation") wType = APIWind_ElevationID;
			else if (kind == "InteriorElevation") wType = APIWind_InteriorElevationID;

			API_DatabaseInfo targetDb {};
			targetDb.typeID = wType;
			targetDb.databaseUnId.elemSetId = APIGuidFromString (guidStr.ToCStr ());
			GSErrCode dbErr = ACAPI_Database_ChangeCurrentDatabase (&targetDb);

			API_WindowInfo winInfo {};
			winInfo.typeID = wType;
			winInfo.databaseUnId = targetDb.databaseUnId;
			GSErrCode winErr = ACAPI_Window_ChangeWindow (&winInfo);

			res.Add ("success", dbErr == NoError || winErr == NoError);
			res.Add ("databaseGuid", guidStr);
			return res;
		}

		if (action == "create") {
			GS::UniString kind = "Section";
			parameters.Get ("type", kind);
			const bool isElev = (kind == "Elevation");

			double begX = 0.0, begY = 0.0, endX = 10.0, endY = 0.0;
			parameters.Get ("begX", begX);
			parameters.Get ("begY", begY);
			parameters.Get ("endX", endX);
			parameters.Get ("endY", endY);

			double dx = endX - begX;
			double dy = endY - begY;
			double len = std::hypot (dx, dy);
			if (len < 1e-4) {
				res.Add ("success", false);
				res.Add ("error", "Section/Elevation line length must be > 0");
				return res;
			}

			// Default look vector: 90 deg counter-clockwise from (beg -> end), or explicit lookX/lookY
			double depth = 25.0;
			parameters.Get ("depth", depth);
			double lookX = begX - (dy / len) * depth;
			double lookY = begY + (dx / len) * depth;
			if (parameters.Contains ("lookX") && parameters.Contains ("lookY")) {
				parameters.Get ("lookX", lookX);
				parameters.Get ("lookY", lookY);
			}

			GS::UniString name = isElev ? "Fachada Automática" : "Corte Automático";
			parameters.Get ("name", name);
			GS::UniString markerId = isElev ? "E-01" : "C-01";
			parameters.Get ("markerId", markerId);

			DatabaseSwitcher dbSwitch;
			dbSwitch.SwitchTo (APIWind_FloorPlanID);

			API_Guid createdGuid = APINULLGuid;
			API_Guid createdDbGuid = APINULLGuid;
			GSErrCode createErr = NoError;

			ACAPI_CallUndoableCommand ("Create Section/Elevation", [&] () -> GSErrCode {
				API_Element element {};
				API_ElementMemo memo {};
				API_SubElement marker {};

				element.header.type = isElev ? API_ElevationID : API_CutPlaneID;
				marker.subType = (API_SubElementType) (APISubElement_MainMarker);

				createErr = ACAPI_Element_GetDefaultsExt (&element, &memo, 1UL, &marker);
				if (createErr != NoError) {
					ACAPI_DisposeElemMemoHdls (&memo);
					ACAPI_DisposeElemMemoHdls (&marker.memo);
					return createErr;
				}

				Int32 floorInd = 0;
				if (parameters.Get ("floorInd", floorInd)) {
					element.header.floorInd = (short) floorInd;
				}
				GS::UniString layerName;
				if (parameters.Get ("layerName", layerName) && !layerName.IsEmpty ()) {
					API_AttributeIndex lIdx = FindOrCreateLayerByName (layerName);
					if (lIdx != APIInvalidAttributeIndex) {
						element.header.layer = lIdx;
					}
				}

				marker.subElem.object.useObjPens = true;
				API_SectionSegment& seg = isElev ? element.elevation.segment : element.cutPlane.segment;
				CopyUniToUCharBuf (seg.cutPlName, name);
				CopyUniToUCharBuf (seg.cutPlIdStr, markerId);

				if (parameters.Contains ("minZ") && parameters.Contains ("maxZ")) {
					seg.vertRange = APIVerRange_Limited;
					parameters.Get ("minZ", seg.vertMin);
					parameters.Get ("maxZ", seg.vertMax);
				} else {
					seg.vertRange = APIVerRange_Infinite;
				}

				if (memo.sectionSegmentMainCoords != nullptr) {
					BMKillPtr ((GSPtr*) &memo.sectionSegmentMainCoords);
				}
				memo.sectionSegmentMainCoords = (API_Coord*) BMAllocatePtr (2 * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
				memo.sectionSegmentMainCoords[0] = { begX, begY };
				memo.sectionSegmentMainCoords[1] = { endX, endY };
				seg.nMainCoord = 2;

				if (memo.sectionSegmentDepthCoords != nullptr) {
					BMKillPtr ((GSPtr*) &memo.sectionSegmentDepthCoords);
				}
				memo.sectionSegmentDepthCoords = (API_Coord*) BMAllocatePtr (2 * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
				memo.sectionSegmentDepthCoords[0] = { lookX, lookY };
				memo.sectionSegmentDepthCoords[1] = { lookX + dx, lookY + dy };
				seg.nDepthCoord = 2;

				if (isElev) {
					element.elevation.linkData.sourceMarker = true;
				} else {
					element.cutPlane.linkData.sourceMarker = true;
				}
				marker.subType = APISubElement_MainMarker;

				createErr = ACAPI_Element_CreateExt (&element, &memo, 1UL, &marker);
				if (createErr == NoError) {
					createdGuid = element.header.guid;
					createdDbGuid = seg.databaseID.elemSetId;
				}

				ACAPI_DisposeElemMemoHdls (&memo);
				ACAPI_DisposeElemMemoHdls (&marker.memo);
				return createErr;
			});

			res.Add ("success", createErr == NoError);
			res.Add ("elementGuid", APIGuidToString (createdGuid));
			res.Add ("databaseGuid", APIGuidToString (createdDbGuid));
			res.Add ("name", name);
			res.Add ("markerId", markerId);
			if (createErr != NoError) {
				res.Add ("errorCode", (Int32) createErr);
			}
			return res;
		}

		if (action == "delete") {
			GS::UniString elemGuidStr;
			parameters.Get ("elementGuid", elemGuidStr);
			if (elemGuidStr.IsEmpty ()) {
				parameters.Get ("guid", elemGuidStr);
			}
			if (elemGuidStr.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "elementGuid is required for action='delete'");
				return res;
			}
			DatabaseSwitcher dbSwitch;
			dbSwitch.SwitchTo (APIWind_FloorPlanID);
			GS::Array<API_Guid> delGuids;
			delGuids.Push (APIGuidFromString (elemGuidStr.ToCStr ()));
			GSErrCode err = ACAPI_CallUndoableCommand ("Delete Section/Elevation", [&] () -> GSErrCode {
				return ACAPI_Element_Delete (delGuids);
			});
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'list', 'create', 'goTo', or 'delete'");
		return res;
	}
};

// =============================================================================
// 25. ManageDetailsAndWorksheets Command (list, create, modify, delete, goTo)
// =============================================================================

class ManageDetailsAndWorksheetsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageDetailsAndWorksheets";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "list";
		parameters.Get ("action", action);

		if (action == "list") {
			GS::Array<GS::ObjectState> items;
			auto collectDbs = [&] (API_WindowTypeID wType, const char* label) {
				GS::Array<API_DatabaseUnId> dbs = ACAPI_Database_GetDatabasesForType (wType);
				for (UIndex i = 0; i < dbs.GetSize (); ++i) {
					API_DatabaseInfo dbInfo {};
					dbInfo.typeID = wType;
					dbInfo.databaseUnId = dbs[i];
					if (ACAPI_Window_GetDatabaseInfo (&dbInfo) == NoError) {
						GS::ObjectState st;
						st.Add ("type", label);
						st.Add ("databaseGuid", APIGuidToString (dbInfo.databaseUnId.elemSetId));
						st.Add ("name", GS::UniString (dbInfo.name));
						st.Add ("title", GS::UniString (dbInfo.title));
						st.Add ("ref", GS::UniString (dbInfo.ref));
						items.Push (st);
					}
				}
			};
			collectDbs (APIWind_DetailID, "Detail");
			collectDbs (APIWind_WorksheetID, "Worksheet");

			res.Add ("success", true);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("items", items);
			return res;
		}

		GS::UniString kind = "Worksheet";
		parameters.Get ("type", kind);
		const API_WindowTypeID wType = (kind == "Detail") ? APIWind_DetailID : APIWind_WorksheetID;

		if (action == "create") {
			GS::UniString name = (wType == APIWind_DetailID) ? "Novo Detalhe Construtivo" : "Nova Folha de Trabalho";
			parameters.Get ("name", name);
			GS::UniString refId = (wType == APIWind_DetailID) ? "DET-01" : "FT-01";
			parameters.Get ("ref", refId);

			API_DatabaseInfo dbInfo {};
			dbInfo.typeID = wType;
			CopyUniToUCharBuf (dbInfo.name, name);
			CopyUniToUCharBuf (dbInfo.ref, refId);

			GSErrCode err = ACAPI_CallUndoableCommand ("Create Detail/Worksheet Database", [&] () -> GSErrCode {
				return ACAPI_Database_NewDatabase (&dbInfo);
			});

			bool goTo = false;
			if (err == NoError && parameters.Get ("goTo", goTo) && goTo) {
				ACAPI_Database_ChangeCurrentDatabase (&dbInfo);
				API_WindowInfo winInfo {};
				winInfo.typeID = wType;
				winInfo.databaseUnId = dbInfo.databaseUnId;
				ACAPI_Window_ChangeWindow (&winInfo);
			}

			res.Add ("success", err == NoError);
			res.Add ("type", kind);
			res.Add ("databaseGuid", APIGuidToString (dbInfo.databaseUnId.elemSetId));
			res.Add ("name", name);
			res.Add ("ref", refId);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		GS::UniString guidStr;
		if (!parameters.Get ("databaseGuid", guidStr) || guidStr.IsEmpty ()) {
			parameters.Get ("guid", guidStr);
		}
		if (guidStr.IsEmpty ()) {
			res.Add ("success", false);
			res.Add ("error", "databaseGuid is required");
			return res;
		}

		API_DatabaseInfo dbInfo {};
		dbInfo.typeID = wType;
		dbInfo.databaseUnId.elemSetId = APIGuidFromString (guidStr.ToCStr ());
		if (ACAPI_Window_GetDatabaseInfo (&dbInfo) != NoError) {
			// Try alternate type if user omitted 'type'
			dbInfo.typeID = (wType == APIWind_DetailID) ? APIWind_WorksheetID : APIWind_DetailID;
			if (ACAPI_Window_GetDatabaseInfo (&dbInfo) != NoError) {
				res.Add ("success", false);
				res.Add ("error", "Detail/Worksheet database not found");
				return res;
			}
		}

		if (action == "goTo") {
			GSErrCode dbErr = ACAPI_Database_ChangeCurrentDatabase (&dbInfo);
			API_WindowInfo winInfo {};
			winInfo.typeID = dbInfo.typeID;
			winInfo.databaseUnId = dbInfo.databaseUnId;
			GSErrCode winErr = ACAPI_Window_ChangeWindow (&winInfo);
			res.Add ("success", dbErr == NoError || winErr == NoError);
			res.Add ("databaseGuid", guidStr);
			return res;
		}

		if (action == "modify") {
			GS::UniString newName, newRef;
			if (parameters.Get ("name", newName) && !newName.IsEmpty ()) {
				CopyUniToUCharBuf (dbInfo.name, newName);
			}
			if (parameters.Get ("ref", newRef) && !newRef.IsEmpty ()) {
				CopyUniToUCharBuf (dbInfo.ref, newRef);
			}
			GSErrCode err = ACAPI_CallUndoableCommand ("Modify Detail/Worksheet", [&] () -> GSErrCode {
				return ACAPI_Database_ModifyDatabase (&dbInfo);
			});
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "delete") {
			API_DatabaseInfo curDb {};
			ACAPI_Database_GetCurrentDatabase (&curDb);
			if (curDb.databaseUnId.elemSetId == dbInfo.databaseUnId.elemSetId) {
				API_DatabaseInfo planDb {};
				planDb.typeID = APIWind_FloorPlanID;
				ACAPI_Database_ChangeCurrentDatabase (&planDb);
			}
			GSErrCode err = ACAPI_CallUndoableCommand ("Delete Detail/Worksheet", [&] () -> GSErrCode {
				return ACAPI_Database_DeleteDatabase (&dbInfo);
			});
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'list', 'create', 'modify', 'delete', or 'goTo'");
		return res;
	}
};

// =============================================================================
// 26. Manage2DDrafting Command (Line, PolyLine, Arc, Circle, Spline, Hatch/Fill, Text, Picture)
// =============================================================================

class Manage2DDraftingCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "Manage2DDrafting";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::Array<GS::ObjectState> items;
		if (!parameters.Get ("elements", items) || items.IsEmpty ()) {
			res.Add ("success", false);
			res.Add ("error", "elements array parameter is required");
			return res;
		}

		DatabaseSwitcher dbSwitch;
		if (!dbSwitch.SwitchToByParams (parameters)) {
			res.Add ("success", false);
			res.Add ("error", "Failed to switch to requested target database");
			return res;
		}

		GS::Array<GS::UniString> createdGuids;
		GSErrCode lastErr = NoError;

		ACAPI_CallUndoableCommand ("Create 2D Drafting Elements", [&] () -> GSErrCode {
			for (UIndex i = 0; i < items.GetSize (); ++i) {
				const GS::ObjectState& spec = items[i];
				GS::UniString typeStr = "Line";
				spec.Get ("type", typeStr);

				API_Element element {};
				API_ElementMemo memo {};
				bool useMemo = false;

				if (typeStr == "Line") element.header.type = API_LineID;
				else if (typeStr == "PolyLine" || typeStr == "Polyline") element.header.type = API_PolyLineID;
				else if (typeStr == "Arc") element.header.type = API_ArcID;
				else if (typeStr == "Circle") element.header.type = API_CircleID;
				else if (typeStr == "Spline") element.header.type = API_SplineID;
				else if (typeStr == "Hatch" || typeStr == "Fill") element.header.type = API_HatchID;
				else if (typeStr == "Text") element.header.type = API_TextID;
				else if (typeStr == "Picture" || typeStr == "Figure" || typeStr == "Image") element.header.type = API_PictureID;
				else continue;

				if (ACAPI_Element_GetDefaults (&element, nullptr) != NoError) {
					continue;
				}

				Int32 floorInd = 0;
				if (spec.Get ("floorInd", floorInd)) {
					element.header.floorInd = (short) floorInd;
				}

				GS::UniString layerName;
				if (spec.Get ("layerName", layerName) && !layerName.IsEmpty ()) {
					API_AttributeIndex lIdx = FindOrCreateLayerByName (layerName);
					if (lIdx != APIInvalidAttributeIndex) {
						element.header.layer = lIdx;
					}
				}

				Int32 penVal = 0;
				GS::UniString ltypeStr;

				if (element.header.type == API_LineID) {
					spec.Get ("begX", element.line.begC.x);
					spec.Get ("begY", element.line.begC.y);
					spec.Get ("endX", element.line.endC.x);
					spec.Get ("endY", element.line.endC.y);
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.line.linePen.penIndex = (short) penVal;
					}
					if (spec.Get ("lineType", ltypeStr) && !ltypeStr.IsEmpty ()) {
						API_AttributeIndex ltIdx = FindLineType (ltypeStr);
						if (ltIdx != APIInvalidAttributeIndex) element.line.ltypeInd = ltIdx;
					}
				} else if (element.header.type == API_PolyLineID) {
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.polyLine.linePen.penIndex = (short) penVal;
					}
					if (spec.Get ("lineType", ltypeStr) && !ltypeStr.IsEmpty ()) {
						API_AttributeIndex ltIdx = FindLineType (ltypeStr);
						if (ltIdx != APIInvalidAttributeIndex) element.polyLine.ltypeInd = ltIdx;
					}
					bool closed = false;
					spec.Get ("closed", closed);
					if (!PopulatePolygonFromSpec (spec, element.polyLine.poly, memo, closed)) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}
					useMemo = true;
				} else if (element.header.type == API_CircleID || element.header.type == API_ArcID) {
					spec.Get ("cx", element.arc.origC.x);
					spec.Get ("cy", element.arc.origC.y);
					spec.Get ("radius", element.arc.r);
					element.arc.ratio = 1.0;
					spec.Get ("ratio", element.arc.ratio);
					element.arc.angle = 0.0;
					if (element.header.type == API_ArcID) {
						double begDeg = 0.0, endDeg = 180.0;
						if (spec.Get ("begAngDeg", begDeg) && spec.Get ("endAngDeg", endDeg)) {
							element.arc.begAng = begDeg * BK_PI / 180.0;
							element.arc.endAng = endDeg * BK_PI / 180.0;
						} else {
							spec.Get ("begAng", element.arc.begAng);
							spec.Get ("endAng", element.arc.endAng);
						}
					}
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.arc.linePen.penIndex = (short) penVal;
					}
					if (spec.Get ("lineType", ltypeStr) && !ltypeStr.IsEmpty ()) {
						API_AttributeIndex ltIdx = FindLineType (ltypeStr);
						if (ltIdx != APIInvalidAttributeIndex) element.arc.ltypeInd = ltIdx;
					}
				} else if (element.header.type == API_SplineID) {
					GS::Array<GS::ObjectState> pts;
					if (!spec.Get ("points", pts)) spec.Get ("polygon", pts);
					if (pts.GetSize () < 2) continue;
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.spline.linePen.penIndex = (short) penVal;
					}
					bool closed = false;
					spec.Get ("closed", closed);
					const short nCoords = (short) pts.GetSize ();
					memo.coords = (API_Coord**) BMAllocateHandle (nCoords * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
					memo.bezierDirs = (API_SplineDir**) BMAllocateHandle (nCoords * sizeof (Geometry::DirType), ALLOCATE_CLEAR, 0);
					if (memo.coords != nullptr && memo.bezierDirs != nullptr) {
						for (short k = 0; k < nCoords; ++k) {
							pts[k].Get ("x", (*memo.coords)[k].x);
							pts[k].Get ("y", (*memo.coords)[k].y);
						}
						Geometry::CalcSpline ((Coord*) *memo.coords, (Geometry::DirType*) *memo.bezierDirs, nCoords, closed);
						useMemo = true;
					}
				} else if (element.header.type == API_HatchID) {
					GS::UniString fillName;
					if (spec.Get ("fillName", fillName) && !fillName.IsEmpty ()) {
						API_AttributeIndex fIdx = FindFillType (fillName);
						if (fIdx != APIInvalidAttributeIndex) {
							element.hatch.hatchType = API_FillHatch;
							element.hatch.fillInd = fIdx;
						}
					}
					GS::UniString bmatName;
					if (spec.Get ("buildingMaterial", bmatName) && !bmatName.IsEmpty ()) {
						API_AttributeIndex bmIdx = FindBuildingMaterial (bmatName);
						if (bmIdx != APIInvalidAttributeIndex) {
							element.hatch.hatchType = API_BuildingMaterialHatch;
							element.hatch.buildingMaterial = bmIdx;
						}
					}
					if (spec.Get ("fillPen", penVal) && penVal >= 0) {
						element.hatch.fillPen.penIndex = (short) penVal;
					}
					if (spec.Get ("fillBGPen", penVal)) {
						element.hatch.fillBGPen = (short) penVal;
					}
					if (spec.Get ("contPen", penVal) && penVal >= 0) {
						element.hatch.contPen.penIndex = (short) penVal;
					}
					bool showArea = false;
					if (spec.Get ("showArea", showArea)) {
						element.hatch.showArea = showArea;
					}
					if (!PopulatePolygonFromSpec (spec, element.hatch.poly, memo, true)) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}
					useMemo = true;
				} else if (element.header.type == API_TextID) {
					GS::UniString content;
					if (!spec.Get ("content", content)) spec.Get ("text", content);
					if (content.IsEmpty ()) continue;
					memo.textContent = new GS::UniString (content);
					useMemo = true;

					spec.Get ("posX", element.text.loc.x);
					spec.Get ("posY", element.text.loc.y);
					spec.Get ("size", element.text.size);
					spec.Get ("angle", element.text.angle);
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.text.pen = (short) penVal;
					}
					element.text.anchor = APIAnc_MM;
					Int32 anc = 0;
					if (spec.Get ("anchorPoint", anc)) {
						element.text.anchor = (API_AnchorID) anc;
					}
					element.text.nonBreaking = true;
					bool frame = false;
					if (spec.Get ("frame", frame)) {
						element.text.usedContour = frame;
					}
					bool fill = false;
					if (spec.Get ("fill", fill)) {
						element.text.usedFill = fill;
					}
				} else if (element.header.type == API_PictureID) {
					GS::UniString filePath;
					if (!spec.Get ("filePath", filePath) || filePath.IsEmpty ()) {
						continue;
					}
					IO::Location loc (filePath);
					Int32 hSize = 0, vSize = 0, hRes = 72, vRes = 72, pixelBitNum = 24;
					if (GX::ImageBase::GetFileInfo (loc, &hSize, &vSize, &hRes, &vRes, &pixelBitNum) != NoError || hSize <= 0 || vSize <= 0) {
						continue;
					}

					double posX = 0.0, posY = 0.0;
					spec.Get ("posX", posX);
					spec.Get ("posY", posY);

					element.picture.mirrored = false;
					element.picture.pixelSizeX = (short) hSize;
					element.picture.pixelSizeY = (short) vSize;
					element.picture.rotAngle = 0.0;
					spec.Get ("angle", element.picture.rotAngle);
					element.picture.anchorPoint = APIAnc_LB;
					Int32 anc = 0;
					if (spec.Get ("anchorPoint", anc)) {
						element.picture.anchorPoint = (API_AnchorID) anc;
					}
					element.picture.transparent = false;
					spec.Get ("transparent", element.picture.transparent);

					double width = 0.0, height = 0.0;
					bool hasW = spec.Get ("width", width) && width > 1e-5;
					bool hasH = spec.Get ("height", height) && height > 1e-5;
					if (hasW || hasH) {
						element.picture.usePixelSize = false;
						if (hasW && !hasH) height = width * ((double) vSize / (double) hSize);
						if (hasH && !hasW) width = height * ((double) hSize / (double) vSize);
						element.picture.destBox.xMin = posX;
						element.picture.destBox.yMin = posY;
						element.picture.destBox.xMax = posX + width;
						element.picture.destBox.yMax = posY + height;
					} else {
						element.picture.usePixelSize = true;
						element.picture.destBox.xMin = posX;
						element.picture.destBox.yMin = posY;
					}

					GS::UniString lowPath = filePath;
					lowPath.SetToLowerCase ();
					if (lowPath.EndsWith (".png")) element.picture.storageFormat = APIPictForm_PNG;
					else if (lowPath.EndsWith (".jpg") || lowPath.EndsWith (".jpeg")) element.picture.storageFormat = APIPictForm_JPEG;
					else if (lowPath.EndsWith (".tif") || lowPath.EndsWith (".tiff")) element.picture.storageFormat = APIPictForm_TIFF;
					else if (lowPath.EndsWith (".gif")) element.picture.storageFormat = APIPictForm_GIF;
					else if (lowPath.EndsWith (".bmp")) element.picture.storageFormat = APIPictForm_Bitmap;
					else element.picture.storageFormat = APIPictForm_Default;

					GS::UniString pictName = "EmbeddedImage";
					spec.Get ("name", pictName);
					CopyUniToUCharBuf (element.picture.pictName, pictName);

					IO::File imgFile (loc);
					USize nBytes = 0, rwNum = 0;
					if (imgFile.Open (IO::File::ReadMode) == NoError && imgFile.GetDataLength (&nBytes) == NoError && nBytes > 0) {
						memo.pictHdl = BMAllocateHandle (nBytes, ALLOCATE_CLEAR, 0);
						if (memo.pictHdl != nullptr) {
							imgFile.ReadBin (*memo.pictHdl, nBytes, &rwNum);
							useMemo = (rwNum == nBytes);
						}
					}
					imgFile.Close ();
					if (!useMemo) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}
				}

				GSErrCode crErr = ACAPI_Element_Create (&element, useMemo ? &memo : nullptr);
				if (useMemo) {
					ACAPI_DisposeElemMemoHdls (&memo);
				}

				if (crErr == NoError) {
					createdGuids.Push (APIGuidToString (element.header.guid));
					GS::UniString elemId;
					if (spec.Get ("elemId", elemId) && !elemId.IsEmpty ()) {
						ACAPI_Element_ChangeElementInfoString (&element.header.guid, &elemId);
					}
				} else {
					lastErr = crErr;
				}
			}
			return NoError;
		});

		res.Add ("success", !createdGuids.IsEmpty ());
		res.Add ("createdCount", (Int32) createdGuids.GetSize ());
		res.Add ("createdGuids", createdGuids);
		if (lastErr != NoError) res.Add ("lastError", (Int32) lastErr);
		return res;
	}
};

// =============================================================================
// 27. ManageDimensions Command (Linear chain, Level, Angle, Radial)
// =============================================================================

class ManageDimensionsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageDimensions";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::Array<GS::ObjectState> dims;
		if (!parameters.Get ("dimensions", dims) || dims.IsEmpty ()) {
			res.Add ("success", false);
			res.Add ("error", "dimensions array parameter is required");
			return res;
		}

		DatabaseSwitcher dbSwitch;
		if (!dbSwitch.SwitchToByParams (parameters)) {
			res.Add ("success", false);
			res.Add ("error", "Failed to switch to target database");
			return res;
		}

		GS::Array<GS::UniString> createdGuids;
		GSErrCode lastErr = NoError;

		ACAPI_CallUndoableCommand ("Create Dimensions", [&] () -> GSErrCode {
			for (UIndex i = 0; i < dims.GetSize (); ++i) {
				const GS::ObjectState& spec = dims[i];
				GS::UniString dimType = "Linear";
				spec.Get ("type", dimType);

				if (dimType == "Level") {
					API_Element element {};
					element.header.type = API_LevelDimensionID;
					if (ACAPI_Element_GetDefaults (&element, nullptr) != NoError) {
						continue;
					}
					Int32 floorInd = 0;
					if (spec.Get ("floorInd", floorInd)) element.header.floorInd = (short) floorInd;
					GS::UniString layerName;
					if (spec.Get ("layerName", layerName) && !layerName.IsEmpty ()) {
						API_AttributeIndex lIdx = FindOrCreateLayerByName (layerName);
						if (lIdx != APIInvalidAttributeIndex) element.header.layer = lIdx;
					}

					spec.Get ("x", element.levelDimension.loc.x);
					spec.Get ("y", element.levelDimension.loc.y);
					if (spec.Contains ("level")) {
						element.levelDimension.staticLevel = true;
						spec.Get ("level", element.levelDimension.level);
					}
					GS::UniString parentGuidStr;
					if (spec.Get ("parentGuid", parentGuidStr) && !parentGuidStr.IsEmpty ()) {
						API_Guid pGuid = APIGuidFromString (parentGuidStr.ToCStr ());
						API_Elem_Head pHead {};
						pHead.guid = pGuid;
						if (ACAPI_Element_GetHeader (&pHead) == NoError) {
							element.levelDimension.parentGuid = pGuid;
							element.levelDimension.parentType = pHead.type;
							element.levelDimension.staticLevel = false;
						}
					}

					GSErrCode crErr = ACAPI_Element_Create (&element, nullptr);
					if (crErr == NoError) {
						createdGuids.Push (APIGuidToString (element.header.guid));
					} else {
						lastErr = crErr;
					}
				} else {
					// Linear Chain Dimension (API_DimensionID)
					GS::Array<GS::ObjectState> pts;
					if (!spec.Get ("points", pts) || pts.GetSize () < 2) {
						continue;
					}

					API_Element element {};
					API_ElementMemo memo {};
					element.header.type = API_DimensionID;
					if (ACAPI_Element_GetDefaults (&element, &memo) != NoError) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}

					Int32 floorInd = 0;
					if (spec.Get ("floorInd", floorInd)) element.header.floorInd = (short) floorInd;
					GS::UniString layerName;
					if (spec.Get ("layerName", layerName) && !layerName.IsEmpty ()) {
						API_AttributeIndex lIdx = FindOrCreateLayerByName (layerName);
						if (lIdx != APIInvalidAttributeIndex) element.header.layer = lIdx;
					}

					Int32 penVal = 0;
					if (spec.Get ("pen", penVal) && penVal > 0) {
						element.dimension.linPen = (short) penVal;
					}

					element.dimension.dimAppear = APIApp_Normal;
					element.dimension.textPos = APIPos_Above;
					element.dimension.textWay = APIDir_Parallel;
					element.dimension.usedIn3D = false;

					double refX = 0.0, refY = 0.0, dirX = 1.0, dirY = 0.0;
					spec.Get ("refX", refX);
					spec.Get ("refY", refY);
					if (!spec.Get ("dirX", dirX) || !spec.Get ("dirY", dirY)) {
						double x0 = 0.0, y0 = 0.0, x1 = 1.0, y1 = 0.0;
						pts[0].Get ("x", x0); pts[0].Get ("y", y0);
						pts[pts.GetSize () - 1].Get ("x", x1); pts[pts.GetSize () - 1].Get ("y", y1);
						double dlen = std::hypot (x1 - x0, y1 - y0);
						if (dlen > 1e-6) {
							dirX = (x1 - x0) / dlen;
							dirY = (y1 - y0) / dlen;
						}
					}

					element.dimension.refC = { refX, refY };
					element.dimension.direction = { dirX, dirY };
					element.dimension.nDimElem = (Int32) pts.GetSize ();

					bool anyAssoc = false;
					if (memo.dimElems != nullptr) {
						BMKillHandle ((GSHandle*) &memo.dimElems);
					}
					memo.dimElems = reinterpret_cast<API_DimElem**> (BMAllocateHandle (element.dimension.nDimElem * sizeof (API_DimElem), ALLOCATE_CLEAR, 0));
					if (memo.dimElems == nullptr) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}

					for (Int32 k = 0; k < element.dimension.nDimElem; ++k) {
						API_DimElem& de = (*memo.dimElems)[k];
						pts[k].Get ("x", de.base.loc.x);
						pts[k].Get ("y", de.base.loc.y);
						de.note = element.dimension.defNote;
						de.witnessVal = element.dimension.defWitnessVal;
						de.witnessForm = element.dimension.defWitnessForm;
#if defined (ServerMainVers_3000)
						de.witnessExtensionLinePen = element.dimension.defWitnessExtensionLinePen;
						de.witnessExtensionLineType = element.dimension.defWitnessExtensionLineType;
						de.witnessExtensionGap = element.dimension.defWitnessExtensionGap;
						de.witnessExtensionGapSize = element.dimension.defWitnessExtensionGapSize;
						de.witnessOverrideExtension = element.dimension.defWitnessOverrideExtension;
#endif

						GS::UniString elemGuidStr;
						if (pts[k].Get ("elemGuid", elemGuidStr) && !elemGuidStr.IsEmpty ()) {
							API_Guid eGuid = APIGuidFromString (elemGuidStr.ToCStr ());
							API_Elem_Head eHead {};
							eHead.guid = eGuid;
							if (ACAPI_Element_GetHeader (&eHead) == NoError) {
								de.base.base.type = eHead.type;
								de.base.base.guid = eGuid;
								anyAssoc = true;
							}
						}

						// Project base.loc onto dimension line (refC + t * direction)
						double vx = de.base.loc.x - refX;
						double vy = de.base.loc.y - refY;
						double tProj = vx * dirX + vy * dirY;
						de.fixedPos = true;
						de.pos.x = refX + tProj * dirX;
						de.pos.y = refY + tProj * dirY;
					}
					element.dimension.defStaticDim = !anyAssoc;

					GSErrCode crErr = ACAPI_Element_Create (&element, &memo);
					ACAPI_DisposeElemMemoHdls (&memo);
					if (crErr == NoError) {
						createdGuids.Push (APIGuidToString (element.header.guid));
					} else {
						lastErr = crErr;
					}
				}
			}
			return NoError;
		});

		res.Add ("success", !createdGuids.IsEmpty ());
		res.Add ("createdCount", (Int32) createdGuids.GetSize ());
		res.Add ("createdGuids", createdGuids);
		if (lastErr != NoError) res.Add ("lastError", (Int32) lastErr);
		return res;
	}
};

// =============================================================================
// 28. ManageLabelsAndAutotext Command (createLabels, listAutoTexts, setAutoTexts)
// =============================================================================

class ManageLabelsAndAutotextCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageLabelsAndAutotext";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "listAutoTexts";
		parameters.Get ("action", action);

		if (action == "listAutoTexts") {
			GS::Array<GS::ArrayFB<GS::UniString, 3>> autotexts;
			GSErrCode err = ACAPI_AutoText_GetAutoTexts (&autotexts, APIAutoText_All);
			GS::Array<GS::ObjectState> list;
			if (err == NoError) {
				for (UIndex i = 0; i < autotexts.GetSize (); ++i) {
					GS::ObjectState item;
					item.Add ("uiName", autotexts[i][0]);
					item.Add ("dbKey", autotexts[i][1]);
					item.Add ("value", autotexts[i][2]);
					list.Push (item);
				}
			}
			res.Add ("success", err == NoError);
			res.Add ("count", (Int32) list.GetSize ());
			res.Add ("autoTexts", list);
			return res;
		}

		if (action == "setAutoTexts") {
			GS::Array<GS::ObjectState> entries;
			if (!parameters.Get ("entries", entries) || entries.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "entries array ({dbKey, value, createCustom}) is required");
				return res;
			}
			Int32 updated = 0;
			GSErrCode lastErr = NoError;
			for (UIndex i = 0; i < entries.GetSize (); ++i) {
				GS::UniString key, val;
				if (!entries[i].Get ("dbKey", key) || key.IsEmpty ()) {
					entries[i].Get ("key", key);
				}
				entries[i].Get ("value", val);
				if (key.IsEmpty ()) continue;

				GSErrCode err = ACAPI_AutoText_SetAnAutoText (&key, &val);
				if (err != NoError) {
					bool createCustom = true;
					entries[i].Get ("createCustom", createCustom);
					if (createCustom) {
						API_Guid newGuid = APINULLGuid;
#if defined (_MSC_VER)
#pragma warning (push)
#pragma warning (disable : 4996)
#endif
						if (ACAPI_AutoText_CreateAnAutoText (&newGuid, key.ToCStr ().Get ()) == NoError) {
							GS::UniString customKey = "CUSTOMAUTOTEXT-" + APIGuidToString (newGuid);
							err = ACAPI_AutoText_SetAnAutoText (&customKey, &val);
						}
#if defined (_MSC_VER)
#pragma warning (pop)
#endif
					}
				}
				if (err == NoError) updated++;
				else lastErr = err;
			}
			res.Add ("success", updated > 0);
			res.Add ("updatedCount", updated);
			if (lastErr != NoError) res.Add ("lastError", (Int32) lastErr);
			return res;
		}

		if (action == "createLabels") {
			GS::Array<GS::ObjectState> labels;
			if (!parameters.Get ("labels", labels) || labels.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "labels array is required");
				return res;
			}

			DatabaseSwitcher dbSwitch;
			dbSwitch.SwitchToByParams (parameters);

			GS::Array<GS::UniString> createdGuids;
			GSErrCode lastErr = NoError;

			ACAPI_CallUndoableCommand ("Create Labels", [&] () -> GSErrCode {
				for (UIndex i = 0; i < labels.GetSize (); ++i) {
					const GS::ObjectState& spec = labels[i];
					API_Element element {};
					API_ElementMemo memo {};
					element.header.type = API_LabelID;

					GS::UniString parentGuidStr;
					API_Guid parentGuid = APINULLGuid;
					if (spec.Get ("parentGuid", parentGuidStr) && !parentGuidStr.IsEmpty ()) {
						parentGuid = APIGuidFromString (parentGuidStr.ToCStr ());
						API_Elem_Head pHead {};
						pHead.guid = parentGuid;
						if (ACAPI_Element_GetHeader (&pHead) == NoError) {
							element.label.parentType = pHead.type;
						}
					}

					if (ACAPI_Element_GetDefaults (&element, &memo) != NoError) {
						ACAPI_DisposeElemMemoHdls (&memo);
						continue;
					}

					Int32 floorInd = 0;
					if (spec.Get ("floorInd", floorInd)) element.header.floorInd = (short) floorInd;
					GS::UniString layerName;
					if (spec.Get ("layerName", layerName) && !layerName.IsEmpty ()) {
						API_AttributeIndex lIdx = FindOrCreateLayerByName (layerName);
						if (lIdx != APIInvalidAttributeIndex) element.header.layer = lIdx;
					}

					element.label.parent = parentGuid;
					double bx = 0.0, by = 0.0;
					spec.Get ("begX", bx);
					spec.Get ("begY", by);
					element.label.begC = { bx, by };
					element.label.midC = { bx + 0.6, by + 0.4 };
					element.label.endC = { bx + 1.8, by + 0.4 };
					spec.Get ("midX", element.label.midC.x);
					spec.Get ("midY", element.label.midC.y);
					spec.Get ("endX", element.label.endC.x);
					spec.Get ("endY", element.label.endC.y);
					element.label.createAtDefaultPosition = false;

					bool framed = true;
					if (spec.Get ("framed", framed)) element.label.framed = framed;
					bool hasLeader = true;
					if (spec.Get ("hasLeaderLine", hasLeader)) element.label.hasLeaderLine = hasLeader;

					GS::UniString textStr;
					if (spec.Get ("text", textStr) && !textStr.IsEmpty ()) {
						element.label.labelClass = APILblClass_Text;
						if (memo.textContent != nullptr) {
							delete memo.textContent;
						}
						memo.textContent = new GS::UniString (textStr);
						element.label.u.text.nonBreaking = true;
					}

					GSErrCode crErr = ACAPI_Element_Create (&element, &memo);
					ACAPI_DisposeElemMemoHdls (&memo);
					if (crErr == NoError) {
						createdGuids.Push (APIGuidToString (element.header.guid));
					} else {
						lastErr = crErr;
					}
				}
				return NoError;
			});

			res.Add ("success", !createdGuids.IsEmpty ());
			res.Add ("createdCount", (Int32) createdGuids.GetSize ());
			res.Add ("createdGuids", createdGuids);
			if (lastErr != NoError) res.Add ("lastError", (Int32) lastErr);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'listAutoTexts', 'setAutoTexts', or 'createLabels'");
		return res;
	}
};

// =============================================================================
// 29. ManageLibraryParts Command (search, getDefaultParams, createEmbeddedObject)
// =============================================================================

class ManageLibraryPartsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageLibraryParts";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "search";
		parameters.Get ("action", action);

		if (action == "search" || action == "list") {
			GS::UniString query;
			parameters.Get ("query", query);
			GS::UniString qLow = query;
			qLow.SetToLowerCase ();
			Int32 limit = 200;
			parameters.Get ("limit", limit);
			bool placeableOnly = true;
			parameters.Get ("placeableOnly", placeableOnly);

			Int32 totalCount = 0;
			ACAPI_LibraryPart_GetNum (&totalCount);
			GS::Array<GS::ObjectState> items;

			for (Int32 i = 1; i <= totalCount && (Int32) items.GetSize () < limit; ++i) {
				API_LibPart lp {};
				lp.index = i;
				if (ACAPI_LibraryPart_Get (&lp) == NoError) {
					if (lp.location != nullptr) {
						delete lp.location;
						lp.location = nullptr;
					}
					if (placeableOnly && !lp.isPlaceable) {
						continue;
					}
					GS::UniString docName (lp.docu_UName);
					if (!qLow.IsEmpty ()) {
						GS::UniString dLow = docName;
						dLow.SetToLowerCase ();
						if (!dLow.Contains (qLow) && !GS::UniString (lp.ownUnID).Contains (query)) {
							continue;
						}
					}
					GS::ObjectState st;
					st.Add ("index", lp.index);
					st.Add ("name", docName);
					st.Add ("fileName", GS::UniString (lp.file_UName));
					st.Add ("unID", GS::UniString (lp.ownUnID));
					st.Add ("typeID", (Int32) lp.typeID);
					items.Push (st);
				}
			}

			res.Add ("success", true);
			res.Add ("totalInLibraries", totalCount);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("libraryParts", items);
			return res;
		}

		if (action == "getDefaultParams") {
			Int32 libInd = 0;
			parameters.Get ("index", libInd);
			if (libInd <= 0) {
				GS::UniString name;
				parameters.Get ("name", name);
				libInd = FindLibraryPartByName (name);
			}
			if (libInd <= 0) {
				res.Add ("success", false);
				res.Add ("error", "Library Part not found");
				return res;
			}

			double a = 0.0, b = 0.0;
			Int32 addParNum = 0;
			API_AddParType** addPars = nullptr;
			GSErrCode err = ACAPI_LibraryPart_GetParams (libInd, &a, &b, &addParNum, &addPars);
			if (err != NoError) {
				res.Add ("success", false);
				res.Add ("errorCode", (Int32) err);
				return res;
			}

			GS::Array<GS::ObjectState> pList;
			if (addPars != nullptr) {
				for (Int32 i = 0; i < addParNum; ++i) {
					const API_AddParType& par = (*addPars)[i];
					if (par.typeID == API_ZombieParT || par.typeID == APIParT_Separator) continue;
					GS::ObjectState ps;
					ps.Add ("name", GS::UniString (par.name));
					ps.Add ("desc", GS::UniString (par.uDescname));
					ps.Add ("typeID", (Int32) par.typeID);
					if (par.typeID == APIParT_CString || par.typeID == APIParT_Title) {
						ps.Add ("valueStr", GS::UniString (par.value.uStr));
					} else if (par.typeMod == 0) {
						ps.Add ("valueNum", par.value.real);
					}
					pList.Push (ps);
				}
				ACAPI_DisposeAddParHdl (&addPars);
			}

			res.Add ("success", true);
			res.Add ("index", libInd);
			res.Add ("name", GetLibraryPartNameByIndex (libInd));
			res.Add ("a", a);
			res.Add ("b", b);
			res.Add ("parameters", pList);
			return res;
		}

		if (action == "createEmbeddedObject") {
			GS::UniString objName;
			if (!parameters.Get ("name", objName) || objName.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "name parameter is required for action='createEmbeddedObject'");
				return res;
			}

			GS::UniString script3D = "BLOCK A, B, ZZYZX\n";
			parameters.Get ("script3D", script3D);
			GS::UniString script2D = "PROJECT2 3, 270, 2\n";
			parameters.Get ("script2D", script2D);
			double defA = 1.0, defB = 1.0, defZ = 1.0;
			parameters.Get ("a", defA);
			parameters.Get ("b", defB);
			parameters.Get ("zzyzx", defZ);

			GS::Array<API_LibraryInfo> libInfo;
			Int32 embeddedIdx = -1;
			if (ACAPI_LibraryManagement_GetLibraries (&libInfo, &embeddedIdx) != NoError || embeddedIdx < 0) {
				res.Add ("success", false);
				res.Add ("error", "Could not access Embedded Library");
				return res;
			}

			IO::Location targetFolder (libInfo[embeddedIdx].location);
			targetFolder.AppendToLocal (IO::Name ("BimKernel_Objects"));
			IO::fileSystem.CreateFolder (targetFolder);

			API_LibPart libPart {};
			libPart.typeID = APILib_ObjectID;
			libPart.isTemplate = false;
			libPart.isPlaceable = true;

			// Obtain parentUnID from default object or fallback to standard Model Element subtype
			API_Element defElem {};
			defElem.header.type = API_ObjectID;
			bool gotParent = false;
			if (ACAPI_Element_GetDefaults (&defElem, nullptr) == NoError && defElem.object.libInd > 0) {
				API_LibPart defLp {};
				defLp.index = defElem.object.libInd;
				if (ACAPI_LibraryPart_Get (&defLp) == NoError) {
					if (defLp.location != nullptr) delete defLp.location;
					if (std::strlen (defLp.parentUnID) > 0) {
						std::strncpy (libPart.parentUnID, defLp.parentUnID, sizeof (libPart.parentUnID) - 1);
						gotParent = true;
					}
				}
			}
			if (!gotParent) {
				std::strncpy (libPart.parentUnID, "{103E8D2C-8230-42E1-9597-46F84CCE28C0}-{00000000-0000-0000-0000-000000000000}", sizeof (libPart.parentUnID) - 1);
			}

			CopyUniToUCharBuf (libPart.docu_UName, objName);
			libPart.location = new IO::Location (targetFolder);

			ACAPI_LibraryManagement_OverwriteLibPart ((Int32) true);
			GSErrCode err = ACAPI_LibraryPart_Create (&libPart);
			ACAPI_LibraryManagement_OverwriteLibPart ((Int32) false);

			if (err == NoError) {
				auto writeTextSection = [] (GSType sectType, const GS::UniString& text) {
					API_LibPartSection sect {};
					sect.sectType = sectType;
					ACAPI_LibraryPart_NewSection (&sect);
					auto cstr = text.ToCStr ();
					ACAPI_LibraryPart_WriteSection ((Int32) std::strlen (cstr.Get ()), (GSPtr) cstr.Get ());
					ACAPI_LibraryPart_EndSection ();
				};

				writeTextSection (API_SectComText, "Generated by BimKernel v4.0.0");
				writeTextSection (API_Sect1DScript, "");
				writeTextSection (API_Sect3DScript, script3D);
				writeTextSection (API_Sect2DScript, script2D);

				// Parameter definitions (ZZYZX + user custom params)
				GS::Array<GS::ObjectState> customParams;
				parameters.Get ("parameters", customParams);
				Int32 nPars = 1 + (Int32) customParams.GetSize ();
				API_AddParType** addPars = reinterpret_cast<API_AddParType**> (BMAllocateHandle (nPars * sizeof (API_AddParType), ALLOCATE_CLEAR, 0));
				if (addPars != nullptr) {
					(*addPars)[0].typeID = APIParT_Length;
					std::strncpy ((*addPars)[0].name, "ZZYZX", sizeof ((*addPars)[0].name) - 1);
					CopyUniToUCharBuf ((*addPars)[0].uDescname, "Altura (Z)");
					(*addPars)[0].value.real = defZ;

					for (UIndex p = 0; p < customParams.GetSize (); ++p) {
						API_AddParType& dst = (*addPars)[1 + p];
						GS::UniString pName, pDesc, pType = "Length";
						customParams[p].Get ("name", pName);
						customParams[p].Get ("desc", pDesc);
						customParams[p].Get ("type", pType);
						CopyUniToCharBuf (dst.name, pName);
						CopyUniToUCharBuf (dst.uDescname, pDesc.IsEmpty () ? pName : pDesc);

						if (pType == "String") {
							dst.typeID = APIParT_CString;
							GS::UniString vStr;
							customParams[p].Get ("valueStr", vStr);
							CopyUniToUCharBuf (dst.value.uStr, vStr);
						} else if (pType == "Material") {
							dst.typeID = APIParT_Mater;
							double vNum = 1.0;
							customParams[p].Get ("valueNum", vNum);
							dst.value.real = vNum;
						} else if (pType == "Integer") {
							dst.typeID = APIParT_Integer;
							double vNum = 0.0;
							customParams[p].Get ("valueNum", vNum);
							dst.value.real = vNum;
						} else if (pType == "Boolean") {
							dst.typeID = APIParT_Boolean;
							double vNum = 0.0;
							customParams[p].Get ("valueNum", vNum);
							dst.value.real = vNum;
						} else if (pType == "Real" || pType == "Angle") {
							dst.typeID = (pType == "Angle") ? APIParT_Angle : APIParT_RealNum;
							double vNum = 0.0;
							customParams[p].Get ("valueNum", vNum);
							dst.value.real = vNum;
						} else {
							dst.typeID = APIParT_Length;
							double vNum = 1.0;
							customParams[p].Get ("valueNum", vNum);
							dst.value.real = vNum;
						}
					}

					GSHandle sectionHdl = nullptr;
					if (ACAPI_LibraryPart_GetSect_ParamDef (&libPart, addPars, &defA, &defB, nullptr, &sectionHdl) == NoError && sectionHdl != nullptr) {
						API_LibPartDetails details {};
						details.object.autoHotspot = true;
						ACAPI_LibraryPart_SetDetails_ParamDef (&libPart, sectionHdl, &details);
						API_LibPartSection pSect {};
						pSect.sectType = API_SectParamDef;
						ACAPI_LibraryPart_AddSection (&pSect, sectionHdl, nullptr);
						BMKillHandle (&sectionHdl);
					}
					BMKillHandle (reinterpret_cast<GSHandle*> (&addPars));
				}

				if (libPart.location != nullptr) {
					delete libPart.location;
					libPart.location = nullptr;
				}
				err = ACAPI_LibraryPart_Save (&libPart);
			}

			if (libPart.location != nullptr) {
				delete libPart.location;
				libPart.location = nullptr;
			}

			res.Add ("success", err == NoError);
			res.Add ("index", libPart.index);
			res.Add ("name", objName);
			res.Add ("unID", GS::UniString (libPart.ownUnID));
			GS::Array<GS::UniString> missingSurfs = ValidateGdlMaterials (script3D);
			if (!missingSurfs.IsEmpty ()) {
				res.Add ("missingSurfaces", missingSurfs);
			}
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'search', 'getDefaultParams', or 'createEmbeddedObject'");
		return res;
	}
};

#endif // BIMKERNEL_DOC_COMMANDS_HPP

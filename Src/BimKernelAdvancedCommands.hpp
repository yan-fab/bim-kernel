#ifndef BIMKERNEL_ADVANCED_COMMANDS_HPP
#define BIMKERNEL_ADVANCED_COMMANDS_HPP

#include "BimKernelHelpers.hpp"
#include <vector>
#include <map>
#include <utility>
#include <cstdint>

// =============================================================================
// 30. ManageOpenings Command (list, create, delete, connectElements)
// =============================================================================

class ManageOpeningsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageOpenings";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "list";
		parameters.Get ("action", action);

		if (action == "list") {
			GS::Array<API_Guid> elemList;
			ACAPI_Element_GetElemList (API_OpeningID, &elemList);

			GS::Array<GS::ObjectState> items;
			for (UIndex i = 0; i < elemList.GetSize (); ++i) {
				GS::ObjectState st;
				st.Add ("guid", APIGuidToString (elemList[i]));

				ACAPI::Result<ACAPI::Element::Opening> opening = ACAPI::Element::Opening::Get ({ APIGuid2GSGuid (elemList[i]), ACAPI_GetToken () });
				if (opening.IsOk ()) {
					ACAPI::Result<ACAPI::UniqueID> parentRes = opening->GetParentElement ();
					if (parentRes.IsOk ()) {
						st.Add ("parentGuid", APIGuidToString (GSGuid2APIGuid (parentRes->GetGuid ())));
					}
					ACAPI::Element::OpeningExtrusionParameters ext = opening->GetExtrusionParameters ();
					ACAPI::Element::ShapeType sh = ext.GetShapeType ();
					st.Add ("shape", sh == ACAPI::Element::ShapeType::Circular ? "Circular" : (sh == ACAPI::Element::ShapeType::Polygonal ? "Polygonal" : "Rectangular"));
					if (ext.GetWidth ().has_value ()) {
						st.Add ("width", ext.GetWidth ().value ());
					}
					if (ext.GetHeight ().has_value ()) {
						st.Add ("height", ext.GetHeight ().value ());
					}
					std::vector<ACAPI::UniqueID> cutElems = opening->GetCutElements ();
					GS::Array<GS::UniString> cutGuids;
					for (size_t c = 0; c < cutElems.size (); ++c) {
						cutGuids.Push (APIGuidToString (GSGuid2APIGuid (cutElems[c].GetGuid ())));
					}
					st.Add ("cutElements", cutGuids);
				}

				API_Box3D box {};
				API_Elem_Head head {};
				head.guid = elemList[i];
				if (ACAPI_Element_CalcBounds (&head, &box) == NoError) {
					GS::ObjectState bObj;
					bObj.Add ("xMin", box.xMin); bObj.Add ("yMin", box.yMin); bObj.Add ("zMin", box.zMin);
					bObj.Add ("xMax", box.xMax); bObj.Add ("yMax", box.yMax); bObj.Add ("zMax", box.zMax);
					st.Add ("bounds", bObj);
				}
				items.Push (st);
			}

			res.Add ("success", true);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("openings", items);
			return res;
		}

		if (action == "create") {
			GS::Array<GS::ObjectState> specs;
			parameters.Get ("openings", specs);
			if (specs.IsEmpty () && parameters.Contains ("parentGuid")) {
				specs.Push (parameters);
			}
			if (specs.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "Missing 'openings' array or 'parentGuid'");
				return res;
			}

			DatabaseSwitcher dbSwitch;
			dbSwitch.SwitchTo (APIWind_FloorPlanID);

			GS::Array<GS::UniString> createdGuids;
			Int32 failedCount = 0;

			for (UIndex i = 0; i < specs.GetSize (); ++i) {
				const GS::ObjectState& sp = specs[i];
				GS::UniString parentStr;
				if (!sp.Get ("parentGuid", parentStr) || parentStr.IsEmpty ()) {
					failedCount++;
					continue;
				}
				API_Guid parentGuid = APIGuidFromString (parentStr.ToCStr ());
				if (parentGuid == APINULLGuid) {
					failedCount++;
					continue;
				}

				ACAPI::Result<ACAPI::Element::OpeningDefault> defRes = ACAPI::Element::CreateOpeningDefault ();
				if (defRes.IsErr ()) {
					failedCount++;
					continue;
				}

				GS::UniString shapeStr = "Rectangular";
				sp.Get ("shape", shapeStr);
				double width = 1.0, height = 1.0;
				const bool hasW = sp.Get ("width", width);
				const bool hasH = sp.Get ("height", height);

				GS::UniString constraintStr;
				sp.Get ("constraint", constraintStr);
				GS::UniString limitStr;
				sp.Get ("limitType", limitStr);

				defRes->Modify ([&] (ACAPI::Element::OpeningDefault::Modifier& mod) {
					auto ext = mod.GetExtrusionParameters ();
					ext.SetLinkedStatus (ACAPI::Element::LinkedStatus::NotLinked);
					if (shapeStr == "Circular") {
						ext.SetShapeType (ACAPI::Element::ShapeType::Circular);
					} else if (shapeStr != "Polygonal") {
						ext.SetShapeType (ACAPI::Element::ShapeType::Rectangular);
					}
					if (shapeStr != "Polygonal") {
						if (hasW && width > 0.0) {
							ext.SetWidth (width);
						}
						if (hasH && height > 0.0) {
							ext.SetHeight (height);
						} else if (shapeStr == "Circular" && hasW && width > 0.0) {
							ext.SetHeight (width);
						}
					}

					if (constraintStr == "ForcedVertical") {
						ext.SetConstraint (ACAPI::Element::Constraint::ForcedVertical);
					} else if (constraintStr == "ForcedHorizontal") {
						ext.SetConstraint (ACAPI::Element::Constraint::ForcedHorizontal);
					} else if (constraintStr == "Aligned") {
						ext.SetConstraint (ACAPI::Element::Constraint::Aligned);
					}

					if (limitStr == "Finite") {
						ext.SetLimitType (ACAPI::Element::LimitType::Finite);
						double finLen = 1.0;
						if (sp.Get ("length", finLen) && finLen > 0.0) {
							ext.SetFiniteBodyLength (finLen);
						}
						double startOff = 0.0;
						if (sp.Get ("offset", startOff)) {
							ext.SetExtrusionStartOffset (startOff);
						}
					} else if (limitStr == "HalfInfinite") {
						ext.SetLimitType (ACAPI::Element::LimitType::HalfInfinite);
					} else if (limitStr == "Infinite") {
						ext.SetLimitType (ACAPI::Element::LimitType::Infinite);
					}
				});

				API_Coord3D pt { 0.0, 0.0, 0.0 };
				sp.Get ("x", pt.x);
				sp.Get ("y", pt.y);
				sp.Get ("z", pt.z);

				GS::Array<GS::ObjectState> polyPts;
				sp.Get ("polygon", polyPts);

				ACAPI::UniqueID parentUniqueId (APIGuid2GSGuid (parentGuid), ACAPI_GetToken ());
				API_Guid placedOpeningGuid = APINULLGuid;

				GSErrCode placeErr = ACAPI_CallUndoableCommand ("Place BIM Opening", [&] () -> GSErrCode {
					if (shapeStr == "Polygonal" && polyPts.GetSize () >= 3) {
						GS::Array<Point2D> corners;
						for (UIndex p = 0; p < polyPts.GetSize (); ++p) {
							double px = 0.0, py = 0.0;
							polyPts[p].Get ("x", px);
							polyPts[p].Get ("y", py);
							corners.Push (Point2D (px, py));
						}
						auto multiPoly = Geometry::Polygon2D::Create (corners.GetContent (), corners.GetSize (), 0);
						if (!multiPoly.IsEmpty ()) {
							Geometry::Polygon2D customPoly = multiPoly.PopLargest ();
							auto r = defRes->PlacePolygonal (parentUniqueId, pt, customPoly);
							if (r.IsOk ()) {
								placedOpeningGuid = GSGuid2APIGuid (r->GetGuid ());
								return NoError;
							}
							return r.UnwrapErr ().kind;
						}
					}

					auto r = defRes->Place (parentUniqueId, pt);
					if (r.IsOk ()) {
						placedOpeningGuid = GSGuid2APIGuid (r->GetGuid ());
						return NoError;
					}
					return r.UnwrapErr ().kind;
				});

				if (placeErr == NoError && placedOpeningGuid != APINULLGuid) {
					GS::Array<GS::UniString> extraCutGuids;
					if (sp.Get ("additionalCutGuids", extraCutGuids) && !extraCutGuids.IsEmpty ()) {
						ACAPI::Result<ACAPI::Element::Opening> opInst = ACAPI::Element::Opening::Get ({ APIGuid2GSGuid (placedOpeningGuid), ACAPI_GetToken () });
						if (opInst.IsOk ()) {
							opInst->Modify ([&] (ACAPI::Element::Opening::Modifier& mod) {
								for (UIndex c = 0; c < extraCutGuids.GetSize (); ++c) {
									API_Guid cg = APIGuidFromString (extraCutGuids[c].ToCStr ());
									if (cg != APINULLGuid) {
										mod.AddCutElement ({ APIGuid2GSGuid (cg), ACAPI_GetToken () });
									}
								}
							}, "Add Opening Cut Elements");
						}
					}
					createdGuids.Push (APIGuidToString (placedOpeningGuid));
				} else {
					failedCount++;
				}
			}

			res.Add ("success", true);
			res.Add ("createdCount", (Int32) createdGuids.GetSize ());
			res.Add ("failedCount", failedCount);
			res.Add ("createdGuids", createdGuids);
			return res;
		}

		if (action == "delete") {
			GS::Array<GS::UniString> guidsStr;
			parameters.Get ("guids", guidsStr);
			GS::Array<API_Guid> delGuids;
			for (UIndex i = 0; i < guidsStr.GetSize (); ++i) {
				API_Guid g = APIGuidFromString (guidsStr[i].ToCStr ());
				if (g != APINULLGuid) delGuids.Push (g);
			}
			GSErrCode err = ACAPI_CallUndoableCommand ("Delete Openings", [&] () -> GSErrCode {
				return ACAPI_Element_Delete (delGuids);
			});
			res.Add ("success", err == NoError);
			res.Add ("deletedCount", (Int32) delGuids.GetSize ());
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'list', 'create', or 'delete'");
		return res;
	}
};

// =============================================================================
// 31. ManageAdvancedBIMElements Command
//     (CurtainWall, Stair, Railing, Shell [Extruded/Revolved], Morph, Skylight, PolyRoof)
// =============================================================================

class ManageAdvancedBIMElementsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageAdvancedBIMElements";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::Array<GS::ObjectState> elemSpecs;
		if (!parameters.Get ("elements", elemSpecs) || elemSpecs.IsEmpty ()) {
			res.Add ("success", false);
			res.Add ("error", "Missing or empty 'elements' array");
			return res;
		}

		DatabaseSwitcher dbSwitch;
		dbSwitch.SwitchTo (APIWind_FloorPlanID);

		GS::Array<GS::UniString> createdGuids;
		GS::Array<GS::ObjectState> errors;
		Int32 failedCount = 0;

		ACAPI_CallUndoableCommand ("Batch Create Advanced BIM Elements", [&] () -> GSErrCode {
			for (UIndex i = 0; i < elemSpecs.GetSize (); ++i) {
				const GS::ObjectState& spec = elemSpecs[i];
				GS::UniString typeStr;
				if (!spec.Get ("type", typeStr)) {
					failedCount++;
					continue;
				}

				API_Element element {};
				API_ElementMemo memo {};
				GSErrCode err = NoError;

				auto applyFloorAndLayer = [&] (API_Elem_Head& head) {
					Int32 fl = 0;
					if (spec.Get ("floorInd", fl)) {
						head.floorInd = (short) fl;
					}
					GS::UniString lName;
					if (spec.Get ("layerName", lName) && !lName.IsEmpty ()) {
						API_AttributeIndex lIdx = FindOrCreateLayerByName (lName);
						if (lIdx != APIInvalidAttributeIndex) {
							head.layer = lIdx;
						}
					}
				};

				if (typeStr == "CurtainWall") {
					element.header.type = API_CurtainWallID;
					err = ACAPI_Element_GetDefaults (&element, &memo);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						GS::Array<GS::ObjectState> pts;
						if (!spec.Get ("points", pts)) {
							spec.Get ("polygon", pts);
						}
						if (pts.IsEmpty () && spec.Contains ("begX") && spec.Contains ("endX")) {
							GS::ObjectState p1, p2;
							double bx = 0.0, by = 0.0, ex = 5.0, ey = 0.0;
							spec.Get ("begX", bx); spec.Get ("begY", by);
							spec.Get ("endX", ex); spec.Get ("endY", ey);
							p1.Add ("x", bx); p1.Add ("y", by);
							p2.Add ("x", ex); p2.Add ("y", ey);
							pts.Push (p1); pts.Push (p2);
						}

						API_Polygon dummyPoly {};
						if (PopulatePolygonInMemo (pts, dummyPoly, memo, nullptr, nullptr, false) && dummyPoly.nCoords >= 2) {
							element.curtainWall.nSegments = (UInt32) (dummyPoly.nCoords - 1);
							double cwHeight = 3.5;
							if (spec.Get ("height", cwHeight) && cwHeight > 0.0) {
								element.curtainWall.height = cwHeight;
							}
							double storyRel = 0.0;
							if (spec.Get ("bottomOffset", storyRel)) {
								element.curtainWall.storyRelLevel = storyRel;
							}
							bool flipped = false;
							if (spec.Get ("flipped", flipped)) {
								element.curtainWall.flipped = flipped;
							}

							double colPitch = 0.0, rowPitch = 0.0;
							const bool hasCol = spec.Get ("columnPitch", colPitch) && colPitch > 0.05;
							const bool hasRow = spec.Get ("rowPitch", rowPitch) && rowPitch > 0.05;
							if (hasCol || hasRow) {
								if (hasCol) {
									memo.cWSegPrimaryPattern.nPattern = 1;
									memo.cWSegPrimaryPattern.endWithID = 0;
									memo.cWSegPrimaryPattern.logic = APICWSePL_FixedSizes;
									BMpKill (reinterpret_cast<GSPtr*> (&memo.cWSegPrimaryPattern.pattern));
									memo.cWSegPrimaryPattern.pattern = reinterpret_cast<double*> (BMpAll (sizeof (double)));
									memo.cWSegPrimaryPattern.pattern[0] = colPitch;
								}
								if (hasRow) {
									memo.cWSegSecondaryPattern.nPattern = 1;
									memo.cWSegSecondaryPattern.endWithID = 0;
									memo.cWSegSecondaryPattern.logic = APICWSePL_FixedSizes;
									BMpKill (reinterpret_cast<GSPtr*> (&memo.cWSegSecondaryPattern.pattern));
									memo.cWSegSecondaryPattern.pattern = reinterpret_cast<double*> (BMpAll (sizeof (double)));
									memo.cWSegSecondaryPattern.pattern[0] = rowPitch;
								}
								const UInt32 nCells = memo.cWSegPrimaryPattern.nPattern * memo.cWSegSecondaryPattern.nPattern;
								if (nCells > 0) {
									BMpKill (reinterpret_cast<GSPtr*> (&memo.cWSegPatternCells));
									memo.cWSegPatternCells = reinterpret_cast<API_CWSegmentPatternCellData*> (BMpAllClear (nCells * sizeof (API_CWSegmentPatternCellData)));
									for (UInt32 c = 0; c < nCells; ++c) {
										memo.cWSegPatternCells[c].crossingFrameType = APICWCFT_NoCrossingFrame;
										memo.cWSegPatternCells[c].leftPanelID = APICWPanelClass_FirstCustomClass;
										memo.cWSegPatternCells[c].rightPanelID = APICWPanelClass_FirstCustomClass;
										memo.cWSegPatternCells[c].leftFrameID = APICWFrameClass_Division;
										memo.cWSegPatternCells[c].bottomFrameID = APICWFrameClass_Division;
										memo.cWSegPatternCells[c].crossingFrameID = APICWFrameClass_Merged;
									}
								}
							}

							err = ACAPI_Element_Create (&element, &memo);
						} else {
							err = APIERR_BADPOLY;
						}
					}
				} else if (typeStr == "Stair") {
					element.header.type = API_StairID;
					err = ACAPI_Element_GetDefaults (&element, &memo);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						GS::Array<GS::ObjectState> pts;
						if (!spec.Get ("points", pts)) {
							spec.Get ("baseline", pts);
						}
						if (pts.IsEmpty () && spec.Contains ("begX") && spec.Contains ("endX")) {
							GS::ObjectState p1, p2;
							double bx = 0.0, by = 0.0, ex = 4.0, ey = 0.0;
							spec.Get ("begX", bx); spec.Get ("begY", by);
							spec.Get ("endX", ex); spec.Get ("endY", ey);
							p1.Add ("x", bx); p1.Add ("y", by);
							p2.Add ("x", ex); p2.Add ("y", ey);
							pts.Push (p1); pts.Push (p2);
						}

						if (pts.GetSize () >= 2) {
							Int32 nC = (Int32) pts.GetSize ();
							if (memo.stairBaseLine.coords != nullptr) BMKillHandle ((GSHandle*) &memo.stairBaseLine.coords);
							if (memo.stairBaseLine.pends != nullptr) BMKillHandle ((GSHandle*) &memo.stairBaseLine.pends);
							if (memo.stairBaseLine.parcs != nullptr) BMKillHandle ((GSHandle*) &memo.stairBaseLine.parcs);

							memo.stairBaseLine.coords = (API_Coord**) BMAllocateHandle ((nC + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
							memo.stairBaseLine.pends  = (Int32**) BMAllocateHandle (2 * sizeof (Int32), ALLOCATE_CLEAR, 0);
							for (Int32 k = 0; k < nC; ++k) {
								pts[k].Get ("x", (*memo.stairBaseLine.coords)[k + 1].x);
								pts[k].Get ("y", (*memo.stairBaseLine.coords)[k + 1].y);
							}
							(*memo.stairBaseLine.pends)[0] = 0;
							(*memo.stairBaseLine.pends)[1] = nC;
							memo.stairBaseLine.polygon.nCoords = nC;
							memo.stairBaseLine.polygon.nSubPolys = 1;
							memo.stairBaseLine.polygon.nArcs = 0;

							element.stair.baselinePosition = APILP_Center;
							GS::UniString blPos;
							if (spec.Get ("baselinePosition", blPos)) {
								if (blPos == "Left") element.stair.baselinePosition = APILP_Left;
								else if (blPos == "Right") element.stair.baselinePosition = APILP_Right;
							}

							double width = 0.0;
							if (spec.Get ("width", width) && width > 0.0) {
								element.stair.flightWidth = width;
							}
							double totalH = 0.0;
							if (spec.Get ("height", totalH) && totalH > 0.0) {
								element.stair.relativeTopStory = 0;
								element.stair.totalHeightLocked = true;
								element.stair.totalHeight = totalH;
							}
							double treadDepth = 0.0;
							if (spec.Get ("treadDepth", treadDepth) && treadDepth > 0.05) {
								element.stair.treadDepthLocked = true;
								element.stair.treadDepth = treadDepth;
							}

							err = ACAPI_Element_Create (&element, &memo);
						} else {
							err = APIERR_BADPOLY;
						}
					}
				} else if (typeStr == "Railing") {
					element.header.type = API_RailingID;
					err = ACAPI_Element_GetDefaults (&element, &memo);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						GS::Array<GS::ObjectState> pts;
						if (!spec.Get ("points", pts)) {
							spec.Get ("polygon", pts);
						}
						if (pts.IsEmpty () && spec.Contains ("begX") && spec.Contains ("endX")) {
							GS::ObjectState p1, p2;
							double bx = 0.0, by = 0.0, ex = 4.0, ey = 0.0;
							spec.Get ("begX", bx); spec.Get ("begY", by);
							spec.Get ("endX", ex); spec.Get ("endY", ey);
							p1.Add ("x", bx); p1.Add ("y", by);
							p2.Add ("x", ex); p2.Add ("y", ey);
							pts.Push (p1); pts.Push (p2);
						}

						if (pts.GetSize () >= 2) {
							Int32 nC = (Int32) pts.GetSize ();
							if (memo.coords != nullptr) BMKillHandle ((GSHandle*) &memo.coords);
							if (memo.pends != nullptr) BMKillHandle ((GSHandle*) &memo.pends);
							if (memo.parcs != nullptr) BMKillHandle ((GSHandle*) &memo.parcs);
							if (memo.polyZCoords != nullptr) BMKillHandle ((GSHandle*) &memo.polyZCoords);

							memo.coords = (API_Coord**) BMAllocateHandle ((nC + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
							memo.polyZCoords = (double**) BMAllocateHandle ((nC + 1) * sizeof (double), ALLOCATE_CLEAR, 0);
							double defaultZ = 0.0;
							spec.Get ("bottomOffset", defaultZ);

							for (Int32 k = 0; k < nC; ++k) {
								pts[k].Get ("x", (*memo.coords)[k + 1].x);
								pts[k].Get ("y", (*memo.coords)[k + 1].y);
								double pz = defaultZ;
								pts[k].Get ("z", pz);
								(*memo.polyZCoords)[k + 1] = pz;
							}
							element.railing.nVertices = (UInt32) nC;
							err = ACAPI_Element_Create (&element, &memo);
						} else {
							err = APIERR_BADPOLY;
						}
					}
				} else if (typeStr == "Shell") {
					GS::UniString shellClassStr = "Extruded";
					spec.Get ("shellClass", shellClassStr);
					const bool isRevolved = (shellClassStr == "Revolved" || shellClassStr == "Dome");

					element.header.type = API_ShellID;
					element.shell.shellClass = isRevolved ? API_RevolvedShellID : API_ExtrudedShellID;
					err = ACAPI_Element_GetDefaults (&element, nullptr);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						double thickness = 0.0;
						if (spec.Get ("thickness", thickness) && thickness > 0.0) {
							element.shell.shellBase.modelElemStructureType = API_BasicStructure;
							element.shell.shellBase.thickness = thickness;
						}
						GS::UniString bmat;
						if (spec.Get ("buildingMaterial", bmat) && !bmat.IsEmpty ()) {
							API_AttributeIndex bmIdx = FindBuildingMaterial (bmat);
							if (bmIdx != APIInvalidAttributeIndex) {
								element.shell.shellBase.modelElemStructureType = API_BasicStructure;
								element.shell.shellBase.buildingMaterial = bmIdx;
							}
						}

						if (!isRevolved) {
							// Extruded Shell (Barrel Vault / Moorish Arch / Custom Profile)
							double bx = 0.0, by = 0.0, bz = 0.0;
							spec.Get ("x", bx); spec.Get ("begX", bx);
							spec.Get ("y", by); spec.Get ("begY", by);
							spec.Get ("z", bz); spec.Get ("bottomOffset", bz);

							double vx = 0.0, vy = 5.0, vz = 0.0;
							if (spec.Contains ("extX") || spec.Contains ("extY") || spec.Contains ("extZ")) {
								vx = 0.0; vy = 0.0; vz = 0.0;
								spec.Get ("extX", vx);
								spec.Get ("extY", vy);
								spec.Get ("extZ", vz);
							} else {
								double len = 5.0;
								spec.Get ("length", len);
								vy = len;
							}

							element.shell.u.extrudedShell.begC = { bx, by, bz };
							element.shell.u.extrudedShell.extrusionVector = { vx, vy, vz };

							GS::Array<GS::ObjectState> profPts;
							spec.Get ("profile", profPts);
							if (profPts.GetSize () >= 2) {
								API_ElementMemo tmpMemo {};
								API_Polygon shPoly {};
								if (PopulatePolygonInMemo (profPts, shPoly, tmpMemo, nullptr, nullptr, true)) {
									element.shell.u.extrudedShell.shellShape = shPoly;
									memo.shellShapes[0].coords = tmpMemo.coords; tmpMemo.coords = nullptr;
									memo.shellShapes[0].pends  = tmpMemo.pends;  tmpMemo.pends  = nullptr;
									memo.shellShapes[0].parcs  = tmpMemo.parcs;  tmpMemo.parcs  = nullptr;
									memo.shellShapes[0].bodyFlags = (bool**) BMAllocateHandle ((shPoly.nCoords + 1) * sizeof (bool), ALLOCATE_CLEAR, 0);
									bool closedBody = false;
									spec.Get ("closedProfile", closedBody);
									for (Int32 k = 1; k <= shPoly.nCoords; ++k) {
										(*memo.shellShapes[0].bodyFlags)[k] = (k < shPoly.nCoords - 1) ? true : closedBody;
									}
									(*memo.shellShapes[0].bodyFlags)[shPoly.nCoords] = (*memo.shellShapes[0].bodyFlags)[1];
								}
								ACAPI_DisposeElemMemoHdls (&tmpMemo);
							} else {
								// Automatic Arch / Barrel Vault generator from span & rise
								double span = 4.0, rise = 2.0, springH = 0.0;
								spec.Get ("span", span);
								spec.Get ("rise", rise);
								spec.Get ("springHeight", springH);
								if (rise < 0.05) rise = span * 0.5;

								const Int32 nC = (springH > 1e-4) ? 5 : 3;
								element.shell.u.extrudedShell.shellShape.nCoords = nC;
								element.shell.u.extrudedShell.shellShape.nSubPolys = 1;
								element.shell.u.extrudedShell.shellShape.nArcs = 1;

								memo.shellShapes[0].coords = (API_Coord**) BMAllocateHandle ((nC + 1) * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
								memo.shellShapes[0].pends  = (Int32**) BMAllocateHandle (2 * sizeof (Int32), ALLOCATE_CLEAR, 0);
								memo.shellShapes[0].parcs  = (API_PolyArc**) BMAllocateHandle (sizeof (API_PolyArc), ALLOCATE_CLEAR, 0);
								memo.shellShapes[0].bodyFlags = (bool**) BMAllocateHandle ((nC + 1) * sizeof (bool), ALLOCATE_CLEAR, 0);

								const double halfS = span * 0.5;
								// Chord-sagitta central angle: arcAngle = -4 * atan(2 * rise / span)
								const double arcAng = -4.0 * std::atan2 (2.0 * rise, span);

								if (springH > 1e-4) {
									(*memo.shellShapes[0].coords)[1] = { -halfS, 0.0 };
									(*memo.shellShapes[0].coords)[2] = { -halfS, springH };
									(*memo.shellShapes[0].coords)[3] = {  halfS, springH };
									(*memo.shellShapes[0].coords)[4] = {  halfS, 0.0 };
									(*memo.shellShapes[0].coords)[5] = (*memo.shellShapes[0].coords)[1];
									(*memo.shellShapes[0].pends)[1] = 5;
									(*memo.shellShapes[0].parcs)[0] = { 2, 3, arcAng };
									(*memo.shellShapes[0].bodyFlags)[1] = true;
									(*memo.shellShapes[0].bodyFlags)[2] = true;
									(*memo.shellShapes[0].bodyFlags)[3] = true;
									(*memo.shellShapes[0].bodyFlags)[4] = false;
									(*memo.shellShapes[0].bodyFlags)[5] = true;
								} else {
									(*memo.shellShapes[0].coords)[1] = { -halfS, 0.0 };
									(*memo.shellShapes[0].coords)[2] = {  halfS, 0.0 };
									(*memo.shellShapes[0].coords)[3] = (*memo.shellShapes[0].coords)[1];
									(*memo.shellShapes[0].pends)[1] = 3;
									(*memo.shellShapes[0].parcs)[0] = { 1, 2, arcAng };
									(*memo.shellShapes[0].bodyFlags)[1] = true;
									(*memo.shellShapes[0].bodyFlags)[2] = false;
									(*memo.shellShapes[0].bodyFlags)[3] = true;
								}
							}
							err = ACAPI_Element_Create (&element, &memo);
						} else {
							// Revolved Shell (Hemispherical / Segmental Dome)
							double cx = 0.0, cy = 0.0, cz = 0.0, radius = 4.0, domeH = 4.0, revDeg = 360.0;
							spec.Get ("x", cx);
							spec.Get ("y", cy);
							spec.Get ("z", cz); spec.Get ("bottomOffset", cz);
							spec.Get ("radius", radius);
							if (!spec.Get ("height", domeH)) {
								domeH = radius;
							}
							spec.Get ("revolutionAngleDeg", revDeg);

							double* tmx = element.shell.basePlane.tmx;
							std::memset (tmx, 0, 12 * sizeof (double));
							tmx[0] = 1.0; tmx[9] = 1.0; tmx[6] = -1.0;
							tmx[3] = cx;  tmx[7] = cy;  tmx[11] = cz;

							element.shell.u.revolvedShell.slantAngle = 0.0;
							element.shell.u.revolvedShell.revolutionAngle = revDeg * BK_PI / 180.0;
							element.shell.u.revolvedShell.distortionAngle = 0.5 * BK_PI;
							element.shell.u.revolvedShell.segmentedSurfaces = false;
							element.shell.u.revolvedShell.segmentType = APIShellBase_SegmentsByCircle;
							element.shell.u.revolvedShell.segmentsByCircle = 36;
							std::memset (element.shell.u.revolvedShell.axisBase.tmx, 0, 12 * sizeof (double));
							element.shell.u.revolvedShell.axisBase.tmx[0] = 1.0;
							element.shell.u.revolvedShell.axisBase.tmx[6] = 1.0;
							element.shell.u.revolvedShell.axisBase.tmx[9] = -1.0;

							element.shell.u.revolvedShell.shellShape.nCoords = 3;
							element.shell.u.revolvedShell.shellShape.nSubPolys = 1;
							element.shell.u.revolvedShell.shellShape.nArcs = 1;

							memo.shellShapes[0].coords = (API_Coord**) BMAllocateHandle (4 * sizeof (API_Coord), ALLOCATE_CLEAR, 0);
							memo.shellShapes[0].pends  = (Int32**) BMAllocateHandle (2 * sizeof (Int32), ALLOCATE_CLEAR, 0);
							memo.shellShapes[0].parcs  = (API_PolyArc**) BMAllocateHandle (sizeof (API_PolyArc), ALLOCATE_CLEAR, 0);
							memo.shellShapes[0].bodyFlags = (bool**) BMAllocateHandle (4 * sizeof (bool), ALLOCATE_CLEAR, 0);

							(*memo.shellShapes[0].coords)[1] = { 0.0, domeH };
							(*memo.shellShapes[0].coords)[2] = { radius, 0.0 };
							(*memo.shellShapes[0].coords)[3] = (*memo.shellShapes[0].coords)[1];
							(*memo.shellShapes[0].pends)[1] = 3;
							const double chord = std::hypot (radius, domeH);
							const double sagitta = 0.5 * chord * 0.41421356;
							(*memo.shellShapes[0].parcs)[0] = { 1, 2, -4.0 * std::atan2 (2.0 * sagitta, chord) };
							(*memo.shellShapes[0].bodyFlags)[1] = true;
							(*memo.shellShapes[0].bodyFlags)[2] = false;
							(*memo.shellShapes[0].bodyFlags)[3] = true;

							err = ACAPI_Element_Create (&element, &memo);
						}
					}
				} else if (typeStr == "Morph") {
					element.header.type = API_MorphID;
					err = ACAPI_Element_GetDefaults (&element, nullptr);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						GS::UniString bmat;
						if (spec.Get ("buildingMaterial", bmat) && !bmat.IsEmpty ()) {
							API_AttributeIndex bmIdx = FindBuildingMaterial (bmat);
							if (bmIdx != APIInvalidAttributeIndex) {
								element.morph.buildingMaterial = bmIdx;
							}
						}

						API_AttributeIndex surfIdx = ACAPI_CreateAttributeIndex (1);
						GS::UniString surfName;
						if (spec.Get ("surfaceMaterial", surfName) && !surfName.IsEmpty ()) {
							API_AttributeIndex foundSurf = FindSurfaceMaterial (surfName);
							if (foundSurf != APIInvalidAttributeIndex) {
								surfIdx = foundSurf;
							}
						}

						double ox = 0.0, oy = 0.0, oz = 0.0;
						spec.Get ("x", ox);
						spec.Get ("y", oy);
						spec.Get ("z", oz); spec.Get ("bottomOffset", oz);

						double* tmx = element.morph.tranmat.tmx;
						std::memset (tmx, 0, 12 * sizeof (double));
						tmx[0] = 1.0; tmx[5] = 1.0; tmx[10] = 1.0;
						tmx[3] = ox;  tmx[7] = oy;  tmx[11] = oz;

						GS::Array<GS::ObjectState> vObjs;
						GS::Array<GS::Array<Int32>> faceIndices;
						spec.Get ("vertices", vObjs);
						spec.Get ("faces", faceIndices);

						// Shorthand Box mode if vertices/faces omitted
						if (vObjs.IsEmpty () || faceIndices.IsEmpty ()) {
							double dx = 1.0, dy = 1.0, dz = 1.0;
							spec.Get ("dx", dx); spec.Get ("width", dx);
							spec.Get ("dy", dy); spec.Get ("depth", dy);
							spec.Get ("dz", dz); spec.Get ("height", dz);

							const double bx[8] = { 0, dx, dx, 0,  0, dx, dx, 0 };
							const double by[8] = { 0, 0,  dy, dy, 0, 0,  dy, dy };
							const double bz[8] = { 0, 0,  0,  0,  dz, dz, dz, dz };
							vObjs.Clear ();
							for (int k = 0; k < 8; ++k) {
								GS::ObjectState vo;
								vo.Add ("x", bx[k]); vo.Add ("y", by[k]); vo.Add ("z", bz[k]);
								vObjs.Push (vo);
							}
							faceIndices.Clear ();
							const Int32 boxF[6][4] = {
								{ 0, 3, 2, 1 }, // bottom (-Z)
								{ 4, 5, 6, 7 }, // top (+Z)
								{ 0, 1, 5, 4 }, // front (-Y)
								{ 2, 3, 7, 6 }, // back (+Y)
								{ 1, 2, 6, 5 }, // right (+X)
								{ 3, 0, 4, 7 }  // left (-X)
							};
							for (int f = 0; f < 6; ++f) {
								GS::Array<Int32> fa;
								for (int m = 0; m < 4; ++m) fa.Push (boxF[f][m]);
								faceIndices.Push (fa);
							}
						}

						void* bodyData = nullptr;
						if (ACAPI_Body_Create (nullptr, nullptr, &bodyData) == NoError && bodyData != nullptr) {
							std::vector<UInt32> bodyVerts (vObjs.GetSize (), 0);
							for (UIndex v = 0; v < vObjs.GetSize (); ++v) {
								API_Coord3D vc { 0.0, 0.0, 0.0 };
								vObjs[v].Get ("x", vc.x);
								vObjs[v].Get ("y", vc.y);
								vObjs[v].Get ("z", vc.z);
								ACAPI_Body_AddVertex (bodyData, vc, bodyVerts[v]);
							}

							std::map<std::pair<UInt32, UInt32>, Int32> edgeCache;
							auto getSignedEdge = [&] (UInt32 v1, UInt32 v2) -> Int32 {
								if (v1 == v2) return 0;
								const bool forward = (v1 < v2);
								std::pair<UInt32, UInt32> key = forward ? std::make_pair (v1, v2) : std::make_pair (v2, v1);
								auto it = edgeCache.find (key);
								if (it != edgeCache.end ()) {
									return forward ? it->second : -it->second;
								}
								Int32 eIdx = 0;
								if (ACAPI_Body_AddEdge (bodyData, key.first, key.second, eIdx) == NoError && eIdx > 0) {
									edgeCache[key] = eIdx;
									return forward ? eIdx : -eIdx;
								}
								return 0;
							};

							API_OverriddenAttribute matOvr;
							matOvr = surfIdx;

							for (UIndex f = 0; f < faceIndices.GetSize (); ++f) {
								const GS::Array<Int32>& loop = faceIndices[f];
								if (loop.GetSize () < 3) continue;
								GS::Array<Int32> pEdges;
								bool validLoop = true;
								for (UIndex m = 0; m < loop.GetSize (); ++m) {
									Int32 ia = loop[m];
									Int32 ib = loop[(m + 1) % loop.GetSize ()];
									if (ia < 0 || ib < 0 || (UIndex) ia >= bodyVerts.size () || (UIndex) ib >= bodyVerts.size ()) {
										validLoop = false;
										break;
									}
									Int32 se = getSignedEdge (bodyVerts[(size_t) ia], bodyVerts[(size_t) ib]);
									if (se == 0) {
										validLoop = false;
										break;
									}
									pEdges.Push (se);
								}
								if (validLoop && pEdges.GetSize () >= 3) {
									UInt32 polyIdx = 0;
									ACAPI_Body_AddPolygon (bodyData, pEdges, 0, matOvr, polyIdx);
								}
							}

							ACAPI_Body_Finish (bodyData, &memo.morphBody, &memo.morphMaterialMapTable);
							ACAPI_Body_Dispose (&bodyData);
							err = ACAPI_Element_Create (&element, &memo);
						} else {
							err = APIERR_GENERAL;
						}
					}
				} else if (typeStr == "Skylight") {
					element.header.type = API_SkylightID;
					err = ACAPI_Element_GetDefaults (&element, &memo);
					if (err == NoError) {
						GS::UniString ownerStr;
						if (!spec.Get ("ownerGuid", ownerStr)) {
							spec.Get ("parentGuid", ownerStr);
						}
						element.skylight.owner = APIGuidFromString (ownerStr.ToCStr ());
						spec.Get ("x", element.skylight.anchorPosition.x);
						spec.Get ("y", element.skylight.anchorPosition.y);
						spec.Get ("z", element.skylight.anchorLevel);
						double azDeg = 0.0;
						if (spec.Get ("angleDeg", azDeg)) {
							element.skylight.azimuthAngle = azDeg * BK_PI / 180.0;
						}
						GS::UniString lpName;
						if (spec.Get ("libPartName", lpName) && !lpName.IsEmpty ()) {
							Int32 lpIdx = FindLibraryPartByName (lpName);
							if (lpIdx > 0) {
								element.skylight.openingBase.libInd = lpIdx;
							}
						}
						double w = 0.0, h = 0.0;
						if (spec.Get ("width", w) && w > 0.0) element.skylight.openingBase.width = w;
						if (spec.Get ("height", h) && h > 0.0) element.skylight.openingBase.height = h;

						err = ACAPI_Element_Create (&element, &memo);
					}
				} else if (typeStr == "PolyRoof") {
					element.header.type = API_RoofID;
					element.roof.roofClass = API_PolyRoofID;
					err = ACAPI_Element_GetDefaults (&element, nullptr);
					if (err == NoError) {
						applyFloorAndLayer (element.header);

						double thickness = 0.0;
						if (spec.Get ("thickness", thickness) && thickness > 0.0) {
							element.roof.shellBase.modelElemStructureType = API_BasicStructure;
							element.roof.shellBase.thickness = thickness;
						}
						double baseElev = 0.0;
						if (spec.Get ("bottomOffset", baseElev)) {
							element.roof.shellBase.level = baseElev;
						}
						GS::UniString bmat;
						if (spec.Get ("buildingMaterial", bmat) && !bmat.IsEmpty ()) {
							API_AttributeIndex bmIdx = FindBuildingMaterial (bmat);
							if (bmIdx != APIInvalidAttributeIndex) {
								element.roof.shellBase.modelElemStructureType = API_BasicStructure;
								element.roof.shellBase.buildingMaterial = bmIdx;
							}
						}

						API_ElementMemo tmpMemo {};
						API_Polygon pivPoly {};
						if (PopulatePolygonFromSpec (spec, pivPoly, tmpMemo, true)) {
							element.roof.u.polyRoof.pivotPolygon = pivPoly;
							memo.additionalPolyCoords = tmpMemo.coords; tmpMemo.coords = nullptr;
							memo.additionalPolyPends  = tmpMemo.pends;  tmpMemo.pends  = nullptr;
							memo.additionalPolyParcs  = tmpMemo.parcs;  tmpMemo.parcs  = nullptr;

							double overhang = 0.6;
							spec.Get ("eavesOverHang", overhang);
							element.roof.u.polyRoof.overHangType = API_OffsetOverhang;
							element.roof.u.polyRoof.eavesOverHang = overhang;

							double slopeDeg = 25.0, maxLevelH = 15.0;
							spec.Get ("angleDeg", slopeDeg);
							spec.Get ("maxRoofHeight", maxLevelH);
							element.roof.u.polyRoof.levelNum = 1;
							element.roof.u.polyRoof.levelData[0].levelAngle = slopeDeg * BK_PI / 180.0;
							element.roof.u.polyRoof.levelData[0].levelHeight = maxLevelH;

							err = ACAPI_Element_Create (&element, &memo);
						} else {
							err = APIERR_BADPOLY;
						}
						ACAPI_DisposeElemMemoHdls (&tmpMemo);
					}
				} else {
					err = APIERR_BADID;
				}

				if (err == NoError) {
					createdGuids.Push (APIGuidToString (element.header.guid));
				} else {
					failedCount++;
					GS::ObjectState errObj;
					errObj.Add ("index", (Int32) i);
					errObj.Add ("type", typeStr);
					errObj.Add ("errorCode", (Int32) err);
					errors.Push (errObj);
				}

				ACAPI_DisposeElemMemoHdls (&memo);
			}
			return NoError;
		});

		res.Add ("success", true);
		res.Add ("createdCount", (Int32) createdGuids.GetSize ());
		res.Add ("failedCount", failedCount);
		res.Add ("createdGuids", createdGuids);
		if (!errors.IsEmpty ()) {
			res.Add ("errors", errors);
		}
		return res;
	}
};

// =============================================================================
// 32. ManageComplexProfiles Command (list, apply)
// =============================================================================

class ManageComplexProfilesCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageComplexProfiles";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "list";
		parameters.Get ("action", action);

		if (action == "list") {
			GS::Array<GS::ObjectState> items;
			ACAPI_Attribute_EnumerateAttributesByType (API_ProfileID, [&] (API_Attribute& attr) {
				GS::ObjectState st;
				st.Add ("index", attr.header.index.ToUniString ());
				st.Add ("guid", APIGuidToString (attr.header.guid));
				st.Add ("name", GS::UniString (attr.header.name));
				st.Add ("wallType", attr.profile.wallType);
				st.Add ("beamType", attr.profile.beamType);
				st.Add ("coluType", attr.profile.coluType);
				st.Add ("handrailType", attr.profile.handrailType);
				st.Add ("otherGDLObjectType", attr.profile.otherGDLObjectType);
				items.Push (st);
			});

			res.Add ("success", true);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("profiles", items);
			return res;
		}

		if (action == "apply") {
			GS::UniString profileName;
			if (!parameters.Get ("profileName", profileName) || profileName.IsEmpty ()) {
				parameters.Get ("profileGuid", profileName);
			}
			API_AttributeIndex profIdx = FindComplexProfile (profileName);
			if (profIdx == APIInvalidAttributeIndex) {
				res.Add ("success", false);
				GS::UniString errMsg ("Complex profile not found: ");
				errMsg += profileName;
				res.Add ("error", errMsg);
				return res;
			}

			GS::Array<GS::UniString> guidStrs;
			parameters.Get ("guids", guidStrs);
			Int32 appliedCount = 0;

			ACAPI_CallUndoableCommand ("Apply Complex Profile", [&] () -> GSErrCode {
				for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
					API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
					if (g == APINULLGuid) continue;

					API_Element el {};
					el.header.guid = g;
					if (ACAPI_Element_Get (&el) != NoError) continue;

					if (el.header.type == API_WallID) {
						API_Element mask;
						ACAPI_ELEMENT_MASK_CLEAR (mask);
						el.wall.modelElemStructureType = API_ProfileStructure;
						el.wall.profileAttr = profIdx;
						ACAPI_ELEMENT_MASK_SET (mask, API_WallType, modelElemStructureType);
						ACAPI_ELEMENT_MASK_SET (mask, API_WallType, profileAttr);
						if (ACAPI_Element_Change (&el, &mask, nullptr, 0, true) == NoError) {
							appliedCount++;
						}
					} else if (el.header.type == API_ColumnID) {
						API_ElementMemo memo {};
						if (ACAPI_Element_GetMemo (g, &memo, APIMemoMask_ColumnSegment) == NoError && memo.columnSegments != nullptr) {
							memo.columnSegments[0].assemblySegmentData.modelElemStructureType = API_ProfileStructure;
							memo.columnSegments[0].assemblySegmentData.profileAttr = profIdx;
							API_Element mask;
							ACAPI_ELEMENT_MASK_CLEAR (mask);
							if (ACAPI_Element_Change (&el, &mask, &memo, APIMemoMask_ColumnSegment, true) == NoError) {
								appliedCount++;
							}
						}
						ACAPI_DisposeElemMemoHdls (&memo);
					} else if (el.header.type == API_BeamID) {
						API_ElementMemo memo {};
						if (ACAPI_Element_GetMemo (g, &memo, APIMemoMask_BeamSegment) == NoError && memo.beamSegments != nullptr) {
							memo.beamSegments[0].assemblySegmentData.modelElemStructureType = API_ProfileStructure;
							memo.beamSegments[0].assemblySegmentData.profileAttr = profIdx;
							API_Element mask;
							ACAPI_ELEMENT_MASK_CLEAR (mask);
							if (ACAPI_Element_Change (&el, &mask, &memo, APIMemoMask_BeamSegment, true) == NoError) {
								appliedCount++;
							}
						}
						ACAPI_DisposeElemMemoHdls (&memo);
					}
				}
				return NoError;
			});

			res.Add ("success", true);
			res.Add ("appliedCount", appliedCount);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'list' or 'apply'");
		return res;
	}
};

// =============================================================================
// 33. Manage3DViewAndCamera Command
//     (getProjection, setPerspective, setAxonometry, showAllIn3D, showSelectionIn3D, setMarquee)
// =============================================================================

class Manage3DViewAndCameraCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "Manage3DViewAndCamera";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "getProjection";
		parameters.Get ("action", action);

		if (action == "getProjection") {
			API_3DProjectionInfo proj {};
			GSErrCode err = ACAPI_View_Get3DProjectionSets (&proj);
			res.Add ("success", err == NoError);
			if (err == NoError) {
				res.Add ("isPerspective", proj.isPersp);
				if (proj.isPersp) {
					res.Add ("cameraX", proj.u.persp.pos.x);
					res.Add ("cameraY", proj.u.persp.pos.y);
					res.Add ("cameraZ", proj.u.persp.cameraZ);
					res.Add ("targetX", proj.u.persp.target.x);
					res.Add ("targetY", proj.u.persp.target.y);
					res.Add ("targetZ", proj.u.persp.targetZ);
					res.Add ("viewConeDeg", proj.u.persp.viewCone * 180.0 / BK_PI);
					res.Add ("rollAngleDeg", proj.u.persp.rollAngle * 180.0 / BK_PI);
					res.Add ("distance", proj.u.persp.distance);
					res.Add ("azimuthDeg", proj.u.persp.azimuth * 180.0 / BK_PI);
					res.Add ("isTwoPointPersp", proj.u.persp.isTwoPointPersp);
					res.Add ("sunAzimuthDeg", proj.u.persp.sunAngSets.sunAzimuth * 180.0 / BK_PI);
					res.Add ("sunAltitudeDeg", proj.u.persp.sunAngSets.sunAltitude * 180.0 / BK_PI);
				} else {
					res.Add ("azimuthDeg", proj.u.axono.azimuth * 180.0 / BK_PI);
					res.Add ("projMod", (Int32) proj.u.axono.projMod);
					res.Add ("sunAzimuthDeg", proj.u.axono.sunAngSets.sunAzimuth * 180.0 / BK_PI);
					res.Add ("sunAltitudeDeg", proj.u.axono.sunAngSets.sunAltitude * 180.0 / BK_PI);
				}
			}
			return res;
		}

		if (action == "setPerspective") {
			API_3DProjectionInfo proj {};
			ACAPI_View_Get3DProjectionSets (&proj);
			proj.isPersp = true;
			proj.camGuid = APINULLGuid;

			parameters.Get ("cameraX", proj.u.persp.pos.x);
			parameters.Get ("cameraY", proj.u.persp.pos.y);
			parameters.Get ("cameraZ", proj.u.persp.cameraZ);
			parameters.Get ("targetX", proj.u.persp.target.x);
			parameters.Get ("targetY", proj.u.persp.target.y);
			parameters.Get ("targetZ", proj.u.persp.targetZ);

			double dx = proj.u.persp.target.x - proj.u.persp.pos.x;
			double dy = proj.u.persp.target.y - proj.u.persp.pos.y;
			double dist2D = std::hypot (dx, dy);
			if (dist2D > 1e-4) {
				proj.u.persp.distance = dist2D;
				proj.u.persp.azimuth = std::atan2 (dy, dx);
			}

			double fovDeg = 0.0;
			if (parameters.Get ("viewConeDeg", fovDeg) && fovDeg > 5.0 && fovDeg < 170.0) {
				proj.u.persp.viewCone = fovDeg * BK_PI / 180.0;
			}
			bool twoPt = false;
			if (parameters.Get ("isTwoPointPersp", twoPt)) {
				proj.u.persp.isTwoPointPersp = twoPt;
			}
			double sunAz = 0.0, sunAlt = 0.0;
			if (parameters.Get ("sunAzimuthDeg", sunAz)) {
				proj.u.persp.sunAngSets.sunAzimuth = sunAz * BK_PI / 180.0;
			}
			if (parameters.Get ("sunAltitudeDeg", sunAlt)) {
				proj.u.persp.sunAngSets.sunAltitude = sunAlt * BK_PI / 180.0;
			}

			GSErrCode err = ACAPI_View_Change3DProjectionSets (&proj);
			bool open3D = true;
			parameters.Get ("open3DWindow", open3D);
			if (open3D) {
				API_WindowInfo winInfo {};
				winInfo.typeID = APIWind_3DModelID;
				ACAPI_Window_ChangeWindow (&winInfo);
			}
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "setAxonometry") {
			API_3DProjectionInfo proj {};
			ACAPI_View_Get3DProjectionSets (&proj);
			proj.isPersp = false;
			proj.camGuid = APINULLGuid;

			double azDeg = 0.0;
			if (parameters.Get ("azimuthDeg", azDeg)) {
				proj.u.axono.azimuth = azDeg * BK_PI / 180.0;
			}
			Int32 projMod = 0;
			if (parameters.Get ("projMod", projMod) && projMod > 0) {
				proj.u.axono.projMod = (short) projMod;
			}
			double sunAz = 0.0, sunAlt = 0.0;
			if (parameters.Get ("sunAzimuthDeg", sunAz)) {
				proj.u.axono.sunAngSets.sunAzimuth = sunAz * BK_PI / 180.0;
			}
			if (parameters.Get ("sunAltitudeDeg", sunAlt)) {
				proj.u.axono.sunAngSets.sunAltitude = sunAlt * BK_PI / 180.0;
			}

			GSErrCode err = ACAPI_View_Change3DProjectionSets (&proj);
			bool open3D = true;
			parameters.Get ("open3DWindow", open3D);
			if (open3D) {
				API_WindowInfo winInfo {};
				winInfo.typeID = APIWind_3DModelID;
				ACAPI_Window_ChangeWindow (&winInfo);
			}
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "showAllIn3D") {
			GSErrCode err = ACAPI_View_ShowAllIn3D ();
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "showSelectionIn3D") {
			GSErrCode err = ACAPI_View_ShowSelectionIn3D ();
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "setMarquee") {
			API_SelectionInfo selInfo {};
			bool clearMarquee = false;
			parameters.Get ("clear", clearMarquee);
			if (clearMarquee) {
				selInfo.typeID = API_SelEmpty;
				GSErrCode err = ACAPI_Selection_SetMarquee (&selInfo);
				res.Add ("success", err == NoError);
				return res;
			}

			double xMin = 0.0, yMin = 0.0, xMax = 10.0, yMax = 10.0;
			parameters.Get ("xMin", xMin);
			parameters.Get ("yMin", yMin);
			parameters.Get ("xMax", xMax);
			parameters.Get ("yMax", yMax);
			bool multiStory = true;
			parameters.Get ("multiStory", multiStory);

			selInfo.typeID = API_MarqueeHorBox;
			selInfo.multiStory = multiStory;
			selInfo.marquee.box.xMin = xMin;
			selInfo.marquee.box.yMin = yMin;
			selInfo.marquee.box.xMax = xMax;
			selInfo.marquee.box.yMax = yMax;

			GSErrCode err = ACAPI_Selection_SetMarquee (&selInfo);
			res.Add ("success", err == NoError);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action in Manage3DViewAndCamera");
		return res;
	}
};

// =============================================================================
// 34. Export3DMeshGeometry Command (Native C++ OBJ + MTL / Binary STL Exporter)
// =============================================================================

class Export3DMeshGeometryCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "Export3DMeshGeometry";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString outputPath;
		if (!parameters.Get ("outputPath", outputPath) || outputPath.IsEmpty ()) {
			res.Add ("success", false);
			res.Add ("error", "Missing 'outputPath' parameter (.obj or .stl)");
			return res;
		}

		GS::UniString format = "obj";
		if (!parameters.Get ("format", format)) {
			GS::UniString lowPath = outputPath;
			lowPath.SetToLowerCase ();
			if (lowPath.EndsWith (".stl")) {
				format = "stl";
			}
		}
		format.SetToLowerCase ();
		const bool isStl = (format == "stl");

		double scaleFactor = 1.0;
		parameters.Get ("scaleFactor", scaleFactor); // e.g. 1000.0 for millimeters, 0.005 for 1:200

		void* origSight = nullptr;
		GSErrCode sightErr = ACAPI_Sight_SelectSight (nullptr, &origSight);
		if (sightErr != NoError) {
			// Ensure 3D window is updated first if sight was unavailable
			ACAPI_View_ShowAllIn3D ();
			sightErr = ACAPI_Sight_SelectSight (nullptr, &origSight);
			if (sightErr != NoError) {
				res.Add ("success", false);
				res.Add ("error", "Could not acquire 3D Model Sight. Open 3D window once or verify model elements.");
				res.Add ("errorCode", (Int32) sightErr);
				return res;
			}
		}

		Int32 nBody = 0;
		ACAPI_ModelAccess_GetNum (API_BodyID, &nBody);

		struct TriRecord {
			float nx, ny, nz;
			float v0[3], v1[3], v2[3];
			Int32 matIdx;
		};

		std::vector<API_Coord3D> globalVerts;
		struct ObjFace {
			std::vector<UInt32> vIdxOneBased;
			Int32 matIdx;
		};
		std::vector<ObjFace> objFaces;
		std::vector<TriRecord> stlTris;
		std::map<Int32, API_MaterialType> matTable;

		API_Box3D modelBBox { 1e18, 1e18, 1e18, -1e18, -1e18, -1e18 };

		for (Int32 ibody = 1; ibody <= nBody; ++ibody) {
			API_Component3D comp {};
			comp.header.typeID = API_BodyID;
			comp.header.index  = ibody;
			if (ACAPI_ModelAccess_GetComponent (&comp) != NoError) {
				continue;
			}

			const Int32 nVert = comp.body.nVert;
			const Int32 nEdge = comp.body.nEdge;
			const Int32 nPgon = comp.body.nPgon;
			const API_Tranmat tm = comp.body.tranmat;
			if (nVert <= 0 || nPgon <= 0) {
				continue;
			}

			const UInt32 baseVertOffset = (UInt32) globalVerts.size ();
			std::vector<API_Coord3D> localWorldVerts ((size_t) (nVert + 1), { 0.0, 0.0, 0.0 });

			for (Int32 v = 1; v <= nVert; ++v) {
				API_Component3D vc {};
				vc.header.typeID = API_VertID;
				vc.header.index  = v;
				if (ACAPI_ModelAccess_GetComponent (&vc) == NoError) {
					API_Coord3D wv;
					wv.x = (tm.tmx[0] * vc.vert.x + tm.tmx[1] * vc.vert.y + tm.tmx[2]  * vc.vert.z + tm.tmx[3])  * scaleFactor;
					wv.y = (tm.tmx[4] * vc.vert.x + tm.tmx[5] * vc.vert.y + tm.tmx[6]  * vc.vert.z + tm.tmx[7])  * scaleFactor;
					wv.z = (tm.tmx[8] * vc.vert.x + tm.tmx[9] * vc.vert.y + tm.tmx[10] * vc.vert.z + tm.tmx[11]) * scaleFactor;
					localWorldVerts[(size_t) v] = wv;
					globalVerts.push_back (wv);

					if (wv.x < modelBBox.xMin) modelBBox.xMin = wv.x;
					if (wv.y < modelBBox.yMin) modelBBox.yMin = wv.y;
					if (wv.z < modelBBox.zMin) modelBBox.zMin = wv.z;
					if (wv.x > modelBBox.xMax) modelBBox.xMax = wv.x;
					if (wv.y > modelBBox.yMax) modelBBox.yMax = wv.y;
					if (wv.z > modelBBox.zMax) modelBBox.zMax = wv.z;
				} else {
					globalVerts.push_back ({ 0.0, 0.0, 0.0 });
				}
			}

			std::vector<API_EdgeType> bodyEdges ((size_t) (nEdge + 1));
			for (Int32 e = 1; e <= nEdge; ++e) {
				API_Component3D ec {};
				ec.header.typeID = API_EdgeID;
				ec.header.index  = e;
				if (ACAPI_ModelAccess_GetComponent (&ec) == NoError) {
					bodyEdges[(size_t) e] = ec.edge;
				}
			}

			for (Int32 p = 1; p <= nPgon; ++p) {
				API_Component3D pc {};
				pc.header.typeID = API_PgonID;
				pc.header.index  = p;
				if (ACAPI_ModelAccess_GetComponent (&pc) != NoError) {
					continue;
				}

				const Int32 fpedg = pc.pgon.fpedg;
				const Int32 lpedg = pc.pgon.lpedg;
				const Int32 iumat = pc.pgon.iumat;

				if (iumat > 0 && matTable.find (iumat) == matTable.end ()) {
					API_Component3D mc {};
					mc.header.typeID = API_UmatID;
					mc.header.index  = iumat;
					if (ACAPI_ModelAccess_GetComponent (&mc) == NoError) {
						if (mc.umat.mater.texture.fileLoc != nullptr) {
							delete mc.umat.mater.texture.fileLoc;
							mc.umat.mater.texture.fileLoc = nullptr;
						}
						matTable[iumat] = mc.umat.mater;
					}
				}

				// Extract outer contour (before any 0 hole separator)
				std::vector<Int32> outerLocalVertIdx;
				bool hasHoles = false;
				for (Int32 kk = fpedg; kk <= lpedg; ++kk) {
					API_Component3D pec {};
					pec.header.typeID = API_PedgID;
					pec.header.index  = kk;
					if (ACAPI_ModelAccess_GetComponent (&pec) == NoError) {
						if (pec.pedg.pedg == 0) {
							hasHoles = true;
							break;
						}
						const Int32 absEdge = std::abs (pec.pedg.pedg);
						if (absEdge >= 1 && absEdge <= nEdge) {
							const Int32 vLocal = (pec.pedg.pedg > 0) ? bodyEdges[(size_t) absEdge].vert1 : bodyEdges[(size_t) absEdge].vert2;
							if (vLocal >= 1 && vLocal <= nVert) {
								outerLocalVertIdx.push_back (vLocal);
							}
						}
					}
				}

				if (outerLocalVertIdx.size () < 3) {
					continue;
				}

				if (!isStl && !hasHoles) {
					ObjFace fObj;
					fObj.matIdx = iumat;
					for (size_t m = 0; m < outerLocalVertIdx.size (); ++m) {
						fObj.vIdxOneBased.push_back (baseVertOffset + (UInt32) outerLocalVertIdx[m]);
					}
					objFaces.push_back (std::move (fObj));
				} else {
					// Fan triangulation of outer contour (works for convex/planar quads & tris; fast & watertight for STL/OBJ)
					const API_Coord3D& p0 = localWorldVerts[(size_t) outerLocalVertIdx[0]];
					for (size_t m = 1; m + 1 < outerLocalVertIdx.size (); ++m) {
						const API_Coord3D& p1 = localWorldVerts[(size_t) outerLocalVertIdx[m]];
						const API_Coord3D& p2 = localWorldVerts[(size_t) outerLocalVertIdx[m + 1]];

						if (!isStl) {
							ObjFace fObj;
							fObj.matIdx = iumat;
							fObj.vIdxOneBased = {
								baseVertOffset + (UInt32) outerLocalVertIdx[0],
								baseVertOffset + (UInt32) outerLocalVertIdx[m],
								baseVertOffset + (UInt32) outerLocalVertIdx[m + 1]
							};
							objFaces.push_back (std::move (fObj));
						} else {
							const double ux = p1.x - p0.x, uy = p1.y - p0.y, uz = p1.z - p0.z;
							const double vx = p2.x - p0.x, vy = p2.y - p0.y, vz = p2.z - p0.z;
							double nx = uy * vz - uz * vy;
							double ny = uz * vx - ux * vz;
							double nz = ux * vy - uy * vx;
							const double nlen = std::sqrt (nx * nx + ny * ny + nz * nz);
							if (nlen > 1e-12) {
								nx /= nlen; ny /= nlen; nz /= nlen;
							}
							TriRecord tr {};
							tr.nx = (float) nx; tr.ny = (float) ny; tr.nz = (float) nz;
							tr.v0[0] = (float) p0.x; tr.v0[1] = (float) p0.y; tr.v0[2] = (float) p0.z;
							tr.v1[0] = (float) p1.x; tr.v1[1] = (float) p1.y; tr.v1[2] = (float) p1.z;
							tr.v2[0] = (float) p2.x; tr.v2[1] = (float) p2.y; tr.v2[2] = (float) p2.z;
							tr.matIdx = iumat;
							stlTris.push_back (tr);
						}
					}
				}
			}
		}

		ACAPI_Sight_SelectSight (origSight, &origSight);

		IO::Location outLoc (outputPath);
		IO::File outFile (outLoc, IO::File::Create);
		if (outFile.Open (IO::File::WriteEmptyMode) != NoError) {
			res.Add ("success", false);
			GS::UniString errMsg ("Failed to open output file for writing: ");
			errMsg += outputPath;
			res.Add ("error", errMsg);
			return res;
		}

		if (isStl) {
			char header[80] = {};
			std::snprintf (header, sizeof (header), "BimKernel v4.0 Native Binary STL Export");
			outFile.WriteBin (header, 80);
			std::uint32_t triCount = (std::uint32_t) stlTris.size ();
			outFile.WriteBin ((const char*) &triCount, 4);

			for (size_t t = 0; t < stlTris.size (); ++t) {
				const TriRecord& tr = stlTris[t];
				float buf[12] = {
					tr.nx, tr.ny, tr.nz,
					tr.v0[0], tr.v0[1], tr.v0[2],
					tr.v1[0], tr.v1[1], tr.v1[2],
					tr.v2[0], tr.v2[1], tr.v2[2]
				};
				outFile.WriteBin ((const char*) buf, 48);
				std::uint16_t attrByteCount = 0;
				outFile.WriteBin ((const char*) &attrByteCount, 2);
			}
			outFile.Close ();

			res.Add ("success", true);
			res.Add ("format", "stl");
			res.Add ("outputPath", outputPath);
			res.Add ("bodyCount", nBody);
			res.Add ("vertexCount", (Int32) globalVerts.size ());
			res.Add ("triangleCount", (Int32) stlTris.size ());
		} else {
			// Write companion .mtl file alongside .obj
			GS::UniString mtlPath = outputPath;
			if (mtlPath.EndsWith (".obj") || mtlPath.EndsWith (".OBJ")) {
				mtlPath = mtlPath.GetSubstring (0, mtlPath.GetLength () - 4) + ".mtl";
			} else {
				mtlPath += ".mtl";
			}
			IO::Location mtlLoc (mtlPath);
			IO::Name mtlName;
			mtlLoc.GetLastLocalName (&mtlName);
			GS::UniString mtlBaseName = mtlName.ToString ();

			IO::File mtlFile (mtlLoc, IO::File::Create);
			if (mtlFile.Open (IO::File::WriteEmptyMode) == NoError) {
				GS::String mtlBuf ("# BimKernel v4.0 Native MTL\n");
				for (auto it = matTable.begin (); it != matTable.end (); ++it) {
					char line[512];
					std::snprintf (
						line, sizeof (line),
						"newmtl mat_%d\nKd %.4f %.4f %.4f\nd %.4f\n\n",
						(int) it->first,
						it->second.surfaceRGB.f_red,
						it->second.surfaceRGB.f_green,
						it->second.surfaceRGB.f_blue,
						1.0 - (it->second.transpPc / 100.0)
					);
					mtlBuf.Append (line);
				}
				mtlFile.WriteBin (mtlBuf.ToCStr (), mtlBuf.GetLength ());
				mtlFile.Close ();
			}

			std::string chunk;
			chunk.reserve (65536);
			auto flushChunk = [&] () {
				if (!chunk.empty ()) {
					outFile.WriteBin (chunk.data (), (USize) chunk.size ());
					chunk.clear ();
				}
			};

			chunk += "# BimKernel v4.0 Native OBJ Export\nmtllib ";
			chunk += mtlBaseName.ToCStr ().Get ();
			chunk += "\n";

			char line[256];
			for (size_t v = 0; v < globalVerts.size (); ++v) {
				std::snprintf (line, sizeof (line), "v %.6f %.6f %.6f\n", globalVerts[v].x, globalVerts[v].y, globalVerts[v].z);
				chunk += line;
				if (chunk.size () >= 56000) flushChunk ();
			}

			Int32 currentMat = -999999;
			for (size_t f = 0; f < objFaces.size (); ++f) {
				if (objFaces[f].matIdx != currentMat && objFaces[f].matIdx > 0) {
					currentMat = objFaces[f].matIdx;
					std::snprintf (line, sizeof (line), "usemtl mat_%d\n", (int) currentMat);
					chunk += line;
				}
				chunk += "f";
				for (size_t m = 0; m < objFaces[f].vIdxOneBased.size (); ++m) {
					std::snprintf (line, sizeof (line), " %u", (unsigned int) objFaces[f].vIdxOneBased[m]);
					chunk += line;
				}
				chunk += "\n";
				if (chunk.size () >= 56000) flushChunk ();
			}
			flushChunk ();
			outFile.Close ();

			res.Add ("success", true);
			res.Add ("format", "obj");
			res.Add ("outputPath", outputPath);
			res.Add ("mtlPath", mtlPath);
			res.Add ("bodyCount", nBody);
			res.Add ("vertexCount", (Int32) globalVerts.size ());
			res.Add ("faceCount", (Int32) objFaces.size ());
			res.Add ("materialCount", (Int32) matTable.size ());
		}

		if (!globalVerts.empty ()) {
			GS::ObjectState bb;
			bb.Add ("xMin", modelBBox.xMin); bb.Add ("yMin", modelBBox.yMin); bb.Add ("zMin", modelBBox.zMin);
			bb.Add ("xMax", modelBBox.xMax); bb.Add ("yMax", modelBBox.yMax); bb.Add ("zMax", modelBBox.zMax);
			res.Add ("bounds", bb);
		}
		return res;
	}
};

// =============================================================================
// 35. ManageGraphicStandards Command
//     (listLayerCombinations, createLayerCombination, listFillTypes, listLineTypes, listPenTables, listMVOs)
// =============================================================================

class ManageGraphicStandardsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageGraphicStandards";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "listAll";
		parameters.Get ("action", action);

		auto dumpSimpleAttrs = [&] (API_AttrTypeID typeID) -> GS::Array<GS::ObjectState> {
			GS::Array<GS::ObjectState> arr;
			ACAPI_Attribute_EnumerateAttributesByType (typeID, [&] (API_Attribute& attr) {
				GS::ObjectState st;
				st.Add ("index", attr.header.index.ToUniString ());
				st.Add ("guid", APIGuidToString (attr.header.guid));
				st.Add ("name", GS::UniString (attr.header.name));
				arr.Push (st);
			});
			return arr;
		};

		if (action == "listLayerCombinations") {
			auto arr = dumpSimpleAttrs (API_LayerCombID);
			res.Add ("success", true);
			res.Add ("count", (Int32) arr.GetSize ());
			res.Add ("layerCombinations", arr);
			return res;
		}

		if (action == "deleteLayerCombination") {
			GS::UniString name;
			if (!parameters.Get ("name", name) || name.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "Missing 'name' for deleteLayerCombination");
				return res;
			}
			GSErrCode err = ACAPI_CallUndoableCommand ("Delete Layer Combination", [&] () -> GSErrCode {
				API_Attribute combAttr {};
				combAttr.header.typeID = API_LayerCombID;
				GS::UniString uName = name;
				combAttr.header.uniStringNamePtr = &uName;
				if (ACAPI_Attribute_Search (&combAttr.header) == NoError) {
					return ACAPI_Attribute_Delete (combAttr.header);
				}
				return APIERR_BADNAME;
			});
			res.Add ("success", err == NoError);
			res.Add ("name", name);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "createLayerCombination" || action == "modifyLayerCombination") {
			GS::UniString name;
			if (!parameters.Get ("name", name) || name.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "Missing 'name' for Layer Combination");
				return res;
			}

			GS::Array<GS::UniString> visibleLayers;
			GS::Array<GS::UniString> hiddenLayers;
			GS::Array<GS::ObjectState> layerObjs;
			parameters.Get ("visibleLayers", visibleLayers);
			parameters.Get ("hiddenLayers", hiddenLayers);
			parameters.Get ("layers", layerObjs);

			for (UIndex i = 0; i < layerObjs.GetSize (); ++i) {
				GS::UniString ln;
				bool hid = false;
				if (layerObjs[i].Get ("name", ln) && !ln.IsEmpty ()) {
					layerObjs[i].Get ("hidden", hid);
					if (hid) hiddenLayers.Push (ln);
					else visibleLayers.Push (ln);
				}
			}

			bool defaultVisible = (visibleLayers.IsEmpty () && hiddenLayers.IsEmpty ()) ? true : (!hiddenLayers.IsEmpty () && visibleLayers.IsEmpty ());
			parameters.Get ("defaultVisible", defaultVisible);

			GS::UniString createdGuidStr;
			GSErrCode err = ACAPI_CallUndoableCommand ("Create/Modify Layer Combination", [&] () -> GSErrCode {
				API_AttributeDef defs {};
				defs.layer_statItems = new GS::HashTable<API_AttributeIndex, API_LayerStat> ();

				ACAPI_Attribute_EnumerateAttributesByType (API_LayerID, [&] (API_Attribute& layAttr) {
					API_LayerStat ls {};
					GS::UniString lName (layAttr.header.name);
					bool isHidden = !defaultVisible;
					for (UIndex v = 0; v < visibleLayers.GetSize (); ++v) {
						if (lName == visibleLayers[v] || lName.Contains (visibleLayers[v])) {
							isHidden = false;
							break;
						}
					}
					for (UIndex h = 0; h < hiddenLayers.GetSize (); ++h) {
						if (lName == hiddenLayers[h] || lName.Contains (hiddenLayers[h])) {
							isHidden = true;
							break;
						}
					}
					ls.lFlags = isHidden ? APILay_Hidden : 0;
					ls.conClassId = 1;
					defs.layer_statItems->Add (layAttr.header.index, ls);
				});

				API_Attribute combAttr {};
				combAttr.header.typeID = API_LayerCombID;
				GS::UniString uName = name;
				combAttr.header.uniStringNamePtr = &uName;

				GSErrCode cErr = NoError;
				if (ACAPI_Attribute_Search (&combAttr.header) == NoError) {
					combAttr.header.uniStringNamePtr = &uName;
					combAttr.layerComb.lNumb = (Int32) defs.layer_statItems->GetSize ();
					cErr = ACAPI_Attribute_Modify (&combAttr, &defs);
				} else {
					combAttr.layerComb.lNumb = (Int32) defs.layer_statItems->GetSize ();
					cErr = ACAPI_Attribute_Create (&combAttr, &defs);
				}
				if (cErr == NoError) {
					createdGuidStr = APIGuidToString (combAttr.header.guid);
				}
				ACAPI_DisposeAttrDefsHdls (&defs);
				return cErr;
			});

			res.Add ("success", err == NoError);
			res.Add ("guid", createdGuidStr);
			res.Add ("name", name);
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "listFillTypes") {
			auto arr = dumpSimpleAttrs (API_FilltypeID);
			res.Add ("success", true);
			res.Add ("count", (Int32) arr.GetSize ());
			res.Add ("fillTypes", arr);
			return res;
		}

		if (action == "listLineTypes") {
			auto arr = dumpSimpleAttrs (API_LinetypeID);
			res.Add ("success", true);
			res.Add ("count", (Int32) arr.GetSize ());
			res.Add ("lineTypes", arr);
			return res;
		}

		if (action == "listPenTables") {
			auto arr = dumpSimpleAttrs (API_PenTableID);
			res.Add ("success", true);
			res.Add ("count", (Int32) arr.GetSize ());
			res.Add ("penTables", arr);
			return res;
		}

		if (action == "listMVOs" || action == "listAll") {
			GS::Array<GS::ObjectState> mvos;
			UInt32 mvoCount = 0;
			ACAPI_Navigator_ModelViewOptions_GetNum (mvoCount);
			for (UInt32 i = 1; i <= mvoCount; ++i) {
				API_ModelViewOptionsType mvo {};
				mvo.head.index = (Int32) i;
				if (ACAPI_Navigator_ModelViewOptions_Get (&mvo) == NoError) {
					GS::ObjectState st;
					st.Add ("index", mvo.head.index);
					st.Add ("name", GS::UniString (mvo.head.name));
					mvos.Push (st);
					if (mvo.modelViewOpt.gdlOptions != nullptr) {
						ACAPI_FreeGDLModelViewOptionsPtr (&mvo.modelViewOpt.gdlOptions);
					}
				}
			}

			res.Add ("success", true);
			res.Add ("modelViewOptions", mvos);
			if (action == "listAll") {
				res.Add ("layerCombinations", dumpSimpleAttrs (API_LayerCombID));
				res.Add ("penTables", dumpSimpleAttrs (API_PenTableID));
				res.Add ("lineTypes", dumpSimpleAttrs (API_LinetypeID));
				res.Add ("fillTypes", dumpSimpleAttrs (API_FilltypeID));
			}
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action in ManageGraphicStandards");
		return res;
	}
};

// =============================================================================
// 36. ManageRenovationAndOverrides Command
//     (setRenovationStatus, listOverrideCombinations)
// =============================================================================

class ManageRenovationAndOverridesCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageRenovationAndOverrides";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "listOverrideCombinations";
		parameters.Get ("action", action);

		if (action == "setRenovationStatus") {
			GS::UniString statusStr = "New";
			parameters.Get ("status", statusStr);
			API_RenovationStatusType renStatus = RenovationStatusFromString (statusStr);
			if (renStatus == API_UndefinedStatus) {
				res.Add ("success", false);
				res.Add ("error", "Invalid renovation status: use 'Existing', 'ToBeDemolished', or 'New'");
				return res;
			}

			GS::Array<GS::UniString> guidStrs;
			parameters.Get ("guids", guidStrs);
			Int32 updatedCount = 0;

			ACAPI_CallUndoableCommand ("Set Renovation Status", [&] () -> GSErrCode {
				for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
					API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
					if (g == APINULLGuid) continue;

					API_Element el {};
					el.header.guid = g;
					if (ACAPI_Element_Get (&el) == NoError) {
						API_Element mask;
						ACAPI_ELEMENT_MASK_CLEAR (mask);
						el.header.renovationStatus = renStatus;
						ACAPI_ELEMENT_MASK_SET (mask, API_Elem_Head, renovationStatus);
						if (ACAPI_Element_Change (&el, &mask, nullptr, 0, true) == NoError) {
							updatedCount++;
						}
					}
				}
				return NoError;
			});

			res.Add ("success", true);
			res.Add ("updatedCount", updatedCount);
			res.Add ("status", RenovationStatusToString (renStatus));
			return res;
		}

		if (action == "listOverrideCombinations") {
			GS::Array<API_Guid> combGuids;
			GSErrCode err = ACAPI_GraphicalOverride_GetOverrideCombinationList (combGuids);
			GS::Array<GS::ObjectState> items;
			if (err == NoError) {
				for (UIndex i = 0; i < combGuids.GetSize (); ++i) {
					API_OverrideCombination comb { combGuids[i], "" };
					GS::Array<API_Guid> ruleGuids;
					if (ACAPI_GraphicalOverride_GetOverrideCombination (comb, &ruleGuids) == NoError) {
						GS::ObjectState st;
						st.Add ("guid", APIGuidToString (comb.guid));
						st.Add ("name", comb.name);
						st.Add ("ruleCount", (Int32) ruleGuids.GetSize ());
						items.Push (st);
					}
				}
			}

			res.Add ("success", err == NoError);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("overrideCombinations", items);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'setRenovationStatus' or 'listOverrideCombinations'");
		return res;
	}
};

// =============================================================================
// 37. ManageSelectionAndGroups Command
//     (getSelection, setSelection, clearSelection, zoomToElements, zoomToSelected, createGroup, suspendGroups)
// =============================================================================

class ManageSelectionAndGroupsCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "ManageSelectionAndGroups";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "getSelection";
		parameters.Get ("action", action);

		if (action == "getSelection") {
			API_SelectionInfo selInfo {};
			GS::Array<API_Neig> selNeigs;
			GSErrCode err = ACAPI_Selection_Get (&selInfo, &selNeigs, false);
			if (selInfo.marquee.coords != nullptr) {
				BMKillHandle ((GSHandle*) &selInfo.marquee.coords);
			}

			GS::Array<GS::ObjectState> items;
			if (err == NoError) {
				for (UIndex i = 0; i < selNeigs.GetSize (); ++i) {
					API_Elem_Head head {};
					head.guid = selNeigs[i].guid;
					if (ACAPI_Element_GetHeader (&head) == NoError) {
						GS::ObjectState st;
						st.Add ("guid", APIGuidToString (head.guid));
						st.Add ("type", ElemTypeToString (head.type));
						st.Add ("floorInd", (Int32) head.floorInd);
						items.Push (st);
					}
				}
			}

			res.Add ("success", err == NoError || err == APIERR_NOSEL);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("elements", items);
			return res;
		}

		if (action == "clearSelection") {
			GSErrCode err = ACAPI_Selection_DeselectAll ();
			res.Add ("success", err == NoError);
			return res;
		}

		if (action == "setSelection") {
			bool addMode = false;
			parameters.Get ("add", addMode);
			if (!addMode) {
				ACAPI_Selection_DeselectAll ();
			}

			GS::Array<GS::UniString> guidStrs;
			parameters.Get ("guids", guidStrs);
			GS::Array<API_Neig> neigs;
			for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
				API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
				if (g != APINULLGuid) {
					neigs.Push (API_Neig (g));
				}
			}
			GSErrCode err = neigs.IsEmpty () ? NoError : ACAPI_Selection_Select (neigs, true);
			res.Add ("success", err == NoError);
			res.Add ("selectedCount", (Int32) neigs.GetSize ());
			return res;
		}

		if (action == "zoomToElements" || action == "zoomToSelected") {
			if (action == "zoomToSelected") {
				GSErrCode err = ACAPI_View_ZoomToElements (nullptr);
				res.Add ("success", err == NoError);
				return res;
			}
			GS::Array<GS::UniString> guidStrs;
			parameters.Get ("guids", guidStrs);
			GS::Array<API_Guid> guids;
			for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
				API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
				if (g != APINULLGuid) guids.Push (g);
			}
			GSErrCode err = ACAPI_View_ZoomToElements (guids.IsEmpty () ? nullptr : &guids);
			res.Add ("success", err == NoError);
			return res;
		}

		if (action == "createGroup") {
			GS::Array<GS::UniString> guidStrs;
			parameters.Get ("guids", guidStrs);
			GS::Array<API_Guid> guids;
			for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
				API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
				if (g != APINULLGuid) guids.Push (g);
			}
			if (guids.GetSize () < 2) {
				res.Add ("success", false);
				res.Add ("error", "At least 2 element GUIDs on the same story are required to create a group");
				return res;
			}
			API_Guid groupGuid = APINULLGuid;
			GSErrCode err = ACAPI_CallUndoableCommand ("Create Element Group", [&] () -> GSErrCode {
				return ACAPI_Grouping_CreateGroup (guids, &groupGuid);
			});
			res.Add ("success", err == NoError);
			res.Add ("groupGuid", APIGuidToString (groupGuid));
			if (err != NoError) res.Add ("errorCode", (Int32) err);
			return res;
		}

		if (action == "suspendGroups") {
			bool suspend = true;
			parameters.Get ("suspend", suspend);
			GSErrCode err = ACAPI_Grouping_ChangeSuspendGroup (suspend);
			res.Add ("success", err == NoError);
			res.Add ("suspended", suspend);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action in ManageSelectionAndGroups");
		return res;
	}
};

// =============================================================================
// 38. QueryQuantitiesAndProperties Command
//     (quantities, listPropertyDefinitions, getProperties)
// =============================================================================

class QueryQuantitiesAndPropertiesCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "QueryQuantitiesAndProperties";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;
		GS::UniString action = "quantities";
		parameters.Get ("action", action);

		GS::Array<API_Guid> targetGuids;
		GS::Array<GS::UniString> guidStrs;
		if (parameters.Get ("guids", guidStrs) && !guidStrs.IsEmpty ()) {
			for (UIndex i = 0; i < guidStrs.GetSize (); ++i) {
				API_Guid g = APIGuidFromString (guidStrs[i].ToCStr ());
				if (g != APINULLGuid) targetGuids.Push (g);
			}
		} else {
			GS::UniString typeFilter = "All";
			parameters.Get ("elementType", typeFilter);
			API_ElemTypeID tid = (typeFilter == "All" || typeFilter.IsEmpty ()) ? API_ZombieElemID : ElemTypeFromString (typeFilter);
			ACAPI_Element_GetElemList (tid, &targetGuids);

			Int32 floorFilter = -9999;
			if (parameters.Get ("floorInd", floorFilter) && floorFilter != -9999) {
				GS::Array<API_Guid> filtered;
				for (UIndex i = 0; i < targetGuids.GetSize (); ++i) {
					API_Elem_Head h {};
					h.guid = targetGuids[i];
					if (ACAPI_Element_GetHeader (&h) == NoError && h.floorInd == (short) floorFilter) {
						filtered.Push (targetGuids[i]);
					}
				}
				targetGuids = std::move (filtered);
			}
		}

		Int32 maxElements = 5000;
		parameters.Get ("maxElements", maxElements);

		if (action == "quantities") {
			GS::Array<GS::ObjectState> items;
			double totalVolume = 0.0;
			double totalArea = 0.0;

			API_QuantityPar qPar {};
			qPar.minOpeningSize = 0.0;

			for (UIndex i = 0; i < targetGuids.GetSize () && (Int32) items.GetSize () < maxElements; ++i) {
				API_Elem_Head head {};
				head.guid = targetGuids[i];
				if (ACAPI_Element_GetHeader (&head) != NoError) continue;

				switch (head.type.typeID) {
					case API_WallID:
					case API_SlabID:
					case API_ColumnID:
					case API_BeamID:
					case API_RoofID:
					case API_ShellID:
					case API_MorphID:
					case API_MeshID:
					case API_ZoneID:
					case API_CurtainWallID:
					case API_WindowID:
					case API_DoorID:
					case API_ObjectID:
						break;
					default:
						continue;
				}

				API_ElementQuantity elemQty {};
				GS::Array<API_CompositeQuantity> compQty;
				GS::Array<API_ElemPartQuantity> partQty;
				GS::Array<API_ElemPartCompositeQuantity> partCompQty;
				API_Quantities quantities {};
				quantities.elements = &elemQty;
				quantities.composites = &compQty;
				quantities.elemPartQuantities = &partQty;
				quantities.elemPartComposites = &partCompQty;

				if (ACAPI_Element_GetQuantities (targetGuids[i], &qPar, &quantities, nullptr) != NoError) {
					continue;
				}

				GS::ObjectState st;
				st.Add ("guid", APIGuidToString (head.guid));
				st.Add ("type", ElemTypeToString (head.type));
				st.Add ("floorInd", (Int32) head.floorInd);

				double vol = 0.0, area = 0.0, len = 0.0, perim = 0.0;
				switch (head.type.typeID) {
					case API_WallID:
						vol = elemQty.wall.volume;
						area = elemQty.wall.surface1;
						len = elemQty.wall.length;
						perim = elemQty.wall.perimeter;
						st.Add ("surface2", elemQty.wall.surface2);
						st.Add ("grossVolume", elemQty.wall.grossVolume);
						st.Add ("windowsSurf", elemQty.wall.windowsSurf);
						st.Add ("doorsSurf", elemQty.wall.doorsSurf);
						break;
					case API_SlabID:
						vol = elemQty.slab.volume;
						area = elemQty.slab.topSurface;
						perim = elemQty.slab.perimeter;
						st.Add ("bottomSurface", elemQty.slab.bottomSurface);
						st.Add ("edgeSurface", elemQty.slab.edgeSurface);
						st.Add ("holesSurf", elemQty.slab.holesSurf);
						break;
					case API_ColumnID:
						vol = elemQty.column.coreVolume + elemQty.column.veneVolume;
						area = elemQty.column.coreSurface + elemQty.column.veneSurface;
						len = elemQty.column.maxHeight;
						perim = elemQty.column.perimeter;
						break;
					case API_BeamID:
						vol = elemQty.beam.volume;
						area = elemQty.beam.topSurface + elemQty.beam.bottomSurface + elemQty.beam.edgeSurfaceLeft + elemQty.beam.edgeSurfaceRight;
						len = 0.5 * (elemQty.beam.leftLength + elemQty.beam.rightLength);
						break;
					case API_RoofID:
						vol = elemQty.roof.volume;
						area = elemQty.roof.topSurface;
						perim = elemQty.roof.perimeter;
						st.Add ("contourArea", elemQty.roof.contourArea);
						break;
					case API_ShellID:
						vol = elemQty.shell.volume;
						area = elemQty.shell.referenceSurface;
						perim = elemQty.shell.perimeter;
						break;
					case API_MorphID:
						vol = elemQty.morph.volume;
						area = elemQty.morph.surface;
						perim = elemQty.morph.floorPlanPerimeter;
						break;
					case API_MeshID:
						vol = elemQty.mesh.volume;
						area = elemQty.mesh.topSurface;
						perim = elemQty.mesh.perimeter;
						break;
					case API_ZoneID:
						vol = elemQty.zone.volume;
						area = elemQty.zone.area;
						perim = elemQty.zone.perimeter;
						st.Add ("measuredArea", elemQty.zone.netarea);
						break;
					case API_CurtainWallID:
						area = elemQty.cw.panelsSurface;
						len = elemQty.cw.framesLength;
						st.Add ("numOfPanels", (Int32) elemQty.cw.numOfPanels);
						break;
					case API_WindowID:
						area = elemQty.window.surface;
						vol = elemQty.window.volume;
						break;
					case API_DoorID:
						area = elemQty.door.surface;
						vol = elemQty.door.volume;
						break;
					case API_ObjectID:
						area = elemQty.symb.surface;
						vol = elemQty.symb.volume;
						break;
					default:
						break;
				}

				st.Add ("volume", vol);
				st.Add ("area", area);
				if (len > 0.0) st.Add ("length", len);
				if (perim > 0.0) st.Add ("perimeter", perim);

				totalVolume += vol;
				totalArea += area;
				items.Push (st);
			}

			res.Add ("success", true);
			res.Add ("count", (Int32) items.GetSize ());
			res.Add ("totalVolume", totalVolume);
			res.Add ("totalArea", totalArea);
			res.Add ("elements", items);
			return res;
		}

		if (action == "listPropertyDefinitions") {
			if (targetGuids.IsEmpty ()) {
				res.Add ("success", false);
				res.Add ("error", "No element available to inspect property definitions");
				return res;
			}
			GS::Array<API_PropertyDefinition> defs;
			GSErrCode err = ACAPI_Element_GetPropertyDefinitions (targetGuids[0], API_PropertyDefinitionFilter_All, defs);
			GS::Array<GS::ObjectState> outDefs;
			if (err == NoError) {
				for (UIndex d = 0; d < defs.GetSize (); ++d) {
					GS::ObjectState st;
					st.Add ("guid", APIGuidToString (defs[d].guid));
					st.Add ("name", defs[d].name);
					st.Add ("editable", defs[d].canValueBeEditable);
					st.Add ("builtIn", defs[d].definitionType != API_PropertyCustomDefinitionType);
					outDefs.Push (st);
				}
			}
			res.Add ("success", err == NoError);
			res.Add ("count", (Int32) outDefs.GetSize ());
			res.Add ("definitions", outDefs);
			return res;
		}

		if (action == "getProperties") {
			GS::UniString filterStr = "UserDefined";
			parameters.Get ("filter", filterStr);
			API_PropertyDefinitionFilter flt = (filterStr == "All") ? API_PropertyDefinitionFilter_All
											 : (filterStr == "BuiltIn" ? API_PropertyDefinitionFilter_BuiltIn : API_PropertyDefinitionFilter_UserDefined);

			GS::Array<GS::ObjectState> elemResults;
			for (UIndex i = 0; i < targetGuids.GetSize () && (Int32) elemResults.GetSize () < maxElements; ++i) {
				GS::Array<API_PropertyDefinition> defs;
				if (ACAPI_Element_GetPropertyDefinitions (targetGuids[i], flt, defs) != NoError || defs.IsEmpty ()) {
					continue;
				}
				GS::Array<API_Property> props;
				if (ACAPI_Element_GetPropertyValues (targetGuids[i], defs, props) != NoError) {
					continue;
				}
				GS::ObjectState eObj;
				eObj.Add ("guid", APIGuidToString (targetGuids[i]));
				GS::Array<GS::ObjectState> pList;
				for (UIndex p = 0; p < props.GetSize (); ++p) {
					if (props[p].status == API_Property_HasValue) {
						GS::UniString valStr;
						if (ACAPI_Property_GetPropertyValueString (props[p], &valStr) == NoError) {
							GS::ObjectState po;
							po.Add ("guid", APIGuidToString (props[p].definition.guid));
							po.Add ("name", props[p].definition.name);
							po.Add ("value", valStr);
							po.Add ("isDefault", props[p].isDefault);
							pList.Push (po);
						}
					}
				}
				eObj.Add ("properties", pList);
				elemResults.Push (eObj);
			}

			res.Add ("success", true);
			res.Add ("count", (Int32) elemResults.GetSize ());
			res.Add ("elements", elemResults);
			return res;
		}

		res.Add ("success", false);
		res.Add ("error", "Unsupported action: use 'quantities', 'listPropertyDefinitions', or 'getProperties'");
		return res;
	}
};

// =============================================================================
// 39. DetectClashes Command (Fast C++ 3D AABB Collision & Headroom Detector)
// =============================================================================

class DetectClashesCommand : public BimKernelBaseCommand {
public:
	virtual GS::String GetName () const override
	{
		return "DetectClashes";
	}

	virtual GS::ObjectState Execute (const GS::ObjectState& parameters, GS::ProcessControl& /*processControl*/) const override
	{
		GS::ObjectState res;

		auto collectBoxes = [&] (const char* typesField, const char* guidsField, const GS::Array<GS::UniString>& defaultTypes) {
			struct ElemBoxRec {
				API_Guid guid;
				API_Guid ownerGuid;
				GS::UniString typeName;
				short floorInd;
				API_Box3D box;
			};
			std::vector<ElemBoxRec> out;

			GS::Array<API_Guid> rawGuids;
			GS::Array<GS::UniString> explicitGuids;
			if (parameters.Get (guidsField, explicitGuids) && !explicitGuids.IsEmpty ()) {
				for (UIndex i = 0; i < explicitGuids.GetSize (); ++i) {
					API_Guid g = APIGuidFromString (explicitGuids[i].ToCStr ());
					if (g != APINULLGuid) rawGuids.Push (g);
				}
			} else {
				GS::Array<GS::UniString> typeNames;
				if (!parameters.Get (typesField, typeNames) || typeNames.IsEmpty ()) {
					typeNames = defaultTypes;
				}
				for (UIndex t = 0; t < typeNames.GetSize (); ++t) {
					API_ElemTypeID tid = ElemTypeFromString (typeNames[t]);
					if (tid != API_ZombieElemID) {
						GS::Array<API_Guid> list;
						ACAPI_Element_GetElemList (tid, &list);
						for (UIndex k = 0; k < list.GetSize (); ++k) {
							rawGuids.Push (list[k]);
						}
					}
				}
			}

			Int32 floorFilter = -9999;
			const bool hasFloor = parameters.Get ("floorInd", floorFilter) && floorFilter != -9999;

			out.reserve (rawGuids.GetSize ());
			for (UIndex i = 0; i < rawGuids.GetSize (); ++i) {
				API_Elem_Head head {};
				head.guid = rawGuids[i];
				if (ACAPI_Element_GetHeader (&head) != NoError) continue;
				if (hasFloor && head.floorInd != (short) floorFilter) continue;

				API_Guid ownerGuid = APINULLGuid;
				if (head.type == API_DoorID || head.type == API_WindowID) {
					API_Element elem {};
					elem.header.guid = head.guid;
					if (ACAPI_Element_Get (&elem) == NoError) {
						ownerGuid = (head.type == API_DoorID) ? elem.door.owner : elem.window.owner;
					}
				}

				API_Box3D b {};
				if (ACAPI_Element_CalcBounds (&head, &b) == NoError) {
					if ((b.xMax - b.xMin) > 1e-5 || (b.yMax - b.yMin) > 1e-5 || (b.zMax - b.zMin) > 1e-5) {
						out.push_back ({ head.guid, ownerGuid, ElemTypeToString (head.type), head.floorInd, b });
					}
				}
			}
			return out;
		};

		GS::Array<GS::UniString> defA, defB;
		defA.Push ("Beam"); defA.Push ("Column");
		defB.Push ("Door"); defB.Push ("Window"); defB.Push ("Stair");

		auto boxesA = collectBoxes ("typesA", "guidsA", defA);
		auto boxesB = collectBoxes ("typesB", "guidsB", defB);

		double tolerance = 0.01; // Ignore grazing touches smaller than 1 cm by default
		parameters.Get ("tolerance", tolerance);
		double tolXY = tolerance;
		double tolZ = tolerance;
		parameters.Get ("toleranceXY", tolXY);
		parameters.Get ("toleranceZ", tolZ);
		double clearanceZ = 0.0; // Extra headroom required below groupA or above groupB
		parameters.Get ("clearanceZ", clearanceZ);
		bool ignoreHosted = true;
		parameters.Get ("ignoreHosted", ignoreHosted);
		Int32 maxClashes = 1000;
		parameters.Get ("maxClashes", maxClashes);

		GS::Array<GS::ObjectState> clashes;
		GS::HashSet<GS::UniString> seenPairs;

		for (size_t a = 0; a < boxesA.size () && (Int32) clashes.GetSize () < maxClashes; ++a) {
			const auto& ea = boxesA[a];
			for (size_t b = 0; b < boxesB.size () && (Int32) clashes.GetSize () < maxClashes; ++b) {
				const auto& eb = boxesB[b];
				if (ea.guid == eb.guid) continue;
				if (ignoreHosted && (ea.ownerGuid == eb.guid || eb.ownerGuid == ea.guid)) continue;

				const double oxMin = (ea.box.xMin > eb.box.xMin) ? ea.box.xMin : eb.box.xMin;
				const double oxMax = (ea.box.xMax < eb.box.xMax) ? ea.box.xMax : eb.box.xMax;
				if ((oxMax - oxMin) <= tolXY) continue;

				const double oyMin = (ea.box.yMin > eb.box.yMin) ? ea.box.yMin : eb.box.yMin;
				const double oyMax = (ea.box.yMax < eb.box.yMax) ? ea.box.yMax : eb.box.yMax;
				if ((oyMax - oyMin) <= tolXY) continue;

				const double aZMin = ea.box.zMin - clearanceZ;
				const double ozMin = (aZMin > eb.box.zMin) ? aZMin : eb.box.zMin;
				const double ozMax = (ea.box.zMax < eb.box.zMax) ? ea.box.zMax : eb.box.zMax;
				if ((ozMax - ozMin) <= tolZ) continue;

				GS::UniString sA = APIGuidToString (ea.guid);
				GS::UniString sB = APIGuidToString (eb.guid);
				GS::UniString pairKey = (sA < sB) ? (sA + "|" + sB) : (sB + "|" + sA);
				if (seenPairs.Contains (pairKey)) continue;
				seenPairs.Add (pairKey);

				const double dx = oxMax - oxMin;
				const double dy = oyMax - oyMin;
				const double dz = ozMax - ozMin;

				GS::ObjectState cl;
				cl.Add ("guidA", APIGuidToString (ea.guid));
				cl.Add ("typeA", ea.typeName);
				cl.Add ("guidB", APIGuidToString (eb.guid));
				cl.Add ("typeB", eb.typeName);
				cl.Add ("penetrationX", dx);
				cl.Add ("penetrationY", dy);
				cl.Add ("penetrationZ", dz);
				cl.Add ("overlapVolume", dx * dy * dz);

				GS::ObjectState boxObj;
				boxObj.Add ("xMin", oxMin); boxObj.Add ("yMin", oyMin); boxObj.Add ("zMin", ozMin);
				boxObj.Add ("xMax", oxMax); boxObj.Add ("yMax", oyMax); boxObj.Add ("zMax", ozMax);
				cl.Add ("clashBox", boxObj);
				clashes.Push (cl);
			}
		}

		res.Add ("success", true);
		res.Add ("checkedGroupA", (Int32) boxesA.size ());
		res.Add ("checkedGroupB", (Int32) boxesB.size ());
		res.Add ("clashCount", (Int32) clashes.GetSize ());
		res.Add ("clashes", clashes);
		return res;
	}
};

#endif // BIMKERNEL_ADVANCED_COMMANDS_HPP

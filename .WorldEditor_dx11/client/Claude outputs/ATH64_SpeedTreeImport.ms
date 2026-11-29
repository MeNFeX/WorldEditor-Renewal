-- ATH64: SpeedTree FBX -> 3ds Max scene ready for the Granny export.
-- Scripting > Run Script... > ATH64_SpeedTreeImport.ms, pick the FBX exported from
-- SpeedTree 10.2 (Mesh packing ATH64_Wind, Texture packing ATH64_Metin2).
-- Does: new empty scene, FBX import (no attach / no collapse, every UV set kept),
-- removes every map except Diffuse/Base Color, then checks the scene.
-- After "OK": File > Export > Granny (.gr2) with Meshes > Coords per vertex = 11.

fn ath64_IsDiffuseSlot slotName =
(
	local s = toLower slotName
	(findString s "diffuse" != undefined) or (findString s "base color" != undefined) or (findString s "base_color" != undefined)
)

fn ath64_KeepDiffuse mtl =
(
	local removed = 0
	if mtl != undefined do
	(
		if classOf mtl == Multimaterial then
			for m in mtl.materialList do removed += ath64_KeepDiffuse m
		else
			for i = 1 to (getNumSubTexmaps mtl) do
				if (getSubTexmap mtl i) != undefined and not (ath64_IsDiffuseSlot (getSubTexmapSlotName mtl i)) do
				(
					setSubTexmap mtl i undefined
					removed += 1
				)
	)
	removed
)

fn ath64_CountSubMaterials mtl =
(
	if mtl == undefined then 0
	else if classOf mtl == Multimaterial then mtl.numsubs
	else 1
)

(
	local fbxPath = getOpenFileName caption:"SpeedTree FBX (ATH64_Wind)" types:"FBX (*.fbx)|*.fbx"
	if fbxPath != undefined do
	(
		resetMaxFile #noPrompt

		-- FBX import: keep the hierarchy and every object separate, centimeters, Z up.
		FBXImporterSetParam "ResetImport"
		FBXImporterSetParam "Mode" #create
		FBXImporterSetParam "ConvertUnit" "cm"
		FBXImporterSetParam "ScaleConversion" true
		FBXImporterSetParam "UpAxis" "Z"
		FBXImporterSetParam "SmoothingGroups" true
		FBXImporterSetParam "Animation" false
		FBXImporterSetParam "Cameras" false
		FBXImporterSetParam "Lights" false
		importFile fbxPath #noPrompt using:FBXIMP

		-- Only the color texture stays on the materials (the client finds _n / _orm by name).
		local removed = 0
		for m in sceneMaterials do removed += ath64_KeepDiffuse m

		-- Checks
		local report = "ATH64 check - " + (filenameFromPath fbxPath) + "\n\n"
		local ok = true
		local meshCount = 0
		for o in geometry where canConvertTo o Editable_Mesh do
		(
			meshCount += 1
			local m = snapshotAsMesh o
			local channels = 0
			for c = 1 to 99 do if meshop.getMapSupport m c do channels = c
			local subs = ath64_CountSubMaterials o.material
			report += o.name + ": " + (m.numfaces as string) + " tris, UV channels 1.." + (channels as string) + ", materials " + (subs as string) + "\n"
			if channels < 11 do (ok = false; report += "   ERROR: needs 11 UV channels (SpeedTree mesh packing = ATH64_Wind)\n")
			if findString (toLower o.name) "lod" == undefined do report += "   warning: name has no LOD<n> (do not Attach / Collapse objects)\n"
			delete m
		)
		if meshCount == 0 do (ok = false; report += "ERROR: no mesh imported\n")
		report += "\nremoved " + (removed as string) + " non-diffuse maps\n\n"
		if ok then
			report += "OK. Now: File > Export > Granny (.gr2)\n  Meshes > Coords per vertex = 11, Elements per coord = 2\n  do NOT Attach / Collapse / merge materials."
		else
			report += "NOT OK - fix the errors above before exporting."
		format "%\n" report
		messageBox report title:"ATH64 SpeedTree import"
	)
)

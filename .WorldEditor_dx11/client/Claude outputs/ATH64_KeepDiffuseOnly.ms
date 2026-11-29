-- ATH64: keep only the diffuse / base color map on every material of the scene,
-- so the Granny GR2 references just the color textures (normal, ORM, SS, height,
-- opacity... are found by the client by name: <color>_n.dds, <color>_orm.dds, <color>_h.dds).
-- Run before the Granny export: Scripting > Run Script... > ATH64_KeepDiffuseOnly.ms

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
		(
			for m in mtl.materialList do removed += ath64_KeepDiffuse m
		)
		else
		(
			for i = 1 to (getNumSubTexmaps mtl) do
			(
				if (getSubTexmap mtl i) != undefined and not (ath64_IsDiffuseSlot (getSubTexmapSlotName mtl i)) do
				(
					format "ATH64: % - removed map from slot '%'\n" mtl.name (getSubTexmapSlotName mtl i)
					setSubTexmap mtl i undefined
					removed += 1
				)
			)
		)
	)
	removed
)

(
	local total = 0
	for m in sceneMaterials do total += ath64_KeepDiffuse m
	format "ATH64: removed % non-diffuse maps - now export with Granny.\n" total
	messageBox ("ATH64: removed " + (total as string) + " non-diffuse maps.\nNow export the GR2 with Granny.") title:"ATH64"
)

-- ATH64 diagnostic packer: same output as ATH64_Wind.lua, plus a dump of every
-- wind input for the first vertices in the SpeedTree Output window.
-- Copy to <SpeedTree install>/mesh_packing/, export once with Mesh packing =
-- ATH64_WindDebug, then copy the whole Output window text.

local function dump(v)
	local t = type(v)
	if t == "table" then
		local parts = {}
		for k, x in pairs(v) do
			parts[#parts + 1] = tostring(k) .. "=" .. tostring(x)
		end
		return "table{" .. table.concat(parts, ", ") .. "}"
	end
	return t .. ":" .. tostring(v)
end

ath64_dbg_count = (ath64_dbg_count or 0) + 1
local n = ath64_dbg_count
if n <= 6 or n == 2000 or n == 30000 then
	print("ATH64 vertex " .. n)
	print("  anchor " .. dump(in_anchor) .. "  offset " .. dump(in_offset) .. "  lod_offset " .. dump(in_lod_offset))
	print("  b1 position " .. dump(in_wind_branch1_position))
	print("  b1 origin " .. dump(in_wind_branch1_origin))
	print("  b1 direction " .. dump(in_wind_branch1_direction))
	print("  b1 weight " .. dump(in_wind_branch1_weight))
	print("  b2 position " .. dump(in_wind_branch2_position))
	print("  b2 origin " .. dump(in_wind_branch2_origin))
	print("  b2 direction " .. dump(in_wind_branch2_direction))
	print("  b2 weight " .. dump(in_wind_branch2_weight))
	print("  ripple " .. dump(in_wind_ripple) .. "  ao " .. dump(in_ambient_occlusion))
	print("  geometry " .. dump(in_geometry_type) .. " / " .. dump(in_original_geometry_type) .. "  two_sided " .. dump(in_two_sided))
	print("  extents " .. dump(in_tree_extents))
end

local px = in_anchor[1] + in_offset[1]
local py = in_anchor[2] + in_offset[2]
local pz = in_anchor[3] + in_offset[3]
set_position(px, py, pz)
set_normal(in_normal[1], in_normal[2], in_normal[3])
set_binormal(in_binormal[1], in_binormal[2], in_binormal[3])
set_tangent(in_tangent[1], in_tangent[2], in_tangent[3])
set_uv("uv00_texcoord", in_texcoord[1], in_texcoord[2])

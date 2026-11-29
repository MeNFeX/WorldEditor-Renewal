-- ATH64 vegetation mesh packer v2 (SpeedTree Modeler 10, Mesh packing for FBX/USD)
-- Copy to: <SpeedTree install>/mesh_packing/ATH64_Wind.lua
-- Select it in Export Mesh -> Format-specific -> Mesh packing.
-- Granny export: Meshes > Coords per vertex = 11.
--
-- UV set layout (index = Granny TextureCoordinatesN), SpeedTree model space (cm, Z up):
--  0 uv00_texcoord   : u, v
--  1 uv01_b1_origin  : branch1 pivot x, y
--  2 uv02_b1_oz_w    : branch1 pivot z, branch1 weight
--  3 uv03_b1_dir     : branch1 direction (octahedral x, y)
--  4 uv04_leaf_w2    : leaf phase 0..1 (hash of the leaf anchor), branch2 weight
--  5 uv05_b2_origin  : branch2 pivot x, y
--  6 uv06_b2_oz_rip  : branch2 pivot z, ripple
--  7 uv07_b2_dir     : branch2 direction (octahedral x, y)
--  8 uv08_leafd_ao   : distance from the leaf anchor (cm), ambient occlusion
--  9 uv09_raw_xy     : raw position x, y
-- 10 uv10_raw_z_flg  : raw position z, flags = geometry_type + 8 * two_sided + 16 + 32
--                      (+16 marker for the Max/Granny V-flip check, +32 = this v2 layout)

local function oct(x, y, z)
	local s = math.abs(x) + math.abs(y) + math.abs(z)
	if s < 1e-8 then return 0, 0 end
	x = x / s
	y = y / s
	if z < 0 then
		local ox = (1 - math.abs(y)) * (x >= 0 and 1 or -1)
		local oy = (1 - math.abs(x)) * (y >= 0 and 1 or -1)
		x, y = ox, oy
	end
	return x, y
end

local function hash01(a, b, c)
	local v = math.sin(a * 12.9898 + b * 78.233 + c * 37.719) * 43758.5453
	return v - math.floor(v)
end

local ax, ay, az = in_anchor[1], in_anchor[2], in_anchor[3]
local px = ax + in_offset[1]
local py = ay + in_offset[2]
local pz = az + in_offset[3]

set_position(px, py, pz)
set_normal(in_normal[1], in_normal[2], in_normal[3])
set_binormal(in_binormal[1], in_binormal[2], in_binormal[3])
set_tangent(in_tangent[1], in_tangent[2], in_tangent[3])

local twoSided = 0
if in_two_sided then twoSided = 1 end
local flags = in_geometry_type + 8 * twoSided + 16 + 32

local leafPhase = hash01(ax, ay, az)
local leafDist = math.sqrt(in_offset[1] * in_offset[1] + in_offset[2] * in_offset[2] + in_offset[3] * in_offset[3])

local d1x, d1y = oct(in_wind_branch1_direction[1], in_wind_branch1_direction[2], in_wind_branch1_direction[3])
local d2x, d2y = oct(in_wind_branch2_direction[1], in_wind_branch2_direction[2], in_wind_branch2_direction[3])

set_uv("uv00_texcoord",  in_texcoord[1], in_texcoord[2])
set_uv("uv01_b1_origin", in_wind_branch1_origin[1], in_wind_branch1_origin[2])
set_uv("uv02_b1_oz_w",   in_wind_branch1_origin[3], in_wind_branch1_weight)
set_uv("uv03_b1_dir",    d1x, d1y)
set_uv("uv04_leaf_w2",   leafPhase, in_wind_branch2_weight)
set_uv("uv05_b2_origin", in_wind_branch2_origin[1], in_wind_branch2_origin[2])
set_uv("uv06_b2_oz_rip", in_wind_branch2_origin[3], in_wind_ripple)
set_uv("uv07_b2_dir",    d2x, d2y)
set_uv("uv08_leafd_ao",  leafDist, in_ambient_occlusion)
set_uv("uv09_raw_xy",    px, py)
set_uv("uv10_raw_z_flg", pz, flags)

	if (loadTerrainTexture)
	{
		Frustum& F = Frustum::Instance();
		//JTX SPECULAR TEXTURE
		F.AsyncLoadTexture("d:/ymir work/terrainmaps/temp/shadowhelper.png", &F.shadowTexture);
		F.AsyncLoadTexture("d:/ymir work/terrainmaps/temp/shadowhelperblack.png", &F.shadowTextureBlack);
		F.AsyncLoadTexture("d:/ymir work/terrainmaps/temp/spheremap.jpg", &F.specularTexture);

		//JTX UPDATE V1.0.4 Textures create
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/tile_final_normal.dds", &F.normalMapTile01);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/dirt_normal.dds", &F.normalMapRacketDirt);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/leafy_grass_nor_gl_2k.dds", &F.normalMapGrass);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/stone_normal.dds", &F.normalMapStone);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/snow_steps_normal.dds", &F.normalMapSnow);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/beach_normal.dds", &F.normalMapBitch);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/field.dds", &F.normalMapField);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/sand01_normal.dds", &F.normalMapSand01);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/sand03_normal.dds", &F.normalMapSand03);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/dry_ground_rocks_nor_gl_1k.dds", &F.normalMapDryGroundRock);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_color_nor_gl_2k.dds", &F.normalMapCobblestoneTemple1);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_floor_13_nor_gl_2k.dds", &F.normalMapCobblestoneTemple2);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/aerial_grass_rock_nor_gl_1k.dds", &F.normalMapAerialGrass);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/snow_02_nor_gl_1k.dds", &F.normalMapSnow1);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/snow1.dds", &F.normalMapSnow2);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/snow2.dds", &F.normalMapSnow3);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/snow3.dds", &F.normalMapSnow4);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ice1.dds", &F.normalMapSnowIce);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forest_leaves_03_nor_gl_1k.dds", &F.forest_leaves_03_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/dirt_aerial_02_nor_gl_1k.dds", &F.dirt_aerial_02_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/mud_cracked_dry_riverbed_002_nor_gl_2k.dds", &F.mud_cracked_dry_riverbed_002_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rocky_trail_02_nor_gl_1k.dds", &F.rocky_trail_02_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rock_wall_02_nor_gl_2k.dds", &F.rock_wall_02_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/leafy_grass_nor_gl_1k.dds", &F.leafy_grass_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/mud_forest_nor_gl_2k.dds", &F.mud_forest_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/grass_map1_n.dds", &F.grass_map1);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/mossy_rock_nor_gl_1k.dds", &F.mossy_rock_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/brown_mud_leaves_01_nor_gl_1k.dds", &F.brown_mud_leaves_01_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_large_01_nor_gl_1k.dds", &F.cobblestone_large_01_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_05_nor_gl_1k.dds", &F.cobblestone_05_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/playground_sand_nor_gl_1k.dds", &F.playground_sand_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/monastery_stone_floor_nor_gl_2k.dds", &F.monastery_stone_floor_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_floor_01_nor_gl_2k.dds", &F.cobblestone_floor_01_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cobblestone_floor_02_nor_gl_2k.dds", &F.cobblestone_floor_02_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/concrete_rock_path_nor_gl_2k.dds", &F.concrete_rock_path_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/dirt_floor_nor_gl_2k.dds", &F.dirt_floor_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forest_floor_nor_gl_2k.dds", &F.forest_floor_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forrest_ground_03_nor_gl_2k.dds", &F.forrest_ground_03_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/gray_rocks_nor_gl_2k.dds", &F.gray_rocks_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/grey_stone_path_nor_gl_2k.dds", &F.grey_stone_path_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/leaves_forest_ground_nor_gl_2k.dds", &F.leaves_forest_ground_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rock_06_nor_gl_2k.dds", &F.rock_06_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rock_boulder_cracked_nor_gl_2k.dds", &F.rock_boulder_cracked_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rock_face_03_nor_gl_2k.dds", &F.rock_face_03_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rustic_stone_wall_nor_gl_2k.dds", &F.rustic_stone_wall_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ground_0019_normal_directx_2k.dds", &F.ground_0019_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ground_0007_normal_directx_2k.dds", &F.ground_0007_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/sand_dunes_n.dds", &F.sand_dunes);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/sandstone_cracks_nor_gl_2k.dds", &F.sandstone_cracks_diff_4k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/dry_ground_01_nor_gl_2k.dds", &F.dry_ground_01_diff_4k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ice_0002_normal_directx_2k.dds", &F.ice_0002_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ground_0030_normal_directx_2k.dds", &F.ground_0030_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ground_0031_normal_directx_2k.dds", &F.ground_0031_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/rock_0008_normal_directx_2k.dds", &F.rock_0008_color_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/grassy_cobblestone_nor_gl_2k.dds", &F.grassy_cobblestone_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/aerial_rocks_04_nor_gl_2k.dds", &F.aerial_rocks_04_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/coast_sand_rocks_02_nor_gl_2k.dds", &F.coast_sand_rocks_02_diff_1k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/brown_mud_03_nor_gl_2k.dds", &F.brown_mud_03_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/slate_driveway_nor_gl_2k.dds", &F.slate_driveway_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/cracked_red_ground_nor_gl_2k.dds", &F.cracked_red_ground_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/concrete_floor_painted_nor_gl_2k.dds", &F.concrete_floor_painted_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/burned_ground_01_nor_gl_2k.dds", &F.burned_ground_01_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/brown_mud_dry_nor_gl_2k.dds", &F.brown_mud_dry_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/brown_mud_nor_gl_2k.dds", &F.brown_mud_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/brown_mud_02_nor_gl_2k.dds", &F.brown_mud_02_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/lichen_rock_nor_gl_2k.dds", &F.lichen_rock_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/lava1_n.dds", &F.lava1);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/lava2_n.dds", &F.lava2);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/grass_2k_n.dds", &F.grass_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Gravel014_2K-JPG_NormalDX.dds", &F.Gravel014_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground033_2K-JPG_NormalDX.dds", &F.Ground033_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground035_2K-JPG_NormalDX.dds", &F.Ground035_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground044_2K-JPG_NormalDX.dds", &F.Ground044_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground049B_2K-JPG_NormalDX.dds", &F.Ground049B_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground050_2K-JPG_NormalDX.dds", &F.Ground050_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground051_2K-JPG_NormalDX.dds", &F.Ground051_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground054_2K-JPG_NormalDX.dds", &F.Ground054_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground059_2K-JPG_NormalDX.dds", &F.Ground059_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground071_2K-JPG_NormalDX.dds", &F.Ground071_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Rock029_2K-JPG_NormalDX.dds", &F.Rock029_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/ground013_2.dds", &F.ground013);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground019_2K-JPG_NormalDX.dds", &F.ground019);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground030_2K-JPG_NormalDX.dds", &F.ground030);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground037_2K-JPG_NormalDX.dds", &F.ground037);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground069_2K-JPG_NormalDX.dds", &F.ground069);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/PavingStones009_2K-JPG_NormalDX.dds", &F.pavingstones009);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Rock028_2K-JPG_NormalDX.dds", &F.rock028);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Rock051_2K-JPG_NormalDX.dds", &F.rock051);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forest_leaves_02_nor_gl_2k.dds", &F.forest_leaves_02_diffuse_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forest_leaves_04_nor_gl_2k.dds", &F.forest_leaves_04_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/forrest_ground_01_nor_gl_2k.dds", &F.forrest_ground_01_diff_2k);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground018_2K-JPG_NormalDX.dds", &F.Ground018_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground023_2K-JPG_NormalDX.dds", &F.Ground023_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground024_2K-JPG_NormalDX.dds", &F.Ground024_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground038_2K-JPG_NormalDX.dds", &F.Ground038_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground040_2K-JPG_NormalDX.dds", &F.Ground040_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground042_2K-JPG_NormalDX.dds", &F.Ground042_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground067_2K-JPG_NormalDX.dds", &F.Ground067_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/Ground068_2K-JPG_NormalDX.dds", &F.Ground068_2K);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/empty.dds", &F.emptyNormalMap);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/normalmaps/sand_02_nor_gl_2k.dds", &F.sand_02_diff_2k);

		//V1.0.4b Specular Texture
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/specular/ground_0007_roughness_2k.dds", &F.waterSandSpecularTexture);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/specular/ground_0019_color_2k.dds", &F.waterLeavesSpecularTexture);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/specular/ground_0030_color_specular.dds", &F.iceSpecularTexture);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/specular/Ground050_2K-JPG_Roughness.dds", &F.sandSpecularTexture);

		//V1.0.5 water
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/foam.jpg", &F.foam);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/foam.jpg", &F.marginFoam);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/iceTexture.dds", &F.iceTexture);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/temp/snowTexture.dds", &F.snowTexture);

		//V1.0.6 grass
		F.AsyncLoadTexture("sound/grass/grass_map1_1.dds", &F.grass_map1_1);
		F.AsyncLoadTexture("sound/grass/grass_map1_2.dds", &F.grass_map1_2);
		F.AsyncLoadTexture("sound/grass/grass_map1_3.dds", &F.grass_map1_3);
		F.AsyncLoadTexture("sound/grass/grass_map1_4.dds", &F.grass_map1_4);
		F.AsyncLoadTexture("sound/grass/grains1.dds", &F.grass_grain_1);
		F.AsyncLoadTexture("sound/grass/grains2.dds", &F.grass_grain_2);
		F.AsyncLoadTexture("sound/grass/flower1.dds", &F.grass_flower_1);
		F.AsyncLoadTexture("sound/grass/flower2.dds", &F.grass_flower_2);

		//lava
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/texturi_jettyx/lava2.dds", &F.lava_texture);
		F.AsyncLoadTexture("D:/ymir work/terrainmaps/texturi_jettyx/lava1.dds", &F.lava_details);

		loadTerrainTexture = false;
	}

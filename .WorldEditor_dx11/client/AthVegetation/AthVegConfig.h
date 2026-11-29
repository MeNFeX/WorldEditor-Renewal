/*
* SpeedTreeRT runtime configuration #defines
*
* (c) 2003 IDV, Inc.
*/

#pragma once

const int c_nNumWindMatrices = 4;
const int c_nNumInstancesPerModel = 10;
const float c_fForestSize = 200.0f;
const float c_fSpacingTolerance = 30.0f;
const int c_nMaxPlacementIterations = 500;
const int c_nDefaultAlphaTestValue = 84;
// Stock SpeedTree distances (Advance: near=full LOD, far=natural → billboards).
// Tighter far → earlier impostors (empty-map FPS). Leaves0 floor still in Advance.
// Near was 1.8x tree height: a 15 m tree started dropping leaf cards / branch
// LODs at ~27 m, so canopies visibly re-shaped ("deformed") while walking.
// Keep full geometry much longer; full trees cost ~0.75 ms GPU total in town.
const float c_fNearLodFactor = 4.5f;
const float c_fFarLodFactor = 14.0f;
const float c_fBranchWindWeightScale = 8.0f;
const float c_fBenchmarkPeriod = 1.0f;

// vertex shader constant locations
const int c_nVertexShader_LeafLightingAdjustment = 70;
const int c_nVertexShader_Light = 71;
const int c_nVertexShader_Material = 74;
const int c_nVertexShader_TreePos = 52;
const int c_nVertexShader_CompoundMatrix = 0;
const int c_nVertexShader_WindMatrices = 54;
const int c_nVertexShader_LeafTables = 4;
const int c_nVertexShader_Fog = 85;

// lighting
const float c_afLightPosition[4] = { -0.707f, 0.0f, 0.707f, 0.0f };
const float	c_afLightAmbient[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
const float	c_afLightDiffuse[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
const float	c_afLightSpecular[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
const float	c_afLightGlobalAmbient[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

#define WRAPPER_FLIP_T_TEXCOORD
#define WRAPPER_UP_POS_Z
#define WRAPPER_FOREST_FROM_INSTANCES
//#define WRAPPER_RENDER_SELF_SHADOWS
#define WRAPPER_USE_FOG

#define WRAPPER_USE_GPU_WIND
#ifndef WRAPPER_NO_BILLBOARD_MODE
#define WRAPPER_BILLBOARD_MODE
#define WRAPPER_RENDER_HORIZONTAL_BILLBOARD
#endif

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_GPU_WIND)
#define BRANCHES_USE_SHADERS
#define FRONDS_USE_SHADERS
#define LEAVES_USE_SHADERS
#endif

#define WRAPPER_USE_GPU_LEAF_PLACEMENT

// Branch/leaf/frond VTF instancing (color + shadow).
#define ENABLE_SPEEDTREE_BRANCH_VTF
#define ENABLE_SPEEDTREE_LEAF_VTF
#define ENABLE_SPEEDTREE_FROND_VTF
// Skip Leaves1 LOD crossfade layer (slight pop, fewer leaf draws).
#define ENABLE_SPEEDTREE_SKIP_LEAF_CROSSFADE

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_GPU_LEAF)
#define LEAVES_USE_SHADERS
#endif

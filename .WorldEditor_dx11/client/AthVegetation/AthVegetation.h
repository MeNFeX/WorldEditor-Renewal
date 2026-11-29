#pragma once
//
// AthVegetation — Ameria / Aetherum vegetation module
//
#include "VegetationManager.h"
#include "VegetationGrass.h"
#include "AthTreeForestDX11.h"
#include "AthTreeWrapper.h"
#include "AthVegDebug.h"
#include "AthTreePerfTracker.h"

using CAthVegetationManager = CVegetationManager;
using CAthTreeInstance      = CAthTreeWrapper;

using CAthTreeForest = CAthTreeForestDX11;

#define ATH_VEGETATION_MANAGER CVegetationManager::Instance()
#define ATH_TREE_FOREST        CAthTreeForest::Instance()

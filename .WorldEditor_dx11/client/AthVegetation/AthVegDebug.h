#pragma once

#include "../eterLib/GrpMathType.h"

void AthVegDebugOpen(void);
void AthVegDebugLog(const char* c_szFormat, ...);
void AthVegDebugLogMatrix(const char* c_szLabel, const Matrix* pMat);
void AthVegDebugLogDefines(void);
void AthVegDebugLogMaterial(const char* c_szLabel, const float* pMaterial);
void AthVegDebugLogLeafTableSample(const char* c_szLabel, const float* pTable, UINT uiFloatCount);
void AthVegDebugLogWindState(float fStrength, float fBaseAngle, float fMatrixTime0, float fDeltaTime, const float* pMatrix16);
bool AthVegDebugShouldLogFrame(unsigned int uEveryNFrames);

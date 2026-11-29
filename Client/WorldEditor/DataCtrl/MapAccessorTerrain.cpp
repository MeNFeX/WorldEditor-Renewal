#include "StdAfx.h"
#include "../WorldEditor.h"
#include "../Util.h"
#include "MapAccessorTerrain.h"
#include "MapAccessorOutdoor.h"
#include <fcntl.h>
//#include <dxtlib.h>
#include "ImageD3D.h"
#include <math.h>

static float BrushShapeDistance (DWORD dwBrushShape, float fdx, float fdy)
{
	if (CTerrainAccessor::BRUSH_SHAPE_SQUARE == dwBrushShape)
		return max (fabsf (fdx), fabsf (fdy));
	if (CTerrainAccessor::BRUSH_SHAPE_TRIANGLE == dwBrushShape)
	{
		const float kSqrt3 = 1.73205080757f;
		return max (2.0f * fdy, max (kSqrt3 * fdx - fdy, -kSqrt3 * fdx - fdy));
	}
	return sqrtf (fdx * fdx + fdy * fdy);
}

template <typename TFn>
static void ForEachHeightBrushCell (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, TFn fn)
{
	const long cx = x;
	const long cy = y;
	const long Left = x - (long) byBrushSize;
	const long Top = y - (long) byBrushSize;
	const bool bSquare = (CTerrainAccessor::BRUSH_SHAPE_SQUARE == dwBrushShape);
	const long iBegin = bSquare ? 1 : 0;
	const long iEnd = (long) byBrushSize * 2;

	for (long j = iBegin; j < iEnd; ++j)
	{
		for (long i = iBegin; i < iEnd; ++i)
		{
			const long x2 = Left + i;
			const long y2 = Top + j;

			if (x2 < -1 || x2 >= CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1)
				continue;

			const float dist = BrushShapeDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);
			if (!bSquare && dist >= (float) byBrushSize)
				continue;

			fn (x2, y2, dist);
		}
	}
}

static BYTE HeightBrushStrengthMax (CMapOutdoor * pOwner)
{
	CMapOutdoorAccessor * pOutdoor = dynamic_cast<CMapOutdoorAccessor *> (pOwner);
	if (pOutdoor && pOutdoor->GetMaxBrushStrength() > 0)
		return pOutdoor->GetMaxBrushStrength();
	return 1;
}

static long BlendHeight (long lHeight, long lTarget, BYTE byBrushStrength, BYTE byMax)
{
	if (0 == byMax)
		byMax = 1;
	long lNext = lHeight + (lTarget - lHeight) * (long) byBrushStrength / (long) byMax;
	if (lNext < 0)
		return 0;
	if (lNext > 65535)
		return 65535;
	return lNext;
}


//////////////////////////////////////////////////////////////////////////
// CTerrainAccessor
//////////////////////////////////////////////////////////////////////////
void CTerrainAccessor::RAW_ResetTextures (const BYTE * pbyTileMap)
{
	if (pbyTileMap)
	{
		for (long ly = 0; ly < TILEMAP_RAW_YSIZE; ++ly)
		{
			for (long lx = 0; lx < TILEMAP_RAW_XSIZE; ++lx)
			{
				long lOffset = ly * TILEMAP_RAW_XSIZE + lx;
				BYTE byOldRawtileNum = m_abyTileMap[lOffset];
				BYTE byNewRawtileNum = pbyTileMap[lOffset];
				if (byOldRawtileNum != byNewRawtileNum)
				{
					RecalculateTile (lx, ly, byNewRawtileNum);
				}
			}
		}
	}
	else
	{
		for (long y = 0; y < TILEMAP_RAW_YSIZE; ++y)
			for (long x = 0; x < TILEMAP_RAW_XSIZE; ++x)
			{
				RecalculateTile (x, y, m_abyTileMap[y * TILEMAP_RAW_XSIZE + x]);
			}
	}
}

void CTerrainAccessor::DrawHeightBrush (DWORD dwBrushShape,
										DWORD dwBrushType,
										long lCellX,
										long lCellY,
										BYTE byBrushSize,
										BYTE byBrushStrength)
{
	switch (dwBrushType)
	{
		case BRUSH_TYPE_UP:
			UpTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_DOWN:
			DownTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_PLATEAU:
			FlatTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_NOISE:
			NoiseTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_SMOOTH:
			SmoothTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_LEVEL:
			LevelTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_TERRACE:
			TerraceTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_FILL:
			FillTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_CUT:
			CutTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_AVERAGE:
			AverageTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_CLIFF:
			CliffTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_ERODE:
			ErodeTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		case BRUSH_TYPE_HILLS:
			HillsTerrain (dwBrushShape, lCellX, lCellY, byBrushSize, byBrushStrength);
			break;

		default:
			return;
	}
	RAW_UpdateAttrSplat();
}

namespace
{
	bool gs_bFallenLeaves = false;
	BYTE gs_byFallenLeafStrength = 30;
	bool gs_bFallenLeafStroke = false;
	unsigned int gs_uFallenLeafSeed = 1;

	float FallenLeafHash (int ix, int iy, unsigned int uSeed)
	{
		unsigned int n = (unsigned int) ix * 374761393u ^ (unsigned int) iy * 668265263u ^ uSeed * 1442695041u;
		n = (n ^ (n >> 13)) * 1274126177u;
		return (float) (n & 1023) * (1.0f / 1023.0f);
	}

	float FallenLeafNoise (float x, float y, unsigned int uSeed)
	{
		const int ix = (int) floorf (x);
		const int iy = (int) floorf (y);
		const float fx = x - (float) ix;
		const float fy = y - (float) iy;
		const float ux = fx * fx * (3.0f - 2.0f * fx);
		const float uy = fy * fy * (3.0f - 2.0f * fy);
		const float a = FallenLeafHash (ix, iy, uSeed);
		const float b = FallenLeafHash (ix + 1, iy, uSeed);
		const float c = FallenLeafHash (ix, iy + 1, uSeed);
		const float d = FallenLeafHash (ix + 1, iy + 1, uSeed);
		const float ab = a + (b - a) * ux;
		const float cd = c + (d - c) * ux;
		return ab + (cd - ab) * uy;
	}
}

void CTerrainAccessor::SetFallenLeaves (bool bOn)
{
	gs_bFallenLeaves = bOn;
}

void CTerrainAccessor::SetFallenLeafStrength (BYTE byStrength)
{
	gs_byFallenLeafStrength = byStrength;
}

void CTerrainAccessor::EndFallenLeafStroke()
{
	gs_bFallenLeafStroke = false;
}

void CTerrainAccessor::DrawFallenLeafBrush (DWORD dwBrushShape,
											const std::vector<BYTE>& rVectorTextureNum,
											long lCellX,
											long lCellY,
											BYTE bySubCellX,
											BYTE bySubCellY,
											BYTE byBrushSize,
											bool bDrawOnlyOnBlankTile)
{
	const BYTE byTextureMax = (BYTE) rVectorTextureNum.size();
	if (0 == byTextureMax)
	{
		return;
	}

	const long cx = lCellX * HEIGHT_TILE_XRATIO + bySubCellX;
	const long cy = lCellY * HEIGHT_TILE_YRATIO + bySubCellY;
	const long Left = cx - byBrushSize * HEIGHT_TILE_XRATIO;
	const long Top = cy - byBrushSize * HEIGHT_TILE_YRATIO;
	const float fRadius = (float) max (byBrushSize * HEIGHT_TILE_XRATIO, 1);
	const bool bSquare = (BRUSH_SHAPE_SQUARE == dwBrushShape);

	if (!gs_bFallenLeafStroke)
	{
		gs_bFallenLeafStroke = true;
		gs_uFallenLeafSeed = (unsigned int) GetTickCount() ^ (unsigned int) (cx * 73856093) ^ (unsigned int) (cy * 19349663);
		if (0 == gs_uFallenLeafSeed)
		{
			gs_uFallenLeafSeed = 1;
		}
	}

	float fPower = (float) gs_byFallenLeafStrength / 128.0f;
	if (fPower < 0.08f)
	{
		fPower = 0.08f;
	}
	if (fPower > 1.0f)
	{
		fPower = 1.0f;
	}

	const long iSpan = max (2 * byBrushSize * HEIGHT_TILE_XRATIO, 1);
	for (long j = 0; j < iSpan; ++j)
	{
		for (long i = 0; i < iSpan; ++i)
		{
			const long x2 = Left + i;
			const long y2 = Top + j;
			if (x2 < -1 || x2 >= TILEMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= TILEMAP_RAW_YSIZE - 1)
			{
				continue;
			}

			const float fdx = ((float) x2 + 0.5f) - (float) cx;
			const float fdy = ((float) y2 + 0.5f) - (float) cy;
			float fDist = 0.0f;
			if (!bSquare)
			{
				fDist = BrushShapeDistance (dwBrushShape, fdx, fdy);
				if (fDist >= fRadius)
				{
					continue;
				}
			}

			const int iWorldX = (int) m_wX * (int) TILEMAP_XSIZE + (int) (x2 + 1);
			const int iWorldY = (int) m_wY * (int) TILEMAP_YSIZE + (int) (y2 + 1);
			float fClumpCut = 0.62f - 0.34f * fPower;
			if (!bSquare && fRadius > 0.0f)
			{
				const float fEdge = fDist / fRadius;
				if (fEdge > 0.62f)
				{
					fClumpCut += (fEdge - 0.62f) / 0.38f * 0.45f;
				}
			}
			const float fClump = FallenLeafNoise ((float) iWorldX * 0.42f, (float) iWorldY * 0.42f, gs_uFallenLeafSeed);
			const float fSpeckle = FallenLeafHash (iWorldX, iWorldY, gs_uFallenLeafSeed ^ 0x9e3779b9u);
			if (fClump < fClumpCut || fSpeckle > (0.42f + 0.40f * fPower))
			{
				continue;
			}

			const BYTE origtilenum = m_abyTileMap[ (y2 + 1) * TILEMAP_RAW_XSIZE + (x2 + 1)];
			if (bDrawOnlyOnBlankTile && 0 != origtilenum)
			{
				continue;
			}

			unsigned int uPick = (unsigned int) (FallenLeafHash (iWorldX + 19, iWorldY - 7, gs_uFallenLeafSeed) * (float) byTextureMax);
			if (uPick >= byTextureMax)
			{
				uPick = byTextureMax - 1;
			}
			const BYTE newtilenum = rVectorTextureNum[uPick];
			if (newtilenum == origtilenum)
			{
				continue;
			}
			RecalculateTile (x2 + 1, y2 + 1, newtilenum);
		}
	}
}

void CTerrainAccessor::DrawTextureBrush (DWORD dwBrushShape,
										 const std::vector<BYTE>& rVectorTextureNum,
										 long lCellX,
										 long lCellY,
										 BYTE bySubCellX,
										 BYTE bySubCellY,
										 BYTE byBrushSize,
										 bool bErase,
										 bool bDrawOnlyOnBlankTile)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;
	BYTE origtilenum, newtilenum;

	long Left, Top;

	/* Center location */
	cx = lCellX * HEIGHT_TILE_XRATIO + bySubCellX;
	cy = lCellY * HEIGHT_TILE_YRATIO + bySubCellY;

	/* Move to upper left */
	Left = cx - byBrushSize * HEIGHT_TILE_XRATIO;
	Top = cy - byBrushSize * HEIGHT_TILE_YRATIO;

	BYTE byTextureMax = rVectorTextureNum.size();

	if (0 == byTextureMax)
	{
		return;
	}

	if (gs_bFallenLeaves && !bErase)
	{
		DrawFallenLeafBrush (dwBrushShape, rVectorTextureNum, lCellX, lCellY, bySubCellX, bySubCellY, byBrushSize, bDrawOnlyOnBlankTile);
		return;
	}

	if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
	{
		for (j = 0; j < max (2 * byBrushSize * HEIGHT_TILE_YRATIO, 1); j++)
		{
			for (i = 0; i < max (2 * byBrushSize * HEIGHT_TILE_XRATIO, 1); i++)
			{
				x2 = Left + i;
				y2 = Top + j;
				if (x2 < -1 || x2 >= TILEMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= TILEMAP_RAW_YSIZE - 1)
				{
					continue;
				}
				float xf = (float) (x2) + 0.5f;
				float yf = (float) (y2) + 0.5f;

				dist = BrushShapeDistance (dwBrushShape, xf - (float) cx, yf - (float) cy);

				if (dist < max (byBrushSize * HEIGHT_TILE_XRATIO, 1))
				{
					origtilenum = m_abyTileMap[ (y2 + 1) * TILEMAP_RAW_XSIZE + (x2 + 1)];

					if (bDrawOnlyOnBlankTile)
					{
						if (0 == origtilenum)
						{
							newtilenum = rVectorTextureNum[random_range (0, byTextureMax - 1)];
							RecalculateTile (x2 + 1, y2 + 1, newtilenum);
						}
					}
					else
					{
						if (bErase)
						{
							bool bFoundNErased = false;
							for (DWORD dwi = 0; dwi < rVectorTextureNum.size(); ++dwi)
							{
								if (origtilenum == rVectorTextureNum[dwi])
								{
									bFoundNErased = true;
									newtilenum = 0;
								}
							}
							if (!bFoundNErased)
							{
								newtilenum = origtilenum;
							}
						}
						else
						{
							newtilenum = rVectorTextureNum[random_range (0, byTextureMax - 1)];
						}
						RecalculateTile (x2 + 1, y2 + 1, newtilenum);
					}
				}
			}
		}
	}
	else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
	{
		for (j = 0; j < max (2 * byBrushSize * HEIGHT_TILE_YRATIO, 1); j++)
		{
			for (i = 0; i < max (2 * byBrushSize * HEIGHT_TILE_XRATIO, 1); i++)
			{
				x2 = Left + i;
				y2 = Top + j;
				if (x2 < -1 || x2 >= TILEMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= TILEMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				origtilenum = m_abyTileMap[ (y2 + 1) * TILEMAP_RAW_XSIZE + (x2 + 1)];

				if (bDrawOnlyOnBlankTile)
				{
					if (0 == origtilenum)
					{
						newtilenum = rVectorTextureNum[random_range (0, byTextureMax - 1)];
						RecalculateTile (x2 + 1, y2 + 1, newtilenum);
					}
				}
				else
				{
					if (bErase)
					{
						bool bFoundNErased = false;
						for (DWORD dwi = 0; dwi < rVectorTextureNum.size(); ++dwi)
						{
							if (origtilenum == rVectorTextureNum[dwi])
							{
								bFoundNErased = true;
								newtilenum = 0;
							}
						}
						if (!bFoundNErased)
						{
							newtilenum = origtilenum;
						}
					}
					else
					{
						newtilenum = rVectorTextureNum[random_range (0, byTextureMax - 1)];
					}
					RecalculateTile (x2 + 1, y2 + 1, newtilenum);
				}
			}
		}
	}
}

void CTerrainAccessor::DrawAttrBrush (DWORD dwBrushShape,
									  BYTE byAttrFlag,
									  long lCellX,
									  long lCellY,
									  BYTE bySubCellX,
									  BYTE bySubCellY,
									  BYTE byBrushSize,
									  bool bErase)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;

	long Left, Top;

	float fAttrHeightRatio = ((float)ATTRMAP_XSIZE) / ((float)XSIZE);
	float fAttrTileRatio = ((float)ATTRMAP_XSIZE) / ((float)TILEMAP_XSIZE);

	/* Center location */
	cx = lCellX * fAttrHeightRatio + bySubCellX * fAttrTileRatio;
	cy = lCellY * fAttrHeightRatio + bySubCellY * fAttrTileRatio;

	/* Move to upper left */
	Left = cx - byBrushSize * fAttrHeightRatio;
	Top = cy - byBrushSize * fAttrHeightRatio;

	if (bErase)
	{
		if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
		{
			for (j = 0; j < max (2 * byBrushSize * fAttrHeightRatio, 1); ++j)
			{
				for (i = 0; i < max (2 * byBrushSize * fAttrHeightRatio, 1); ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= ATTRMAP_XSIZE || y2 < 0 || y2 >= ATTRMAP_YSIZE)
					{
						continue;
					}
					float xf = (float) (Left + i) + 0.5f;
					float yf = (float) (Top + j) + 0.5f;

					dist = BrushShapeDistance (dwBrushShape, xf - (float) cx, yf - (float) cy);

					if (dist < max (byBrushSize * fAttrHeightRatio, 1))
					{
						m_abyAttrMap[y2 * ATTRMAP_XSIZE + x2] &= ~ (byAttrFlag);
					}
				}
			}
		}
		else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
		{
			for (j = 0; j < max (2 * byBrushSize * fAttrHeightRatio, 1); ++j)
			{
				for (i = 0; i < max (2 * byBrushSize * fAttrHeightRatio, 1); ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= ATTRMAP_XSIZE || y2 < 0 || y2 >= ATTRMAP_XSIZE)
					{
						continue;
					}
					m_abyAttrMap[y2 * ATTRMAP_XSIZE + x2] &= ~ (byAttrFlag);
				}
			}
		}
	}
	else
	{
		if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
		{
			for (j = 0; j < max (2 * byBrushSize * fAttrHeightRatio, 1); ++j)
			{
				for (i = 0; i < max (2 * byBrushSize * fAttrHeightRatio, 1); ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= ATTRMAP_XSIZE || y2 < 0 || y2 >= ATTRMAP_XSIZE)
					{
						continue;
					}
					float xf = (float) (Left + i) + 0.5f;
					float yf = (float) (Top + j) + 0.5f;

					dist = BrushShapeDistance (dwBrushShape, xf - (float) cx, yf - (float) cy);

					if (dist < max (byBrushSize * fAttrHeightRatio, 1))
					{
						m_abyAttrMap[y2 * ATTRMAP_XSIZE + x2] |= (byAttrFlag);
					}
				}
			}
		}
		else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
		{
			for (j = 0; j < max (2 * byBrushSize * fAttrHeightRatio, 1); ++j)
			{
				for (i = 0; i < max (2 * byBrushSize * fAttrHeightRatio, 1); ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= ATTRMAP_XSIZE || y2 < 0 || y2 >= ATTRMAP_XSIZE)
					{
						continue;
					}
					m_abyAttrMap[y2 * ATTRMAP_XSIZE + x2] |= (byAttrFlag);
				}
			}
		}
	}
	RAW_NotifyAttrModified();
}

void CTerrainAccessor::DrawWaterBrush (DWORD dwBrushShape,
									   long lCellX,
									   long lCellY,
									   BYTE byBrushSize,
									   WORD wWaterHeight,
									   bool bErase)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;
	long offset;

	long Left, Top;

	/* Center location */
	cx = lCellX;
	cy = lCellY;

	/* Move to upper left */
	Left = lCellX - byBrushSize;
	Top = lCellY - byBrushSize;

	BYTE byWaterID = 0xFF;

	if (!bErase)
	{
		for (int i = 0; i <= MAX_WATER_NUM; ++i)
		{
			if (m_lWaterHeight[i] == (long) wWaterHeight)
			{
				byWaterID = (BYTE) i;
				break;
			}
		}

		if (0xFF == byWaterID)
		{
			BYTE byEmpty = 0xFF;
			for (int i = 0; i <= MAX_WATER_NUM; ++i)
			{
				if (-1 == m_lWaterHeight[i])
				{
					byEmpty = (BYTE) i;
					break;
				}
			}

			if (0xFF == byEmpty)
			{
				LogBox ("You cannot put more water here. (256 kinds of water with different height?)");
				return;
			}

			byWaterID = byEmpty;
			m_lWaterHeight[byEmpty] = wWaterHeight;
			if (m_byNumWater < MAX_WATER_NUM)
			{
				++m_byNumWater;
			}
		}
	}

	if (bErase)
	{
		if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
		{
			for (j = 0; j < 2 * byBrushSize; ++j)
			{
				for (i = 0; i < 2 * byBrushSize; ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= WATERMAP_XSIZE || y2 < 0 || y2 >= WATERMAP_YSIZE)
					{
						continue;
					}
					float xf = (float) (Left + i) + 0.5f;
					float yf = (float) (Top + j) + 0.5f;

					dist = BrushShapeDistance (dwBrushShape, xf - (float) cx, yf - (float) cy);

					if (dist < byBrushSize)
					{
						offset = y2 * WATERMAP_XSIZE + x2;
						if (0xFF != m_abyWaterMap[offset])
						{
							m_abyWaterMap[offset] = 0xFF;
						}

						BYTE byPatchNumX = x2 / PATCH_XSIZE;
						BYTE byPatchNumY = y2 / PATCH_YSIZE;
						m_TerrainPatchList[byPatchNumY * PATCH_XCOUNT + byPatchNumX].NeedUpdate (true);

						DWORD dwRatio = ATTRMAP_XSIZE / WATERMAP_XSIZE;
						m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio] &= ~ (ATTRIBUTE_WATER);
						m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio + 1] &= ~ (ATTRIBUTE_WATER);
						m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio] &= ~ (ATTRIBUTE_WATER);
						m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio + 1] &= ~ (ATTRIBUTE_WATER);
					}
				}
			}
		}
		else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
		{
			for (j = 0; j < 2 * byBrushSize; ++j)
			{
				for (i = 0; i < 2 * byBrushSize; ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= WATERMAP_XSIZE || y2 < 0 || y2 >= WATERMAP_YSIZE)
					{
						continue;
					}
					offset = y2 * WATERMAP_XSIZE + x2;
					if (0xFF != m_abyWaterMap[offset])
					{
						m_abyWaterMap[offset] = 0xFF;
					}

					BYTE byPatchNumX = x2 / PATCH_XSIZE;
					BYTE byPatchNumY = y2 / PATCH_YSIZE;
					m_TerrainPatchList[byPatchNumY * PATCH_XCOUNT + byPatchNumX].NeedUpdate (true);

					DWORD dwRatio = ATTRMAP_XSIZE / WATERMAP_XSIZE;
					m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio] &= ~ (ATTRIBUTE_WATER);
					m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio + 1] &= ~ (ATTRIBUTE_WATER);
					m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio] &= ~ (ATTRIBUTE_WATER);
					m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio + 1] &= ~ (ATTRIBUTE_WATER);
				}
			}
		}
	}
	else
	{
		if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
		{
			for (j = 0; j < 2 * byBrushSize; ++j)
			{
				for (i = 0; i < 2 * byBrushSize; ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= WATERMAP_XSIZE || y2 < 0 || y2 >= WATERMAP_YSIZE)
					{
						continue;
					}
					float xf = (float) (Left + i) + 0.5f;
					float yf = (float) (Top + j) + 0.5f;

					dist = BrushShapeDistance (dwBrushShape, xf - (float) cx, yf - (float) cy);

					if (dist < byBrushSize)
					{
						m_abyWaterMap[y2 * WATERMAP_XSIZE + x2] = byWaterID;

						BYTE byPatchNumX = x2 / PATCH_XSIZE;
						BYTE byPatchNumY = y2 / PATCH_YSIZE;
						m_TerrainPatchList[byPatchNumY * PATCH_XCOUNT + byPatchNumX].NeedUpdate (true);

						DWORD dwRatio = ATTRMAP_XSIZE / WATERMAP_XSIZE;
						m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio] |= (ATTRIBUTE_WATER);
						m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio + 1] |= (ATTRIBUTE_WATER);
						m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio] |= (ATTRIBUTE_WATER);
						m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio + 1] |= (ATTRIBUTE_WATER);
					}
				}
			}
		}
		else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
		{
			for (j = 0; j < 2 * byBrushSize; ++j)
			{
				for (i = 0; i < 2 * byBrushSize; ++i)
				{
					x2 = Left + i;
					y2 = Top + j;
					if (x2 < 0 || x2 >= WATERMAP_XSIZE || y2 < 0 || y2 >= WATERMAP_YSIZE)
					{
						continue;
					}
					m_abyWaterMap[y2 * WATERMAP_XSIZE + x2] = byWaterID;

					BYTE byPatchNumX = x2 / PATCH_XSIZE;
					BYTE byPatchNumY = y2 / PATCH_YSIZE;
					m_TerrainPatchList[byPatchNumY * PATCH_XCOUNT + byPatchNumX].NeedUpdate (true);

					DWORD dwRatio = ATTRMAP_XSIZE / WATERMAP_XSIZE;
					m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio] |= (ATTRIBUTE_WATER);
					m_abyAttrMap[y2 * dwRatio * ATTRMAP_XSIZE + x2 * dwRatio + 1] |= (ATTRIBUTE_WATER);
					m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio] |= (ATTRIBUTE_WATER);
					m_abyAttrMap[ (y2 * dwRatio + 1) * ATTRMAP_XSIZE + x2 * dwRatio + 1] |= (ATTRIBUTE_WATER);
				}
			}
		}
	}

	RAW_UpdateAttrSplat();
}

namespace
{
	bool gs_bGaussianCubic = false;

	float HeightBrushDistance (DWORD dwBrushShape, float fdx, float fdy)
	{
		return BrushShapeDistance (dwBrushShape, fdx, fdy);
	}

	long HeightBrushDelta (float fDist, BYTE byBrushSize, BYTE byBrushStrength)
	{
		if (!gs_bGaussianCubic)
		{
			long lDelta = (long) (((float) byBrushSize * (float) byBrushSize - fDist * fDist) * (float) byBrushStrength / 16.0f);
			return lDelta > 0 ? lDelta : 0;
		}

		float fT = (byBrushSize > 0) ? fDist / (float) byBrushSize : 1.0f;
		if (fT > 1.0f)
		{
			fT = 1.0f;
		}
		const float fCubic = (1.0f - fT) * (1.0f - fT) * (1.0f + 2.0f * fT);
		const float fWeight = expf (-3.0f * fT * fT) * fCubic;
		long lDelta = (long) ((float) byBrushSize * (float) byBrushStrength * fWeight);
		return lDelta > 0 ? lDelta : 0;
	}
}

void CTerrainAccessor::SetGaussianCubic (bool bOn)
{
	gs_bGaussianCubic = bOn;
}

bool CTerrainAccessor::IsGaussianCubic()
{
	return gs_bGaussianCubic;
}

void CTerrainAccessor::UpTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	long hgt, delta;
	long Left, Top;
	float dist;

	/* Center location */
	cx = x;
	cy = y;

	/* Move to upper left */
	Left = x - byBrushSize;
	Top = y - byBrushSize;

	for (j = 0; j < 2 * byBrushSize; ++j)
	{
		for (i = 0; i < 2 * byBrushSize; ++i)
		{
			x2 = Left + i;
			y2 = Top + j;

			if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
			{
				continue;
			}

			dist = HeightBrushDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);

			if (dist < byBrushSize)
			{
				delta = HeightBrushDelta (dist, byBrushSize, byBrushStrength);

				hgt = (long)GetHeightMapValue (x2, y2);
				hgt += delta;

				if (hgt < 0)
				{
					hgt = 0;
				}
				if (hgt > 65535)
				{
					hgt = 65535;
				}
				TerrainPutHeightmap (x2, y2, hgt, false);
			}
		}
	}
}

void CTerrainAccessor::DownTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	long hgt, delta;
	long Left, Top;
	float dist;

	/* Center location */
	cx = x;
	cy = y;

	/* Move to upper left */
	Left = x - byBrushSize;
	Top = y - byBrushSize;

	for (j = 0; j < 2 * byBrushSize; j++)
	{
		for (i = 0; i < 2 * byBrushSize; i++)
		{
			x2 = Left + i;
			y2 = Top + j;

			if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
			{
				continue;
			}

			dist = HeightBrushDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);

			if (dist < byBrushSize)
			{
				delta = HeightBrushDelta (dist, byBrushSize, byBrushStrength);

				hgt = (long)GetHeightMapValue (x2, y2);
				hgt -= delta;

				if (hgt < 0)
				{
					hgt = 0;
				}
				if (hgt > 65535)
				{
					hgt = 65535;
				}
				TerrainPutHeightmap (x2, y2, hgt, false);
				//				UpdateAttrMapFromHeightMap(x2, y2);
			}
		}
	}
}

void CTerrainAccessor::FlatTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;
	long TargetHeight, hgt, delta;
	long Left, Top;

	/* Center location */
	cx = x;
	cy = y;

	/* Move to upper left */
	Left = x - byBrushSize;
	Top = y - byBrushSize;

	if ((GetAsyncKeyState (VK_LSHIFT) & 0x80) == 0x80)
	{
		TargetHeight = 32767;
	}
	else
	{
		BYTE byMyTerrainNum;
		if (!m_pOwnerOutdoorMap->GetTerrainNumFromCoord (m_wX, m_wY, &byMyTerrainNum))
		{
			return;
		}

		CTerrain * pTerrain;
		if (y < 0)
		{
			if (x < 0)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum - 4, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x + XSIZE, y + YSIZE);
			}
			else if (x > XSIZE)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum - 2, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x - XSIZE, y + YSIZE);
			}
			else
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum - 3, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x, y + YSIZE);
			}
		}
		else if (y > YSIZE)
		{
			if (x < 0)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum + 2, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x + XSIZE, y - YSIZE);
			}
			else if (x > XSIZE)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum + 4, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x - XSIZE, y - YSIZE);
			}
			else
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum + 3, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x, y - YSIZE);
			}
		}
		else
		{
			if (x < 0)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum - 1, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x + XSIZE, y);
			}
			else if (x > XSIZE)
			{
				if (!m_pOwnerOutdoorMap->GetTerrainPointer (byMyTerrainNum + 1, &pTerrain))
				{
					return;
				}
				TargetHeight = (long) pTerrain->WE_GetHeightMapValue (x - XSIZE, y);
			}
			else
			{
				TargetHeight = (long)WE_GetHeightMapValue (x, y);
			}
		}

		if (TargetHeight < 0)
		{
			TargetHeight = 0;
		}
		if (TargetHeight > 65535)
		{
			TargetHeight = 65535;
		}
	}

	if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
	{
		for (j = 0; j < 2 * byBrushSize; j++)
		{
			for (i = 0; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				dist = BrushShapeDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);

				if (dist < byBrushSize)
				{
					hgt = (long)GetHeightMapValue (x2, y2);

					delta = (TargetHeight - hgt) * byBrushStrength / dynamic_cast<CMapOutdoorAccessor*> (m_pOwnerOutdoorMap)->GetMaxBrushStrength();
					hgt += delta;

					if (hgt < 0)
					{
						hgt = 0;
					}
					if (hgt > 65535)
					{
						hgt = 65535;
					}
					TerrainPutHeightmap (x2, y2, hgt);
					//					UpdateAttrMapFromHeightMap(x2, y2);
				}
			}
		}
	}
	else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
	{
		for (j = 1; j < 2 * byBrushSize; j++)
		{
			for (i = 1; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				hgt = (long)GetHeightMapValue (x2, y2);

				delta = (TargetHeight - hgt) * byBrushStrength / dynamic_cast<CMapOutdoorAccessor*> (m_pOwnerOutdoorMap)->GetMaxBrushStrength();
				hgt += delta;

				if (hgt < 0)
				{
					hgt = 0;
				}
				if (hgt > 65535)
				{
					hgt = 65535;
				}
				TerrainPutHeightmap (x2, y2, hgt);
				//				UpdateAttrMapFromHeightMap(x2, y2);
			}
		}
	}
}

void CTerrainAccessor::NoiseTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;
	long hgt, delta;
	long Left, Top;

	/* Center location */
	cx = x;
	cy = y;

	/* Move to upper left */
	Left = x - byBrushSize;
	Top = y - byBrushSize;

	BYTE myTerrainNum;
	m_pOwnerOutdoorMap->GetTerrainNumFromCoord (m_wX, m_wY, &myTerrainNum);
	CTerrainAccessor * pTerrainAccessor = NULL;

	if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
	{
		for (j = 0; j < 2 * byBrushSize; j++)
		{
			for (i = 0; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				/* Find distance from center of brush */
				dist = BrushShapeDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);

				if (dist < byBrushSize)
				{
					delta = (long) (random() % byBrushStrength - (byBrushStrength / 2));

					hgt = (long)GetHeightMapValue (x2, y2);
					hgt += delta;

					if (hgt < 0)
					{
						hgt = 0;
					}
					if (hgt > 65535)
					{
						hgt = 65535;
					}
					TerrainPutHeightmap (x2, y2, hgt);
				}
			}
		}
	}
	else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
	{
		for (j = 1; j < 2 * byBrushSize; j++)
		{
			for (i = 1; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				delta = (long) (random() % byBrushStrength - byBrushStrength / 2);

				hgt = (long)GetHeightMapValue (x2, y2);
				hgt += delta;

				if (hgt < 0)
				{
					hgt = 0;
				}
				if (hgt > 65535)
				{
					hgt = 65535;
				}
				TerrainPutHeightmap (x2, y2, hgt);
			}
		}
	}
}

void CTerrainAccessor::SmoothTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	long cx, cy;
	long i, j;
	long x2, y2;
	float dist;
	long hgt, delta;
	long Left, Top;
	long xt, xb, xl, xr, yt, yb, yl, yr, zt, zb, zl, zr;

	/* Center location */
	cx = x;
	cy = y;

	/* Move to upper left */
	Left = x - byBrushSize;
	Top = y - byBrushSize;

	BYTE myTerrainNum;
	m_pOwnerOutdoorMap->GetTerrainNumFromCoord (m_wX, m_wY, &myTerrainNum);
	CTerrainAccessor * pTerrainAccessor = NULL;

	if (BRUSH_SHAPE_CIRCLE == dwBrushShape || BRUSH_SHAPE_TRIANGLE == dwBrushShape)
	{
		for (j = 0; j < 2 * byBrushSize; j++)
		{
			for (i = 0; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				xt = xb = x2;
				yl = yr = y2;
				xl = x2 - 1;
				xr = x2 + 1;
				yt = y2 - 1;
				yb = y2 + 1;

				dist = BrushShapeDistance (dwBrushShape, (float) x2 - (float) cx, (float) y2 - (float) cy);

				if (dist < byBrushSize)
				{
					/* Find distance from center of brush */
					zt = (long)WE_GetHeightMapValue (xt, yt);
					zb = (long)WE_GetHeightMapValue (xb, yb);
					zl = (long)WE_GetHeightMapValue (xl, yl);
					zr = (long)WE_GetHeightMapValue (xr, yr);

					hgt = (long)GetHeightMapValue (x2, y2);

					delta = (zt + zb + zl + zr - 4 * hgt) / 4 * byBrushStrength / dynamic_cast<CMapOutdoorAccessor*> (m_pOwnerOutdoorMap)->GetMaxBrushStrength();

					hgt += delta;

					if (hgt < 0)
					{
						hgt = 0;
					}
					if (hgt > 65535)
					{
						hgt = 65535;
					}
					TerrainPutHeightmap (x2, y2, hgt);
				}
			}
		}
	}
	else if (BRUSH_SHAPE_SQUARE == dwBrushShape)
	{
		for (j = 1; j < 2 * byBrushSize; j++)
		{
			for (i = 1; i < 2 * byBrushSize; i++)
			{
				x2 = Left + i;
				y2 = Top + j;

				if (x2 < -1 || x2 >= HEIGHTMAP_RAW_XSIZE - 1 || y2 < -1 || y2 >= HEIGHTMAP_RAW_YSIZE - 1)
				{
					continue;
				}

				xt = xb = x2;
				yl = yr = y2;
				xl = x2 - 1;
				xr = x2 + 1;
				yt = y2 - 1;
				yb = y2 + 1;

				zt = (long)WE_GetHeightMapValue (xt, yt);
				zb = (long)WE_GetHeightMapValue (xb, yb);
				zl = (long)WE_GetHeightMapValue (xl, yl);
				zr = (long)WE_GetHeightMapValue (xr, yr);

				hgt = (long)GetHeightMapValue (x2, y2);

				delta = (zt + zb + zl + zr - 4 * hgt) / 4 * byBrushStrength / dynamic_cast<CMapOutdoorAccessor*> (m_pOwnerOutdoorMap)->GetMaxBrushStrength();

				hgt += delta;

				if (hgt < 0)
				{
					hgt = 0;
				}
				if (hgt > 65535)
				{
					hgt = 65535;
				}
				TerrainPutHeightmap (x2, y2, hgt);
			}
		}
	}
}

namespace
{
	struct SStampStroke
	{
		bool bActive;
		long lBase;
		long lWorldX;
		long lWorldY;
		float fDirX;
		float fDirY;
	};

	SStampStroke g_kStamp = { false, 0, 0, 0, 1.0f, 0.0f };

	bool BeginStamp (WORD wTerrainX, WORD wTerrainY, long x, long y, bool bHaveSample, long lSample, long * plBase, float * pfDirX, float * pfDirY)
	{
		const long lWorldX = (long) wTerrainX * CTerrainImpl::XSIZE + x;
		const long lWorldY = (long) wTerrainY * CTerrainImpl::YSIZE + y;

		if (!g_kStamp.bActive)
		{
			if (!bHaveSample)
				return false;
			g_kStamp.bActive = true;
			g_kStamp.lBase = lSample;
			g_kStamp.lWorldX = lWorldX;
			g_kStamp.lWorldY = lWorldY;
			g_kStamp.fDirX = 1.0f;
			g_kStamp.fDirY = 0.0f;
		}
		else if (lWorldX != g_kStamp.lWorldX || lWorldY != g_kStamp.lWorldY)
		{
			const float fdx = (float) (lWorldX - g_kStamp.lWorldX);
			const float fdy = (float) (lWorldY - g_kStamp.lWorldY);
			const float fLen = sqrtf (fdx * fdx + fdy * fdy);
			if (fLen > 0.01f)
			{
				g_kStamp.fDirX = fdx / fLen;
				g_kStamp.fDirY = fdy / fLen;
			}
			g_kStamp.lWorldX = lWorldX;
			g_kStamp.lWorldY = lWorldY;
		}

		*plBase = g_kStamp.lBase;
		*pfDirX = g_kStamp.fDirX;
		*pfDirY = g_kStamp.fDirY;
		return true;
	}

	float SmoothStep (float fT)
	{
		if (fT <= 0.0f)
			return 0.0f;
		if (fT >= 1.0f)
			return 1.0f;
		return fT * fT * (3.0f - 2.0f * fT);
	}

	float Dome (float fT)
	{
		if (fT <= 0.0f)
			return 1.0f;
		if (fT >= 1.0f)
			return 0.0f;
		return cosf (fT * 1.5707963f);
	}

	float Hash01 (int ix, int iy)
	{
		unsigned int n = (unsigned int) ix * 374761393u ^ (unsigned int) iy * 668265263u;
		n = (n ^ (n >> 13)) * 1274126177u;
		return (float) (n & 1023) * (1.0f / 1023.0f);
	}

	float ValueNoise (float x, float y)
	{
		const int ix = (int) floorf (x);
		const int iy = (int) floorf (y);
		const float fx = x - (float) ix;
		const float fy = y - (float) iy;
		const float ux = fx * fx * (3.0f - 2.0f * fx);
		const float uy = fy * fy * (3.0f - 2.0f * fy);
		const float a = Hash01 (ix, iy);
		const float b = Hash01 (ix + 1, iy);
		const float c = Hash01 (ix, iy + 1);
		const float d = Hash01 (ix + 1, iy + 1);
		const float ab = a + (b - a) * ux;
		const float cd = c + (d - c) * ux;
		return ab + (cd - ab) * uy;
	}

	float RidgeNoise (float x, float y)
	{
		return 1.0f - fabsf (ValueNoise (x, y) * 2.0f - 1.0f);
	}

	long PresetAmp (BYTE byBrushStrength, float fRadius, float fRawPerCell, float fMaxDeriv)
	{
		float fPower = 0.80f + 0.20f * ((float) byBrushStrength / 128.0f);
		if (fPower > 1.0f)
			fPower = 1.0f;
		if (fMaxDeriv < 0.2f)
			fMaxDeriv = 0.2f;
		if (fRadius < 1.0f)
			fRadius = 1.0f;
		return (long) (fRawPerCell * fRadius / fMaxDeriv * fPower);
	}

	void RaiseCell (CTerrainAccessor * pTerrain, long x, long y, long lTarget)
	{
		if (lTarget > 65535)
			lTarget = 65535;
		if (lTarget < 0)
			lTarget = 0;
		const long lHeight = (long) pTerrain->GetHeightMapValue (x, y);
		if (lTarget > lHeight)
			pTerrain->TerrainPutHeightmap (x, y, (WORD) lTarget);
	}

	void LowerCell (CTerrainAccessor * pTerrain, long x, long y, long lTarget)
	{
		if (lTarget > 65535)
			lTarget = 65535;
		if (lTarget < 0)
			lTarget = 0;
		const long lHeight = (long) pTerrain->GetHeightMapValue (x, y);
		if (lTarget < lHeight)
			pTerrain->TerrainPutHeightmap (x, y, (WORD) lTarget);
	}

	void SetCell (CTerrainAccessor * pTerrain, long x, long y, long lTarget)
	{
		if (lTarget > 65535)
			lTarget = 65535;
		if (lTarget < 0)
			lTarget = 0;
		pTerrain->TerrainPutHeightmap (x, y, (WORD) lTarget);
	}
}

void CTerrainAccessor::EndHeightStamp()
{
	g_kStamp.bActive = false;
}

void CTerrainAccessor::LevelTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	(void) fDirX;
	(void) fDirY;

	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius * 0.52f, 500.0f, 1.5f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float dist)
	{
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		const float fEdge = 0.40f + ValueNoise (fwx * 0.16f, fwy * 0.16f) * 0.12f;
		float fT = dist / fRadius;
		if (fT > 1.0f)
			fT = 1.0f;
		float fLift = 1.0f;
		if (fT > fEdge)
		{
			float fU = (fT - fEdge) / (1.0f - fEdge);
			if (fU > 1.0f)
				fU = 1.0f;
			fLift = 1.0f - SmoothStep (fU);
		}
		SetCell (this, x2, y2, lBase + (long) ((float) lAmp * fLift));
	});
}

void CTerrainAccessor::TerraceTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	(void) fDirX;
	(void) fDirY;

	const float fRadius = (float) byBrushSize;
	float fPower = 0.80f + 0.20f * ((float) byBrushStrength / 128.0f);
	if (fPower > 1.0f)
		fPower = 1.0f;
	const int nBands = 5;
	float fRiserCells = 0.50f * fRadius / (float) nBands;
	float fStep = 460.0f * fRiserCells;
	if (fStep > 1600.0f)
		fStep = 1600.0f;
	fStep *= fPower;

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float dist)
	{
		float fT = dist / fRadius;
		if (fT > 1.0f)
			fT = 1.0f;
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		fT += (ValueNoise (fwx * 0.22f, fwy * 0.22f) - 0.5f) * 0.08f;
		if (fT < 0.0f)
			fT = 0.0f;
		if (fT > 1.0f)
			fT = 1.0f;
		int iBand = (int) (fT * (float) nBands);
		if (iBand >= nBands)
			iBand = nBands - 1;
		const float fLocal = fT * (float) nBands - (float) iBand;
		float fRiser = 0.0f;
		if (fLocal > 0.50f)
			fRiser = SmoothStep ((fLocal - 0.50f) / 0.50f);
		const float fLevels = (float) (nBands - iBand) - fRiser;
		SetCell (this, x2, y2, lBase + (long) (fLevels * fStep));
	});
}

void CTerrainAccessor::FillTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius, 420.0f, 2.0944f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float)
	{
		const float fSide = ((float) x2 - (float) x) * -fDirY + ((float) y2 - (float) y) * fDirX;
		const float fAlong = ((float) x2 - (float) x) * fDirX + ((float) y2 - (float) y) * fDirY;
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		float fCap = 1.0f;
		if (fabsf (fAlong) > fRadius * 0.78f)
			fCap = 1.0f - SmoothStep ((fabsf (fAlong) - fRadius * 0.78f) / (fRadius * 0.22f));
		const float fWave = cosf (fSide * 2.0944f / fRadius + (ValueNoise (fwx * 0.08f, fwy * 0.08f) - 0.5f) * 0.6f);
		if (fWave > 0.0f)
			RaiseCell (this, x2, y2, lBase + (long) ((float) lAmp * fWave * fCap));
	});
}

void CTerrainAccessor::CutTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	(void) fDirX;
	(void) fDirY;

	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius * 0.75f, 460.0f, 1.5707963f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float dist)
	{
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		const float fRough = 0.82f + 0.18f * RidgeNoise (fwx * 0.14f, fwy * 0.14f);
		float fT = dist / fRadius;
		if (fT > 1.0f)
			fT = 1.0f;
		const float fBowl = Dome (fT / 0.75f);
		float fRim = 0.0f;
		if (fT > 0.62f && fT < 1.0f)
			fRim = sinf ((fT - 0.62f) / 0.38f * 3.1415927f);
		if (fBowl > 0.0f)
			LowerCell (this, x2, y2, lBase - (long) ((float) lAmp * fBowl * fRough));
		if (fRim > 0.0f)
			RaiseCell (this, x2, y2, lBase + (long) ((float) lAmp * 0.38f * fRim));
	});
}

void CTerrainAccessor::AverageTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius * 0.72f, 460.0f, 1.5707963f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float)
	{
		const float fSide = fabsf (((float) x2 - (float) x) * -fDirY + ((float) y2 - (float) y) * fDirX);
		const float fAlong = ((float) x2 - (float) x) * fDirX + ((float) y2 - (float) y) * fDirY;
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		const float fJag = 0.78f + 0.22f * RidgeNoise (fwx * 0.11f, fwy * 0.11f);
		const float fCrest = Dome (fSide / (fRadius * 0.72f));
		float fCap = 1.0f;
		if (fabsf (fAlong) > fRadius * 0.82f)
			fCap = 1.0f - SmoothStep ((fabsf (fAlong) - fRadius * 0.82f) / (fRadius * 0.18f));
		RaiseCell (this, x2, y2, lBase + (long) ((float) lAmp * fCrest * fCap * fJag));
	});
}

void CTerrainAccessor::CliffTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius * 0.75f, 480.0f, 1.5f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float)
	{
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		const float fJag = (RidgeNoise (fwx * 0.13f, fwy * 0.13f) - 0.5f) * 0.16f;
		const float fSide = (((float) x2 - (float) x) * -fDirY + ((float) y2 - (float) y) * fDirX) / fRadius + fJag;
		if (fSide < -0.08f)
			return;
		const float fLift = (fSide < 0.62f) ? SmoothStep ((fSide + 0.08f) / 0.70f) : 1.0f;
		SetCell (this, x2, y2, lBase + (long) ((float) lAmp * fLift));
	});
}

void CTerrainAccessor::ErodeTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius * 0.58f, 460.0f, 1.5707963f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float)
	{
		const float fAlong = ((float) x2 - (float) x) * fDirX + ((float) y2 - (float) y) * fDirY;
		const float fPerp = ((float) x2 - (float) x) * -fDirY + ((float) y2 - (float) y) * fDirX;
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		const float fWobble = (ValueNoise (fwx * 0.07f, fwy * 0.07f) - 0.5f) * fRadius * 0.28f;
		const float fSide = fabsf (fPerp - fWobble);
		float fCap = 1.0f;
		if (fabsf (fAlong) > fRadius * 0.84f)
			fCap = 1.0f - SmoothStep ((fabsf (fAlong) - fRadius * 0.84f) / (fRadius * 0.16f));
		const float fBed = Dome (fSide / (fRadius * 0.58f));
		float fBank = 0.0f;
		if (fSide > fRadius * 0.42f && fSide < fRadius * 0.95f)
			fBank = sinf ((fSide - fRadius * 0.42f) / (fRadius * 0.53f) * 3.1415927f);
		if (fBed > 0.0f)
			LowerCell (this, x2, y2, lBase - (long) ((float) lAmp * fBed * fCap));
		if (fBank > 0.0f)
			RaiseCell (this, x2, y2, lBase + (long) ((float) lAmp * 0.28f * fBank * fCap));
	});
}

void CTerrainAccessor::HillsTerrain (DWORD dwBrushShape, long x, long y, BYTE byBrushSize, BYTE byBrushStrength)
{
	const bool bHaveSample = (x >= -1 && x < CTerrainImpl::HEIGHTMAP_RAW_XSIZE - 1 && y >= -1 && y < CTerrainImpl::HEIGHTMAP_RAW_YSIZE - 1);
	const long lSample = bHaveSample ? (long) GetHeightMapValue (x, y) : 0;
	long lBase;
	float fDirX, fDirY;
	if (!BeginStamp (m_wX, m_wY, x, y, bHaveSample, lSample, &lBase, &fDirX, &fDirY))
		return;
	if (byBrushSize < 1)
		return;
	(void) fDirX;
	(void) fDirY;

	const float fRadius = (float) byBrushSize;
	const long lAmp = PresetAmp (byBrushStrength, fRadius, 480.0f, 1.5707963f);

	ForEachHeightBrushCell (dwBrushShape, x, y, byBrushSize, [&] (long x2, long y2, float dist)
	{
		const float fwx = (float) ((long) m_wX * (long) CTerrainImpl::XSIZE + x2);
		const float fwy = (float) ((long) m_wY * (long) CTerrainImpl::YSIZE + y2);
		float fT = dist / fRadius;
		if (fT > 1.0f)
			fT = 1.0f;
		const float fDome = Dome (fT);
		const float fRidge = RidgeNoise (fwx * 0.085f, fwy * 0.085f);
		const float fRidge2 = RidgeNoise (fwx * 0.16f + 19.0f, fwy * 0.16f);
		const float fShape = fDome * (0.70f + 0.22f * fRidge + 0.08f * fRidge2);
		RaiseCell (this, x2, y2, lBase + (long) ((float) lAmp * fShape));
	});
}

void CTerrainAccessor::RAW_RestoreMaps (const WORD * pHeightMap, const BYTE * pbyTileMap, const char* pNormalMap)
{
	memcpy (m_awRawHeightMap, pHeightMap, sizeof (WORD) * HEIGHTMAP_RAW_YSIZE * HEIGHTMAP_RAW_XSIZE);
	memcpy (m_acNormalMap, pNormalMap, sizeof (char) * NORMALMAP_YSIZE * NORMALMAP_XSIZE * 3);

	for (BYTE byPatchNumY = 0; byPatchNumY < PATCH_YCOUNT; ++byPatchNumY)
		for (BYTE byPatchNumX = 0; byPatchNumX < PATCH_XCOUNT; ++byPatchNumX)
		{
			m_TerrainPatchList[byPatchNumY * PATCH_XCOUNT + byPatchNumX].NeedUpdate (true);
		}
	RAW_ResetTextures (pbyTileMap);
}

bool CTerrainAccessor::SaveProperty (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\AreaProperty.txt", c_rstrMapName.c_str(), ulID);
	FILE * File = fopen (szFileName, "w");

	if (!File)
	{
		return false;
	}

	fprintf (File, "ScriptType AreaProperty\n");
	fprintf (File, "\n");

	fprintf (File, "AreaName \"%s\"\n", m_strName.c_str());
	fprintf (File, "\n");

	fprintf (File, "NumWater %u\n", m_byNumWater);
	fprintf (File, "\n");

	fclose (File);

	return true;
}

bool CTerrainAccessor::NewHeightMap (const std::string & c_rstrMapName)
{
	WORD map[HEIGHTMAP_RAW_YSIZE * HEIGHTMAP_RAW_XSIZE];
	WORD * pmap;
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\height.raw", c_rstrMapName.c_str(), ulID);

	int x, y;
	pmap = map;
	for (y = 0; y < HEIGHTMAP_RAW_YSIZE; y++)
		for (x = 0; x < HEIGHTMAP_RAW_XSIZE; x++)
		{
			*pmap++ = 0x7fff;
		}
	FILE* fp;
	fp = fopen (szFileName, "wb");
	fwrite (map, sizeof (WORD), HEIGHTMAP_RAW_YSIZE * HEIGHTMAP_RAW_XSIZE, fp);
	fclose (fp);
	return true;
}

bool CTerrainAccessor::SaveHeightMap (const std::string & c_rstrMapName)
{
	//char szFileName[256];
	char szRawFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);

	FILE * fp;
	sprintf (szRawFileName, "%s\\%06u\\height.raw", c_rstrMapName.c_str(), ulID);
	fp = fopen (szRawFileName, "wb");
	fwrite (m_awRawHeightMap, sizeof (WORD), HEIGHTMAP_RAW_XSIZE * HEIGHTMAP_RAW_YSIZE, fp);
	fclose (fp);

	return true;
}

bool CTerrainAccessor::NewTileMap (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\tile.raw", c_rstrMapName.c_str(), ulID);

	FILE *fp = fopen (szFileName, "wb");				/* open the file */
	if (!fp)
	{
		return false;
	}

	int size = TILEMAP_RAW_XSIZE * TILEMAP_RAW_YSIZE * sizeof (BYTE);
	BYTE * byTileMap = new BYTE[size];
	memset (byTileMap, 0, size);
	fwrite (byTileMap, size, 1, fp);
	delete [] byTileMap;

	fclose (fp);
	return true;
}

bool CTerrainAccessor::RAW_SaveTileMap (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\tile.raw", c_rstrMapName.c_str(), ulID);

	FILE *fp = fopen (szFileName, "wb");

	if (!fp)
	{
		return false;
	}

	int size = TILEMAP_RAW_XSIZE * TILEMAP_RAW_YSIZE * sizeof (BYTE);	/* find size */
	fwrite (m_abyTileMap, size, 1, fp);			/* write size bytes of data from map ptr */

	fclose (fp);
	return true;
}

bool CTerrainAccessor::SaveAttrMap (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\attr.atr", c_rstrMapName.c_str(), ulID);

	FILE *fp = fopen (szFileName, "wb");				/* open the file */

	if (!fp)
	{
		return false;
	}

	const WORD mapver = 2634;
	fwrite (&mapver, sizeof (WORD), 1, fp);		/* write the magic number */

	const WORD wWidth = ATTRMAP_XSIZE;
	const WORD wHeight = ATTRMAP_YSIZE;
	fwrite (&wWidth, sizeof (WORD), 1, fp);	/* write dimensions */
	fwrite (&wHeight, sizeof (WORD), 1, fp);

	int size = wWidth * wHeight * sizeof (BYTE);	/* find size */
	fwrite (m_abyAttrMap, size, 1, fp);			/* write size bytes of data from map ptr */
	fclose (fp);
	return true;
}

bool CTerrainAccessor::NewAttrMap (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\attr.atr", c_rstrMapName.c_str(), ulID);

	FILE *fp = fopen (szFileName, "wb");				/* open the file */
	if (!fp)
	{
		return false;
	}

	const WORD mapver = 2634;
	fwrite (&mapver, sizeof (WORD), 1, fp);		/* write the magic number */

	const WORD wWidth = ATTRMAP_XSIZE;
	const WORD wHeight = ATTRMAP_YSIZE;
	fwrite (&wWidth, sizeof (WORD), 1, fp);	/* write dimensions */
	fwrite (&wHeight, sizeof (WORD), 1, fp);

	int size = wWidth * wHeight * sizeof (BYTE);	/* find size */
	BYTE * pbyAttrMap = new BYTE[size];			/* write size bytes of data from map ptr */
	memset (pbyAttrMap, 0, size);
	fwrite (pbyAttrMap, size, 1, fp);

	fclose (fp);
	return true;
}

void CTerrainAccessor::RecalculateWaterMap()
{
	BYTE byNumWaterFirst, byNumWaterSecond;
	WORD wWidth, wHeight;
	// Phase 1 : 같은 높이 물끼리 번호 통일한다.
	for (byNumWaterFirst = 0; byNumWaterFirst < m_byNumWater - 1; ++byNumWaterFirst)
	{
		if (-1 == m_lWaterHeight[byNumWaterFirst])
		{
			continue;
		}
		for (byNumWaterSecond = byNumWaterFirst + 1; byNumWaterSecond < m_byNumWater; ++byNumWaterSecond)
		{
			if (-1 == m_lWaterHeight[byNumWaterSecond])
			{
				continue;
			}
			if (m_lWaterHeight[byNumWaterSecond] == m_lWaterHeight[byNumWaterFirst])
			{
				for (wWidth = 0; wWidth < WATERMAP_YSIZE; ++wWidth)
				{
					for (wHeight = 0; wHeight < WATERMAP_XSIZE; ++wHeight)
					{
						if (byNumWaterSecond == m_abyWaterMap[wHeight * WATERMAP_YSIZE + wWidth])
						{
							m_abyWaterMap[wHeight * WATERMAP_XSIZE + wWidth] = byNumWaterFirst;
						}
					}
				}
				m_lWaterHeight[byNumWaterSecond] = -1;
			}
		}
	}

	// Phase 2 : 각 번호의 물 개수를 센다.
	DWORD dwNumWater[MAX_WATER_NUM];
	memset (dwNumWater, 0, sizeof (dwNumWater));

	for (wWidth = 0; wWidth < WATERMAP_YSIZE; ++wWidth)
	{
		for (wHeight = 0; wHeight < WATERMAP_XSIZE; ++wHeight)
		{
			BYTE byNumWater = m_abyWaterMap[wHeight * WATERMAP_XSIZE + wWidth];
			if (0xFF != byNumWater)
			{
				++dwNumWater[byNumWater];
			}
		}
	}

	// Phase 3 : 번호를 앞으로 밀어 붙이고 물개수 조정한다.
	BYTE byNumWaterAfterRecalculate = 0;

	for (byNumWaterFirst = 0; byNumWaterFirst < MAX_WATER_NUM - 1; ++byNumWaterFirst)
	{
		if (0 == dwNumWater[byNumWaterFirst])
		{
			bool bWaterFound = false;
			for (byNumWaterSecond = byNumWaterFirst + 1; byNumWaterSecond < MAX_WATER_NUM; ++byNumWaterSecond)
			{
				if (0 != dwNumWater[byNumWaterSecond])
				{
					bWaterFound = true;
					break;
				}
				else
				{
					m_lWaterHeight[byNumWaterSecond] = -1;
				}
			}
			if (!bWaterFound)
			{
				m_lWaterHeight[byNumWaterFirst] = -1;
				break;
			}
			for (WORD wWidth = 0; wWidth < WATERMAP_YSIZE; ++wWidth)
			{
				for (WORD wHeight = 0; wHeight < WATERMAP_XSIZE; ++wHeight)
				{
					if (byNumWaterSecond == m_abyWaterMap[wHeight * WATERMAP_XSIZE + wWidth])
					{
						m_abyWaterMap[wHeight * WATERMAP_XSIZE + wWidth] = byNumWaterFirst;
					}
				}
			}
			m_lWaterHeight[byNumWaterFirst] = m_lWaterHeight[byNumWaterSecond];
			m_lWaterHeight[byNumWaterSecond] = -1;
		}
		else
		{
			++byNumWaterAfterRecalculate;
		}
	}

	m_byNumWater = byNumWaterAfterRecalculate;
}

bool CTerrainAccessor::SaveWaterMap (const std::string & c_rstrMapName)
{
	RecalculateWaterMap();
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\water.wtr", c_rstrMapName.c_str(), ulID);

	FILE *fp;
	int size;

	fp = fopen (szFileName, "wb");

	if (!fp)
	{
		return false;
	}

	const WORD mapver = 5426;
	fwrite (&mapver, sizeof (WORD), 1, fp);

	WORD wSizeX = WATERMAP_XSIZE, wSizeY = WATERMAP_YSIZE;
	fwrite (&wSizeX, sizeof (WORD), 1, fp);
	fwrite (&wSizeY, sizeof (WORD), 1, fp);
	fwrite (&m_byNumWater, sizeof (BYTE), 1, fp);

	size = WATERMAP_XSIZE * WATERMAP_YSIZE * sizeof (BYTE);
	fwrite (m_abyWaterMap, size, 1, fp);

	if (m_byNumWater > 0)
	{
		size = m_byNumWater * sizeof (long);
		fwrite (m_lWaterHeight, size, 1, fp);
	}

	fclose (fp);
	return true;
}

bool CTerrainAccessor::SetWaterHeightAll (long lHeight)
{
	bool bChanged = false;
	for (int i = 0; i <= MAX_WATER_NUM; ++i)
	{
		if (m_lWaterHeight[i] == -1)
			continue;
		m_lWaterHeight[i] = lHeight;
		bChanged = true;
	}

	if (!bChanged)
		return false;

	RecalculateWaterMap();
	const int iPatchCount = PATCH_XCOUNT * PATCH_YCOUNT;
	for (int i = 0; i < iPatchCount; ++i)
		m_TerrainPatchList[i].NeedUpdate (true);
	return true;
}

static HFILE gs_fileout = NULL;

void WriteDTXnFile (DWORD count, void* buffer)
{
	if (!gs_fileout)
	{
		TraceError ("WriteDTXnFile: no file handle");
		return;
	}

	_write (gs_fileout, buffer, count);
}

void ReadDTXnFile (DWORD count, void* buffer)
{
	return;
}

bool CTerrainAccessor::SaveTextureToImageFile (LPDIRECT3DTEXTURE9 pTexture, const char * c_szFileName, D3DXIMAGE_FILEFORMAT eFormat)
{
	if (!pTexture || !c_szFileName || !c_szFileName[0])
		return false;

	D3DSURFACE_DESC kDesc;
	if (FAILED (pTexture->GetLevelDesc (0, &kDesc)))
		return false;

	LPDIRECT3DSURFACE9 pSrc = NULL;
	if (FAILED (pTexture->GetSurfaceLevel (0, &pSrc)) || !pSrc)
		return false;

	LPDIRECT3DDEVICE9 pDevice = NULL;
	pTexture->GetDevice (&pDevice);
	if (!pDevice)
	{
		pSrc->Release();
		return false;
	}

	LPDIRECT3DSURFACE9 pSystem = NULL;
	HRESULT hr = pDevice->CreateOffscreenPlainSurface (kDesc.Width, kDesc.Height, kDesc.Format, D3DPOOL_SYSTEMMEM, &pSystem, NULL);
	if (FAILED (hr))
	{
		Tracef ("SaveShadowFromD3DTexture9: CreateOffscreenPlainSurface full failed (hr=0x%08X)\n", hr);
		pSrc->Release();
		pDevice->Release();
		return false;
	}

	hr = pDevice->GetRenderTargetData (pSrc, pSystem);
	if (FAILED (hr))
	{
		Tracef ("SaveShadowFromD3DTexture9: GetRenderTargetData failed (hr=0x%08X)\n", hr);
		LPDIRECT3DSURFACE9 pConverted = NULL;
		if (SUCCEEDED (pDevice->CreateOffscreenPlainSurface (kDesc.Width, kDesc.Height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pConverted, NULL)))
		{
			hr = D3DXLoadSurfaceFromSurface (pConverted, NULL, NULL, pSrc, NULL, NULL, D3DX_FILTER_NONE, 0);
			pSystem->Release();
			pSystem = pConverted;
		}
	}

	pSrc->Release();
	pDevice->Release();
	if (FAILED (hr) || !pSystem)
	{
		if (pSystem)
			pSystem->Release();
		return false;
	}

	hr = D3DXSaveSurfaceToFile (c_szFileName, eFormat, pSystem, NULL, NULL);
	pSystem->Release();
	if (FAILED (hr))
	{
		Tracef ("SaveMiniMapFromD3DTexture9: D3DXSaveSurfaceToFile DDS failed (hr=0x%08X)\n", hr);
		return false;
	}
	return true;
}

bool CTerrainAccessor::SaveShadowFromD3DTexture9 (const std::string & c_rstrMapName, LPDIRECT3DTEXTURE9 lpShadowTexture)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);

	// 그림자 관련 파일들을 시작
	sprintf (szFileName, "%s\\%06u\\shadowmap.tga", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);

	sprintf (szFileName, "%s\\%06u\\shadowmap.raw", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);

	sprintf (szFileName, "%s\\%06u\\shadowmap.bmp", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);

	// BMP로 저장
	sprintf (szFileName, "%s\\%06u\\shadowmap.raw", c_rstrMapName.c_str(), ulID);
	{
		D3DSURFACE_DESC kDesc;
		LPDIRECT3DSURFACE9 pSrc = NULL;
		LPDIRECT3DDEVICE9 pDevice = NULL;
		LPDIRECT3DSURFACE9 pSystem = NULL;
		bool bWrote = false;
		if (lpShadowTexture &&
			SUCCEEDED (lpShadowTexture->GetLevelDesc (0, &kDesc)) &&
			SUCCEEDED (lpShadowTexture->GetSurfaceLevel (0, &pSrc)) && pSrc &&
			SUCCEEDED (lpShadowTexture->GetDevice (&pDevice)) && pDevice &&
			SUCCEEDED (pDevice->CreateOffscreenPlainSurface (kDesc.Width, kDesc.Height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pSystem, NULL)) &&
			pSystem &&
			SUCCEEDED (D3DXLoadSurfaceFromSurface (pSystem, NULL, NULL, pSrc, NULL, NULL, D3DX_FILTER_POINT, 0)))
		{
			D3DLOCKED_RECT kLock;
			if (SUCCEEDED (pSystem->LockRect (&kLock, NULL, D3DLOCK_READONLY)) && kLock.pBits)
			{
				FILE * fpRaw = fopen (szFileName, "wb");
				if (fpRaw)
				{
					const int iDst = 256;
					for (int y = 0; y < iDst; ++y)
					{
						const int sy = (kDesc.Height > 1) ? (y * (int) kDesc.Height / iDst) : 0;
						const DWORD * pRow = (const DWORD*) ((const BYTE*) kLock.pBits + sy * kLock.Pitch);
						for (int x = 0; x < iDst; ++x)
						{
							const int sx = (kDesc.Width > 1) ? (x * (int) kDesc.Width / iDst) : 0;
							const DWORD dwColor = pRow[sx];
							const BYTE b = (BYTE) (dwColor & 0xff);
							const BYTE g = (BYTE) ((dwColor >> 8) & 0xff);
							const BYTE r = (BYTE) ((dwColor >> 16) & 0xff);
							const WORD wColor = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
							fwrite (&wColor, sizeof (WORD), 1, fpRaw);
						}
					}
					fclose (fpRaw);
					bWrote = true;
				}
				pSystem->UnlockRect();
			}
		}
		if (pSystem)
			pSystem->Release();
		if (pSrc)
			pSrc->Release();
		if (pDevice)
			pDevice->Release();
		if (bWrote)
			return true;
	}

	sprintf (szFileName, "%s\\%06u\\shadowmap.bmp", c_rstrMapName.c_str(), ulID);
	D3DXSaveTextureToFile (szFileName, D3DXIFF_BMP, lpShadowTexture, NULL);

	{
		LPDIRECT3DDEVICE9 pDevice = NULL;
		LPDIRECT3DSURFACE9 pScaled = NULL;
		if (lpShadowTexture && SUCCEEDED (lpShadowTexture->GetDevice (&pDevice)) && pDevice &&
			ImageCreateSurface (pDevice, 256, 256, &pScaled) &&
			SUCCEEDED (D3DXLoadSurfaceFromFile (pScaled, NULL, NULL, szFileName, NULL, D3DX_FILTER_TRIANGLE, 0, NULL)))
		{
			D3DLOCKED_RECT kLock;
			if (SUCCEEDED (pScaled->LockRect (&kLock, NULL, D3DLOCK_READONLY)) && kLock.pBits)
			{
#ifdef SHADOWMAP_TO_TGA
				sprintf (szFileName, "%s\\%06u\\shadowmap.tga", c_rstrMapName.c_str(), ulID);
#else
				sprintf (szFileName, "%s\\%06u\\shadowmap.raw", c_rstrMapName.c_str(), ulID);
#endif
				FILE * fp = fopen (szFileName, "wb");
				if (fp)
				{
#ifdef SHADOWMAP_TO_TGA
					TGA_HEADER header;
					memset (&header, 0, sizeof (TGA_HEADER));
					header.imgType = 2;
					header.width = 256;
					header.height = 256;
					header.colorBits = 16;
					header.desc = IMAGEDESC_TOPLEFT;
					fwrite (&header, sizeof (TGA_HEADER), 1, fp);
#endif
					for (int h = 0; h < 256; ++h)
					{
						const DWORD * pRow = (const DWORD *) ((const BYTE *) kLock.pBits + h * kLock.Pitch);
						for (int w = 0; w < 256; ++w)
						{
							const DWORD dwColor = pRow[w];
							const BYTE b = (BYTE) (dwColor & 0xff);
							const BYTE g = (BYTE) ((dwColor >> 8) & 0xff);
							const BYTE r = (BYTE) ((dwColor >> 16) & 0xff);
#ifdef SHADOWMAP_TO_TGA
							WORD wColor = ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3);
#else
							WORD wColor = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
#endif
							fwrite (&wColor, sizeof (WORD), 1, fp);
						}
					}
					fclose (fp);
				}
				pScaled->UnlockRect();
			}
		}
		if (pScaled)
			pScaled->Release();
		if (pDevice)
			pDevice->Release();
	}

	// BMP는 임시 파일이므로 지운다.
	sprintf (szFileName, "%s\\%06u\\shadowmap.bmp", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);

	return true;
}

bool CTerrainAccessor::SaveMiniMapFromD3DTexture9 (const std::string & c_rstrMapName, LPDIRECT3DTEXTURE9 lpMiniMapTexture)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);

	// 그림자 관련 파일들을 시작
	sprintf (szFileName, "%s\\%06u\\minimap.dds", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);
	if (SaveTextureToImageFile (lpMiniMapTexture, szFileName, D3DXIFF_DDS))
		return true;

	sprintf (szFileName, "%s\\%06u\\minimap.bmp", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);
	D3DXSaveTextureToFile (szFileName, D3DXIFF_BMP, lpMiniMapTexture, NULL);

	{
		char szDDSFileName[MAX_PATH + 1];
		_snprintf (szDDSFileName, MAX_PATH, "%s\\%06u\\minimap.dds", c_rstrMapName.c_str(), ulID);

		DeleteFile (szDDSFileName);
		if (CWorldEditorConfig::Instance().NoMinimapRawAlpha())
		{
			LPDIRECT3DDEVICE9 pDevice = NULL;
			LPDIRECT3DTEXTURE9 pOpaque = NULL;
			if (SUCCEEDED (lpMiniMapTexture->GetDevice (&pDevice)) && pDevice)
			{
				D3DSURFACE_DESC kDesc;
				if (SUCCEEDED (lpMiniMapTexture->GetLevelDesc (0, &kDesc)) &&
					SUCCEEDED (D3DXCreateTexture (pDevice, kDesc.Width, kDesc.Height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &pOpaque)) &&
					pOpaque)
				{
					LPDIRECT3DSURFACE9 pSrc = NULL;
					LPDIRECT3DSURFACE9 pDst = NULL;
					lpMiniMapTexture->GetSurfaceLevel (0, &pSrc);
					pOpaque->GetSurfaceLevel (0, &pDst);
					if (pSrc && pDst)
					{
						D3DXLoadSurfaceFromSurface (pDst, NULL, NULL, pSrc, NULL, NULL, D3DX_FILTER_NONE, 0);
					}
					if (pSrc)
					{
						pSrc->Release();
					}
					if (pDst)
					{
						pDst->Release();
					}
					D3DXSaveTextureToFile (szDDSFileName, D3DXIFF_DDS, pOpaque, NULL);
					pOpaque->Release();
				}
				else
				{
					D3DXSaveTextureToFile (szDDSFileName, D3DXIFF_DDS, lpMiniMapTexture, NULL);
				}
				pDevice->Release();
			}
			else
			{
				D3DXSaveTextureToFile (szDDSFileName, D3DXIFF_DDS, lpMiniMapTexture, NULL);
			}
		}
		else
		{
			D3DXSaveTextureToFile (szDDSFileName, D3DXIFF_DDS, lpMiniMapTexture, NULL);
		}
	}

	// BMP는 임시 파일이므로 지운다.
	sprintf (szFileName, "%s\\%06u\\minimap.bmp", c_rstrMapName.c_str(), ulID);
	DeleteFile (szFileName);

	return true;
}

bool CTerrainAccessor::ReloadShadowTexture (const std::string & c_rstrMapName)
{
	char szFileName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);
	sprintf (szFileName, "%s\\%06u\\shadowmap.dds", c_rstrMapName.c_str(), ulID);

	CGraphicImage * pImage = (CGraphicImage*) CResourceManager::Instance().GetResourcePointer (szFileName);
	m_ShadowGraphicImageInstance.ReloadImagePointer (pImage);

	if (!m_ShadowGraphicImageInstance.GetTexturePointer()->IsEmpty())
	{
		m_lpShadowTexture = m_ShadowGraphicImageInstance.GetTexturePointer()->GetD3DTexture();
	}
	else
	{
		m_lpShadowTexture = NULL;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////////

bool CTerrainAccessor::RAW_LoadAndSaveTileMap (const char* rawtilename, const std::string & c_rstrMapName, const std::vector<BYTE>& c_rVectorBaseTexture)
{
	if (!RAW_LoadTileMap (rawtilename))
	{
		LogBoxf ("[ERROR] RAW_LoadAndSaveTileMap: Failed to load TileMap. Coordinates: [%d, %d].", m_wX, m_wY);
		return false;
	}

	BYTE byNumTexture = c_rVectorBaseTexture.size();
	for (int ix = 0; ix < TILEMAP_YSIZE; ++ix)
		for (int iy = 0; iy < TILEMAP_XSIZE; ++iy)
		{
			m_abyTileMap[iy * TILEMAP_XSIZE + ix] = c_rVectorBaseTexture[random_range (0, byNumTexture - 1)];
		}

	if (!RAW_SaveTileMap (c_rstrMapName))
	{
		LogBoxf ("[ERROR] RAW_LoadAndSaveTileMap: Failed to save TileMap. Coordinates: [%d, %d].", m_wX, m_wY);
		return false;
	}

	return true;
}
// Utility
//////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////
// Attr

void CTerrainAccessor::RAW_DeallocateAttrSplats()
{
	TTerainSplat & rSplat = m_RAWAttrSplatPatch.Splats[0];
	if (m_lpAttrTexture)
	{
		ULONG ulRef;
		do
		{
			ulRef = m_lpAttrTexture->Release();
		}
		while (ulRef > 0);
	}
	rSplat.pd3dTexture = m_lpAttrTexture = NULL;
}

void CTerrainAccessor::RAW_AllocateAttrSplats()
{
	RAW_DeallocateAttrSplats();
	m_RAWAttrSplatPatch.m_bNeedsUpdate = true;
	m_RAWAttrSplatPatch.Splats[0].NeedsUpdate = true;
	RAW_GenerateAttrSplat();
}

void CTerrainAccessor::RAW_ResetAttrSplat()
{
	m_RAWAttrSplatPatch.m_bNeedsUpdate = true;
	m_RAWAttrSplatPatch.Splats[0].NeedsUpdate = true;
	RAW_GenerateAttrSplat();
}

void CTerrainAccessor::RAW_UpdateAttrSplat()
{
	RAW_GenerateAttrSplat();
}

static DWORD GetAttrColor (BYTE byAttrFlags)
{
	if (!byAttrFlags)
		return 0;
	if (!CWorldEditorConfig::Instance().EnableMapAttrColored())
		return 0x60FFFFFF;

	int iBlue = (byAttrFlags & 1) ? 0x3C : 0;
	int iGreen = iBlue;
	int iRed = (byAttrFlags & 1) ? 0xC8 : 0;

	if (byAttrFlags & 2)
	{
		iRed += 60;
		iGreen = iBlue + 80;
		iBlue += 220;
	}
	if (byAttrFlags & 4)
	{
		iRed += 60;
		iGreen += 200;
		iBlue += 60;
	}
	if (byAttrFlags & 8)
	{
		iRed += 200;
		iGreen += 200;
		iBlue += 40;
	}
	if (byAttrFlags & 0x10)
	{
		iRed += 200;
		iGreen += 60;
		iBlue += 200;
	}
	if (byAttrFlags & 0x20)
	{
		iRed += 60;
		iGreen += 200;
		iBlue += 200;
	}
	if (byAttrFlags & 0x40)
	{
		iRed += 220;
		iGreen += 150;
		iBlue += 40;
	}
	if (byAttrFlags & 0x80)
	{
		iRed += 150;
		iGreen += 100;
		iBlue += 220;
	}

	if (iRed > 255)
		iRed = 255;
	if (iGreen > 255)
		iGreen = 255;
	if (iBlue > 255)
		iBlue = 255;
	return (0x60u << 24) | ((DWORD) iRed << 16) | ((DWORD) iGreen << 8) | (DWORD) iBlue;
}

void CTerrainAccessor::RAW_GenerateAttrSplat()
{
	if (!m_RAWAttrSplatPatch.m_bNeedsUpdate)
	{
		return;
	}

	m_RAWAttrSplatPatch.m_bNeedsUpdate = false;

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	BYTE bySelectedAttrFlag = pMapManagerAccessor->GetSelectedAttrFlag();

	TTerainSplat & rAttrSplat = m_RAWAttrSplatPatch.Splats[0];
	if (rAttrSplat.NeedsUpdate)
	{
		rAttrSplat.NeedsUpdate = 0;

		// make alpha texture
		if (m_lpAttrTexture)
		{
			ULONG ulRef;
			do
			{
				ulRef = m_lpAttrTexture->Release();
			}
			while (ulRef > 0);
		}
		rAttrSplat.pd3dTexture = m_lpAttrTexture = NULL;

		D3DLOCKED_RECT  d3dlr;

		HRESULT hr = ms_lpd3dDevice->CreateTexture (ATTRMAP_XSIZE, ATTRMAP_YSIZE, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_lpAttrTexture, nullptr);
		if (FAILED (hr) || !m_lpAttrTexture)
		{
			m_RAWAttrSplatPatch.m_bNeedsUpdate = true;
			rAttrSplat.NeedsUpdate = 1;
			return;
		}
		hr = m_lpAttrTexture->LockRect (0, &d3dlr, 0, 0);
		if (FAILED (hr) || !d3dlr.pBits)
		{
			m_lpAttrTexture->Release();
			m_lpAttrTexture = NULL;
			m_RAWAttrSplatPatch.m_bNeedsUpdate = true;
			rAttrSplat.NeedsUpdate = 1;
			return;
		}
		for (long y = 0; y < ATTRMAP_YSIZE; ++y)
		{
			DWORD * pRow = (DWORD*) ((BYTE*) d3dlr.pBits + y * d3dlr.Pitch);
			for (long x = 0; x < ATTRMAP_XSIZE; ++x)
			{
				const BYTE byAttr = m_abyAttrMap[y * ATTRMAP_XSIZE + x];
				pRow[x] = GetAttrColor (bySelectedAttrFlag & byAttr);
			}
		}
		m_lpAttrTexture->UnlockRect (0);
		rAttrSplat.pd3dTexture = m_lpAttrTexture;
	}
}

void CTerrainAccessor::RAW_NotifyAttrModified()
{
	m_RAWAttrSplatPatch.m_bNeedsUpdate = true;
	m_RAWAttrSplatPatch.Splats[0].NeedsUpdate = true;
}

bool CTerrainAccessor::RAW_LoadAndSaveDefaultAttrMap (const std::string & c_rstrMapName)
{
	char szAttrMapName[256];
	DWORD ulID = (DWORD) (m_wX) * 1000L + (DWORD) (m_wY);

	sprintf (szAttrMapName, "%s\\%06u\\attr.atr", c_rstrMapName.c_str(), ulID);

	LoadAttrMap (szAttrMapName);

	if (!CWorldEditorConfig::Instance().AttrSliderRemoval())
	{
		for (DWORD dwY = 0; dwY < ATTRMAP_YSIZE; ++dwY)
		{
			for (DWORD dwX = 0; dwX < ATTRMAP_XSIZE; ++dwX)
			{
				m_abyAttrMap[dwY * ATTRMAP_XSIZE + dwX] &= ~0xF0;
			}
		}
	}

	SaveAttrMap (c_rstrMapName);
	return true;
}
// Attr
//////////////////////////////////////////////////////////////////////////

void CTerrainAccessor::RecalculateTile (long lX, long lY, BYTE byNewTileNum)
{
	if (lX < 0 || lY < 0 || lX >= TILEMAP_RAW_XSIZE || lY >= TILEMAP_RAW_YSIZE)
	{
		return;
	}

	DWORD dwTileOffset = lY * TILEMAP_RAW_XSIZE + lX;
	BYTE byOrigTilelNum = m_abyTileMap[dwTileOffset];
	m_abyTileMap[dwTileOffset] = byNewTileNum;

	m_TerrainSplatPatch.m_bNeedsUpdate = true;

	if (m_TerrainSplatPatch.TileCount[byOrigTilelNum] > 0)
	{
		--m_TerrainSplatPatch.TileCount[byOrigTilelNum];
	}

	++m_TerrainSplatPatch.TileCount[byNewTileNum];

	for (int inum = min (byOrigTilelNum, byNewTileNum); inum <= max (byOrigTilelNum, byNewTileNum); ++inum)
	{
		m_TerrainSplatPatch.Splats[inum].NeedsUpdate = 1;
	}

	long lPatchIndexX = min (max ((lX - 1) / PATCH_TILE_XSIZE, 0), PATCH_XCOUNT - 1);
	long lPatchIndexY = min (max ((lY - 1) / PATCH_TILE_YSIZE, 0), PATCH_YCOUNT - 1);
	long lPatchNum = lPatchIndexY * PATCH_XCOUNT + lPatchIndexX;

	if (m_TerrainSplatPatch.PatchTileCount[lPatchNum][byOrigTilelNum] > 0)
	{
		--m_TerrainSplatPatch.PatchTileCount[lPatchNum][byOrigTilelNum];
	}

	++m_TerrainSplatPatch.PatchTileCount[lPatchNum][byNewTileNum];

	if (0 == lY % PATCH_TILE_YSIZE && 0 != lY && (TILEMAP_RAW_YSIZE - 2) != lY)
	{
		++m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + lPatchIndexX][byNewTileNum];
		--m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + lPatchIndexX][byOrigTilelNum];
		if (0 == lX % PATCH_TILE_XSIZE && 0 != lX && (TILEMAP_RAW_YSIZE - 2) != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byOrigTilelNum];
			++m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byOrigTilelNum];
		}
		else if (1 == lX % PATCH_TILE_XSIZE && (TILEMAP_RAW_XSIZE - 1) != lX && 1 != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byOrigTilelNum];
			++m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[min (PATCH_YCOUNT - 1, lPatchIndexY + 1) * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byOrigTilelNum];
		}
	}
	else if (1 == lY % PATCH_TILE_YSIZE && (TILEMAP_RAW_YSIZE - 1) != lY && 1 != lY)
	{
		++m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + lPatchIndexX][byNewTileNum];
		--m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + lPatchIndexX][byOrigTilelNum];
		if (0 == lX % PATCH_TILE_XSIZE && 0 != lX && (TILEMAP_RAW_YSIZE - 2) != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byOrigTilelNum];
			++m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byOrigTilelNum];
		}
		else if (1 == lX % PATCH_TILE_XSIZE && (TILEMAP_RAW_XSIZE - 1) != lX && 1 != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byOrigTilelNum];
			++m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[max (0, lPatchIndexY - 1) * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byOrigTilelNum];
		}
	}
	else
	{
		if (0 == lX % PATCH_TILE_XSIZE && 0 != lX && (TILEMAP_RAW_YSIZE - 2) != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + min (PATCH_XCOUNT - 1, lPatchIndexX + 1)][byOrigTilelNum];
		}
		else if (1 == lX % PATCH_TILE_XSIZE && (TILEMAP_RAW_XSIZE - 1) != lX && 1 != lX)
		{
			++m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byNewTileNum];
			--m_TerrainSplatPatch.PatchTileCount[lPatchIndexY * PATCH_XCOUNT + max (0, lPatchIndexX - 1)][byOrigTilelNum];
		}
	}
}

void CTerrainAccessor::Clear()
{
	memset (&m_abyAttrMap, 0, sizeof (ATTRMAP_YSIZE * ATTRMAP_XSIZE));
	memset (&m_RAWAttrSplatPatch, 0, sizeof (m_RAWAttrSplatPatch));
	CTerrain::Clear();
}

void CTerrainAccessor::TerrainPutHeightmap (long x, long y, WORD val, bool bRecursive)
{
	int iPos = (y + 1) * HEIGHTMAP_RAW_XSIZE + (x + 1);
	if (iPos >= 0)
		if (iPos < HEIGHTMAP_RAW_YSIZE * HEIGHTMAP_RAW_XSIZE)
		{
			m_awRawHeightMap[iPos] = val;
		}

	if (x >= 0 && y >= 0 && x < NORMALMAP_XSIZE && y < NORMALMAP_YSIZE)
	{
		CalculateNormal (x, y);
	}
	long x2 = x - 1;
	long y2 = y;
	if (x2 >= 0 && y2 >= 0 && x2 < NORMALMAP_XSIZE && y2 < NORMALMAP_YSIZE)
	{
		CalculateNormal (x2, y2);
	}
	x2 = x + 1;
	y2 = y;
	if (x2 >= 0 && y2 >= 0 && x2 < NORMALMAP_XSIZE && y2 < NORMALMAP_YSIZE)
	{
		CalculateNormal (x2, y2);
	}
	x2 = x;
	y2 = y - 1;
	if (x2 >= 0 && y2 >= 0 && x2 < NORMALMAP_XSIZE && y2 < NORMALMAP_YSIZE)
	{
		CalculateNormal (x2, y2);
	}
	x2 = x;
	y2 = y + 1;
	if (x2 >= 0 && y2 >= 0 && x2 < NORMALMAP_XSIZE && y2 < NORMALMAP_YSIZE)
	{
		CalculateNormal (x2, y2);
	}

	BYTE byPatchNumX, byPatchNumY;
	byPatchNumX = max (x, 0) / PATCH_XSIZE;
	byPatchNumY = max (y, 0) / PATCH_YSIZE;
	int iPatchPos = byPatchNumY * PATCH_XCOUNT + byPatchNumX;
	if (iPatchPos >= 0)
		if (iPatchPos < PATCH_XCOUNT * PATCH_YCOUNT)
		{
			m_TerrainPatchList[iPatchPos].NeedUpdate (true);
		}
	if (y % PATCH_YSIZE == 0)
	{
		if (x % PATCH_YSIZE == 0)
		{
			int iPatchPos = (byPatchNumY - 1) * PATCH_XCOUNT + (byPatchNumX - 1);
			if (iPatchPos >= 0)
				if (iPatchPos < PATCH_XCOUNT * PATCH_YCOUNT)
				{
					m_TerrainPatchList[iPatchPos].NeedUpdate (true);
				}
		}
		else
		{
			int iPatchPos = (byPatchNumY - 1) * PATCH_XCOUNT + byPatchNumX;
			if (iPatchPos >= 0)
				if (iPatchPos < PATCH_XCOUNT * PATCH_YCOUNT)
				{
					m_TerrainPatchList[iPatchPos].NeedUpdate (true);
				}
		}
	}
	else if (x % PATCH_YSIZE == 0)
	{
		int iPatchPos = byPatchNumY * PATCH_XCOUNT + (byPatchNumX - 1);
		if (iPatchPos >= 0)
			if (iPatchPos < PATCH_XCOUNT * PATCH_YCOUNT)
			{
				m_TerrainPatchList[iPatchPos].NeedUpdate (true);
			}
	}

	if (!bRecursive)
	{
		return;
	}

	bool bWrongPut = false;
	int i, j;

	BYTE byTerrainNum;
	if (!m_pOwnerOutdoorMap->GetTerrainNumFromCoord (m_wX, m_wY, &byTerrainNum))
	{
		Tracef ("CTerrainAccessor::TerrainPutHeightmap : Can't Get TerrainNum from Coord %d, %d", m_wX, m_wY);
		byTerrainNum = 4;
	}

	if ((x >= 0 && x < HEIGHTMAP_XSIZE && y >= 0 && y < HEIGHTMAP_YSIZE) && ((x <= 1 || x >= HEIGHTMAP_XSIZE - 2) || (y <= 1 || y >= HEIGHTMAP_YSIZE - 2)))
	{
		for (i = -1; i <= 1; i++)
		{
			for (j = -1; j <= 1; j++)
			{
				if (i == j && i == 0)
				{
					continue;
				}
				else
				{
					int nx, ny;
					nx = x - j * YSIZE;
					ny = y - i * XSIZE;
					if ((nx <= 0 || ny <= 0 || nx >= HEIGHTMAP_RAW_XSIZE - 3 || ny >= HEIGHTMAP_RAW_YSIZE - 3) &&
						nx >= -1 && nx < HEIGHTMAP_RAW_XSIZE - 1 && ny >= -1 && ny < HEIGHTMAP_RAW_YSIZE - 1)
					{
						CTerrain* pTerrain;
						if (!m_pOwnerOutdoorMap->GetTerrainPointer (byTerrainNum + i * 3 + j, &pTerrain))
						{
							bWrongPut = true;
						}
						else
						{
							((CTerrainAccessor*)pTerrain)->TerrainPutHeightmap (nx, ny, val, false);
						}
					}
				}
			}
		}
	}
	if (bWrongPut)
	{
		Tracef ("It may affect nearby maps and cause the height value to be generated incorrectly. TerrainNum(%d), x(%d), y(%d)\n", byTerrainNum, x, y);
	}
}

CTerrainAccessor::CTerrainAccessor() : m_lpAttrTexture (NULL)
{
	m_isDestroied = FALSE;
}

CTerrainAccessor::~CTerrainAccessor()
{
	assert (!m_isDestroied);
	RAW_DeallocateAttrSplats();
	Clear();
	m_isDestroied = TRUE;
}

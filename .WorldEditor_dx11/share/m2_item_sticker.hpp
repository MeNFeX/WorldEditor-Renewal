#ifndef SHARE_M2_ITEM_STICKER_HPP
#define SHARE_M2_ITEM_STICKER_HPP

#pragma pack(push, 1)

typedef struct SItemStickerData
{
	DWORD dwStickerVnum;
	BYTE  bTargetType;
	WORD  wProfileKey;
	DWORD dwSurfaceId;
	DWORD dwFlags;
	WORD  wU;
	WORD  wV;
	WORD  wScale;
	WORD  wRotation;

	void Clear()
	{
		dwStickerVnum = 0;
		bTargetType = 0;
		wProfileKey = 0;
		dwSurfaceId = 0;
		dwFlags = 0;
		wU = 32768;
		wV = 32768;
		wScale = 10000;
		wRotation = 0;
	}

	bool HasSticker() const
	{
		return dwStickerVnum != 0;
	}
} TItemStickerData;

#pragma pack(pop)

enum EStickerTargetType
{
	STICKER_TARGET_COSTUME_BODY = 1,
	STICKER_TARGET_COSTUME_HAIR = 2,
	STICKER_TARGET_COSTUME_WEAPON = 3,
};

enum EItemStickerPacketSubHeader
{
	ITEM_STICKER_SUBHEADER_CG_APPLY = 0,
	ITEM_STICKER_SUBHEADER_CG_SCALE_LIMITS = 1,
	ITEM_STICKER_SUBHEADER_GC_SCALE_LIMITS = 0,
};

enum EItemStickerConstants
{
	STICKER_WORD_MAX = 65535,
	STICKER_DEFAULT_POS = 32768,
	STICKER_DEFAULT_SCALE = 10000,
	STICKER_MIN_SCALE = 5000,
	STICKER_MAX_SCALE = 20000,
	STICKER_VNUM_MIN = 92500,
	STICKER_VNUM_MAX = 92506,
	STICKER_REMOVER_VNUM = 92600,

	// Packed in dwFlags low bits for weapon stickers: 0 = legacy/default, 1..51 = 0.0..5.0 step 0.1
	STICKER_BIAS_UNITS_MASK = 0x3F,
	STICKER_BIAS_UNITS_MAX = 51,

	// Packed in dwFlags bits 6..11: 0 = legacy 0 deg, 1..61 = -30..+30 deg
	STICKER_PITCH_SHIFT = 6,
	STICKER_PITCH_UNITS_MASK = 0x3F,
	STICKER_PITCH_UNITS_MAX = 61,
	STICKER_PITCH_ZERO_UNIT = 31,

	// Render options (bits 12..15), independent of bias/pitch packing above.
	// SINGLE_TRI unset = multi-tri (default, backward compatible with old saves).
	STICKER_FLAG_SINGLE_TRI = 1 << 12,
	STICKER_FLAG_FLIP_U = 1 << 13,
	STICKER_FLAG_FLIP_V = 1 << 14,
	// Invert mesh winding so bias pushes out on the face clicked at placement.
	STICKER_FLAG_FLIP_N = 1 << 15,
};

inline float StickerDecodeSurfaceBias(DWORD dwFlags)
{
	const DWORD units = dwFlags & STICKER_BIAS_UNITS_MASK;
	if (units == 0 || units > STICKER_BIAS_UNITS_MAX)
		return 0.4f;
	return static_cast<float>(units - 1) * 0.1f;
}

inline DWORD StickerEncodeSurfaceBias(DWORD dwFlags, float fBias)
{
	if (fBias < 0.0f)
		fBias = 0.0f;
	if (fBias > 5.0f)
		fBias = 5.0f;
	DWORD units = static_cast<DWORD>(fBias * 10.0f + 0.5f) + 1;
	if (units < 1)
		units = 1;
	if (units > STICKER_BIAS_UNITS_MAX)
		units = STICKER_BIAS_UNITS_MAX;
	return (dwFlags & ~static_cast<DWORD>(STICKER_BIAS_UNITS_MASK)) | units;
}

inline float StickerDecodePitchDegrees(DWORD dwFlags)
{
	const DWORD units = (dwFlags >> STICKER_PITCH_SHIFT) & STICKER_PITCH_UNITS_MASK;
	if (units == 0 || units > STICKER_PITCH_UNITS_MAX)
		return 0.0f;
	return static_cast<float>(static_cast<int>(units) - STICKER_PITCH_ZERO_UNIT);
}

inline DWORD StickerEncodePitchDegrees(DWORD dwFlags, float fPitchDeg)
{
	if (fPitchDeg < -30.0f)
		fPitchDeg = -30.0f;
	if (fPitchDeg > 30.0f)
		fPitchDeg = 30.0f;
	DWORD units = static_cast<DWORD>(static_cast<int>(fPitchDeg + 0.5f * (fPitchDeg >= 0.0f ? 1.0f : -1.0f)) + STICKER_PITCH_ZERO_UNIT);
	if (units < 1)
		units = 1;
	if (units > STICKER_PITCH_UNITS_MAX)
		units = STICKER_PITCH_UNITS_MAX;
	return (dwFlags & ~(static_cast<DWORD>(STICKER_PITCH_UNITS_MASK) << STICKER_PITCH_SHIFT))
		| (units << STICKER_PITCH_SHIFT);
}

inline bool StickerUseMultiTriRender(DWORD dwFlags)
{
	return (dwFlags & STICKER_FLAG_SINGLE_TRI) == 0;
}

inline bool StickerFlipU(DWORD dwFlags)
{
	return (dwFlags & STICKER_FLAG_FLIP_U) != 0;
}

inline bool StickerFlipV(DWORD dwFlags)
{
	return (dwFlags & STICKER_FLAG_FLIP_V) != 0;
}

inline bool StickerFlipNormal(DWORD dwFlags)
{
	return (dwFlags & STICKER_FLAG_FLIP_N) != 0;
}

inline void StickerApplyTextureUV(DWORD dwFlags, float& u, float& v)
{
	if (StickerFlipU(dwFlags))
		u = 1.0f - u;
	if (StickerFlipV(dwFlags))
		v = 1.0f - v;
}

#endif

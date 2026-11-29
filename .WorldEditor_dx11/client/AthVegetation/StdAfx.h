#pragma once

// AthVegetation PCH — Ameria GR2 vegetation
#define WIN32_LEAN_AND_MEAN		// Exclude rarely-used stuff from Windows headers

#include <assert.h>
//#include <crtdbg.h>

#include <m2_services.hpp>
#include <m2_length.hpp>
#include <m2_itemlength.hpp>
#include <m2_tables.hpp>
#include <m2_constants.hpp>

#include "../UserInterface/Locale_inc.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include "../EterLib/GrpMathType.h"
#include "../EterLib/GrpMathFunc.h"
#include "../EterLib/GrpStateEnum.h"
#include "../EterLib/GrpLightType.h"

#include "AthTreeForestDX11.h"

// Armadillo nanomite protection (x86 only; empty on x64)
#ifndef NANOBEGIN
	#if defined(_M_X64) || defined(_M_ARM64)
		#define NANOBEGIN
		#define NANOEND
	#elif defined(__BORLANDC__)
		#define NANOBEGIN     __emit__ (0xEB,0x03,0xD6,0xD7,0x01)
		#define NANOEND       __emit__ (0xEB,0x03,0xD6,0xD7,0x00)
	#else
		#define NANOBEGIN     __asm _emit 0xEB __asm _emit 0x03 __asm _emit 0xD6 __asm _emit 0xD7 __asm _emit 0x01
		#define NANOEND       __asm _emit 0xEB __asm _emit 0x03 __asm _emit 0xD6 __asm _emit 0xD7 __asm _emit 0x00
	#endif
#endif

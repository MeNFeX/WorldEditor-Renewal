#pragma once

#pragma warning(disable:4786)	// character 255 �Ѿ�°� ����

#include <m2_services.hpp>
#include "../UserInterface/Locale_inc.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include "../EterLib/GrpMathType.h"
#include "../EterLib/GrpMathFunc.h"

//#include <crtdbg.h>
/* Link granny2_static.lib — no granny2.dll (see binary_source / BUILDING_GRANNY_STATIC). */
#ifndef BUILDING_GRANNY_STATIC
#define BUILDING_GRANNY_STATIC
#endif
#include <granny.h>

#include "../eterBase/Utils.h"
#include "../eterBase/Debug.h"
#include "../eterBase/Stl.h"

#include "Util.h"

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

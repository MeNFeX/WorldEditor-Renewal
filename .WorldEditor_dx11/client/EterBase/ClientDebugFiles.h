#pragma once

// Master switch for client-side diagnostic files (*.txt / debug *.png next to metin2client).
// 0 = OFF (normal play). Set to 1 only while actively debugging graphics/shaders/water.
//
// ALWAYS kept (not gated): syserr.txt, ErrorLog.txt
// Detailed render inventory (separate): ENABLE_RENDER_COST_LOG → logs/render_cost_log.txt
// pipeline_debug.txt gated by ENABLE_PIPELINE_DEBUG_FILE_LOG (Locale_inc.h Optimizari block).
// Files controlled (all OFF when 0):
//   gfx_preset_debug.txt, fog-debug.txt, water_debug.txt, specular_light_debug.txt,
//   shader_runtime_debug.txt, grass_debug.txt, d3d11.log, login_debug.txt,
//   model_pipeline_debug.txt, water_reflection_debug.txt, water_reflection_dump.png,
//   depth_shadow_debug.txt, athveg_debug.txt, shader_debug.txt, terrain_normal_debug.txt,
//   puddle_debug.txt, char_shadow_debug.txt, csm_debug.txt, dump_depth_*.png, shadow_map_dump.png
// Also gated: [GFX] / HUDDBG / FONTDBG TraceError spam, TERRAIN_NORMAL_DEBUG_LOG,
// CHAR_SHADOW_DEBUG_LOG, HTP_CHAR_SHADOW_DEBUG
// (puddle/rain/wind use local bool flags — already false in source)
#ifndef AMERIA_CLIENT_DEBUG_FILES
#define AMERIA_CLIENT_DEBUG_FILES 0
#endif

#if AMERIA_CLIENT_DEBUG_FILES
#	define AMERIA_DEBUG_FILES() 1
#else
#	define AMERIA_DEBUG_FILES() 0
#endif

// ASTC textures of the OpenGL ES 3.2 path (NG-GL4ES), Android only: the world's textures (gles::CreateTextureForMediaID)
// and the interface's images (Image::CreateTexture) go up as ASTC LDR, compressed by the app's astc-encoder
// (astcencsources/AstcTextures), kept in a RAM cache and on disk (AstcTextureCache). The OpenGL ES 2.0 path (legacy
// gl4es) uploads them uncompressed as before. Without RPG_ASTC (the desktop builds) every call does nothing.
//
// Transparency: the engine's textures have 1 bit alpha (RGBA 5551, the colour key 0xF81F), blended or alpha tested
// against 0. A texture with any transparent texel is compressed 4x4 with its alpha checked (astctex::EncodeCheckedAlpha,
// at most MAX_ALPHA_ERROR of 255 off); one whose alpha does not survive stays uncompressed. Opaque world textures take
// the launcher's block size, the interface is always 4x4.
#pragma once

#include <cstdint>

namespace GLAstc {

enum class Kind {
	World,		// walls, sprites, the sky: the launcher's block size when opaque
	Interface	// images looked at 1:1: 4x4
};

enum class PixelFormat {
	RGB565,		// GL_RGB, GL_UNSIGNED_SHORT_5_6_5: opaque
	RGBA5551	// GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1
};

#ifdef RPG_ASTC

// After the context is made (SDLGL::Initialize): whether the driver behind NG-GL4ES decodes ASTC
void Init(bool useGLES2_0);

// The texture bound to GL_TEXTURE_2D gets a width x height image of 16 bit texels as ASTC (one level). The texels
// outside validWidth x validHeight (the power of two padding the engine leaves uninitialised) are taken as the edge
// ones repeated. False: ASTC is off, or the alpha would not survive: the caller uploads the texels as before.
bool Upload(const uint16_t* texels, int width, int height, int validWidth, int validHeight, PixelFormat format,
	Kind kind);

// Whether Precache does anything: ASTC on and the cache on (the caller spares decoding the level's textures else)
bool PrecacheOn();

// Compressed into the cache only (RAM and disk; no GL): a level's textures while it loads, so that its first sight of
// a texture finds it compressed. Nothing when the cache is off.
void Precache(const uint16_t* texels, int width, int height, PixelFormat format, Kind kind);

// After a level's precache: the stats into the log, the encoder's contexts given back
void LevelLoaded();

#else

inline void Init(bool) {}
inline bool Upload(const uint16_t*, int, int, int, int, PixelFormat, Kind) { return false; }
inline bool PrecacheOn() { return false; }
inline void Precache(const uint16_t*, int, int, PixelFormat, Kind) {}
inline void LevelLoaded() {}

#endif

}  // namespace GLAstc

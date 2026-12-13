// ASTC textures of the OpenGL ES 3.2 path (GLAstc.h). Everything here runs on the game's thread, which has the GL
// context; the encoder's worker threads and the cache's writer thread have their own locks.
#ifdef RPG_ASTC

#include "GLAstc.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include <SDL_log.h>
#include <glad.h>

#include "AstcTextures.h"
#include "AstcTextureCache.h"

namespace {

// Bump when what an upload makes of the same texels changes in a way the encoder's revision does not tell: the
// conversion to 8 bits, the padding, the footprints chosen, the alpha check. Part of every texture's hash.
const uint32_t RPG_ASTC_VERSION = 1;

// The largest alpha error a texture with transparency may come out with (of 255): the engine blends its sprites (and
// alpha tests the interface against 0), so a transparent texel shows through by at most a sixteenth
const int MAX_ALPHA_ERROR = 16;

// The disk cache's limit: the game's own textures come to a few MB of ASTC per block size
const uint64_t DISK_CACHE_BYTES = 256ULL * 1024 * 1024;

// NG-GL4ES hands the driver's own string out for glGetString(name | 0x10000); its GL_VERSION is the desktop one it
// emulates
const GLenum GL4ES_DRIVER_STRING = 0x10000;

bool s_active = false;

// The launcher's setTextureCacheData (JNA, the java side's thread): the cache is started at its first use, here
std::atomic<bool> s_cacheEnabled{false};
std::mutex s_cacheDirMutex;
std::string s_cacheDir;

// the hashes of the textures whose alpha did not survive in this run: not compressed again
std::unordered_set<uint64_t> s_keptUncompressed;

// the game thread's buffers
std::vector<uint8_t> s_astc;
std::vector<uint8_t> s_rgba;

struct Stats {
	unsigned precached = 0, precacheFromDisk = 0, precacheInRam = 0;
	unsigned fromCache = 0, compressed = 0, retried = 0, uncompressed = 0;
} s_stats;

// 5 and 6 bit channels to 8 bits, rounded as GL's normalisation (c / 31 or c / 63) would be
struct Expand {
	uint8_t from5[32];
	uint8_t from6[64];
	Expand() {
		for (int i = 0; i < 32; i++) {
			from5[i] = static_cast<uint8_t>((i * 255 + 15) / 31);
		}
		for (int i = 0; i < 64; i++) {
			from6[i] = static_cast<uint8_t>((i * 255 + 31) / 63);
		}
	}
};
const Expand s_expand;

bool CacheOn() {
	if (!s_cacheEnabled.load(std::memory_order_acquire)) {
		return false;
	}
	static std::once_flag started;
	std::call_once(started, []() {
		std::string dir;
		{
			std::lock_guard<std::mutex> lock(s_cacheDirMutex);
			dir = s_cacheDir;
		}
		AstcTextureCache::Instance().Init(dir.c_str(), DISK_CACHE_BYTES);
	});
	return AstcTextureCache::Instance().Initialized();
}

uint64_t FnvMix(uint64_t hash, const void* data, size_t size) {
	const uint8_t* bytes = static_cast<const uint8_t*>(data);
	for (size_t i = 0; i < size; i++) {
		hash ^= bytes[i];
		hash *= 1099511628211ULL;
	}
	return hash;
}

// What a texture becomes: its footprint, format and hash, all from its 16 bit texels (the 8 bit ones are made only to
// be compressed: a texture in the cache is neither converted nor hashed at 4 bytes a texel)
struct Texture {
	const uint16_t* texels = nullptr;
	GLAstc::PixelFormat format = GLAstc::PixelFormat::RGBA5551;
	int width = 0;
	int height = 0;
	int validWidth = 0;
	int validHeight = 0;
	bool transparent = false;
	astctex::Footprint footprint;
	uint32_t glFormat = 0;
	size_t size = 0;
	uint64_t hash = 0;
};

Texture Prepare(const uint16_t* texels, int width, int height, int validWidth, int validHeight, GLAstc::PixelFormat format,
	GLAstc::Kind kind) {
	Texture t;
	t.texels = texels;
	t.format = format;
	t.width = width;
	t.height = height;
	t.validWidth = validWidth < 1 ? 1 : validWidth > width ? width : validWidth;
	t.validHeight = validHeight < 1 ? 1 : validHeight > height ? height : validHeight;

	// the valid texels only: the padding is their edge repeated (ExpandTexels), never what the buffer holds there
	uint64_t hash = 14695981039346656037ULL;
	bool transparent = false;
	for (int y = 0; y < t.validHeight; y++) {
		const uint16_t* row = texels + static_cast<size_t>(y) * width;
		if (format == GLAstc::PixelFormat::RGBA5551) {
			for (int x = 0; x < t.validWidth; x++) {
				transparent |= (row[x] & 1) == 0;
			}
		}
		hash = FnvMix(hash, row, static_cast<size_t>(t.validWidth) * sizeof(uint16_t));
	}
	t.transparent = transparent;
	// the interface 1:1 and whatever is transparent at 4x4, the rest at the launcher's block size
	t.footprint = kind == GLAstc::Kind::Interface || transparent ? astctex::DetailFootprint() : astctex::WorldFootprint();
	t.glFormat = astctex::GLFormat(t.footprint, false);
	t.size = astctex::LevelSize(width, height, t.footprint);
	// (the encoder's revision: astc-encoder's version, the launcher's quality; the GL format names the footprint)
	const uint32_t parts[] = {RPG_ASTC_VERSION, static_cast<uint32_t>(format), static_cast<uint32_t>(width),
		static_cast<uint32_t>(height), static_cast<uint32_t>(t.validWidth), static_cast<uint32_t>(t.validHeight),
		t.glFormat, astctex::EncoderRevision()};
	t.hash = FnvMix(hash, parts, sizeof(parts));
	return t;
}

// The texels in 8 bits (s_rgba), the padding the last valid row and column repeated
void ExpandTexels(const Texture& t) {
	s_rgba.resize(static_cast<size_t>(t.width) * static_cast<size_t>(t.height) * 4);
	for (int y = 0; y < t.height; y++) {
		const uint16_t* row = t.texels + static_cast<size_t>(y < t.validHeight ? y : t.validHeight - 1) * t.width;
		uint8_t* out = s_rgba.data() + static_cast<size_t>(y) * t.width * 4;
		for (int x = 0; x < t.width; x++, out += 4) {
			const uint16_t p = row[x < t.validWidth ? x : t.validWidth - 1];
			if (t.format == GLAstc::PixelFormat::RGB565) {
				out[0] = s_expand.from5[(p >> 11) & 31];
				out[1] = s_expand.from6[(p >> 5) & 63];
				out[2] = s_expand.from5[p & 31];
				out[3] = 255;
			} else {
				out[0] = s_expand.from5[(p >> 11) & 31];
				out[1] = s_expand.from5[(p >> 6) & 31];
				out[2] = s_expand.from5[(p >> 1) & 31];
				out[3] = (p & 1) ? 255 : 0;
			}
		}
	}
}

// A texture from the RAM cache, else from the disk (and into RAM then), into s_astc
bool GetCached(const Texture& t) {
	size_t got = 0;
	AstcTextureCache& cache = AstcTextureCache::Instance();
	if (cache.TryGetFromRamCache(t.hash, s_astc, &got) && got == t.size) {
		return true;
	}
	if (cache.TryGetCached(t.hash, t.width, t.height, static_cast<int>(t.glFormat), 1, s_astc, &got) && got == t.size) {
		cache.SaveToRamCache(t.hash, s_astc.data(), t.size, t.width, t.height, t.glFormat);
		return true;
	}
	return false;
}

// The texture compressed into s_astc (and into the caches): false when its alpha did not survive, or on an error
bool Compress(const Texture& t, bool cached) {
	ExpandTexels(t);
	s_astc.resize(t.size);
	bool ok;
	if (t.transparent) {
		bool retried = false;
		ok = astctex::EncodeCheckedAlpha(s_rgba.data(), t.width, t.height, 0, astctex::Order::RGBA, t.footprint,
			MAX_ALPHA_ERROR, s_astc.data(), nullptr, &retried);
		s_stats.retried += retried ? 1 : 0;
		if (!ok) {
			// its transparency would not survive: uncompressed, and not tried again in this run
			s_keptUncompressed.insert(t.hash);
			s_stats.uncompressed++;
			return false;
		}
	} else {
		ok = astctex::Encode(s_rgba.data(), t.width, t.height, 0, astctex::Order::RGBA, t.footprint,
			astctex::Content::Color, true, s_astc.data());
		if (!ok) {
			return false;
		}
	}
	if (cached) {
		AstcTextureCache::Instance().SaveToRamCache(t.hash, s_astc.data(), t.size, t.width, t.height, t.glFormat);
		AstcTextureCache::Instance().SaveToCacheAsync(t.hash, t.width, t.height, static_cast<int>(t.glFormat), 1,
			s_astc.data(), t.size);
	}
	return true;
}

// One level (the engine's textures have no mipmaps) into the texture bound to GL_TEXTURE_2D. A driver that refuses it
// turns ASTC off for the rest of the run: the textures go up uncompressed.
bool UploadBlocks(const Texture& t) {
	for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; i++) {
	}
	glCompressedTexImage2D(GL_TEXTURE_2D, 0, t.glFormat, t.width, t.height, 0, static_cast<GLsizei>(t.size),
		s_astc.data());
	const GLenum error = glGetError();
	if (error == GL_NO_ERROR) {
		return true;
	}
	SDL_Log("ASTC textures: glCompressedTexImage2D of a %dx%d texture, format 0x%04X, failed (GL error 0x%04X): the "
		"textures go up uncompressed from now on\n", t.width, t.height, t.glFormat, error);
	s_active = false;
	return false;
}

}  // namespace

extern "C" {

// JNA (the launcher's thread): the cache on or off, and its folder (a null or empty folder: off)
__attribute__((used)) __attribute__((visibility("default")))
void setTextureCacheData(const int enableTextureCache, const char* pathToTextureCacheDir) {
	{
		std::lock_guard<std::mutex> lock(s_cacheDirMutex);
		s_cacheDir = pathToTextureCacheDir != nullptr ? pathToTextureCacheDir : "";
	}
	s_cacheEnabled.store(enableTextureCache != 0, std::memory_order_release);
}

}  // extern "C"

namespace GLAstc {

void Init(bool useGLES2_0) {
	if (useGLES2_0) {
		s_active = false;
		SDL_Log("ASTC textures: off, the OpenGL ES 2.0 path uploads the textures uncompressed as before\n");
		return;
	}
	// the driver behind NG-GL4ES: ASTC LDR is core in OpenGL ES 3.2, an extension below
	const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION | GL4ES_DRIVER_STRING));
	const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS | GL4ES_DRIVER_STRING));
	int major = 0, minor = 0;
	const bool parsed = version != nullptr && std::sscanf(version, "OpenGL ES %d.%d", &major, &minor) == 2;
	s_active = parsed && astctex::ContextDecodesASTC(major, minor, true, extensions) &&
		glad_glCompressedTexImage2D != nullptr;
	for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; i++) {
	}
	SDL_Log("ASTC textures: %s (driver: %s)\n", s_active ? "on" : "off, the textures go up uncompressed",
		version != nullptr ? version : "no version string");
	if (s_active) {
		SDL_Log("%s; textures with transparency 4x4, alpha error at most %d\n", astctex::Describe(), MAX_ALPHA_ERROR);
	}
}

bool Upload(const uint16_t* texels, int width, int height, int validWidth, int validHeight, PixelFormat format,
	Kind kind) {
	if (!s_active || texels == nullptr || width <= 0 || height <= 0) {
		return false;
	}
	const Texture t = Prepare(texels, width, height, validWidth, validHeight, format, kind);
	if (s_keptUncompressed.count(t.hash) != 0) {
		return false;
	}
	const bool cached = CacheOn();
	if (cached && GetCached(t)) {
		s_stats.fromCache++;
	} else if (Compress(t, cached)) {
		s_stats.compressed++;
	} else {
		return false;
	}
	return UploadBlocks(t);
}

bool PrecacheOn() {
	return s_active && CacheOn();
}

void Precache(const uint16_t* texels, int width, int height, PixelFormat format, Kind kind) {
	if (!s_active || texels == nullptr || width <= 0 || height <= 0 || !CacheOn()) {
		return;
	}
	const Texture t = Prepare(texels, width, height, width, height, format, kind);
	AstcTextureCache& cache = AstcTextureCache::Instance();
	if (s_keptUncompressed.count(t.hash) != 0) {
		return;
	}
	if (cache.TouchRamCache(t.hash)) {
		s_stats.precacheInRam++;
		return;
	}
	if (GetCached(t)) {
		s_stats.precacheFromDisk++;
		return;
	}
	if (Compress(t, true)) {
		s_stats.precached++;
	}
}

void LevelLoaded() {
	if (!s_active) {
		return;
	}
	const Stats stats = s_stats;
	s_stats = Stats();
	const astctex::Stats encoder = astctex::TakeStats();
	SDL_Log("ASTC textures: the level's %u in RAM already, %u from the disk cache, %u compressed (%u again at medium "
		"for their alpha); since the last level: %u from the cache, %u compressed, %u kept uncompressed; the encoder: "
		"%u images, %.2f Mtexels, %.0f ms; RAM cache %zu KB\n",
		stats.precacheInRam, stats.precacheFromDisk, stats.precached, stats.retried, stats.fromCache, stats.compressed,
		stats.uncompressed, encoder.images, encoder.texels / 1e6, encoder.ms,
		AstcTextureCache::Instance().GetRamCacheSize() / 1024);
	// the level is loaded: the encoder's codec contexts (~10 MB each) go back, and the buffers here
	astctex::ReleaseMemory();
	std::vector<uint8_t>().swap(s_rgba);
	if (s_astc.capacity() > 1024 * 1024) {
		std::vector<uint8_t>().swap(s_astc);
	}
}

}  // namespace GLAstc

#endif  // RPG_ASTC

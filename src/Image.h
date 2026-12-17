#ifndef __IMAGE_H__
#define __IMAGE_H__

#ifndef ANDROID
#include <SDL_opengl.h>
#else
#include "SDLGL.h"
#endif

class IDIB;

class Image
{
private:

public:
	IDIB* piDIB;
	int width;
	int height;
	int depth;
	bool isTransparentMask;
	bool linearFilter;
	int texWidth;
	int texHeight;
	GLuint texture;

	// Constructor
	Image();
	// Destructor
	~Image();
	static void dispose(Image* img);	// what img->~Image() was for (img can be null)

	void CreateTexture(uint16_t* data, uint32_t width, uint32_t height);
	void DrawTexture(int texX, int texY, int texW, int texH, int posX, int posY, int rotateMode, int renderMode);
	void setRenderMode(int renderMode);
};

#endif
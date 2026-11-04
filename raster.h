#ifndef RASTER_H
#define RASTER_H

#include "predef.h"
#include "color.h"
#include "shader.h"

class Raster
{
private:
	unsigned int* screenbuffer;
	float* zbuffer;
	float* backW;		// 가장 가까운 뒷면의 선형 깊이(view space w)
	TEXTURE* texture;


public:
	bool togglev;

	Raster();
	~Raster();

	void init();
	void clearscreen();
	unsigned int* getscreenbuffer();

	Color readtexel(float u, float v);
	int gettexturepixel(int x, int y);

	static float edge(const Vec& a, const Vec& b, const Vec& c);

	void drawpoint(int x, int y, float z, int color);
	void drawline(float x1, float y1, float x2, float y2, int color);
	void drawTriangleOutline(Vertex v0, Vertex v1, Vertex v2, int color);
	void drawtriangle(Shader &shader, const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3);
	void drawBackDepth(const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3);

	static ScreenVertex project(const Vec& clippos, const Vec& worldpos, const Vec& normal, const UV& uv);

	int getpoint(int x, int y);
	void postprocess();

	TEXTURE* loadtexture(const char* fname);
};


#endif

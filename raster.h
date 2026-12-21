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
	float* shadowmap;	// light-space depth (SHADOW_SIZE x SHADOW_SIZE)

	// per-pixel data for screen-space outline
	Vec* normalbuffer;
	unsigned char* idbuffer;
	unsigned char* edgemask;
	unsigned char objectid;	// written to idbuffer by drawtriangle


public:
	bool togglev;

	Raster();
	~Raster();

	void init();
	void clearscreen();
	unsigned int* getscreenbuffer();

	void setobjectid(unsigned char id) { objectid = id; }
	void outline();

	void clearshadow();
	const float* getshadowmap() const { return shadowmap; }
	void drawdepth(const Vec& p1, const Vec& p2, const Vec& p3);

	static Color readtexel(const TEXTURE* texture, float u, float v);
	static int gettexturepixel(const TEXTURE* texture, int x, int y);

	float edge(const Vec& a, const Vec& b, const Vec& c);

	void drawpoint(int x, int y, float z, int color);
	void drawline(float x1, float y1, float x2, float y2, int color);
	void drawTriangleOutline(Vertex v0, Vertex v1, Vertex v2, int color);
	void drawtriangle(Shader &shader, const TEXTURE* texture, const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3);

	static ScreenVertex project(const Vec& clippos, const Vec& worldpos, const Vec& normal, const UV& uv);

	int getpoint(int x, int y);
	void postprocess();

	static TEXTURE* loadtexture(const char* fname);
	static void freetexture(TEXTURE* texture);
};


#endif

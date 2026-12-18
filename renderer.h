#ifndef RENDERER_H
#define RENDERER_H

#include <vector>

#include "predef.h"
#include "raster.h"
#include "model.h"

class Renderer
{
private:

	Raster raster;
	Model model;
	Model ground;		// 바닥 plane

	TEXTURE* modeltex;
	TEXTURE* floortex;

	MAT lightTM;	// world -> shadow map texel 공간

	MAT view;
	MAT proj;
	MAT viewport;	// view port


	Shader shader;

	// 프레임당 1회 변환한 정점 캐시 (face 인덱스로 참조)
	std::vector<Vec> clipPos;
	std::vector<Vec> worldPos;
	std::vector<Vec> worldNormal;

	bool togglev;

	void drawModel(const Model& m, const MAT& world, const TEXTURE* tex);
	void drawShadow(const Model& m, const MAT& world);
	void setupShadow();

public :

	Renderer();
	~Renderer();

	unsigned int* getscreenbuffer();

	void init();
	void clearscreen();
	void render();

	void toggle();

};





#endif
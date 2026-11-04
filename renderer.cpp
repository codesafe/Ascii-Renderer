#include "renderer.h"

#define USE_DRAGON


Renderer::Renderer()
{
}
Renderer::~Renderer()
{

}

void Renderer::init()
{
	raster.init();

#ifdef USE_DRAGON
	model.LoadModel("d.obj");
#else
	model.LoadModel("cube-tex.obj");
	//model.LoadModel("b.obj");
#endif

	clipPos.resize(model.vertexnum);
	worldPos.resize(model.vertexnum);
	worldNormal.resize(model.normalnum);

	float aspect = (float)SCREEN_XSIZE / (float)SCREEN_YSIZE;
	float fov = 30.f;

	// Camera
#ifdef USE_DRAGON
	Vec eye(0, 0.5f, -20);
	Vec at(0, 0.5f, 1);
	Vec up(0, 1, 0);
#else
	Vec eye(0, 0, -15);
	Vec at(0, 0, 0);
	Vec up(0, 1, 0);
#endif
	shader.setView(eye, at, up);
	shader.setProjection(fov * _DEGREE, aspect, MIN_Z, MAX_Z);
	shader.setViewport(0, 0, SCREEN_XSIZE, SCREEN_YSIZE, 0, 1);

	Vec lpos = Vec(4, -3, -3.0f);
#ifdef USE_DRAGON
	shader.setLight(lpos, Vec(0,0,0), Color(1, 0.5f, 0.4f), 512);
#else
	shader.setLight(lpos, Vec(0, 0, 0), Color(1, 0, 0), 20);
#endif
}

void Renderer::clearscreen()
{
	raster.clearscreen();
}

void Renderer::render()
{
	static float r = 0.0f;

	MAT rotx, roty, rotz;
	Identity(&rotx);
	Identity(&roty);
	Identity(&rotz);
	MatrixRotationX(&rotx, r * _DEGREE);
	MatrixRotationY(&roty, r * _DEGREE);
	MatrixRotationY(&rotz, r * _DEGREE);
	r += 0.5f;

	shader.setWorld(rotx * roty * rotz);

// 	Vec lpos = Vec(4, -3, -3.0f);
// 	lpos = rot * lpos;
// 	shader.setLight(lpos, Vec(0, 0, 0), Color(1, 1, 1), 20);
// 	r += 1;


	// 공유 정점은 face마다 다시 변환하지 않고 한 번만 변환한다
	for (int i = 0; i < model.vertexnum; i++)
	{
		clipPos[i] = shader.transformPosition(model.vertex[i]);
		worldPos[i] = shader.transformWorld(model.vertex[i]);
	}

	for (int i = 0; i < model.normalnum; i++)
		worldNormal[i] = shader.transformNormal(model.normal[i]);

	for (int i = 0; i < model.facenum * 3; i+=3)
	{
		ScreenVertex sv[3];
		for (int k = 0; k < 3; k++)
		{
			const Face& f = model.face[i + k];
			sv[k] = Raster::project(clipPos[f.vertex], worldPos[f.vertex], worldNormal[f.normal], model.uv[f.uv]);
		}

		//raster.drawTriangleOutline(v3, v2, v1, 0xffffffff);
		raster.drawtriangle(shader, sv[2], sv[1], sv[0]);
	}

	//raster.postprocess();
}

unsigned int* Renderer::getscreenbuffer()
{
	return raster.getscreenbuffer();
}

void Renderer::toggle()
{
	raster.togglev = !raster.togglev;
}
#include "renderer.h"

#define USE_DRAGON
#define USE_JADE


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
	screenVerts.resize(model.facenum * 3);
	shader.setModelSize(model.size);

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

#ifdef USE_JADE
	// 옥 : 녹색이 가장 멀리 투과하고, 표면은 연마되어 하이라이트가 날카롭다
	SSSMaterial jade;
	jade.albedo = Color(0.30f, 0.70f, 0.45f);
	jade.sigma = Color(9.0f, 2.5f, 6.0f);
	jade.wrap = 0.4f;
	jade.distortion = 0.2f;
	jade.transPower = 4;
	jade.transScale = 2.0f;
	jade.transAmbient = 0.1f;
	jade.F0 = 0.06f;
	jade.specpower = 300;
	jade.useTexture = false;
	shader.setMaterial(jade);

	// 역광(투과용) + 약한 앞쪽 보조광
	shader.setLight(0, Vec(2, 4, 15), Vec(0, 0, 0), Color(1.0f, 0.95f, 0.85f));
	shader.setLight(1, Vec(-6, 4, -10), Vec(0, 0, 0), Color(0.25f, 0.28f, 0.28f));
#else
	SSSMaterial mat;
	mat.specpower = 40;
	shader.setMaterial(mat);

	Vec lpos = Vec(4, -3, -3.0f);
#ifdef USE_DRAGON
	shader.setLight(0, lpos, Vec(0,0,0), Color(1, 0.5f, 0.4f));
#else
	shader.setLight(0, lpos, Vec(0, 0, 0), Color(1, 0, 0));
#endif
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
	//MatrixRotationX(&rotx, r * _DEGREE);
	MatrixRotationY(&roty, r * _DEGREE);
	//MatrixRotationY(&rotz, r * _DEGREE);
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

	for (int i = 0; i < model.facenum * 3; i++)
	{
		const Face& f = model.face[i];
		screenVerts[i] = Raster::project(clipPos[f.vertex], worldPos[f.vertex], worldNormal[f.normal], model.uv[f.uv]);
	}

	// back pass : 뒷면 깊이를 먼저 채워 두면 main pass 셰이딩 시점에 두께를 바로 알 수 있다
	for (int i = 0; i < model.facenum * 3; i+=3)
		raster.drawBackDepth(screenVerts[i + 2], screenVerts[i + 1], screenVerts[i + 0]);

	// main pass
	for (int i = 0; i < model.facenum * 3; i+=3)
	{
		//raster.drawTriangleOutline(v3, v2, v1, 0xffffffff);
		raster.drawtriangle(shader, screenVerts[i + 2], screenVerts[i + 1], screenVerts[i + 0]);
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
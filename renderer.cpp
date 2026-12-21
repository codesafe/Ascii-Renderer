#include "renderer.h"

#define USE_DRAGON
#define USE_FLOOR
#define USE_SHADOW


Renderer::Renderer()
{
	modeltex = nullptr;
	floortex = nullptr;
}
Renderer::~Renderer()
{
	Raster::freetexture(modeltex);
	Raster::freetexture(floortex);
}

void Renderer::init()
{
	raster.init();

	//modeltex = Raster::loadtexture("texture.bmp");
	modeltex = Raster::loadtexture("gold.bmp");
	floortex = Raster::loadtexture("check_texture.bmp");
	//floortex = Raster::loadtexture("texture.bmp");

#ifdef USE_DRAGON
	model.LoadModel("d.obj");
#else
	model.LoadModel("cube-tex.obj");
	//model.LoadModel("b.obj");
#endif

	// 바닥 : 드래곤 발밑(y = -3.56)에 맞춘 XZ plane
	// near plane clipping이 없으므로 카메라(z = -25) 앞쪽에만 놓고,
	// 큰 삼각형 하나보다 격자로 나눠서 원근 왜곡/컬링 손실을 줄인다.
	// check_texture는 0~1에 32x32칸 -> uvscale 0.5 = 16x16칸
	ground.CreatePlane(0, 10, 25, -3.6f, 10, 0.5f);

	// 정점 캐시는 두 메시 중 큰 쪽에 맞춘다
	int maxv = max(model.vertexnum, ground.vertexnum);
	int maxn = max(model.normalnum, ground.normalnum);
	clipPos.resize(maxv);
	worldPos.resize(maxv);
	worldNormal.resize(maxn);

	float aspect = (float)SCREEN_XSIZE / (float)SCREEN_YSIZE;
	float fov = 30.f;

	// Camera
#ifdef USE_DRAGON
#ifdef USE_FLOOR
	Vec eye(0, 5.0f, -25);	// 바닥이 보이도록 살짝 내려다본다
	Vec at(0, -0.5f, 0);
#else
	Vec eye(0, 0.5f, -20);
	Vec at(0, 0.5f, 1);
#endif
	Vec up(0, 1, 0);
#else
	Vec eye(0, 0, -15);
	Vec at(0, 0, 0);
	Vec up(0, 1, 0);
#endif
	shader.setView(eye, at, up);
	shader.setProjection(fov * _DEGREE, aspect, MIN_Z, MAX_Z);
	shader.setViewport(0, 0, SCREEN_XSIZE, SCREEN_YSIZE, 0, 1);

#ifdef USE_FLOOR
	// 바닥(N = +Y)이 빛을 받으려면 광원이 위에 있어야 한다
	Vec lpos = Vec(10, 10, -3.0f);
#else
	Vec lpos = Vec(4, -3, -3.0f);
#endif
#ifdef USE_DRAGON
	//shader.setLight(lpos, Vec(0,0,0), Color(1, 0.5f, 0.4f), 512);
	shader.setLight(lpos, Vec(0, 0, 0), Color(0.7f, 0.7f, 0.7f), 512);
#else
	shader.setLight(lpos, Vec(0, 0, 0), Color(1, 0, 0), 20);
#endif

#ifdef USE_SHADOW
	setupShadow();
#endif
}

// directional light용 orthographic shadow frustum
// 모델이 회전해도 항상 들어오도록 회전축 위의 점을 중심으로 한 bounding sphere에 맞춘다.
void Renderer::setupShadow()
{
	float miny = model.vertex[0].y, maxy = model.vertex[0].y;
	for (int i = 1; i < model.vertexnum; i++)
	{
		miny = min(miny, model.vertex[i].y);
		maxy = max(maxy, model.vertex[i].y);
	}

#ifdef USE_FLOOR
	Vec center(0, (miny + maxy) * 0.5f, 0);	// Y축 회전만 하므로 Y축 위의 점
#else
	Vec center(0, 0, 0);					// 모든 축으로 회전하므로 원점
#endif

	float radius = 0.0f;
	for (int i = 0; i < model.vertexnum; i++)
	{
		Vec d = model.vertex[i] - center;
		radius = max(radius, d.dot(d));
	}
	radius = sqrtf(radius) * 1.02f;	// PCF 커널이 가장자리에서 잘리지 않도록 약간 여유

	const Vec& dir = shader.light.dir;
	Vec eye = center - dir * (radius + 1.0f);
	Vec up = fabsf(dir.y) > 0.99f ? Vec(0, 0, 1) : Vec(0, 1, 0);

	MAT lview, lproj, lviewport;
	Identity(&lview);
	Identity(&lviewport);
	MatrixLookAtLH(&lview, eye, center, up);
	MatrixOrthoLH(&lproj, radius * 2.0f, radius * 2.0f, 1.0f, radius * 2.0f + 1.0f);
	MatrixSetViewPort(&lviewport, 0, 0, SHADOW_SIZE, SHADOW_SIZE, 0, 1);
	lightTM = lview * lproj * lviewport;

	// bias는 world 단위로 정해 depth(0~1) 단위로 바꾼다
	const float biasWorld = 0.05f;
	shader.setShadow(lightTM, raster.getshadowmap(), biasWorld / (radius * 2.0f));
	shader.useshadow = true;
}

void Renderer::clearscreen()
{
	raster.clearscreen();
}

void Renderer::drawModel(const Model& m, const MAT& world, const TEXTURE* tex)
{
	shader.setWorld(world);

	// 공유 정점은 face마다 다시 변환하지 않고 한 번만 변환한다
	for (int i = 0; i < m.vertexnum; i++)
	{
		clipPos[i] = shader.transformPosition(m.vertex[i]);
		worldPos[i] = shader.transformWorld(m.vertex[i]);
	}

	for (int i = 0; i < m.normalnum; i++)
		worldNormal[i] = shader.transformNormal(m.normal[i]);

	for (int i = 0; i < m.facenum * 3; i += 3)
	{
		ScreenVertex sv[3];
		for (int k = 0; k < 3; k++)
		{
			const Face& f = m.face[i + k];
			sv[k] = Raster::project(clipPos[f.vertex], worldPos[f.vertex], worldNormal[f.normal], m.uv[f.uv]);
		}

		//raster.drawTriangleOutline(v3, v2, v1, 0xffffffff);
		raster.drawtriangle(shader, tex, sv[2], sv[1], sv[0]);
	}
}

// 광원 시점 depth만 기록. 정점 캐시(clipPos)를 빌려 쓴다 (메인 패스 전에 호출)
void Renderer::drawShadow(const Model& m, const MAT& world)
{
	MAT tm = world * lightTM;
	for (int i = 0; i < m.vertexnum; i++)
		clipPos[i] = tm * m.vertex[i];

	for (int i = 0; i < m.facenum * 3; i += 3)
	{
		// 메인 패스와 같은 순서 (2, 1, 0)
		raster.drawdepth(clipPos[m.face[i + 2].vertex], clipPos[m.face[i + 1].vertex], clipPos[m.face[i].vertex]);
	}
}

void Renderer::render()
{
	static float r = 0.0f;

	MAT rotx, roty, rotz;
	Identity(&rotx);
	Identity(&roty);
	Identity(&rotz);
#ifndef USE_FLOOR
	// 바닥이 있으면 X축 회전 시 모델이 바닥을 뚫으므로 Y축 회전만 한다
	MatrixRotationX(&rotx, r * _DEGREE);
	MatrixRotationY(&rotz, r * _DEGREE);
#endif
	MatrixRotationY(&roty, r * _DEGREE);
	r += 0.5f;

// 	Vec lpos = Vec(4, -3, -3.0f);
// 	lpos = rot * lpos;
// 	shader.setLight(lpos, Vec(0, 0, 0), Color(1, 1, 1), 20);
// 	r += 1;

	MAT modelWorld = rotx * roty * rotz;

#ifdef USE_SHADOW
	// 1) shadow pass : 바닥은 그림자를 받기만 하므로 드래곤만 기록
	if (shader.useshadow)
	{
		raster.clearshadow();
		drawShadow(model, modelWorld);
	}
#endif

	// 2) main pass
	// 가까운 모델을 먼저 그려야 early-z로 바닥 픽셀을 많이 버린다
	raster.setobjectid(OBJ_MODEL);
	shader.userim = true;
#ifdef CEL_FLAT_COLOR
	shader.useflat = true;
	shader.flatcolor = Color(1.0f, 0.72f, 0.2f);	// 금색 단색
#endif
	drawModel(model, modelWorld, modeltex);
	shader.useflat = false;

#ifdef USE_FLOOR
	MAT identity;
	Identity(&identity);
	raster.setobjectid(OBJ_FLOOR);
	shader.userim = false;	// 평면은 먼 쪽이 시선과 거의 수직이라 rim이 띠처럼 생긴다
	drawModel(ground, identity, floortex);
#endif

#ifdef CEL_OUTLINE
	// 3) 외곽선 : 모든 오브젝트를 그린 뒤 화면 공간에서 한 번
	raster.outline();
#endif

	//raster.postprocess();
}

unsigned int* Renderer::getscreenbuffer()
{
	return raster.getscreenbuffer();
}

void Renderer::toggle()
{
	raster.togglev = !raster.togglev;
	shader.useshadow = !shader.useshadow;	// 키를 떼면 그림자 on/off
}
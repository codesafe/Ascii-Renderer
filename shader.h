#pragma once

#include "predef.h"

class Shader
{
public:

	MAT world;
	MAT view;
	MAT projection;
	MAT viewport;

	MAT resultTM;	// view * projection * viewport
	MAT mvp;		// world * resultTM (setWorld에서 프레임당 1회 계산)

	Light light;

	Vec camerapos;

	Color specolor;
	float shine;
	int specpower;	// 정수 지수 (반복 제곱으로 powf 대체)
	float Ka;

	// shadow map
	const float* shadowmap;
	MAT lightTM;		// world -> shadow map texel 공간 (light view * ortho * viewport)
	float shadowbias;	// depth(0~1) 단위
	bool useshadow;

	// cel shading : 오브젝트별 설정 (drawModel 전에 지정)
	bool userim;		// 바닥처럼 rim이 어색한 오브젝트는 끈다
	bool useflat;		// albedo 대신 flatcolor 사용
	Color flatcolor;

public :
	Shader();
	~Shader();

	void setLight(const Vec& pos, const Vec& at, const Color& C, float _shine);

	void setShadow(const MAT& _lightTM, const float* map, float bias);
	void setWorld(const MAT& mat);
	void setView(const Vec& pos, const Vec& at, const Vec& up);
	void setProjection(float fovy, float aspect, float n, float f);
	void setViewport(float x, float y, float w, float h, float minz, float maxz);

	Vec transformPosition(const Vec& pos);	// local -> clip (viewport 포함)
	Vec transformWorld(const Vec& pos);		// local -> world
	Vec transformNormal(const Vec& n);		// local -> world, 정규화

	Vertex vertexShader(const Vertex& vtx);

	float shadowFactor(const Vec& worldpos) const;	// 0(그림자) ~ 1(빛)
	static float celBand(float x);	// 0~1 조명값 -> band 단계
	Color pixelShader(const Vec& N, const Vec& worldpos, const Color& albedo) const;
};

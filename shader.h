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

public :
	Shader();
	~Shader();

	void setLight(const Vec& pos, const Vec& at, const Color& C, float _shine);

	void setWorld(const MAT& mat);
	void setView(const Vec& pos, const Vec& at, const Vec& up);
	void setProjection(float fovy, float aspect, float n, float f);
	void setViewport(float x, float y, float w, float h, float minz, float maxz);

	Vec transformPosition(const Vec& pos);	// local -> clip (viewport 포함)
	Vec transformWorld(const Vec& pos);		// local -> world
	Vec transformNormal(const Vec& n);		// local -> world, 정규화

	Vertex vertexShader(const Vertex& vtx);

	Color pixelShader(const Vec& N, const Vec& worldpos, const Color& albedo) const;
};

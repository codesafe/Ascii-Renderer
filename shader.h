#pragma once

#include "predef.h"

#define MAX_LIGHT	2

// 두께 기반 투과(sub surface scattering 근사) 재질
struct SSSMaterial
{
	Color albedo;
	Color sigma;		// 채널별 소광계수 (정규화 두께 1 = 모델 bounding box 대각선의 1/4)
	float wrap;			// wrap diffuse : 명암 경계를 부드럽게
	float distortion;	// 투과 방향을 노멀 쪽으로 왜곡하는 정도
	int   transPower;	// 투과 lobe 날카로움
	float transScale;	// 투과 세기
	float transAmbient;	// 시선과 무관하게 얇은 부분이 빛나는 정도
	float F0;			// 정면 반사율 (옥 n ≈ 1.66 → 0.06)
	int   specpower;
	bool  useTexture;	// true면 albedo에 텍스처를 곱한다

	SSSMaterial();
};

class Shader
{
public:

	MAT world;
	MAT view;
	MAT projection;
	MAT viewport;

	MAT resultTM;	// view * projection * viewport
	MAT mvp;		// world * resultTM (setWorld에서 프레임당 1회 계산)

	Light light[MAX_LIGHT];
	int lightnum;

	Vec camerapos;

	SSSMaterial material;
	Color transLUT[256];	// exp(-sigma * thickness), thickness 0~1
	float invModelSize;
	float Ka;

public :
	Shader();
	~Shader();

	void setLight(int idx, const Vec& pos, const Vec& at, const Color& C);
	void setMaterial(const SSSMaterial& mat);
	void setModelSize(float size);

	void setWorld(const MAT& mat);
	void setView(const Vec& pos, const Vec& at, const Vec& up);
	void setProjection(float fovy, float aspect, float n, float f);
	void setViewport(float x, float y, float w, float h, float minz, float maxz);

	Vec transformPosition(const Vec& pos);	// local -> clip (viewport 포함)
	Vec transformWorld(const Vec& pos);		// local -> world
	Vec transformNormal(const Vec& n);		// local -> world, 정규화

	Vertex vertexShader(const Vertex& vtx);

	// thickness : 시선 방향 두께를 모델 크기로 정규화한 값 (0~1)
	Color pixelShader(const Vec& N, const Vec& worldpos, const Color& albedo, float thickness) const;
};

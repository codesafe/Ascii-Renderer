#include <cmath>
#include "shader.h"

// https://www.youtube.com/watch?v=KdDdljGtfeg&ab_channel=BrianWill
// 투과 : Barre-Brisebois & Bouchard, "Approximating Translucency for a Fast, Cheap and Convincing Subsurface Scattering Look" (GDC 2011)

// x^n (n >= 0) : 반복 제곱으로 powf 대체
static float powi(float x, int n)
{
	float result = 1.0f;
	while (n > 0)
	{
		if (n & 1) result *= x;
		x *= x;
		n >>= 1;
	}
	return result;
}

SSSMaterial::SSSMaterial()
{
	albedo = Color(1, 1, 1);
	sigma = Color(100, 100, 100);	// 기본은 거의 불투명
	wrap = 0;
	distortion = 0;
	transPower = 1;
	transScale = 0;
	transAmbient = 0;
	F0 = 0.04f;
	specpower = 40;
	useTexture = true;
}

Shader::Shader()
{
	Identity(&world);
	Identity(&resultTM);
	Identity(&mvp);
	lightnum = 0;
	invModelSize = 1.0f;
	Ka = 0.15f;
	setMaterial(SSSMaterial());
}

Shader::~Shader()
{

}

void Shader::setLight(int idx, const Vec& pos, const Vec& at, const Color& C)
{
	if (idx < 0 || idx >= MAX_LIGHT)
		return;

	light[idx].pos = pos;
	light[idx].dir = (at-pos).norm();
	light[idx].color = C;

	if (idx + 1 > lightnum)
		lightnum = idx + 1;
}

void Shader::setMaterial(const SSSMaterial& mat)
{
	material = mat;

	// Beer-Lambert 투과율을 두께 256단계로 미리 계산 (픽셀마다 expf 3회 생략)
	for (int i = 0; i < 256; i++)
	{
		float t = (float)i / 255.f;
		transLUT[i] = Color(expf(-mat.sigma.r * t), expf(-mat.sigma.g * t), expf(-mat.sigma.b * t));
	}
}

void Shader::setModelSize(float size)
{
	// 두께 1 = bounding box 대각선의 1/4 (대각선 전체로 나누면 값이 0 근처에 몰려 차이가 안 보인다)
	invModelSize = size > 0 ? 4.0f / size : 1.0f;
}

void Shader::setWorld(const MAT& mat)
{
	world = mat;
	mvp = world * resultTM;
}

void Shader::setView(const Vec& pos, const Vec& at, const Vec& up)
{
	Identity(&view);
	MatrixLookAtLH(&view, pos, at, up);
	camerapos = pos;
}

void Shader::setProjection(float fov, float aspect, float n, float f)
{
	Identity(&projection);
	MatrixPerspectiveFovLH(&projection, fov, aspect, n, f);
}

void Shader::setViewport(float x, float y, float w, float h, float minz, float maxz)
{
	Identity(&viewport);
 	// 0 ~ 1로 하던가 -1 ~ +1
	MatrixSetViewPort(&viewport, 0, 0, SCREEN_XSIZE, SCREEN_YSIZE, 0, 1);

	resultTM = view * projection * viewport;
	mvp = world * resultTM;
}

Vec Shader::transformPosition(const Vec& pos)
{
	return mvp * pos;
}

Vec Shader::transformWorld(const Vec& pos)
{
	return world * pos;
}

Vec Shader::transformNormal(const Vec& n)
{
	// 방향 벡터이므로 이동 성분(_41~_43)은 제외
	Vec ret(
		n.x * world._11 + n.y * world._21 + n.z * world._31,
		n.x * world._12 + n.y * world._22 + n.z * world._32,
		n.x * world._13 + n.y * world._23 + n.z * world._33);
	return ret.norm();
}

Vertex Shader::vertexShader(const Vertex& vtx)
{
	Vertex ret;

	ret.pos = transformPosition(vtx.pos);
	ret.normal = transformNormal(vtx.normal);
	ret.worldpos = transformWorld(vtx.pos);
	ret.uv = vtx.uv;

	return ret;
}

Color Shader::pixelShader(const Vec& N, const Vec& worldpos, const Color& albedo, float thickness) const
{
	const SSSMaterial& m = material;

	Vec V = (camerapos - worldpos).norm();

	// Fresnel (Schlick) : 정면은 투과/확산, 비스듬한 면은 반사
	float F = m.F0 + (1 - m.F0) * powi(1 - saturate(N.dot(V)), 5);
	float kd = 1 - F;

	// Blinn-Phong 정규화 계수 (n+8)/8π : F0가 작아도 하이라이트가 사라지지 않도록
	float specNorm = (m.specpower + 8) / (8 * _PI);

	// 두께에 따른 채널별 투과율 : 두꺼울수록 R, B가 먼저 사라져 녹색이 짙어진다
	int ti = (int)(saturate(thickness) * 255.f + 0.5f);
	Color T = albedo * transLUT[ti];

	Color result = albedo * Ka;

	for (int i = 0; i < lightnum; i++)
	{
		const Light& lt = light[i];
		Vec L = (lt.pos - worldpos).norm();		// 표면 -> 광원 (점광원)
		float NdotL = N.dot(L);

		// wrap diffuse
		float wrapD = saturate((NdotL + m.wrap) / (1 + m.wrap));
		Color diffuse = lt.color * albedo * wrapD;

		// 투과 : 광원이 물체 뒤에 있고 시선과 마주볼수록 강하다
		Vec Lt = L + N * m.distortion;
		float lobe = powi(saturate(V.dot(-Lt)), m.transPower) * m.transScale;
		Color transmit = lt.color * T * (lobe + m.transAmbient);

		result = result + (diffuse + transmit) * kd;

		if (NdotL > 0)
		{
			Vec H = (V + L).norm();
			float spec = powi(saturate(H.dot(N)), m.specpower) * specNorm * F * NdotL;
			result = result + lt.color * spec;
		}
	}

	return result;
}

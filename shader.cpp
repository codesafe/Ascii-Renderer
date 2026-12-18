#include "shader.h"

#define BLINN_PHONG
// https://www.youtube.com/watch?v=KdDdljGtfeg&ab_channel=BrianWill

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

Shader::Shader()
{
	Identity(&world);
	Identity(&resultTM);
	Identity(&mvp);
	shine = 1;
	specpower = 1;
	Ka = 0.3f;

	Identity(&lightTM);
	shadowmap = nullptr;
	shadowbias = 0.0f;
	useshadow = false;
}

Shader::~Shader()
{

}

void Shader::setLight(const Vec& pos, const Vec& at, const Color& C, float _shine)
{
	light.pos = pos;
	light.dir = (at-pos).norm();
	light.color = C;
	shine = _shine;

#ifdef BLINN_PHONG
	specpower = (int)(shine * 2 + 0.5f);
#else
	specpower = (int)(shine + 0.5f);
#endif
}

void Shader::setShadow(const MAT& _lightTM, const float* map, float bias)
{
	lightTM = _lightTM;
	shadowmap = map;
	shadowbias = bias;
}

// Percent Closer Filtering (PCF) : 주변 9 texel 중 빛을 받는 비율
// 3x3 PCF : 주변 9 texel 중 빛을 받는 비율
float Shader::shadowFactor(const Vec& worldpos) const
{
	if (!useshadow || shadowmap == nullptr)
		return 1.0f;

	Vec p = lightTM * worldpos;
	int cx = Round(p.x);
	int cy = Round(p.y);

	// 광원 frustum 밖은 caster가 없으므로 빛을 받는다
	if (cx < 0 || cy < 0 || cx >= SHADOW_SIZE || cy >= SHADOW_SIZE)
		return 1.0f;

#if 0
	// PCF 없이 단순 비교
	float ref = p.z - shadowbias;
	const float* v = shadowmap + cy * SHADOW_SIZE + cx;
	return ref <= v[0] ? 1 : 0;
#else
	int lit = 0;
	for (int dy = -1; dy <= 1; dy++)
	{
		int y = cy + dy;
		y = y < 0 ? 0 : (y >= SHADOW_SIZE ? SHADOW_SIZE - 1 : y);
		const float* row = shadowmap + y * SHADOW_SIZE;
		for (int dx = -1; dx <= 1; dx++)
		{
			int x = cx + dx;
			x = x < 0 ? 0 : (x >= SHADOW_SIZE ? SHADOW_SIZE - 1 : x);
			if (ref <= row[x])
				lit++;
		}
	}
	return lit * (1.0f / 9.0f);
#endif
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

Color Shader::pixelShader(const Vec& N, const Vec& worldpos, const Color& albedo) const
{
	Color ambient = albedo * Ka;

	// lambert
	float NdotL = saturate(-(light.dir.dot(N)));
	if (NdotL <= 0.0f)
		return ambient;	// 빛을 등진 면은 diffuse/specular 없음

	float shadow = shadowFactor(worldpos);
	if (shadow <= 0.0f)
		return ambient;

	Color diffuse = light.color * albedo * NdotL;
	Color specular;

#ifdef BLINN_PHONG
	Vec view = (camerapos - worldpos).norm();
	Vec h = (view - light.dir).norm();
	specular = light.color * powi(saturate(h.dot(N)), specpower);

#else
	Vec view = (camerapos - worldpos).norm();

	// Reflect Vector : R = 2 * N * ( L dot N ) - L
	Vec ref = reflect(-light.dir, N);
	ref.norm();
	specular = light.color * powi(saturate(ref.dot(view)), specpower);

#endif

	return ambient + (diffuse + specular) * shadow;
}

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

	userim = false;
	useflat = false;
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

// Percent Closer Filtering (PCF) : 주변 texel 중 빛을 받는 비율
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

	float ref = p.z - shadowbias;
#if 1
	// PCF 없이 단순 비교
	const float* v = shadowmap + cy * SHADOW_SIZE + cx;
	return ref <= v[0] ? 1.0f : 0;
#else
	// bilinear PCF : 3x3 위치 각각에서 주변 2x2 texel 비교 결과를 소수부로 가중 보간한다
	// 결과가 9단계가 아닌 연속값이 되어, cel shading에서 0.5로 끊어도 경계가 texel 계단을 따라가지 않는다
	int x0 = (int)floorf(p.x);
	int y0 = (int)floorf(p.y);
	float fx = p.x - x0;
	float fy = p.y - y0;

	// 4x4 texel 비교 결과 (x0-1 ~ x0+2, y0-1 ~ y0+2)
	float c[4][4];
	for (int j = 0; j < 4; j++)
	{
		int y = y0 - 1 + j;
		y = y < 0 ? 0 : (y >= SHADOW_SIZE ? SHADOW_SIZE - 1 : y);
		const float* row = shadowmap + y * SHADOW_SIZE;
		for (int i = 0; i < 4; i++)
		{
			int x = x0 - 1 + i;
			x = x < 0 ? 0 : (x >= SHADOW_SIZE ? SHADOW_SIZE - 1 : x);
			c[j][i] = ref <= row[x] ? 1.0f : 0.0f;
		}
	}

	float lit = 0.0f;
	for (int j = 0; j < 3; j++)
	{
		for (int i = 0; i < 3; i++)
		{
			float top = c[j][i] + (c[j][i + 1] - c[j][i]) * fx;
			float bottom = c[j + 1][i] + (c[j + 1][i + 1] - c[j + 1][i]) * fx;
			lit += top + (bottom - top) * fy;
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

// 조명값을 3단계(그림자 / 중간 / 밝음)로 끊는다
// 경계값을 바꾸면 band 위치가, 반환값을 바꾸면 band 밝기가 바뀐다
float Shader::celBand(float x)
{
	if (x > 0.5f) return 1.0f;
	if (x > 0.1f) return 0.6f;
	return 0.0f;
}

Color Shader::pixelShader(const Vec& N, const Vec& worldpos, const Color& _albedo) const
{
	const Color& albedo = useflat ? flatcolor : _albedo;
	Color ambient = albedo * Ka;

#ifdef CEL_SHADING
	float NdotL = -(light.dir.dot(N));

	// PCF 결과를 0.5에서 끊어 그림자 경계를 단단하게 만든다
	// (PCF는 경계 위치를 texel 계단보다 매끄럽게 정하는 역할만 한다)
	float shadow = 0.0f;
	if (NdotL > 0.0f)
		shadow = shadowFactor(worldpos) >= 0.5f ? 1.0f : 0.0f;

	// band(NdotL x shadow) : 그림자 속은 정확히 가장 어두운 band가 된다
	float band = celBand(NdotL * shadow);
	Color color = ambient + light.color * albedo * band;

	Vec view = (camerapos - worldpos).norm();

	// specular : 하이라이트를 잘라 단색 점으로
	if (band >= 1.0f)
	{
		Vec h = (view - light.dir).norm();
		if (powi(saturate(h.dot(N)), specpower) > 0.5f)
			color = color + light.color;
	}

#ifdef CEL_RIM
	// rim : 시선과 거의 수직인 가장자리 중 빛을 받는 쪽만 얇게 밝힌다
	if (userim && band > 0.0f)
	{
		float rim = 1.0f - saturate(view.dot(N));
		if (rim > 0.65f)
			color = color + light.color * albedo * 0.5f;
	}
#endif

	return color;

#else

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
#endif
}

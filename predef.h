#ifndef PREDEF_H
#define PREDEF_H

#pragma warning(disable: 4996)

#include "math.h"

#define AppName "SOFTWARE-RENDERER"

#define	_PI			3.141592f
#define _DEGREE		(3.141592f / 180.0f)

//#define SCREEN_XSIZE	640
#define SCREEN_XSIZE	320
#define SCREEN_YSIZE	(int)(SCREEN_XSIZE * 0.5625f)
#define MIN_Z		0.1
#define MAX_Z		300

// 광원 시점 depth map 해상도 (화면이 230x129라 256이면 충분)
#define SHADOW_SIZE		256

#define ASCII_XSIZE		160
#define ASCII_YSIZE		40

#ifndef max
#define max(a,b)            (((a) > (b)) ? (a) : (b))
#endif

#ifndef min
#define min(a,b)            (((a) < (b)) ? (a) : (b))
#endif

#define UNPACK_R(C) (int)(( (C) >> 24 ) & 0xFF )
#define UNPACK_G(C) (int)(( (C) >> 16 ) & 0xFF )
#define UNPACK_B(C) (int)(( (C) >> 8 ) & 0xFF )

#define PACK_RGB(r,g,b)	(r << 24 | g << 16 | b << 8 | 0xff)


//#define DRAW_DEPTH
//#define ASCII_RENDER
//#define ASCII_RENDER_ONLY


static int Round(const float x)
{
	return int(x + 0.5f);
}

static float Min(const float x, const float y, const float z)
{
	return min(min(x, y), z);
}

static float Max(const float x, const float y, const float z)
{
	return max(max(x, y), z);
}

static float saturate(float x)
{
	return fminf(1.0f, fmaxf(0.0f, x));
}

static Vec reflect(Vec L, Vec N)
{
	return N * (2.0f * N.dot(L)) - L;
}

struct TEXTURE
{
	int w, h, pitch;
	unsigned char* image;
	unsigned int* texels;	// 로드 시 PACK_RGB 형식(32bit)으로 변환해 둔 픽셀
};

struct UV
{
	float u, v;
};


struct Color
{
	float r, g, b, a;
	Color() :r(0.f), g(0.f), b(0.f), a(0.f) {}
	Color(float _r, float _g, float _b, float _a = 1.0f) :r(_r), g(_g), b(_b), a(_a) {}
	Color(int color)
	{
		const float inv255 = 1.0f / 255.f;
		r = (float)UNPACK_R(color) * inv255;
		g = (float)UNPACK_G(color) * inv255;
		b = (float)UNPACK_B(color) * inv255;
		a = 1;
	}

	Color operator +(const Color& x) const
	{
		float _r = r + x.r > 1 ? 1 : r + x.r;
		float _g = g + x.g > 1 ? 1 : g + x.g;
		float _b = b + x.b > 1 ? 1 : b + x.b;

		return Color(_r, _g, _b);
	}

	Color operator *(const float x) const
	{
		return Color(x * r, x * g, x * b, x * a);
	}

	Color operator *(const Color& w) const
	{
		return Color(r * w.r, g * w.g, b * w.b, a * w.a);
	}

	operator unsigned int() const
	{
		unsigned int R = (unsigned int)(saturate(r) * 255 + 0.5f);
		unsigned int G = (unsigned int)(saturate(g) * 255 + 0.5f);
		unsigned int B = (unsigned int)(saturate(b) * 255 + 0.5f);
		return R << 24 | G << 16 | B << 8 | 0xff;
	}
};

struct Vertex
{
	Vec pos;
	Vec normal;
	Vec worldpos;
	UV uv;
	float rhw;
};

// perspective divide 이후 래스터라이저 입력
// 원근 보정 보간을 위해 속성은 미리 rhw(1/w)를 곱해 둔다.
struct ScreenVertex
{
	float x, y, z;
	float w;
	float rhw;
	UV uv;			// uv * rhw
	Vec normal;		// normal * rhw
	Vec worldpos;	// worldpos * rhw
};

struct Face
{
	int vertex;
	int uv;
	int normal;
};

struct Light
{
	Vec pos;
	Vec dir;
	Color color;
};


#endif
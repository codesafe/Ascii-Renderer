#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <memory.h>
#include <algorithm>
#include <cmath>
#include <cfloat>

#include "raster.h"
#include "color.h"

//#define WIRE_FRAME
#define PERSPETIVE_CORRECT
#define BILINEAR_TEXTURE
#define LIGHTING
//#define DRAW_THICKNESS	// 두께 디버그 : 얇을수록 밝게 출력


Raster::Raster()
{
	togglev = false;
	screenbuffer = nullptr;
	zbuffer = nullptr;
	backW = nullptr;
	texture = nullptr;
}

Raster::~Raster()
{
	delete[] screenbuffer;
	delete[] zbuffer;
	delete[] backW;

	if (texture)
	{
		delete[] texture->image;
		delete[] texture->texels;
		delete texture;
	}
}

void Raster::init()
{
	screenbuffer = new unsigned int[SCREEN_XSIZE * SCREEN_YSIZE];
	zbuffer = new float[SCREEN_XSIZE * SCREEN_YSIZE];
	backW = new float[SCREEN_XSIZE * SCREEN_YSIZE];
	//texture = loadtexture("texture.bmp");
	texture = loadtexture("gold.bmp");
}

void Raster::clearscreen()
{
	memset((char*)screenbuffer, 0, sizeof(int) * SCREEN_XSIZE * SCREEN_YSIZE);
	std::fill(zbuffer, zbuffer + SCREEN_XSIZE * SCREEN_YSIZE, 1.0f); // 0(near) ~ 1(far)
	std::fill(backW, backW + SCREEN_XSIZE * SCREEN_YSIZE, FLT_MAX);
}

unsigned int* Raster::getscreenbuffer()
{
	return screenbuffer;
}

// depth test 통과 후 호출 : z는 0(near) ~ 1(far)
static inline void writepixel(unsigned int* screenbuffer, float* zbuffer, int idx, float z, int color)
{
	zbuffer[idx] = z;

#ifndef DRAW_DEPTH
	screenbuffer[idx] = color;
#else
	z = z > 1 ? 1 : z;
	z = z < 0 ? 0 : z;

	int depth_color = (int)lerp(255, 0, z);
	screenbuffer[idx] = depth_color << 24 | depth_color << 16 | depth_color << 8 | 0xff;
#endif
}

void Raster::drawpoint(int x, int y, float z, int color)
{
	if (x >= SCREEN_XSIZE || x < 0) return;
	if (y >= SCREEN_YSIZE || y < 0) return;

	int idx = x + y * SCREEN_XSIZE;
	if (z < zbuffer[idx])
		writepixel(screenbuffer, zbuffer, idx, z, color);
}

void Raster::drawline(float x1, float y1, float x2, float y2, int color) 
{
	const bool steep = (fabs(y2 - y1) > fabs(x2 - x1));
	if (steep) 
	{
		std::swap(x1, y1);
		std::swap(x2, y2);
	}

	if (x1 > x2) {
		std::swap(x1, x2);
		std::swap(y1, y2);
	}

	float dx = x2 - x1;
	float dy = fabsf(y2 - y1);

	float error = dx / 2.0f;
	const int ystep = (y1 < y2) ? 1 : -1;
	int y = (int)y1;

	const int maxX = (int)x2;

	for (int x = (int)x1; x < maxX; x++) 
	{
		if (steep) 
		{
			drawpoint(y, x, 0, color);
		}
		else {
			drawpoint(x, y, 0, color);
		}

		error -= dy;
		if (error < 0) {
			y += ystep;
			error += dx;
		}
	}
}

void Raster::drawTriangleOutline(Vertex v0, Vertex v1, Vertex v2, int color) 
{
	float w = min(v0.pos.w, min(v1.pos.w, v2.pos.w));

	if (w < 0)
		return;

	drawline(v0.pos.x, v0.pos.y, v1.pos.x, v1.pos.y, color);
	drawline(v0.pos.x, v0.pos.y, v2.pos.x, v2.pos.y, color);
	drawline(v1.pos.x, v1.pos.y, v2.pos.x, v2.pos.y, color);
}

float Raster::edge(const Vec& a, const Vec& b, const Vec& c)
{
	return (c.x - a.x) * (b.y - a.y) - (c.y - a.y) * (b.x - a.x);
}

// clip space -> screen space
// 원근 보정 보간에 쓰는 속성은 여기서 미리 rhw를 곱해 둔다. (픽셀마다 곱하지 않도록)
ScreenVertex Raster::project(const Vec& clippos, const Vec& worldpos, const Vec& normal, const UV& uv)
{
	ScreenVertex sv;
	float rhw = 1.0f / clippos.w;

	sv.x = clippos.x * rhw;
	sv.y = clippos.y * rhw;
	sv.z = clippos.z * rhw;
	sv.w = clippos.w;
	sv.rhw = rhw;

	sv.uv.u = uv.u * rhw;
	sv.uv.v = uv.v * rhw;
	sv.normal = normal * rhw;
	sv.worldpos = worldpos * rhw;
	return sv;
}

// 삼각형 내부 픽셀마다 pixel(idx, b0, b1, b2)를 호출한다. (b0~b2 : 무게중심 좌표)
// 앞면(부호 면적 > 0)만 그리므로 뒷면을 그리려면 정점 순서를 바꿔서 넘긴다.
template <class PixelFunc>
static void rasterize(const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3, PixelFunc pixel)
{
	// near plane 뒤에 있는 정점이 있으면 버린다 (clipping 미구현)
	if (v1.w < (float)MIN_Z || v2.w < (float)MIN_Z || v3.w < (float)MIN_Z)
		return;

	Vec p1(v1.x, v1.y, v1.z);
	Vec p2(v2.x, v2.y, v2.z);
	Vec p3(v3.x, v3.y, v3.z);

	// back face cull : 2D 부호 면적이 음수(또는 0)면 뒷면/퇴화 삼각형
	float area = Raster::edge(p1, p2, p3);
	if (area <= 0)
		return;

	int minx = (int)floorf(Min(p1.x, p2.x, p3.x));
	int maxx = (int)ceilf(Max(p1.x, p2.x, p3.x)) + 1;
	int miny = (int)floorf(Min(p1.y, p2.y, p3.y));
	int maxy = (int)ceilf(Max(p1.y, p2.y, p3.y)) + 1;

	minx = minx < 0 ? 0 : minx;
	miny = miny < 0 ? 0 : miny;
	maxx = maxx > SCREEN_XSIZE ? SCREEN_XSIZE : maxx;
	maxy = maxy > SCREEN_YSIZE ? SCREEN_YSIZE : maxy;

	if (minx >= maxx || miny >= maxy)
		return;

	float invArea = 1.0f / area;

	// edge function
	// https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/rasterization-stage.html
	// edge(a, b, p)는 p에 대해 선형이므로 x가 1 증가하면 (b.y - a.y), y가 1 증가하면 -(b.x - a.x) 만큼 변한다.
	// 픽셀마다 edge()를 다시 계산하지 않고 덧셈으로 갱신한다.
	float A0 = p3.y - p2.y, B0 = -(p3.x - p2.x);
	float A1 = p1.y - p3.y, B1 = -(p1.x - p3.x);
	float A2 = p2.y - p1.y, B2 = -(p2.x - p1.x);

	Vec start((float)minx, (float)miny, 0, 1);
	float w0row = Raster::edge(p2, p3, start);
	float w1row = Raster::edge(p3, p1, start);
	float w2row = Raster::edge(p1, p2, start);

	for (int y = miny; y < maxy; y++)
	{
		float w0 = w0row;
		float w1 = w1row;
		float w2 = w2row;
		int idx = minx + y * SCREEN_XSIZE;

		bool draw = false;
		for (int x = minx; x < maxx; x++, idx++, w0 += A0, w1 += A1, w2 += A2)
		{
			// 점 p가 삼각형 내부에 있는지 확인
			// w0, w1, w2가 모두 양수이면 삼각형 내부에 있다.
			// w0, w1, w2는 각각 p1, p2, p3를 지나는 선분의 외적값이다.
			if (w0 >= 0 && w1 >= 0 && w2 >= 0)
			{
				draw = true;
				pixel(idx, w0 * invArea, w1 * invArea, w2 * invArea);
			}
			else if(draw == true)
				break;
		}

		w0row += B0;
		w1row += B1;
		w2row += B2;
	}
}

// 뒷면 깊이 패스 : 픽셀마다 가장 가까운 뒷면의 선형 깊이(w)를 기록한다.
// 닫힌 메시에서는 시선을 따라 앞면 -> 뒷면이 번갈아 나오므로
// (가장 가까운 뒷면 - 보이는 앞면)이 첫 번째 덩어리의 두께가 된다.
void Raster::drawBackDepth(const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3)
{
	// 정점 순서를 뒤집어 뒷면의 부호 면적을 양수로 만든다
	rasterize(v1, v3, v2, [&](int idx, float b0, float b1, float b2)
	{
		// rasterize에 넘긴 순서(v1, v3, v2)에 맞춘 가중치
		float w = 1.0f / (v1.rhw * b0 + v3.rhw * b1 + v2.rhw * b2);
		if (w < backW[idx])
			backW[idx] = w;
	});
}

void Raster::drawtriangle(Shader& shader, const ScreenVertex& v1, const ScreenVertex& v2, const ScreenVertex& v3)
{
	rasterize(v1, v2, v3, [&](int idx, float b0, float b1, float b2)
	{
		// early-z : 가려진 픽셀은 텍스처/라이팅 계산 전에 버린다
		float z = v1.z * b0 + v2.z * b1 + v3.z * b2;
		if (z >= zbuffer[idx])
			return;

		float w = 1.0f / (v1.rhw * b0 + v2.rhw * b1 + v3.rhw * b2);

		// 시선 방향 두께 (모델 크기로 정규화). 뒷면이 없으면(열린 메시) 불투명 처리
		float back = backW[idx];
		float thickness = back == FLT_MAX ? 1.0f : saturate((back - w) * shader.invModelSize);

#ifdef DRAW_THICKNESS
		int g = (int)((1.0f - thickness) * 255.f);
		writepixel(screenbuffer, zbuffer, idx, z, PACK_RGB(g, g, g));
#else
		Color albedo = shader.material.albedo;
		if (shader.material.useTexture)
		{
			float u = (v1.uv.u * b0 + v2.uv.u * b1 + v3.uv.u * b2) * w;
			float v = (v1.uv.v * b0 + v2.uv.v * b1 + v3.uv.v * b2) * w;
			albedo = albedo * readtexel(u, v);
		}

		Vec N = (v1.normal * b0 + v2.normal * b1 + v3.normal * b2) * w;
		N.norm();
		Vec W = (v1.worldpos * b0 + v2.worldpos * b1 + v3.worldpos * b2) * w;

		unsigned int color = shader.pixelShader(N, W, albedo, thickness);
		writepixel(screenbuffer, zbuffer, idx, z, (int)color);
#endif
	});
}

int Raster::gettexturepixel(int x, int y)
{
	x = x < 0 ? 0 : x;
	x = x >= texture->w ? texture->w - 1 : x;
	y = y < 0 ? 0 : y;
	y = y >= texture->h ? texture->h - 1 : y;

	return (int)texture->texels[y * texture->w + x];
}

Color Raster::readtexel(float u, float v)
{
#ifdef BILINEAR_TEXTURE
	float fx = u * texture->w;
	float fy = v * texture->h;
	float flx = floorf(fx);
	float fly = floorf(fy);

	// fmod 대신 소수부를 직접 계산
	float wu = fx - flx;
	float wv = fy - fly;

	int x0 = (int)flx;
	int y0 = (int)fly;
	int x1 = x0 + 1;
	int y1 = y0 + 1;

	int maxx = texture->w - 1;
	int maxy = texture->h - 1;
	x0 = x0 < 0 ? 0 : (x0 > maxx ? maxx : x0);
	x1 = x1 < 0 ? 0 : (x1 > maxx ? maxx : x1);
	y0 = y0 < 0 ? 0 : (y0 > maxy ? maxy : y0);
	y1 = y1 < 0 ? 0 : (y1 > maxy ? maxy : y1);

	const unsigned int* row0 = texture->texels + y0 * texture->w;
	const unsigned int* row1 = texture->texels + y1 * texture->w;
	unsigned int c00 = row0[x0];
	unsigned int c01 = row0[x1];
	unsigned int c10 = row1[x0];
	unsigned int c11 = row1[x1];

	// 0~255 -> 0~1 변환까지 가중치에 미리 곱해 둔다
	const float inv255 = 1.0f / 255.f;
	float w00 = (1.0f - wu) * (1.0f - wv) * inv255;
	float w01 = wu * (1.0f - wv) * inv255;
	float w10 = (1.0f - wu) * wv * inv255;
	float w11 = wu * wv * inv255;

	float r = UNPACK_R(c00) * w00 + UNPACK_R(c01) * w01 + UNPACK_R(c10) * w10 + UNPACK_R(c11) * w11;
	float g = UNPACK_G(c00) * w00 + UNPACK_G(c01) * w01 + UNPACK_G(c10) * w10 + UNPACK_G(c11) * w11;
	float b = UNPACK_B(c00) * w00 + UNPACK_B(c01) * w01 + UNPACK_B(c10) * w10 + UNPACK_B(c11) * w11;

	return Color(r, g, b);
#else
	int x = (int)(u * texture->w);
	int y = (int)(v * texture->h);
	return Color(gettexturepixel(x, y));
#endif
}


TEXTURE* Raster::loadtexture(const char* fname)
{
	FILE* fp = fopen(fname, "rb");

	BITMAPINFOHEADER bm;
	int i, off;
	if (fp == NULL)
		return NULL;
	fseek(fp, 10, SEEK_SET);

	fread(&off, 4, 1, fp);
	fread(&bm, 1, sizeof(bm), fp);
	fseek(fp, off, SEEK_SET);
	if (bm.biBitCount != 24)
	{
		fclose(fp);
		return NULL;
	}

	TEXTURE* pTexture = new TEXTURE;
	pTexture->w = bm.biWidth;
	pTexture->h = bm.biHeight;
	pTexture->pitch = bm.biWidth * 3;
	pTexture->image = new unsigned char[pTexture->h * pTexture->pitch];

	for (i = bm.biHeight - 1; i >= 0; i--)
	{
		fread(pTexture->image + i * pTexture->pitch, 1, pTexture->pitch, fp);
		fseek(fp, (4 - ((bm.biWidth * 3) & 3)) & 3, SEEK_CUR); // skip padding bytes
	}
	fclose(fp);

	// BGR 24bit -> PACK_RGB 32bit : 샘플링 시 바이트 단위 읽기/pack 생략
	pTexture->texels = new unsigned int[pTexture->w * pTexture->h];
	for (int y = 0; y < pTexture->h; y++)
	{
		const unsigned char* src = pTexture->image + y * pTexture->pitch;
		for (int x = 0; x < pTexture->w; x++)
		{
			unsigned int b = src[x * 3 + 0];
			unsigned int g = src[x * 3 + 1];
			unsigned int r = src[x * 3 + 2];
			pTexture->texels[y * pTexture->w + x] = PACK_RGB(r, g, b);
		}
	}

	return pTexture;
}

int Raster::getpoint(int x, int y)
{
	if (x >= SCREEN_XSIZE || x < 0) return 0;
	if (y >= SCREEN_YSIZE || y < 0) return 0;

	return screenbuffer[(int)x + (int)y * SCREEN_XSIZE];
}

void Raster::postprocess()
{
	for (int y = 0; y < SCREEN_YSIZE-1; y++)
	{
		for (int x = 0; x < SCREEN_XSIZE-1; x++)
		{
			float r, g, b;
			int c[2][2];

			c[0][0] = screenbuffer[x + y * SCREEN_XSIZE];
			c[0][1] = screenbuffer[(x+1) + y * SCREEN_XSIZE];
			c[1][0] = screenbuffer[x + (y+1) * SCREEN_XSIZE];
			c[1][1] = screenbuffer[(x+1) + (y+1) * SCREEN_XSIZE];

			r = UNPACK_R(c[0][0]) * 0.25f + UNPACK_R(c[0][1]) * 0.25f + UNPACK_R(c[1][0]) * 0.25f + UNPACK_R(c[1][1]) * 0.25f;
			g = UNPACK_G(c[0][0]) * 0.25f + UNPACK_G(c[0][1]) * 0.25f + UNPACK_G(c[1][0]) * 0.25f + UNPACK_G(c[1][1]) * 0.25f;
			b = UNPACK_B(c[0][0]) * 0.25f + UNPACK_B(c[0][1]) * 0.25f + UNPACK_B(c[1][0]) * 0.25f + UNPACK_B(c[1][1]) * 0.25f;

			int color = PACK_RGB((int)r, (int)g, (int)b);
			screenbuffer[x + y * SCREEN_XSIZE] = color;
		}
	}

}


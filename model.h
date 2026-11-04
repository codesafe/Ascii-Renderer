#ifndef MODEL_H
#define MODEL_H

#include "predef.h"


class Model
{
public:
	int vertexnum;
	int normalnum;
	int facenum;
	int uvnum;
	float size;		// bounding box 대각선 길이

	Vec* vertex;
	Vec* normal;
	UV *uv;
	Face* face;

	Model();
	~Model();

	bool LoadModel(const char* fname);
	Vec GetVertex(int idx);
	Vec GetNormal(int idx);
	UV GetUV(int idx);
};


#endif
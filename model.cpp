#include "predef.h"
#include "model.h"

Model::Model()
{
	vertexnum = 0;
	normalnum = 0;
	facenum = 0;
	uvnum = 0;
	vertex = nullptr;
	normal = nullptr;
	uv = nullptr;
	face = nullptr;
}

Model::~Model()
{
	delete[] vertex;
	delete[] normal;
	delete[] uv;
	delete[] face;
}


bool Model::LoadModel(const char* fname)
{
	char dummy[4];
	FILE* fp = fopen(fname, "rt");
	int i;
	if (fp == NULL)
		return false;

	// vertex
	int ret = fscanf(fp, "%d", &vertexnum);
	vertex = new Vec[vertexnum];
	for (i = 0; i < vertexnum; i++)
		ret = fscanf(fp, "%s %f %f %f", dummy, &vertex[i].x, &vertex[i].y, &vertex[i].z);

	// uv
	ret = fscanf(fp, "%d", &uvnum);
	uv = new UV[uvnum];
	for (i = 0; i < uvnum; i++)
		ret = fscanf(fp, "%s %f %f", dummy, &uv[i].u, &uv[i].v);

	// normal
	ret = fscanf(fp, "%d", &normalnum);
	normal = new Vec[normalnum];
	for (i = 0; i < normalnum; i++)
		ret = fscanf(fp, "%s %f %f %f", dummy, &normal[i].x, &normal[i].y, &normal[i].z);

	ret = fscanf(fp, "%d", &facenum);
	face = new Face[facenum * 3];
	for (i = 0; i < facenum * 3; i += 3)
	{
		int v0, v1, v2;
		int uv0, uv1, uv2;
		int n0, n1, n2;
		fscanf(fp, "%s %d/%d/%d %d/%d/%d %d/%d/%d",
			dummy, 
			&v0, &uv0, &n0, &v1, &uv1, &n1, &v2, &uv2, &n2 );

		face[i + 0].vertex = v0 - 1;
		face[i + 1].vertex = v1 - 1;
		face[i + 2].vertex = v2 - 1;

		face[i + 0].uv = uv0 - 1;
		face[i + 1].uv = uv1 - 1;
		face[i + 2].uv = uv2 - 1;

		face[i + 0].normal = n0 - 1;
		face[i + 1].normal = n1 - 1;
		face[i + 2].normal = n2 - 1;
	}


	fclose(fp);
	return true;
}

// XZ plane at height y, facing +Y. (div x div) grid of quads, 2 triangles each.
// Faces use the same winding as the OBJ files (CCW seen from the front).
void Model::CreatePlane(float cx, float cz, float halfsize, float y, int div, float uvscale)
{
	delete[] vertex;
	delete[] normal;
	delete[] uv;
	delete[] face;

	const int n = div + 1;
	vertexnum = n * n;
	uvnum = n * n;
	normalnum = 1;
	facenum = div * div * 2;

	vertex = new Vec[vertexnum];
	uv = new UV[uvnum];
	normal = new Vec[normalnum];
	face = new Face[facenum * 3];

	normal[0] = Vec(0, 1, 0, 0);

	const float size = halfsize * 2.0f;
	for (int j = 0; j < n; j++)
	{
		for (int i = 0; i < n; i++)
		{
			float s = (float)i / div;
			float t = (float)j / div;
			vertex[j * n + i] = Vec(cx - halfsize + s * size, y, cz - halfsize + t * size);
			uv[j * n + i].u = s * uvscale;
			uv[j * n + i].v = t * uvscale;
		}
	}

	int f = 0;
	for (int j = 0; j < div; j++)
	{
		for (int i = 0; i < div; i++)
		{
			int i00 = j * n + i;		// (x0, z0)
			int i10 = j * n + i + 1;	// (x1, z0)
			int i01 = (j + 1) * n + i;	// (x0, z1)
			int i11 = (j + 1) * n + i + 1;	// (x1, z1)

			const int tri[6] = { i00, i01, i11, i00, i11, i10 };
			for (int k = 0; k < 6; k++, f++)
			{
				face[f].vertex = tri[k];
				face[f].uv = tri[k];
				face[f].normal = 0;
			}
		}
	}
}

Vec Model::GetVertex(int idx)
{
	int v = face[idx].vertex;
	return vertex[v];
}

Vec Model::GetNormal(int idx)
{
	int v = face[idx].normal;
	return normal[v];
}

UV Model::GetUV(int idx)
{
	int v = face[idx].uv;
	return uv[v];
}
/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef ZEROCOMICO_E3D_MESH_H
#define ZEROCOMICO_E3D_MESH_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class Camera;
class BodyPart;
class MeshPart;
class Property;

struct MeshGroup {
	char materialName[32];
	int materialIndex;
	int firstIndexOffset;
	int faceCount;
};

struct NormalInfo {
	uint16 lightingFlags;
	uint16 padding;
	float inverseShareCount;
};

struct TriangleSortRecord {
	uint16 depthKey;
	uint16 materialIndex;
	uint32 indexOffset;
	Mesh *mesh;
};

class Mesh : public ObjectNode {
public:
	uint32 flags;
	uint32 lightingFlags;
	int litMask;
	int meshId;
	uint32 flags2;
	uint32 passFlags[3];
	int32 unk0050[2];
	int currentPass;
	int32 unk005C;
	int status;
	char subPrefix[16];
	BodyPart *boundPart;
	int32 vertexCount;
	int32 faceCount;
	int32 normalCount;
	float *vertices;
	float *normals;
	float *faceNormals;
	void *normalInfo;
	uint8 *vertexRunLengths;
	uint16 *faceVertexIndices;
	uint8 *faceFlags;
	uint16 *faceNormalIndices;
	float *faceUvs;
	void *triangleSortRecords;
	uint8 *outcodes;
	int32 groupCount;
	void *groups;
	void *projectedVertices[3];
	void *currentProjectedVertices;
	float *viewNormals;
	float *lightAccumulators;
	Matrix3 rotation;
	Vec3 position;
	Vec3 scale;
	Vec3 pivot;
	Vec3 loadedOffset;
	Vec3 scaledCenter;
	Vec3 boundCenter;
	float boundRadius;
	float boundRadiusSquared;
	Vec3 maxZ;
	Vec3 minZ;
	Vec3 midZ;
	Matrix3 workMatrix;
	Vec3 workTranslation;
	Matrix3 normalizedRotation;
	Vec3 projectedMin;
	Vec3 projectedMax;
	void *attachment;
	Mesh *morphPartnerA;
	Mesh *morphPartnerB;
	double morphWeight;
	float *backupVertices;
	List properties;
	int32 unk0208;
	char **userData;

	Mesh();
	virtual ~Mesh();

	virtual uint32 transformVertices(Scene *scene, Camera *camera);
	virtual int allocate(int newVertexCount, int newFaceCount, int newGroupCount);

	int reset();
	bool setBlend(Mesh *partnerA, Mesh *partnerB, double weight);
	bool applyBlend();
	int clearFlags(uint32 mask);
	uint32 *setFlags(uint32 mask);
	char *loadPayload(Scene *scene, void *payload);
	int computeBounds();
	int allocateNormalBuffers(int newVertexCount, int newNormalCount);
	int buildNormalInfo(Scene *scene);
	int computeNormals();
	int prepare(Scene *scene);
	void resetLightAccumulators();
	void updateTransform(Scene *scene, Camera *camera);
	double projectBounds(Camera *camera);
	int collectSortedTriangles(int *count, void *records);
	int readProperties(Scene *scene, Tokenizer *tokenizer);
	int computeFaceNormals();
	Mesh *clone(Scene *scene, const char *cloneName, char *prefix, Mesh *target);
	MeshPart *createPart(int kind, void *owner);
	static uint16 *makeBoundingBox(float *boxVertices, uint16 *boxIndices, float *minimum, float *maximum, int16 vertexBase);
	Property *findProperty(const char *propertyName);
	void *initProperties();
};

class MeshSprite {
public:
	Mesh *mesh;
	float width;
	float height;
	float unk000C[5];
	int useUvRect;
	float uvRect[4];

	int create(Mesh *source);
	double update(Scene *scene, Camera *camera);
};

class SkinBone {
public:
	char name[32];
	int tag;
	SkinBone *prev;
	SkinBone *next;
	Mesh *bone;
	Mesh *flesh;
	float *weights;

	void freeWeights();
	bool allocateWeights(int32 count);
	int applyToFlesh(Scene *scene, Camera *camera);
};

class Skin {
public:
	Mesh *flesh;
	float *normalsCopy;
	int32 boneCount;
	int32 unk000C;
	SkinBone *bones;
	SkinBone *lastBone;
	int32 unk0018[2];
	void *owner;

	double deform(Scene *scene, Camera *camera);
	uint32 updateNormals(Scene *scene, Camera *camera);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif

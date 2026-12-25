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

#ifndef ZEROCOMICO_E3D_CAMERA_LIGHT_H
#define ZEROCOMICO_E3D_CAMERA_LIGHT_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class BodyPart;
class Material;
class Mesh;
class Property;

class Camera : public ObjectNode {
public:
	uint32 flags;
	Vec3 source;
	Vec3 target;
	int32 field4C;
	int32 field50;
	int32 field54;
	int32 field58;
	int32 field5C;
	int32 field60;
	int32 field64;
	int32 field68;
	float roll;
	float fov;
	Matrix3 viewMatrix;
	float focal;
	float focalAspect;
	float aspect;
	float farDepth;
	float invFarDepth;
	float rangesFar;
	float fogStart;
	float fogEnd;
	Color3 fogColor;
	List properties;
	char **userData;

	Camera();

	virtual int applyDepthCue(Mesh *mesh);

	void destroyMembers();
	void *loadPayload(Scene *scene, void *payload);
	int parse(Scene *scene, Tokenizer *tokenizer);
	int updateView();
	int setProjection(float width, float height, float fieldOfView, float aspectRatio);
	Vec3 *unproject(Vec3 *out, int x, int y, int width, int height);
	int destroy();
	float *buildViewMatrix(float *eyePosition, float *targetPosition, float rollAngle);
	Camera *clone(Scene *scene, const char *cloneName, Camera *destination);
	BodyPart *createPart(const char *partName, int kind);
	Property *findProperty(const char *propertyName);
	void initProperties();
};

class Light : public ObjectNode {
public:
	uint32 flags;
	Color3 color;
	float multiplier;
	float nearRange;
	float farRange;
	float hotspot;
	float falloff;
	float factorRangeMin;
	float factorRangeMax;
	Material *litmapMaterial;
	int litmapMaterialIndex;
	int32 unk0060[2];
	int32 excludedCount;
	int excludedIds[4];
	Camera view;
	NodeList excludedMeshes;
	List properties;
	char **userData;

	Light();
	virtual ~Light();

	void destroyMembers();
	Light *clone(Scene *scene, const char *cloneName, Light *destination);
	static Material *getShadowMapMaterial(Scene *scene);
	static void maskAccumulator(float *accumulator, int mask);
	void *loadPayload(Scene *scene, void *payload);
	int parse(Scene *scene, Tokenizer *tokenizer);
	int illuminateMeshOmniAttenuated(Mesh *mesh, int mask, Matrix3 *matrix);
	int illuminateMeshOmni(Mesh *mesh, int mask, Matrix3 *matrix);
	int illuminateMeshSpotAttenuated(Mesh *mesh, int mask, Matrix3 *matrix);
	int illuminateMeshSpot(Mesh *mesh, int mask, Matrix3 *matrix);
	BodyPart *createPart(const char *partName, int kind);
	Property *findProperty(const char *propertyName);
	int initProperties();
};

class LightCache {
public:
	double invRange;
	double nearRange;
	double nearSquared;
	double farSquared;
	double invLengthCache;
	double unk0028;
	double hotHalfAngle;
	double fallHalfAngle;
	double cosHot;
	double cosFall;
	double invAngleDelta;
	Vec3 sourceLocal;
	Vec3 targetLocal;
	Vec3 direction;

	void init(Light *light, const Vec3 *source, const Vec3 *target, const Vec3 *directionVector);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif

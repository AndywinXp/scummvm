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
	uint32 _flags;
	Vec3 _source;
	Vec3 _target;
	float _roll;
	float _fov;
	Matrix3 _viewMatrix;
	float _focal;
	float _focalAspect;
	float _aspect;
	float _farDepth;
	float _invFarDepth;
	float _rangesFar;
	float _fogStart;
	float _fogEnd;
	Color3 _fogColor;
	List _properties;
	char **_userData;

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
	uint32 _flags;
	Color3 _color;
	float _multiplier;
	float _nearRange;
	float _farRange;
	float _hotspot;
	float _falloff;
	float _factorRangeMin;
	float _factorRangeMax;
	Material *_litmapMaterial;
	int _litmapMaterialIndex;
	int32 _excludedCount;
	int _excludedIds[4];
	Camera _view;
	NodeList _excludedMeshes;
	List _properties;
	char **_userData;

	Light();
	~Light() override;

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
	double _invRange = 0.0;
	double _nearRange = 0.0;
	double _nearSquared = 0.0;
	double _farSquared = 0.0;
	double _invLengthCache = 0.0;
	double _hotHalfAngle = 0.0;
	double _fallHalfAngle = 0.0;
	double _cosHot = 0.0;
	double _cosFall = 0.0;
	double _invAngleDelta = 0.0;
	Vec3 _sourceLocal;
	Vec3 _targetLocal;
	Vec3 _direction;

	void init(Light *light, const Vec3 *source, const Vec3 *target, const Vec3 *directionVector);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif

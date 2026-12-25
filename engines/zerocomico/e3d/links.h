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

#ifndef ZEROCOMICO_E3D_LINKS_H
#define ZEROCOMICO_E3D_LINKS_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"

namespace ZeroComico {
namespace E3d {

class List;
class Mesh;
class Scene;

class Property {
public:
	const char *name;
	void *unk4;
	Property *prev;
	Property *next;
	int typeCode;
	Property *source;
	void *value;
	float rangeMin;
	float rangeMax;
	int mode;
	int boolResult;
	float floatResult;
	int intResult;
	Vec3 vec3Result;
	Matrix3 matrixResult;

	Property(const char *propertyName, int propertyType, void *propertyValue);

	int *toBool(float low, float high);
	float *toFloat();
	int *toInt();
	Vec3 *toVec3();
	int *toRotation();
	int *convert(int targetType, float low, float high);
};

class PropertyLink : public Property {
public:
	static Property *resolveProperty(Scene *scene, List *properties, const char *name);
	static bool create(Scene *scene, List *properties, const char *targetName, char *modeText, const char *sourceName);
	uint32 step();
};

struct Morph {
	float frame;
	char meshName[40];
	Mesh *mesh;
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif

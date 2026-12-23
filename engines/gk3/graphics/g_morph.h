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

#ifndef GK3_GRAPHICS_G_MORPH_H
#define GK3_GRAPHICS_G_MORPH_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/notify.h"
#include "gk3/base/ptr_array.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class GAnim;
class GModel;

class GMorph : public GResource {
public:
	GMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform);
	~GMorph() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	int lock() override;
	int unlock() override;

	void start(const Notify *notify);
	void finish(int notify);
	void advance(int32 delta);
	void updateVertices();

	int32 getCurrentFrame() const { return _currentFrame; }
	int32 getFrameCount() const { return _frameCount; }

private:
	friend class GAnim;
	friend class Gk3Engine;

	GAnim *_anim;
	int32 _targetFrame;
	Matrix4x3 _transform;
	bool _hasTransform;
	int32 _currentFrame;
	int32 _frameCount;
	int32 _elapsed;
	Notify _endNotify;
	int32 _frameRate;
	bool _playing;
	Common::Array<GModel *> _models;
	Matrix4x3 *_meshInverseTransforms;
	Vec3 **_groupVertices;
	Vec3 **_groupStartVertices;
	Vec3 **_groupEndVertices;
	int32 *_groupVertexCounts;
	int32 *_groupMeshIndices;
	int32 _meshCount;
	int32 _groupCount;
};

class GMorphList : public PtrArray {
public:
	explicit GMorphList(int32 growStep);
	~GMorphList() override;

	void deleteItem(void *item) override;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MORPH_H

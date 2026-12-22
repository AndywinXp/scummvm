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

#ifndef GK3_GRAPHICS_G_MODEL_ACTION_H
#define GK3_GRAPHICS_G_MODEL_ACTION_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/decomposed_transform.h"

namespace Gk3 {

class GMesh;
class GModel;

class ActionTransformSlot {
public:
	ActionTransformSlot();
	virtual ~ActionTransformSlot();

	virtual void resetTransform();

	DecomposedTransform transform;
	int32 frame;
};

class ActionMeshPose {
public:
	ActionMeshPose();

	Vec3 scale;
	ActionTransformSlot from;
	ActionTransformSlot to;
};

class GModelAction {
public:
	GModelAction();
	explicit GModelAction(const char *name);
	GModelAction(const GModelAction &source);
	GModelAction(const GModelAction &source, const char *name);
	virtual ~GModelAction();

	virtual GModelAction *clone(const char *name);

	void reset();
	void resetPose();
	void setModel(GModel *model);
	const byte *getMeshChunk(const byte *frameData, int32 mesh);
	bool isMeshAnimated(int32 mesh);
	bool applyFrame(int32 frame);
	void applyMeshChunks(int32 mesh, const byte *start, const byte *end);
	void applyDeltas(int32 frame, int32 mesh, bool subtract);
	void blendFrame(float t);
	void blendMeshChunks(float t, int32 mesh, const byte *start, const byte *end);
	void blendVertexSet(float t, GMesh *mesh, const byte *payload);
	bool blendVertexDeltas(float t, GMesh *mesh, const byte *payload);
	void getMeshTransform(Matrix4x3 *out, int32 frame, int32 mesh);
	const byte *getFrameData(int32 frame);
	int openFile(Common::String *name);
	void readHeader(Common::String *name);
	void load();
	bool validate();
	bool validateMeshFrame(const byte *chunk, int32 frame);

	const char *getName() const { return _name; }
	int32 getFrameCount() const { return _frameCount; }
	int32 getMeshCount() const { return _meshCount; }
	GModel *getModel() const { return _model; }
	int32 getCurrentFrame() const { return _currentFrame; }
	float getBlendFactor() const { return _blendFactor; }

private:
	friend class GAnimAction;

	static void applyVertexSet(GMesh *mesh, const byte *payload);
	static bool addVertexDeltas(GMesh *mesh, const byte *payload);
	static bool subtractVertexDeltas(GMesh *mesh, const byte *payload);
	static float getVertexDelta(byte code);
	static float readPackedDelta(const byte *data);

	void initMembers();

	char _name[32];
	int _fileHandle;
	int _frameTableView;
	const byte *_frameOffsets;
	int32 _frameCount;
	int32 _meshCount;
	GModel *_model;
	int _frameMemHandle;
	int32 _lastMappedFrame;
	int32 _currentFrame;
	float _blendFactor;
	Common::Array<ActionMeshPose> _meshPoses;
	Common::Array<BoundingBox> _meshBounds;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MODEL_ACTION_H

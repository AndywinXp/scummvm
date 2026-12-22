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

#include "common/debug.h"
#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const uint32 kActionMagic = 0x41435448;
static const uint32 kActionVersion = 258;
static const uint32 kEngineFlagDisableVerifyAction = 0x200;

ActionTransformSlot::ActionTransformSlot() : frame(-1) {
}

ActionTransformSlot::~ActionTransformSlot() {
}

void ActionTransformSlot::resetTransform() {
	transform = DecomposedTransform();
	frame = -1;
}

ActionMeshPose::ActionMeshPose() {
	scale.x = 1.0f;
	scale.y = 1.0f;
	scale.z = 1.0f;
}

GModelAction::GModelAction() {
	initMembers();
	reset();
}

GModelAction::GModelAction(const char *name) {
	initMembers();
	reset();
	Gk3Engine::copyStringTruncating(_name, name, 32, -1);
	load();
}

GModelAction::GModelAction(const GModelAction &source) {
	initMembers();
	reset();
	Common::strlcpy(_name, source._name, 32);
	_currentFrame = source._currentFrame;
	_blendFactor = source._blendFactor;
	_meshPoses = source._meshPoses;
	_meshBounds = source._meshBounds;

	Common::String actionName(_name);

	readHeader(&actionName);
}

GModelAction::GModelAction(const GModelAction &source, const char *name) {
	initMembers();
	reset();
	Common::strlcpy(_name, name ? name : source._name, 32);
	_currentFrame = source._currentFrame;
	_blendFactor = source._blendFactor;
	_meshPoses = source._meshPoses;
	_meshBounds = source._meshBounds;

	Common::String actionName(source._name);

	readHeader(&actionName);
}

GModelAction::~GModelAction() {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (_frameTableView) {
		fileMgr->closeView(_frameTableView);
		_frameTableView = 0;
	}

	if (_frameMemHandle) {
		fileMgr->closeView(_frameMemHandle);
		_frameMemHandle = 0;
	}

	if (_fileHandle) {
		fileMgr->close(_fileHandle);
		_fileHandle = 0;
	}
}

GModelAction *GModelAction::clone(const char *name) {
	return new GModelAction(*this, name);
}

void GModelAction::initMembers() {
	_fileHandle = 0;
	_frameTableView = 0;
	_frameMemHandle = 0;
}

void GModelAction::reset() {
	_name[0] = 0;
	_frameOffsets = nullptr;
	_frameCount = 0;
	_meshCount = 0;
	_model = nullptr;
	_lastMappedFrame = -1;
	_currentFrame = -1;
	_blendFactor = 0.0f;
	_meshPoses.clear();
	_meshBounds.clear();
}

void GModelAction::resetPose() {
	_currentFrame = -1;

	for (int32 i = 0; i < _meshCount; i++) {
		ActionMeshPose *pose = &_meshPoses[i];

		pose->scale.x = 1.0f;
		pose->scale.y = 1.0f;
		pose->scale.z = 1.0f;
		pose->from.resetTransform();
		pose->to.resetTransform();
		_meshBounds[i] = BoundingBox();
	}
}

void GModelAction::setModel(GModel *model) {
	if (_model) {
		_model->touch();
		model->touch();
	}

	_model = model;
}

const byte *GModelAction::getMeshChunk(const byte *frameData, int32 mesh) {
	if (mesh < 0 || mesh >= _meshCount)
		return nullptr;

	const byte *result;
	int32 remaining = mesh + 1;

	do {
		result = frameData;
		remaining--;
		frameData += READ_LE_UINT32(frameData + 2) + 6;
	} while (remaining);

	return result;
}

bool GModelAction::isMeshAnimated(int32 mesh) {
	Matrix4x3 firstTransform;

	getMeshTransform(&firstTransform, 0, mesh);

	for (int32 frame = 1; frame < _frameCount; frame++) {
		const byte *chunk = getMeshChunk(getFrameData(frame), mesh);

		if (chunk) {
			const byte *end = chunk + READ_LE_UINT32(chunk + 2);
			const byte *entry = chunk + 6;

			if (entry < end) {
				while (true) {
					byte type = *entry;

					if (type == 0 || type == 1)
						return true;

					if (type == 2) {
						if (memcmp(entry + 5, &firstTransform, 48) != 0)
							return true;
					}

					entry += 5 + READ_LE_UINT32(entry + 1);

					if (entry >= end)
						break;
				}
			}
		}
	}

	return false;
}

bool GModelAction::applyFrame(int32 frame) {
	if (frame >= _frameCount)
		return false;

	_blendFactor = 0.0f;

	if (!frame)
		resetPose();

	GModelAction *applied = _model->_appliedAction;

	if (applied && frame && applied != this)
		g_engine->errorBox(Common::String::format("WARNING: Attempt to apply multiple actions.  Model=%s, prev action=%s, current action=%s", _model->getName(), applied->_name, _name));

	const byte *chunk = getFrameData(frame);

	for (int32 i = 0; i < _meshCount; i++) {
		const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;

		applyMeshChunks(i, chunk + 6, end);
		chunk = end;
	}

	_currentFrame = frame;
	_model->_appliedAction = this;
	return true;
}

void GModelAction::applyMeshChunks(int32 mesh, const byte *start, const byte *end) {
	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	int32 poseFrame = _currentFrame + 1;
	uint8 resultFlags = 0;

	if (start < end) {
		const byte *entry = start;

		while (true) {
			const byte *payload = entry + 5;

			switch (*entry) {
			case 0:
				applyVertexSet(meshPointer, payload);
				resultFlags |= 4;
				break;
			case 1:
				if (addVertexDeltas(meshPointer, payload))
					resultFlags |= 1;

				break;
			case 2: {
				Matrix4x3 matrix;

				memcpy(&matrix, payload, 48);
				_meshPoses[mesh].from.frame = poseFrame;
				_meshPoses[mesh].from.transform.fromMatrix(&matrix);
				meshPointer->_matrix = matrix;
				resultFlags |= 2;
				break;
			}
			case 3: {
				BoundingBox bounds;

				memcpy(&bounds, payload, 24);
				_meshBounds[mesh] = bounds;

				BoundingBox ordered;

				ordered.min = Vec3::minimum(bounds.min, bounds.max);
				ordered.max = Vec3::maximum(bounds.min, bounds.max);
				meshPointer->_box = ordered;
				break;
			}
			default:
				break;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	meshPointer->_flags |= resultFlags;
	meshPointer->_totalFlags |= resultFlags;
	_model->_dirtyFlags = 0xFFFFFFFF;
}

void GModelAction::applyDeltas(int32 frame, int32 mesh, bool subtract) {
	const byte *chunk = getMeshChunk(getFrameData(frame), mesh);

	if (!chunk)
		return;

	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	const byte *end = chunk + READ_LE_UINT32(chunk + 2);
	const byte *entry = chunk + 6;

	if (entry < end) {
		while (true) {
			if (*entry == 1) {
				if (subtract)
					subtractVertexDeltas(meshPointer, entry + 5);
				else
					addVertexDeltas(meshPointer, entry + 5);
			}

			entry += 5 + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}
}

void GModelAction::blendFrame(float t) {
	int32 frame = _currentFrame + 1;

	if (frame < _frameCount) {
		GModelAction *applied = _model->_appliedAction;

		if (applied && frame && applied != this)
			g_engine->errorBox(Common::String::format("WARNING: Attempt to apply multiple actions.  Model=%s, prev action=%s, current action=%s", _model->getName(), applied->_name, _name));

		const byte *chunk = getFrameData(frame);

		for (int32 i = 0; i < _meshCount; i++) {
			const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;

			blendMeshChunks(t, i, chunk + 6, end);
			chunk = end;
		}

		_model->_appliedAction = this;

		if (t < 1.0f) {
			_blendFactor = t;
		} else {
			_blendFactor = 0.0f;
			_currentFrame = _currentFrame + 1;
		}
	}
}

void GModelAction::blendMeshChunks(float t, int32 mesh, const byte *start, const byte *end) {
	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	int32 poseFrame = _currentFrame + 1;
	bool complete = t >= 1.0f;
	uint8 resultFlags = 0;

	if (start < end) {
		const byte *entry = start;

		while (true) {
			const byte *payload = entry + 5;

			switch (*entry) {
			case 0:
				blendVertexSet(t, meshPointer, payload);
				resultFlags |= 4;
				break;
			case 1:
				if (blendVertexDeltas(t, meshPointer, payload))
					resultFlags |= 1;

				break;
			case 2:
				if (complete) {
					Matrix4x3 matrix;

					memcpy(&matrix, payload, 48);
					meshPointer->_matrix = matrix;
					_meshPoses[mesh].from.frame = poseFrame;
					_meshPoses[mesh].from.transform.fromMatrix(&matrix);
					resultFlags |= 2;
				} else {
					ActionMeshPose *pose = &_meshPoses[mesh];

					if (pose->to.frame != poseFrame) {
						Matrix4x3 matrix;

						pose->to.frame = poseFrame;
						memcpy(&matrix, payload, 48);
						pose->to.transform.fromMatrix(&matrix);
					}

					Matrix4x3 blended;

					pose->from.transform.interpolateToMatrix(t, &pose->to.transform, &blended);
					meshPointer->_matrix = blended;
					resultFlags |= 2;
				}

				break;
			case 3: {
				BoundingBox bounds;

				memcpy(&bounds, payload, 24);

				BoundingBox ordered;

				ordered.min = Vec3::minimum(bounds.min, bounds.max);
				ordered.max = Vec3::maximum(bounds.min, bounds.max);

				if (complete) {
					_meshBounds[mesh] = bounds;
				} else {
					BoundingBox previous = _meshBounds[mesh];
					BoundingBox previousOrdered;

					previousOrdered.min = Vec3::minimum(previous.min, previous.max);
					previousOrdered.max = Vec3::maximum(previous.min, previous.max);
					ordered.min = Vec3::minimum(ordered.min, previousOrdered.min);
					ordered.max = Vec3::maximum(ordered.max, previousOrdered.max);
				}

				meshPointer->_box = ordered;
				break;
			}
			default:
				break;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	meshPointer->_flags |= resultFlags;
	meshPointer->_totalFlags |= resultFlags;
	_model->_dirtyFlags = 0xFFFFFFFF;
}

void GModelAction::blendVertexSet(float t, GMesh *mesh, const byte *payload) {
	float factor = t - _blendFactor;
	int32 count = READ_LE_UINT16(payload + 2);
	int32 group = READ_LE_UINT16(payload);
	Vec3 *vertices = mesh->getGroupVertexArray(group);
	const byte *source = payload + 4;

	if (count + 1 > mesh->getGroupVertexCount(group))
		debug(1, "GModelAction::blendVertexSet(): the original blends one vertex past the group; limited to %d", (int)count);

	for (int32 i = 0; i < count; i++) {
		float deltaX = READ_LE_FLOAT32(source);
		float deltaY = READ_LE_FLOAT32(source + 4);
		float deltaZ = READ_LE_FLOAT32(source + 8);

		vertices[i].x = factor * deltaX + vertices[i].x;
		vertices[i].y = factor * deltaY + vertices[i].y;
		vertices[i].z = factor * deltaZ + vertices[i].z;
		source += 12;
	}
}

bool GModelAction::blendVertexDeltas(float t, GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	float factor = t - _blendFactor;
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			float deltaZ = getVertexDelta(data[2]);
			float deltaY = getVertexDelta(data[1]);
			float deltaX = getVertexDelta(data[0]);

			data += 3;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
			result = true;
		} else if (code == 2) {
			float deltaZ = readPackedDelta(data + 4);
			float deltaY = readPackedDelta(data + 2);
			float deltaX = readPackedDelta(data);

			data += 6;
			result = true;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
		} else if (code == 3) {
			float deltaX = READ_LE_FLOAT32(data);
			float deltaY = READ_LE_FLOAT32(data + 4);
			float deltaZ = READ_LE_FLOAT32(data + 8);

			data += 12;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
			result = true;
		}
	}

	return result;
}

void GModelAction::getMeshTransform(Matrix4x3 *out, int32 frame, int32 mesh) {
	if (frame >= _frameCount)
		frame = _frameCount - 1;

	while (true) {
		const byte *chunk = getFrameData(frame);
		const byte *entry = nullptr;
		const byte *end = nullptr;

		for (int32 i = 0; i < _meshCount; i++) {
			const byte *start = chunk + 6;

			end = start + READ_LE_UINT32(chunk + 2);

			if (i == mesh) {
				entry = start;
				break;
			}

			chunk = end;
		}

		if (entry && entry < end) {
			bool found = false;

			while (true) {
				if (*entry == 2) {
					memcpy(out, entry + 5, 48);
					found = true;
					break;
				}

				entry += 5 + READ_LE_UINT32(entry + 1);

				if (entry >= end)
					break;
			}

			if (found)
				return;
		}

		frame--;

		if (frame < 0)
			error("Mesh %d not found in action %s", mesh, _name);
	}
}

const byte *GModelAction::getFrameData(int32 frame) {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (frame > _lastMappedFrame) {
		int32 size = -1;

		_lastMappedFrame = frame;

		if (frame < _frameCount - 1)
			size = READ_LE_INT32(_frameOffsets + 4 * (frame + 1));

		if (_frameMemHandle) {
			fileMgr->closeView(_frameMemHandle);
			_frameMemHandle = 0;
		}

		int viewStorage = 0;

		_frameMemHandle = *fileMgr->createView(&viewStorage, _fileHandle, 0, size);
	}

	if (!_frameMemHandle)
		error("GModelAction::GetFrameData(%d) '%s' has a NULL m_FrameMemHandle\nLast Mapped Frame(%d)", frame, _name, _lastMappedFrame);

	return static_cast<const byte *>(fileMgr->getViewPointer(_frameMemHandle, nullptr)) + READ_LE_INT32(_frameOffsets + 4 * frame);
}

int GModelAction::openFile(Common::String *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;

	*name += ".act";
	_fileHandle = *fileMgr->open(&handleStorage, name->c_str(), 1);

	if (!_fileHandle) {
		g_engine->reportMissingResource("Model action", name->c_str());
		*name = "default";
		*name += ".act";
		_fileHandle = *fileMgr->open(&handleStorage, name->c_str(), 1);
	}

	return _fileHandle;
}

void GModelAction::readHeader(Common::String *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (!openFile(name))
		error("Error opening %s", name->c_str());

	int viewStorage = 0;
	int headerView = *fileMgr->createView(&viewStorage, _fileHandle, 0, 52);
	const byte *header = static_cast<const byte *>(fileMgr->getViewPointer(headerView, nullptr));

	if (READ_LE_UINT32(header) != kActionMagic)
		g_engine->fatalReadError(name->c_str());

	uint32 version = READ_LE_UINT32(header + 4);

	if (version != kActionVersion)
		error("Action %s uses an unrecognized file version %d.%02d.  Expected: %d.%02d", _name, (int)(version >> 8), (int)(uint8)version, 1, 2);

	_frameCount = READ_LE_INT32(header + 8);
	_meshCount = READ_LE_INT32(header + 12);

	int modelHandle = g_engine->findOrCreateModelHandle(reinterpret_cast<const char *>(header + 20), -1, 0);

	_model = g_engine->getModel(modelHandle);
	_frameTableView = *fileMgr->createView(&viewStorage, _fileHandle, 52, 4 * _frameCount);
	_frameOffsets = static_cast<const byte *>(fileMgr->getViewPointer(_frameTableView, nullptr));

	if (headerView)
		fileMgr->closeView(headerView);
}

void GModelAction::load() {
	Common::String actionName(_name);

	readHeader(&actionName);
	_meshPoses.resize(_meshCount);
	_meshBounds.resize(_meshCount);
	resetPose();

	if ((g_engine->getEngineFlags() & kEngineFlagDisableVerifyAction) == 0 && !validate())
		error("Action %s does not match model (or is corrupt).  Please see error log for more info.", actionName.c_str());
}

bool GModelAction::validate() {
	bool result = true;

	_model->touch();

	if (_model->_meshCount != _meshCount) {
		_model->touch();
		warning("Action %s: expected %d meshes, model has %d meshes", _name, _meshCount, _model->_meshCount);
		return false;
	}

	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, _fileHandle, 0, -1);
	const byte *base = static_cast<const byte *>(fileMgr->getViewPointer(view, nullptr));
	const byte *cursor = base + 4 * _frameCount + 52;

	for (int32 frame = 0; frame < _frameCount; frame++) {
		if (READ_LE_INT32(_frameOffsets + 4 * frame) != cursor - base) {
			warning("Action %s: invalid frame offset", _name);
			result = false;
			break;
		}

		int32 mesh = 0;

		if (_meshCount > 0) {
			bool mismatch = false;

			while (true) {
				if (mesh != READ_LE_UINT16(cursor)) {
					mismatch = true;
					break;
				}

				if (!validateMeshFrame(cursor, frame)) {
					result = false;
					break;
				}

				mesh++;
				cursor += READ_LE_UINT32(cursor + 2) + 6;

				if (mesh >= _meshCount)
					break;
			}

			if (mismatch) {
				if (view)
					fileMgr->closeView(view);

				return false;
			}
		}
	}

	if (view)
		fileMgr->closeView(view);

	return result;
}

bool GModelAction::validateMeshFrame(const byte *chunk, int32 frame) {
	_model->touch();

	int32 meshIndex = READ_LE_UINT16(chunk);
	GMesh *mesh = _model->_meshes[meshIndex];
	const byte *entry = chunk + 6;
	const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;
	int32 groupChunkCount = 0;
	bool hasTrailingGroup = false;

	if (!frame) {
		for (int32 i = 0; i < mesh->getGroupCount(); i++) {
			if ((mesh->getGroup(i)->getFlags() & 4) != 0) {
				hasTrailingGroup = true;
				break;
			}
		}
	}

	if (entry < end) {
		while (true) {
			byte type = *entry;
			const byte *payload = entry + 5;

			if (type == 0 || type == 1) {
				uint16 group = READ_LE_UINT16(payload);

				if (group >= mesh->getGroupCount()) {
					warning("Action %s: invalid group index in mesh %d", _name, meshIndex);
					return false;
				}

				if (READ_LE_UINT16(payload + 2) != mesh->getGroupVertexCount(group)) {
					warning("Action %s: expected %d verts in mesh/group %d/%d, model has %d verts", _name, (int)READ_LE_UINT16(payload + 2), meshIndex, (int)group, (int)mesh->getGroupVertexCount(group));
					return false;
				}

				if (type == 0)
					groupChunkCount++;
			} else if (type != 2 && type != 3) {
				return false;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	if (frame)
		return entry == end;

	if (!hasTrailingGroup)
		return entry == end;

	if (groupChunkCount == mesh->getGroupCount())
		return entry == end;

	warning("Action %s: frame 0 group chunks mismatch in mesh %d. Found %d, expecting %d", _name, meshIndex, groupChunkCount, mesh->getGroupCount());
	return false;
}

void GModelAction::applyVertexSet(GMesh *mesh, const byte *payload) {
	int32 group = READ_LE_UINT16(payload);
	int32 count = READ_LE_UINT16(payload + 2);

	memcpy(mesh->getGroupVertexArray(group), payload + 4, 12 * count);
}

bool GModelAction::addVertexDeltas(GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			vertices[i].x = getVertexDelta(data[0]) + vertices[i].x;
			vertices[i].y = getVertexDelta(data[1]) + vertices[i].y;
			vertices[i].z = getVertexDelta(data[2]) + vertices[i].z;
			data += 3;
			result = true;
		} else if (code == 2) {
			vertices[i].x = readPackedDelta(data) + vertices[i].x;
			vertices[i].y = readPackedDelta(data + 2) + vertices[i].y;
			vertices[i].z = readPackedDelta(data + 4) + vertices[i].z;
			data += 6;
			result = true;
		} else if (code == 3) {
			vertices[i].x = READ_LE_FLOAT32(data) + vertices[i].x;
			vertices[i].y = READ_LE_FLOAT32(data + 4) + vertices[i].y;
			vertices[i].z = READ_LE_FLOAT32(data + 8) + vertices[i].z;
			data += 12;
			result = true;
		}
	}

	return result;
}

bool GModelAction::subtractVertexDeltas(GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			vertices[i].x = vertices[i].x - getVertexDelta(data[0]);
			vertices[i].y = vertices[i].y - getVertexDelta(data[1]);
			vertices[i].z = vertices[i].z - getVertexDelta(data[2]);
			data += 3;
			result = true;
		} else if (code == 2) {
			vertices[i].x = vertices[i].x - readPackedDelta(data);
			vertices[i].y = vertices[i].y - readPackedDelta(data + 2);
			vertices[i].z = vertices[i].z - readPackedDelta(data + 4);
			data += 6;
			result = true;
		} else if (code == 3) {
			vertices[i].x = vertices[i].x - READ_LE_FLOAT32(data);
			vertices[i].y = vertices[i].y - READ_LE_FLOAT32(data + 4);
			vertices[i].z = vertices[i].z - READ_LE_FLOAT32(data + 8);
			data += 12;
			result = true;
		}
	}

	return result;
}

float GModelAction::getVertexDelta(byte code) {
	double value = (double)(code & 0x1F) * 0.03125 + (double)((code >> 5) & 3);

	if ((code & 0x80) != 0)
		value = -value;

	return value;
}

float GModelAction::readPackedDelta(const byte *data) {
	uint16 packed = READ_LE_UINT16(data);
	double value = (double)(uint8)packed * 0.00390625 + (double)((packed >> 8) & 0x7F);

	if ((packed & 0x8000) != 0)
		value = -value;

	return value;
}

} // End of namespace Gk3

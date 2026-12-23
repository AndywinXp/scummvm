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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/constrainer.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/primitive.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/primitive_owner.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_dirty_collector.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/model_rect_recorder.h"
#include "gk3/graphics/plane.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_spec.h"
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const char *const kPrimitiveTypeNames[8] = {
	"3DPoint", "3DAngle", "2DPoint", "2DAngle", "2DRadius", "Rect", "Box", "2D_Line"
};

Primitive::Primitive(int type) : Subject(), _colorNormal(0), _colorSelected(0), _secondaryColorNormal(0), _secondaryColorSelected(0), _hoverBrightness(0.0f), _secondaryHoverBrightness(0.0f), _modelHandle(0), _owner(nullptr), _selected(false), _hovered(false), _constrainer(nullptr) {
	_position.x = 0.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
	_rotation.x = 0.0f;
	_rotation.y = 0.0f;
	_rotation.z = 0.0f;
	_scale.x = 1.0f;
	_scale.y = 1.0f;
	_scale.z = 1.0f;

	if (type < 0 || type > 7) {
		warning("Primitive::Primitive(): type %d is outside the 8 primitive types", type);
		type = 0;
	}

	const char *typeName = kPrimitiveTypeNames[type];
	int32 *counters = g_engine->getPrimitiveTypeCounters();
	int32 counter = counters[type];

	counters[type] = counter + 1;

	Common::String cloneName = Common::String::format("%s#%d", typeName, counter);
	Common::String sourceName = Common::String::format("%s%s", "Primitive", typeName);
	int sourceModel = g_engine->findOrCreateModel(sourceName.c_str(), -1, 0);

	_modelHandle = g_engine->cloneModel(sourceModel, cloneName.c_str());
	g_engine->lockModel(_modelHandle);

	GModelX *model = static_cast<GModelX *>(g_engine->getModel(_modelHandle));

	model->_dirtyFlags |= 2;
	model->_fixedLighting = true;

	if (model->_ambientRange != 0.3f) {
		model->_ambientRange = 0.3f;
		model->_dirtyFlags |= 2;
	}

	if (model->_swAmbientRange != 0.3f) {
		model->_swAmbientRange = 0.3f;
		model->_dirtyFlags |= 2;
	}

	if ((g_engine->getRenderOptionFlags() & 2) != 0 && (g_engine->isSoftwareRenderer() || g_engine->getHwDeviceInfo()->caps.shaders[kShaderTexMod2xDiffuse].supported)) {
		model->setLightColor(&Vec3::one);
	} else {
		Vec3 halfLight;

		Vector3::multiply(&halfLight.x, &Vec3::one.x, 0.5f);
		model->setLightColor(&halfLight);
	}

	model->touch();

	int32 meshCount = model->_meshCount;
	for (int32 meshIndex = 0; meshIndex < meshCount; meshIndex++) {
		model->touch();

		GMesh *mesh = model->_meshes[meshIndex];
		int32 groupCount = mesh->getGroupCount();
		for (int32 groupIndex = 0; groupIndex < groupCount; groupIndex++) {
			GMeshGroup *group = mesh->getGroup(groupIndex);
			Common::Pair<int, int> ref(meshIndex, groupIndex);

			group->_flags |= 2;

			if (group->_color == 16776960)
				_selfColorRefs.push_back(ref);
			else if (!group->_color)
				_secondaryColorRefs.push_back(ref);

			GTexture *texture = group->_texture;
			if (texture && Gk3Engine::stringsEqualIgnoreCase(texture->getName(), "Primitive")) {
				_texturedFaceRefs.push_back(ref);
				_faceVertexFlags.push_back(Common::Array<int>());

				Common::Array<int> &faceFlags = _faceVertexFlags[_faceVertexFlags.size() - 1];
				uint16 vertexCount = group->_vertexCount;
				for (uint16 vertex = 0; vertex < vertexCount; vertex++) {
					int bits = 0;

					if (fabs(group->_uvs[vertex].x - 1.0) >= 0.000001f) {
						if (fabs(group->_uvs[vertex].x - -1.0) < 0.000001f)
							bits = 1;
					} else {
						bits = 3;
					}

					if (fabs(group->_uvs[vertex].y - 1.0) >= 0.000001f) {
						if (fabs(group->_uvs[vertex].y - -1.0) < 0.000001f)
							bits |= 4;
					} else {
						bits |= 0xC;
					}

					if (bits) {
						int entry = ((uint16)bits << 16) | vertex;

						faceFlags.push_back(entry);
					}
				}
			}
		}
	}

	setPrimaryColors(200, 51200, 1.25f, true, false);
	setSecondaryColors(0, 0xFFFFFF, 1.25f, true, false);
}

Primitive::~Primitive() {
	setVisible(false);
	g_engine->unlockModel(_modelHandle);
	g_engine->getModelTable()->destroy(g_engine->getModel(_modelHandle));
	delete _constrainer;
	_constrainer = nullptr;
	_textureHandle.release();
}

Common::String Primitive::getModelName() {
	return g_engine->getModelName(_modelHandle);
}

Vec3 Primitive::getCenter() {
	BoundingBox *box = g_engine->getModelBoundingBox(_modelHandle);
	Vector3 pair[2];
	float center[3];
	Vec3 result;

	pair[0].x = box->min.x;
	pair[0].y = box->min.y;
	pair[0].z = box->min.z;
	pair[1].x = box->max.x;
	pair[1].y = box->max.y;
	pair[1].z = box->max.z;
	pair[0].midpointOfPair(center);
	result.x = center[0];
	result.y = center[1];
	result.z = center[2];
	return result;
}

void Primitive::setPrimaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force) {
	if (force || _colorNormal != normal || _colorSelected != selected || _hoverBrightness != hoverBrightness) {
		_colorNormal = normal;
		_colorSelected = selected;
		_hoverBrightness = hoverBrightness;

		if (refresh)
			refreshColors();
	}
}

void Primitive::setSecondaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force) {
	if (force || _secondaryColorNormal != normal || _secondaryColorSelected != selected || _secondaryHoverBrightness != hoverBrightness) {
		_secondaryColorNormal = normal;
		_secondaryColorSelected = selected;
		_secondaryHoverBrightness = hoverBrightness;

		if (refresh)
			refreshColors();
	}
}

void Primitive::applyTexture(int texture, uint8 textureFlag, int unused) {
	if (texture != _textureHandle.getHandle()) {
		_textureHandle.assign(0);
		setUVScale(1.0f, 1.0f);
	}

	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < _texturedFaceRefs.size(); i++)
		model->setGroupTexture(_texturedFaceRefs[i].first, _texturedFaceRefs[i].second, texture);

	GTexture *textureObject = g_engine->getTexture(texture);

	textureObject->touch();

	int surfaceCount = textureObject->getSurfaceCount();
	for (int surface = 0; surface < surfaceCount; surface++)
		textureObject->getSurface(surface)->setTextureFlag(textureFlag);
}

void Primitive::setSprite(int handle, uint8 textureFlag, int unused) {
	const Point *spriteSize = g_engine->getSpriteSize(handle);
	int32 spriteWidth = spriteSize->x;
	int32 spriteHeight = spriteSize->y;
	int32 textureWidth = nextPowerOfTwo(spriteWidth);
	int32 textureHeight = nextPowerOfTwo(spriteHeight);

	_textureHandle.create(textureWidth, textureHeight);

	Point textureSize = g_engine->getTextureSize(_textureHandle.getHandle());

	textureWidth = textureSize.x;
	textureHeight = textureSize.y;

	int32 shiftX = Gk3Engine::highestSetBit(spriteWidth) - Gk3Engine::highestSetBit(textureWidth);
	if (shiftX <= 0)
		shiftX = 0;

	int32 shiftY = Gk3Engine::highestSetBit(spriteHeight) - Gk3Engine::highestSetBit(textureHeight);
	if (shiftY <= 0)
		shiftY = 0;

	int32 scaledHeight = spriteHeight >> shiftY;
	Rect destinationRect(0, textureHeight - scaledHeight, spriteWidth >> shiftX, textureHeight);
	Rect sourceRect(0, 0, spriteWidth, spriteHeight);
	GSurface *spriteSurface = g_engine->getSpriteObject(handle)->getSurface();
	GSurface *textureSurface = g_engine->getTexture(_textureHandle.getHandle())->getSurface(0);

	textureSurface->stretchBlit(spriteSurface, &destinationRect, &sourceRect);

	float u = (float)((double)spriteWidth / (double)textureWidth);
	float v = (float)((double)spriteHeight / (double)textureHeight);

	setUVScale(u, v);
	applyTexture(_textureHandle.getHandle(), textureFlag, unused);
	g_engine->refreshModelTexture(_modelHandle, _textureHandle.getHandle());
}

void Primitive::setConstrainer(Constrainer *constrainer) {
	delete _constrainer;
	_constrainer = constrainer;
}

bool Primitive::applyConstrainer() {
	if (_constrainer)
		return _constrainer->constrain(&_position.x, &_rotation.x, &_scale.x);

	return false;
}

void Primitive::setVisible(bool visible) {
	if (!visible && g_engine->isModelVisible(_modelHandle))
		g_engine->addDirtyRect(getScreenRect());

	g_engine->setModelVisible(_modelHandle, visible);
}

const Rect *Primitive::getScreenRect() {
	if (_modelHandle)
		return static_cast<GModelX *>(g_engine->getModel(_modelHandle))->getDirtyRect(g_engine->getPreviousBuffer());

	return &Rect::zero;
}

void Primitive::updateTransform(bool notify) {
	applyConstrainer();

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.scale(_scale.x, _scale.y, _scale.z);
	matrix.rotateX(_rotation.x);
	matrix.rotateZ(_rotation.z);
	matrix.rotateY(_rotation.y);
	matrix.translateX = _position.x;
	matrix.translateY = _position.y;
	matrix.translateZ = _position.z;
	g_engine->setModelTransform(_modelHandle, &matrix, -1);

	if (notify)
		notifyObservers();
}

void Primitive::refreshColors() {
	applyColors(_colorNormal, _colorSelected, _hoverBrightness, &_selfColorRefs);
	applyColors(_secondaryColorNormal, _secondaryColorSelected, _secondaryHoverBrightness, &_secondaryColorRefs);
}

void Primitive::applyColors(int normal, int selected, float hoverBrightness, const Common::Array<Common::Pair<int, int> > *refs) {
	uint32 color = _selected ? (uint32)selected : (uint32)normal;

	if (_hovered) {
		int64 red = (int64)((double)(color & 0xFF) * hoverBrightness);
		int64 green = (int64)((double)((color >> 8) & 0xFF) * hoverBrightness);
		int64 blue = (int64)((double)((color >> 16) & 0xFF) * hoverBrightness);

		if (red < 0)
			red = 0;
		else if (red > 255)
			red = 255;

		if (green < 0)
			green = 0;
		else if (green > 255)
			green = 255;

		if (blue < 0)
			blue = 0;
		else if (blue > 255)
			blue = 255;

		color = (uint32)red | ((uint32)green << 8) | ((uint32)blue << 16);
	}

	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < refs->size(); i++) {
		model->touch();
		model->_meshes[(*refs)[i].first]->getGroup((*refs)[i].second)->_color = color;
		model->_dirtyFlags |= 2;
	}
}

void Primitive::setUVScale(float u, float v) {
	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < _texturedFaceRefs.size(); i++) {
		model->touch();

		GMeshGroup *group = model->_meshes[_texturedFaceRefs[i].first]->getGroup(_texturedFaceRefs[i].second);
		const Common::Array<int> &faceFlags = _faceVertexFlags[i];
		for (uint32 entry = 0; entry < faceFlags.size(); entry++) {
			int bits = (faceFlags[entry] >> 16) & 0xFFFF;
			Vec2 *uv = &group->_uvs[faceFlags[entry] & 0xFFFF];

			if ((bits & 3) == 3)
				uv->x = u;
			else if ((bits & 1) == 1)
				uv->x = -u;

			if ((bits & 0xC) == 0xC)
				uv->y = v;
			else if ((bits & 4) == 4)
				uv->y = -v;
		}

		model->_dirtyFlags |= 2;
	}
}

void Primitive::setRotation(const Vec3 *angles, bool update, bool notify) {
	float normalized[3];

	Vector3::normalizeAngles(normalized, angles->x, angles->y, angles->z);
	_rotation.x = normalized[0];
	_rotation.y = normalized[1];
	_rotation.z = normalized[2];

	if (update)
		updateTransform(notify);
}

bool Primitive::pickPoint(const Point *screenPoint, Vec3 *hit) {
	const Rect *rect = getScreenRect();
	if (rect->left <= screenPoint->x && rect->top <= screenPoint->y && screenPoint->x < rect->right && screenPoint->y < rect->bottom && g_engine->pickModel(&_modelHandle, 1, screenPoint, hit))
		return true;

	return false;
}

uint32 Primitive::nextPowerOfTwo(uint32 value) {
	if (!value)
		return 1;

	if (((value - 1) & value) != 0)
		return 2 << Gk3Engine::highestSetBit(value);

	return value;
}

PrimitiveOwner::PrimitiveOwner() {
	ClassInfo::registerObject("PrimitiveOwner", this);
}

PrimitiveOwner::PrimitiveOwner(int dynamicCtor) {
	ClassInfo::registerObject("PrimitiveOwner", this);
}

PrimitiveOwner::~PrimitiveOwner() {
	ClassInfo::unregisterObject("PrimitiveOwner", this);
}

ClassInfo *PrimitiveOwner::initClassInfo() {
	return new ClassInfo("PrimitiveOwner", 1, 4, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

PrimitiveMgr::PrimitiveMgr() : ParentControl(g_engine->getScreenRectCopy3()), GNotifyTarget(), _hovered(nullptr), _dragTarget(nullptr), _contextMenu(nullptr), _lastHit(nullptr) {
	ClassInfo::registerObject("PrimitiveMgr", this);

	_dragOffset.x = 0.0f;
	_dragOffset.y = 0.0f;
	_dragOffset.z = 0.0f;
	_lockedDragUtil.setControl(this);
}

PrimitiveMgr::PrimitiveMgr(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _hovered(nullptr), _dragTarget(nullptr), _contextMenu(nullptr), _lastHit(nullptr) {
	ClassInfo::registerObject("PrimitiveMgr", this);

	_dragOffset.x = 0.0f;
	_dragOffset.y = 0.0f;
	_dragOffset.z = 0.0f;
}

PrimitiveMgr::~PrimitiveMgr() {
	ClassInfo::unregisterObject("PrimitiveMgr", this);

	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		if (it->second && it->first)
			delete it->first;
	}
}

ClassInfo *PrimitiveMgr::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("PrimitiveMgr", 1, 268, 500, reinterpret_cast<CreateInstanceFunction>(&PrimitiveMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&PrimitiveMgr::serializeFieldsCallback), nullptr, 2, parents);
}

void *PrimitiveMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PrimitiveMgr", kInstanceKindHeap);
}

PrimitiveMgr *PrimitiveMgr::createInstance() {
	return new PrimitiveMgr(0);
}

void PrimitiveMgr::serializeFieldsCallback(PrimitiveMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PrimitiveMgr::serializeFields(Persist *persist, int version) {
	Persist::persistVec3(persist, "mDragOffset", &_dragOffset, &Vec3::zero);
	persist->persistInstanceReference("mContextMenu", (void **)&_contextMenu, ClassInfo::findByName("Menu"));
	persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "PrimitiveMgr");

	if (!persist->isSaving()) {
		_hovered = nullptr;
		_dragTarget = nullptr;
		_lastHit = nullptr;
	}
}

void PrimitiveMgr::addPrimitive(Primitive *primitive, bool owned) {
	_primitives.push_back(Common::Pair<Primitive *, bool>(primitive, owned));
}

void PrimitiveMgr::removePrimitive(Primitive *primitive) {
	PrimitiveList::iterator it = _primitives.begin();
	while (it != _primitives.end() && it->first != primitive)
		++it;

	if (it == _primitives.end()) {
		warning("PrimitiveMgr::removePrimitive(): the primitive is not in the list");
		return;
	}

	if (it->second && it->first)
		delete it->first;

	_primitives.erase(it);

	if (_hovered == primitive) {
		_hovered = nullptr;
		updateToolTipAndCursor();
	}

	if (_dragTarget == primitive)
		_dragTarget = nullptr;
}

void PrimitiveMgr::setSelection(Primitive *primitive, int mode) {
	bool selected = false;

	if (mode == 1)
		selected = true;
	else if (mode == 2)
		selected = !primitive->isSelected();

	if (primitive->isSelected() != selected) {
		primitive->setSelected(selected);
		primitive->refreshColors();
	}
}

void PrimitiveMgr::selectAll() {
	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it)
		setSelection(it->first, 1);
}

void PrimitiveMgr::deselectAll() {
	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it)
		setSelection(it->first, 0);
}

void PrimitiveMgr::invertSelection() {
	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it)
		setSelection(it->first, 2);
}

void PrimitiveMgr::setAllVisible(bool visible) {
	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it)
		it->first->setVisible(visible);
}

Primitive *PrimitiveMgr::findPrimitiveAt(const Point *point, Vec3 *hit) {
	if (_primitives.empty())
		return nullptr;

	Common::Array<int> handles;

	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		const Rect *rect = it->first->getScreenRect();
		if (rect->left <= point->x && rect->top <= point->y && point->x < rect->right && point->y < rect->bottom)
			handles.push_back(it->first->getModelHandle());
	}

	Primitive *result = nullptr;

	if (!handles.empty()) {
		int picked = g_engine->pickModel(&handles[0], handles.size(), point, hit);
		if (picked) {
			for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
				if (it->first->getModelHandle() == picked)
					result = it->first;
			}
		}
	}

	return result;
}

void PrimitiveMgr::addModelsToViewport(ModelDirtyCollector *collector) {
	Common::Array<int> handles;

	if (getModelHandles(&handles)) {
		for (uint32 i = 0; i < handles.size(); i++)
			collector->addHandle(handles[i], false);
	}
}

void PrimitiveMgr::removeModelsFromViewport(ModelRectRecorder *recorder) {
	Common::Array<int> handles;

	if (getModelHandles(&handles)) {
		ModelDrawState *drawState = g_engine->getModelDrawState();
		int shadeMode = drawState->curModelShadeMode;

		if (drawState->curModelShadeMode >= 5)
			drawState->curModelShadeMode = 4;

		for (uint32 i = 0; i < handles.size(); i++)
			recorder->recordHandle(handles[i]);

		drawState->curModelShadeMode = shadeMode;
	}
}

void PrimitiveMgr::setVisible(bool visible) {
	ParentControl::setVisible(visible);

	if (visible) {
		GMouse::instance();

		Point mouse;

		g_engine->getMousePosition(&mouse);
		updateHover(&mouse, 0);
	}
}

void PrimitiveMgr::onNotifyTarget(int code) {
	if (code == 0) {
		if (!_lastHit)
			return;

		if (!_lastHit->isSelected()) {
			_lastHit->setSelected(true);
			_lastHit->refreshColors();
		}

		_lastHit = nullptr;
	} else if (code == 1) {
		if (!_lastHit)
			return;

		if (_lastHit->isSelected()) {
			_lastHit->setSelected(false);
			_lastHit->refreshColors();
		}

		_lastHit = nullptr;
	} else if (code == 2) {
		if (!_lastHit)
			return;

		g_engine->getApp()->getDevControl()->removeGizmoPtr(_lastHit->getOwner());
		_lastHit = nullptr;
	} else if (code == 3) {
		Common::Array<Primitive *> selected;
		Common::Array<PrimitiveOwner *> owners;

		getSelectedPrimitives(&selected);

		for (uint32 i = 0; i < selected.size(); i++)
			addUniqueOwner(&owners, selected[i]);

		for (uint32 i = 0; i < owners.size(); i++)
			g_engine->getApp()->getDevControl()->removeGizmoPtr(owners[i]);
	} else if (code == 4) {
		Common::Array<Primitive *> selected;

		getSelectedPrimitives(&selected);

		for (uint32 i = 0; i < selected.size(); i++) {
			if (selected[i]->isSelected()) {
				selected[i]->setSelected(false);
				selected[i]->refreshColors();
			}
		}
	}
}

void PrimitiveMgr::addUniqueOwner(Common::Array<PrimitiveOwner *> *owners, Primitive *primitive) {
	PrimitiveOwner *owner = primitive->getOwner();
	uint32 i = 0;
	while (i < owners->size() && (*owners)[i] != owner)
		i++;

	if (i == owners->size())
		owners->push_back(owner);
}

void PrimitiveMgr::onDisable(int value) {
	_isActive = false;
	_lockedDragUtil.stop(false);
}

void PrimitiveMgr::update(uint32 now) {
	_lockedDragUtil.recenterMouse(now);
}

int PrimitiveMgr::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (result)
		return 1;

	Primitive *primitive = findPrimitiveAt(point, nullptr);
	if (primitive) {
		result = 1;
		primitive->setSelected(!primitive->isSelected());
		primitive->refreshColors();
	}

	return result;
}

int PrimitiveMgr::onRightClick(const Point *point, int buttons) {
	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick))
		return 1;

	Primitive *primitive = nullptr;
	PrimitiveOwner *owner = getOwnerAt(point, &primitive);
	if (!owner)
		return 0;

	DevControl *devControl = g_engine->getApp()->getDevControl();

	if ((buttons & 0x38) == 0x10) {
		devControl->removeGizmoPtr(owner);
		return 1;
	}

	_lastHit = primitive;

	MenuSpec spec;

	devControl->setMenuSpec(&spec);
	spec.orient = 1;
	closeContextMenu();

	Menu *menu = owner->createMenu(&spec, primitive);
	if (!menu) {
		Point origin(0, 0);

		menu = new Menu(&origin, &spec, nullptr, true);
	}

	_contextMenu = menu;

	Common::String name = owner->getName();

	_contextMenu->addTitleItem(name.c_str(), 0);
	_contextMenu->addSeparator(1);

	int handle = GNotifyTarget::getHandle();

	if (primitive->isSelected())
		_contextMenu->addNotifyItem("Deselect", handle, 1, -1);
	else
		_contextMenu->addNotifyItem("Select", handle, 0, -1);

	_contextMenu->addNotifyItem("Hide", handle, 2, -1);

	bool selectedSection = false;

	if (hasSelection() && primitive->isSelected()) {
		_contextMenu->addSeparator(-1);
		selectedSection = true;

		int selectedMenu = _contextMenu->addSubMenu("Selected Objects", -1);
		Menu *subMenu = _contextMenu->getSubMenu(selectedMenu);

		subMenu->addNotifyItem("Hide All", handle, 3, -1);
		subMenu->addNotifyItem("Deselect All", handle, 4, -1);
	}

	Common::Array<Primitive *> coincident;
	Vector3 reference(primitive->getPosition()->x, primitive->getPosition()->y, primitive->getPosition()->z);

	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		if (it->first != primitive && reference.distanceTo(&it->first->getPosition()->x) < 1.0)
			coincident.push_back(it->first);
	}

	if (!coincident.empty()) {
		Common::Array<PrimitiveOwner *> owners;

		for (uint32 i = 0; i < coincident.size(); i++)
			addUniqueOwner(&owners, coincident[i]);

		if (!owners.empty()) {
			if (!selectedSection)
				_contextMenu->addSeparator(-1);

			Common::String title = Common::String::format("Coincident Objects (%d)", (int)owners.size());
			int coincidentMenu = _contextMenu->addSubMenu(title.c_str(), -1);
			Menu *subMenu = _contextMenu->getSubMenu(coincidentMenu);

			for (uint32 i = 0; i < owners.size(); i++) {
				Common::String ownerName = owners[i]->getName();
				Menu *ownerMenu = owners[i]->createMenu(&spec, nullptr);

				subMenu->addSubMenuItem(ownerName.c_str(), ownerMenu, -1);
			}
		}
	}

	_contextMenu->moveTo(point);
	devControl->addChildFirst(_contextMenu, true);

	if (!_contextMenu->isVisible())
		_contextMenu->setVisible(true);

	return 1;
}

int PrimitiveMgr::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons))
		return 1;

	return updateHover(point, buttons);
}

int PrimitiveMgr::onLeftDown(const Point *point) {
	_dragTarget = _hovered;
	return forwardPointEvent(point, &EventHandler::onLeftDown);
}

int PrimitiveMgr::onLeftUp(const Point *point) {
	_dragTarget = nullptr;
	return forwardPointEvent(point, &EventHandler::onLeftUp);
}

int PrimitiveMgr::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result) {
		if (!_dragTarget)
			return result;

		if (isMoveDragModifiers(buttons))
			_lockedDragUtil.start();

		Vec3 hit;

		if (_dragTarget->pickPoint(delta, &hit)) {
			float offset[3];

			Vector3::subtract(offset, &hit.x, &_dragTarget->getPosition()->x);
			_dragOffset.x = offset[0];
			_dragOffset.y = offset[1];
			_dragOffset.z = offset[2];
		} else {
			updateHover(point, buttons);
		}
	}

	return 1;
}

int PrimitiveMgr::onDrag(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag))
		return 1;

	if (!_dragTarget)
		return 0;

	if (isMoveDragModifiers(buttons) && !_lockedDragUtil.hasCapture()) {
		_lockedDragUtil.start();
		return 1;
	}

	if (!isMoveDragModifiers(buttons) && _lockedDragUtil.hasCapture()) {
		_lockedDragUtil.stop(false);
		return 1;
	}

	Vec3 *position = _dragTarget->getPosition();
	float sum[3];
	Vec3 hit;

	Vector3::add(sum, &position->x, &_dragOffset.x);
	hit.x = sum[0];
	hit.y = sum[1];
	hit.z = sum[2];

	Vec3 current = hit;
	Point screenPoint(point->x, point->y);
	Vec3 nearPoint;
	Vec3 farPoint;

	Gk3Engine::unprojectScreenPoint(&screenPoint, &nearPoint, &farPoint);

	if ((buttons & 8) != 0) {
		if ((buttons & 0x10) == 0) {
			Vec3 *rotation = _dragTarget->getRotation();
			Vec3 angles;

			angles.x = rotation->x;
			angles.y = (float)((double)delta->x * 0.02f + rotation->y);
			angles.z = (float)(rotation->z - (double)delta->y * 0.02f);
			_dragTarget->setRotation(&angles, false, true);
		} else {
			Vec3 *scale = _dragTarget->getScale();
			Vec3 newScale = *scale;

			newScale.x = (float)((double)delta->y * 0.02f + scale->x);

			if ((buttons & 0x20) != 0)
				newScale.z = (float)((double)delta->x * 0.02f + newScale.z);
			else
				newScale.y = (float)((double)delta->x * 0.02f + newScale.y);

			*scale = newScale;
		}
	} else {
		Plane plane;
		Vec3 direction;

		if ((buttons & 0x14) != 0) {
			Gk3Engine::getCameraDirection(&direction);
			plane.normal.x = direction.x;
			plane.normal.y = 0.0f;
			plane.normal.z = direction.z;
			plane.distance = -(direction.z * current.z + current.x * direction.x);
		} else if ((buttons & 0x22) != 0) {
			Gk3Engine::getCameraDirection(&direction);
			plane.normal.x = direction.x;
			plane.normal.y = direction.y;
			plane.normal.z = direction.z;
			plane.distance = -(direction.z * current.z + direction.y * current.y + direction.x * current.x);
		} else {
			plane.normal.x = 0.0f;
			plane.normal.y = 1.0f;
			plane.normal.z = 0.0f;
			plane.distance = -current.y;
		}

		if (!Gk3Engine::segmentPlaneIntersect(&nearPoint, &farPoint, &plane, &hit))
			return 1;

		float difference[3];

		Vector3::subtract(difference, &hit.x, &_dragOffset.x);
		position->x = difference[0];
		position->y = difference[1];
		position->z = difference[2];
	}

	_dragTarget->updateTransform(true);
	return 1;
}

int PrimitiveMgr::onDragEnd(const Point *point, int buttons) {
	_lockedDragUtil.stop(false);

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd))
		return 1;

	updateHover(point, buttons);
	return _hovered != nullptr;
}

int PrimitiveMgr::updateHover(const Point *point, int buttons) {
	int changed = 0;
	Primitive *target = _dragTarget;
	if (!target)
		target = findPrimitiveAt(point, nullptr);

	Primitive *previous = _hovered;
	if (previous != target) {
		changed = 1;

		if (previous && previous->isHovered()) {
			previous->setHovered(false);
			previous->refreshColors();
		}

		_hovered = target;

		if (target && !target->isHovered()) {
			target->setHovered(true);
			target->refreshColors();
		}

		updateToolTipAndCursor();
	}

	return changed;
}

PrimitiveOwner *PrimitiveMgr::getOwnerAt(const Point *point, Primitive **primitive) {
	PrimitiveOwner *owner = nullptr;
	Primitive *found = findPrimitiveAt(point, nullptr);
	if (found)
		owner = found->getOwner();

	if (primitive)
		*primitive = found;

	return owner;
}

bool PrimitiveMgr::hasSelection() {
	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		if (it->first->isSelected())
			return true;
	}

	return false;
}

bool PrimitiveMgr::getModelHandles(Common::Array<int> *handles) {
	handles->resize(_primitives.size());

	uint32 index = 0;

	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		(*handles)[index] = it->first->getModelHandle();
		index++;
	}

	return !handles->empty();
}

bool PrimitiveMgr::getSelectedPrimitives(Common::Array<Primitive *> *primitives) {
	primitives->clear();

	for (PrimitiveList::iterator it = _primitives.begin(); it != _primitives.end(); ++it) {
		if (it->first->isSelected())
			primitives->push_back(it->first);
	}

	return !primitives->empty();
}

void PrimitiveMgr::updateToolTipAndCursor() {
	if (_hovered) {
		PrimitiveOwner *owner = _hovered->getOwner();
		if (owner) {
			FontMgr *fontMgr = g_engine->getFontMgr();

			getToolTipSpec()->_font = fontMgr->getFont("f_ctortooltip");

			Common::String text = owner->describe(_hovered);

			setToolTipText(text.c_str());
			getToolTipSpec()->_debugFont = fontMgr->getFont("f_ctortooltip");

			Common::String extra = _hovered->getModelName();

			setToolTipExtraText(extra.c_str());
		} else {
			clearToolTip();
		}

		setCursorByName("c_constructsel");
	} else {
		clearToolTip();
		setCursorByName("c_construct");
	}
}

void PrimitiveMgr::closeContextMenu() {
	if (_contextMenu) {
		g_engine->getApp()->getDevControl()->removeChild(_contextMenu);
		delete _contextMenu;
		_contextMenu = nullptr;
	}
}

bool PrimitiveMgr::isMoveDragModifiers(int flags) {
	int modifiers = flags & 0x38;
	return modifiers == 8 || modifiers == 24;
}

} // End of namespace Gk3

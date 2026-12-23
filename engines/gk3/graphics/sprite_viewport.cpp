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
#include "gk3/base/rect_list.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite_viewport.h"
#include "gk3/graphics/viewport_state_guard.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SpriteViewport::SpriteViewport(const Rect *rect) : Control(rect), _mode(0), _antialiasScale(1, 1), _userOptions(0), _renderOptions(0xFFFF), _needsRender(true) {
}

SpriteViewport::SpriteViewport(int dynamicCtor) : Control(dynamicCtor), _mode(0), _antialiasScale(1, 1), _userOptions(0), _renderOptions(0), _cameraAngle(dynamicCtor), _needsRender(false) {
}

SpriteViewport::~SpriteViewport() {
	_backingStore.release();
	_viewport.release();
}

SpriteViewport *SpriteViewport::createInstance() {
	return new SpriteViewport(0);
}

void SpriteViewport::serializeFieldsCallback(SpriteViewport *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SpriteViewport::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultOrigin[2] = { 0, 0 };

	Persist::persistValue(persist, "mMode", &_mode, &defaultZeroUnsigned);
	Persist::persistPointOrBytes(persist, "mAntialiasScale", &_antialiasScale.x, defaultOrigin);
	Persist::persistHexValue(persist, "mUserOptions", &_userOptions, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mRenderOptions", &_renderOptions, &defaultZeroUnsigned);
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "SpriteViewport");
	_viewport.persist(persist, "mViewport");
	_backingStore.persist(persist, "mBackingStore");

	if (!persist->isSaving())
		_needsRender = true;
}

int SpriteViewport::renderScene(Rect *outRect) {
	if ((int)_mode < 2 || (int)_mode > 3) {
		*outRect = _rect;
	} else {
		Point alignedSize;

		getAlignedSize(&alignedSize);
		*outRect = Rect(0, 0, alignedSize.x, alignedSize.y);
	}

	ViewportStateGuard guard(outRect, _cameraAngle.spec.getEffectiveFov(), false);
	Scene *scene = g_engine->getCurrentScene();

	g_engine->setCameraHeading(_cameraAngle.spec.horizAngle, 0);
	g_engine->setCameraPitch(_cameraAngle.spec.vertAngle, 0);
	g_engine->setCameraTarget(&_cameraAngle.spec.target, 0);
	g_engine->setCameraDistance(_cameraAngle.spec.distance, 0);
	g_engine->updateCamera();
	g_engine->beginScene();

	if (!scene)
		warning("SpriteViewport::renderScene(): there is no current scene");

	if ((_renderOptions & 1) != 0 && scene)
		g_engine->renderScene(scene->getSceneData()->getGraphicsScene(), 1);
	else
		g_engine->clearViewport(0x323232, 1, 1);

	Common::Array<int> handles;

	if (scene) {
		SceneData *sceneData = scene->getSceneData();

		if ((_renderOptions & 2) != 0) {
			const StdDeque<ModelObject *> &objects = sceneData->getModelObjects();
			for (uint32 i = 0; i < objects.size(); i++) {
				if (objects[i]->getHandle() && objects[i]->isVisible())
					handles.push_back(objects[i]->getHandle());
			}

			const StdDeque<AnimGasProp *> &props = sceneData->getAnimGasProps();
			for (uint32 i = 0; i < props.size(); i++) {
				if (props[i]->ModelObject::getHandle() && props[i]->isVisible())
					handles.push_back(props[i]->ModelObject::getHandle());
			}
		}

		if ((_renderOptions & 4) != 0) {
			const StdDeque<Actor *> &actors = sceneData->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				if (actors[i]->getHandle() && actors[i]->isVisible())
					handles.push_back(actors[i]->getHandle());
			}
		}
	}

	g_engine->lockSoftwareBuffers();
	g_engine->drawModels(handles.empty() ? nullptr : &handles[0], (int32)handles.size(), nullptr, 0);
	g_engine->unlockSoftwareBuffers();
	g_engine->endScene();
	return 0;
}

void SpriteViewport::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	RectList *clipRects = const_cast<RectList *>(clip);
	Point origin(0, 0);

	if (_needsRender || _mode == 0) {
		GAutoSprite offscreen;
		GAutoSprite *backing = nullptr;
		bool useOffscreen = false;
		bool showCached = false;
		Rect rendered;

		if (needsOffscreenRender()) {
			useOffscreen = true;

			if ((_userOptions & 2) == 0) {
				Point alignedSize;

				getAlignedSize(&alignedSize);
				offscreen.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
				backing = &offscreen;
			} else {
				backing = &_backingStore;
			}

			backing->blitFrom(g_engine->getPrimarySprite(), &origin, nullptr);
		}

		renderScene(&rendered);
		_needsRender = false;

		if (_mode == 0) {
			clipRects->add(&rendered);
		} else if (_mode == 1) {
			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &rendered);

			if (!useOffscreen) {
				g_engine->addDirtyRect(&rendered);
				clipRects->add(&rendered);
			}
		} else if (_mode == 2) {
			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &rendered);
		} else if (_mode == 3) {
			Point scale;
			Rect source = rendered;

			getEffectiveScale(&scale);
			if (scale.x > 1) {
				int primary = g_engine->getPrimarySprite();
				Point size(rendered.right - rendered.left, rendered.bottom - rendered.top);
				int32 pitch = 0;
				uint16 *pixels = (uint16 *)g_engine->lockSpritePixels(primary, &pitch);
				Point halfSize(size.x / 2, size.y / 2);

				Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);

				if (scale.x >= 4) {
					size.x /= 2;
					size.y /= 2;
					halfSize.x = size.x / 2;
					halfSize.y = size.y / 2;
					Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);
				}

				g_engine->unlockSpritePixels(primary);

				const Point *viewportSize = _viewport.getSize();

				source = Rect(origin.x, origin.y, origin.x + viewportSize->x, origin.y + viewportSize->y);
			}

			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &source);
		}

		if (useOffscreen) {
			g_engine->blitSprite(g_engine->getPrimarySprite(), backing->getHandle(), &origin, nullptr, nullptr);
			showCached = true;
		}

		offscreen.release();

		if (!showCached)
			return;
	}

	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;
	const Point *viewportSize = _viewport.getSize();
	if (viewportSize->x == width && viewportSize->y == height) {
		Point position(_rect.left, _rect.top);

		g_engine->blitSpriteClipped(surface, _viewport.getHandle(), &position, nullptr, clipRects, nullptr);
	} else if (clipRects->getCount() > 0) {
		Rect destination = _rect;
		GSurface *source = g_engine->getSpriteObject(_viewport.getHandle())->getSurface();
		GSurface *target = g_engine->getSpriteObject(surface)->getSurface();

		target->stretchBlit(source, &destination, nullptr);
		g_engine->addDirtyRect(&destination);
		clipRects->add(&destination);
	}
}

void SpriteViewport::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	updateSprites(false);
}

void SpriteViewport::markDirty() {
	_needsRender = true;
	updateSprites(true);
	invalidate();
}

void SpriteViewport::setMode(int mode) {
	if ((int)_mode == mode)
		return;

	_mode = (uint32)mode;
	markDirty();
}

void SpriteViewport::setAntialiasScale(int32 scaleX, int32 scaleY) {
	if (_antialiasScale.x == scaleX && _antialiasScale.y == scaleY)
		return;

	bool isMode3 = _mode == 3;

	_antialiasScale.x = scaleX;
	_antialiasScale.y = scaleY;

	if (isMode3)
		markDirty();
}

void SpriteViewport::setUserOptions(uint32 options) {
	if (_userOptions == options)
		return;

	_userOptions = options;
	markDirty();
}

Point *SpriteViewport::getEffectiveScale(Point *out) {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;
	int32 scaleX = _antialiasScale.x;
	int32 scaleY = _antialiasScale.y;

	if (scaleX > 1) {
		int32 scaledWidth = scaleX * width;

		do {
			if (scaledWidth <= g_engine->getScreenWidth())
				break;

			scaleX--;
			scaledWidth -= width;
		} while (scaleX > 1);
	}

	if (scaleY > 1) {
		int32 scaledHeight = scaleY * height;

		do {
			if (scaledHeight <= g_engine->getScreenHeight())
				break;

			scaleY--;
			scaledHeight -= height;
		} while (scaleY > 1);
	}

	if (scaleX > scaleY)
		scaleX = scaleY;
	else if (scaleX < scaleY)
		scaleY = scaleX;

	out->x = scaleX;
	out->y = scaleY;
	return out;
}

Point *SpriteViewport::getScaledSize(Point *out) {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	if (_mode == 3) {
		Point scale;

		getEffectiveScale(&scale);
		width *= scale.x;
		height *= scale.y;
	}

	out->x = width;
	out->y = height;
	return out;
}

Point *SpriteViewport::getAlignedSize(Point *out) {
	Point scaledSize;

	getScaledSize(&scaledSize);
	out->x = (scaledSize.x + 3) & ~3;
	out->y = (scaledSize.y + 1) & ~1;
	return out;
}

bool SpriteViewport::needsOffscreenRender() {
	if (_mode == 0)
		return false;

	if (_mode == 1) {
		int32 height = _rect.bottom - _rect.top;
		int32 width = _rect.right - _rect.left;
		const Point *size = _viewport.getSize();
		if (size->x <= width && size->y <= height)
			return false;
	}

	return true;
}

void SpriteViewport::updateSprites(bool force) {
	if (_mode <= 1 && ((_rect.left & 3) != 0 || (_rect.right & 3) != 0 || ((_rect.bottom - _rect.top) & 1) != 0)) {
		Rect aligned = _rect;
		switch (aligned.left & 3) {
		case 1:
			aligned.left--;
			break;

		case 2:
			aligned.left += 2;
			break;

		case 3:
			aligned.left++;
			break;

		default:
			break;
		}

		if (aligned.right - aligned.left <= 4) {
			aligned.right = aligned.left + 4;
		} else {
			switch (aligned.right & 3) {
			case 1:
				aligned.right--;
				break;

			case 2:
				aligned.right += 2;
				break;

			case 3:
				aligned.right++;
				break;

			default:
				break;
			}
		}

		if (aligned.bottom - aligned.top <= 2) {
			aligned.bottom = aligned.top + 2;
		} else {
			if ((aligned.top & 1) != 0)
				aligned.top--;

			if ((aligned.bottom & 1) != 0)
				aligned.bottom--;
		}

		setRect(&aligned);
		return;
	}

	if (_mode == 0) {
		_viewport.assign(0);
		_backingStore.assign(0);
		return;
	}

	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	if (!_viewport.getHandle()) {
		_viewport.create("SpriteViewport", width, height, 0);
		_needsRender = true;
	} else if (force || (_userOptions & 1) != 0) {
		const Point *size = _viewport.getSize();
		if (width != size->x || height != size->y) {
			_viewport.create("SpriteViewport", width, height, 0);
			_needsRender = true;
		}
	}

	if (!needsOffscreenRender() || (_userOptions & 2) == 0) {
		_backingStore.assign(0);
		return;
	}

	Point alignedSize;

	getAlignedSize(&alignedSize);

	if (!_backingStore.getHandle()) {
		_backingStore.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
	} else {
		const Point *size = _backingStore.getSize();
		if (alignedSize.x != size->x || alignedSize.y != size->y)
			_backingStore.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
	}
}

} // End of namespace Gk3

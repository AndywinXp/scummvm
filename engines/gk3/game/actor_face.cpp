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
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x_derived.h"
#include "gk3/anim/g_anim_events_x_face_texture.h"
#include "gk3/base/rect.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_face_eye_spec_map.h"
#include "gk3/game/character_data.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

ActorFace::ActorFace() : ActorFaceComponent(1, 2), _faceMeshIndex(-1), _faceGroupIndex(-1), _baseTexture(0), _eyes(2, 1), _forehead(0, 0), _eyelids(0, 1), _mouth(0, 0), _faceSurface(nullptr), _currentTexture(0), _wantedTexture(0) {
	ClassInfo::registerObject("ActorFace", this);

	addChild(&_eyelids);
	_eyelids.addChild(&_forehead);
	_forehead.addChild(&_eyes);
	addChild(&_mouth);
}

ActorFace::~ActorFace() {
	ClassInfo::unregisterObject("ActorFace", this);

	detach();
	_faceTexture.release();
	_faceSprite.release();
}

void *ActorFace::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActorFace", kInstanceKindTransient);
}

ClassInfo *ActorFace::initClassInfo() {
	return new ClassInfo("ActorFace", 1, 1212, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

void ActorFace::registerFacesInit() {
	App::addCallback(3, initFaces, false);
}

void ActorFace::registerFacesFree() {
	App::addCallback(4, freeEyeSpecs, false);
}

void ActorFace::initFaces() {
	ConfigFile faces("faces.txt", "faces");
	if (faces.load(true))
		loadEyeSpecs(&faces);
}

void ActorFace::loadEyeSpecs(ConfigFile *config) {
	freeEyeSpecs();

	ActorFaceEyeSpecMap *specs = new ActorFaceEyeSpecMap();

	g_engine->setActorFaceEyeSpecs(specs);
	config->setSection("Eyes");

	Common::Array<Common::String> keys;

	config->getSectionLines(&keys);

	for (uint i = 0; i < keys.size(); i++) {
		Common::String value = config->getString(keys[i].c_str(), "");
		StringTokenizer parts(",", value.c_str(), false);
		Common::String token;
		bool valid = false;

		if (parts.getToken(&token, true) && token.size() != 0) {
			StringTokenizer cells("Xx", token.c_str(), true);
			Point grid;
			bool ok = false;
			if (cells.getInt(&grid.x, &ok) && ok && cells.getInt(&grid.y, &ok) && ok) {
				bool upsample = true;

				if (parts.getToken(&token, true) && Gk3Engine::stringsEqualIgnoreCase(token.c_str(), "DownSampleOnly"))
					upsample = false;

				ActorFaceEyeSpec &spec = (*specs)[keys[i]];

				spec.grid = grid;
				spec.upsample = upsample;
				spec.sheet.reset();
				valid = true;
			}
		}

		if (!valid && Gk3Engine::isDeveloperMode())
			warning("Invalid format for eye spec: '%s'", keys[i].c_str());
	}
}

void ActorFace::purgeUnusedEyeSprites() {
	ActorFaceEyeSpecMap *specs = g_engine->getActorFaceEyeSpecs();
	if (specs) {
		for (ActorFaceEyeSpecMap::iterator spec = specs->begin(); spec != specs->end(); ++spec) {
			if (spec->second.sheet.getRefCount() <= 1)
				spec->second.sheet.reset();
		}
	}
}

void ActorFace::freeEyeSpecs() {
	delete g_engine->getActorFaceEyeSpecs();
	g_engine->setActorFaceEyeSpecs(nullptr);
}

ActorFaceComponent *ActorFace::getComponent(int id) {
	if (id <= 0)
		return nullptr;

	if (id <= 2)
		return &_eyes;

	switch (id) {
	case 4:
		return &_forehead;

	case 8:
		return &_eyelids;

	case 16:
		return &_mouth;

	default:
		break;
	}

	if (id != 32)
		return nullptr;

	return this;
}

bool ActorFace::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (_owner == owner)
		return _faceMeshIndex != -1;

	if (_owner)
		g_engine->setModelGroupTexture(_owner->getHandle(), _faceMeshIndex, _faceGroupIndex, _baseTexture);

	bool attached = ActorFaceComponent::attach(owner, faceData) && _eyes.attach(owner, faceData) && _forehead.attach(owner, faceData) && _eyelids.attach(owner, faceData) && _mouth.attach(owner, faceData);

	_faceMeshIndex = -1;
	_faceGroupIndex = -1;
	_baseTexture = 0;
	_currentTexture = 0;
	_wantedTexture = 0;

	if (attached && owner) {
		Common::String faceName = faceData->faceName;
		Common::String copyName = Common::String(owner->getName()) + "!Face";
		GModel *model = g_engine->getModel(owner->getHandle());
		bool usingCopy = false;
		bool found = false;

		model->touch();

		int32 meshCount = model->getMeshCount();
		for (int32 mesh = 0; mesh < meshCount && !found; mesh++) {
			model->touch();

			GMesh *meshObject = model->getMesh(mesh);
			int32 groupCount = meshObject->getGroupCount();
			for (int32 group = 0; group < groupCount; group++) {
				GTexture *texture = meshObject->getGroup(group)->getTexture();
				if (!texture)
					continue;

				if (Gk3Engine::stringsEqualIgnoreCase(faceName.c_str(), texture->getName())) {
					found = true;
				} else if (Gk3Engine::stringsEqualIgnoreCase(copyName.c_str(), texture->getName())) {
					usingCopy = true;
					found = true;
				}

				if (found) {
					_faceMeshIndex = mesh;
					_faceGroupIndex = group;
					break;
				}
			}
		}

		if (found) {
			_baseTexture = g_engine->loadTexture(faceName.c_str(), 0, 1, 2);
			_currentTexture = _baseTexture;
			_wantedTexture = _baseTexture;

			Point textureSize = g_engine->getTextureSize(_baseTexture);
			GSurface *baseSurface = g_engine->getTexture(_baseTexture)->getSurface(0);
			Point baseRequestedSize = *baseSurface->getRequestedSize();

			if (usingCopy) {
				_faceTexture.release();
				_faceTexture.assign(g_engine->loadTexture(copyName.c_str(), 0, 1, 2));

				Point copySize = g_engine->getTextureSize(_faceTexture.getHandle());
				if (copySize.x != baseRequestedSize.x || copySize.y != baseRequestedSize.y) {
					GTexture *copyTexture = g_engine->getTexture(_faceTexture.getHandle());
					int lockCount = copyTexture->getLockCount();

					copyTexture->unlockAll();
					g_engine->getTexture(_faceTexture.getHandle())->create(&textureSize, true);

					for (; lockCount; --lockCount)
						g_engine->getTexture(_faceTexture.getHandle())->lock();
				}
			} else {
				_faceTexture.release();
				_faceTexture.assign(g_engine->createTexture(copyName.c_str(), textureSize.x, textureSize.y, 1));
			}

			textureSize = g_engine->getTextureSize(_faceTexture.getHandle());

			GSurface *faceSurface = g_engine->getTexture(_faceTexture.getHandle())->getSurface(0);
			Rect sourceRect(0, 0, baseSurface->getWidth(), baseSurface->getHeight());
			Rect destinationRect(0, 0, faceSurface->getWidth(), faceSurface->getHeight());

			faceSurface->stretchBlit(baseSurface, &destinationRect, &sourceRect);
			g_engine->setModelGroupTexture(owner->getHandle(), _faceMeshIndex, _faceGroupIndex, _faceTexture.getHandle());

			int32 width = textureSize.x;
			int32 height = textureSize.y;

			if (textureSize.x == baseRequestedSize.x && textureSize.y == baseRequestedSize.y) {
				_faceSurface = faceSurface;
			} else {
				int spriteHandle = g_engine->getSprite(faceName.c_str(), 1, 1);
				const Point *spriteSize = g_engine->getSpriteSize(spriteHandle);

				width = spriteSize->x;
				height = spriteSize->y;
				_faceSprite.create((copyName + "!Sprite").c_str(), width, height, 1);

				Point origin(0, 0);

				g_engine->blitSprite(_faceSprite.getHandle(), spriteHandle, &origin, nullptr, nullptr);
				_faceSurface = g_engine->getSpriteObject(_faceSprite.getHandle())->getSurface();
			}

			Rect rect(0, 0, width, height);

			setRect(&rect);
			_mouth.createMouthSprite(_faceSurface);
			_eyes.resetJitterTimer();
			_eyelids.resetBlinkTimer();
		}

		if (_faceMeshIndex == -1 && Gk3Engine::isDeveloperMode())
			warning("Warning: actor '%s' either has an old-style face that needs to be updated or something went wrong when attempting to set up the new-style face (perhaps the name of the face texture is not '%s')?", owner->getName(), faceName.c_str());
	}

	if (_faceMeshIndex == -1) {
		_faceSprite.assign(0);
		_faceTexture.assign(0);
		_faceSurface = nullptr;
		ActorFaceComponent::attach(nullptr, RefPtr<FaceData>());
		_eyes.attach(nullptr, RefPtr<FaceData>());
		_forehead.attach(nullptr, RefPtr<FaceData>());
		_eyelids.attach(nullptr, RefPtr<FaceData>());
		_mouth.attach(nullptr, RefPtr<FaceData>());
	}

	return _faceMeshIndex != -1;
}

void ActorFace::updateTexture(bool force) {
	if (_currentTexture != _wantedTexture) {
		_currentTexture = _wantedTexture;
		markDirty();

		Point origin(0, 0);

		if (_faceSprite.getHandle()) {
			int spriteHandle = g_engine->getSprite(g_engine->getTexture(_currentTexture)->getName(), 1, 1);

			g_engine->blitSprite(_faceSprite.getHandle(), spriteHandle, &origin, nullptr, nullptr);
		} else {
			g_engine->copyTexture(_faceTexture.getHandle(), _currentTexture, &origin, nullptr, nullptr);
		}
	}

	if (redraw(_faceSurface, force)) {
		if (_faceSprite.getHandle()) {
			GSurface *textureSurface = g_engine->getTexture(_faceTexture.getHandle())->getSurface(0);
			GSurface *spriteSurface = g_engine->getSpriteObject(_faceSprite.getHandle())->getSurface();
			Point textureSize(textureSurface->getWidth(), textureSurface->getHeight());
			Point spriteSize(spriteSurface->getWidth(), spriteSurface->getHeight());
			if (2 * textureSize.x == spriteSize.x && 2 * textureSize.y == spriteSize.y) {
				uint16 *textureBits = static_cast<uint16 *>(textureSurface->lock(0xFFFF));
				const uint16 *spriteBits = static_cast<const uint16 *>(spriteSurface->lock(0xFFFF));

				Gk3Engine::halveImage16(textureBits, &textureSize, textureSurface->getPitch(), spriteBits, &spriteSize, spriteSurface->getPitch(), textureSurface->getFormat());
				spriteSurface->unlock();
				textureSurface->unlock();
			} else {
				Rect sourceRect(0, 0, spriteSurface->getWidth(), spriteSurface->getHeight());
				Rect destinationRect(0, 0, textureSurface->getWidth(), textureSurface->getHeight());

				textureSurface->stretchBlit(spriteSurface, &destinationRect, &sourceRect);
			}
		}

		g_engine->refreshModelTexture(_owner->getHandle(), _faceTexture.getHandle());
	}
}

void ActorFace::detach() {
	_moodMap.clear();
	_expressionMap.clear();
	attach(nullptr, RefPtr<FaceData>());
}

void ActorFace::setMood(const char *name) {
	if (!name || Gk3Engine::stringsEqualIgnoreCase(name, "normal")) {
		RefPtr<GAnim> none;

		_eyes.setMood(none, none);
		_forehead.setMood(none, none);
		_eyelids.setMood(none, none);
		_mouth.setMood(none, none);
		ActorFaceComponent::setMood(none, none);
		return;
	}

	ActorFaceMoodPair *mood = findOrLoadMood(name);

	_eyes.setMood(mood->on->eyes, mood->off->eyes);
	_forehead.setMood(mood->on->forehead, mood->off->forehead);
	_eyelids.setMood(mood->on->eyelids, mood->off->eyelids);
	_mouth.setMood(mood->on->mouth, mood->off->mouth);
	ActorFaceComponent::setMood(mood->on->face, mood->off->face);
}

void ActorFace::playExpression(const char *name) {
	RefPtr<ActorFaceStateSet> *expression = findOrLoadExpression(name);
	ActorFaceStateSet *stateSet = expression->get();
	if (stateSet->eyes.get())
		_eyes.playExpression(stateSet->eyes);

	if (stateSet->forehead.get())
		_forehead.playExpression(stateSet->forehead);

	if (stateSet->eyelids.get())
		_eyelids.playExpression(stateSet->eyelids);

	if (stateSet->mouth.get())
		_mouth.playExpression(stateSet->mouth);

	if (stateSet->face.get())
		ActorFaceComponent::playExpression(stateSet->face);
}

void ActorFace::pushTextureOverride(int componentId, uint32 extraMask, const char *name, const BlitFx *blitFx) {
	Common::Array<ActorFaceTextureOverride> image = _textureOverrides;
	uint32 end = image.size();
	for (uint32 position = 0; position != end; position++) {
		if (image[position].componentId == componentId || (extraMask & image[position].mask) != 0) {
			if (position >= _textureOverrides.size()) {
				warning("ActorFace::pushTextureOverride(): the override list changed while it was scanned");
				break;
			}

			removeTextureOverride((int)position);

			for (uint32 shift = position; shift + 1 < end; shift++)
				image[shift] = image[shift + 1];
		}
	}

	ActorFaceTextureOverride entry;

	entry.componentId = componentId;
	entry.mask = extraMask;
	_textureOverrides.push_back(entry);
	getComponent(componentId)->setTexture(componentId, name, blitFx);

	uint32 remainingMask = extraMask;
	while (remainingMask) {
		int bit = 1 << Gk3Engine::highestSetBit(remainingMask);

		getComponent(bit)->adjustHideCount(false);
		remainingMask &= ~bit;
	}
}

void ActorFace::popTextureOverride(int componentId) {
	Common::Array<ActorFaceTextureOverride> image = _textureOverrides;
	uint32 end = image.size();
	for (uint32 position = 0; position != end; position++) {
		if (image[position].componentId == componentId) {
			if (position >= _textureOverrides.size()) {
				warning("ActorFace::popTextureOverride(): the override list changed while it was scanned");
				break;
			}

			removeTextureOverride((int)position);

			for (uint32 shift = position; shift + 1 < end; shift++)
				image[shift] = image[shift + 1];
		}
	}
}

void ActorFace::preloadTexture(int id, const char *name) {
	getComponent(id)->preloadTexture(name);
}

void ActorFace::acquireTexture(int id, const char *name) {
	getComponent(id)->acquireTexture(name);
}

void ActorFace::releaseTexture(int id, const char *name) {
	getComponent(id)->releaseTexture(name);
}

ActorFaceMoodPair *ActorFace::preloadMood(const char *name) {
	return findOrLoadMood(name);
}

RefPtr<ActorFaceStateSet> *ActorFace::preloadExpression(const char *name) {
	return findOrLoadExpression(name);
}

void ActorFace::updateTime(uint32 time) {
	EventQueue::updateTime(time);
	_eyes.updateTime(time);
	_forehead.updateTime(time);
	_eyelids.updateTime(time);
	_mouth.updateTime(time);
}

void ActorFace::refreshTexture() {
	updateTexture(false);
}

void ActorFace::setTexture(int id, const char *name, const BlitFx *colorKey) {
	int texture = g_engine->loadTexture(name, 0, 1, 2);
	if (_wantedTexture != texture)
		_wantedTexture = texture;
}

void ActorFace::resetTexture(int id) {
	if (_wantedTexture != _baseTexture)
		_wantedTexture = _baseTexture;
}

void ActorFace::removeTextureOverride(int index) {
	ActorFaceTextureOverride entry = _textureOverrides[index];

	getComponent(entry.componentId)->resetTexture(entry.componentId);

	for (uint32 remaining = entry.mask; remaining; remaining &= ~(1 << Gk3Engine::highestSetBit(remaining)))
		getComponent(1 << Gk3Engine::highestSetBit(remaining))->adjustHideCount(true);

	_textureOverrides.remove_at(index);
}

ActorFaceMoodPair *ActorFace::findOrLoadMood(const char *name) {
	ActorFaceMoodPair *mood = &_moodMap[Common::String(name)];
	if (!mood->on.get() || !mood->off.get()) {
		Common::String prefix = _owner->getCharacterData()->baseName + name;

		mood->on = loadStateSet((prefix + "On").c_str());
		mood->off = loadStateSet((prefix + "Off").c_str());
	}

	return mood;
}

RefPtr<ActorFaceStateSet> *ActorFace::findOrLoadExpression(const char *name) {
	RefPtr<ActorFaceStateSet> *expression = &_expressionMap[Common::String(name)];
	if (!expression->get())
		*expression = loadStateSet((_owner->getCharacterData()->baseName + name).c_str());

	return expression;
}

bool ActorFace::onStateSetLoaded(GAnimEventsX *event, void *stateSet) {
	if (event->getCategory() == kAnimEventExtended && static_cast<GAnimEventsXDerived *>(event)->getTypeMask() == kAnimEventXFaceTexture) {
		GAnimEventsXFaceTexture *faceTexture = static_cast<GAnimEventsXFaceTexture *>(event);
		ActorFaceStateSet *states = static_cast<RefPtr<ActorFaceStateSet> *>(stateSet)->get();
		RefPtr<GAnim> *slot = nullptr;
		int componentId = faceTexture->getComponentId();

		faceTexture->setEnabled(true);

		if (componentId > 0) {
			if (componentId <= 2) {
				slot = &states->eyes;
			} else {
				switch (componentId) {
				case 4:
					slot = &states->forehead;
					break;

				case 8:
					slot = &states->eyelids;
					break;

				case 16:
					slot = &states->mouth;
					break;

				case 32:
					slot = &states->face;
					break;

				default:
					break;
				}
			}
		}

		if (!slot) {
			warning("ActorFace::onStateSetLoaded(): illegal component code %d", componentId);
			return true;
		}

		if (!slot->get())
			slot->reset(g_engine->getAnim(states->animHandle)->clone(nullptr, 0));

		(*slot)->addEvent(event->clone(slot->get()));
		faceTexture->setEnabled(false);
	}

	return true;
}

RefPtr<ActorFaceStateSet> ActorFace::loadStateSet(const char *name) {
	RefPtr<ActorFaceStateSet> stateSet(new ActorFaceStateSet());

	stateSet->animHandle = g_engine->loadAnimHandle(name, -1, 0);
	g_engine->getAnim(stateSet->animHandle)->forEachEvent(onStateSetLoaded, kAnimEventExtended, &stateSet);
	return stateSet;
}

void ActorFace::lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority) {
	_eyes.lookAt(target, lowPriority, priority);
}

} // End of namespace Gk3

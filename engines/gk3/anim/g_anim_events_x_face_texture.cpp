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
#include "gk3/anim/g_anim_events_x_face_texture.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const char kFaceComponentCodes[] = "RLHEMF";

GAnimEventsXFaceTexture::GAnimEventsXFaceTexture(int32 frame, int actorId, int componentId, int extraComponentMask, const char *textureName, const BlitFx *blitFx, bool hasBitmap) : GAnimEventsXDerived(frame, 0, kAnimEventXFaceTexture), _enabled(true), _actorId(actorId), _componentId(componentId), _extraComponentMask(extraComponentMask), _blitFx(*blitFx), _hasBitmap(hasBitmap) {
	if (textureName)
		_textureName = textureName;

	_extraComponentMask &= ~_componentId;
}

GAnimEventsXFaceTexture::GAnimEventsXFaceTexture(const GAnimEventsXFaceTexture *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _enabled(source->_enabled), _actorId(source->_actorId), _componentId(source->_componentId), _extraComponentMask(source->_extraComponentMask), _textureName(source->_textureName), _blitFx(source->_blitFx), _hasBitmap(source->_hasBitmap) {
}

GAnimEventsX *GAnimEventsXFaceTexture::clone(GAnim *anim) {
	return new GAnimEventsXFaceTexture(this);
}

int GAnimEventsXFaceTexture::faceComponentMask(char code) {
	char upper = toupper(code);

	for (int i = 0; i < 6; i++) {
		if (upper == kFaceComponentCodes[i])
			return 1 << i;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Illegal face component code: '%c'.", upper);

	return 0;
}

GAnimEventsXFaceTexture *GAnimEventsXFaceTexture::parse(int32 frame, char *text, bool isFaceTexture) {
	char actorName[32];
	char token[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (!next)
		return nullptr;

	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor || !Gk3Engine::getActorFace(actor))
		return nullptr;

	char *cursor = Gk3Engine::getNextToken(token, 32, next);
	if (!cursor)
		return nullptr;

	Common::String texture;
	Common::String alphaName;
	int extraMask = 0;

	if (isFaceTexture) {
		texture = token;

		uint32 slash = texture.findFirstOf('/');
		if (slash != Common::String::npos) {
			alphaName = Common::String(texture.c_str() + slash + 1);
			texture.erase(slash);
		}

		cursor = Gk3Engine::getNextToken(token, 32, cursor);
	}

	if (!cursor || strlen(token) != 1)
		return nullptr;

	int componentMask = faceComponentMask(token[0]);
	if (!componentMask)
		return nullptr;

	bool valid = true;

	if (isFaceTexture && Gk3Engine::getNextToken(token, 32, cursor)) {
		int highest = Gk3Engine::highestSetBit(componentMask);

		for (const char *code = token; *code; code++) {
			int mask = faceComponentMask(*code);
			if (mask && Gk3Engine::highestSetBit(mask) <= highest)
				extraMask |= mask;
			else
				valid = false;
		}
	}

	if (!valid)
		return nullptr;

	BlitFx blitFx;
	bool hasBitmap = false;

	if (alphaName.size() != 0) {
		blitFx.function = 1;
		blitFx.alphaChannel = g_engine->getBitmap8(alphaName.c_str(), 0);
		hasBitmap = true;
	}

	return new GAnimEventsXFaceTexture(frame, actor->getNoun(), componentMask, extraMask, texture.size() != 0 ? texture.c_str() : nullptr, &blitFx, hasBitmap);
}

GAnimEventsXFaceTexture *GAnimEventsXFaceTexture::parseFaceTex(int32 frame, char *text) {
	return parse(frame, text, true);
}

GAnimEventsXFaceTexture *GAnimEventsXFaceTexture::parseUnfaceTex(int32 frame, char *text) {
	return parse(frame, text, false);
}

void GAnimEventsXFaceTexture::execute(GAnim *anim) {
	if (_enabled) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
		if (actor) {
			if (_textureName.size())
				actor->getFace()->pushTextureOverride(_componentId, _extraComponentMask, _textureName.c_str(), &_blitFx);
			else
				actor->getFace()->popTextureOverride(_componentId);
		}
	}
}

void GAnimEventsXFaceTexture::preload() {
	if (_enabled) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
		if (actor && _textureName.size()) {
			actor->getFace()->preloadTexture(_componentId, _textureName.c_str());

			if (_hasBitmap && _blitFx.alphaChannel)
				g_engine->getBitmap8Object(_blitFx.alphaChannel)->load();
		}
	}
}

void GAnimEventsXFaceTexture::acquire() {
	if (_enabled) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
		if (actor && _textureName.size()) {
			actor->getFace()->acquireTexture(_componentId, _textureName.c_str());

			if (_hasBitmap && _blitFx.alphaChannel)
				g_engine->getBitmap8Object(_blitFx.alphaChannel)->lock();
		}
	}
}

void GAnimEventsXFaceTexture::release() {
	if (_enabled) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
		if (actor && _textureName.size()) {
			actor->getFace()->releaseTexture(_componentId, _textureName.c_str());

			if (_hasBitmap && _blitFx.alphaChannel)
				g_engine->getBitmap8Object(_blitFx.alphaChannel)->unlock();
		}
	}
}

} // End of namespace Gk3

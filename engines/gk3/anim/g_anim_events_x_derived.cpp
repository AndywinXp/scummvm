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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/anim/g_anim_events_x_actor_cue.h"
#include "gk3/anim/g_anim_events_x_blink.h"
#include "gk3/anim/g_anim_events_x_camera.h"
#include "gk3/anim/g_anim_events_x_caption.h"
#include "gk3/anim/g_anim_events_x_dialogue.h"
#include "gk3/anim/g_anim_events_x_dialogue_cue.h"
#include "gk3/anim/g_anim_events_x_face_texture.h"
#include "gk3/anim/g_anim_events_x_footstep.h"
#include "gk3/anim/g_anim_events_x_glance.h"
#include "gk3/anim/g_anim_events_x_lip_synch.h"
#include "gk3/anim/g_anim_events_x_mood.h"
#include "gk3/anim/g_anim_events_x_play_sound_track.h"
#include "gk3/anim/g_anim_events_x_play_sound_track_tbs.h"
#include "gk3/anim/g_anim_events_x_sheep.h"
#include "gk3/anim/g_anim_events_x_speaker.h"
#include "gk3/anim/g_anim_events_x_speaker_caption.h"
#include "gk3/anim/g_anim_events_x_stop_all_sound_tracks.h"
#include "gk3/anim/g_anim_events_x_stop_sound_track.h"
#include "gk3/base/notify.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const char kFaceComponentCodes[] = "RLHEMF";

GAnimEventsX::GAnimEventsX(int32 frame, int32 category, uint32 flags) : _frame(frame), _category(category), _flags(flags), _sequence(g_engine->getAnimEventSequence()++) {
}

GAnimEventsX::~GAnimEventsX() {
}

void GAnimEventsX::preload() {
	acquire();
	release();
}

void GAnimEventsX::acquire() {
}

void GAnimEventsX::release() {
}

void GAnimEventsX::pause() {
}

void GAnimEventsX::resume() {
}

void GAnimEventsX::stop() {
}

void GAnimEventsX::onAnimStopped(int keepNotify) {
}

void GAnimEventsX::update(int32 frame) {
}

GAnimEventsXActorCue::GAnimEventsXActorCue(int32 frame, int actorId) : GAnimEventsXDerived(frame, 0, kAnimEventXActorCue), _actorId(actorId) {
}

GAnimEventsXActorCue::GAnimEventsXActorCue(const GAnimEventsXActorCue *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId) {
}

GAnimEventsX *GAnimEventsXActorCue::clone(GAnim *anim) {
	return new GAnimEventsXActorCue(this);
}

GAnimEventsXActorCue *GAnimEventsXActorCue::parseActorCue(int32 frame, char *name) {
	int actorNoun = Gk3Engine::getCharacterNounByName(name);
	if (actorNoun)
		return new GAnimEventsXActorCue(frame, actorNoun);

	return nullptr;
}

void GAnimEventsXActorCue::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		Notify notify(0, 0);

		actor->callToAttention(&notify, true);
	}
}

GAnimEventsXBlink::GAnimEventsXBlink(int32 frame, int actorId, int blinkAnimHandle) : GAnimEventsXDerived(frame, 0, kAnimEventXBlink), _actorId(actorId), _blinkAnimHandle(blinkAnimHandle) {
}

GAnimEventsXBlink::GAnimEventsXBlink(const GAnimEventsXBlink *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _blinkAnimHandle(source->_blinkAnimHandle) {
}

GAnimEventsX *GAnimEventsXBlink::clone(GAnim *anim) {
	return new GAnimEventsXBlink(this);
}

GAnimEventsX *GAnimEventsXBlink::parse(int32 frame, char *text) {
	char actorName[32];
	char animName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int animHandle = 0;

			if (Gk3Engine::getNextToken(animName, 32, next))
				animHandle = Gk3Engine::getAnimationHandleByName(animName, -1);

			return new GAnimEventsXBlink(frame, actor->getNoun(), animHandle);
		}
	}

	return nullptr;
}

void GAnimEventsXBlink::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor && actor->isFaceAttached())
		actor->getFace()->getEyelids()->blink(_blinkAnimHandle, false);
}

void GAnimEventsXBlink::preload() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->load();
}

void GAnimEventsXBlink::acquire() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->lock();
}

void GAnimEventsXBlink::release() {
	if (_blinkAnimHandle)
		g_engine->getAnim(_blinkAnimHandle)->unlock();
}

GAnimEventsXCamera::GAnimEventsXCamera(int32 frame, const char *cameraAngleName, bool glide) : GAnimEventsXDerived(frame, 0, kAnimEventXCamera), _cameraAngleName(cameraAngleName), _glide(glide) {
}

GAnimEventsXCamera::GAnimEventsXCamera(const GAnimEventsXCamera *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _cameraAngleName(source->_cameraAngleName), _glide(source->_glide) {
}

GAnimEventsX *GAnimEventsXCamera::clone(GAnim *anim) {
	return new GAnimEventsXCamera(this);
}

GAnimEventsX *GAnimEventsXCamera::parse(int32 frame, char *text) {
	if (!Gk3Engine::hasApp())
		return nullptr;

	char angleName[100];
	char glideName[20];
	char *next = Gk3Engine::getNextToken(angleName, 100, text);
	if (!next)
		return nullptr;

	if (!g_engine->getApp()->getCameraAngleMgr()->getAngle(angleName)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: camera angle '%s' does not exist.", angleName);

		return nullptr;
	}

	bool glide = false;

	if (Gk3Engine::getNextToken(glideName, 20, next))
		glide = Gk3Engine::stringsEqualIgnoreCase(glideName, "glide");

	return new GAnimEventsXCamera(frame, angleName, glide);
}

void GAnimEventsXCamera::execute(GAnim *anim) {
	Generics *generics = g_engine->getApp()->getGenerics();

	if (!_glide)
		generics->cutToCameraAngle(_cameraAngleName.c_str(), 0);
	else
		generics->glideToCameraAngle(nullptr, _cameraAngleName.c_str(), 0.0f);
}

GAnimEventsXCaption::GAnimEventsXCaption(int32 frame, const char *captionText) : GAnimEventsXDerived(frame, 0, kAnimEventXCaption), _captionText(captionText) {
}

GAnimEventsXCaption::GAnimEventsXCaption(const GAnimEventsXCaption *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _captionText(source->_captionText) {
}

GAnimEventsX *GAnimEventsXCaption::clone(GAnim *anim) {
	return new GAnimEventsXCaption(this);
}

GAnimEventsX *GAnimEventsXCaption::parse(int32 frame, char *text) {
	return new GAnimEventsXCaption(frame, text);
}

void GAnimEventsXCaption::execute(GAnim *anim) {
	g_engine->getApp()->getDialogueMgr()->setCaption(anim->getName(), _captionText.c_str());
}

GAnimEventsXDialogue::GAnimEventsXDialogue(int32 frame, const char *dialogueName) : GAnimEventsXDerived(frame, 0, kAnimEventXDialogue), _dialogueName(dialogueName), _dialogueAnimHandle(0) {
	Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(dialogueName);

	_dialogueAnimHandle = g_engine->loadAnimHandle(lineId.c_str(), 2, 0);
}

GAnimEventsXDialogue::GAnimEventsXDialogue(const GAnimEventsXDialogue *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _dialogueName(source->_dialogueName), _dialogueAnimHandle(source->_dialogueAnimHandle) {
}

GAnimEventsX *GAnimEventsXDialogue::clone(GAnim *anim) {
	return new GAnimEventsXDialogue(this);
}

GAnimEventsX *GAnimEventsXDialogue::parse(int32 frame, char *text) {
	return new GAnimEventsXDialogue(frame, text);
}

void GAnimEventsXDialogue::preload() {
	g_engine->getAnim(_dialogueAnimHandle)->load();
}

void GAnimEventsXDialogue::acquire() {
	g_engine->getAnim(_dialogueAnimHandle)->lock();
}

void GAnimEventsXDialogue::release() {
	g_engine->getAnim(_dialogueAnimHandle)->unlock();
}

void GAnimEventsXDialogue::execute(GAnim *anim) {
	Notify notify(0, 0);

	g_engine->getApp()->getDialogueMgr()->playDialogue(_dialogueName.c_str(), &notify, 1, false);
}

GAnimEventsXDialogueCue::GAnimEventsXDialogueCue(int32 frame) : GAnimEventsXDerived(frame, 0, kAnimEventXDialogueCue) {
}

GAnimEventsXDialogueCue::GAnimEventsXDialogueCue(const GAnimEventsXDialogueCue *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXDialogueCue::clone(GAnim *anim) {
	return new GAnimEventsXDialogueCue(this);
}

GAnimEventsX *GAnimEventsXDialogueCue::parse(int32 frame) {
	return new GAnimEventsXDialogueCue(frame);
}

void GAnimEventsXDialogueCue::execute(GAnim *anim) {
	g_engine->getApp()->getDialogueMgr()->performCue(anim->getName());
}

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

GAnimEventsXFootstep::GAnimEventsXFootstep(int32 frame, int actorId, bool isFootstep) : GAnimEventsXDerived(frame, 0, kAnimEventXFootstep), _actorId(actorId), _isFootstep(isFootstep) {
}

GAnimEventsXFootstep::GAnimEventsXFootstep(const GAnimEventsXFootstep *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _isFootstep(source->_isFootstep) {
}

GAnimEventsX *GAnimEventsXFootstep::clone(GAnim *anim) {
	return new GAnimEventsXFootstep(this);
}

GAnimEventsXFootstep *GAnimEventsXFootstep::create(int32 frame, char *name, bool isFootstep) {
	int actorNoun = Gk3Engine::getCharacterNounByName(name);
	if (actorNoun)
		return new GAnimEventsXFootstep(frame, actorNoun, isFootstep);

	return nullptr;
}

GAnimEventsXFootstep *GAnimEventsXFootstep::parseFootstep(int32 frame, char *name) {
	return create(frame, name, true);
}

GAnimEventsXFootstep *GAnimEventsXFootstep::parseFootscuff(int32 frame, char *name) {
	return create(frame, name, false);
}

void GAnimEventsXFootstep::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (_isFootstep)
			actor->playFootstepSound();
		else
			actor->playFootscuffSound();
	}
}

GAnimEventsXGlance::GAnimEventsXGlance(int32 frame, int actorId, int32 lookX, int32 lookY, int32 durationFrames) : GAnimEventsXDerived(frame, 0, kAnimEventXGlance), _actorId(actorId), _leftEyeLook(lookX, lookY), _rightEyeLook(lookX, lookY), _durationFrames(durationFrames) {
}

GAnimEventsXGlance::GAnimEventsXGlance(int32 frame, int actorId, int32 leftX, int32 leftY, int32 rightX, int32 rightY, int32 durationFrames) : GAnimEventsXDerived(frame, 0, kAnimEventXGlance), _actorId(actorId), _leftEyeLook(leftX, leftY), _rightEyeLook(rightX, rightY), _durationFrames(durationFrames) {
}

GAnimEventsXGlance::GAnimEventsXGlance(const GAnimEventsXGlance *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _leftEyeLook(source->_leftEyeLook), _rightEyeLook(source->_rightEyeLook), _durationFrames(source->_durationFrames) {
}

GAnimEventsX *GAnimEventsXGlance::clone(GAnim *anim) {
	return new GAnimEventsXGlance(this);
}

GAnimEventsX *GAnimEventsXGlance::parse(int32 frame, char *text) {
	char actorName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int32 leftX;
			int32 leftY;
			int32 duration;
			int32 rightX;
			int32 rightY;
			char *cursor = Gk3Engine::parseNextInt(&leftX, next);
			if (cursor) {
				cursor = Gk3Engine::parseNextInt(&leftY, cursor);
				if (cursor) {
					cursor = Gk3Engine::parseNextInt(&duration, cursor);
					if (cursor) {
						char *more = Gk3Engine::parseNextInt(&rightX, cursor);
						if (more && Gk3Engine::parseNextInt(&rightY, more))
							return new GAnimEventsXGlance(frame, actor->getNoun(), leftX, leftY, rightX, rightY, duration);

						return new GAnimEventsXGlance(frame, actor->getNoun(), leftX, leftY, duration);
					}
				}
			}
		}
	}

	return nullptr;
}

void GAnimEventsXGlance::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		int32 durationMs = _durationFrames * anim->getFrameRate();

		if (actor->isFaceAttached())
			actor->getFace()->getEyes()->glance(&_leftEyeLook.x, &_rightEyeLook.x, durationMs, 1, nullptr);
	}
}

GAnimEventsXLipSynch::GAnimEventsXLipSynch(int32 frame, int actorId, const char *mouthShapeName, int mouthSpriteHandle) : GAnimEventsXDerived(frame, 0, kAnimEventXLipSynch), _actorId(actorId), _mouthShapeName(mouthShapeName), _mouthSpriteHandle(mouthSpriteHandle) {
}

GAnimEventsXLipSynch::GAnimEventsXLipSynch(const GAnimEventsXLipSynch *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _mouthShapeName(source->_mouthShapeName), _mouthSpriteHandle(source->_mouthSpriteHandle) {
}

GAnimEventsX *GAnimEventsXLipSynch::clone(GAnim *anim) {
	return new GAnimEventsXLipSynch(this);
}

GAnimEventsXLipSynch *GAnimEventsXLipSynch::parseLipSynch(int32 frame, char *text) {
	char actorName[32];
	char shapeName[20];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next && Gk3Engine::getNextToken(shapeName, 20, next)) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor)) {
			int spriteHandle = actor->getFace()->getMouth()->getMouthShapeSprite(shapeName);
			return new GAnimEventsXLipSynch(frame, actor->getNoun(), shapeName, spriteHandle);
		}
	}

	return nullptr;
}

void GAnimEventsXLipSynch::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor && actor->isFaceAttached())
		actor->getFace()->getMouth()->setMouthShape(_mouthShapeName.c_str());
}

void GAnimEventsXLipSynch::preload() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->load();
}

void GAnimEventsXLipSynch::acquire() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->lock();
}

void GAnimEventsXLipSynch::release() {
	g_engine->getSpriteObject(_mouthSpriteHandle)->unlock();
}

GAnimEventsXMood::GAnimEventsXMood(int32 frame, int actorId, const char *moodName, bool isMood) : GAnimEventsXDerived(frame, 0, kAnimEventXMood), _actorId(actorId), _moodName(moodName), _isMood(isMood) {
}

GAnimEventsXMood::GAnimEventsXMood(const GAnimEventsXMood *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _actorId(source->_actorId), _moodName(source->_moodName), _isMood(source->_isMood) {
}

GAnimEventsX *GAnimEventsXMood::clone(GAnim *anim) {
	return new GAnimEventsXMood(this);
}

GAnimEventsX *GAnimEventsXMood::parseWithKind(int32 frame, char *text, bool isMood) {
	char actorName[32];
	char moodName[32];
	char *next = Gk3Engine::getNextToken(actorName, 32, text);
	if (next && Gk3Engine::getNextToken(moodName, 32, next)) {
		Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
		if (actor && Gk3Engine::getActorFace(actor))
			return new GAnimEventsXMood(frame, actor->getNoun(), moodName, isMood);
	}

	return nullptr;
}

GAnimEventsX *GAnimEventsXMood::parseMood(int32 frame, char *text) {
	return parseWithKind(frame, text, true);
}

GAnimEventsX *GAnimEventsXMood::parseExpression(int32 frame, char *text) {
	return parseWithKind(frame, text, false);
}

void GAnimEventsXMood::execute(GAnim *anim) {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (!_isMood) {
			if (actor->isFaceAttached())
				actor->getFace()->playExpression(_moodName.c_str());
		} else if (actor->isFaceAttached()) {
			actor->getFace()->setMood(_moodName.c_str());
		}
	}
}

void GAnimEventsXMood::preload() {
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor) {
		if (!_isMood) {
			if (actor->isFaceAttached())
				actor->getFace()->preloadExpression(_moodName.c_str());
		} else if (actor->isFaceAttached()) {
			actor->getFace()->preloadMood(_moodName.c_str());
		}
	}
}

GAnimEventsXPlaySoundTrack::GAnimEventsXPlaySoundTrack(int32 frame, const char *trackName) : GAnimEventsXDerived(frame, 0, kAnimEventXSoundTrack), _trackName(trackName) {
}

GAnimEventsXPlaySoundTrack::GAnimEventsXPlaySoundTrack(const GAnimEventsXPlaySoundTrack *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXPlaySoundTrack::clone(GAnim *anim) {
	return new GAnimEventsXPlaySoundTrack(this);
}

GAnimEventsXPlaySoundTrack *GAnimEventsXPlaySoundTrack::parsePlaySoundTrack(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXPlaySoundTrack(frame, text);

	return nullptr;
}

void GAnimEventsXPlaySoundTrack::execute(GAnim *anim) {
	g_engine->getApp()->getSoundTrackMgr()->playTrack(_trackName.c_str(), true);
}

GAnimEventsXPlaySoundTrackTBS::GAnimEventsXPlaySoundTrackTBS(int32 frame, const char *trackName) : GAnimEventsXDerived(frame, kAnimEventFlagStop, kAnimEventXSoundTrack), _trackName(trackName) {
}

GAnimEventsXPlaySoundTrackTBS::GAnimEventsXPlaySoundTrackTBS(const GAnimEventsXPlaySoundTrackTBS *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXPlaySoundTrackTBS::clone(GAnim *anim) {
	return new GAnimEventsXPlaySoundTrackTBS(this);
}

GAnimEventsXPlaySoundTrackTBS *GAnimEventsXPlaySoundTrackTBS::parsePlaySoundTrackTBS(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXPlaySoundTrackTBS(frame, text);

	return nullptr;
}

void GAnimEventsXPlaySoundTrackTBS::execute(GAnim *anim) {
	g_engine->getApp()->getSoundTrackMgr()->playTrack(_trackName.c_str(), true);
}

void GAnimEventsXPlaySoundTrackTBS::stop() {
	Notify notify(0, 0);

	g_engine->getApp()->getSoundTrackMgr()->stopTrack(_trackName.c_str(), &notify);
}

GAnimEventsXStopSoundTrack::GAnimEventsXStopSoundTrack(int32 frame, const char *trackName) : GAnimEventsXDerived(frame, 0, kAnimEventXSoundTrack), _trackName(trackName) {
}

GAnimEventsXStopSoundTrack::GAnimEventsXStopSoundTrack(const GAnimEventsXStopSoundTrack *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXStopSoundTrack::clone(GAnim *anim) {
	return new GAnimEventsXStopSoundTrack(this);
}

GAnimEventsXStopSoundTrack *GAnimEventsXStopSoundTrack::parseStopSoundTrack(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXStopSoundTrack(frame, text);

	return nullptr;
}

void GAnimEventsXStopSoundTrack::execute(GAnim *anim) {
	Notify notify(0, 0);

	g_engine->getApp()->getSoundTrackMgr()->stopTrack(_trackName.c_str(), &notify);
}

GAnimEventsXStopAllSoundTracks::GAnimEventsXStopAllSoundTracks(int32 frame) : GAnimEventsXDerived(frame, 0, kAnimEventXSoundTrack) {
}

GAnimEventsXStopAllSoundTracks::GAnimEventsXStopAllSoundTracks(const GAnimEventsXStopAllSoundTracks *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask) {
}

GAnimEventsX *GAnimEventsXStopAllSoundTracks::clone(GAnim *anim) {
	return new GAnimEventsXStopAllSoundTracks(this);
}

GAnimEventsXStopAllSoundTracks *GAnimEventsXStopAllSoundTracks::parseStopAllSoundTracks(int32 frame) {
	return new GAnimEventsXStopAllSoundTracks(frame);
}

void GAnimEventsXStopAllSoundTracks::execute(GAnim *anim) {
	g_engine->getApp()->getSoundTrackMgr()->destroyAllTracks();
}

GAnimEventsXSheep::GAnimEventsXSheep(int32 frame, const char *sheepCommand) : GAnimEventsXDerived(frame, 0, kAnimEventXSheep), _sheepCommand(sheepCommand) {
}

GAnimEventsXSheep::GAnimEventsXSheep(const GAnimEventsXSheep *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _sheepCommand(source->_sheepCommand) {
}

GAnimEventsX *GAnimEventsXSheep::clone(GAnim *anim) {
	return new GAnimEventsXSheep(this);
}

GAnimEventsXSheep *GAnimEventsXSheep::parseSheep(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXSheep(frame, text);

	return nullptr;
}

void GAnimEventsXSheep::execute(GAnim *anim) {
	g_engine->getApp()->getSheepEngine()->runCommand("AnimSheepEvent", _sheepCommand.c_str(), nullptr, nullptr);
}

GAnimEventsXSpeaker::GAnimEventsXSpeaker(int32 frame, int speakerNoun) : GAnimEventsXDerived(frame, 0, kAnimEventXSpeaker), _speakerNoun(speakerNoun) {
}

GAnimEventsXSpeaker::GAnimEventsXSpeaker(const GAnimEventsXSpeaker *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _speakerNoun(source->_speakerNoun) {
}

GAnimEventsX *GAnimEventsXSpeaker::clone(GAnim *anim) {
	return new GAnimEventsXSpeaker(this);
}

GAnimEventsX *GAnimEventsXSpeaker::parse(int32 frame, char *text) {
	char name[32];
	int speakerNoun = 0;

	if (!Gk3Engine::getNextToken(name, 32, text))
		return nullptr;

	if (!Gk3Engine::stringsEqualIgnoreCase(name, "UNKNOWN")) {
		uint32 length = strlen(name);
		if (length > 3) {
			char *suffix = &name[length - 3];
			if (!scumm_stricmp(suffix, "_VO"))
				*suffix = 0;
		}

		speakerNoun = Gk3Engine::getCharacterNounByName(name);
	}

	return new GAnimEventsXSpeaker(frame, speakerNoun);
}

void GAnimEventsXSpeaker::execute(GAnim *anim) {
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();

	if (_speakerNoun) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_speakerNoun);
		if (actor)
			dialogueMgr->setSpeakerActor(anim->getName(), actor);
		else
			dialogueMgr->setSpeakerNoun(anim->getName(), _speakerNoun);
	} else {
		dialogueMgr->clearSpeaker(anim->getName());
	}
}

GAnimEventsXSpeakerCaption::GAnimEventsXSpeakerCaption(int32 frame, int speakerNoun, int32 durationFrames, const char *captionText) : GAnimEventsXDerived(frame, kAnimEventFlagUpdate | kAnimEventFlagStop, kAnimEventXSpeakerCaption), _speakerNoun(speakerNoun), _captionText(captionText), _captionId(0), _ownerAnim(nullptr), _durationFrames(durationFrames) {
}

GAnimEventsXSpeakerCaption::GAnimEventsXSpeakerCaption(const GAnimEventsXSpeakerCaption *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _speakerNoun(0), _captionId(0), _ownerAnim(nullptr), _durationFrames(0) {
}

GAnimEventsX *GAnimEventsXSpeakerCaption::clone(GAnim *anim) {
	return new GAnimEventsXSpeakerCaption(this);
}

GAnimEventsXSpeakerCaption *GAnimEventsXSpeakerCaption::parseSpeakerCaption(int32 frame, char *text) {
	char endFrameText[32];
	char nounName[32];
	char *next = Gk3Engine::getNextToken(endFrameText, 32, text);
	if (next) {
		char *captionText = Gk3Engine::getNextToken(nounName, 32, next);
		if (captionText) {
			int noun;

			if (Gk3Engine::stringToNoun(nounName, &noun)) {
				int32 durationFrames = 1 - frame + atoi(endFrameText);
				return new GAnimEventsXSpeakerCaption(frame, noun, durationFrames, captionText);
			}
		}
	}

	return nullptr;
}

void GAnimEventsXSpeakerCaption::preload() {
	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->preloadSpeakerFont(_speakerNoun);
}

void GAnimEventsXSpeakerCaption::execute(GAnim *anim) {
	_ownerAnim = anim;
}

void GAnimEventsXSpeakerCaption::update(int32 frame) {
	if (_ownerAnim) {
		uint32 startMs = (uint32)chopAdd(chopMul(chopDiv(chopFromInt(_frame), (uint32)_ownerAnim->getFrameRate()), 1000.0f), 0.5f);
		int32 playedMs = (int32)chopAdd(chopMul(chopDiv(chopFromInt(frame), (uint32)_ownerAnim->getFrameRate()), 1000.0f), 0.5f);
		LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
		Layer *movieLayer = *layerMgr->getLayerSlot(12, true);
		if (movieLayer->isTop()) {
			int32 totalMs;

			static_cast<MovieLayer *>(*layerMgr->getLayerSlot(12, true))->getPlaybackTimes(&playedMs, &totalMs);
		}

		if ((uint32)playedMs >= startMs && !_captionId) {
			_captionId = layerMgr->getCaptionMgr()->addCaption(_captionText.c_str(), _speakerNoun);
			layerMgr->getCaptionMgr()->startCaptionTimer(_captionId, _durationFrames * _ownerAnim->getFrameRate(), 0);
		}
	}
}

void GAnimEventsXSpeakerCaption::stop() {
	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->removeCaption(_captionId);
	_captionId = 0;
}

} // End of namespace Gk3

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

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x_speaker_caption.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/movie_layer.h"

namespace Gk3 {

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
		uint32 startMs = (uint32)((float)_frame / (double)(uint32)_ownerAnim->getFrameRate() * 1000.0 + 0.5);
		int32 playedMs = (int32)((float)frame / (double)(uint32)_ownerAnim->getFrameRate() * 1000.0 + 0.5);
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

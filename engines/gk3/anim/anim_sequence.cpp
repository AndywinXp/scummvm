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
#include "gk3/anim/anim_sequence.h"
#include "gk3/anim/series_sequence.h"
#include "gk3/anim/strip_sequence.h"
#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimSequence::AnimSequence(ConfigFile *config) : _locked(false) {
	_frameRate = config->getInt("Frame Rate", 15);
	config->getBlitFx(&_blitFx, "");
}

AnimSequence::AnimSequence(int frameRate) : _frameRate(frameRate), _locked(false) {
}

AnimSequence::AnimSequence(uint32 dynamicCtor) : _frameRate(0), _locked(false) {
}

AnimSequence::AnimSequence(const AnimSequence &other) : _frameRate(other._frameRate), _blitFx(other._blitFx), _locked(false) {
}

AnimSequence::~AnimSequence() {
}

void AnimSequence::serializeFieldsCallback(AnimSequence *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimSequence::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mFrameRate", &_frameRate, &defaultZero);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mLocked", &_locked, &defaultFalse);
}

void AnimSequence::lock() {
	_locked = true;
}

void AnimSequence::unlock() {
	_locked = false;
}

void AnimSequence::inheritLock(const AnimSequence *other) {
	if (other->_locked)
		lock();
}

void AnimSequence::forceLoad() {
	if (!_locked) {
		if (_blitFx.alphaChannel) {
			g_engine->lockBitmap8Pixels(_blitFx.alphaChannel, nullptr);
			g_engine->unlockBitmap8Pixels(_blitFx.alphaChannel);
		}

		lock();
		unlock();
	}
}

AnimSequence *AnimSequence::createFromData(ConfigFile *config) {
	Common::String type = config->getString("Sequence Type", "");
	if (Gk3Engine::stringsEqualIgnoreCase(type.c_str(), "Series"))
		return new SeriesSequence(config);

	return new StripSequence(config);
}

} // End of namespace Gk3

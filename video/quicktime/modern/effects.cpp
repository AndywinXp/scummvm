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

#include "video/quicktime/modern/effects.h"

#include "common/endian.h"
#include "common/ptr.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_core.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagSource = MKTAG('s', 'r', 'c', ' ');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');

// Whatever an effect does is written in 32 bit pixels with the blue byte first
const OSType kEffectFormat = kPixel32BGRA;

} // End of anonymous namespace

EffectCodec::EffectCodec(const char *name, Version version, uint sourceCount) : _name(name), _version(version), _sourceCount(sourceCount) {
}

ComponentResult EffectCodec::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	info = CodecInfo();
	info.typeName = _name;
	info.vendor = MKTAG('a', 'p', 'p', 'l');
	info.formatFlags = kCodecFormatEffect;
	return kNoErr;
}

ComponentResult EffectCodec::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	// The effect makes its picture in a buffer of its own that the ICM draws into the movie
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.flags = kIcmRequiresOffscreen;
	wants.bandMin = (uint16)frame.description->video.height;
	wants.bandInc = wants.bandMin;
	wants.pixelFormats.push_back(kEffectFormat);
	return kNoErr;
}

ComponentResult EffectCodec::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	if (!frame.effect || !frame.destination || !frame.description || !frame.data)
		return kParamErr;

	AtomContainer parameters;
	if (!parameters.load(frame.data, frame.size))
		return kCodecBadDataErr;

	// The sources are the 'src ' atoms in the order of their ids; each holds the name that the input map of the track binds
	const int width = frame.description->video.width;
	const int height = frame.description->video.height;
	Common::Array<const Graphics::Surface *> sources;
	const uint count = parameters.countChildren(0, kTagSource);
	for (uint id = 1; id <= count; id++) {
		const AtomContainer::Atom atom = parameters.findChildById(0, kTagSource, (int32)id);
		uint32 size = 0;
		const byte *data = atom ? parameters.dataOf(atom, size) : nullptr;
		if (!data || size < 4)
			return kParamErr;

		const Graphics::Surface *picture = frame.effect->source(READ_BE_UINT32(data), width, height);
		if (!picture)
			return kCodecNothingToBlitErr;

		sources.push_back(picture);
	}

	if (sources.size() < _sourceCount)
		return kParamErr;

	const EffectTime &timing = frame.effect->frameTime();
	const EffectFrame effect(parameters, sources, timing, *frame.destination, _version);
	const ComponentResult result = render(effect);
	if (result != kNoErr)
		return result;

	// The unused byte of the pixels of the original is opaque in the surfaces of the movie
	Graphics::Surface &picture = *frame.destination;
	for (int y = 0; y < height && y < picture.h; y++) {
		byte *row = static_cast<byte *>(picture.getBasePtr(0, y));
		for (int x = 0; x < width && x < picture.w; x++)
			row[x * 4 + 3] = 0xFF;
	}

	completion = 3;
	return kNoErr;
}

int32 effectNumberParameter(const EffectFrame &frame, OSType type, uint32 tweenType, int32 first, int32 last) {
	const AtomContainer &parameters = frame.parameters;
	const TimeValue elapsed = frame.timing.elapsed();
	const TimeValue duration = frame.timing.virtualDuration;

	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (atom) {
		// The sample gives a tween of its own (the releases from 5.02 on count any child, the older ones only the data) or a plain number
		const uint children = parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData);
		if (children > 0) {
			Tween tween(parameters, frame.version);
			TweenOutput output;
			if (tween.init(atom, duration) == kNoErr && tween.doTween(elapsed, output) == kNoErr && output.size() >= 4)
				return output.int32Value();

			return first;
		}

		uint32 size = 0;
		const byte *data = parameters.dataOf(atom, size);
		if (data && size == 4)
			return (int32)READ_BE_UINT32(data);

		return first;
	}

	// There is none: the value goes from the first to the last over the length of the effect
	if (first == last)
		return first;

	byte values[8];
	WRITE_BE_UINT32(values, (uint32)first);
	WRITE_BE_UINT32(values + 4, (uint32)last);
	TweenOutput output;
	if (tweenBuiltinValue(tweenType, values, sizeof(values), tweenPercent(elapsed, duration), frame.version, output) != kNoErr || output.size() < 4)
		return first;

	return output.int32Value();
}

Fixed effectFixedParameter(const EffectFrame &frame, OSType type, Fixed first, Fixed last) {
	return effectNumberParameter(frame, type, kTweenFixed, first, last);
}

namespace {

struct EffectRegistration {
	OSType effect;
	const char *name;
	EffectCodec *(*create)(Version version);
	Version since;   // The first release that has the effect.
};

const EffectRegistration kEffects[] = {
	{MKTAG('b', 'r', 'c', 'o'), "Brightness and Contrast", createBrightnessEffect, kVersion4_12},
	{MKTAG('d', 's', 'l', 'v'), "Cross Fade", createDissolveEffect, kVersion3_0},
	{MKTAG('p', 'u', 's', 'h'), "Push", createPushEffect, kVersion3_0},
	{MKTAG('s', 'l', 'i', 'd'), "Slide", createSlideEffect, kVersion3_0},
	{MKTAG('s', 'o', 'l', 'r'), "Solarize", createSolarizeEffect, kVersion3_0}
};

} // End of anonymous namespace

uint registerEffectCodecs(QuickTime::ComponentManager &manager, Version version) {
	uint registered = 0;
	for (uint i = 0; i < ARRAYSIZE(kEffects); i++) {
		if (version < kEffects[i].since)
			continue;

		EffectCodec *codec = kEffects[i].create(version);
		ComponentInfo info;
		info.name = kEffects[i].name;
		const ComponentID id = manager.registerComponent(ComponentDescription(kImageCodecComponentType, kEffects[i].effect, MKTAG('a', 'p', 'p', 'l')), info,
			codec, kRegisterOwned);
		if (id)
			registered++;
		else
			delete codec;
	}

	// The vector pictures are drawn by a codec of the same kind that has no sources
	ImageCodec *curve = createCurveCodec(version);
	ComponentInfo info;
	info.name = "Curve";
	if (manager.registerComponent(ComponentDescription(kImageCodecComponentType, MKTAG('p', 'a', 't', 'h'), MKTAG('a', 'p', 'p', 'l')), info, curve,
			kRegisterOwned))
		registered++;
	else
		delete curve;

	return registered;
}

} // End of namespace QuickTimeModern

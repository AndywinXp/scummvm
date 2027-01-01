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

// What an effect writes unless it says otherwise: 32 bit pixels with the blue byte first
const OSType kDefaultFormat = kPixel32BGRA;

// The tag of the destination of a frame; the format of the surface when the ICM left the tag of the frame to its default
OSType formatOfSurface(const Graphics::Surface &surface) {
	const OSType tag = pixelFormatTagOf(surface.format, 0);
	return tag ? tag : (OSType)kDefaultFormat;
}

} // End of anonymous namespace

const Graphics::Surface *EffectContext::sourceInFormat(OSType name, int width, int height, OSType format) {
	return format == kPixel32BGRA ? source(name, width, height) : nullptr;
}

bool EffectContext::sourceFields(OSType name, EffectFields &fields) {
	return false;
}

void EffectCodec::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	list.push_back(kDefaultFormat);
}

void effectPixelFormatList(Version version, OSType destination, const OSType *supported, const OSType *fallback, Common::Array<OSType> &list) {
	// A picture of 16 bits cannot be drawn into a destination of 24 bits: the ICM goes on to the next format of the list. A palette takes
	// them: the ICM dithers a picture of 16 bits to the colours of the display
	const bool skip16 = destination == kPixel24RGB || destination == kPixel24BGR;

	// The window of the original keeps its 24 bit pixels in the order of a Windows bitmap
	if (destination == kPixel24RGB && version >= kVersion4_12)
		destination = kPixel24BGR;

	for (const OSType *format = supported; *format; format++) {
		if (*format == destination) {
			list.push_back(destination);
			return;
		}
	}

	for (const OSType *format = fallback; *format; format++) {
		if (skip16 && (*format == kPixel16LE555 || *format == kPixel16LE565 || *format == kPixel16BE555))
			continue;

		list.push_back(*format);
	}
}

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
	pixelFormats(frame.destinationFormat, wants.pixelFormats);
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
	const OSType format = formatOfSurface(*frame.destination);
	OSType sourcesFormat = sourceFormat(format);

	// 3.0 on a display of 15 bits has big endian words, which the pictures that it does not convert are read as
	if (_version < kVersion4_12 && frame.displayFormat == kPixel16LE555 && sourcesFormat == kPixel16LE555)
		sourcesFormat = kPixel16BE555;
	Common::Array<const Graphics::Surface *> sources;
	const uint count = parameters.countChildren(0, kTagSource);
	for (uint id = 1; id <= count; id++) {
		const AtomContainer::Atom atom = parameters.findChildById(0, kTagSource, (int32)id);
		uint32 size = 0;
		const byte *data = atom ? parameters.dataOf(atom, size) : nullptr;
		if (!data || size < 4)
			return kParamErr;

		const Graphics::Surface *picture = frame.effect->sourceInFormat(READ_BE_UINT32(data), width, height, sourcesFormat);
		if (!picture)
			return kCodecNothingToBlitErr;

		sources.push_back(picture);
	}

	if (sources.size() < _sourceCount)
		return kParamErr;

	// The first source says how its frames are made of fields
	EffectFields fields;
	if (count > 0) {
		const AtomContainer::Atom first = parameters.findChildById(0, kTagSource, 1);
		uint32 firstSize = 0;
		const byte *firstName = first ? parameters.dataOf(first, firstSize) : nullptr;
		if (!firstName || firstSize < 4 || !frame.effect->sourceFields(READ_BE_UINT32(firstName), fields))
			fields = EffectFields();
	}

	const EffectTime &timing = frame.effect->frameTime();
	const EffectFrame effect(parameters, sources, timing, *frame.destination, _version, frame.accuracy, format, fields, frame.palette, frame.paletteSize);
	const ComponentResult result = render(effect);
	if (result != kNoErr)
		return result;

	// The unused byte of the pixels of the original is opaque in the surfaces of the movie
	Graphics::Surface &picture = *frame.destination;
	const bool hasAlphaByte = picture.format.bytesPerPixel == 4;
	for (int y = 0; y < height && y < picture.h && hasAlphaByte && !writesAlpha(); y++) {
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

bool effectNumberParameterIsValid(const EffectFrame &frame, OSType type) {
	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (!atom)
		return true;

	if (parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData) > 0)
		return true;

	uint32 size = 0;
	return parameters.dataOf(atom, size) && size == 4;
}

EffectNumber effectNumberParameterChecked(const EffectFrame &frame, OSType type, uint32 tweenType, int32 first, int32 last) {
	EffectNumber number;
	number.valid = true;
	number.value = effectNumberParameter(frame, type, tweenType, first, last);

	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (atom && parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData) == 0) {
		uint32 size = 0;
		const byte *data = parameters.dataOf(atom, size);
		if (!data || size != 4) {
			number.valid = false;
			byte bytes[4] = {0, 0, 0, 0};
			if (data)
				memcpy(bytes, data, MIN<uint32>(size, 4));

			number.value = (int32)READ_LE_UINT32(bytes);
		}
	}

	return number;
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
	{MKTAG('b', 'l', 'n', 'd'), "Alpha Compositor", createAlphaCompositorEffect, kVersion3_0},
	{MKTAG('b', 'l', 'u', 'r'), "Blur", createBlurEffect, kVersion3_0},
	{MKTAG('b', 'r', 'c', 'o'), "Brightness and Contrast", createBrightnessEffect, kVersion4_12},
	{MKTAG('c', 'k', 'e', 'y'), "Chroma Key", createChromaKeyEffect, kVersion3_0},
	{MKTAG('d', 's', 'l', 'v'), "Cross Fade", createDissolveEffect, kVersion3_0},
	{MKTAG('e', 'd', 'g', 'e'), "Edge Detection", createEdgeDetectionEffect, kVersion3_0},
	{MKTAG('e', 'm', 'b', 's'), "Emboss", createEmbossEffect, kVersion3_0},
	{MKTAG('f', 'm', 'n', 's'), "Film Noise", createFilmNoiseEffect, kVersion3_0},
	{MKTAG('g', 'a', 'i', 'n'), "Alpha Gain", createAlphaGainEffect, kVersion3_0},
	{MKTAG('g', 'e', 'n', 'k'), "General Convolution", createGeneralConvolutionEffect, kVersion3_0},
	{MKTAG('h', 's', 'l', 'b'), "HSL Balance", createHslBalanceEffect, kVersion3_0},
	{MKTAG('l', 'e', 'n', 's'), "Lens Flare", createLensFlareEffect, kVersion4_12},
	{MKTAG('m', 'a', 't', 't'), "Gradient Wipe", createGradientWipeEffect, kVersion3_0},
	{MKTAG('m', 'p', 'l', 'o'), "Implode", createImplodeEffect, kVersion3_0},
	{MKTAG('p', 'u', 's', 'h'), "Push", createPushEffect, kVersion3_0},
	{MKTAG('r', 'g', 'b', 'b'), "RGB Balance", createRgbBalanceEffect, kVersion3_0},
	{MKTAG('s', 'h', 'r', 'p'), "Sharpen", createSharpenEffect, kVersion3_0},
	{MKTAG('s', 'l', 'i', 'd'), "Slide", createSlideEffect, kVersion3_0},
	{MKTAG('s', 'm', 'p', 't'), "Wipe", createSmpteEffect, kVersion3_0},
	{MKTAG('s', 'o', 'l', 'r'), "Solarize", createSolarizeEffect, kVersion3_0},
	{MKTAG('t', 'i', 'n', 't'), "Tint", createTintEffect, kVersion3_0},
	{MKTAG('t', 'r', 'a', 'v'), "Travelling Matte", createTravelingMatteEffect, kVersion5_02},
	{MKTAG('x', 'p', 'l', 'o'), "Explode", createExplodeEffect, kVersion3_0},
	{MKTAG('z', 'o', 'o', 'm'), "Zoom", createZoomEffect, kVersion4_12}
};

// The names under which the wipe is registered once more. They are other components of their own, with another name and
// description, that draw with the same wipe
struct SmpteAlias {
	OSType effect;
	const char *name;
	const char *info;
};

const SmpteAlias kSmpteAliases[] = {
	{MKTAG('s', 'm', 'p', '2'), "Iris", "Does Iris Effects"},
	{MKTAG('s', 'm', 'p', '3'), "Radial", "Does Radial Effects"},
	{MKTAG('s', 'm', 'p', '4'), "Matrix Wipe", "Does Matrix Effects"}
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

	for (uint i = 0; i < ARRAYSIZE(kSmpteAliases); i++) {
		EffectCodec *codec = createSmpteEffect(version);
		ComponentInfo info;
		info.name = kSmpteAliases[i].name;
		info.info = kSmpteAliases[i].info;
		const ComponentID id = manager.registerComponent(ComponentDescription(kImageCodecComponentType, kSmpteAliases[i].effect, MKTAG('a', 'p', 'p', 'l')), info,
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

	// The ripple moves the pixels that its destination holds: it has no sources either
	ImageCodec *ripple = createRippleCodec(version);
	info.name = "Ripple";
	if (manager.registerComponent(ComponentDescription(kImageCodecComponentType, MKTAG('r', 'i', 'p', 'l'), MKTAG('a', 'p', 'p', 'l')), info, ripple,
			kRegisterOwned))
		registered++;
	else
		delete ripple;

	// The flames are made by a codec as well, from the parameters of the frame alone
	ImageCodec *fire = createFireCodec(version);
	info.name = "Fire";
	if (manager.registerComponent(ComponentDescription(kImageCodecComponentType, MKTAG('f', 'i', 'r', 'e'), MKTAG('a', 'p', 'p', 'l')), info, fire,
			kRegisterOwned))
		registered++;
	else
		delete fire;

	return registered;
}

} // End of namespace QuickTimeModern

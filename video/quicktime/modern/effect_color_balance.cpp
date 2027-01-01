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

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/effect_pixels.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_core.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagData = MKTAG('d', 'a', 't', 'a');
const OSType kTagRedFactor = MKTAG('r', 'm', 'u', 'l');
const OSType kTagGreenFactor = MKTAG('g', 'm', 'u', 'l');
const OSType kTagBlueFactor = MKTAG('b', 'm', 'u', 'l');
const OSType kTagHueFactor = MKTAG('h', 'm', 'u', 'l');
const OSType kTagSaturationFactor = MKTAG('s', 'm', 'u', 'l');
const OSType kTagValueFactor = MKTAG('v', 'm', 'u', 'l');
const OSType kTagTint = MKTAG('t', 'i', 'n', 't');
const OSType kTagForeground = MKTAG('f', 'o', 'r', 'e');
const OSType kTagBackground = MKTAG('b', 'a', 'c', 'k');
const OSType kTagBrightness = MKTAG('b', 'r', 'i', 'g');
const OSType kTagContrast = MKTAG('c', 'o', 'n', 't');

// The formats that the effects write, and the ones that they ask for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel32ARGB, kPixel16BE555, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// A table that gives each level of a channel the level that it is brought to.
struct ChannelTables {
	byte red[256];
	byte green[256];
	byte blue[256];
};

struct ColorValue {
	uint16 red;
	uint16 green;
	uint16 blue;

	ColorValue() : red(0), green(0), blue(0) {}
	ColorValue(uint16 r, uint16 g, uint16 b) : red(r), green(g), blue(b) {}
};

// ---------------------------------------------------------------------------------------------
// Pixel kernels. The pixels are 32 bit words with the blue byte first in memory.

byte *pixelRow(Graphics::Surface &surface, int y) {
	return static_cast<byte *>(surface.getBasePtr(0, y));
}

const byte *pixelRow(const Graphics::Surface &surface, int y) {
	return static_cast<const byte *>(surface.getBasePtr(0, y));
}

// Every channel goes through the table of its own. With byLuminance the tables are all indexed by
// the brightness of the pixel (0.299 red, 0.587 green, 0.114 blue) instead.
void applyTables(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, const ChannelTables &tables, bool byLuminance) {
	const EffectLevels levels(out);
	for (int y = 0; y < height; y++) {
		const byte *from = pixelRow(source, y);
		byte *to = pixelRow(out, y);
		for (int x = 0; x < width; x++, from += levels.bytes, to += levels.bytes) {
			const EffectChannels pixel = effectUnpack(from, levels);
			if (byLuminance) {
				const uint32 index = (uint32)((int32)(19589 * pixel.red + 38443 * pixel.green + 7497 * pixel.blue) >> 16);
				effectPack(to, tables.red[index], tables.green[index], tables.blue[index], pixel.kept, levels);
			} else {
				effectPack(to, tables.red[pixel.red], tables.green[pixel.green], tables.blue[pixel.blue], pixel.kept, levels);
			}
		}
	}
}

const Fixed kHueNone = 327680000;     // The hue of a gray, which no rotation changes.
const Fixed kHueSix = 6 << 16;        // The hue wraps after six sectors.
const Fixed kOne = 0x10000;

// The three channels of a colour of hue, saturation and value, all of them 16.16 numbers of the
// range 0 to 1.
struct Chroma {
	int32 red;
	int32 green;
	int32 blue;

	Chroma() : red(0), green(0), blue(0) {}
};

// The hue (0 to 6, or kHueNone) and the saturation of a colour, from the smallest and the largest
// of its channels.
void rgbToHueSaturation(Fixed red, Fixed green, Fixed blue, Fixed &largest, Fixed &hue, Fixed &saturation) {
	Fixed smallest = MIN(MIN(red, green), blue);
	largest = MAX(MAX(red, green), blue);
	if (largest == smallest) {
		hue = kHueNone;
		saturation = 0;
		return;
	}

	Fixed difference;
	Fixed sector;
	if (smallest == red) {
		difference = green - blue;
		sector = 3 << 16;
	} else if (smallest == green) {
		difference = blue - red;
		sector = 5 << 16;
	} else {
		difference = red - green;
		sector = kOne;
	}

	const Fixed range = largest - smallest;
	hue = sector - fixDiv(difference, range);
	saturation = fixDiv(range, largest);
}

// Rotate the hue by a number of sectors and bring it back into the range. QuickTime 4 wraps a
// negative hue around; the older releases mirror it.
Fixed rotateHue(Fixed hue, Fixed shift, Version version) {
	hue += shift;
	if (hue <= kHueSix) {
		if (hue < 0) {
			if (version >= kVersion4_12)
				hue += kHueSix;
			else
				hue = -hue;
		}
	} else {
		hue -= kHueSix;
	}

	return hue;
}

Fixed clipUnit(Fixed value) {
	return CLIP<Fixed>(value, 0, kOne);
}

// The channels of the colour of a hue, a saturation and a value. A hue that no sector takes (a
// large rotation) leaves the channels as they were.
void hueToChroma(Fixed hue, Fixed saturation, Fixed value, Chroma &chroma) {
	if (hue == kHueNone) {
		chroma.red = chroma.green = chroma.blue = value;
		return;
	}

	const Fixed whole = (Fixed)((uint32)hue & 0xFFFF0000u);
	const Fixed fraction = hue - whole;
	const Fixed p = fixMul(value, kOne - saturation);
	const Fixed q = fixMul(value, kOne - fixMul(saturation, fraction));
	const Fixed t = fixMul(value, kOne - fixMul(saturation, kOne - fraction));

	switch (((uint32)whole + 0x8000u) >> 16) {
	case 0:
	case 6:
		chroma.red = value;
		chroma.green = t;
		chroma.blue = p;
		break;
	case 1:
		chroma.red = q;
		chroma.green = value;
		chroma.blue = p;
		break;
	case 2:
		chroma.red = p;
		chroma.green = value;
		chroma.blue = t;
		break;
	case 3:
		chroma.red = p;
		chroma.green = q;
		chroma.blue = value;
		break;
	case 4:
		chroma.red = t;
		chroma.green = p;
		chroma.blue = value;
		break;
	case 5:
		chroma.red = value;
		chroma.green = p;
		chroma.blue = q;
		break;
	default:
		break;
	}
}

byte chromaToLevel(int32 channel, int scale) {
	const int32 level = (fixMul(scale << 16, channel) + 0x8000) >> 16;
	return (byte)CLIP<int32>(level, 0, scale);
}

void applyHsl(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, Fixed hueShift, Fixed saturationFactor,
		Fixed valueFactor, Version version) {
	const EffectLevels levels(out);

	// The chroma is kept from a pixel to the next one
	Chroma chroma;
	for (int y = 0; y < height; y++) {
		const byte *from = pixelRow(source, y);
		byte *to = pixelRow(out, y);
		for (int x = 0; x < width; x++, from += levels.bytes, to += levels.bytes) {
			const EffectChannels pixel = effectUnpack(from, levels);
			const Fixed red = fixRatio(pixel.red, levels.scale);
			const Fixed green = fixRatio(pixel.green, levels.scale);
			const Fixed blue = fixRatio(pixel.blue, levels.scale);

			Fixed largest, hue, saturation;
			rgbToHueSaturation(red, green, blue, largest, hue, saturation);
			if (hue != kHueNone)
				hue = rotateHue(hue, hueShift, version);

			saturation = clipUnit(fixMul(saturation, saturationFactor));
			const Fixed value = clipUnit(fixMul(largest, valueFactor));
			hueToChroma(hue, saturation, value, chroma);

			effectPack(to, chromaToLevel(chroma.red, levels.scale), chromaToLevel(chroma.green, levels.scale), chromaToLevel(chroma.blue, levels.scale),
				pixel.kept, levels);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Parameters

// A parameter that is a colour (three 16 bit numbers). Like the numbers it is a plain atom, a tween
// or missing, and the missing one goes from the first colour to the last over the effect; with
// evaluate false a tween is not run and the first colour stays.
ColorValue colorParameter(const EffectFrame &frame, OSType type, const ColorValue &first, bool evaluate) {
	const AtomContainer &parameters = frame.parameters;
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (!atom)
		return first;

	const uint children = parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData);
	if (children > 0) {
		if (!evaluate)
			return first;

		Tween tween(parameters, frame.version);
		TweenOutput output;
		if (tween.init(atom, frame.timing.virtualDuration) != kNoErr || tween.doTween(frame.timing.elapsed(), output) != kNoErr ||
				output.size() < 6)
			return first;

		return ColorValue(READ_UINT16(output.data()), READ_UINT16(output.data() + 2), READ_UINT16(output.data() + 4));
	}

	uint32 size = 0;
	const byte *data = parameters.dataOf(atom, size);
	if (!data || size != 6)
		return first;

	return ColorValue(READ_BE_UINT16(data), READ_BE_UINT16(data + 2), READ_BE_UINT16(data + 4));
}

// A number that is not run as a tween when evaluate is false.
int32 numberParameter(const EffectFrame &frame, OSType type, int32 first, bool evaluate) {
	if (!evaluate) {
		const AtomContainer::Atom atom = frame.parameters.findChildById(0, type, 1);
		if (atom && frame.parameters.countChildren(atom, frame.version >= kVersion5_02 ? 0 : kTagData) > 0)
			return first;
	}

	return effectNumberParameter(frame, type, kTweenLong, first, first);
}

// ---------------------------------------------------------------------------------------------
// The effects

// The base of the effects: a single source that goes through a function of its pixels.
class ColorBalanceEffect : public EffectCodec {
public:
	ColorBalanceEffect(const char *name, Version version) : EffectCodec(name, version, 1) {}

protected:
	ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(OSType destination, Common::Array<OSType> &list) const override;

	// Make the picture of the effect from the source, the size of both being known.
	virtual ComponentResult filter(const EffectFrame &frame, int width, int height) = 0;

	static const Graphics::Surface &sourceOf(const EffectFrame &frame) { return *frame.sources[0]; }
};

void ColorBalanceEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult ColorBalanceEffect::render(const EffectFrame &frame) {
	return filter(frame, MIN(sourceOf(frame).w, frame.destination.w), MIN(sourceOf(frame).h, frame.destination.h));
}

// The levels of the three channels are multiplied by a percent each ('rgbb').
class RgbBalanceEffect : public ColorBalanceEffect {
public:
	explicit RgbBalanceEffect(Version version) : ColorBalanceEffect("RGB Balance", version) {}

protected:
	ComponentResult filter(const EffectFrame &frame, int width, int height) override;
};

void buildFactorTable(byte *table, Fixed factor, int scale) {
	for (int level = 0; level < 256; level++) {
		const int32 value = (int16)((uint32)fixMul(factor, (Fixed)(level << 16)) >> 16);
		table[level] = (byte)CLIP<int32>(value, 0, scale);
	}
}

ComponentResult RgbBalanceEffect::filter(const EffectFrame &frame, int width, int height) {
	const EffectNumber red = effectNumberParameterChecked(frame, kTagRedFactor, kTweenLong, 100, 100);
	if (!red.valid)
		return kCodecBadDataErr;

	const EffectNumber green = effectNumberParameterChecked(frame, kTagGreenFactor, kTweenLong, 100, 100);
	if (!green.valid)
		return kCodecBadDataErr;

	const EffectNumber blue = effectNumberParameterChecked(frame, kTagBlueFactor, kTweenLong, 100, 100);

	// The percents are 16 bit numbers
	ChannelTables tables;
	const int scale = EffectLevels(frame.destination).scale;
	buildFactorTable(tables.red, fixRatio((int16)red.value, 100), scale);
	buildFactorTable(tables.green, fixRatio((int16)green.value, 100), scale);
	buildFactorTable(tables.blue, fixRatio((int16)blue.value, 100), scale);
	applyTables(sourceOf(frame), frame.destination, width, height, tables, false);
	return kNoErr;
}

// The hue is rotated and the saturation and the value are multiplied ('hslb'). The numbers are
// percents, and the hue one counts a sector of the colour wheel (a sixth of it) for 20.
class HslBalanceEffect : public ColorBalanceEffect {
public:
	explicit HslBalanceEffect(Version version) : ColorBalanceEffect("HSL Balance", version) {}

protected:
	ComponentResult filter(const EffectFrame &frame, int width, int height) override;
};

ComponentResult HslBalanceEffect::filter(const EffectFrame &frame, int width, int height) {
	const EffectNumber hue = effectNumberParameterChecked(frame, kTagHueFactor, kTweenLong, 100, 100);
	if (!hue.valid)
		return kCodecBadDataErr;

	const EffectNumber saturation = effectNumberParameterChecked(frame, kTagSaturationFactor, kTweenLong, 100, 100);
	if (!saturation.valid)
		return kCodecBadDataErr;

	const EffectNumber value = effectNumberParameterChecked(frame, kTagValueFactor, kTweenLong, 100, 100);
	applyHsl(sourceOf(frame), frame.destination, width, height, fixRatio((int16)hue.value, 20), fixRatio((int16)saturation.value, 100),
		fixRatio((int16)value.value, 100), frame.version);
	return kNoErr;
}

// The source goes to a range of colours between a background and a foreground colour by its
// brightness ('tint'). The atom 'tint' picks one of four tints or, with 100, the colours,
// brightness and contrast of the sample; the other numbers use the values that the sample holds
// without tweening them.
class TintEffect : public ColorBalanceEffect {
public:
	explicit TintEffect(Version version) : ColorBalanceEffect("Tint", version) {}

protected:
	ComponentResult filter(const EffectFrame &frame, int width, int height) override;
};

const int32 kTintCustom = 100;

int32 tintKind(const EffectFrame &frame) {
	uint32 size = 0;
	const AtomContainer::Atom atom = frame.parameters.findChildById(0, kTagTint, 1);
	const byte *data = atom ? frame.parameters.dataOf(atom, size) : nullptr;
	if (!data)
		return 1;

	// An atom shorter than a number gives the first bytes of one
	byte bytes[4] = {0, 0, 0, 0};
	memcpy(bytes, data, MIN<uint32>(size, 4));
	return (int32)READ_BE_UINT32(bytes);
}

void buildTintTables(ChannelTables &tables, const ColorValue &foreground, const ColorValue &background, int32 brightness, int32 contrast,
		const EffectLevels &levels) {
	const int scale = levels.scale;
	const int shift = levels.colorShift;

	// The brightness and the contrast are given for the levels of a byte
	brightness = brightness * scale / 255;
	contrast = contrast * scale / 255;

	const int32 half = scale / 2;
	const int32 delta[3] = {
		(int32)(foreground.red >> shift) - (int32)(background.red >> shift),
		(int32)(foreground.green >> shift) - (int32)(background.green >> shift),
		(int32)(foreground.blue >> shift) - (int32)(background.blue >> shift)
	};
	const int32 base[3] = {background.red >> shift, background.green >> shift, background.blue >> shift};
	byte *out[3] = {tables.red, tables.green, tables.blue};

	int32 contrastBase = -(half * contrast);
	for (int level = 0; level <= scale; level++) {
		const int32 lit = CLIP<int32>(brightness + contrastBase / half + level, 0, scale);
		for (int channel = 0; channel < 3; channel++)
			out[channel][level] = (byte)CLIP<int32>(base[channel] + delta[channel] * lit / scale, 0, scale);

		contrastBase += contrast;
	}
}

ComponentResult TintEffect::filter(const EffectFrame &frame, int width, int height) {
	const int32 kind = tintKind(frame);
	const bool custom = kind == kTintCustom;

	ColorValue foreground(0xFFFF, 0xFFFF, 0xFFFF);
	ColorValue background;
	int32 brightness = 0;
	int32 contrast = 0;
	switch (kind) {
	case 1:
		break;
	case 2:
		foreground = ColorValue();
		background = ColorValue(0xFFFF, 0xFFFF, 0xFFFF);
		break;
	case 3:
		foreground = ColorValue(0xFFFF, 0xDEF7, 0xAD6B);
		break;
	case 4:
		foreground = ColorValue(0x4A52, 0x18C6, 0xCE73);
		break;
	default:
		foreground = colorParameter(frame, kTagForeground, foreground, custom);
		background = colorParameter(frame, kTagBackground, background, custom);
		brightness = numberParameter(frame, kTagBrightness, 0, custom);
		contrast = numberParameter(frame, kTagContrast, 0, custom);
		break;
	}

	ChannelTables tables;
	buildTintTables(tables, foreground, background, brightness, contrast, EffectLevels(frame.destination));
	applyTables(sourceOf(frame), frame.destination, width, height, tables, true);
	return kNoErr;
}

} // End of anonymous namespace

EffectCodec *createRgbBalanceEffect(Version version) {
	return new RgbBalanceEffect(version);
}

EffectCodec *createHslBalanceEffect(Version version) {
	return new HslBalanceEffect(version);
}

EffectCodec *createTintEffect(Version version) {
	return new TintEffect(version);
}

} // End of namespace QuickTimeModern

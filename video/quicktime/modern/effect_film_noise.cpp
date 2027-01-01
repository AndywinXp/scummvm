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

#include "video/quicktime/modern/effect_film_noise.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagDustDensity = MKTAG('d', 'd', 'e', 'n');
const OSType kTagDustSize = MKTAG('d', 's', 'i', 'z');
const OSType kTagScratchDensity = MKTAG('s', 'd', 'e', 'n');
const OSType kTagScratchDuration = MKTAG('s', 'd', 'u', 'r');
const OSType kTagScratchWidth = MKTAG('s', 'w', 'i', 'd');
const OSType kTagHairLength = MKTAG('h', 'l', 'e', 'n');
const OSType kTagHairDensity = MKTAG('h', 'd', 'e', 'n');
const OSType kTagFade = MKTAG('f', 'a', 'd', 'e');

// The formats that the effect writes, and the ones that it asks for when the destination is none of them
const OSType kWrittenFormats[] = {kPixel16BE555, kPixel32ARGB, kPixel32BGRA, kPixel32ABGR, kPixel16LE555, kPixel16LE565, kPixel32RGBA, 0};
const OSType kFallbackFormats[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32RGBA, kPixel32ABGR, kPixel16BE555, kPixel32ARGB, 0};

// The kinds of toning that the 'fade' parameter names
enum Fade {
	kFadeNone = 1,
	kFadeSepia = 2,
	kFadeGrey = 3,
	kFadePale = 4,
	kFadeVivid = 5
};

// A parameter is a 32 bit number in an atom of its own; the sample's own value is used only when the atom has exactly four bytes
int32 readNumber(const AtomContainer &parameters, OSType type, int32 missing) {
	uint32 value;
	const AtomContainer::Atom atom = parameters.findChildById(0, type, 1);
	if (!atom || parameters.copyData(atom, &value, 4) != 4)
		return missing;

	return (int32)FROM_BE_32(value);
}

int16 clampChannel(int16 value) {
	return CLIP<int16>(value, 0, 255);
}

// The luminance of a pixel, 16.16: the pixels have the blue byte first
Fixed luminanceOf(uint32 pixel) {
	return (Fixed)(7497u * (pixel & 0xFF) + 19589u * ((pixel >> 16) & 0xFF) + 38443u * ((pixel >> 8) & 0xFF));
}

int16 roundToChannel(Fixed value) {
	return (int16)((int32)((uint32)value + 0x8000u) >> 16);
}

// A pixel as the channels in the range of a byte
struct Channels {
	int16 red;
	int16 green;
	int16 blue;
};

Channels toneGrey(uint32 pixel) {
	Channels channels;
	channels.red = channels.green = channels.blue = roundToChannel(luminanceOf(pixel));
	return channels;
}

// The grey of the pixel is scaled by a factor for each channel: the factor of the fade matrix times 1.2, 0.95 and 0.75
Channels toneSepia(uint32 pixel, const Fixed *matrix) {
	const Fixed grey = luminanceOf(pixel);
	Channels channels;
	Fixed scale = fixMul(fixRatio(12, 10), matrix[4] + matrix[3] + matrix[0]);
	channels.red = roundToChannel(fixMul(grey, scale));
	scale = fixMul(fixRatio(95, 100), matrix[1] + matrix[2] + matrix[4]);
	channels.green = roundToChannel(fixMul(grey, scale));
	scale = fixMul(fixRatio(75, 100), matrix[5] + matrix[1] + matrix[3]);
	channels.blue = roundToChannel(fixMul(grey, scale));
	return channels;
}

// The colours are mixed with the matrix: each channel takes some of the others
Channels toneMatrix(uint32 pixel, const Fixed *matrix) {
	const Fixed redLevel = (Fixed)(((pixel >> 16) & 0xFF) << 16);
	const Fixed greenLevel = (Fixed)(((pixel >> 8) & 0xFF) << 16);
	const Fixed blueLevel = (Fixed)((pixel & 0xFF) << 16);
	const Fixed greenToRed = fixMul(matrix[3], greenLevel);
	const Fixed redToGreen = fixMul(matrix[1], redLevel);
	const Fixed blueToRed = fixMul(matrix[4], blueLevel);
	const Fixed redToRed = fixMul(matrix[0], redLevel);
	const Fixed greenToGreen = fixMul(matrix[2], greenLevel);
	const Fixed blueToBlue = fixMul(matrix[5], blueLevel);

	Channels channels;
	channels.red = roundToChannel((Fixed)((uint32)greenToRed + (uint32)redToRed + (uint32)blueToRed));
	channels.green = roundToChannel((Fixed)((uint32)blueToRed + (uint32)greenToGreen + (uint32)redToGreen));
	channels.blue = roundToChannel((Fixed)((uint32)greenToRed + (uint32)blueToBlue + (uint32)redToGreen));
	return channels;
}

} // End of anonymous namespace

FilmNoiseState::FilmNoiseState(Version version) : _version(version), _seed(1), _scratchCount(0), _started(false) {
	memset(_fadeMatrix, 0, sizeof(_fadeMatrix));
}

int16 FilmNoiseState::nextNumber() {
	const uint32 low = (uint16)(16807u * _seed);
	const uint32 high = ((2u * (16807u * (_seed >> 16) + ((16807u * (uint16)_seed) >> 16))) >> 16) + ((((16807u * _seed) >> 16) & 0x7FFFu) << 16);
	const int32 reduced = (int32)(high + low - 0x7FFFFFFFu);
	_seed = reduced < 0 ? high + low : (uint32)reduced;

	const int16 number = (int16)(_seed & 0xFFFF);
	return number == (int16)0x8000 ? 0 : number;
}

int16 FilmNoiseState::draw(int16 limit) {
	if (limit <= 0)
		return 0;

	int32 value = nextNumber();
	if (value < 0)
		value = -value;

	return (int16)((int32)limit * value / 0x7FFF);
}

FilmNoiseState::Parameters FilmNoiseState::readParameters(const EffectFrame &frame) {
	const AtomContainer &atoms = frame.parameters;
	Parameters parameters;

	parameters.dustDensity = readNumber(atoms, kTagDustDensity, 8);
	parameters.dustSize = readNumber(atoms, kTagDustSize, 10);
	parameters.dust = parameters.dustDensity > 0 && parameters.dustSize > 0;

	// The scratches are kept in a table of a fixed size
	parameters.scratchDensity = MIN<int32>(readNumber(atoms, kTagScratchDensity, 5), kMaxScratches);
	parameters.scratches = parameters.scratchDensity > 0;
	parameters.scratchDuration = readNumber(atoms, kTagScratchDuration, 20);
	parameters.scratchWidth = readNumber(atoms, kTagScratchWidth, 3);

	parameters.hairLength = readNumber(atoms, kTagHairLength, 10);
	parameters.hairDensity = readNumber(atoms, kTagHairDensity, 5);
	parameters.hair = parameters.hairDensity > 0 && parameters.hairLength > 0;

	parameters.fade = readNumber(atoms, kTagFade, kFadeGrey);
	setFadeMatrix(parameters.fade);
	return parameters;
}

// The matrix of the toning that mixes the channels: the weight of the grey of each channel in a fraction (the pale and vivid modes go from
// the grey picture to the picture and beyond), kept for the frames that follow
void FilmNoiseState::setFadeMatrix(int32 fade) {
	Fixed amount;
	switch (fade) {
	case kFadeSepia:
		amount = fixRatio(19, 10);
		break;
	case kFadePale:
		amount = fixRatio(6, 10);
		break;
	case kFadeVivid:
		amount = fixRatio(15, 10);
		break;
	default:
		return;
	}

	const Fixed rest = 0x10000 - amount;
	_fadeMatrix[0] = amount + fixMul(rest, fixRatio(3086, 10000));
	_fadeMatrix[1] = fixMul(rest, fixRatio(3086, 10000));
	_fadeMatrix[2] = amount + fixMul(rest, fixRatio(6094, 10000));
	_fadeMatrix[3] = fixMul(rest, fixRatio(6094, 10000));
	_fadeMatrix[4] = fixMul(rest, fixRatio(820, 10000));
	_fadeMatrix[5] = amount + fixMul(rest, fixRatio(820, 10000));
}

void FilmNoiseState::tone(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 fade) {
	if (fade == kFadeNone) {
		for (int y = 0; y < height; y++)
			memcpy(out.getBasePtr(0, y), source.getBasePtr(0, y), width * 4);

		return;
	}

	// A toning that none of the cases below makes leaves the channels as the previous pixel had them
	Channels channels;
	channels.red = channels.green = channels.blue = _version >= kVersion4_12 ? 0 : (int16)_fadeMatrix[0];

	for (int y = 0; y < height; y++) {
		const byte *from = static_cast<const byte *>(source.getBasePtr(0, y));
		byte *to = static_cast<byte *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			const uint32 pixel = READ_LE_UINT32(from + x * 4);
			switch (fade) {
			case kFadeSepia:
				channels = toneSepia(pixel, _fadeMatrix);
				break;
			case kFadeGrey:
				channels = toneGrey(pixel);
				break;
			case kFadePale:
			case kFadeVivid:
				channels = toneMatrix(pixel, _fadeMatrix);
				break;
			default:
				break;
			}

			channels.red = clampChannel(channels.red);
			channels.green = clampChannel(channels.green);
			channels.blue = clampChannel(channels.blue);
			WRITE_LE_UINT32(to + x * 4, (pixel & 0xFF000000u) | ((uint32)channels.red << 16) | ((uint32)channels.green << 8) | (uint32)channels.blue);
		}
	}
}

// The pixels of 16 bits: the channels have 5 bits, the 565 pixels are taken as 555 ones and made again at the end. The toning of a pixel that is
// none of the four named ones is the colour mixing of the pale and vivid fades
void FilmNoiseState::tone16(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 fade) {
	const bool green6 = out.format.gBits() == 6;

	// The levels that the sepia gives each level of a channel
	byte sepia[3][32];
	if (fade == kFadeSepia) {
		const Fixed red = fixMul(fixRatio(12, 10), _fadeMatrix[0] + _fadeMatrix[4] + _fadeMatrix[3]);
		const Fixed green = fixMul(fixRatio(95, 100), _fadeMatrix[4] + _fadeMatrix[2] + _fadeMatrix[1]);
		const Fixed blue = fixMul(fixRatio(75, 100), _fadeMatrix[3] + _fadeMatrix[1] + _fadeMatrix[5]);
		for (int level = 0; level < 32; level++) {
			const Fixed fixedLevel = (Fixed)(level << 16);
			sepia[0][level] = (byte)MIN<uint32>(((uint32)(fixMul(red, fixedLevel) + 0x8000) >> 16) & 0xFF, 31);
			sepia[1][level] = (byte)MIN<uint32>(((uint32)(fixMul(green, fixedLevel) + 0x8000) >> 16) & 0xFF, 31);
			sepia[2][level] = (byte)MIN<uint32>(((uint32)(fixMul(blue, fixedLevel) + 0x8000) >> 16) & 0xFF, 31);
		}
	}

	// The weights of the colour mixing, for every level of a channel
	Fixed mix[6][32];
	if (fade != kFadeNone && fade != kFadeSepia && fade != kFadeGrey) {
		for (int level = 0; level < 32; level++) {
			const Fixed scaled = (Fixed)((uint32)level << 24);
			for (int i = 0; i < 6; i++)
				mix[i][level] = fixMul(_fadeMatrix[i], scaled);
		}
	}

	for (int y = 0; y < height; y++) {
		const uint16 *from = static_cast<const uint16 *>(source.getBasePtr(0, y));
		uint16 *to = static_cast<uint16 *>(out.getBasePtr(0, y));
		for (int x = 0; x < width; x++) {
			if (fade == kFadeNone) {
				to[x] = from[x];
				continue;
			}

			const uint32 pixel = green6 ? (uint32)((from[x] & 0x1F) | ((from[x] >> 1) & 0x7FE0)) : from[x];
			const uint32 red = (pixel >> 10) & 0x1F;
			const uint32 green = (pixel >> 5) & 0x1F;
			const uint32 blue = pixel & 0x1F;
			uint32 result;
			if (fade == kFadeGrey || fade == kFadeSepia) {
				const uint32 grey = (19589 * red + 38443 * green + 7497 * blue) >> 16;
				if (fade == kFadeGrey)
					result = (grey << 5) | (grey << 10) | grey;
				else
					result = ((uint32)sepia[0][grey] << 10) | ((uint32)sepia[1][grey] << 5) | sepia[2][grey];
			} else {
				// A level goes back from the 16.16 sum to a whole number of 5 bits, cut to the levels
				const uint32 sumGreen = (uint32)mix[2][green] + (uint32)mix[4][blue] + (uint32)mix[1][red] + 0x8000u;
				const uint32 sumRed = (uint32)mix[0][red] + (uint32)mix[4][blue] + (uint32)mix[3][green] + 0x8000u;
				const uint32 sumBlue = (uint32)mix[5][blue] + (uint32)mix[3][green] + (uint32)mix[1][red] + 0x8000u;
				const int outGreen = CLIP<int>(((int16)(sumGreen >> 16)) >> 8, 0, 31);
				const int outRed = CLIP<int>(((int16)(sumRed >> 16)) >> 8, 0, 31);
				const int outBlue = CLIP<int>(((int16)(sumBlue >> 16)) >> 8, 0, 31);
				result = ((uint32)outGreen << 5) | ((uint32)outRed << 10) | (uint32)outBlue;
			}

			to[x] = green6 ? (uint16)((result & 0x3F) | ((result & 0xFFE0) << 1)) : (uint16)result;
		}
	}
}

// QuickTime 3 makes a frame of this effect at every pass of the movie task, also when the movie stands still, so that the picture of a movie that
// is shown once is the 256th frame that the instance makes (the tools of the original do 256 passes). The frames before it are made here without
// a picture: only what they leave in the generator and in the scratches is wanted.
void FilmNoiseState::passTheFramesOfAStoppedMovie(const Graphics::Surface &out, int width, int height, const Parameters &parameters) {
	Graphics::Surface spare;
	spare.create(out.w, out.h, out.format);
	memset(spare.getPixels(), 0, spare.pitch * spare.h);
	for (int frame = 1; frame < kFramesOfAStoppedMovie; frame++) {
		if (parameters.dust)
			drawDust(spare, width, height, parameters);

		if (parameters.hair)
			drawHair(spare, width, height, parameters);

		if (parameters.scratches)
			drawScratches(spare, width, height, parameters);
	}

	spare.free();
}

ComponentResult FilmNoiseState::render(const EffectFrame &frame) {
	const Graphics::Surface &source = *frame.sources[0];
	Graphics::Surface &out = frame.destination;
	const int width = MIN(source.w, out.w);
	const int height = MIN(source.h, out.h);

	const Parameters parameters = readParameters(frame);
	if (!_started) {
		_started = true;
		if (_version < kVersion4_12)
			passTheFramesOfAStoppedMovie(out, width, height, parameters);
	}

	if (out.format.bytesPerPixel == 2)
		tone16(source, out, width, height, parameters.fade);
	else
		tone(source, out, width, height, parameters.fade);

	if (parameters.dust)
		drawDust(out, width, height, parameters);

	if (parameters.hair)
		drawHair(out, width, height, parameters);

	if (parameters.scratches)
		drawScratches(out, width, height, parameters);

	return kNoErr;
}

FilmNoiseEffect::FilmNoiseEffect(Version version) : EffectCodec("Film Noise", version, 1), _current(nullptr) {
}

FilmNoiseEffect::~FilmNoiseEffect() {
	for (uint i = 0; i < _states.size(); i++)
		delete _states[i].state;
}

void FilmNoiseEffect::close(ComponentInstance *instance) {
	for (uint i = 0; i < _states.size(); i++) {
		if (_states[i].instance == instance) {
			delete _states[i].state;
			_states.remove_at(i);
			return;
		}
	}
}

ComponentResult FilmNoiseEffect::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	_current = nullptr;
	for (uint i = 0; i < _states.size() && !_current; i++) {
		if (_states[i].instance == instance)
			_current = _states[i].state;
	}

	if (!_current) {
		Entry entry;
		entry.instance = instance;
		entry.state = new FilmNoiseState(version());
		_states.push_back(entry);
		_current = entry.state;
	}

	return EffectCodec::bandDecompress(instance, frame, completion);
}

void FilmNoiseEffect::pixelFormats(OSType destination, Common::Array<OSType> &list) const {
	effectPixelFormatList(version(), destination, kWrittenFormats, kFallbackFormats, list);
}

ComponentResult FilmNoiseEffect::render(const EffectFrame &frame) {
	return _current->render(frame);
}

EffectCodec *createFilmNoiseEffect(Version version) {
	return new FilmNoiseEffect(version);
}

} // End of namespace QuickTimeModern

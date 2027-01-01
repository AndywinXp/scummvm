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

#include "video/quicktime/codecs/codec_component.h"

#include "common/endian.h"
#include "common/memstream.h"
#include "common/util.h"

#include "video/quicktime/codecs/cinepak_half.h"
#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/common/pixel/converter.h"

namespace QuickTime {

namespace {

enum Size {
	kSizeNone,   // the matrix is not a plain scale: raw output at 1:1, the engine transforms
	kSizeFull,
	kSizeDouble,
	kSizeHalf
};

const int32 kFixedOne = 0x10000;
const int32 kFixedTwo = 0x20000;
const int32 kFixedHalf = 0x8000;

// Bytes of a pixel of the bitmap types that the built-in decompressors write, 0 for the others.
uint bitmapPixelBytes(uint8 type) {
	switch (type) {
	case kBitmapIndex8:
		return 1;
	case kBitmapRgb555:
	case kBitmapRgb565:
	case kBitmapRgb565Swapped:
	case kBitmapUyvy:
		return 2;
	case kBitmapRgb888:
	case kBitmapBgr888:
		return 3;
	case kBitmapArgb32:
	case kBitmapRgba32:
	case kBitmapAbgr32:
	case kBitmapBgra32:
		return 4;
	default:
		return 0;
	}
}

bool isPlainScale(const Matrix &matrix) {
	return matrix.m[0][1] == 0 && matrix.m[0][2] == 0 && matrix.m[1][0] == 0 && matrix.m[1][2] == 0 && matrix.m[2][0] == 0 &&
		matrix.m[2][1] == 0 && matrix.m[1][1] == matrix.m[0][0];
}

void writePixel(byte *p, uint bytes, uint32 value) {
	switch (bytes) {
	case 1:
		*p = (byte)value;
		break;
	case 2:
		WRITE_UINT16(p, (uint16)value);
		break;
	case 3:
		WRITE_UINT24(p, value);
		break;
	default:
		WRITE_UINT32(p, value);
		break;
	}
}

// The grey ramp of QuickTime for an indexed depth: index 0 is white.
void greyPalette(uint depth, byte *palette) {
	const uint count = 1u << (depth > 8 ? 8 : depth);
	for (uint i = 0; i < 256; i++) {
		const uint level = i < count && count > 1 ? 255 - (i * 255) / (count - 1) : 0;
		palette[i * 3] = palette[i * 3 + 1] = palette[i * 3 + 2] = (byte)level;
	}
}

// The rows that a segment of 64 KiB of the bitmap of the display holds: whole bands of extendHeight rows
// of an even number of bytes that fit after the slack of extendWidth bytes. The releases of 16 bits
// divide by the low word of the size of a band.
uint segmentRows(uint width, uint pixelBytes, uint extendWidth, uint extendHeight, bool lowWordDivisor) {
	const uint32 rowBytes = (uint32)((pixelBytes * width + 1) & 0xFFFE);
	uint32 divisor = rowBytes * extendHeight;
	if (lowWordDivisor)
		divisor = (uint16)divisor;

	if (divisor == 0)
		return 0;

	return (uint16)(extendHeight * ((0x10000u - extendWidth) / divisor));
}

} // End of anonymous namespace

struct CodecAdapter::State {
	ComponentInstance *instance;
	Image::Codec *codec;
	bool ownsCodec;
	uint16 width;
	uint16 height;
	uint16 depth;
	OutputType outputType;
	uint8 bitmapType;
	Size size;
	bool half;                      // the codec writes the picture at half size itself
	const Graphics::Surface *frame; // the last decoded frame, owned by the codec
	uint rowsPerSegment;            // the rows of the segments of 64 KiB that the bitmap of the display is written in

	// What the decoder of the last frame was given, for a decoder that keeps nothing from one frame to the next: a frame that comes
	// again with the same bytes and the same settings is the picture that is already there
	bool lastKept;
	Common::Array<byte> lastData;
	Common::Array<byte> lastPalette;
	uint32 lastAccuracy;
	bool lastLowDepthDisplay;
	OutputType lastOutputType;
	uint8 lastBitmapType;
	uint lastRowsPerSegment;
	uint16 lastPaletteSize;
	uint16 lastWantedPixelSize;
	const ColorTable *lastColorTable;
	bool lastHasPalette;

	State(ComponentInstance *i) : instance(i), codec(0), ownsCodec(false), width(0), height(0), depth(0), outputType(kOutputRaw),
		bitmapType(0), size(kSizeFull), half(false), frame(0), rowsPerSegment(0), lastKept(false), lastAccuracy(0), lastLowDepthDisplay(false),
		lastOutputType(kOutputRaw), lastBitmapType(0), lastRowsPerSegment(0), lastPaletteSize(0), lastWantedPixelSize(0), lastColorTable(0),
		lastHasPalette(false) {}
	~State() {
		if (ownsCodec)
			delete codec;
	}
};

CodecAdapter::CodecAdapter(const CodecProfile &profile, Image::Codec *codec, Version version)
	: _profile(profile), _version(version), _factory(0), _sharedCodec(codec), _defaultState(0) {
}

CodecAdapter::CodecAdapter(const CodecProfile &profile, CodecFactory factory, Version version)
	: _profile(profile), _version(version), _factory(factory), _sharedCodec(0), _defaultState(0) {
}

CodecAdapter::~CodecAdapter() {
	for (uint i = 0; i < _states.size(); i++)
		delete _states[i];

	delete _defaultState;
	delete _sharedCodec;
}

ComponentResult CodecAdapter::open(ComponentInstance *instance) {
	_states.push_back(new State(instance));
	return kNoErr;
}

void CodecAdapter::close(ComponentInstance *instance) {
	for (uint i = 0; i < _states.size(); i++) {
		if (_states[i]->instance == instance) {
			delete _states[i];
			_states.remove_at(i);
			return;
		}
	}
}

CodecAdapter::State *CodecAdapter::stateFor(ComponentInstance *instance) {
	if (instance) {
		for (uint i = 0; i < _states.size(); i++) {
			if (_states[i]->instance == instance)
				return _states[i];
		}
	}

	// a typed method called without an opened instance works on a state of its own
	if (!_defaultState)
		_defaultState = new State(0);

	return _defaultState;
}

CodecAdapter::State *CodecAdapter::currentState() {
	return stateFor(callInstance());
}

ComponentResult CodecAdapter::getCodecInfo(CodecInfo &info) {
	info = CodecInfo();
	info.decompressFlags = _profile.componentFlags[_version >= kVersion2_12 ? kModule32Bit : kModule16Bit] & 0xFFFFFF;
	info.formatFlags = _profile.formatFlags;
	info.decompressionSpeed = _profile.decompressionSpeed;
	return kNoErr;
}

ComponentResult CodecAdapter::negotiate(State &state, const DecompressRequest &request, CodecCapabilities &caps) const {
	const uint height = state.height;
	const uint depth = state.depth;
	const uint pixelDepth = depth > 32 ? depth - 32 : depth;
	const OutputType requested = request.outputType;

	if (_profile.depthMask != 0 && (depth >= 64 || !((_profile.depthMask >> depth) & 1)))
		return kCodecParamErr;

	caps = CodecCapabilities();
	caps.outputType = requested;
	caps.bandMinimum = (uint16)height;
	caps.bandIncrement = (uint16)height;
	caps.wantedPixelSize = _profile.wantedPixelSize ? _profile.wantedPixelSize : (uint16)pixelDepth;
	state.size = kSizeFull;

	const bool rawOnlyDepth = pixelDepth < 64 && ((_profile.rawOnlyDepthMask >> pixelDepth) & 1);
	if (rawOnlyDepth || _profile.alwaysRaw) {
		caps.outputType = kOutputRaw;
		caps.flags = 0;
		caps.extendWidth = rawOnlyDepth ? _profile.rawOnlyExtendWidth : _profile.extendWidth;
		caps.extendHeight = rawOnlyDepth ? _profile.rawOnlyExtendHeight : _profile.extendHeight;
		state.size = kSizeNone;
		state.outputType = kOutputRaw;
		return requested == kOutputRaw ? (ComponentResult)kNoErr : (ComponentResult)kCodecConditionErr;
	}

	caps.flags = kCodecCanScale;

	if (request.matrix) {
		const Matrix &matrix = *request.matrix;
		const int32 scale = matrix.m[0][0];
		const bool halfAllowed = (_profile.scaledOutputs & kScaleHalf) && (!_profile.halfSizeIn212 || _version >= kVersion2_12);
		const bool doubleAllowed = (_profile.scaledOutputs & kScaleDouble) != 0;
		Size size = kSizeNone;
		if (isPlainScale(matrix)) {
			if (scale == kFixedOne)
				size = kSizeFull;
			else if (scale == kFixedTwo && doubleAllowed)
				size = kSizeDouble;
			else if (scale == kFixedHalf && halfAllowed)
				size = kSizeHalf;
		}

		// half size is not written for an indexed or an alpha display
		if (size == kSizeHalf) {
			const uint pixelBytes = bitmapPixelBytes(request.bitmapType);
			if (depth == 8 || pixelBytes == 4)
				size = kSizeNone;
		}

		if (size == kSizeNone) {
			caps.extendWidth = _profile.matrixExtendWidth;
			caps.extendHeight = _profile.matrixExtendHeight;
			caps.outputType = kOutputRaw;
			state.size = kSizeNone;
			state.outputType = kOutputRaw;
			return requested == kOutputRaw ? (ComponentResult)kNoErr : (ComponentResult)kCodecConditionErr;
		}

		state.size = size;
	}

	// There is no hardware output: it is answered as the original does without a display driver.
	if (caps.outputType == kOutputHardware)
		caps.outputType = kOutputBitmap;

	if (caps.outputType == kOutputBitmap) {
		const uint8 type = request.bitmapType;
		bool offered = type < 32 && ((_profile.bitmapTypes >> type) & 1);
		if (!offered && _version >= kVersion2_12 && type < 32)
			offered = (_profile.bitmapTypes212 >> type) & 1;

		uint pixelBytes = offered ? bitmapPixelBytes(type) : 0;
		if (pixelBytes) {
			if (state.size == kSizeDouble) {
				caps.extendHeight = (uint16)(_profile.bitmapExtendHeight * 2);
				pixelBytes *= 2;
			} else if (state.size == kSizeHalf) {
				caps.extendHeight = (uint16)(_profile.bitmapExtendHeight / 2);
				pixelBytes >>= 1;
			} else {
				caps.extendHeight = _profile.bitmapExtendHeight;
			}

			caps.extendWidth = (uint16)((3 * (pixelBytes + 1)) & 0xFFFC);
			state.outputType = kOutputBitmap;
			state.bitmapType = type;
			state.rowsPerSegment = segmentRows(state.width, pixelBytes, caps.extendWidth, caps.extendHeight, _version < kVersion2_12);
			return requested == kOutputBitmap ? (ComponentResult)kNoErr : (ComponentResult)kCodecConditionErr;
		}
	}

	caps.outputType = kOutputRaw;
	caps.extendWidth = _profile.extendWidth;
	caps.extendHeight = _profile.extendHeight;
	state.outputType = kOutputRaw;
	return requested == kOutputRaw ? (ComponentResult)kNoErr : (ComponentResult)kCodecConditionErr;
}

ComponentResult CodecAdapter::preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) {
	State *state = currentState();

	uint16 width = request.width;
	uint16 height = request.height;
	if (width == 0 || height == 0) {
		width = (uint16)request.sourceRect.width();
		height = (uint16)request.sourceRect.height();
	}

	const uint16 depth = request.depth ? request.depth : (_profile.wantedPixelSize ? _profile.wantedPixelSize : 8);
	if (width != state->width || height != state->height || depth != state->depth) {
		state->width = width;
		state->height = height;
		state->depth = depth;
		if (state->ownsCodec)
			delete state->codec;

		state->codec = 0;
		state->ownsCodec = false;
		state->frame = 0;
	}

	const ComponentResult result = negotiate(*state, request, capabilities);

	// The pictures of half size come from a decoder of their own, whose codebooks hold pixels of
	// the display, and what the decoder of the other sizes drew is of no use to it
	const bool half = _factory && _profile.fourcc == MKTAG('c', 'v', 'i', 'd') && state->outputType == kOutputBitmap && state->size == kSizeHalf;
	if (half != state->half) {
		if (state->ownsCodec)
			delete state->codec;

		state->codec = 0;
		state->ownsCodec = false;
		state->frame = 0;
		state->half = half;
	}

	return result;
}

ComponentResult CodecAdapter::decodeFrame(State &state, const DecompressRequest &request) {
	if (!state.codec) {
		if (state.half) {
			state.codec = new CinepakHalfCodec(state.width, state.height);
			state.ownsCodec = true;
		} else if (_sharedCodec) {
			state.codec = _sharedCodec;
		} else if (_factory) {
			state.codec = _factory(_profile, state.width, state.height, state.depth, _version);
			state.ownsCodec = true;
		}

		if (!state.codec)
			return kCodecParamErr;

		// the decoders that keep the parameters of the stream in the description get them before
		// the first frame
		if (request.extensions && (_profile.releaseMask & kProfileWrapped))
			((QtCodec *)state.codec)->setDescriptionExtensions(request.extensions, request.extensionsSize);
	}

	// SMC of 2.12 does not decode raw output of a scaled size
	if ((_profile.releaseMask & kProfileSmcSizeFactor) && _version >= kVersion2_12 && request.outputType == kOutputRaw && state.size == kSizeDouble)
		return kCodecConditionErr;

	if (!request.compressed)
		return kCodecParamErr;

	if (_profile.releaseMask & kProfileWrapped) {
		QtCodec *wrapped = (QtCodec *)state.codec;
		wrapped->setAccuracy(request.accuracy);
		wrapped->setLowDepthDisplay(request.lowDepthDisplay);
		wrapped->setOutput(request.outputType, request.bitmapType);
		wrapped->setSegmentRows(state.rowsPerSegment);
		wrapped->setDescriptionPalette(request.palette, request.paletteSize ? request.paletteSize : 256);
		wrapped->setDescriptionColorTable(request.colorTable);
		wrapped->setWantedPixelSize(request.wantedPixelSize);
	}

	if (state.half)
		((CinepakHalfCodec *)state.codec)->setDitherTable(request.dither);

	// The original decodes a frame again every time that it is asked for one and keeps no picture of the last frame. The decoder of JPEG
	// pictures keeps nothing from a frame for the next, so the same bytes with the same settings make the picture that it holds already
	const bool keepsNothing = state.ownsCodec && !state.half && _profile.fourcc == MKTAG('j', 'p', 'e', 'g');
	if (keepsNothing && state.lastKept && state.frame && isLastFrame(state, request))
		return kNoErr;

	Common::MemoryReadStream stream(request.compressed, request.compressedSize);
	const Graphics::Surface *frame = state.codec->decodeFrame(stream);
	state.lastKept = false;
	if (!frame)
		return kCodecInvalidMedia;

	state.frame = frame;
	if (keepsNothing)
		rememberFrame(state, request);

	return kNoErr;
}

bool CodecAdapter::isLastFrame(const State &state, const DecompressRequest &request) const {
	if (request.compressedSize != state.lastData.size() || request.accuracy != state.lastAccuracy || request.lowDepthDisplay != state.lastLowDepthDisplay ||
		request.outputType != state.lastOutputType || request.bitmapType != state.lastBitmapType || state.rowsPerSegment != state.lastRowsPerSegment ||
		request.paletteSize != state.lastPaletteSize || request.wantedPixelSize != state.lastWantedPixelSize || request.colorTable != state.lastColorTable ||
		(request.palette != 0) != state.lastHasPalette)
		return false;

	if (request.palette && memcmp(request.palette, state.lastPalette.data(), state.lastPalette.size()) != 0)
		return false;

	return request.compressedSize == 0 || memcmp(request.compressed, state.lastData.data(), request.compressedSize) == 0;
}

void CodecAdapter::rememberFrame(State &state, const DecompressRequest &request) const {
	state.lastData.resize(request.compressedSize);
	if (request.compressedSize)
		memcpy(state.lastData.data(), request.compressed, request.compressedSize);

	state.lastHasPalette = request.palette != 0;
	state.lastPalette.clear();
	if (request.palette) {
		// the decoder is given the colours of the table: as many as the request counts, or all of the depth
		state.lastPalette.resize((request.paletteSize ? request.paletteSize : 256) * 3);
		memcpy(state.lastPalette.data(), request.palette, state.lastPalette.size());
	}

	state.lastAccuracy = request.accuracy;
	state.lastLowDepthDisplay = request.lowDepthDisplay;
	state.lastOutputType = request.outputType;
	state.lastBitmapType = request.bitmapType;
	state.lastRowsPerSegment = state.rowsPerSegment;
	state.lastPaletteSize = request.paletteSize;
	state.lastWantedPixelSize = request.wantedPixelSize;
	state.lastColorTable = request.colorTable;
	state.lastKept = true;
}

ComponentResult CodecAdapter::writeRows(State &state, const DecompressRequest &request) {
	const Graphics::Surface &frame = *state.frame;
	int width = MIN<int>(state.width ? state.width : frame.w, frame.w);
	int rows = MIN<int>(state.height ? state.height : frame.h, frame.h);

	// A destination that has the room that the codec asked for beyond the picture gets what the decoder wrote there
	if (request.destination && request.destination->h > rows && request.stopRow > rows)
		rows = MIN<int>(MIN<int>(request.stopRow, request.destination->h), frame.h);

	const int top = MAX<int>(request.startRow, 0);
	int bottom = MIN<int>(request.stopRow, rows);

	// from QuickTime 3 on a sample that is shorter than its picture leaves the destination as it is
	// below the rows that it reaches
	if (_version >= kVersion3_0 && !state.half && (_profile.releaseMask & kProfileWrapped)) {
		const int decoded = ((QtCodec *)state.codec)->rowsDecoded();
		if (decoded >= 0)
			bottom = MIN(bottom, decoded);
	}

	if (top >= bottom)
		return kNoErr;

	Graphics::Surface &destination = *request.destination;
	byte greyColours[256 * 3];
	const byte *palette = request.palette;
	if (frame.format.bytesPerPixel == 1 && !palette) {
		greyPalette(state.depth, greyColours);
		palette = greyColours;
	}

	// the picture that the decoder of half size made is in the layout of the display already
	if (request.outputType == kOutputBitmap && !state.half) {
		if (!request.converter)
			return kCodecParamErr;

		const Graphics::Surface image = frame.getSubArea(Common::Rect(width, rows));
		SourceInfo info;
		info.palette = palette;
		info.depth = (uint8)MIN<uint>(state.depth > 32 ? state.depth - 32 : state.depth, 8);
		info.paletteSize = request.paletteSize ? request.paletteSize : (1u << info.depth);
		if (state.size == kSizeFull || state.size == kSizeNone) {
			request.converter->convert(image, info, destination, top, bottom);
			if (_profile.releaseMask & kProfileWrapped)
				((QtCodec *)state.codec)->adjustDisplay(destination, frame, info, *request.converter, top, bottom);

			return kNoErr;
		}

		// codec integrated scaling: the display steps the image to the destination rectangle
		request.converter->convertScaled(image, Common::Rect(width, rows), info, destination, request.destRect);
		return kNoErr;
	}

	// raw output: the pixels leave in the layout of the destination, without scaling or dithering
	const Graphics::PixelFormat &from = frame.format;
	const Graphics::PixelFormat &to = destination.format;
	const int columns = MIN<int>(width, destination.w);
	const int end = MIN<int>(bottom, destination.h);

	if (top >= end)
		return kNoErr;

	if (from == to) {
		for (int y = top; y < end; y++)
			memcpy(destination.getBasePtr(0, y), frame.getBasePtr(0, y), (size_t)columns * from.bytesPerPixel);

		return kNoErr;
	}

	if (to.bytesPerPixel == 1)
		return kCodecParamErr;

	// the words of 15 bits go to a display of 5-6-5 words with the lowest bit of green repeated
	const bool widen = from.bytesPerPixel == 2 && from.gBits() == 5 && to.bytesPerPixel == 2 && to.gBits() == 6;

	if (from.bytesPerPixel == 1) {
		// the word of every entry of the palette
		uint32 words[256];
		for (uint i = 0; i < 256; i++)
			words[i] = to.ARGBToColor(0xFF, palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]);

		for (int y = top; y < end; y++) {
			const byte *src = (const byte *)frame.getBasePtr(0, y);
			byte *dst = (byte *)destination.getBasePtr(0, y);

			for (int x = 0; x < columns; x++)
				writePixel(dst + x * to.bytesPerPixel, to.bytesPerPixel, words[src[x]]);
		}

		return kNoErr;
	}

	if (widen) {
		for (int y = top; y < end; y++) {
			const byte *src = (const byte *)frame.getBasePtr(0, y);
			byte *dst = (byte *)destination.getBasePtr(0, y);

			for (int x = 0; x < columns; x++) {
				const uint32 word = READ_UINT16(src + x * 2);
				writePixel(dst + x * 2, 2, ((word & 0x7FE0) << 1) | (word & 0x3F));
			}
		}

		return kNoErr;
	}

	if (convertDirectPixels((byte *)destination.getBasePtr(0, top), destination.pitch, to, (const byte *)frame.getBasePtr(0, top), frame.pitch, from, columns,
			end - top))
		return kNoErr;

	return kCodecParamErr;
}

ComponentResult CodecAdapter::decompressBand(const DecompressRequest &request) {
	State *state = currentState();

	if (request.width != 0 && request.height != 0 && (request.width != state->width || request.height != state->height || request.depth != state->depth)) {
		// a description the codec was not negotiated for: the decoder is made for this one
		state->width = request.width;
		state->height = request.height;
		state->depth = request.depth;
		if (state->ownsCodec)
			delete state->codec;

		state->codec = 0;
		state->ownsCodec = false;
		state->frame = 0;
	}

	if (request.firstBand || !state->frame) {
		const ComponentResult result = decodeFrame(*state, request);
		if (result != kNoErr)
			return result;
	}

	if (!request.destination)
		return kNoErr;

	return writeRows(*state, request);
}

} // End of namespace QuickTime

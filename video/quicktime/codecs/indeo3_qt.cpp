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

#include "video/quicktime/codecs/indeo3_component.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/codecs/indeo3_planes.h"
#include "video/quicktime/codecs/qt_codecs.h"

namespace QuickTime {

namespace {

const int kBadFrameError = -8972;
const int kBadDataError = -8960;
const uint kMinSide = 16;
const uint kMaxWidth = 640;
const uint kMaxHeight = 480;
const int kRawExtendWidth = 9;
const int kRawExtendHeight = 4;

uint bytesOfWriter(IndeoWriter writer) {
	return writer == kIndeoBitmap8 ? 1 : (writer == kIndeoBitmap16 ? 2 : 3);
}

Graphics::PixelFormat formatOfWriter(IndeoWriter writer) {
	switch (writer) {
	case kIndeoBitmap8:
		return Graphics::PixelFormat::createFormatCLUT8();
	case kIndeoBitmap16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	default:
		return Graphics::PixelFormat::createFormatRGB24();
	}
}

} // End of anonymous namespace

struct IndeoComponent::State {
	ComponentInstance *instance;
	IndeoDecoder *decoder;
	IndeoConverter *converter;

	uint imageWidth;
	uint imageHeight;
	OutputType outputType;
	uint8 bitmapType;
	int scale;
	bool needsSetUp;

	// what the tables were made for
	bool converterReady;
	IndeoWriter writer;
	bool is565;

	Graphics::Surface image;
	bool hasImage;

	State(ComponentInstance *i) : instance(i), decoder(nullptr), converter(nullptr), imageWidth(0), imageHeight(0), outputType(kOutputRaw),
			bitmapType(0), scale(1), needsSetUp(true), converterReady(false), writer(kIndeoRaw), is565(false), hasImage(false) {}

	~State() {
		delete decoder;
		delete converter;
		image.free();
	}
};

IndeoComponent::IndeoComponent(const Module &module) : _module(module), _defaultState(nullptr) {
}

IndeoComponent::~IndeoComponent() {
	for (uint i = 0; i < _states.size(); i++)
		delete _states[i];

	delete _defaultState;
}

ComponentResult IndeoComponent::open(ComponentInstance *instance) {
	_states.push_back(new State(instance));
	return kNoErr;
}

void IndeoComponent::close(ComponentInstance *instance) {
	for (uint i = 0; i < _states.size(); i++) {
		if (_states[i]->instance == instance) {
			delete _states[i];
			_states.remove_at(i);
			return;
		}
	}
}

IndeoComponent::State *IndeoComponent::stateFor(ComponentInstance *instance) {
	if (instance) {
		for (uint i = 0; i < _states.size(); i++) {
			if (_states[i]->instance == instance)
				return _states[i];
		}
	}

	// a typed method called without an opened instance works on a state of its own
	if (!_defaultState)
		_defaultState = new State(nullptr);

	return _defaultState;
}

IndeoComponent::State *IndeoComponent::currentState() {
	return stateFor(callInstance());
}

ComponentResult IndeoComponent::getCodecInfo(CodecInfo &info) {
	info = CodecInfo();
	info.typeName = _module.typeName;
	info.version = 1;
	info.vendor = MKTAG('i', 'n', 't', 'l');
	info.revisionLevel = _module.revisionLevel;
	info.decompressFlags = _module.decompressFlags;
	info.formatFlags = _module.formatFlags;
	info.decompressionSpeed = _module.speed;
	return kNoErr;
}

ComponentResult IndeoComponent::preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) {
	State &state = *currentState();
	capabilities = CodecCapabilities();

	uint width = request.width;
	uint height = request.height;
	if (width == 0 || height == 0) {
		width = request.sourceRect.width();
		height = request.sourceRect.height();
	}

	const uint paddedHeight = (height + 3) & ~3u;
	const uint paddedWidth = (width + 3) & ~3u;
	if (paddedHeight < kMinSide || paddedHeight > kMaxHeight || paddedWidth < kMinSide || paddedWidth > kMaxWidth)
		return kBadFrameError;

	// there is no hardware output to offer: a request for it settles on a bitmap, as it does for a
	// display without a driver
	OutputType outputType = request.outputType == kOutputHardware ? kOutputBitmap : request.outputType;
	if (width != paddedWidth || height != paddedHeight)
		outputType = kOutputRaw;

	// the output is written at the size of the image or at twice the size, and the engine does
	// everything else
	int scale = 1;
	if (request.matrix) {
		const Matrix &m = *request.matrix;
		if (m.m[0][1] || m.m[0][2] || m.m[1][0] || m.m[1][2] || m.m[2][0] || m.m[2][1] || m.m[1][1] != m.m[0][0] ||
				(m.m[0][0] != 0x10000 && m.m[0][0] != 0x20000)) {
			outputType = kOutputRaw;
			scale = 0;
		} else {
			scale = m.m[0][0] >> 16;
		}
	}

	if (outputType == kOutputBitmap) {
		const uint8 type = request.bitmapType;
		const bool accepted = (type >= kBitmapIndex8 && type <= kBitmapRgb565) || (_module.acceptsBgr24 && type == kBitmapBgr888);
		if (!accepted)
			outputType = kOutputRaw;
	}

	capabilities.flags = 0;
	if (outputType == kOutputRaw) {
		capabilities.wantedPixelSize = 24;
		capabilities.extendWidth = kRawExtendWidth;
		capabilities.extendHeight = kRawExtendHeight;
	} else {
		switch (request.bitmapType) {
		case kBitmapIndex8:
			capabilities.wantedPixelSize = 8;
			break;
		case kBitmapRgb555:
		case kBitmapRgb565:
			capabilities.wantedPixelSize = 16;
			break;
		default:
			capabilities.wantedPixelSize = 24;
			break;
		}

		capabilities.extendWidth = 0;
		capabilities.extendHeight = scale == 1 ? 4 : 8;
	}

	capabilities.outputType = outputType;
	capabilities.bandMinimum = (uint16)paddedHeight;
	capabilities.bandIncrement = (uint16)paddedHeight;

	state.imageWidth = width;
	state.imageHeight = height;
	state.outputType = outputType;
	state.bitmapType = request.bitmapType;
	state.scale = scale == 0 ? 1 : scale;
	state.needsSetUp = true;
	return outputType == request.outputType ? (ComponentResult)kNoErr : (ComponentResult)kCodecConditionErr;
}

// Makes what a frame is decoded into and converted from: the strips for the size of the image, the
// tables of the pixels that are written and the image that holds them. Answers false when the
// request asks for what the module does not write.
bool IndeoComponent::initialize(State &state, const DecompressRequest &request) {
	if (request.width != 0 && request.height != 0) {
		state.imageWidth = request.width;
		state.imageHeight = request.height;
	}

	state.outputType = request.outputType == kOutputHardware ? kOutputBitmap : request.outputType;
	state.bitmapType = request.bitmapType;
	const uint paddedWidth = (state.imageWidth + 3) & ~3u;
	const uint paddedHeight = (state.imageHeight + 3) & ~3u;
	if (paddedHeight < kMinSide || paddedHeight > kMaxHeight || paddedWidth < kMinSide || paddedWidth > kMaxWidth)
		return false;

	IndeoWriter writer = kIndeoRaw;
	bool is565 = false;
	int scale = 1;
	if (state.outputType == kOutputBitmap) {
		scale = state.scale;
		switch (state.bitmapType) {
		case kBitmapIndex8:
			writer = kIndeoBitmap8;
			break;
		case kBitmapRgb555:
			writer = kIndeoBitmap16;
			break;
		case kBitmapRgb565:
			writer = kIndeoBitmap16;
			is565 = true;
			break;
		case kBitmapBgr888:
			writer = kIndeoBitmap24;
			break;
		default:
			return false;
		}

		if (scale != 1 && scale != 2)
			return false;
	}

	if (!state.decoder) {
		state.decoder = createDecoder();
		state.converter = new IndeoConverter(state.decoder->layout());
	}

	// every sequence starts with the neutral sample in every plane
	state.decoder->setUp(paddedWidth, paddedHeight);

	if (!state.converterReady || state.writer != writer || state.is565 != is565) {
		state.converter->prepare(writer, is565);
		state.converterReady = true;
	}

	state.writer = writer;
	state.is565 = is565;
	state.scale = scale;

	// a destination of the display starts empty: the blocks that did not change are not in it yet
	state.image.free();
	state.image.create(paddedWidth * scale, paddedHeight * scale, formatOfWriter(writer));
	memset(state.image.getPixels(), 0, (size_t)state.image.pitch * state.image.h);
	state.hasImage = true;
	state.needsSetUp = false;
	return true;
}

// Gives the rows of the converted image that a call asks for: the rows of the picture of raw
// output, the whole picture of a bitmap
ComponentResult IndeoComponent::copyRows(State &state, const DecompressRequest &request) {
	Graphics::Surface &destination = *request.destination;
	const uint bytes = bytesOfWriter(state.writer);
	if (destination.format.bytesPerPixel != bytes)
		return kCodecParamErr;

	const bool bitmap = state.writer != kIndeoRaw;
	const int scale = bitmap ? state.scale : 1;
	const int top = bitmap ? 0 : MAX<int>(request.startRow, 0);
	const int bottom = MIN<int>(bitmap ? (int)state.imageHeight * scale : request.stopRow, MIN<int>((int)state.imageHeight * scale, destination.h));
	const size_t rowBytes = MIN<size_t>((size_t)state.imageWidth * scale * bytes, (size_t)destination.w * bytes);
	for (int y = top; y < bottom; y++)
		memcpy(destination.getBasePtr(0, y), state.image.getBasePtr(0, y), rowBytes);

	return kNoErr;
}

ComponentResult IndeoComponent::decompressBand(const DecompressRequest &request) {
	State &state = *currentState();
	if (!request.compressed)
		return kCodecParamErr;

	if (state.needsSetUp || !state.hasImage || state.outputType != (request.outputType == kOutputHardware ? kOutputBitmap : request.outputType)) {
		if (!initialize(state, request))
			return kCodecInternalError;
	}

	// a sample of no bytes leaves the picture as it is, and so do the later bands of a frame that
	// is decoded
	if (request.compressedSize != 0 && (request.firstBand || !state.hasImage)) {
		int planeSet = 0;
		const uint paddedWidth = (state.imageWidth + 3) & ~3u;
		const uint paddedHeight = (state.imageHeight + 3) & ~3u;
		const IndeoDecoder::Result result = state.decoder->decode(request.compressed, request.compressedSize, paddedWidth, paddedHeight, planeSet);
		if (result == IndeoDecoder::kRefused)
			return kBadFrameError;

		if (result == IndeoDecoder::kTrapped)
			return kBadDataError;

		if (result == IndeoDecoder::kDecoded) {
			if (state.writer == kIndeoBitmap8 && !request.dither)
				return kCodecParamErr;

			state.converter->convert(state.writer, state.scale, state.decoder->strips(), planeSet, (byte *)state.image.getPixels(), state.image.pitch,
				request.dither);
		}
	}

	if (!request.destination)
		return kNoErr;

	return copyRows(state, request);
}

namespace {

class Indeo3Decoder : public IndeoDecoder {
public:
	explicit Indeo3Decoder(bool older) : _planes(older) {}

	const IndeoLayout &layout() const override { return kIndeo3Layout; }
	void setUp(uint width, uint height) override { _planes.setUp(width, height); }
	IndeoStrips &strips() override { return _planes.strips(); }

	Result decode(const byte *data, uint32 size, uint width, uint height, int &planeSet) override {
		switch (_planes.decodeFrame(data, size)) {
		case Indeo3Planes::kDecoded:
			planeSet = _planes.planeSet();
			return kDecoded;
		case Indeo3Planes::kEmpty:
			return kEmpty;
		case Indeo3Planes::kTrapped:
			return kTrapped;
		default:
			return kRefused;
		}
	}

private:
	Indeo3Planes _planes;
};

/**
 * The decompressor of the four formats of Indeo 3: IV31 and IV32, each in capitals and in small
 * letters.
 *
 * The releases that have the module of the first generation count the motion vectors in 16 bits,
 * share the edges of the strips that a frame is predicted from, write the bitmap of 24 bits and
 * rank the output a little slower.
 */
class Indeo3Component : public IndeoComponent {
public:
	explicit Indeo3Component(Version version) : IndeoComponent(moduleOf(version)), _older(version < kVersion2_12) {}

protected:
	IndeoDecoder *createDecoder() const override { return new Indeo3Decoder(_older); }

private:
	static Module moduleOf(Version version) {
		Module module;
		module.typeName = "Intel Indeo(TM) Video R3.2";
		module.revisionLevel = 0x3016;
		module.decompressFlags = 0x0C5C;
		module.formatFlags = 0x2038;
		module.speed = version < kVersion2_12 ? 62 : 60;
		module.acceptsBgr24 = version < kVersion2_12;
		return module;
	}

	const bool _older;
};

} // End of anonymous namespace

Component *createIndeo3Component(const CodecProfile &profile, Version version) {
	return new Indeo3Component(version);
}

} // End of namespace QuickTime

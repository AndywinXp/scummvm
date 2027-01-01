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

#include "video/quicktime/modern/icm.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

bool pixelFormatOfTag(PixelFormatTag tag, Graphics::PixelFormat &format) {
	switch (tag) {
	case kPixel1Mono:
	case kPixel2Indexed:
	case kPixel4Indexed:
	case kPixel8Indexed:
	case kPixel2Gray:
	case kPixel4Gray:
	case kPixel8Gray:
		format = Graphics::PixelFormat::createFormatCLUT8();
		return true;
	case kPixel16BE555:
	case kPixel16LE555:
		format = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
		return true;
	case kPixel16BE565:
	case kPixel16LE565:
		format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		return true;
	case kPixel24RGB:
		format = Graphics::PixelFormat::createFormatRGB24();
		return true;
	case kPixel24BGR:
		format = Graphics::PixelFormat(3, 8, 8, 8, 0, 0, 8, 16, 0);
		return true;
	case kPixel32ARGB:
		format = Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
		return true;
	case kPixel32BGRA:
		format = Graphics::PixelFormat(4, 8, 8, 8, 8, 0, 8, 16, 24);
		return true;
	case kPixel32ABGR:
		format = Graphics::PixelFormat(4, 8, 8, 8, 8, 24, 16, 8, 0);
		return true;
	case kPixel32RGBA:
		format = Graphics::PixelFormat(4, 8, 8, 8, 8, 24, 16, 8, 0);
		return true;
	default:
		return false;
	}
}

bool ImageCodec::isDescriptionEquivalent(ComponentInstance *instance, const SampleDescription &first, const SampleDescription &second) {
	return first.format == second.format && first.video.width == second.video.width && first.video.height == second.video.height &&
		first.video.depth == second.video.depth;
}

bool ImageCodec::canDo(int16 selector) const {
	switch (selector) {
	case kImageCodecGetCodecInfo:
	case kImageCodecPreDecompress:
	case kImageCodecBandDecompress:
	case kImageCodecBusy:
	case kImageCodecFlush:
	case kImageCodecIsImageDescriptionEquivalent:
		return true;
	default:
		return false;
	}
}

ComponentResult ImageCodec::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kImageCodecGetCodecInfo:
		return getCodecInfo(instance, *static_cast<CodecInfo *>(params));
	case kImageCodecPreDecompress: {
		const ImageCodecPreDecompressParams *block = static_cast<const ImageCodecPreDecompressParams *>(params);
		return preDecompress(instance, *block->frame, *block->wants);
	}
	case kImageCodecBandDecompress: {
		ImageCodecBandParams *block = static_cast<ImageCodecBandParams *>(params);
		return bandDecompress(instance, *block->frame, block->completion);
	}
	case kImageCodecBusy:
		return busy(instance);
	case kImageCodecFlush:
		return flush(instance);
	case kImageCodecIsImageDescriptionEquivalent: {
		ImageCodecEquivalentParams *block = static_cast<ImageCodecEquivalentParams *>(params);
		block->equivalent = isDescriptionEquivalent(instance, *block->first, *block->second);
		return kNoErr;
	}
	default:
		return kBadComponentSelector;
	}
}

CodecShim::CodecShim(const CodecProfile &profile, CodecFactory factory, Version version) : _profile(profile),
		_inner(new QuickTimeModern::ComponentManager(version)), _adapter(0) {
	CodecAdapter *adapter = new CodecAdapter(_profile, factory, version);
	ComponentInfo info;
	info.name = profile.name;
	_adapter = _inner->registerComponent(ComponentDescription(MKTAG('d', 'c', 'm', 'p'), profile.fourcc, MKTAG('a', 'p', 'p', 'l')), info, adapter,
		kRegisterOwned);
	if (!_adapter)
		delete adapter;
}

CodecShim::~CodecShim() {
}

ComponentResult CodecShim::open(ComponentInstance *instance) {
	ComponentInstance *inner = _adapter ? _inner->open(_adapter) : nullptr;
	if (!inner)
		return kCantOpenHandler;

	setStorage(instance, inner);
	return kNoErr;
}

void CodecShim::close(ComponentInstance *instance) {
	ComponentInstance *inner = static_cast<ComponentInstance *>(storage(instance));
	if (inner)
		_inner->close(inner);

	setStorage(instance, nullptr);
}

ComponentResult CodecShim::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	return callGetCodecInfo(*_inner, static_cast<ComponentInstance *>(storage(instance)), info);
}

ComponentResult CodecShim::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	warning("QuickTimeModern: the codec shim does not negotiate yet");
	return kCodecUnimpErr;
}

ComponentResult CodecShim::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	warning("QuickTimeModern: the codec shim does not decode yet");
	return kCodecUnimpErr;
}

ComponentResult CodecShim::flush(ComponentInstance *instance) {
	return kNoErr;
}

ComponentID registerModernCodec(QuickTime::ComponentManager &manager, Version version, const CodecProfile &profile, CodecFactory factory,
		OSType manufacturer) {
	CodecShim *shim = new CodecShim(profile, factory, version);
	ComponentInfo info;
	info.name = profile.name;
	const ComponentID id = manager.registerComponent(ComponentDescription(kImageCodecComponentType, profile.fourcc, manufacturer), info, shim, kRegisterOwned);
	if (!id)
		delete shim;

	return id;
}

namespace {

struct BuiltinCodec {
	OSType fourcc;
	CodecFactory factory;
};

// The decoders that exist for the modern engine so far: the five of codecs/, behind the 'imdc' shim
const BuiltinCodec kBuiltinCodecs[] = {
	{MKTAG('c', 'v', 'i', 'd'), createCinepakCodec},
	{MKTAG('r', 'p', 'z', 'a'), createRpzaCodec},
	{MKTAG('r', 'l', 'e', ' '), createRleCodec},
	{MKTAG('s', 'm', 'c', ' '), createSmcCodec},
	{MKTAG('r', 'a', 'w', ' '), createRawCodec}
};

} // End of anonymous namespace

uint registerModernCodecs(QuickTime::ComponentManager &manager, Version version) {
	uint registered = 0;

	for (uint i = 0; i < ARRAYSIZE(kBuiltinCodecs); i++) {
		const CodecProfile *profile = findBuiltinProfile(kBuiltinCodecs[i].fourcc);
		if (profile && registerModernCodec(manager, version, *profile, kBuiltinCodecs[i].factory, MKTAG('a', 'p', 'p', 'l')))
			registered++;
	}

	return registered;
}

DecompressionSequence::DecompressionSequence(ImageCodecManager &manager, Compositor &compositor, const SampleDescription &description) :
		_manager(manager), _compositor(compositor), _description(&description), _instance(nullptr), _mask(nullptr), _matte(nullptr), _accuracy(768),
		_sequenceId(0), _frameNumber(0) {
	memset(&_matrix, 0, sizeof(_matrix));
}

DecompressionSequence::~DecompressionSequence() {
	if (_instance)
		_manager.components().close(_instance);
}

ComponentResult DecompressionSequence::setDestination(const IcmDestination &destination) {
	_destination = destination;
	return kNoErr;
}

ComponentResult DecompressionSequence::setMatrix(const Matrix &matrix) {
	_matrix = matrix;
	return kNoErr;
}

ComponentResult DecompressionSequence::setMask(const Region *mask) {
	_mask = mask;
	return kNoErr;
}

ComponentResult DecompressionSequence::setMatte(const Matte *matte) {
	_matte = matte;
	return kNoErr;
}

ComponentResult DecompressionSequence::setTransferMode(const GraphicsMode &mode) {
	_mode = mode;
	return kNoErr;
}

void DecompressionSequence::setAccuracy(uint32 accuracy) {
	_accuracy = accuracy;
}

ComponentResult DecompressionSequence::decompressFrame(const byte *data, uint32 size, uint32 flags, FrameOutcome &outcome) {
	warning("QuickTimeModern: a sequence does not decompress yet");
	outcome = FrameOutcome();
	return kCodecUnimpErr;
}

ComponentResult DecompressionSequence::flush() {
	return kNoErr;
}

bool DecompressionSequence::isEquivalent(const SampleDescription &other) {
	return _description->format == other.format && _description->video.width == other.video.width && _description->video.height == other.video.height &&
		_description->video.depth == other.video.depth;
}

ImageCodecManager::ImageCodecManager(QuickTime::ComponentManager &components, Version version, const ModernCapabilities &capabilities) :
		_components(components), _version(version), _capabilities(capabilities) {
}

ImageCodecManager::~ImageCodecManager() {
}

ComponentResult ImageCodecManager::selectCodec(OSType format, uint32 requiredFlags, CodecCandidate &candidate) {
	warning("QuickTimeModern: the codec selection is not written yet");
	return kNoCodecErr;
}

DecompressionSequence *ImageCodecManager::beginSequence(const SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		ComponentResult &error) {
	warning("QuickTimeModern: the sequences are not written yet");
	error = kNoCodecErr;
	return nullptr;
}

ComponentResult ImageCodecManager::decodeMatte(const Common::Array<byte> &atom, Matte &matte) {
	warning("QuickTimeModern: the mattes are not decoded yet");
	return kCodecUnimpErr;
}

} // End of namespace QuickTimeModern

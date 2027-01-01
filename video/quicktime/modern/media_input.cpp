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

#include "video/quicktime/modern/media.h"

#include "common/endian.h"

#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagInput = 0x696E;       // 'in'
const OSType kTagInputType = 0x7479;   // 'ty'

// The size of a matrix, a graphics mode with its colour and a short, as a modifier gives them
const uint32 kMatrixBytes = sizeof(Matrix::m);
const uint32 kGraphicsModeBytes = 10;

// What a balance can be: the sound handler takes -1.0 to 1.0, and the end of the range is the
// one before it for the right
const int16 kBalanceLeft = -128;
const int16 kBalanceRight = 127;

} // End of anonymous namespace

uint32 GenericMediaHandler::inputKindOf(int32 input) {
	for (uint i = 0; i < _inputKinds.size(); i++) {
		if (_inputKinds[i].input == input)
			return _inputKinds[i].type;
	}

	if (!_inputMapLoaded) {
		const Common::Array<byte> &bytes = host().trackInfo().media.inputMap;
		if (!bytes.empty())
			_inputMap.load(bytes.data(), bytes.size());

		_inputMapLoaded = true;
	}

	// An input that the map does not have is of no kind, and that is remembered too
	uint32 type = 0;
	const QuickTime::AtomContainer::Atom atom = _inputMap.findChildById(0, kTagInput, input);
	if (atom) {
		byte raw[4];
		const QuickTime::AtomContainer::Atom typeAtom = _inputMap.findChildById(atom, kTagInputType, 1);
		if (typeAtom && _inputMap.copyData(typeAtom, raw, 4) == 4)
			type = READ_BE_UINT32(raw);
	}

	InputKind kind;
	kind.input = input;
	kind.type = type;
	_inputKinds.push_back(kind);
	return type;
}

ComponentResult GenericMediaHandler::setInputData(int32 inputIndex, const byte *data, uint32 size) {
	switch (inputKindOf(inputIndex)) {
	case kInputMatrix:
		if (data && size < kMatrixBytes)
			return kParamErr;

		setModifierMatrixInput(data);
		break;
	case kInputClip:
		setModifierClipInput(data, size);
		break;
	case kInputVolume: {
		int16 scale = 0x100;
		if (data && size >= sizeof(scale))
			memcpy(&scale, data, sizeof(scale));

		host().setVolumeScale(scale);
		break;
	}
	case kInputBalance:
		if (data && size < sizeof(int16))
			return kParamErr;

		setModifierBalanceInput(data);
		break;
	case kInputGraphicsMode:
		if (data && size < kGraphicsModeBytes)
			return kParamErr;

		setModifierGraphicsModeInput(data);
		break;
	default:
		break;
	}

	return kNoErr;
}

void GenericMediaHandler::setModifierMatrixInput(const byte *data) {
	if (data) {
		memcpy(_modifierMatrix.m, data, kMatrixBytes);
		_hasModifierMatrix = true;
	} else if (_hasModifierMatrix) {
		_hasModifierMatrix = false;
	} else {
		return;
	}

	_modifierGeneration++;
	host().invalidateTracks();
}

// The region comes as the rectangles that make it: a count and then the left, top, right and
// bottom of each, as 32 bit numbers
void GenericMediaHandler::setModifierClipInput(const byte *data, uint32 size) {
	if (data) {
		if (size < sizeof(uint32))
			return;

		uint32 count = 0;
		memcpy(&count, data, sizeof(count));
		if (count > (size - sizeof(count)) / (4 * sizeof(int32)))
			return;

		_modifierClip.clear();
		for (uint32 i = 0; i < count; i++) {
			int32 rect[4];
			memcpy(rect, data + sizeof(count) + i * sizeof(rect), sizeof(rect));
			_modifierClip.unionRect(Common::Rect(rect[0], rect[1], rect[2], rect[3]));
		}

		_hasModifierClip = true;
	} else if (_hasModifierClip) {
		_hasModifierClip = false;
		_modifierClip.clear();
	} else {
		return;
	}

	host().invalidateTracks();
}

// The balance that a modifier makes counts instead of the one of the track until it takes it
// back. A value of 0 that follows another one is not applied, as it is in the original.
void GenericMediaHandler::setModifierBalanceInput(const byte *data) {
	bool changed = false;
	if (data) {
		int16 balance;
		memcpy(&balance, data, sizeof(balance));
		if (_hasModifierBalance) {
			_modifierBalance = balance;
			changed = balance != 0;
		} else {
			_hasModifierBalance = true;
			_modifierBalance = balance;
			changed = true;
		}
	} else if (_hasModifierBalance) {
		_hasModifierBalance = false;
		changed = true;
	}

	if (!changed)
		return;

	int16 balance = _hasModifierBalance ? _modifierBalance : host().balance();
	if (balance < kBalanceLeft)
		balance = kBalanceLeft;

	if (balance > kBalanceRight)
		balance = kBalanceRight;

	setBalance(balance);
}

void GenericMediaHandler::setModifierGraphicsModeInput(const byte *data) {
	if (!data) {
		_hasModifierGraphics = false;
		host().setModifierGraphicsMode(nullptr);
		return;
	}

	_hasModifierGraphics = true;

	int32 mode;
	uint16 color[3];
	memcpy(&mode, data, sizeof(mode));
	memcpy(color, data + sizeof(mode), sizeof(color));

	GraphicsMode value;
	value.mode = (uint16)mode;
	for (uint i = 0; i < 3; i++)
		value.opColor[i] = color[i];

	host().setModifierGraphicsMode(&value);
}

void GenericMediaHandler::findConsumers() {
	_consumersKnown = true;
	const bool fedImages = _feedsImages;
	const bool hadConsumers = !_consumers.empty();
	_consumers.clear();
	_feedsImages = false;

	// A handler that sends values of its own (the tween) finds its tracks itself
	if (!(_capabilities & kHandlerCanSend)) {
		const MovieInfo &movie = host().movieInfo();
		const uint32 mine = host().trackInfo().id;

		for (uint t = 0; t < movie.tracks.size(); t++) {
			const TrackInfo &other = movie.tracks[t];
			const TrackReference *references = other.id != mine ? other.reference(MKTAG('s', 's', 'r', 'c')) : nullptr;
			if (!references)
				continue;

			// The input of the track is the place that this one has in its references, counted from 1
			QuickTime::AtomContainer inputs;
			if (!inputs.load(other.media.inputMap.data(), other.media.inputMap.size()))
				continue;

			for (uint r = 0; r < references->trackIds.size(); r++) {
				if (references->trackIds[r] != mine)
					continue;

				Consumer consumer;
				consumer.trackId = other.id;
				consumer.input = (int32)r + 1;
				consumer.type = 0;

				byte raw[4];
				const QuickTime::AtomContainer::Atom input = inputs.findChildById(0, kTagInput, consumer.input);
				const QuickTime::AtomContainer::Atom typeAtom = input ? inputs.findChildById(input, kTagInputType, 1) : 0;
				if (typeAtom && inputs.copyData(typeAtom, raw, 4) == 4)
					consumer.type = READ_BE_UINT32(raw);

				if (consumer.type != kInputImage && !givesSamples())
					continue;

				// A region is made of the numbers that the file holds, which a raw sample is not
				if (consumer.type == kInputClip && givesRawSamples())
					continue;

				if (consumer.type == kInputImage) {
					// Only a track that shows the pictures as its own takes them
					const MediaHandler *target = host().trackHandler(other.id);
					if (!target || !target->takesImageInput())
						continue;

					_feedsImages = true;
				}

				_consumers.push_back(consumer);
			}
		}
	}

	if (_feedsImages != fedImages)
		invalidate();

	// A track that gives values to others is tasked before them and shows nothing by itself; the other tracks
	// leave the flag of the matrix as it is
	if (hadConsumers || !_consumers.empty())
		host().setMatrixDirty(!_consumers.empty());

	_consumerSample = 0;
}

void GenericMediaHandler::trackReferencesChanged() {
	if (!isInitialized())
		return;

	findConsumers();

	// What the modifiers gave is taken back: they give it again
	if (_hasModifierMatrix || _hasModifierClip) {
		_hasModifierMatrix = false;
		_hasModifierClip = false;
		_modifierClip.clear();
		_modifierGeneration++;
		host().invalidateTracks();
	}

	if (_hasModifierGraphics) {
		_hasModifierGraphics = false;
		host().setModifierGraphicsMode(nullptr);
		host().invalidateTracks();
	}

	host().setVolumeScale(0x100);
	if (_hasModifierBalance) {
		_hasModifierBalance = false;
		setBalance(host().balance());
	}
}

// How many bytes the swap of a sample takes and, for a region, the sample made again as the
// rectangles that setModifierClipInput takes
uint32 GenericMediaHandler::swapModifierSample(uint32 type, Common::Array<byte> &bytes) {
	uint32 numbers = 0;
	switch (type) {
	case kInputMatrix:
	case kInputSpriteMatrix:
		numbers = 9;
		break;
	case kInputClip: {
		Region region;
		if (!decodeQuickDrawRegion(bytes, region))
			region.clear();

		Common::Array<Common::Rect> rects;
		region.rects(rects);

		Common::Array<int32> list;
		list.push_back((int32)rects.size());
		for (uint i = 0; i < rects.size(); i++) {
			list.push_back(rects[i].left);
			list.push_back(rects[i].top);
			list.push_back(rects[i].right);
			list.push_back(rects[i].bottom);
		}

		bytes.resize(list.size() * sizeof(int32));
		memcpy(bytes.data(), list.data(), bytes.size());
		return (uint32)bytes.size();
	}
	case kInputVolume:
	case kInputBalance:
	case kInputSpriteImageIndex:
	case kInputSpriteLayer:
	case kInputSpriteVisible:
		if (bytes.size() >= 2) {
			const byte first = bytes[0];
			bytes[0] = bytes[1];
			bytes[1] = first;
		}

		return 2;
	case kInputGraphicsMode:
	case kInputSpriteGraphicsMode:
		// The colour is not in the sample: it is zero
		numbers = 1;
		if (bytes.size() >= kGraphicsModeBytes)
			memset(&bytes[4], 0, 6);

		break;
	case kInput3dMatrix:
		numbers = 16;
		break;
	case kInputCameraData:
		numbers = 15;
		break;
	case kInputSoundLocalization:
		numbers = 49;
		break;
	default:
		return 0;
	}

	if (bytes.size() < numbers * 4)
		return 0;

	for (uint32 i = 0; i < numbers; i++) {
		const uint32 value = READ_BE_UINT32(&bytes[i * 4]);
		memcpy(&bytes[i * 4], &value, sizeof(value));
	}

	return numbers * 4;
}

// Give the tracks that this one modifies the sample of the time, in place of drawing it. A video
// track that gives pictures is drawn and gives them after; it gives nothing, and the sprites go back
// to their own images, where it has no media.
bool GenericMediaHandler::serveConsumers(TimeValue mediaTime) {
	if (_feedsImages) {
		if (mediaTime == -1 || clockOutsideTrack()) {
			// From 5.0.2 the sprites keep the last picture while the movie plays; they go back to
			// their own images when it stands
			if (_consumerSample && (host().version() < kVersion5_02 || rate() == 0)) {
				clearImage();
				_consumerSample = 0;
				imagesTakenBack();
			}

			return true;
		}

		return false;
	}

	const int32 index = mediaTime != -1 ? sampleAt(mediaTime) : -1;
	const int32 sample = index + 1;
	if (_consumerSample == sample)
		return true;

	_consumerSample = sample;

	Common::Array<byte> bytes;
	uint32 size = 0;
	if (sample > 0 && host().samples().read((uint32)index, bytes) == kNoErr)
		size = givesRawSamples() ? bytes.size() : swapModifierSample(_consumers[0].type, bytes);

	for (uint i = 0; i < _consumers.size(); i++) {
		MediaHandler *target = host().trackHandler(_consumers[i].trackId);
		if (target)
			target->setInputData(_consumers[i].input, size ? bytes.data() : nullptr, size);
	}

	return true;
}

void GenericMediaHandler::clearImage() {
	for (uint i = 0; i < _consumers.size(); i++) {
		if (_consumers[i].type != kInputImage)
			continue;

		MediaHandler *target = host().trackHandler(_consumers[i].trackId);
		if (target)
			target->setInputData(_consumers[i].input, nullptr, 0);
	}
}

// Give the sprites the picture that the layer shows, in the depth that the track decodes to, when
// the sample is another or when it was drawn again
void GenericMediaHandler::feedImage(int32 sample, bool redrawn) {
	if (!_layer || (_consumerSample == sample + 1 && !redrawn))
		return;

	_consumerSample = sample + 1;

	const Graphics::ManagedSurface &surface = _layer->surface();
	if (surface.w <= 0 || surface.h <= 0)
		return;

	if (surface.w != _imageWidth || surface.h != _imageHeight) {
		_imageWidth = surface.w;
		_imageHeight = surface.h;
		_imageSeed++;
	}

	// The picture is kept in the depth of the layer that the track decodes to
	const uint32 depth = surface.format.bytesPerPixel * 8;
	const uint paletteBytes = depth == 8 ? kImagePaletteSize : 0;
	const uint32 rowBytes = imageRowBytes((uint32)surface.w, depth);
	_consumerBytes.resize(kImageHeaderSize + paletteBytes + rowBytes * (uint32)surface.h);
	const uint32 header[4] = {(uint32)surface.w, (uint32)surface.h, _imageSeed, depth};
	memcpy(_consumerBytes.data(), header, sizeof(header));

	byte *out = _consumerBytes.data() + kImageHeaderSize;
	if (depth == 8) {
		memcpy(out, _layer->palette(), kImagePaletteSize);
		out += kImagePaletteSize;
	}

	// A picture of one bit is kept in a device whose two colours are white and black, whatever
	// the table of the description says: each colour of the table goes to the nearer of the two and
	// the sprites show the entry of the table at that index
	DescriptionPalette oneBit;
	const SampleDescription *described = _host->samples().description((uint32)sample);
	const bool remapsOneBit = depth == 32 && described && described->kind == kMediaVideo && descriptionDataDepth(described->video.depth) == 1 &&
		descriptionPalette(*described, oneBit) && oneBit.colors >= 2;

	for (int y = 0; y < surface.h; y++) {
		const byte *row = (const byte *)surface.getBasePtr(0, y);
		byte *rowStart = out;
		for (int x = 0; x < surface.w; x++) {
			if (depth == 8) {
				*out++ = row[x];
				continue;
			}

			if (depth == 24) {
				// the layer holds its bytes in the order red, green, blue
				*out++ = row[x * 3];
				*out++ = row[x * 3 + 1];
				*out++ = row[x * 3 + 2];
				continue;
			}

			const uint32 pixel = depth == 32 ? ((const uint32 *)row)[x] : ((const uint16 *)row)[x];
			uint8 alpha, red, green, blue;
			surface.format.colorToARGB(pixel, alpha, red, green, blue);

			if (remapsOneBit) {
				const uint toWhite = (255 - red) * (255 - red) + (255 - green) * (255 - green) + (255 - blue) * (255 - blue);
				const uint toBlack = red * red + green * green + blue * blue;
				const byte *entry = oneBit.rgb + (toBlack < toWhite ? 3 : 0);
				red = entry[0];
				green = entry[1];
				blue = entry[2];
			}

			if (depth == 32) {
				*out++ = 0;
				*out++ = red;
				*out++ = green;
				*out++ = blue;
			} else {
				const uint16 word = (uint16)(((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3));
				*out++ = (byte)(word >> 8);
				*out++ = (byte)word;
			}
		}

		while ((uint32)(out - rowStart) < rowBytes)
			*out++ = 0;
	}

	for (uint i = 0; i < _consumers.size(); i++) {
		if (_consumers[i].type != kInputImage)
			continue;

		MediaHandler *target = host().trackHandler(_consumers[i].trackId);
		if (target)
			target->setInputData(_consumers[i].input, _consumerBytes.data(), _consumerBytes.size());
	}
}

bool GenericMediaHandler::modifierMatrix(uint32 &generation, Matrix &matrix) const {
	generation = _modifierGeneration;
	if (!_hasModifierMatrix)
		return false;

	matrix = _modifierMatrix;
	return true;
}

bool GenericMediaHandler::modifierClip(Region &region) const {
	if (!_hasModifierClip)
		return false;

	region = _modifierClip;
	return true;
}

} // End of namespace QuickTimeModern

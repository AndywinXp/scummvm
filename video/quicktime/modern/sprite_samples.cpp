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

#include "video/quicktime/modern/sprite.h"

#include "common/compression/deflate.h"
#include "common/endian.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/sprite_format.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace SpriteFormat;

namespace {

// The most that a sample may be once it is decompressed
const uint32 kMaxSampleSize = 64 * 1024 * 1024;

} // End of anonymous namespace

ComponentResult SpriteMediaHandler::readSample(uint32 sample, Common::Array<byte> &bytes) {
	Common::Array<byte> raw;
	ComponentResult error = host().samples().read(sample, raw);
	if (error != kNoErr)
		return error;

	// The description of the samples can name a data compressor: the sample is then the size of
	// what it holds and the packed bytes
	const SampleDescription *description = host().samples().description(sample);
	const OSType compressor = description && description->data.size() >= 8 ? READ_BE_UINT32(description->data.data() + 4) : 0;
	if (!compressor) {
		bytes = raw;
		return kNoErr;
	}

	if (compressor != kZlibCompressor)
		return kNoCodecErr;

	if (raw.size() < 4)
		return kCodecBadDataErr;

	const uint32 size = READ_BE_UINT32(raw.data());
	if (size > kMaxSampleSize)
		return kCodecBadDataErr;

	bytes.resize(size);
	unsigned long length = size;
	if (!Common::inflateZlib(bytes.data(), &length, raw.data() + 4, raw.size() - 4))
		return kCodecBadDataErr;

	bytes.resize((uint)length);
	return kNoErr;
}

ComponentResult SpriteMediaHandler::loadKeySample(uint32 sample) {
	Common::Array<byte> bytes;
	const ComponentResult error = readSample(sample, bytes);
	if (error != kNoErr)
		return error;

	if (!_key.load(bytes.data(), bytes.size()))
		warning("QuickTime sprite: the key sample is damaged");

	_keySample = (int32)sample;
	_hasDelta = false;
	_clickedSpriteId = 0;
	readActionVariables();
	readImages();
	applyVideoImages();

	// A new key sample makes new sprites; they are made in the world that the old one had when it
	// has the same kind of background
	const bool background = hasBackgroundSprites();
	if (_world && (background != (_world->hasBackgroundPicture())))
		disposeWorld();

	if (_world)
		disposeSprites();
	else if (!createWorld())
		return kNoErr;

	return createSprites();
}

ComponentResult SpriteMediaHandler::loadDeltaSample(uint32 sample, TimeValue mediaTime) {
	_lastMediaTime = mediaTime;
	_displayedSample = (int32)sample;

	// 5.02 does not read the key sample again as a sample that changes it: the key sample is the
	// state to go back to
	if (host().version() >= kVersion5_02 && (int32)sample == _keySample) {
		_hasDelta = false;
		return kNoErr;
	}

	Common::Array<byte> bytes;
	const ComponentResult error = readSample(sample, bytes);
	if (error != kNoErr) {
		_hasDelta = false;
		return error;
	}

	if (!_delta.load(bytes.data(), bytes.size()))
		warning("QuickTime sprite: sample %u is damaged", sample);

	_hasDelta = true;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::serviceSample(TimeValue mediaTime) {
	ComponentResult error = kNoErr;

	_frameLoaded = false;
	if (_lastMediaTime != mediaTime) {
		uint32 sample = 0;
		if (!host().samples().sampleAtTime(mediaTime, sample))
			return kNoErr;

		if (_displayedSample != (int32)sample) {
			uint32 key = sample;
			host().samples().syncAtOrBefore(sample, key);

			if (_keySample != (int32)key)
				error = loadKeySample(key);

			if (error == kNoErr && _world) {
				if (_properties.sampleFormat == kKeyFrameAndSingleOverride) {
					error = loadDeltaSample(sample, mediaTime);
					if (error == kNoErr)
						error = applySampleProperties();
				} else if (_properties.sampleFormat == kKeyFrameAndAllOverrides) {
					const int32 shown = _displayedSample;
					if ((int32)sample == shown + 1) {
						error = applySampleRange((int32)sample, (int32)sample, mediaTime);
					} else if (host().version() >= kVersion5_02 && (int32)sample <= shown) {
						error = loadDeltaSample(_keySample, mediaTime);
						if (error == kNoErr)
							error = applySampleProperties();

						if (error == kNoErr)
							error = applySampleRange(_keySample + 1, (int32)sample, mediaTime);
					} else {
						error = applySampleRange((int32)sample > shown ? shown + 1 : _keySample, (int32)sample, mediaTime);
					}
				}
			}

			if (error != kNoErr) {
				// Start again at the key sample the next time
				_keySample = -1;
				_hasDelta = false;
				_displayedSample = -1;
				_lastMediaTime = -1;
				return error;
			}

			// The sample has a frame event when it has an atom for it: the sample that changes the
			// sprites, or from 5.02 the key sample when there is none of the first
			if (host().version() >= kVersion5_02 && !_hasDelta)
				_frameLoaded = _key.findChild(0, kTagFrameEvent, 1) != 0;
			else
				_frameLoaded = _hasDelta && _delta.findChild(0, kTagFrameEvent, 1) != 0;
		}
	}

	if (!_world && _keySample >= 0)
		return rebuildWorld();

	return kNoErr;
}

// Apply the samples first to last in order, each one changing the sprites that it names
ComponentResult SpriteMediaHandler::applySampleRange(int32 first, int32 last, TimeValue mediaTime) {
	for (int32 sample = first; sample <= last; sample++) {
		ComponentResult error = loadDeltaSample((uint32)sample, mediaTime);
		if (error != kNoErr)
			return error;

		if (!_hasDelta)
			continue;

		for (uint i = 0; i < _records.size(); i++) {
			SpriteRecord &record = _records[i];
			if (!_delta.findChildById(0, kTagSprite, record.id))
				continue;

			applyProperty(record, kPropMatrix, true, false, false);
			error = applyProperty(record, kPropImage, true, false, false);
			if (error != kNoErr)
				return error;

			applyProperty(record, kPropVisible, true, false, false);
			error = applyProperty(record, kPropLayer, true, false, false);
			if (error != kNoErr)
				return error;

			applyProperty(record, kPropMode, true, false, false);
			if (host().version() >= kVersion4_12)
				applyProperty(record, kPropActionHandler, true, false, false);
		}
	}

	return kNoErr;
}

// Make every property of every sprite what the sample on show says: the sample's own, or the key
// sample's when it says nothing and the property was changed before
ComponentResult SpriteMediaHandler::applySampleProperties() {
	for (uint i = 0; i < _records.size(); i++) {
		SpriteRecord &record = _records[i];

		applyProperty(record, kPropMatrix, false, true, false);
		ComponentResult error = applyProperty(record, kPropImage, false, true, false);
		if (error != kNoErr)
			return error;

		applyProperty(record, kPropVisible, false, true, false);
		error = applyProperty(record, kPropLayer, false, true, false);
		if (error != kNoErr)
			return error;

		applyProperty(record, kPropMode, false, true, false);
		if (host().version() >= kVersion4_12)
			applyProperty(record, kPropActionHandler, false, true, false);
	}

	return kNoErr;
}

// What the host or a source set stays set: it is given to the sprites again, as a world that was
// made again has them
ComponentResult SpriteMediaHandler::restoreOverrides() {
	for (uint i = 0; i < _records.size(); i++) {
		SpriteRecord &record = _records[i];

		applyProperty(record, kPropMatrix, false, false, true);
		ComponentResult error = applyProperty(record, kPropImage, false, false, true);
		if (error != kNoErr)
			return error;

		applyProperty(record, kPropVisible, false, false, true);
		error = applyProperty(record, kPropLayer, false, false, true);
		if (error != kNoErr)
			return error;

		applyProperty(record, kPropMode, false, false, true);
	}

	return kNoErr;
}

// Set one property of a sprite from the atoms that name it, or from what the host set. The sprite
// atom of the sample on show has it first, the one of the key sample after it; a property that
// neither of them names goes back to its default.
//
// excludeKey: the key sample's atoms do not count (the properties of a sample that changes the one
// before it) filterUnchanged: a property that the key sample names is only set when a later sample
// changed it, to put it back overrideOnly: the value is the one that the host set, and nothing else
// counts
ComponentResult SpriteMediaHandler::applyProperty(SpriteRecord &record, Property property, bool excludeKey, bool filterUnchanged, bool overrideOnly) {
	const QuickTime::AtomContainer *container = nullptr;
	QuickTime::AtomContainer::Atom atom = 0;

	if (overrideOnly) {
		if (!(record.flags & overrideBit(property)))
			return kNoErr;
	} else {
		if (_hasDelta) {
			const QuickTime::AtomContainer::Atom owner = _delta.findChildById(0, kTagSprite, record.id);
			if (owner) {
				atom = _delta.findChild(owner, atomTypeOf(property), 1);
				if (atom)
					container = &_delta;
			}
		}

		if (!container) {
			const QuickTime::AtomContainer::Atom owner = _key.findChildById(0, kTagSprite, record.id);
			atom = owner ? _key.findChild(owner, atomTypeOf(property), 1) : 0;
			if (atom)
				container = &_key;
		}
	}

	if (container == &_key) {
		if (excludeKey)
			return kNoErr;

		if (filterUnchanged && !(record.flags & deltaBit(property)))
			return kNoErr;
	}

	uint32 mask = 0;

	switch (property) {
	case kPropMatrix:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			Matrix source;
			matrixIdentity(source);
			if (overrideOnly)
				source = record.overrideMatrix;
			else if (container)
				readMatrix(*container, atom, source);

			record.matrix = source;
			pushMatrix(record);
			mask = deltaBit(property);
		}
		break;

	case kPropVisible:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			int16 value = 0;
			if (overrideOnly)
				value = record.overrideVisible;
			else if (container)
				readInt16(*container, atom, value);

			record.visible = (value & 0xFF) != 0;
			record.visibleByte = (byte)value;
			_world->setVisible(record.sprite, record.visible);
			mask = deltaBit(property);
		}
		break;

	case kPropLayer:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			int16 value = 0;
			if (overrideOnly)
				value = record.overrideLayer;
			else if (container)
				readInt16(*container, atom, value);

			record.layer = value;
			_world->setLayer(record.sprite, value);
			mask = deltaBit(property);
		}
		break;

	case kPropMode:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			GraphicsMode mode;
			mode.mode = kDefaultMode;
			if (overrideOnly)
				mode = record.overrideMode;
			else if (container)
				readMode(*container, atom, mode);

			record.mode = mode;
			_world->setGraphicsMode(record.sprite, mode);
			mask = deltaBit(property);
		}
		break;

	case kPropActionHandler:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			byte raw[4];
			int32 value = 0;
			if (container && container->copyData(atom, raw, sizeof(raw)) == (int)sizeof(raw))
				value = (int32)READ_BE_UINT32(raw);

			record.actionHandlerId = value;
			mask = deltaBit(property);
		}
		break;

	case kPropImage:
		if (!(record.flags & overrideBit(property)) || overrideOnly) {
			int16 value = 0;
			if (overrideOnly)
				value = record.overrideImage;
			else if (container)
				readInt16(*container, atom, value);

			const ComponentResult error = setRecordImage(record, value, false);
			if (error != kNoErr)
				return error;

			mask = deltaBit(property);
		}
		break;

	default:
		break;
	}

	if (container == &_delta)
		record.flags |= mask;
	else if (container == &_key)
		record.flags &= ~mask;

	return kNoErr;
}

// Show an image of the track in a sprite, or the default image of it when its data is not there, or
// none
ComponentResult SpriteMediaHandler::setRecordImage(SpriteRecord &record, int16 imageIndex, bool keepOverride) {
	const bool emptyAllowed = host().version() >= kVersion4_12;
	if (imageIndex < 0 || (uint)imageIndex >= _images.size() || (imageIndex == 0 && !emptyAllowed))
		return kParamErr;

	if (imageIndex == 0) {
		_world->setImage(record.sprite, SpriteImagePtr());
		record.imageIndex = 0;
		record.shownImage = 0;
		return kNoErr;
	}

	int16 source = imageIndex;
	if (!isReady(imageIndex)) {
		const int16 alternate = _images[imageIndex] ? _images[imageIndex]->defaultImage : 0;
		if (alternate && isReady(alternate)) {
			source = alternate;
		} else {
			_world->setImage(record.sprite, SpriteImagePtr());
			record.imageIndex = imageIndex;
			record.shownImage = 0;
			return kNoErr;
		}
	}

	// A image with another registration point moves the sprite: the place that the matrix names is
	// that of the point
	const SpriteImage *old = record.imageIndex > 0 && (uint)record.imageIndex < _images.size() ? _images[record.imageIndex].get() : nullptr;
	const SpriteImage *next = _images[source].get();
	const bool moves = (old ? old->registrationX : 0) != next->registrationX || (old ? old->registrationY : 0) != next->registrationY;

	_world->setImage(record.sprite, _images[source]);
	record.imageIndex = imageIndex;
	record.shownImage = source;

	if (moves)
		setProperty(record, kPropMatrix, keepOverride, &record.matrix, 0, nullptr);

	return kNoErr;
}

// The host's changes are kept, so that the samples do not undo them.
ComponentResult SpriteMediaHandler::setProperty(SpriteRecord &record, Property property, bool keepOverride, const Matrix *matrix, int16 value,
		const GraphicsMode *mode) {
	switch (property) {
	case kPropMatrix:
		record.matrix = *matrix;
		pushMatrix(record);
		if (keepOverride)
			record.overrideMatrix = *matrix;
		break;

	case kPropVisible:
		record.visible = (value & 0xFF) != 0;
		record.visibleByte = (byte)value;
		_world->setVisible(record.sprite, record.visible);
		if (keepOverride)
			record.overrideVisible = value;
		break;

	case kPropLayer:
		record.layer = value;
		_world->setLayer(record.sprite, value);
		if (keepOverride)
			record.overrideLayer = value;
		break;

	case kPropMode:
		record.mode = *mode;
		_world->setGraphicsMode(record.sprite, *mode);
		if (keepOverride)
			record.overrideMode = *mode;
		break;

	case kPropImage: {
		const ComponentResult error = setRecordImage(record, value, keepOverride);
		if (error != kNoErr)
			return error;

		if (keepOverride)
			record.overrideImage = value;
		break;
	}

	default:
		return kInvalidSpriteProperty;
	}

	if (keepOverride)
		record.flags |= overrideBit(property);

	return kNoErr;
}

ComponentResult SpriteMediaHandler::removeOverride(SpriteRecord &record, Property property) {
	record.flags &= ~overrideBit(property);
	return applyProperty(record, property, false, false, false);
}

} // End of namespace QuickTimeModern

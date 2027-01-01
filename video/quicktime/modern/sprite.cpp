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

#include "common/endian.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/image_import.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/sprite_coverage.h"
#include "video/quicktime/modern/sprite_format.h"
#include "video/quicktime/modern/wired_numbers.h"
#include "video/quicktime/modern/wired_operands.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace SpriteFormat;

namespace {

const OSType kTagInput = 0x696E;       // 'in'
const OSType kTagInputType = 0x7479;   // 'ty'
const OSType kTagObjectId = MKTAG('o', 'b', 'i', 'd');
const OSType kTagImageNumber = 100;   // The atom that names the image that a video track makes

// The data of an image is there: find the pixels that it writes and make the image ready
void prepareImage(SpriteImage &image, Version version) {
	buildImageCoverage(image.description, image.data.data(), image.data.size(), image.coverage, image.shape);

	// The vector pictures have a test for each pixel, which takes long: it is made when a test asks for it
	if (image.description.format == MKTAG('p', 'a', 't', 'h')) {
		image.shapePending = true;
		image.version = version;
	}

	image.ready = true;
}

// The name of the file that a path ends in
Common::String fileNameOf(const Common::String &path) {
	uint start = 0;
	for (uint i = 0; i < path.size(); i++) {
		if (path[i] == '/' || path[i] == ':' || path[i] == '\\')
			start = i + 1;
	}

	return Common::String(path.c_str() + start);
}

class SpriteHandlerComponent : public MediaHandlerComponent {
public:
	MediaHandler *createHandler() override { return new SpriteMediaHandler(); }
};

} // End of anonymous namespace

SpriteTrackProperties::SpriteTrackProperties() : sampleFormat(kKeyFrameAndSingleOverride), offscreenDepth(0), scaleSprites(false), hasActions(false), keyEntry(false),
		visible(true), idleFrequency(-1) {
	backgroundColor[0] = backgroundColor[1] = backgroundColor[2] = 0;
}

void SpriteTrackProperties::load(const QuickTime::AtomContainer &atoms) {
	byte raw[6];

	QuickTime::AtomContainer::Atom atom = atoms.findChild(0, kAtomBackgroundColor, 1);
	if (atom && atoms.copyData(atom, raw, 6) == 6) {
		for (uint i = 0; i < 3; i++)
			backgroundColor[i] = READ_BE_UINT16(raw + i * 2);
	}

	atom = atoms.findChild(0, kAtomOffscreenDepth, 1);
	if (atom && atoms.copyData(atom, raw, 2) == 2)
		offscreenDepth = (int16)READ_BE_UINT16(raw);

	atom = atoms.findChild(0, kAtomSampleFormat, 1);
	if (atom && atoms.copyData(atom, raw, 4) == 4)
		sampleFormat = (int32)READ_BE_UINT32(raw);

	atom = atoms.findChild(0, kAtomScaleSprites, 1);
	if (atom && atoms.copyData(atom, raw, 1) == 1)
		scaleSprites = raw[0] != 0;

	atom = atoms.findChild(0, kAtomHasActions, 1);
	if (atom && atoms.copyData(atom, raw, 1) == 1)
		hasActions = raw[0] != 0;

	atom = atoms.findChild(0, kAtomKeyEntry, 1);
	if (atom && atoms.copyData(atom, raw, 1) == 1)
		keyEntry = raw[0] != 0;

	atom = atoms.findChild(0, kAtomTrackVisible, 1);
	if (atom && atoms.copyData(atom, raw, 1) == 1)
		visible = raw[0] != 0;

	atom = atoms.findChild(0, kAtomIdleFrequency, 1);
	if (atom && atoms.copyData(atom, raw, 4) == 4)
		idleFrequency = (int32)READ_BE_UINT32(raw);
}

SpriteMediaHandler::SpriteMediaHandler() : _nextIdleTick(0), _width(0), _height(0), _hasDelta(false), _keySample(-1), _displayedSample(-1), _lastMediaTime(-1), _hasLetGo(false),
		_wiredSink(nullptr), _dispatchingIdle(false), _frameLoaded(false), _deferFrameEvents(false), _pendingFrameSample(-1), _clickedSpriteId(0), _mouseCaptureSpriteId(0) {
	matrixIdentity(_builtWith);
	_images.push_back(SpriteImagePtr());
}

SpriteMediaHandler::~SpriteMediaHandler() {
	// the sprites hold sequences of the codecs, which go before the world and the pictures do
	disposeWorld();
}

ComponentResult SpriteMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	setCapabilities(kHandlerHasSpatial | kHandlerCanClip | kHandlerCanTransferMode | kHandlerNoScheduler | kHandlerWantsTime | kHandlerCanHandleComplexMatrix,
		0xFFFFFFFFu);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_width = init.width;
	_height = init.height;

	const MediaInfo &media = host.trackInfo().media;
	if (!media.propertyAtoms.empty()) {
		QuickTime::AtomContainer atoms;
		if (atoms.load(media.propertyAtoms.data(), media.propertyAtoms.size()))
			_properties.load(atoms);
	}

	readInputMap();
	return kNoErr;
}

void SpriteMediaHandler::setTrackProperties(const SpriteTrackProperties &properties) {
	_properties = properties;
	disposeWorld();
}

ComponentResult SpriteMediaHandler::setIdleFrequency(uint32 frequency, uint32 now) {
	const uint32 previous = (uint32)_properties.idleFrequency;
	if (frequency == previous)
		return kNoErr;

	// A period that is running started one period before its end
	const uint32 periodStart = _nextIdleTick ? _nextIdleTick - previous : 0;
	_properties.idleFrequency = (int32)frequency;
	if (frequency == 0xFFFFFFFFu || now - periodStart >= frequency)
		_nextIdleTick = 0;
	else
		_nextIdleTick = periodStart + frequency;

	return kNoErr;
}

// The input map of the media says what each input of the track drives: the kind of the input and
// the sprite
void SpriteMediaHandler::readInputMap() {
	_inputs.clear();

	const Common::Array<byte> &bytes = host().trackInfo().media.inputMap;
	QuickTime::AtomContainer map;
	if (bytes.empty() || !map.load(bytes.data(), bytes.size()))
		return;

	for (QuickTime::AtomContainer::Atom input = map.firstChild(0); input; input = map.nextSibling(input)) {
		if (map.typeOf(input) != kTagInput)
			continue;

		byte raw[4];
		const QuickTime::AtomContainer::Atom typeAtom = map.findChildById(input, kTagInputType, 1);
		if (!typeAtom || map.copyData(typeAtom, raw, 4) != 4)
			continue;

		const OSType kind = READ_BE_UINT32(raw);
		if (kind != kSpriteInputMatrix && kind != kSpriteInputGraphicsMode && kind != kSpriteInputImageIndex && kind != kSpriteInputLayer &&
				kind != kSpriteInputVisible && kind != kSpriteInputImage)
			continue;

		const QuickTime::AtomContainer::Atom objectAtom = map.findChildById(input, kind == kSpriteInputImage ? kTagImageNumber : kTagObjectId, 1);
		if (!objectAtom || map.copyData(objectAtom, raw, 4) != 4)
			continue;

		defineInput((uint32)map.idOf(input), (SpriteInputKind)kind, (int32)READ_BE_UINT32(raw));
	}
}

OSType SpriteMediaHandler::atomTypeOf(Property property) {
	switch (property) {
	case kPropMatrix:
		return kAtomMatrix;
	case kPropImage:
		return kAtomImageIndex;
	case kPropVisible:
		return kAtomVisible;
	case kPropLayer:
		return kAtomLayer;
	case kPropActionHandler:
		return kAtomActionHandler;
	default:
		return kAtomGraphicsMode;
	}
}

void SpriteMediaHandler::getTrackOpaque(bool &opaque, bool &usesComposite) const {
	GenericMediaHandler::getTrackOpaque(opaque, usesComposite);

	// A track that does not show its sprites is not drawn by the movie: it composes for itself
	if (!_properties.visible)
		usesComposite = true;
}

bool SpriteMediaHandler::hasCharacteristic(OSType characteristic) const {
	if (characteristic == kActionsCharacteristic && _properties.hasActions)
		return true;

	// From 5.02 a track with actions whose property atoms say that it takes keys can be given the focus of the keyboard
	if (characteristic == kKeyFocusCharacteristic && host().version() >= kVersion5_02 && _properties.hasActions && _properties.keyEntry)
		return true;

	return GenericMediaHandler::hasCharacteristic(characteristic);
}

// The sprites and the world

bool SpriteMediaHandler::hasBackgroundSprites() const {
	const uint count = _key.countChildren(0, kTagSprite);
	for (uint i = 1; i <= count; i++) {
		const QuickTime::AtomContainer::Atom sprite = _key.findChild(0, kTagSprite, i);
		const QuickTime::AtomContainer::Atom layer = _key.findChild(sprite, kAtomLayer, 1);
		int16 value = 0;
		if (layer && readInt16(_key, layer, value) && value == kBackgroundSpriteLayer)
			return true;
	}

	return false;
}

bool SpriteMediaHandler::createWorld() {
	disposeWorld();

	// The picture is the size of the track, or the area that the track covers when its sprites
	// follow the matrix
	Common::Rect bounds(0, 0, fixRound(_width), fixRound(_height));
	_origin = Common::Point();
	if (_properties.scaleSprites) {
		transformRect(host().displayMatrix(), bounds);
		_origin = Common::Point(bounds.left, bounds.top);
		bounds.translate(-bounds.left, -bounds.top);
	}

	if (bounds.isEmpty() || !bounds.isValidRect())
		return false;

	_builtWith = host().displayMatrix();
	// the picture is in 32 bits with alpha when the track asks for 32 bits, or does not say and
	// draws with a mode that has alpha: a track that asks for 32 bits has pixels of 32 bits unless the display has them already; one that asks for 16 bits has
	// words of 16 bits on a display of fewer
	bool wide = false;
	bool highColor = false;
	if (host().version() >= kVersion5_02) {
		const uint16 mode = host().graphicsMode().mode;
		const bool alphaMode = mode == kModeStraightAlpha || mode == kModePreWhiteAlpha || mode == kModePreBlackAlpha || mode == kModeStraightAlphaBlend ||
			mode == kModeColorAlpha;
		const uint depth = host().compositor().display().depth;
		wide = (_properties.offscreenDepth == 32 && depth != 24 && depth != 32) || (!_properties.offscreenDepth && alphaMode);
		highColor = _properties.offscreenDepth == 16 && depth < 16;
	}

	// a track that asks for a depth of its own on a display of fewer than 8 bits has a picture of the depth of the display; 5.02 gives
	// the depths of 8, 16 and 32 bits a format of their own
	const bool deepDepth = host().version() >= kVersion5_02 && (_properties.offscreenDepth == 8 || _properties.offscreenDepth == 16 || _properties.offscreenDepth == 32);
	const bool atDisplayDepth = _properties.offscreenDepth != 0 && host().compositor().display().depth < 8 && !deepDepth;

	const bool displayColors = _properties.offscreenDepth == 8 && deepDepth && host().compositor().display().depth < 8;

	_world.reset(new SpriteWorld(host().compositor(), host().icm(), bounds.width(), bounds.height(), _properties.backgroundColor, hasBackgroundSprites(),
		wide, highColor, atDisplayDepth, displayColors));
	_world->setHitRules(host().version() >= kVersion4_12, host().version() >= kVersion4_12);
	_world->setInvisible(!_properties.visible);
	return true;
}

void SpriteMediaHandler::disposeSprites() {
	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].sprite && _world)
			_world->disposeSprite(_records[i].sprite);
	}

	_records.clear();
	_clickedSpriteId = 0;
}

void SpriteMediaHandler::disposeWorld() {
	// the sprites go with the world
	_records.clear();
	_world.reset();
}

// A track was switched on or off: the handler lets the world go with its sprites and the pictures that
// the video tracks gave. Nothing is asked of the samples until the next task, which makes them again.
void SpriteMediaHandler::trackReferencesChanged() {
	if (_world) {
		_letGo = _records;
		_hasLetGo = true;
		for (uint i = 0; i < _letGo.size(); i++) {
			_letGo[i].sprite = nullptr;
			_letGo[i].mouseDown = false;
			_letGo[i].mouseInside = false;
		}

		disposeWorld();
		_clickedSpriteId = 0;
	}

	// The pictures of the video tracks come again with the next ones that the tracks give; the
	// sample's own images take their places
	for (uint i = 0; i < _videoImages.size(); i++) {
		const VideoImage &entry = _videoImages[i];
		if (entry.active && (uint)entry.imageIndex < _images.size())
			_images[entry.imageIndex] = entry.own;
	}

	_videoImages.clear();
}

// The key sample is the same and the world is not: make the world and its sprites again from what
// the sprites were
ComponentResult SpriteMediaHandler::rebuildWorld() {
	Common::Array<SpriteRecord> kept = _hasLetGo ? _letGo : _records;
	_letGo.clear();
	_hasLetGo = false;
	if (!createWorld())
		return kNoErr;

	_records = kept;
	for (uint i = 0; i < _records.size(); i++) {
		SpriteRecord &record = _records[i];
		SpriteImagePtr image = isReady(record.shownImage) ? _images[record.shownImage] : SpriteImagePtr();
		record.sprite = _world->newSprite(image, drawMatrixOf(record, record.matrix), record.visible, record.layer, record.mode);
	}

	return kNoErr;
}

bool SpriteMediaHandler::isReady(int16 imageIndex) const {
	return imageIndex > 0 && (uint)imageIndex < _images.size() && _images[imageIndex] && _images[imageIndex]->ready;
}

// The variables that the key sample gives the track: from 4.1.2 on, the texts and then the numbers of
// its variables atom are set as the actions set them
void SpriteMediaHandler::readActionVariables() {
	if (host().version() < kVersion4_12)
		return;

	const QuickTime::AtomContainer::Atom shared = _key.findChild(0, kTagShared, 1);
	const QuickTime::AtomContainer::Atom variables = _key.findChild(shared, kTagVariables, 1);
	if (!variables)
		return;

	const uint texts = _key.countChildren(variables, kTagTextVariable);
	for (uint i = 1; i <= texts; i++) {
		int32 id = 0;
		const QuickTime::AtomContainer::Atom atom = _key.findChild(variables, kTagTextVariable, i, &id);
		uint32 size = 0;
		const byte *data = _key.dataOf(atom, size);

		// The text ends at the first 0 byte, or where the data ends
		uint32 length = 0;
		while (data && length < size && data[length])
			length++;

		setActionVariableToText(id, Common::String(reinterpret_cast<const char *>(data), length));
	}

	const uint numbers = _key.countChildren(variables, kTagNumberVariable);
	for (uint i = 1; i <= numbers; i++) {
		int32 id = 0;
		const QuickTime::AtomContainer::Atom atom = _key.findChild(variables, kTagNumberVariable, i, &id);
		byte raw[4];
		if (_key.copyData(atom, raw, 4) != 4)
			continue;

		// The float is stored as its bits in big endian order
		const uint32 bits = READ_BE_UINT32(raw);
		float value;
		memcpy(&value, &bits, sizeof(value));
		setActionVariable(id, value);
	}
}

// An image that is a file of its own: the data reference names the file, and the importer of its
// kind tells what the picture is. The file is read at once, where the original reads it while the
// movie plays, so the image is ready when the sprites are made. A file that cannot be read or that
// no importer takes leaves the image not ready.
void SpriteMediaHandler::readReferencedImage(QuickTime::AtomContainer::Atom atom, SpriteImage &image) {
	const QuickTime::AtomContainer::Atom reference = _key.findChild(atom, kTagImageReference, 1);
	const QuickTime::AtomContainer::Atom referenceType = _key.findChild(atom, kTagImageReferenceType, 1);
	byte raw[4];
	if (!reference || !referenceType || _key.copyData(referenceType, raw, 4) != 4)
		return;

	uint32 size = 0;
	const byte *bytes = _key.dataOf(reference, size);
	DataRefEntry entry;
	entry.type = READ_BE_UINT32(raw);
	if (bytes && size) {
		entry.data.resize(size);
		memcpy(entry.data.data(), bytes, size);
	}

	DataRef dataRef;
	dataRef.type = entry.type;
	dataRef.path = dataRefPath(entry);

	ComponentResult error = kNoErr;
	Common::ScopedPtr<DataSource> source(DataSource::open(host().components(), dataRef, error));
	if (!source)
		return;

	const int32 fileSize = source->size();
	if (fileSize <= 0)
		return;

	Common::Array<byte> file(fileSize);
	if (source->read(file.data(), 0, fileSize) != kNoErr)
		return;

	ImportedImage imported;
	uint32 descriptionSize = 0;
	if (!importPictureFile(fileNameOf(dataRef.path), file, host().version(), imported) ||
			!readImageDescription(imported.description.data(), imported.description.size(), true, image.description, descriptionSize))
		return;

	if (imported.dataOffset > file.size() || imported.dataSize > file.size() - imported.dataOffset)
		return;

	image.data.resize(imported.dataSize);
	memcpy(image.data.data(), file.data() + imported.dataOffset, imported.dataSize);
	prepareImage(image, host().version());
}

void SpriteMediaHandler::readImages() {
	_images.clear();
	_images.push_back(SpriteImagePtr());

	const QuickTime::AtomContainer::Atom shared = _key.findChild(0, kTagShared, 1);
	const QuickTime::AtomContainer::Atom container = _key.findChild(shared, kTagImages, 1);
	const uint count = _key.countChildren(container, kTagImage);

	for (uint i = 1; i <= count; i++) {
		const QuickTime::AtomContainer::Atom atom = _key.findChild(container, kTagImage, i);
		SpriteImagePtr image(new SpriteImage());

		const QuickTime::AtomContainer::Atom pictureAtom = _key.findChild(atom, kTagImageData, 1);
		uint32 payload = 0;
		const byte *picture = pictureAtom ? _key.dataOf(pictureAtom, payload) : nullptr;
		uint32 descriptionSize = 0;
		if (picture && readImageDescription(picture, payload, host().version() >= kVersion4_12, image->description, descriptionSize)) {
			image->data.resize(payload - descriptionSize);
			if (payload > descriptionSize)
				memcpy(image->data.data(), picture + descriptionSize, payload - descriptionSize);

			prepareImage(*image, host().version());
		} else if (!pictureAtom && host().version() >= kVersion4_12) {
			readReferencedImage(atom, *image);
		}

		byte raw[8];
		const QuickTime::AtomContainer::Atom registration = _key.findChild(atom, kTagRegistration, 1);
		if (registration && _key.copyData(registration, raw, 8, true) == 8) {
			image->registrationX = (Fixed)READ_BE_UINT32(raw);
			image->registrationY = (Fixed)READ_BE_UINT32(raw + 4);
		}

		const QuickTime::AtomContainer::Atom group = _key.findChild(atom, kTagGroup, 1);
		if (group && _key.copyData(group, raw, 4) == 4)
			image->flags = READ_BE_UINT32(raw);

		const QuickTime::AtomContainer::Atom defaultImage = _key.findChild(atom, kTagDefaultImage, 1);
		int16 value = 0;
		if (defaultImage && readInt16(_key, defaultImage, value))
			image->defaultImage = value;

		_images.push_back(image);
	}
}

// The matrix that draws a sprite: the matrix that it was given, moved so that the registration
// point of its image is the one that it places, and through the matrix of the track when the
// sprites follow it
Matrix SpriteMediaHandler::drawMatrixOf(const SpriteRecord &record, const Matrix &given) const {
	Matrix matrix;
	matrixIdentity(matrix);

	if (record.imageIndex > 0 && (uint)record.imageIndex < _images.size() && _images[record.imageIndex])
		matrixTranslate(matrix, -_images[record.imageIndex]->registrationX, -_images[record.imageIndex]->registrationY);

	matrixConcat(given, matrix);

	if (_properties.scaleSprites) {
		matrixConcat(host().displayMatrix(), matrix);
		matrixTranslate(matrix, -(Fixed)((uint32)_origin.x << 16), -(Fixed)((uint32)_origin.y << 16));
	}

	return matrix;
}

void SpriteMediaHandler::pushMatrix(SpriteRecord &record) {
	_world->setMatrix(record.sprite, drawMatrixOf(record, record.matrix));
}

ComponentResult SpriteMediaHandler::createSprites() {
	_records.clear();

	const uint count = _key.countChildren(0, kTagSprite);
	for (uint index = 1; index <= count; index++) {
		int32 id = 0;
		const QuickTime::AtomContainer::Atom owner = _key.findChild(0, kTagSprite, index, &id);

		SpriteRecord record;
		record.id = id;
		record.imageIndex = 0;
		record.shownImage = 0;
		record.flags = 0;
		record.visible = false;
		record.visibleByte = 0;
		record.actionHandlerId = 0;
		record.layer = 0;
		record.mode.mode = kDefaultMode;
		record.overrideImage = 0;
		record.overrideVisible = 0;
		record.overrideLayer = 0;
		matrixIdentity(record.matrix);
		matrixIdentity(record.overrideMatrix);
		record.overrideMode.mode = kDefaultMode;
		record.sprite = nullptr;
		record.hasBehavior = _key.findChild(owner, kTagBehavior, 1) != 0;
		record.mouseDown = false;
		record.mouseInside = false;

		byte handlerBytes[4];
		const QuickTime::AtomContainer::Atom handlerAtom = _key.findChild(owner, kAtomActionHandler, 1);
		if (handlerAtom && _key.copyData(handlerAtom, handlerBytes, sizeof(handlerBytes)) == (int)sizeof(handlerBytes))
			record.actionHandlerId = (int32)READ_BE_UINT32(handlerBytes);

		// The value that a source gives counts before the one in the sample, and stays as if the
		// host had set it
		const InputValue *input = inputValueFor(kSpriteInputVisible, id);
		QuickTime::AtomContainer::Atom atom = _key.findChild(owner, kAtomVisible, 1);
		if (input) {
			record.visible = (input->value & 0xFF) != 0;
			record.visibleByte = (byte)input->value;
			record.overrideVisible = input->value;
			record.flags |= overrideBit(kPropVisible);
		} else if (atom) {
			int16 value = 0;
			if (readInt16(_key, atom, value)) {
				record.visible = (value & 0xFF) != 0;
				record.visibleByte = (byte)value;
			}
		}

		input = inputValueFor(kSpriteInputLayer, id);
		atom = _key.findChild(owner, kAtomLayer, 1);
		if (input) {
			record.layer = input->value;
			record.overrideLayer = input->value;
			record.flags |= overrideBit(kPropLayer);
		} else if (atom) {
			readInt16(_key, atom, record.layer);
		}

		input = inputValueFor(kSpriteInputGraphicsMode, id);
		atom = _key.findChild(owner, kAtomGraphicsMode, 1);
		if (input) {
			record.mode = input->mode;
			record.overrideMode = input->mode;
			record.flags |= overrideBit(kPropMode);
		} else if (atom) {
			readMode(_key, atom, record.mode);
		}

		input = inputValueFor(kSpriteInputImageIndex, id);
		atom = _key.findChild(owner, kAtomImageIndex, 1);
		int16 imageIndex = 0;
		if (input) {
			imageIndex = input->value;
			record.overrideImage = input->value;
			record.flags |= overrideBit(kPropImage);
		} else if (atom) {
			readInt16(_key, atom, imageIndex);
		}

		record.imageIndex = imageIndex;
		record.shownImage = isReady(imageIndex) ? imageIndex : 0;

		input = inputValueFor(kSpriteInputMatrix, id);
		atom = _key.findChild(owner, kAtomMatrix, 1);
		if (input) {
			record.matrix = input->matrix;
			record.overrideMatrix = input->matrix;
			record.flags |= overrideBit(kPropMatrix);
		} else if (atom) {
			readMatrix(_key, atom, record.matrix);
		}

		const SpriteImagePtr image = record.shownImage ? _images[record.shownImage] : SpriteImagePtr();
		record.sprite = _world->newSprite(image, drawMatrixOf(record, record.matrix), record.visible, record.layer, record.mode);
		_records.push_back(record);
	}

	return kNoErr;
}

SpriteMediaHandler::SpriteRecord *SpriteMediaHandler::findRecord(int32 spriteId) {
	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].id == spriteId)
			return &_records[i];
	}

	return nullptr;
}

const SpriteMediaHandler::SpriteRecord *SpriteMediaHandler::findRecord(int32 spriteId) const {
	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].id == spriteId)
			return &_records[i];
	}

	return nullptr;
}

int32 SpriteMediaHandler::spriteIdAt(uint index) const {
	return index < _records.size() ? _records[index].id : 0;
}

int SpriteMediaHandler::spriteIndexOf(int32 spriteId) const {
	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].id == spriteId)
			return (int)i;
	}

	return -1;
}

ComponentResult SpriteMediaHandler::spriteName(int32 spriteId, byte *name) const {
	if (!spriteId || !name)
		return kParamErr;

	if (!findRecord(spriteId))
		return kNoErr;

	name[0] = 0;
	const AtomContainer::Atom sprite = _key.findChildById(0, SpriteFormat::kTagSprite, spriteId);
	const AtomContainer::Atom atom = _key.findChild(sprite, MKTAG('n', 'a', 'm', 'e'), 1);
	if (!atom)
		return kNoErr;

	return _key.copyData(atom, name, 256, true) < 0 ? (ComponentResult)kParamErr : (ComponentResult)kNoErr;
}

ComponentResult SpriteMediaHandler::spriteMatrix(int32 spriteId, Matrix &matrix) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	matrix = record->matrix;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteImageIndex(int32 spriteId, int16 &imageIndex) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	imageIndex = record->imageIndex;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteVisible(int32 spriteId, bool &visible) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	visible = record->visible;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteLayer(int32 spriteId, int16 &layer) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	layer = record->layer;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteGraphicsMode(int32 spriteId, GraphicsMode &mode) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	mode = record->mode;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteVisibleByte(int32 spriteId, byte &visible) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	visible = record->visibleByte;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteImageSize(int32 spriteId, int16 &width, int16 &height) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	if (!record->shownImage || !_images[record->shownImage])
		return kParamErr;

	const SampleDescription &description = _images[record->shownImage]->description;
	width = (int16)description.video.width;
	height = (int16)description.video.height;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::spriteActionHandler(int32 spriteId, int32 &handlerId) const {
	const SpriteRecord *record = findRecord(spriteId);
	if (!record)
		return kInvalidSpriteId;

	handlerId = record->actionHandlerId;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::setSpriteMatrix(int32 spriteId, const Matrix &matrix) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropMatrix, true, &matrix, 0, nullptr);
}

ComponentResult SpriteMediaHandler::setSpriteImageIndex(int32 spriteId, int16 imageIndex) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropImage, true, nullptr, imageIndex, nullptr);
}

ComponentResult SpriteMediaHandler::setSpriteVisible(int32 spriteId, bool visible) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropVisible, true, nullptr, visible ? 1 : 0, nullptr);
}

ComponentResult SpriteMediaHandler::setSpriteLayer(int32 spriteId, int16 layer) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropLayer, true, nullptr, layer, nullptr);
}

ComponentResult SpriteMediaHandler::setSpriteGraphicsMode(int32 spriteId, const GraphicsMode &mode) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropMode, true, nullptr, 0, &mode);
}

ComponentResult SpriteMediaHandler::setSpriteVisibleValue(int32 spriteId, int16 value) {
	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kInvalidSpriteId;

	return setProperty(*record, kPropVisible, true, nullptr, value, nullptr);
}

ComponentResult SpriteMediaHandler::newSprite(const NewSprite &sprite) {
	int32 spriteId = sprite.spriteId;

	if (spriteId == 0) {
		// The ID is the number after the sprites that the track has. The original asks again while that one is
		// taken, and is told the same each time: a track in that state does not come back from the action
		do {
			spriteId = (int32)_records.size() + 1;
		} while (findRecord(spriteId));
	} else if (findRecord(spriteId)) {
		return kDuplicateSpriteId;
	}

	if (!_world)
		return kParamErr;

	SpriteRecord record;
	record.id = spriteId;
	record.imageIndex = sprite.imageIndex;
	record.shownImage = isReady(sprite.imageIndex) ? sprite.imageIndex : 0;
	record.flags = 0;
	record.visible = (byte)sprite.visible != 0;
	record.visibleByte = (byte)sprite.visible;
	record.actionHandlerId = sprite.actionHandlerId;
	record.layer = sprite.layer;
	record.mode = sprite.mode;
	record.matrix = sprite.matrix;
	record.overrideImage = 0;
	record.overrideVisible = 0;
	record.overrideLayer = 0;
	matrixIdentity(record.overrideMatrix);
	record.overrideMode.mode = kDefaultMode;

	const SpriteImagePtr image = record.shownImage ? _images[record.shownImage] : SpriteImagePtr();
	record.sprite = _world->newSprite(image, drawMatrixOf(record, record.matrix), record.visible, record.layer, record.mode);
	_records.push_back(record);
	return kNoErr;
}

// The keyboard has the sprites of a track to itself when the track has any
ComponentResult SpriteMediaHandler::keyFocusAccepted(int32 objectId, byte &accepted) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	accepted = _records.size() > 0;
	return kNoErr;
}

// A sprite that has the focus holds the mouse; taking the focus away lets the mouse go, and a sprite that is not there leaves the
// sprite that held it as it was
ComponentResult SpriteMediaHandler::setKeyFocus(int32 objectId, bool focused) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	if (!focused)
		_mouseCaptureSpriteId = 0;
	else if (spriteIndexOf(objectId) >= 0)
		_mouseCaptureSpriteId = objectId;

	return kNoErr;
}

// The next sprite after the one that has the focus, in the order they were made in, or the first when none has it; the last
// one is followed by none. Going back it is the previous one, and the last when none has the focus.
ComponentResult SpriteMediaHandler::navigateKeyFocus(bool backwards, int32 &objectId) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	const int count = (int)_records.size();
	if (backwards) {
		if (!objectId) {
			if (count)
				objectId = spriteIdAt((uint)count - 1);

			return kNoErr;
		}

		const int index = spriteIndexOf(objectId) + 1;
		if (index > 1) {
			objectId = spriteIdAt((uint)index - 2);
			return kNoErr;
		}
	} else {
		if (!objectId) {
			if (count)
				objectId = spriteIdAt(0);

			return kNoErr;
		}

		const int index = spriteIndexOf(objectId) + 1;
		if (index && index != count) {
			objectId = spriteIdAt((uint)index);
			return kNoErr;
		}
	}

	objectId = 0;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::disposeSprite(int32 spriteId) {
	const int index = spriteIndexOf(spriteId);
	if (index < 0)
		return kInvalidSpriteIndex;

	if (_records[index].sprite && _world)
		_world->disposeSprite(_records[index].sprite);

	_records.remove_at((uint)index);
	return kNoErr;
}

ComponentResult SpriteMediaHandler::actionVariable(int32 variableId, float &value) const {
	if (!variableId)
		return kParamErr;

	value = 0.0f;

	// The store is made by the first variable that is set
	if (_variables.empty())
		return kNoErr;

	const WiredValue *variable = lookupVariable(variableId);
	if (!variable)
		return kAtomErrCannotFind;

	value = variable->isText ? wiredTextToNumber(variable->text) : variable->number;
	return kNoErr;
}

ComponentResult SpriteMediaHandler::actionVariableText(int32 variableId, bool &isText, Common::String &text) const {
	if (!variableId)
		return kParamErr;

	isText = false;
	text.clear();

	const WiredValue *variable = lookupVariable(variableId);
	if (!variable)
		return kAtomErrCannotFind;

	isText = variable->isText;
	text = isText ? variable->text : wiredFormatFloat(variable->number, host().version());
	return kNoErr;
}

ComponentResult SpriteMediaHandler::setActionVariable(int32 variableId, float value) {
	if (!variableId)
		return kParamErr;

	WiredValue variable;
	variable.number = value;
	_variables.setVal(variableId, variable);
	return kNoErr;
}

ComponentResult SpriteMediaHandler::setActionVariableToText(int32 variableId, const Common::String &text) {
	if (!variableId)
		return kParamErr;

	WiredValue variable;
	variable.isText = true;
	variable.text = text;
	_variables.setVal(variableId, variable);
	return kNoErr;
}

const WiredValue *SpriteMediaHandler::lookupVariable(int32 variableId) const {
	Common::HashMap<int32, WiredValue>::const_iterator found = _variables.find(variableId);
	return found == _variables.end() ? nullptr : &found->_value;
}

ComponentResult SpriteMediaHandler::imageRegistrationPoint(int16 imageIndex, Fixed &x, Fixed &y) const {
	if (imageIndex < 1 || (uint)imageIndex >= _images.size())
		return kParamErr;

	x = _images[imageIndex]->registrationX;
	y = _images[imageIndex]->registrationY;
	return kNoErr;
}

// The inputs

void SpriteMediaHandler::defineInput(uint32 input, SpriteInputKind kind, int32 spriteId) {
	for (uint i = 0; i < _inputs.size(); i++) {
		if (_inputs[i].input == input) {
			_inputs[i].kind = kind;
			_inputs[i].spriteId = spriteId;
			return;
		}
	}

	InputDefinition definition;
	definition.input = input;
	definition.kind = kind;
	definition.spriteId = spriteId;
	_inputs.push_back(definition);
}

const SpriteMediaHandler::InputValue *SpriteMediaHandler::inputValueFor(SpriteInputKind kind, int32 spriteId) const {
	for (uint i = 0; i < _inputValues.size(); i++) {
		if (_inputValues[i].kind == kind && _inputValues[i].spriteId == spriteId)
			return &_inputValues[i];
	}

	return nullptr;
}

ComponentResult SpriteMediaHandler::setInput(uint32 input, bool present, const Matrix *matrix, const GraphicsMode *mode, int16 value) {
	const InputDefinition *definition = nullptr;
	for (uint i = 0; i < _inputs.size(); i++) {
		if (_inputs[i].input == input)
			definition = &_inputs[i];
	}

	if (!definition)
		return kInvalidSpriteId;

	const SpriteInputKind kind = definition->kind;
	const int32 spriteId = definition->spriteId;

	// The value is kept for the sprites that a later key sample makes
	uint place = _inputValues.size();
	for (uint i = 0; i < _inputValues.size(); i++) {
		if (_inputValues[i].kind == kind && _inputValues[i].spriteId == spriteId)
			place = i;
	}

	if (present) {
		InputValue stored;
		stored.kind = kind;
		stored.spriteId = spriteId;
		matrixIdentity(stored.matrix);
		stored.value = value;
		if (matrix)
			stored.matrix = *matrix;

		if (mode)
			stored.mode = *mode;

		if (place < _inputValues.size())
			_inputValues[place] = stored;
		else
			_inputValues.push_back(stored);
	} else if (place < _inputValues.size()) {
		_inputValues.remove_at(place);
	}

	SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return kNoErr;

	Property property;
	switch (kind) {
	case kSpriteInputMatrix:
		property = kPropMatrix;
		break;
	case kSpriteInputGraphicsMode:
		property = kPropMode;
		break;
	case kSpriteInputImageIndex:
		property = kPropImage;
		break;
	case kSpriteInputLayer:
		property = kPropLayer;
		break;
	default:
		property = kPropVisible;
		break;
	}

	if (present)
		return setProperty(*record, property, true, matrix, value, mode);

	return removeOverride(*record, property);
}

ComponentResult SpriteMediaHandler::setInputMatrix(uint32 input, const Matrix *value) {
	return setInput(input, value != nullptr, value, nullptr, 0);
}

ComponentResult SpriteMediaHandler::setInputGraphicsMode(uint32 input, const GraphicsMode *value) {
	return setInput(input, value != nullptr, nullptr, value, 0);
}

ComponentResult SpriteMediaHandler::setInputValue(uint32 input, const int16 *value) {
	return setInput(input, value != nullptr, nullptr, nullptr, value ? *value : 0);
}

ComponentResult SpriteMediaHandler::setInputData(int32 inputIndex, const byte *data, uint32 size) {
	const uint32 input = (uint32)inputIndex;

	SpriteInputKind kind = kSpriteInputVisible;
	bool known = false;
	for (uint i = 0; i < _inputs.size(); i++) {
		if (_inputs[i].input == input) {
			kind = _inputs[i].kind;
			known = true;
		}
	}

	// The inputs that are not of the sprites are the ones of every track
	if (!known)
		return GenericMediaHandler::setInputData(inputIndex, data, size);

	if (kind == kSpriteInputImage)
		return setVideoInput(input, data, size);

	if (!data)
		return setInput(input, false, nullptr, nullptr, 0);

	if (kind == kSpriteInputMatrix) {
		if (size < sizeof(Matrix))
			return kParamErr;

		Matrix matrix;
		memcpy(&matrix, data, sizeof(Matrix));
		return setInput(input, true, &matrix, nullptr, 0);
	}

	if (kind == kSpriteInputGraphicsMode) {
		if (size < 10)
			return kParamErr;

		int32 mode;
		uint16 color[3];
		memcpy(&mode, data, 4);
		memcpy(color, data + 4, sizeof(color));

		GraphicsMode value;
		value.mode = (uint16)mode;
		for (uint i = 0; i < 3; i++)
			value.opColor[i] = color[i];

		return setInput(input, true, nullptr, &value, 0);
	}

	if (size < 2)
		return kParamErr;

	int16 value;
	memcpy(&value, data, 2);
	return setInput(input, true, nullptr, nullptr, value);
}

// The pictures that a video track gives are the image of the number that the input names: the
// sprites that show it are given the new picture, and go back to the image of the sample when the
// track gives none
ComponentResult SpriteMediaHandler::setVideoInput(uint32 input, const byte *data, uint32 size) {
	int16 imageIndex = 0;
	for (uint i = 0; i < _inputs.size(); i++) {
		if (_inputs[i].input == input)
			imageIndex = (int16)_inputs[i].spriteId;
	}

	VideoImage *entry = nullptr;
	for (uint i = 0; i < _videoImages.size(); i++) {
		if (_videoImages[i].input == input)
			entry = &_videoImages[i];
	}

	if (!entry) {
		VideoImage added;
		added.input = input;
		added.imageIndex = imageIndex;
		_videoImages.push_back(added);
		entry = &_videoImages.back();
	}

	if (!data) {
		if (entry->active) {
			entry->active = false;
			entry->latest.reset();
			useVideoImage(*entry, entry->own);
		}

		return kNoErr;
	}

	if (size < kImageHeaderSize)
		return kParamErr;

	uint32 header[4];
	memcpy(header, data, sizeof(header));
	const uint32 depth = header[3];
	if (depth != 8 && depth != 16 && depth != 24 && depth != 32)
		return kParamErr;

	const uint32 paletteBytes = depth == 8 ? kImagePaletteSize : 0;
	if (!header[0] || !header[1] || header[0] > 0x4000 || header[1] > 0x4000 ||
			size < kImageHeaderSize + paletteBytes + imageRowBytes(header[0], depth) * header[1])
		return kParamErr;

	if (imageIndex < 1)
		return kInvalidImageIndex;

	if ((uint)imageIndex >= _images.size())
		_images.resize((uint)imageIndex + 1);

	SpriteImagePtr image(new SpriteImage());
	image->description.kind = kMediaVideo;
	image->description.format = MKTAG('r', 'a', 'w', ' ');
	image->description.video.width = (uint16)header[0];
	image->description.video.height = (uint16)header[1];
	image->description.video.depth = (uint16)depth;
	image->description.video.hRes = 0x480000;
	image->description.video.vRes = 0x480000;
	image->description.video.frameCount = 1;

	// An indexed picture comes with the colour table of its track
	if (depth == 8) {
		const byte *colors = data + kImageHeaderSize;
		ColorTable &table = image->description.video.colorTable;
		table.seed = header[2];
		for (uint i = 0; i < 256; i++) {
			ColorTableEntry color;
			color.value = (uint16)i;
			color.red = (uint16)(colors[i * 3] * 0x101);
			color.green = (uint16)(colors[i * 3 + 1] * 0x101);
			color.blue = (uint16)(colors[i * 3 + 2] * 0x101);
			table.entries.push_back(color);
		}

		image->description.video.clutId = 0;
		image->description.video.hasColorTable = true;
	}

	image->data.resize(imageRowBytes(header[0], depth) * header[1]);
	memcpy(image->data.data(), data + kImageHeaderSize + paletteBytes, image->data.size());
	image->ready = true;

	// 3.0 copies the picture into one of its own that has the same colour table, through the
	// inverse table of that table, which gives the colours of a cell the same entry
	if (depth == 8 && host().version() < kVersion4_12) {
		IndexedDevice device(host().version());
		device.setPalette(8, data + kImageHeaderSize, 256);

		for (uint i = 0; i < image->data.size(); i++) {
			const byte *rgb = data + kImageHeaderSize + image->data[i] * 3;
			image->data[i] = device.entryOf(rgb[0], rgb[1], rgb[2]);
		}
	}

	// What the sample says of the image stays: where its registration point is
	if (!entry->active)
		entry->own = _images[imageIndex];

	if (entry->own) {
		image->registrationX = entry->own->registrationX;
		image->registrationY = entry->own->registrationY;
		image->flags = entry->own->flags;
		image->defaultImage = entry->own->defaultImage;
	}

	entry->active = true;
	entry->latest = image;
	useVideoImage(*entry, image);
	return kNoErr;
}

// Put an image in the place of the one of the input, and give it to the sprites that show it
void SpriteMediaHandler::useVideoImage(VideoImage &entry, const SpriteImagePtr &image) {
	if ((uint)entry.imageIndex >= _images.size())
		return;

	_images[entry.imageIndex] = image;
	if (!_world)
		return;

	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].imageIndex == entry.imageIndex && _records[i].sprite)
			setRecordImage(_records[i], entry.imageIndex, true);
	}
}

// A key sample brings its own images: the ones that video tracks make are put back
void SpriteMediaHandler::applyVideoImages() {
	for (uint i = 0; i < _videoImages.size(); i++) {
		VideoImage &entry = _videoImages[i];
		if (!entry.active || !entry.latest || (uint)entry.imageIndex >= _images.size())
			continue;

		entry.own = _images[entry.imageIndex];
		if (entry.own) {
			entry.latest->registrationX = entry.own->registrationX;
			entry.latest->registrationY = entry.own->registrationY;
		}

		_images[entry.imageIndex] = entry.latest;
	}
}

// Hit tests

Matrix SpriteMediaHandler::worldMatrix() const {
	if (!_properties.scaleSprites)
		return drawMatrix();

	// The sprites made their own way through the matrix: the picture is where the track is
	Matrix matrix;
	matrixIdentity(matrix);
	matrixTranslate(matrix, (Fixed)((uint32)_origin.x << 16), (Fixed)((uint32)_origin.y << 16));
	return matrix;
}

ComponentResult SpriteMediaHandler::hitTestSprites(int x, int y, uint32 flags, int32 &spriteId) {
	spriteId = 0;
	if (!(flags & (kSpriteHitBounds | kSpriteHitImage)))
		return kParamErr;

	if (!_world)
		return kNoErr;

	// the points of the movie are what the world is asked about, whatever the flags
	Fixed point[2] = {(Fixed)((uint32)x << 16), (Fixed)((uint32)y << 16)};
	Matrix inverse;
	matrixInverse(_properties.scaleSprites ? worldMatrix() : host().displayMatrix(), inverse);
	transformPoints(inverse, point, 1);

	Sprite *hit = _world->hitTest(point[0], point[1], flags);
	if (!hit)
		return kNoErr;

	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].sprite == hit)
			spriteId = _records[i].id;
	}

	return kNoErr;
}

ComponentResult SpriteMediaHandler::hitTestSpritesInTrack(int x, int y, uint32 flags, int32 &spriteId) {
	spriteId = 0;
	if (!_world)
		return kNoErr;

	// The picture of a track whose sprites follow its matrix starts at the top left of the area that the track covers
	if (_properties.scaleSprites) {
		x -= _origin.x;
		y -= _origin.y;
	}

	Sprite *hit = _world->hitTest((Fixed)((uint32)x << 16), (Fixed)((uint32)y << 16), flags);
	if (!hit)
		return kNoErr;

	for (uint i = 0; i < _records.size(); i++) {
		if (_records[i].sprite == hit)
			spriteId = _records[i].id;
	}

	return kNoErr;
}

ComponentResult SpriteMediaHandler::hitTestSprite(int32 spriteId, int x, int y, uint32 flags, bool &hit) {
	hit = false;
	if (!(flags & (kSpriteHitBounds | kSpriteHitImage)))
		return kParamErr;

	const SpriteRecord *record = findRecord(spriteId);
	if (!record || !_world)
		return record ? (ComponentResult)kNoErr : (ComponentResult)kInvalidSpriteId;

	Fixed point[2] = {(Fixed)((uint32)x << 16), (Fixed)((uint32)y << 16)};
	if (flags & kSpriteHitInDisplayCoordinates) {
		Matrix inverse;
		matrixInverse(_properties.scaleSprites ? worldMatrix() : host().displayMatrix(), inverse);
		transformPoints(inverse, point, 1);
	}

	hit = _world->hitsSprite(record->sprite, point[0], point[1], flags);

	// The codec that draws the image tests it too, and what it answers is the answer
	bool answer = false;
	if (hit && (flags & kSpriteHitImage) && _world->testWithCodec(record->sprite, point[0], point[1], flags, answer))
		hit = answer;

	return kNoErr;
}

// The display of the track

void SpriteMediaHandler::displayStateChanged(bool matrix, bool clip) {
	GenericMediaHandler::displayStateChanged(matrix, clip);

	if (!_world)
		return;

	// The sprites of a track that follows its matrix were made through it
	if (matrix && _properties.scaleSprites && !matrixEqual(_builtWith, host().displayMatrix())) {
		Common::Array<SpriteRecord> kept = _records;
		disposeWorld();
		_records = kept;
		for (uint i = 0; i < _records.size(); i++)
			_records[i].sprite = nullptr;

		return;
	}

	_world->invalidate();
}

ComponentResult SpriteMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;

	// At the end of the segment the handler finds the sample of the tick before by itself, whatever
	// the task found
	if (flags & kTaskAtEnd)
		mediaTime = host().movieToMediaTime(taskTime() - 1);

	if (mediaTime == -1) {
		// There is no sample at this time: the sprites go until there is one
		if (_world && !_records.empty())
			disposeSprites();

		_displayedSample = -1;
		_lastMediaTime = -1;
		_keySample = -1;
		_hasDelta = false;
		idleEvents(flags, result);
		return kNoErr;
	}

	const ComponentResult error = serviceSample(mediaTime);
	if (error != kNoErr)
		return error;

	if (_frameLoaded)
		frameLoaded();

	if (!_world) {
		idleEvents(flags, result);
		return kNoErr;
	}

	// From 4.1.2 the movie asks a track for its events without drawing
	if (host().version() < kVersion4_12 || !(flags & kTaskFlagNoDraw)) {
		if (flags & kTaskForce)
			_world->invalidate();

		if (flags & kTaskReportOnly) {
			if (_world->isDirty())
				result |= kResultDue;

			return kNoErr;
		}

		if (_world->render()) {
			// A track that has a layer of its own is drawn plain into it; the layer is put into the
			// movie with the mode and the clip of the track
			const bool ownLayer = target && target != host().compositor().composite();
			const GraphicsMode mode = ownLayer ? GraphicsMode() : host().graphicsMode();
			if (_world->drawsFirstPictureAgain(worldMatrix(), mode)) {
				_world->invalidate();
				_world->render();
			}

			_world->compose(worldMatrix(), ownLayer ? nullptr : host().displayClip(), mode, target);
			result |= kResultDrew;
		}
	}

	idleEvents(flags, result);
	return kNoErr;
}

MediaHandlerComponent *createSpriteHandlerComponent(const MediaServices &services) {
	return new SpriteHandlerComponent();
}

} // End of namespace QuickTimeModern

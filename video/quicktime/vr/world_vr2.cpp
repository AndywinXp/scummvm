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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/vr/numerics.h"

#include "video/quicktime/vr/world_loader.h"
#include "video/quicktime/vr/world_reader.h"

/**
 * @file
 * The reader of the second file format: a track with the world and the node
 * info, a panorama or object track with the sample of every node, and image
 * tracks with the pictures. The samples are atom containers.
 */

namespace QuickTimeVr {

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

const QuickTime::OSType kMediaWorld = MKTAG('q', 't', 'v', 'r');
const QuickTime::OSType kMediaPanorama = MKTAG('p', 'a', 'n', 'o');
const QuickTime::OSType kMediaObject = MKTAG('o', 'b', 'j', 'e');
const QuickTime::OSType kReferenceImage = MKTAG('i', 'm', 'g', 't');
const QuickTime::OSType kReferenceHotSpot = MKTAG('h', 'o', 't', 't');

const QuickTime::OSType kAtomWorldHeader = MKTAG('v', 'r', 's', 'c');
const QuickTime::OSType kAtomImagingParent = MKTAG('i', 'm', 'g', 'p');
const QuickTime::OSType kAtomPanoramaImaging = MKTAG('i', 'm', 'p', 'n');
const QuickTime::OSType kAtomCursorParent = MKTAG('v', 'r', 'c', 'p');
const QuickTime::OSType kAtomNodeParent = MKTAG('v', 'r', 'n', 'p');
const QuickTime::OSType kAtomNodeId = MKTAG('v', 'r', 'n', 'i');
const QuickTime::OSType kAtomNodeLocation = MKTAG('n', 'l', 'o', 'c');
const QuickTime::OSType kAtomNodeHeader = MKTAG('n', 'd', 'h', 'd');
const QuickTime::OSType kAtomHotSpotParent = MKTAG('h', 's', 'p', 'a');
const QuickTime::OSType kAtomHotSpot = MKTAG('h', 'o', 't', 's');
const QuickTime::OSType kAtomHotSpotInfo = MKTAG('h', 's', 'i', 'n');
const QuickTime::OSType kAtomLink = MKTAG('l', 'i', 'n', 'k');
const QuickTime::OSType kAtomPanoramaSample = MKTAG('p', 'd', 'a', 't');
const QuickTime::OSType kAtomPanConstraint = MKTAG('p', 'c', 'o', 'n');
const QuickTime::OSType kAtomTiltConstraint = MKTAG('t', 'c', 'o', 'n');
const QuickTime::OSType kAtomFovConstraint = MKTAG('f', 'c', 'o', 'n');
const QuickTime::OSType kAtomCubicView = MKTAG('c', 'u', 'v', 'w');
const QuickTime::OSType kAtomCubicFaces = MKTAG('c', 'u', 'f', 'a');
const QuickTime::OSType kAtomObjectSample = MKTAG('o', 'b', 'j', 'i');
const QuickTime::OSType kAtomObjectImageTrack = MKTAG('i', 'm', 't', 'r');
const QuickTime::OSType kAtomObjectHotSpotTrack = MKTAG('h', 's', 't', 'r');

const QuickTime::OSType kTypeVerticalCylinder = MKTAG('v', 'c', 'y', 'l');
const QuickTime::OSType kTypeCube = MKTAG('c', 'u', 'b', 'e');

// The sizes of the records, in bytes
const uint32 kWorldHeaderSize = 12;
const uint32 kImagingSize = 24;
const uint32 kNodeLocationSize = 12;
const uint32 kNodeHeaderSize = 20;
const uint32 kHotSpotInfoSize = 60;
const uint32 kLinkSize = 56;
const uint32 kPanoramaSampleSize = 84;
const uint32 kLimitSize = 8;
const uint32 kCubicViewSize = 36;
const uint32 kCubicFaceSize = 32;
const uint32 kObjectSampleSize = 88;
const uint32 kTrackReferenceSize = 10;

const uint32 kFlagHorizontal = 1;
const uint32 kFlagCubic = 2;

// The imaging modes that a node can set properties for
const uint32 kModeStatic = 1;
const uint32 kModeMotion = 2;
const uint32 kModeAll = 100;

// The bits of the valid flags of a link
const uint32 kLinkValidFieldOfView = 4;

class Vr2Loader : public WorldLoader {
public:
	Vr2Loader(MovieSource &source, QuickTime::Version version) : _source(source), _version(version), _worldTrack(nullptr), _panoramaTrack(nullptr),
		_objectTrack(nullptr) {}

	bool readWorld(WorldHeader &header, int32 &error) override;
	int32 loadNode(const NodeEntry &entry, NodeData &data) override;
	bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const override;

private:
	bool folded() const { return _version >= QuickTime::kVersion5_02; }

	const QuickTime::TrackInfo *findNodeTrack(QuickTime::OSType mediaType, bool enabledOnly) const;
	bool readSampleContainer(const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime, QuickTime::AtomContainer &container) const;
	void readNodeTable(WorldHeader &header) const;
	void readImaging(WorldHeader &header) const;
	void applyImaging(ImagingSettings &settings, const byte *data) const;

	int32 readNodeInfo(const QuickTime::AtomContainer &info, NodeData &data) const;
	bool readHotSpot(const QuickTime::AtomContainer &info, Atom hotSpot, Atom list, HotSpot &spot) const;
	void readLink(const QuickTime::AtomContainer &info, Atom hotSpot, HotSpot &spot) const;

	int32 loadPanorama(const NodeEntry &entry, NodeData &data) const;
	void readLimits(const QuickTime::AtomContainer &sample, PanoramaSample &out) const;
	int32 readCube(const QuickTime::AtomContainer &sample, PanoramaAngles &angles, PanoramaSample &out) const;
	bool readTileSets(const NodeEntry &entry, uint32 imageReference, uint32 hotSpotReference, const uint32 *sizes, bool vertical, PanoramaSample &out) const;

	int32 loadObject(const NodeEntry &entry, NodeData &data) const;
	bool startsWithinObject(const QuickTime::TrackInfo &hotSpots, QuickTime::TimeValue start) const;
	bool readTrackReference(const QuickTime::AtomContainer &sample, QuickTime::OSType atomType, QuickTime::OSType referenceType, uint32 &index) const;

	MovieSource &_source;
	QuickTime::Version _version;
	const QuickTime::TrackInfo *_worldTrack;
	const QuickTime::TrackInfo *_panoramaTrack;
	const QuickTime::TrackInfo *_objectTrack;
	QuickTime::AtomContainer _world;
};

bool Vr2Loader::readWorld(WorldHeader &header, int32 &error) {
	error = kErrBadNodeData;

	_worldTrack = _source.findTrack(kMediaWorld);
	if (!_worldTrack)
		return false;

	// The world is the data of the sample description of the first sample, after the header of the
	// description
	const QuickTime::SampleTable &samples = _worldTrack->media.samples;
	QuickTime::SampleLocation location;
	const QuickTime::SampleDescription *description = samples.description(samples.sampleLocation(0, location) ? location.descriptionId : 1);
	if (!description)
		return false;

	if (description->format != kMediaWorld) {
		error = kErrInvalidNodeType;
		return false;
	}

	if (!_world.load(description->data.data(), description->data.size()))
		return false;

	_panoramaTrack = findNodeTrack(kMediaPanorama, true);
	_objectTrack = findNodeTrack(kMediaObject, false);

	uint32 size = 0;
	Atom worldHeader = _world.findChildById(0, kAtomWorldHeader, 1);
	const byte *data = worldHeader ? _world.dataOf(worldHeader, size) : nullptr;
	if (!data || size < kWorldHeaderSize)
		return false;

	RecordReader reader(data, size);
	uint16 majorVersion = reader.u16();
	reader.skip(6);
	header.defaultNodeId = reader.u32();
	if (majorVersion < 2) {
		error = kErrBadVersion;
		return false;
	}

	readNodeTable(header);
	if (header.nodes.empty())
		return false;

	readImaging(header);
	error = kErrNone;
	return true;
}

bool Vr2Loader::readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const {
	const Atom parent = _world.findChildById(0, kAtomCursorParent, 1);
	if (!parent)
		return false;

	const Atom atom = _world.findChildById(parent, type, id);
	if (!atom)
		return false;

	uint32 size = 0;
	const byte *bytes = _world.dataOf(atom, size);
	if (!bytes || size == 0)
		return false;

	data.resize(size);
	memcpy(data.data(), bytes, size);
	return true;
}

void Vr2Loader::readNodeTable(WorldHeader &header) const {
	Atom list = _world.findChildById(0, kAtomNodeParent, 1);
	if (!list)
		return;

	// The nodes are the sync samples of the track of the world, in the order of the list
	Common::Array<QuickTime::TimeValue> starts;
	syncSampleMovieTimes(_source.info(), *_worldTrack, starts);

	uint index = 0;
	for (Atom node = _world.firstChild(list); node; node = _world.nextSibling(node)) {
		if (_world.typeOf(node) != kAtomNodeId)
			continue;

		NodeEntry entry;
		entry.id = (uint32)_world.idOf(node);
		entry.type = kNodeObject;
		entry.startTime = index < starts.size() ? starts[index] : 0;
		index++;

		// A node without a location is an object; a node that is kept in another file starts at 0
		uint32 size = 0;
		Atom locationAtom = _world.findChildById(node, kAtomNodeLocation, 1);
		const byte *location = locationAtom ? _world.dataOf(locationAtom, size) : nullptr;
		if (location && size >= kNodeLocationSize) {
			RecordReader reader(location, size);
			reader.skip(4);
			entry.type = reader.u32();
			if (reader.u32() != 0)
				entry.startTime = 0;
		}

		header.nodes.push_back(entry);
	}
}

void Vr2Loader::readImaging(WorldHeader &header) const {
	Atom parent = _world.findChildById(0, kAtomImagingParent, 1);
	if (!parent)
		return;

	for (Atom atom = _world.firstChild(parent); atom; atom = _world.nextSibling(atom)) {
		uint32 size = 0;
		const byte *data = _world.typeOf(atom) == kAtomPanoramaImaging ? _world.dataOf(atom, size) : nullptr;
		if (!data || size < kImagingSize)
			continue;

		uint32 mode = READ_BE_UINT32(data + 4);
		if (mode == kModeStatic || mode == kModeAll)
			applyImaging(header.staticImaging, data);

		if (mode == kModeMotion || mode == kModeAll)
			applyImaging(header.motionImaging, data);
	}
}

void Vr2Loader::applyImaging(ImagingSettings &settings, const byte *data) const {
	// Each value that the atom says is valid replaces the one that an earlier atom gave
	uint32 valid = READ_BE_UINT32(data + 8) & 7;
	settings.present = true;
	settings.validFlags |= valid;

	if (valid & 1)
		settings.correction = READ_BE_UINT32(data + 12) & 0xFFFF;

	if (valid & 2)
		settings.quality = READ_BE_UINT32(data + 16);

	if (valid & 4)
		settings.directDraw = READ_BE_UINT32(data + 20);
}

// The samples of the nodes are in the first track of the kind: of the panoramas the first that is
// enabled, as the one that the media handler is made for
const QuickTime::TrackInfo *Vr2Loader::findNodeTrack(QuickTime::OSType mediaType, bool enabledOnly) const {
	const QuickTime::MovieInfo &info = _source.info();
	for (uint i = 0; i < info.tracks.size(); i++) {
		if (info.tracks[i].media.type == mediaType && (!enabledOnly || info.tracks[i].enabled()))
			return &info.tracks[i];
	}

	return nullptr;
}

bool Vr2Loader::readSampleContainer(const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime, QuickTime::AtomContainer &container) const {
	uint32 sample;
	if (!sampleAtMovieTime(_source.info(), track, movieTime, sample))
		return false;

	Common::Array<byte> bytes;
	if (!_source.readSample(track, sample, bytes) || bytes.empty())
		return false;

	return container.load(bytes.data(), bytes.size());
}

int32 Vr2Loader::loadNode(const NodeEntry &entry, NodeData &data) {
	QuickTime::AtomContainer info;
	if (!readSampleContainer(*_worldTrack, entry.startTime, info))
		return kErrBadNodeData;

	int32 error = readNodeInfo(info, data);
	if (error != kErrNone)
		return error;

	data.info = info;
	return entry.type == kNodePanorama ? loadPanorama(entry, data) : loadObject(entry, data);
}

int32 Vr2Loader::readNodeInfo(const QuickTime::AtomContainer &info, NodeData &data) const {
	uint32 size = 0;
	Atom header = info.findChildById(0, kAtomNodeHeader, 1);
	const byte *headerData = header ? info.dataOf(header, size) : nullptr;
	if (headerData && size >= kNodeHeaderSize) {
		RecordReader reader(headerData, size);
		reader.skip(12);
		data.name = readStringAtom(info, 0, 0, reader.i32());
	}

	Atom list = info.findChildById(0, kAtomHotSpotParent, 1);
	if (!list)
		return kErrNone;

	for (Atom atom = info.firstChild(list); atom; atom = info.nextSibling(atom)) {
		if (info.typeOf(atom) != kAtomHotSpot)
			continue;

		HotSpot spot;
		if (!readHotSpot(info, atom, list, spot))
			return kErrBadNodeData;

		data.hotSpots.push_back(spot);
	}

	return kErrNone;
}

bool Vr2Loader::readHotSpot(const QuickTime::AtomContainer &info, Atom hotSpot, Atom list, HotSpot &spot) const {
	spot.id = (uint32)info.idOf(hotSpot);
	spot.type = kHotSpotUndefined;

	Atom infoAtom = info.findChildById(hotSpot, kAtomHotSpotInfo, 1);
	if (!infoAtom)
		return true;

	uint32 size = 0;
	const byte *data = info.dataOf(infoAtom, size);
	if (!data || size < kHotSpotInfoSize)
		return false;

	RecordReader reader(data, size);
	uint16 majorVersion = reader.u16();
	reader.u16();

	// The records of the first version of the format say nothing that is used
	if (majorVersion < 2)
		return true;

	spot.type = reader.u32();
	int32 nameId = reader.i32();
	reader.skip(4);
	for (int i = 0; i < 3; i++)
		spot.cursorIds[i] = reader.i32();

	spot.bestPan = degreesToRadians(reader.f32(), folded());
	spot.bestTilt = degreesToRadians(reader.f32(), folded());
	spot.bestFieldOfView = degreesToRadians(reader.f32(), folded());
	spot.bestCenterX = reader.f32();
	spot.bestCenterY = reader.f32();

	int16 top = reader.i16();
	int16 left = reader.i16();
	int16 bottom = reader.i16();
	int16 right = reader.i16();
	spot.bounds = hotSpotRect(top, left, bottom, right);
	spot.flags = reader.u32();

	spot.name = readStringAtom(info, hotSpot, list, nameId);

	if (spot.type == kHotSpotLink) {
		readLink(info, hotSpot, spot);
	} else if (spot.type == kHotSpotUrl) {
		Atom urlAtom = info.findChildById(hotSpot, kHotSpotUrl, 1);
		uint32 urlSize = 0;
		const byte *url = urlAtom ? info.dataOf(urlAtom, urlSize) : nullptr;
		uint32 length = 0;
		while (url && length < urlSize && url[length])
			length++;

		if (url)
			spot.url = Common::String((const char *)url, length);
	}

	return true;
}

void Vr2Loader::readLink(const QuickTime::AtomContainer &info, Atom hotSpot, HotSpot &spot) const {
	Atom linkAtom = info.findChildById(hotSpot, kAtomLink, 1);
	uint32 size = 0;
	const byte *data = linkAtom ? info.dataOf(linkAtom, size) : nullptr;
	if (!data || size < kLinkSize)
		return;

	// Only the part that says where the link goes is kept: the view that the link starts from is
	// not used
	RecordReader reader(data, size);
	reader.skip(4);
	LinkTarget &link = spot.link;
	link.nodeId = reader.u32();
	reader.skip(4 + 5 * 4);
	link.validMask = reader.u32() & 0xFF;
	link.pan = linkDegreesToRadians(reader.f32(), folded());
	link.tilt = linkDegreesToRadians(reader.f32(), folded());
	float fieldOfView = reader.f32();
	link.centerX = reader.f32();
	link.centerY = reader.f32();

	// A link without a field of view keeps the one that the view has, and says that it sets it
	if (fieldOfView < 0.0f || fieldOfView > 0.0f) {
		link.fieldOfView = linkDegreesToRadians(fieldOfView, folded());
	} else {
		link.fieldOfView = 0.0f;
		link.validMask |= kLinkValidFieldOfView;
	}
}

int32 Vr2Loader::loadPanorama(const NodeEntry &entry, NodeData &data) const {
	if (!_panoramaTrack)
		return kErrBadNodeData;

	QuickTime::AtomContainer sample;
	if (!readSampleContainer(*_panoramaTrack, entry.startTime, sample))
		return kErrBadNodeData;

	uint32 size = 0;
	Atom atom = sample.findChildById(0, kAtomPanoramaSample, 1);
	const byte *bytes = atom ? sample.dataOf(atom, size) : nullptr;
	if (!bytes || size < kPanoramaSampleSize)
		return kErrBadNodeData;

	RecordReader reader(bytes, size);
	reader.skip(4);
	uint32 imageReference = reader.u32();
	uint32 hotSpotReference = reader.u32();

	PanoramaAngles angles;
	angles.minPan = reader.f32();
	angles.maxPan = reader.f32();
	angles.minTilt = reader.f32();
	angles.maxTilt = reader.f32();
	angles.minFieldOfView = reader.f32();
	angles.maxFieldOfView = reader.f32();
	angles.defaultPan = reader.f32();
	angles.defaultTilt = reader.f32();
	angles.defaultFieldOfView = reader.f32();

	// The sizes of the image and of the hot spot image: width and height of each
	uint32 sizes[4];
	sizes[0] = reader.u32();
	sizes[1] = reader.u32();
	reader.skip(4);
	sizes[2] = reader.u32();
	sizes[3] = reader.u32();
	reader.skip(4);
	uint32 flags = reader.u32();
	uint32 panoramaType = reader.u32();

	PanoramaSample &out = data.panorama;

	// Which way the image is stored, and whether it is a cube, is told by the type from 5.02 on;
	// before that by the flags
	bool vertical = true;
	if (_version >= QuickTime::kVersion5_02) {
		vertical = panoramaType != 0 ? panoramaType == kTypeVerticalCylinder : (flags & kFlagHorizontal) == 0;
		out.panoramaType = panoramaType;
	} else if (_version >= QuickTime::kVersion4_12) {
		vertical = (flags & kFlagHorizontal) == 0;
	} else if (flags & kFlagHorizontal) {
		return kErrBadNodeData;
	}

	out.cubic = _version >= QuickTime::kVersion5_02 && (panoramaType == kTypeCube || (flags & kFlagCubic) != 0);

	if (out.cubic) {
		int32 error = readCube(sample, angles, out);
		if (error != kErrNone)
			return error;
	}

	if (!angles.finite())
		return kErrBadNodeData;

	settlePanoramaAngles(angles, folded(), out);
	readLimits(sample, out);

	if (!readTileSets(entry, imageReference, hotSpotReference, sizes, vertical, out))
		return kErrBadNodeData;

	return kErrNone;
}

void Vr2Loader::readLimits(const QuickTime::AtomContainer &sample, PanoramaSample &out) const {
	static const QuickTime::OSType kTypes[3] = {kAtomPanConstraint, kAtomTiltConstraint, kAtomFovConstraint};

	for (int kind = 0; kind < 3; kind++) {
		uint32 size = 0;
		Atom atom = sample.findChildById(0, kTypes[kind], 1);
		const byte *data = atom ? sample.dataOf(atom, size) : nullptr;
		if (!data || size < kLimitSize)
			continue;

		double minimum = degreesToRadiansExact((double)READ_BE_FLOAT32(data), folded());
		double maximum = degreesToRadiansExact((double)READ_BE_FLOAT32(data + 4), folded());
		out.constraintMask |= 1 << kind;
		out.constraintMin[kind] = (float)minimum;
		out.constraintMax[kind] = (float)maximum;

		// With the later model of limits the field of view never starts above where it ends
		if (_version >= QuickTime::kVersion4_12 && kind == 2 && maximum < (double)out.constraintMin[kind])
			out.constraintMin[kind] = out.constraintMax[kind];
	}
}

int32 Vr2Loader::readCube(const QuickTime::AtomContainer &sample, PanoramaAngles &angles, PanoramaSample &out) const {
	uint32 size = 0;
	Atom facesAtom = sample.findChildById(0, kAtomCubicFaces, 1);
	const byte *faces = facesAtom ? sample.dataOf(facesAtom, size) : nullptr;
	if (faces) {
		for (uint32 offset = 0; offset + kCubicFaceSize <= size; offset += kCubicFaceSize) {
			RecordReader reader(faces + offset, kCubicFaceSize);
			CubicFace face;
			face.w = reader.f32();
			face.x = reader.f32();
			face.y = reader.f32();
			face.z = reader.f32();
			face.centerX = reader.f32();
			face.centerY = reader.f32();
			face.aspect = reader.f32();
			face.skew = reader.f32();
			out.faces.push_back(face);
		}

		if (out.faces.empty())
			return kErrBadNodeData;
	}

	// The view atom replaces the angles of the sample; without it the tilt spans the whole sphere
	Atom viewAtom = sample.findChildById(0, kAtomCubicView, 1);
	if (viewAtom) {
		const byte *view = sample.dataOf(viewAtom, size);
		if (!view || size < kCubicViewSize)
			return kErrBadNodeData;

		RecordReader reader(view, size);
		angles.minPan = reader.f32();
		angles.maxPan = reader.f32();
		angles.minTilt = reader.f32();
		angles.maxTilt = reader.f32();
		angles.minFieldOfView = reader.f32();
		angles.maxFieldOfView = reader.f32();
		angles.defaultPan = reader.f32();
		angles.defaultTilt = reader.f32();
		angles.defaultFieldOfView = reader.f32();
	} else {
		angles.minTilt = 90.0f;
		angles.maxTilt = -90.0f;
	}

	return kErrNone;
}

bool Vr2Loader::readTileSets(const NodeEntry &entry, uint32 imageReference, uint32 hotSpotReference, const uint32 *sizes, bool vertical,
		PanoramaSample &out) const {
	const QuickTime::MovieInfo &info = _source.info();

	const QuickTime::TrackInfo *imageTrack = _source.referencedTrack(*_panoramaTrack, kReferenceImage, imageReference);
	uint32 first = 0;
	if (!imageTrack || !firstTileSample(info, *imageTrack, entry.startTime, first))
		return false;

	const QuickTime::TrackInfo *hotSpotTrack = hotSpotReference ? _source.referencedTrack(*_panoramaTrack, kReferenceHotSpot, hotSpotReference) : nullptr;
	uint32 hotSpotFirst = 0;
	if (hotSpotTrack && !firstTileSample(info, *hotSpotTrack, entry.startTime, hotSpotFirst))
		hotSpotTrack = nullptr;

	if (out.cubic) {
		// The pictures of a cube are its faces, one sample each
		uint16 width = 0;
		uint16 height = 0;
		if (!firstTileSize(*imageTrack, first, width, height))
			return false;

		uint16 count = out.faces.empty() ? 6 : (uint16)out.faces.size();
		TileSetInfo &scene = out.scene;
		scene.trackId = imageTrack->id;
		scene.firstSample = first;
		scene.imageWidth = sizes[0];
		scene.imageHeight = sizes[1];
		scene.tileWidth = width;
		scene.tileHeight = height;
		scene.tilesAcross = count;
		scene.tilesDown = 1;
		scene.verticalLayout = true;

		if (hotSpotTrack && firstTileSize(*hotSpotTrack, hotSpotFirst, width, height)) {
			TileSetInfo &hotSpots = out.hotSpots;
			hotSpots.trackId = hotSpotTrack->id;
			hotSpots.firstSample = hotSpotFirst;
			hotSpots.imageWidth = sizes[2];
			hotSpots.imageHeight = sizes[3];
			hotSpots.tileWidth = width;
			hotSpots.tileHeight = height;
			hotSpots.tilesAcross = count;
			hotSpots.tilesDown = 1;
			hotSpots.verticalLayout = true;
		}

		return true;
	}

	if (!describeTiles(*imageTrack, first, sizes[0], sizes[1], vertical, out.scene))
		return false;

	// A hot spot image that cannot be read leaves the node without hot spot ids, it does not stop
	// the node
	if (hotSpotTrack && !describeTiles(*hotSpotTrack, hotSpotFirst, sizes[2], sizes[3], vertical, out.hotSpots))
		out.hotSpots = TileSetInfo();

	return true;
}

int32 Vr2Loader::loadObject(const NodeEntry &entry, NodeData &data) const {
	if (!_objectTrack)
		return kErrBadNodeData;

	QuickTime::AtomContainer sample;
	if (!readSampleContainer(*_objectTrack, entry.startTime, sample))
		return kErrBadNodeData;

	uint32 size = 0;
	Atom atom = sample.findChildById(0, kAtomObjectSample, 1);
	const byte *bytes = atom ? sample.dataOf(atom, size) : nullptr;
	if (!bytes || size < kObjectSampleSize)
		return kErrBadNodeData;

	RecordReader reader(bytes, size);
	uint16 majorVersion = reader.u16();
	uint16 minorVersion = reader.u16();

	// Only the version of the format that the SDK describes is read
	if (majorVersion != 2 || minorVersion != 0)
		return kErrBadNodeData;

	const bool isFolded = folded();
	ObjectSample &out = data.object;
	out.interface = reader.u16();
	out.viewStateCount = reader.u16();
	uint16 defaultViewState = reader.u16();
	uint16 mouseDownViewState = reader.u16();
	out.viewDuration = reader.u32();
	out.columns = reader.u32() & 0xFFFF;
	out.rows = reader.u32() & 0xFFFF;
	out.mouseMotionScale = reader.f32();
	out.minPan = degreesToRadians(reader.f32(), isFolded);
	out.maxPan = degreesToRadians(reader.f32(), isFolded);
	out.defaultPan = degreesToRadians(reader.f32(), isFolded);

	// The file gives the tilt of the first row and then of the last, which is the other way round
	out.maxTilt = degreesToRadians(reader.f32(), isFolded);
	out.minTilt = degreesToRadians(reader.f32(), isFolded);
	out.defaultTilt = degreesToRadians(reader.f32(), isFolded);
	out.minFieldOfView = degreesToRadians(reader.f32(), isFolded);
	out.fieldOfView = degreesToRadians(reader.f32(), isFolded);
	out.defaultFieldOfView = degreesToRadians(reader.f32(), isFolded);
	out.defaultCenterX = reader.f32();
	out.defaultCenterY = reader.f32();
	out.viewRate = reader.f32();
	out.frameRate = reader.f32();
	out.animationSettings = reader.u32();
	out.controlSettings = reader.u32();

	// A view state that does not exist is the first one for the default and the last one for a
	// press
	out.defaultViewState = defaultViewState >= 1 && defaultViewState <= out.viewStateCount ? defaultViewState : 1;
	out.mouseDownViewState = mouseDownViewState >= 1 && mouseDownViewState <= out.viewStateCount ? mouseDownViewState : out.viewStateCount;

	// The tracks that the sample names; the first reference of each kind when it names none
	uint32 imageIndex = 1;
	uint32 hotSpotIndex = 0;
	if (!readTrackReference(sample, kAtomObjectImageTrack, kReferenceImage, imageIndex) ||
	    !readTrackReference(sample, kAtomObjectHotSpotTrack, kReferenceHotSpot, hotSpotIndex))
		return kErrBadNodeData;

	// The first reference of each kind when the sample names none
	const bool hotSpotNamed = hotSpotIndex != 0;
	if (!hotSpotNamed)
		hotSpotIndex = 1;

	const QuickTime::TrackInfo *imageTrack = _source.referencedTrack(*_objectTrack, kReferenceImage, imageIndex);
	const QuickTime::TrackInfo *hotSpotTrack = _source.referencedTrack(*_objectTrack, kReferenceHotSpot, hotSpotIndex);

	// 5.0.2 drops the hot spot track of the first reference when its first picture from the start of the node does not start
	// within the first sample of the object
	if (_version >= QuickTime::kVersion5_02 && hotSpotTrack && !hotSpotNamed && !startsWithinObject(*hotSpotTrack, entry.startTime))
		hotSpotTrack = nullptr;
	out.imageTrackId = imageTrack ? imageTrack->id : 0;
	out.hotSpotTrackId = hotSpotTrack ? hotSpotTrack->id : 0;
	return out.imageTrackId ? kErrNone : kErrBadNodeData;
}

// Whether the first picture of a track from a movie time on starts while the first sample of the track of the object from
// that time shows, or at its end
bool Vr2Loader::startsWithinObject(const QuickTime::TrackInfo &hotSpots, QuickTime::TimeValue start) const {
	const QuickTime::MovieInfo &info = _source.info();
	QuickTime::TimeValue objectLength = 0;
	QuickTime::TimeValue hotSpotLength = 0;
	const QuickTime::TimeValue objectTime = nextSampleMovieTime(info, *_objectTrack, start, objectLength);
	const QuickTime::TimeValue hotSpotTime = nextSampleMovieTime(info, hotSpots, start, hotSpotLength);

	return hotSpotTime >= objectTime && hotSpotTime <= objectTime + objectLength;
}

bool Vr2Loader::readTrackReference(const QuickTime::AtomContainer &sample, QuickTime::OSType atomType, QuickTime::OSType referenceType,
		uint32 &index) const {
	Atom atom = sample.findChildById(0, atomType, 1);
	if (!atom)
		return true;

	uint32 size = 0;
	const byte *data = sample.dataOf(atom, size);
	if (!data || size < kTrackReferenceSize)
		return false;

	// The record is a type, a resolution and the index of the reference; an index of 0 leaves the
	// default
	RecordReader reader(data, size);
	if (reader.u32() != referenceType)
		return false;

	reader.skip(2);
	uint32 named = reader.u32();
	if (named != 0)
		index = named;

	return true;
}

} // End of anonymous namespace

WorldLoader *createVr2Loader(MovieSource &source, QuickTime::Version version) {
	return new Vr2Loader(source, version);
}

} // End of namespace QuickTimeVr

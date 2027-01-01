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

#include "common/algorithm.h"
#include "common/scummsys.h"
#include "common/str-enc.h"
#include "common/ustr.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world_loader.h"
#include "video/quicktime/vr/world_reader.h"

/**
 * @file
 * The readers of the first file format. A panorama keeps its nodes in a track
 * of the 'STpn' handler: the sample description holds the geometry that every
 * node shares and each sample the view, hot spots and links of one node. An
 * object is an ordinary video track with a 'NAVG' item in the user data of the
 * movie. Both are described to the rest of the code as the nodes of the second
 * format are.
 */

namespace QuickTimeVr {

namespace {

const QuickTime::OSType kMediaPanorama1 = MKTAG('S', 'T', 'p', 'n');
const QuickTime::OSType kMediaVideo = MKTAG('v', 'i', 'd', 'e');
const QuickTime::OSType kItemNavigation = MKTAG('N', 'A', 'V', 'G');

const QuickTime::OSType kChunkHeader = MKTAG('p', 'H', 'd', 'r');
const QuickTime::OSType kChunkHotSpots = MKTAG('p', 'H', 'o', 't');
const QuickTime::OSType kChunkLinks = MKTAG('p', 'L', 'n', 'k');
const QuickTime::OSType kChunkStrings = MKTAG('s', 't', 'r', 'T');
const QuickTime::OSType kTrackInfo = MKTAG('p', 'I', 'n', 'f');
const QuickTime::OSType kDescriptionPanorama = MKTAG('p', 'a', 'n', 'o');
const QuickTime::OSType kTypeVerticalCylinder = MKTAG('v', 'c', 'y', 'l');

// The id that a node or a link to a node gets when the file says 0
const uint32 kUnnamedNode = 9999;

// The size of the part of a sample description that comes before the data that is kept (size, type,
// reserved, index of the data)
const uint32 kDescriptionHeaderSize = 16;
const uint32 kDescriptionReadSize = 150;

const uint32 kTrackInfoHeaderSize = 56;
const uint32 kNodeRecordSize = 8;

// The chunks of a node sample: a size that includes the 8 bytes of the header, and a type
const uint32 kChunkHeaderSize = 8;
const uint32 kNodeHeaderSize = 48;
const uint32 kNodeHeaderFullSize = 64;
const uint32 kEntriesOffset = 12;
const uint32 kEntrySize = 56;

const uint32 kLinkValidFieldOfView = 4;

// The tilt of a panorama of the first format spans 180 degrees at the most
const double kMostTiltRange = 180.0;

QuickTime::OSType readType(const byte *bytes) {
	return READ_BE_UINT32(bytes);
}

// The Pascal string of the table of strings of a node sample; the offset counts from the start of
// the chunk of the table
Common::String readPascalString(const byte *table, uint32 tableSize, uint32 offset) {
	if (!table || offset == 0 || offset >= tableSize)
		return Common::String();

	uint32 length = table[offset];
	if (length > tableSize - offset - 1)
		length = tableSize - offset - 1;

	return Common::U32String((const char *)table + offset + 1, length, Common::kMacRoman).encode(Common::kUtf8);
}

struct NodeChunks {
	const byte *header;
	uint32 headerSize;
	const byte *hotSpots;
	uint32 hotSpotsSize;
	const byte *links;
	uint32 linksSize;
	const byte *strings;
	uint32 stringsSize;

	NodeChunks() : header(nullptr), headerSize(0), hotSpots(nullptr), hotSpotsSize(0), links(nullptr), linksSize(0), strings(nullptr), stringsSize(0) {}
};

class Panorama1Loader : public WorldLoader {
public:
	Panorama1Loader(MovieSource &source, QuickTime::Version version) : _source(source), _version(version), _track(nullptr) {}

	bool readWorld(WorldHeader &header, int32 &error) override;
	int32 loadNode(const NodeEntry &entry, NodeData &data) override;

private:
	bool folded() const { return _version >= QuickTime::kVersion5_02; }

	void findChunks(const Common::Array<byte> &sample, NodeChunks &chunks) const;
	int32 readGeometry(const QuickTime::SampleDescription &description, PanoramaAngles &angles, uint32 &imageTrackId, uint32 &hotSpotTrackId,
			uint32 *sizes) const;
	int32 readNodeHeader(const NodeChunks &chunks, PanoramaAngles &angles, PanoramaSample &out, NodeData &data) const;
	void readHotSpots(const NodeChunks &chunks, NodeData &data) const;
	void readLink(const NodeChunks &chunks, uint32 linkId, HotSpot &spot) const;

	MovieSource &_source;
	QuickTime::Version _version;
	const QuickTime::TrackInfo *_track;
};

bool Panorama1Loader::readWorld(WorldHeader &header, int32 &error) {
	error = kErrBadNodeData;

	_track = _source.findTrack(kMediaPanorama1);
	if (!_track)
		return false;

	// The nodes are listed in the information atom of the track; without it the movie has one node
	struct NodeRecord {
		uint32 id;
		int32 time;
	};

	Common::Array<NodeRecord> records;
	uint32 defaultNodeId = 1;
	bool listed = false;

	for (uint i = 0; i < _track->media.mediaInfoAtoms.size() && !listed; i++) {
		const QuickTime::UserDataItem &item = _track->media.mediaInfoAtoms[i];
		if (item.type != kMediaPanorama1 || item.data.size() < kTrackInfoHeaderSize || readType(&item.data[4]) != kTrackInfo)
			continue;

		RecordReader reader(item.data.data(), item.data.size());
		reader.seek(40);
		defaultNodeId = reader.u32();
		reader.seek(54);
		int16 count = reader.i16();
		for (int16 node = 0; node < count && reader.remaining() >= kNodeRecordSize; node++) {
			NodeRecord record;
			record.id = reader.u32();
			record.time = reader.i32();
			records.push_back(record);
		}

		listed = true;
	}

	if (!listed) {
		NodeRecord record;
		record.id = 1;
		record.time = 0;
		records.push_back(record);
	}

	if (defaultNodeId == 0)
		defaultNodeId = kUnnamedNode;

	// The nodes follow each other in the order of their times; a node with a negative time is not
	// one
	Common::Array<QuickTime::TimeValue> starts;
	syncSampleMovieTimes(_source.info(), *_track, starts);

	for (uint i = 0; i < records.size(); i++) {
		if (records[i].id == 0)
			records[i].id = kUnnamedNode;
	}

	for (;;) {
		int chosen = -1;
		for (uint i = 0; i < records.size(); i++) {
			if (records[i].time >= 0 && (chosen < 0 || records[i].time < records[chosen].time))
				chosen = i;
		}

		if (chosen < 0)
			break;

		NodeEntry entry;
		entry.id = records[chosen].id;
		entry.type = kNodePanorama;
		entry.startTime = header.nodes.size() < starts.size() ? starts[header.nodes.size()] : 0;
		header.nodes.push_back(entry);
		records[chosen].time = -1;
	}

	if (header.nodes.empty())
		return false;

	header.defaultNodeId = defaultNodeId;
	error = kErrNone;
	return true;
}

void Panorama1Loader::findChunks(const Common::Array<byte> &sample, NodeChunks &chunks) const {
	uint32 position = 0;
	while (position + kChunkHeaderSize <= sample.size()) {
		uint32 size = READ_BE_UINT32(&sample[position]);
		QuickTime::OSType type = readType(&sample[position + 4]);
		if (size < kChunkHeaderSize)
			break;

		if (size > sample.size() - position)
			size = sample.size() - position;

		// When a kind of chunk is there twice the last one counts
		const byte *chunk = &sample[position];
		if (type == kChunkHeader) {
			chunks.header = chunk;
			chunks.headerSize = size;
		} else if (type == kChunkHotSpots) {
			chunks.hotSpots = chunk;
			chunks.hotSpotsSize = size;
		} else if (type == kChunkLinks) {
			chunks.links = chunk;
			chunks.linksSize = size;
		} else if (type == kChunkStrings) {
			chunks.strings = chunk;
			chunks.stringsSize = size;
		}

		position += size;
	}
}

int32 Panorama1Loader::readGeometry(const QuickTime::SampleDescription &description, PanoramaAngles &angles, uint32 &imageTrackId,
		uint32 &hotSpotTrackId, uint32 *sizes) const {
	if (description.format != kDescriptionPanorama || description.data.size() + kDescriptionHeaderSize < kDescriptionReadSize)
		return kErrBadNodeData;

	// The positions are those of the description in the file; the data starts after the 16 bytes of
	// its header
	RecordReader reader(description.data.data(), description.data.size());
	reader.seek(20 - kDescriptionHeaderSize);
	imageTrackId = reader.u32();
	reader.seek(52 - kDescriptionHeaderSize);
	hotSpotTrackId = reader.u32();

	reader.seek(92 - kDescriptionHeaderSize);
	angles.minPan = fixedToFloat(reader.i32());
	angles.maxPan = fixedToFloat(reader.i32());
	angles.maxTilt = fixedToFloat(reader.i32());
	angles.minTilt = fixedToFloat(reader.i32());
	angles.minFieldOfView = fixedToFloat(reader.i32());
	angles.maxFieldOfView = fixedToFloat(reader.i32());

	reader.seek(116 - kDescriptionHeaderSize);
	sizes[0] = reader.u32();
	sizes[1] = reader.u32();
	reader.seek(130 - kDescriptionHeaderSize);
	uint16 framesAcross = reader.u16();
	uint16 framesDown = reader.u16();
	reader.seek(136 - kDescriptionHeaderSize);
	sizes[2] = reader.u32();
	sizes[3] = reader.u32();

	if (reader.bad())
		return kErrBadNodeData;

	if (angles.minTilt > angles.maxTilt) {
		float swap = angles.minTilt;
		angles.minTilt = angles.maxTilt;
		angles.maxTilt = swap;
	}

	if ((double)angles.maxTilt - (double)angles.minTilt > kMostTiltRange)
		return kErrBadNodeData;

	if (sizes[0] == 0 || sizes[1] == 0 || framesAcross == 0 || framesDown == 0)
		return kErrBadNodeData;

	return kErrNone;
}

int32 Panorama1Loader::readNodeHeader(const NodeChunks &chunks, PanoramaAngles &angles, PanoramaSample &out, NodeData &data) const {
	// The node sample may give the view that the node starts in and ranges that narrow the view
	angles.defaultPan = 0.0f;
	angles.defaultTilt = 0.0f;
	angles.defaultFieldOfView = 0.0f;

	if (!chunks.header)
		return kErrNone;

	if (chunks.headerSize < kNodeHeaderSize)
		return kErrBadNodeData;

	RecordReader reader(chunks.header, chunks.headerSize);
	reader.seek(12);
	int32 defaultPan = reader.i32();
	int32 defaultTilt = reader.i32();
	int32 defaultFieldOfView = reader.i32();
	int32 minimum[3];
	int32 maximum[3];
	for (int kind = 0; kind < 3; kind++)
		minimum[kind] = reader.i32();

	for (int kind = 0; kind < 3; kind++)
		maximum[kind] = reader.i32();

	for (int kind = 0; kind < 3; kind++) {
		if (minimum[kind] == 0 && maximum[kind] == 0)
			continue;

		out.constraintMask |= 1 << kind;
		if (kind == 2 && maximum[kind] == 0) {
			// The largest field of view that the node allows is worked out from numbers that mean
			// nothing: the original swaps the bytes of angles that are already in the order of the
			// host
			double largest = (double)swapFloatBytes(angles.maxTilt) - (double)swapFloatBytes(angles.minTilt);
			out.constraintMax[kind] = (float)degreesToRadiansExact(largest, folded());
		} else {
			out.constraintMax[kind] = (float)degreesToRadiansExact(fixedToDouble(maximum[kind]), folded());
		}

		out.constraintMin[kind] = (float)degreesToRadiansExact(fixedToDouble(minimum[kind]), folded());
	}

	angles.defaultPan = fixedToFloat(defaultPan);
	angles.defaultTilt = fixedToFloat(defaultTilt);
	if (defaultFieldOfView != 0)
		angles.defaultFieldOfView = fixedToFloat(defaultFieldOfView);
	else
		angles.defaultFieldOfView = (float)((double)swapFloatBytes(angles.maxFieldOfView) * 0.75);

	if (chunks.headerSize >= kNodeHeaderFullSize) {
		reader.seek(56);
		data.name = readPascalString(chunks.strings, chunks.stringsSize, reader.u32());
	}

	return kErrNone;
}

void Panorama1Loader::readLink(const NodeChunks &chunks, uint32 linkId, HotSpot &spot) const {
	if (!chunks.links || chunks.linksSize < kEntriesOffset)
		return;

	uint32 count = READ_BE_UINT16(chunks.links + 10);
	if (count > (chunks.linksSize - kEntriesOffset) / kEntrySize)
		count = (chunks.linksSize - kEntriesOffset) / kEntrySize;

	for (uint32 i = 0; i < count; i++) {
		RecordReader reader(chunks.links + kEntriesOffset + i * kEntrySize, kEntrySize);
		if (reader.u16() != linkId)
			continue;

		// The record holds a node and the view to take there; the angles are 16.16 numbers
		reader.seek(12);
		LinkTarget &link = spot.link;
		link.nodeId = reader.u32();
		if (link.nodeId == 0)
			link.nodeId = kUnnamedNode;

		reader.seek(28);
		link.pan = linkDegreesToRadians(fixedToFloat(reader.i32()), folded());
		link.tilt = linkDegreesToRadians(fixedToFloat(reader.i32()), folded());
		int32 fieldOfView = reader.i32();
		link.validMask = 3 | (fieldOfView != 0 ? kLinkValidFieldOfView : 0);
		if (fieldOfView != 0) {
			link.fieldOfView = linkDegreesToRadians(fixedToFloat(fieldOfView), folded());
		} else {
			link.fieldOfView = 0.0f;
			link.validMask |= kLinkValidFieldOfView;
		}

		return;
	}
}

void Panorama1Loader::readHotSpots(const NodeChunks &chunks, NodeData &data) const {
	if (!chunks.hotSpots || chunks.hotSpotsSize < kEntriesOffset)
		return;

	uint32 count = READ_BE_UINT16(chunks.hotSpots + 10);
	if (count > (chunks.hotSpotsSize - kEntriesOffset) / kEntrySize)
		count = (chunks.hotSpotsSize - kEntriesOffset) / kEntrySize;

	// The library of the second format drops the names of the hot spots when it takes in a movie of
	// the first
	const bool keepNames = _version < QuickTime::kVersion3_0;

	for (uint32 i = 0; i < count; i++) {
		RecordReader reader(chunks.hotSpots + kEntriesOffset + i * kEntrySize, kEntrySize);
		HotSpot spot;
		spot.id = reader.u16();
		reader.skip(2);
		spot.type = reader.u32();
		uint32 linkId = reader.u32();
		spot.bestPan = degreesToRadians(fixedToFloat(reader.i32()), folded());
		spot.bestTilt = degreesToRadians(fixedToFloat(reader.i32()), folded());
		spot.bestFieldOfView = degreesToRadians(fixedToFloat(reader.i32()), folded());

		int16 top = reader.i16();
		int16 left = reader.i16();
		int16 bottom = reader.i16();
		int16 right = reader.i16();
		spot.bounds = hotSpotRect(top, left, bottom, right);

		for (int cursor = 0; cursor < 3; cursor++)
			spot.cursorIds[cursor] = reader.i32();

		if (keepNames) {
			reader.seek(48);
			spot.name = readPascalString(chunks.strings, chunks.stringsSize, reader.u32());
		}

		if (spot.type == kHotSpotLink)
			readLink(chunks, linkId, spot);

		data.hotSpots.push_back(spot);
	}

	// The library of the second format puts each hot spot in front of the ones before it when it
	// takes in a movie of the first
	if (_version >= QuickTime::kVersion3_0)
		Common::reverse(data.hotSpots.begin(), data.hotSpots.end());
}

int32 Panorama1Loader::loadNode(const NodeEntry &entry, NodeData &data) {
	const QuickTime::MovieInfo &info = _source.info();

	uint32 sampleNumber;
	if (!sampleAtMovieTime(info, *_track, entry.startTime, sampleNumber))
		return kErrBadNodeData;

	QuickTime::SampleLocation location;
	const QuickTime::SampleDescription *description = _track->media.samples.sampleLocation(sampleNumber, location) ?
		_track->media.samples.description(location.descriptionId) : nullptr;
	Common::Array<byte> sample;
	if (!description || !_source.readSample(*_track, sampleNumber, sample))
		return kErrBadNodeData;

	PanoramaSample &out = data.panorama;
	PanoramaAngles angles;
	uint32 imageTrackId = 0;
	uint32 hotSpotTrackId = 0;
	uint32 sizes[4];
	int32 error = readGeometry(*description, angles, imageTrackId, hotSpotTrackId, sizes);
	if (error != kErrNone)
		return error;

	NodeChunks chunks;
	findChunks(sample, chunks);
	error = readNodeHeader(chunks, angles, out, data);
	if (error != kErrNone)
		return error;

	if (!angles.finite())
		return kErrBadNodeData;

	// settlePanoramaAngles() fills the ranges of the constraints; the ones that the node narrows
	// are put back after it
	float minimum[3];
	float maximum[3];
	for (int kind = 0; kind < 3; kind++) {
		minimum[kind] = out.constraintMin[kind];
		maximum[kind] = out.constraintMax[kind];
	}

	settlePanoramaAngles(angles, folded(), out);
	for (int kind = 0; kind < 3; kind++) {
		if (out.constraintMask & (1 << kind)) {
			out.constraintMin[kind] = minimum[kind];
			out.constraintMax[kind] = maximum[kind];
		}
	}

	out.panoramaType = _version >= QuickTime::kVersion5_02 ? kTypeVerticalCylinder : 0;
	readHotSpots(chunks, data);

	const QuickTime::TrackInfo *imageTrack = info.trackById(imageTrackId);
	uint32 first = 0;
	if (!imageTrack || !firstTileSample(info, *imageTrack, entry.startTime, first) ||
	    !describeTiles(*imageTrack, first, sizes[0], sizes[1], true, out.scene))
		return kErrBadNodeData;

	// A hot spot image that cannot be read leaves the node without hot spot ids, it does not stop
	// the node
	const QuickTime::TrackInfo *hotSpotTrack = hotSpotTrackId ? info.trackById(hotSpotTrackId) : nullptr;
	if (hotSpotTrack && firstTileSample(info, *hotSpotTrack, entry.startTime, first))
		describeTiles(*hotSpotTrack, first, sizes[2], sizes[3], true, out.hotSpots);

	return kErrNone;
}

class Object1Loader : public WorldLoader {
public:
	Object1Loader(MovieSource &source, QuickTime::Version version) : _source(source), _version(version), _imageTrack(nullptr),
			_hotSpotTrack(nullptr) {}

	bool readWorld(WorldHeader &header, int32 &error) override;
	int32 loadNode(const NodeEntry &entry, NodeData &data) override;

private:
	bool folded() const { return _version >= QuickTime::kVersion5_02; }
	float angle(int32 fixed) const { return (float)degreesToRadiansExact(fixedToDouble(fixed), folded()); }
	bool turnsAround(float range) const;
	void centerOfImage(ObjectSample &out) const;

	MovieSource &_source;
	QuickTime::Version _version;
	const QuickTime::TrackInfo *_imageTrack;
	const QuickTime::TrackInfo *_hotSpotTrack;
};

bool Object1Loader::readWorld(WorldHeader &header, int32 &error) {
	error = kErrBadNodeData;

	// The pictures are the first video track that is enabled; the first one that is not enabled
	// holds hot spots
	const QuickTime::MovieInfo &info = _source.info();
	for (uint i = 0; i < info.tracks.size(); i++) {
		const QuickTime::TrackInfo &track = info.tracks[i];
		if (track.media.type != kMediaVideo)
			continue;

		if (track.enabled()) {
			if (!_imageTrack)
				_imageTrack = &track;
		} else if (!_hotSpotTrack) {
			_hotSpotTrack = &track;
		}
	}

	if (!_imageTrack)
		return false;

	NodeEntry entry;
	entry.id = 1;
	entry.type = kNodeObject;
	entry.startTime = 0;
	header.nodes.push_back(entry);
	header.defaultNodeId = 1;
	error = kErrNone;
	return true;
}

// Whether a range of angles is a whole turn: the range as the release rounds it, to a millionth
// of a radian before 5.02 and to the unit of 1/2^20 from then on
bool Object1Loader::turnsAround(float range) const {
	if (folded())
		return ftol32((double)range * 1048576.0) == 6588397;

	return ftol32((double)range * 1000000.0) == 6283185;
}

void Object1Loader::centerOfImage(ObjectSample &out) const {
	Common::Rect box(0, 0, (_imageTrack->width + 0x8000) >> 16, (_imageTrack->height + 0x8000) >> 16);
	QuickTime::transformRect(_imageTrack->matrix, box);
	QuickTime::transformRect(_source.info().matrix, box);

	if (folded()) {
		out.defaultCenterX = (float)((box.left + box.right) / 2);
		out.defaultCenterY = (float)((box.top + box.bottom) / 2);
	} else {
		out.defaultCenterX = (float)((double)(box.left + box.right) * (double)0.5f);
		out.defaultCenterY = (float)((double)(box.top + box.bottom) * (double)0.5f);
	}
}

int32 Object1Loader::loadNode(const NodeEntry &entry, NodeData &data) {
	const QuickTime::UserDataItem *item = findUserData(_source.info(), kItemNavigation);
	if (!item || item->data.size() < 44)
		return kErrBadNodeData;

	// The record starts with its version; only the one with big endian numbers is read
	RecordReader reader(item->data.data(), item->data.size());
	if (reader.u16() != 1)
		return kErrBadNodeData;

	ObjectSample &out = data.object;
	out.columns = reader.u16();
	out.rows = reader.u16();
	reader.skip(2);
	uint16 viewFrames = reader.u16();
	uint16 frameDuration = reader.u16();
	out.interface = reader.u16();
	reader.skip(2);
	out.mouseMotionScale = fixedToFloat(reader.i32());

	float minPan = angle(reader.i32());
	float maxPan = angle(reader.i32());
	float minTilt = angle(reader.i32());
	float maxTilt = angle(reader.i32());
	float defaultPan = angle(reader.i32());
	float defaultTilt = angle(reader.i32());
	if (reader.bad() || out.columns == 0 || out.rows == 0)
		return kErrBadNodeData;

	// A range that is given backwards is swapped, a default outside its range is brought into it
	if (maxPan < minPan) {
		float swap = maxPan;
		maxPan = minPan;
		minPan = swap;
	}

	if (minTilt > maxTilt) {
		float swap = maxTilt;
		maxTilt = minTilt;
		minTilt = swap;
	}

	if (defaultPan > maxPan)
		defaultPan = maxPan;
	else if (defaultPan < minPan)
		defaultPan = minPan;

	if (defaultTilt > maxTilt)
		defaultTilt = maxTilt;
	else if (defaultTilt < minTilt)
		defaultTilt = minTilt;

	out.minPan = minPan;
	out.maxPan = maxPan;
	out.defaultPan = defaultPan;
	out.minTilt = minTilt;
	out.maxTilt = maxTilt;
	out.defaultTilt = defaultTilt;

	// The first format has no field of view: a zoom from 16 to 128 degrees is allowed and the view
	// starts at the widest
	static const uint32 kWidestBits = 0x400EFA35;
	static const uint32 kNarrowestBits = 0x3E8EFA35;
	float widest;
	float narrowest;
	memcpy(&widest, &kWidestBits, sizeof(widest));
	memcpy(&narrowest, &kNarrowestBits, sizeof(narrowest));
	out.fieldOfView = widest;
	out.defaultFieldOfView = widest;
	out.minFieldOfView = narrowest;

	out.viewStateCount = 1;
	out.defaultViewState = 1;
	out.mouseDownViewState = 1;
	out.viewDuration = (uint32)viewFrames * (uint32)frameDuration;
	out.viewRate = 0.0f;
	out.frameRate = viewFrames > 1 ? 1.0f : 0.0f;
	out.animationSettings = viewFrames > 1 ? kAnimateViewFrames : 0;

	out.controlSettings = kCanZoom | kTranslation;
	if (turnsAround((float)((double)maxPan - (double)minPan)))
		out.controlSettings |= kWrapPan;

	if (turnsAround((float)((double)maxTilt - (double)minTilt)))
		out.controlSettings |= kWrapTilt;

	if (out.interface == kObjectJoystick)
		out.controlSettings |= kReverseHorizontal | kReverseVertical;

	centerOfImage(out);
	out.imageTrackId = _imageTrack->id;
	out.hotSpotTrackId = _hotSpotTrack ? _hotSpotTrack->id : 0;
	return kErrNone;
}

} // End of anonymous namespace

WorldLoader *createPanorama1Loader(MovieSource &source, QuickTime::Version version) {
	return new Panorama1Loader(source, version);
}

WorldLoader *createObject1Loader(MovieSource &source, QuickTime::Version version) {
	return new Object1Loader(source, version);
}

} // End of namespace QuickTimeVr

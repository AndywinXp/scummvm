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

#include "video/quicktime/vr/legacy_movie.h"

#include "common/endian.h"
#include "common/ptr.h"
#include "common/util.h"

namespace QuickTimeVr {

namespace {

const QuickTime::OSType kMediaPanorama = MKTAG('S', 'T', 'p', 'n');
const QuickTime::OSType kMediaVideo = MKTAG('v', 'i', 'd', 'e');
const QuickTime::OSType kInfoContainer = MKTAG('S', 'T', 'p', 'n');
const QuickTime::OSType kInfoAtom = MKTAG('p', 'I', 'n', 'f');
const QuickTime::OSType kNodeHeaderAtom = MKTAG('p', 'H', 'd', 'r');
const QuickTime::OSType kHotSpotAtom = MKTAG('p', 'H', 'o', 't');
const QuickTime::OSType kLinkAtom = MKTAG('p', 'L', 'n', 'k');
const QuickTime::OSType kNavigationAtom = MKTAG('p', 'N', 'a', 'v');
const QuickTime::OSType kStringsAtom = MKTAG('s', 't', 'r', 'T');
const QuickTime::OSType kObjectAtom = MKTAG('N', 'A', 'V', 'G');

// The sizes of the records of a node sample.
const uint kHotSpotSize = 56;
const uint kLinkSize = 56;
const uint kNavigationSize = 40;

// A tile size is the size of its track, a number of 16.16 pixels rounded.
int roundedPixels(QuickTime::Fixed value) {
	return (int)(((uint32)value + 0x8000) >> 16);
}

uint32 byteAt(const Common::Array<byte> &bytes, uint offset) {
	return offset < bytes.size() ? bytes[offset] : 0;
}

// The words of a description that is shorter than it should be read as zero.
uint32 wordAt(const Common::Array<byte> &bytes, uint offset) {
	return (byteAt(bytes, offset) << 24) | (byteAt(bytes, offset + 1) << 16) | (byteAt(bytes, offset + 2) << 8) | byteAt(bytes, offset + 3);
}

uint32 halfAt(const Common::Array<byte> &bytes, uint offset) {
	return (byteAt(bytes, offset) << 8) | byteAt(bytes, offset + 1);
}

} // End of anonymous namespace

LegacyPanoramaGeometry::LegacyPanoramaGeometry() : hotSpotTrackId(0), panStart(0), panEnd(0), upperTilt(0), lowerTilt(0), minFieldOfView(0),
	maxFieldOfView(0), imageWidth(0), imageHeight(0), hotSpotImageHeight(0), hotSpotImageWidth(0), hotSpotTileRows(0), hotSpotTileColumns(0) {
	for (uint i = 0; i < ARRAYSIZE(imageTrackIds); i++)
		imageTrackIds[i] = 0;
}

Common::String LegacyNodeSample::stringAt(int32 offset) const {
	if (offset <= 0 || (uint)offset >= strings.size())
		return Common::String();

	uint length = strings[offset];
	if (offset + 1 + length > strings.size())
		length = strings.size() - offset - 1;

	if (length == 0)
		return Common::String();

	return Common::String((const char *)&strings[offset + 1], length);
}

LegacyPanoramaMovie::LegacyPanoramaMovie(MovieSource &source) : _source(source), _panoramaTrack(nullptr), _imageTrack(nullptr), _hotSpotTrack(nullptr),
	_resolution(0), _tileWidth(0), _tileHeight(0), _hotSpotTileWidth(0), _hotSpotTileHeight(0), _hasInfo(false), _defaultNode(0), _defaultZoom(0) {
}

LegacyPanoramaMovie::~LegacyPanoramaMovie() {
}

LegacyPanoramaMovie *LegacyPanoramaMovie::open(MovieSource &source, uint resolution) {
	Common::ScopedPtr<LegacyPanoramaMovie> movie(new LegacyPanoramaMovie(source));
	const QuickTime::MovieInfo &info = source.info();

	for (uint i = 0; i < info.tracks.size() && !movie->_panoramaTrack; i++) {
		if (info.tracks[i].media.type == kMediaPanorama && info.tracks[i].inMovie())
			movie->_panoramaTrack = &info.tracks[i];
	}

	if (!movie->_panoramaTrack || !movie->readDescription(*movie->_panoramaTrack))
		return nullptr;

	movie->readInfo(*movie->_panoramaTrack);

	// A level of resolution that has no track is replaced by the next one down.
	uint level = resolution;
	while (level > 0 && (level >= ARRAYSIZE(movie->_geometry.imageTrackIds) || movie->_geometry.imageTrackIds[level] == 0))
		level--;

	movie->_resolution = level;

	const LegacyPanoramaGeometry &geometry = movie->_geometry;
	for (uint i = 0; i < info.tracks.size(); i++) {
		const QuickTime::TrackInfo &track = info.tracks[i];
		if (track.media.type != kMediaVideo || !track.inMovie())
			continue;

		if (!movie->_imageTrack && track.id == geometry.imageTrackIds[level])
			movie->_imageTrack = &track;
		else if (!movie->_hotSpotTrack && geometry.hotSpotTrackId && track.id == geometry.hotSpotTrackId)
			movie->_hotSpotTrack = &track;
	}

	if (!movie->_imageTrack)
		return nullptr;

	movie->_tileWidth = roundedPixels(movie->_imageTrack->width);
	movie->_tileHeight = roundedPixels(movie->_imageTrack->height);
	if (movie->_hotSpotTrack) {
		movie->_hotSpotTileWidth = roundedPixels(movie->_hotSpotTrack->width);
		movie->_hotSpotTileHeight = roundedPixels(movie->_hotSpotTrack->height);
	}

	movie->_trackRect = Common::Rect(roundedPixels(movie->_panoramaTrack->width), roundedPixels(movie->_panoramaTrack->height));
	if (movie->_tileWidth <= 0 || movie->_tileHeight <= 0)
		return nullptr;

	return movie.release();
}

// The description holds the numbers of the first node; every node of the movie is drawn from it.
bool LegacyPanoramaMovie::readDescription(const QuickTime::TrackInfo &track) {
	const QuickTime::SampleTable &samples = track.media.samples;
	if (samples.descriptions.empty() || samples.sampleCount() == 0)
		return false;

	// The bytes of the description after its first sixteen: the offsets below are those of the
	// whole entry less sixteen.
	const Common::Array<byte> &data = samples.descriptions[0].data;
	if (data.empty())
		return false;

	for (uint i = 0; i < ARRAYSIZE(_geometry.imageTrackIds); i++)
		_geometry.imageTrackIds[i] = wordAt(data, 20 - 16 + 4 * i);

	_geometry.hotSpotTrackId = wordAt(data, 52 - 16);
	_geometry.panStart = (int32)wordAt(data, 92 - 16);
	_geometry.panEnd = (int32)wordAt(data, 96 - 16);
	_geometry.upperTilt = (int32)wordAt(data, 100 - 16);
	_geometry.lowerTilt = (int32)wordAt(data, 104 - 16);
	_geometry.minFieldOfView = (int32)wordAt(data, 108 - 16);
	_geometry.maxFieldOfView = (int32)wordAt(data, 112 - 16);
	_geometry.imageWidth = wordAt(data, 116 - 16);
	_geometry.imageHeight = wordAt(data, 120 - 16);
	_geometry.hotSpotImageHeight = wordAt(data, 136 - 16);
	_geometry.hotSpotImageWidth = wordAt(data, 140 - 16);
	_geometry.hotSpotTileRows = (uint16)halfAt(data, 146 - 16);
	_geometry.hotSpotTileColumns = (uint16)halfAt(data, 148 - 16);
	return true;
}

// The info atom lies in the generic media header of the track: its container 'STpn' holds 'pInf'.
void LegacyPanoramaMovie::readInfo(const QuickTime::TrackInfo &track) {
	for (uint i = 0; i < track.media.mediaInfoAtoms.size(); i++) {
		const QuickTime::UserDataItem &container = track.media.mediaInfoAtoms[i];
		if (container.type != kInfoContainer)
			continue;

		const Common::Array<byte> &bytes = container.data;
		uint position = 0;
		while (position + 8 <= bytes.size()) {
			uint32 size = READ_BE_UINT32(&bytes[position]);
			if (size < 8 || position + size > bytes.size())
				break;

			if (READ_BE_UINT32(&bytes[position + 4]) == kInfoAtom) {
				// The content: the name as a Pascal string in 32 bytes, the default node and zoom,
				// six unused bytes, the number of references and the references, each a node id and
				// a time.
				Common::Array<byte> content;
				for (uint k = 8; k < size; k++)
					content.push_back(bytes[position + k]);

				uint nameLength = byteAt(content, 0);
				if (nameLength > 31)
					nameLength = 31;

				_name.clear();
				for (uint k = 0; k < nameLength; k++)
					_name += (char)byteAt(content, 1 + k);

				_defaultNode = (int32)wordAt(content, 32);
				_defaultZoom = (int32)wordAt(content, 36);

				uint count = halfAt(content, 46);
				for (uint k = 0; k < count && 48 + 8 * (k + 1) <= content.size(); k++) {
					LegacyNodeReference reference;
					reference.id = (int32)wordAt(content, 48 + 8 * k);
					reference.time = wordAt(content, 52 + 8 * k);
					_references.push_back(reference);
				}

				_hasInfo = count != 0;
				return;
			}

			position += size;
		}
	}
}

int32 LegacyPanoramaMovie::nodeSampleNumber(int32 id) const {
	if (_references.empty())
		return 1;

	for (uint i = 0; i < _references.size(); i++) {
		if (_references[i].id >= id)
			return (int32)i + 1;
	}

	return 1;
}

int32 LegacyPanoramaMovie::nodeId(int32 id) const {
	if (_references.empty())
		return 1;

	return _references[nodeSampleNumber(id) - 1].id;
}

int32 LegacyPanoramaMovie::tileSampleBase(int32 id, int tileRows, int tileColumns) const {
	return (int32)(int16)tileRows * (nodeSampleNumber(id) - 1) * (int32)(int16)tileColumns + 1;
}

bool LegacyPanoramaMovie::readNodeSample(int32 id, LegacyNodeSample &sample) {
	int32 number = nodeSampleNumber(id);
	Common::Array<byte> bytes;
	if (number < 1 || !_source.readSample(*_panoramaTrack, (uint32)(number - 1), bytes))
		return false;

	sample = LegacyNodeSample();

	bool haveHeader = false;
	uint position = 0;
	while (position + 8 <= bytes.size()) {
		uint32 size = READ_BE_UINT32(&bytes[position]);
		if (size < 8)
			return false;

		if (position + size > bytes.size())
			size = bytes.size() - position;

		uint32 type = READ_BE_UINT32(&bytes[position + 4]);
		const byte *atom = &bytes[position];

		if (type == kNodeHeaderAtom && size >= 64) {
			LegacyNodeHeader &header = sample.header;
			header.nodeId = READ_BE_INT32(atom + 8);
			header.defaultPan = READ_BE_INT32(atom + 12);
			header.defaultTilt = READ_BE_INT32(atom + 16);
			header.defaultFieldOfView = READ_BE_INT32(atom + 20);
			header.minPan = READ_BE_INT32(atom + 24);
			header.minTilt = READ_BE_INT32(atom + 28);
			header.minFieldOfView = READ_BE_INT32(atom + 32);
			header.maxPan = READ_BE_INT32(atom + 36);
			header.maxTilt = READ_BE_INT32(atom + 40);
			header.maxFieldOfView = READ_BE_INT32(atom + 44);
			header.flags = READ_BE_UINT16(atom + 48);
			header.nameOffset = READ_BE_INT32(atom + 56);
			haveHeader = true;
		} else if (type == kHotSpotAtom && size >= 12) {
			uint count = READ_BE_UINT16(atom + 10);
			for (uint i = 0; i < count && 12 + kHotSpotSize * (i + 1) <= size; i++) {
				const byte *record = atom + 12 + kHotSpotSize * i;
				LegacyHotSpotRecord hotSpot;
				hotSpot.id = READ_BE_UINT16(record);
				hotSpot.flags = READ_BE_UINT16(record + 2);
				hotSpot.type = READ_BE_UINT32(record + 4);
				hotSpot.targetNode = READ_BE_INT32(record + 8);
				hotSpot.pan = READ_BE_INT32(record + 12);
				hotSpot.tilt = READ_BE_INT32(record + 16);
				hotSpot.fieldOfView = READ_BE_INT32(record + 20);
				hotSpot.top = READ_BE_INT16(record + 24);
				hotSpot.left = READ_BE_INT16(record + 26);
				hotSpot.bottom = READ_BE_INT16(record + 28);
				hotSpot.right = READ_BE_INT16(record + 30);
				hotSpot.nameId = READ_BE_INT32(record + 32);
				hotSpot.cursorId = READ_BE_INT32(record + 36);
				hotSpot.interactionFlags = READ_BE_UINT32(record + 40);
				hotSpot.actionType = READ_BE_UINT32(record + 44);
				hotSpot.nameOffset = READ_BE_INT32(record + 48);
				sample.hotSpots.push_back(hotSpot);
			}
		} else if (type == kLinkAtom && size >= 12) {
			uint count = READ_BE_UINT16(atom + 10);
			for (uint i = 0; i < count && 12 + kLinkSize * (i + 1) <= size; i++) {
				const byte *record = atom + 12 + kLinkSize * i;
				LegacyLinkRecord link;
				link.id = READ_BE_UINT16(record);
				link.flags = READ_BE_UINT16(record + 2);
				link.type = READ_BE_UINT32(record + 4);
				link.targetNode = READ_BE_INT32(record + 12);
				link.pan = READ_BE_INT32(record + 28);
				link.tilt = READ_BE_INT32(record + 32);
				link.fieldOfView = READ_BE_INT32(record + 36);
				link.actionType = READ_BE_UINT32(record + 44);
				link.nameOffset = READ_BE_INT32(record + 48);
				sample.links.push_back(link);
			}
		} else if (type == kNavigationAtom && size >= 12) {
			uint count = READ_BE_UINT16(atom + 10);
			for (uint i = 0; i < count && 12 + kNavigationSize * (i + 1) <= size; i++) {
				const byte *record = atom + 12 + kNavigationSize * i;
				LegacyNavigationRecord navigation;
				navigation.nodeId = READ_BE_UINT16(record);
				navigation.flags = READ_BE_UINT16(record + 2);
				navigation.type = READ_BE_UINT32(record + 4);
				navigation.pan = READ_BE_INT32(record + 8);
				navigation.tilt = READ_BE_INT32(record + 12);
				navigation.fieldOfView = READ_BE_INT32(record + 16);
				navigation.zoomTop = READ_BE_INT16(record + 20);
				navigation.zoomLeft = READ_BE_INT16(record + 22);
				navigation.zoomBottom = READ_BE_INT16(record + 24);
				navigation.zoomRight = READ_BE_INT16(record + 26);
				navigation.nameOffset = READ_BE_INT32(record + 32);
				sample.navigation.push_back(navigation);
			}
		} else if (type == kStringsAtom) {
			sample.strings.resize(size);
			for (uint i = 0; i < size; i++)
				sample.strings[i] = atom[i];
		}

		position += size;
	}

	return haveHeader;
}

bool readObjectRecord(const QuickTime::MovieInfo &info, LegacyObjectRecord &record, uint &length) {
	const QuickTime::UserDataItem *atom = findUserData(info, kObjectAtom);
	if (!atom)
		return false;

	const Common::Array<byte> &bytes = atom->data;
	length = bytes.size();

	record.columns = (int16)halfAt(bytes, 2);
	record.rows = (int16)halfAt(bytes, 4);
	record.viewStates = (int16)halfAt(bytes, 6);
	record.framesPerView = (int16)halfAt(bytes, 8);
	record.frameDuration = (int16)halfAt(bytes, 10);
	record.navigationMode = (int16)halfAt(bytes, 12);
	record.animationFlags = (int16)halfAt(bytes, 14);
	record.mouseMotionScale = (int32)wordAt(bytes, 16);
	record.minPan = (int32)wordAt(bytes, 20);
	record.maxPan = (int32)wordAt(bytes, 24);
	record.minTilt = (int32)wordAt(bytes, 28);
	record.maxTilt = (int32)wordAt(bytes, 32);
	record.defaultPan = (int32)wordAt(bytes, 36);
	record.defaultTilt = (int32)wordAt(bytes, 40);
	return true;
}

} // End of namespace QuickTimeVr

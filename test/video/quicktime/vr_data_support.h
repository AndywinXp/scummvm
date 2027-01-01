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

#ifndef TEST_VIDEO_QUICKTIME_VR_DATA_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_DATA_SUPPORT_H

// Small QuickTime VR movies built in memory for the tests of the readers of the world and of the
// nodes: the atom containers of the second file format, the sample data of the first, and a movie
// source that holds the samples of its tracks.

#include "common/array.h"
#include "common/endian.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"

namespace QuickTimeVrDataTest {

typedef Common::Array<byte> Bytes;

// Writes big endian fields.
class Writer {
public:
	Writer &u8(uint32 value) {
		_data.push_back((byte)value);
		return *this;
	}

	Writer &u16(uint32 value) {
		u8(value >> 8);
		return u8(value);
	}

	Writer &u32(uint32 value) {
		u16(value >> 16);
		return u16(value);
	}

	Writer &i32(int32 value) { return u32((uint32)value); }

	Writer &f32(float value) {
		uint32 bits;
		memcpy(&bits, &value, sizeof(bits));
		return u32(bits);
	}

	// A 16.16 number
	Writer &fixed(double value) { return u32((uint32)(int32)(value * 65536.0)); }

	Writer &tag(const char *four) {
		for (int i = 0; i < 4; i++)
			u8((byte)four[i]);
		return *this;
	}

	Writer &zeros(uint32 count) {
		for (uint32 i = 0; i < count; i++)
			u8(0);
		return *this;
	}

	Writer &bytes(const Bytes &other) {
		for (uint i = 0; i < other.size(); i++)
			_data.push_back(other[i]);
		return *this;
	}

	Writer &text(const char *text) {
		for (; *text; text++)
			u8((byte)*text);
		return *this;
	}

	// A Pascal string padded to a field of the given size, the length byte included.
	Writer &pascal(const char *text, uint32 fieldSize) {
		uint32 length = 0;
		while (text[length] && length + 1 < fieldSize)
			length++;

		u8(length);
		for (uint32 i = 0; i < length; i++)
			u8((byte)text[i]);

		return zeros(fieldSize - 1 - length);
	}

	const Bytes &data() const { return _data; }
	uint32 size() const { return _data.size(); }

private:
	Bytes _data;
};

inline uint32 fourCC(const char *four) {
	return MKTAG(four[0], four[1], four[2], four[3]);
}

// An atom of a QT atom container, with its data or its children.
struct Atom {
	uint32 type;
	int32 id;
	Bytes data;
	Common::Array<Atom> children;

	Atom() : type(0), id(0) {}
	Atom(const char *four, int32 atomId) : type(fourCC(four)), id(atomId) {}
	Atom(const char *four, int32 atomId, const Bytes &content) : type(fourCC(four)), id(atomId), data(content) {}

	Atom &add(const Atom &child) {
		children.push_back(child);
		return *this;
	}

	uint32 size() const {
		uint32 total = 20;
		if (children.empty())
			return total + data.size();

		for (uint i = 0; i < children.size(); i++)
			total += children[i].size();

		return total;
	}

	void write(Writer &w) const {
		w.u32(size()).u32(type).i32(id).u16(0).u16(children.size()).u32(0);
		if (children.empty()) {
			w.bytes(data);
			return;
		}

		for (uint i = 0; i < children.size(); i++)
			children[i].write(w);
	}
};

// The image of a container: twelve bytes, then the root atom 'sean'.
inline Bytes containerImage(const Atom &root) {
	Writer w;
	w.zeros(12);
	root.write(w);
	return w.data();
}

inline Atom root() {
	return Atom("sean", 1);
}

// The video description of a sample of the tiles, whose size is the size of a tile.
inline QuickTime::SampleDescription tileDescription(const char *format, uint16 width, uint16 height) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = fourCC(format);
	description.dataRefIndex = 1;
	description.video.width = width;
	description.video.height = height;
	description.video.depth = 24;
	return description;
}

// The atoms of the world of a movie of the second format
inline Atom stringAtom(int32 id, const char *text, uint32 usage = 1) {
	Writer w;
	w.u16(usage).u16(Common::String(text).size()).text(text).u8(0);
	return Atom("vrsg", id, w.data());
}

inline Atom encodingAtom(int32 id, uint32 encoding) {
	return Atom("vrse", id, Writer().u32(encoding).data());
}

inline Atom worldHeaderAtom(uint32 defaultNode, uint32 major = 2) {
	return Atom("vrsc", 1, Writer().u16(major).u16(0).u32(0).u32(defaultNode).u32(0).u32(0).u32(0).data());
}

inline Atom imagingAtom(int32 id, uint32 mode, uint32 valid, uint32 correction, uint32 quality, uint32 directDraw) {
	Writer w;
	w.u16(2).u16(0).u32(mode).u32(valid).u32(correction).u32(quality).u32(directDraw).zeros(32);
	return Atom("impn", id, w.data());
}

inline Atom nodeLocationAtom(const char *type, uint32 flags = 0) {
	return Atom("nloc", 1, Writer().u16(2).u16(0).tag(type).u32(flags).u32(0).u32(0).u32(0).data());
}

inline Atom nodeAtom(int32 id, const char *type, uint32 flags = 0) {
	Atom node("vrni", id);
	node.add(nodeLocationAtom(type, flags));
	return node;
}

inline Atom nodeHeaderAtom(const char *type, int32 nodeId, int32 nameId) {
	return Atom("ndhd", 1, Writer().u16(2).u16(0).tag(type).i32(nodeId).i32(nameId).u32(0).u32(0).u32(0).data());
}

// What a hot spot atom says: every field of the 'hsin' atom, with the values of a plain hot spot
// unless the test sets others
struct HotSpotSpec {
	uint32 id;
	const char *type;
	uint32 major;
	int32 nameId;
	int32 cursors[3];
	float bestPan;
	float bestTilt;
	float bestFov;
	float centerX;
	float centerY;
	int16 rect[4]; // top, left, bottom, right
	uint32 flags;

	HotSpotSpec(uint32 spotId = 1, const char *spotType = "undf") : id(spotId), type(spotType), major(2), nameId(0), bestPan(0.0f), bestTilt(0.0f),
		bestFov(0.0f), centerX(0.0f), centerY(0.0f), flags(0) {
		cursors[0] = cursors[1] = cursors[2] = 0;
		rect[0] = rect[1] = rect[2] = rect[3] = 0;
	}

	Atom atom() const {
		Writer w;
		w.u16(major).u16(0).tag(type).i32(nameId).i32(0).i32(cursors[0]).i32(cursors[1]).i32(cursors[2]);
		w.f32(bestPan).f32(bestTilt).f32(bestFov).f32(centerX).f32(centerY);
		w.u16((uint16)rect[0]).u16((uint16)rect[1]).u16((uint16)rect[2]).u16((uint16)rect[3]);
		w.u32(flags).u32(0).u32(0);
		Atom hotSpot("hots", (int32)id);
		hotSpot.add(Atom("hsin", 1, w.data()));
		return hotSpot;
	}
};

inline Atom linkAtom(uint32 toNode, uint32 validMask, float pan, float tilt, float fov, float centerX = 0.0f, float centerY = 0.0f) {
	Writer w;
	w.u16(2).u16(0).u32(toNode).u32(0).f32(0.0f).f32(0.0f).f32(0.0f).f32(0.0f).f32(0.0f);
	w.u32(validMask).f32(pan).f32(tilt).f32(fov).f32(centerX).f32(centerY).f32(0.0f).u32(0).u32(0).u32(0);
	return Atom("link", 1, w.data());
}

// The panorama atom of a sample, with the values of a plain cylinder unless the test sets others
struct PanoramaSpec {
	uint32 imageReference;
	uint32 hotSpotReference;
	float minPan;
	float maxPan;
	float minTilt;
	float maxTilt;
	float minFov;
	float maxFov;
	float defaultPan;
	float defaultTilt;
	float defaultFov;
	uint32 imageWidth;
	uint32 imageHeight;
	uint32 framesAcross;
	uint32 framesDown;
	uint32 hotSpotWidth;
	uint32 hotSpotHeight;
	uint32 flags;
	uint32 type;
	uint32 truncateTo;   // when not 0, the atom keeps only this many bytes

	PanoramaSpec() : imageReference(1), hotSpotReference(0), minPan(0.0f), maxPan(360.0f), minTilt(-30.0f), maxTilt(30.0f), minFov(5.0f), maxFov(60.0f),
		defaultPan(10.0f), defaultTilt(0.0f), defaultFov(45.0f), imageWidth(64), imageHeight(96), framesAcross(1), framesDown(2), hotSpotWidth(0),
		hotSpotHeight(0), flags(0), type(0), truncateTo(0) {}

	Atom atom() const {
		Writer w;
		w.u16(2).u16(0).u32(imageReference).u32(hotSpotReference);
		w.f32(minPan).f32(maxPan).f32(minTilt).f32(maxTilt).f32(minFov).f32(maxFov).f32(defaultPan).f32(defaultTilt).f32(defaultFov);
		w.u32(imageWidth).u32(imageHeight).u16(framesAcross).u16(framesDown).u32(hotSpotWidth).u32(hotSpotHeight).u16(framesAcross).u16(framesDown);
		w.u32(flags).u32(type).u32(0);
		Bytes data = w.data();
		if (truncateTo && truncateTo < data.size())
			data.resize(truncateTo);

		return Atom("pdat", 1, data);
	}
};

inline Atom limitAtom(const char *type, float minimum, float maximum) {
	return Atom(type, 1, Writer().f32(minimum).f32(maximum).data());
}

// A movie of tracks whose samples are kept in memory; the sample tables are made when the movie is
// finished.
class Movie : public QuickTimeVr::MovieSource {
public:
	explicit Movie(uint32 timeScale = 600) { _movie.timeScale = (QuickTime::TimeScale)timeScale; }

	const QuickTime::MovieInfo &info() const override { return _movie; }

	bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override {
		for (uint i = 0; i < _movie.tracks.size(); i++) {
			if (&_movie.tracks[i] == &track && sample < _samples[i].size()) {
				data = _samples[i][sample];
				return true;
			}
		}

		return false;
	}

	// Add a track and answer its place in the movie; media time scale of the track is the one of
	// the movie.
	uint addTrack(uint32 id, const char *mediaType, bool enabled = true) {
		QuickTime::TrackInfo track;
		track.hasTkhd = true;
		track.id = id;
		track.flags = enabled ? 0xF : 0xE;
		track.media.type = fourCC(mediaType);
		track.media.kind = QuickTime::mediaKindOf(track.media.type);
		track.media.timeScale = _movie.timeScale;
		_movie.tracks.push_back(track);
		_samples.push_back(Common::Array<Bytes>());
		_descriptionIds.push_back(Common::Array<uint32>());
		_durations.push_back(Common::Array<uint32>());
		_sync.push_back(Common::Array<bool>());
		return _movie.tracks.size() - 1;
	}

	void addDescription(uint track, const QuickTime::SampleDescription &description) {
		_movie.tracks[track].media.samples.descriptions.push_back(description);
	}

	// A description of a kind that the VR code reads from its bytes: the data that follows the 16
	// bytes of its header.
	void addDataDescription(uint track, const char *format, const Bytes &data) {
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaOther;
		description.format = fourCC(format);
		description.dataRefIndex = 1;
		description.data = data;
		addDescription(track, description);
	}

	void addSample(uint track, const Bytes &data, uint32 duration, bool sync = true, uint32 descriptionId = 1) {
		_samples[track].push_back(data);
		_durations[track].push_back(duration);
		_sync[track].push_back(sync);
		_descriptionIds[track].push_back(descriptionId);
	}

	// Make a track refer to other tracks by id, as its 'tref' atom does.
	void addReference(uint track, const char *type, uint32 targetId) {
		QuickTime::TrackInfo &owner = _movie.tracks[track];
		for (uint i = 0; i < owner.references.size(); i++) {
			if (owner.references[i].type == fourCC(type)) {
				owner.references[i].trackIds.push_back(targetId);
				return;
			}
		}

		QuickTime::TrackReference reference;
		reference.type = fourCC(type);
		reference.trackIds.push_back(targetId);
		owner.references.push_back(reference);
	}

	void addUserData(const char *type, const Bytes &data) {
		QuickTime::UserDataItem item;
		item.type = fourCC(type);
		item.data = data;
		_movie.userData.push_back(item);
	}

	void addMediaInfoAtom(uint track, const char *type, const Bytes &data) {
		QuickTime::UserDataItem item;
		item.type = fourCC(type);
		item.data = data;
		_movie.tracks[track].media.mediaInfoAtoms.push_back(item);
	}

	void setEdits(uint track, const Common::Array<QuickTime::EditEntry> &edits) {
		_movie.tracks[track].hasEditList = true;
		_movie.tracks[track].edits = edits;
	}

	// Make the tables of the samples. The movie lasts as long as its longest track.
	void finish() {
		for (uint t = 0; t < _movie.tracks.size(); t++) {
			QuickTime::TrackInfo &track = _movie.tracks[t];
			QuickTime::SampleTable &table = track.media.samples;
			uint32 total = 0;

			table.hasStsd = table.hasStts = table.hasStsc = table.hasStsz = table.hasStco = true;
			table.timeToSample.clear();
			table.sampleToChunk.clear();
			table.sizes.clear();
			table.chunkOffsets.clear();
			table.syncSamples.clear();

			bool allSync = true;
			for (uint i = 0; i < _samples[t].size(); i++) {
				uint32 duration = _durations[t][i];
				if (!table.timeToSample.empty() && table.timeToSample.back().duration == duration) {
					table.timeToSample.back().count++;
				} else {
					QuickTime::TimeToSampleEntry run;
					run.count = 1;
					run.duration = duration;
					table.timeToSample.push_back(run);
				}

				total += duration;
				table.sizes.push_back(_samples[t][i].size());
				table.chunkOffsets.push_back(1000 + i * 100);

				if (table.sampleToChunk.empty() || table.sampleToChunk.back().descriptionId != _descriptionIds[t][i]) {
					QuickTime::SampleToChunkEntry run;
					run.firstChunk = i;
					run.samplesPerChunk = 1;
					run.descriptionId = _descriptionIds[t][i];
					table.sampleToChunk.push_back(run);
				}

				if (_sync[t][i])
					table.syncSamples.push_back(i);
				else
					allSync = false;
			}

			table.hasStss = !allSync;
			if (allSync)
				table.syncSamples.clear();

			table.constantSize = 0;
			table.declaredSamples = _samples[t].size();
			table.finish();

			track.media.duration = total;
			track.duration = total;
			if ((uint32)_movie.duration < total)
				_movie.duration = total;
		}
	}

	// Change a byte of a sample that was added: the sample of a track, by the place of the track
	void corruptSample(uint track, uint sample, uint offset, byte value) { _samples[track][sample][offset] = value; }

	QuickTime::MovieInfo &movie() { return _movie; }

private:
	QuickTime::MovieInfo _movie;
	Common::Array<Common::Array<Bytes> > _samples;
	Common::Array<Common::Array<uint32> > _descriptionIds;
	Common::Array<Common::Array<uint32> > _durations;
	Common::Array<Common::Array<bool> > _sync;
};

// A movie of the second format with one panorama node (id 7): its world, node info, panorama
// sample, a track of tiles and one of hot spot tiles. The tracks are 1 'qtvr', 2 'pano', 3 the
// tiles and 4 the hot spot tiles; a test changes what it needs before build().
struct PanoramaMovie {
	Movie movie;
	PanoramaSpec spec;
	Atom nodeInfo;                  // the node info of the node
	Atom extraAtoms;                // atoms that follow 'pdat' in the sample: their children are added
	Atom world;                     // the world; the default one when its type is 0
	uint16 tileWidth;
	uint16 tileHeight;
	uint32 tileCount;
	uint32 tileDuration;
	uint16 hotSpotTileWidth;
	uint16 hotSpotTileHeight;
	bool withHotSpotTrack;
	bool withImageReference;

	PanoramaMovie() : movie(600), tileWidth(64), tileHeight(48), tileCount(2), tileDuration(300), hotSpotTileWidth(64), hotSpotTileHeight(48),
		withHotSpotTrack(false), withImageReference(true) {
		nodeInfo = root();
		nodeInfo.add(stringAtom(1, "Hall")).add(nodeHeaderAtom("pano", 7, 1));
	}

	Atom defaultWorld() const {
		Atom nodes("vrnp", 1);
		nodes.add(nodeAtom(7, "pano"));
		Atom result = root();
		result.add(worldHeaderAtom(7)).add(nodes);
		return result;
	}

	void build() {
		uint qtvr = movie.addTrack(1, "qtvr");
		movie.addDataDescription(qtvr, "qtvr", containerImage(world.type ? world : defaultWorld()));
		movie.addSample(qtvr, containerImage(nodeInfo), tileCount * tileDuration);
		movie.addReference(qtvr, "pano", 2);

		uint pano = movie.addTrack(2, "pano");
		movie.addDataDescription(pano, "\0\0\0\0", Bytes());
		Atom sample = root();
		sample.add(spec.atom());
		for (uint i = 0; i < extraAtoms.children.size(); i++)
			sample.add(extraAtoms.children[i]);

		movie.addSample(pano, containerImage(sample), tileCount * tileDuration);
		if (withImageReference)
			movie.addReference(pano, "imgt", 3);

		uint tiles = movie.addTrack(3, "vide");
		movie.addDescription(tiles, tileDescription("raw ", tileWidth, tileHeight));
		for (uint32 i = 0; i < tileCount; i++)
			movie.addSample(tiles, Bytes(), tileDuration);

		if (withHotSpotTrack) {
			uint hot = movie.addTrack(4, "vide");
			movie.addDescription(hot, tileDescription("smc ", hotSpotTileWidth, hotSpotTileHeight));
			for (uint32 i = 0; i < tileCount; i++)
				movie.addSample(hot, Bytes(), tileDuration);

			movie.addReference(pano, "hott", 4);
		}

		movie.finish();
	}
};

// A decoder that answers the tiles from a table: a picture of a size and a pixel in every corner of
// the sample's number.
class NumberedDecoder : public QuickTimeVr::TileDecoder {
public:
	NumberedDecoder() : _width(4), _height(4), _calls(0) {}

	void setTileSize(int width, int height) {
		_width = width;
		_height = height;
	}

	void fail(uint32 sample) { _failing.push_back(sample); }

	uint calls() const { return _calls; }

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
		_calls++;
		for (uint i = 0; i < _failing.size(); i++) {
			if (_failing[i] == sample)
				return false;
		}

		tile.create(_width, _height, format);
		for (int y = 0; y < _height; y++) {
			for (int x = 0; x < _width; x++)
				put(tile, x, y, color(sample, x, y));
		}

		return true;
	}

	// The value that pixel (x, y) of the tile of a sample has: the number of the sample and the
	// place in the tile, so that a pixel tells where it came from.
	static uint32 color(uint32 sample, int x, int y) { return ((sample & 0xFF) << 16) | ((uint32)(x & 0xFF) << 8) | (uint32)(y & 0xFF); }

private:
	static void put(Graphics::ManagedSurface &tile, int x, int y, uint32 value) {
		byte *at = (byte *)tile.getBasePtr(x, y);
		switch (tile.format.bytesPerPixel) {
		case 1:
			at[0] = (byte)(value >> 16);
			break;
		case 2: {
			// the number of the sample in the first byte, the place in the second
			uint16 *word = (uint16 *)at;
			*word = (uint16)(((value >> 16) << 8) | (((value >> 8) & 0xF) << 4) | (value & 0xF));
			break;
		}
		default:
			// the pixel is written as a word of the format: the three bytes after the shifts of its
			// colours
			for (int i = 0; i < tile.format.bytesPerPixel; i++)
				at[i] = 0;

			at[0] = (byte)(value >> 16);
			if (tile.format.bytesPerPixel >= 3) {
				at[1] = (byte)(value >> 8);
				at[2] = (byte)value;
			}
			break;
		}
	}

	int _width;
	int _height;
	uint _calls;
	Common::Array<uint32> _failing;
};

} // End of namespace QuickTimeVrDataTest

#endif

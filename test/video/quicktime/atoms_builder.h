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

#ifndef TEST_VIDEO_QUICKTIME_ATOMS_BUILDER_H
#define TEST_VIDEO_QUICKTIME_ATOMS_BUILDER_H

// Builds small QuickTime movies in memory for the tests of the atom reader and the time map.

#include "common/array.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/str.h"

namespace QuickTimeTestAtoms {

typedef Common::Array<byte> Bytes;

// A small deterministic generator, so that a failure repeats.
class Random {
public:
	explicit Random(uint32 seed) : _state(seed) {}

	uint32 next() {
		_state = _state * 1664525u + 1013904223u;
		return _state >> 8;
	}

	uint32 below(uint32 limit) { return limit ? next() % limit : 0; }

private:
	uint32 _state;
};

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

	Writer &u64(uint64 value) {
		u32((uint32)(value >> 32));
		return u32((uint32)value);
	}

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

inline Bytes atom(const char *type, const Bytes &content) {
	Writer w;
	w.u32(content.size() + 8).tag(type).bytes(content);
	return w.data();
}

// An atom with a 64 bit size field.
inline Bytes atomWide(const char *type, const Bytes &content) {
	Writer w;
	w.u32(1).tag(type).u64((uint64)content.size() + 16).bytes(content);
	return w.data();
}

// An atom whose size field is 0: it runs to the end of the file.
inline Bytes atomToEnd(const char *type, const Bytes &content) {
	Writer w;
	w.u32(0).tag(type).bytes(content);
	return w.data();
}

inline Bytes join(const Bytes &a, const Bytes &b) {
	Writer w;
	w.bytes(a).bytes(b);
	return w.data();
}

inline Bytes join(const Bytes &a, const Bytes &b, const Bytes &c) {
	return join(join(a, b), c);
}

inline Bytes join(const Bytes &a, const Bytes &b, const Bytes &c, const Bytes &d) {
	return join(join(a, b, c), d);
}

inline Bytes join(const Bytes &a, const Bytes &b, const Bytes &c, const Bytes &d, const Bytes &e) {
	return join(join(a, b, c, d), e);
}

inline uint32 adler32(const Bytes &data) {
	uint32 a = 1, b = 0;
	for (uint i = 0; i < data.size(); i++) {
		a = (a + data[i]) % 65521;
		b = (b + a) % 65521;
	}
	return (b << 16) | a;
}

// A valid zlib stream that stores its data without compressing it (blocks of at most 65535 bytes).
inline Bytes zlibStored(const Bytes &data) {
	Writer w;
	w.u8(0x78).u8(0x01);
	uint32 pos = 0;
	do {
		uint32 count = MIN<uint32>(65535, data.size() - pos);
		bool last = pos + count >= data.size();
		w.u8(last ? 1 : 0);
		w.u8(count & 0xFF).u8(count >> 8).u8(~count & 0xFF).u8((~count >> 8) & 0xFF);
		for (uint32 i = 0; i < count; i++)
			w.u8(data[pos + i]);
		pos += count;
	} while (pos < data.size());
	w.u32(adler32(data));
	return w.data();
}

struct EditSpec {
	uint32 duration;
	int32 mediaTime;
	uint32 rate;  // 16.16
	EditSpec(uint32 d = 0, int32 m = 0, uint32 r = 0x10000) : duration(d), mediaTime(m), rate(r) {}
};

struct RunSpec {  // 'stts' entry
	uint32 count;
	uint32 duration;
	RunSpec(uint32 c = 0, uint32 d = 0) : count(c), duration(d) {}
};

struct ChunkSpec {  // 'stsc' entry, firstChunk as the file writes it (1-based)
	uint32 firstChunk;
	uint32 samplesPerChunk;
	uint32 descriptionId;
	ChunkSpec(uint32 f = 1, uint32 s = 1, uint32 d = 1) : firstChunk(f), samplesPerChunk(s), descriptionId(d) {}
};

struct TrackSpec {
	// 'tkhd'
	uint32 id;
	uint32 flags;
	uint32 duration;  // movie time scale
	int layer;
	uint32 alternateGroup;
	int volume;
	uint32 width;  // pixels
	uint32 height;
	// 'mdhd' and 'hdlr'
	const char *mediaType;
	uint32 mediaTimeScale;
	uint32 mediaDuration;
	uint32 language;
	uint32 quality;
	// 'elst'
	bool hasEdits;
	Common::Array<EditSpec> edits;
	// 'stbl'
	Common::Array<Bytes> descriptions;  // complete entries of 'stsd'
	Common::Array<RunSpec> times;
	Common::Array<ChunkSpec> chunks;
	uint32 constantSize;
	Common::Array<uint32> sizes;
	Common::Array<uint32> offsets;
	bool wideOffsets;
	bool hasSync;
	Common::Array<uint32> sync;  // 1-based as in the file

	TrackSpec() : id(1), flags(3), duration(0), layer(0), alternateGroup(0), volume(0), width(0), height(0),
		mediaType("vide"), mediaTimeScale(600), mediaDuration(0), language(0), quality(0), hasEdits(false),
		constantSize(0), wideOffsets(false), hasSync(false) {}
};

inline Bytes videoDescription(const char *format, uint32 width, uint32 height, uint32 depth, int clutId = -1) {
	Writer w;
	w.u32(86).tag(format).zeros(6).u16(1);
	w.u16(0).u16(0).tag("test");
	w.u32(0).u32(512);
	w.u16(width).u16(height);
	w.u32(0x480000).u32(0x480000);
	w.u32(0).u16(1);
	w.pascal("Test codec", 32);
	w.u16(depth).u16((uint32)clutId);
	return w.data();
}

inline Bytes soundDescription(const char *format, uint32 channels, uint32 bits, uint32 rate, uint32 version = 0) {
	Writer w;
	w.u32(version == 1 ? 52 : 36).tag(format).zeros(6).u16(1);
	w.u16(version).u16(0).tag("test");
	w.u16(channels).u16(bits).u16(0).u16(0).u32(rate << 16);
	if (version == 1)
		w.u32(64).u32(34).u32(34 * channels).u32(2);
	return w.data();
}

inline Bytes otherDescription(const char *format, uint32 payloadSize) {
	Writer w;
	w.u32(16 + payloadSize).tag(format).zeros(6).u16(1);
	for (uint32 i = 0; i < payloadSize; i++)
		w.u8(i);
	return w.data();
}

inline Bytes mvhd(uint32 timeScale, uint32 duration, uint32 rate = 0x10000, uint32 volume = 0x100) {
	Writer w;
	w.u32(0).u32(0xD0000000).u32(0xD0000001).u32(timeScale).u32(duration).u32(rate).u16(volume).zeros(10);
	const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
	for (int i = 0; i < 9; i++)
		w.u32(matrix[i]);
	w.u32(11).u32(22).u32(33).u32(44).u32(55).u32(66).u32(77);
	return atom("mvhd", w.data());
}

inline Bytes tkhd(const TrackSpec &t) {
	Writer w;
	w.u32(t.flags).u32(1).u32(2).u32(t.id).u32(0).u32(t.duration).zeros(8);
	w.u16((uint32)t.layer).u16(t.alternateGroup).u16((uint32)t.volume).u16(0);
	const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
	for (int i = 0; i < 9; i++)
		w.u32(matrix[i]);
	w.u32(t.width << 16).u32(t.height << 16);
	return atom("tkhd", w.data());
}

inline Bytes elst(const Common::Array<EditSpec> &edits) {
	Writer w;
	w.u32(0).u32(edits.size());
	for (uint i = 0; i < edits.size(); i++)
		w.u32(edits[i].duration).u32((uint32)edits[i].mediaTime).u32(edits[i].rate);
	return atom("elst", w.data());
}

inline Bytes mdhd(const TrackSpec &t) {
	Writer w;
	w.u32(0).u32(1).u32(2).u32(t.mediaTimeScale).u32(t.mediaDuration).u16(t.language).u16(t.quality);
	return atom("mdhd", w.data());
}

inline Bytes hdlr(const char *componentType, const char *subType, const char *name = "") {
	Writer w;
	w.u32(0).tag(componentType).tag(subType).u32(0).u32(0).u32(0);
	w.u8(Common::String(name).size());
	for (const char *p = name; *p; p++)
		w.u8((byte)*p);
	return atom("hdlr", w.data());
}

inline Bytes stbl(const TrackSpec &t) {
	Writer stsd;
	stsd.u32(0).u32(t.descriptions.size());
	for (uint i = 0; i < t.descriptions.size(); i++)
		stsd.bytes(t.descriptions[i]);

	Writer stts;
	stts.u32(0).u32(t.times.size());
	for (uint i = 0; i < t.times.size(); i++)
		stts.u32(t.times[i].count).u32(t.times[i].duration);

	Writer stsc;
	stsc.u32(0).u32(t.chunks.size());
	for (uint i = 0; i < t.chunks.size(); i++)
		stsc.u32(t.chunks[i].firstChunk).u32(t.chunks[i].samplesPerChunk).u32(t.chunks[i].descriptionId);

	Writer stsz;
	stsz.u32(0).u32(t.constantSize).u32(t.constantSize ? 0 : t.sizes.size());
	for (uint i = 0; i < t.sizes.size() && !t.constantSize; i++)
		stsz.u32(t.sizes[i]);

	Writer stco;
	stco.u32(0).u32(t.offsets.size());
	for (uint i = 0; i < t.offsets.size(); i++) {
		if (t.wideOffsets)
			stco.u64(t.offsets[i]);
		else
			stco.u32(t.offsets[i]);
	}

	Bytes all = join(atom("stsd", stsd.data()), atom("stts", stts.data()), atom("stsc", stsc.data()), atom("stsz", stsz.data()));
	all = join(all, atom(t.wideOffsets ? "co64" : "stco", stco.data()));
	if (t.hasSync) {
		Writer stss;
		stss.u32(0).u32(t.sync.size());
		for (uint i = 0; i < t.sync.size(); i++)
			stss.u32(t.sync[i]);
		all = join(all, atom("stss", stss.data()));
	}
	return atom("stbl", all);
}

inline Bytes trak(const TrackSpec &t) {
	Bytes body = tkhd(t);
	if (t.hasEdits)
		body = join(body, atom("edts", elst(t.edits)));

	Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
	Bytes dinf = atom("dinf", dref);
	Bytes minf = join(hdlr("dhlr", "alis", "Handler"), dinf, stbl(t));
	Bytes mdia = atom("mdia", join(mdhd(t), hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
	return atom("trak", join(body, mdia));
}

// A video track of count frames, one per chunk, all of them key frames unless keyEvery says
// otherwise.
inline TrackSpec videoTrack(uint32 count, uint32 frameDuration, uint32 mediaTimeScale = 600, uint32 keyEvery = 0) {
	TrackSpec t;
	t.mediaType = "vide";
	t.mediaTimeScale = mediaTimeScale;
	t.mediaDuration = count * frameDuration;
	t.width = 64;
	t.height = 48;
	t.descriptions.push_back(videoDescription("rle ", 64, 48, 8));
	t.times.push_back(RunSpec(count, frameDuration));
	t.chunks.push_back(ChunkSpec(1, 1, 1));
	for (uint32 i = 0; i < count; i++) {
		t.sizes.push_back(100 + i);
		t.offsets.push_back(1000 + i * 200);
	}
	if (keyEvery) {
		t.hasSync = true;
		for (uint32 i = 0; i < count; i += keyEvery)
			t.sync.push_back(i + 1);
	}
	return t;
}

// A sound track of frames sample frames in chunks of framesPerChunk, bytesPerFrame bytes each.
inline TrackSpec soundTrack(uint32 frames, uint32 framesPerChunk, uint32 rate, uint32 bytesPerFrame = 2) {
	TrackSpec t;
	t.id = 2;
	t.mediaType = "soun";
	t.mediaTimeScale = rate;
	t.mediaDuration = frames;
	t.descriptions.push_back(soundDescription("twos", 1, bytesPerFrame * 8, rate));
	t.times.push_back(RunSpec(frames, 1));
	t.chunks.push_back(ChunkSpec(1, framesPerChunk, 1));
	t.constantSize = bytesPerFrame;
	uint32 chunks = (frames + framesPerChunk - 1) / framesPerChunk;
	for (uint32 i = 0; i < chunks; i++)
		t.offsets.push_back(5000 + i * framesPerChunk * bytesPerFrame);
	return t;
}

inline Bytes moov(uint32 timeScale, uint32 duration, const Common::Array<TrackSpec> &tracks) {
	Bytes body = mvhd(timeScale, duration);
	for (uint i = 0; i < tracks.size(); i++)
		body = join(body, trak(tracks[i]));
	return atom("moov", body);
}

// A whole file: an 'mdat' of the given size, then the 'moov'.
inline Bytes movieFile(uint32 timeScale, uint32 duration, const Common::Array<TrackSpec> &tracks, uint32 mdatSize = 0) {
	Writer mdat;
	mdat.zeros(mdatSize);
	return join(atom("mdat", mdat.data()), moov(timeScale, duration, tracks));
}

class MovieStream {
public:
	explicit MovieStream(const Bytes &bytes) : _bytes(bytes), _stream(_bytes.data(), _bytes.size()) {}
	Common::MemoryReadStream *stream() { return &_stream; }

private:
	Bytes _bytes;
	Common::MemoryReadStream _stream;
};

} // End of namespace QuickTimeTestAtoms

#endif

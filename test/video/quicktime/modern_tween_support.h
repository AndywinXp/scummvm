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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TWEEN_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_TWEEN_SUPPORT_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/array.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_media_support.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

// What the tests of the tween, time code and music handlers share: the folder of the reference
// files, a host of one track whose media is a list of byte strings, and a builder of QuickTime atom
// containers.

namespace QuickTimeModernTweenTest {

/**
 * The folder with the reference files of QuickTime, named by
 * QUICKTIME_MTWEEN_REFS: empty when the variable is not set, and then the tests
 * that need the files do nothing.
 */
inline Common::String refsFolder() {
	const char *folder = getenv("QUICKTIME_MTWEEN_REFS");
	return folder ? Common::String(folder) : Common::String();
}

/**
 * The folder of the movies of the corpus (QUICKTIME_TEST_MOVIES), empty when
 * not set.
 */
inline Common::String moviesFolder() {
	const char *folder = getenv("QUICKTIME_TEST_MOVIES");
	return folder ? Common::String(folder) : Common::String();
}

/**
 * Installs the null system for the life of the object: the file system, the
 * mutexes and the clock need one.
 */
class System {
public:
	System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
#endif
	}

	~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::uninstall_null_g_system();
#endif
	}
};

/** The bytes of a file; false when it cannot be read. */
inline bool readFile(const Common::String &path, Common::Array<byte> &bytes) {
	Common::FSNode node{Common::Path(path)};
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	const int64 size = stream->size();
	bytes.resize((uint32)size);
	const uint32 got = size ? stream->read(bytes.data(), (uint32)size) : 0;
	delete stream;
	return got == (uint32)size;
}

/**
 * The lines of a text file that are not empty, without the lines that start
 * with #.
 */
inline Common::Array<Common::String> readLines(const Common::String &path) {
	Common::Array<Common::String> lines;
	Common::Array<byte> bytes;
	if (!readFile(path, bytes))
		return lines;

	Common::String line;
	for (uint i = 0; i <= bytes.size(); i++) {
		if (i == bytes.size() || bytes[i] == '\n') {
			if (!line.empty() && line[0] != '#')
				lines.push_back(line);

			line.clear();
		} else if (bytes[i] != '\r') {
			line += (char)bytes[i];
		}
	}

	return lines;
}

/** The fields of a line, separated by single spaces. */
inline Common::Array<Common::String> splitFields(const Common::String &line, char separator = ' ') {
	Common::Array<Common::String> fields;
	Common::String field;
	for (uint i = 0; i < line.size(); i++) {
		if (line[i] == separator && fields.size() < 8) {
			fields.push_back(field);
			field.clear();
		} else {
			field += line[i];
		}
	}

	fields.push_back(field);
	return fields;
}

inline uint32 hexValue(const Common::String &text) {
	uint32 value = 0;
	for (uint i = 0; i < text.size(); i++) {
		const char c = text[i];
		value = value * 16 + (uint32)(c >= 'a' ? c - 'a' + 10 : (c >= 'A' ? c - 'A' + 10 : c - '0'));
	}

	return value;
}

inline Common::Array<byte> hexBytes(const Common::String &text) {
	Common::Array<byte> bytes;
	for (uint i = 0; i + 1 < text.size(); i += 2)
		bytes.push_back((byte)hexValue(text.substr(i, 2)));

	return bytes;
}

/**
 * Byte strings that grow with the numbers of the QuickTime file formats, big
 * endian.
 */
class Bytes {
public:
	Bytes &u8(uint v) {
		_bytes.push_back((byte)v);
		return *this;
	}

	Bytes &u16(uint v) {
		_bytes.push_back((byte)(v >> 8));
		_bytes.push_back((byte)v);
		return *this;
	}

	Bytes &u32(uint32 v) {
		u16(v >> 16);
		return u16(v & 0xFFFF);
	}

	Bytes &tag(const char *four) {
		for (int i = 0; i < 4; i++)
			_bytes.push_back((byte)four[i]);

		return *this;
	}

	Bytes &append(const Common::Array<byte> &other) {
		for (uint i = 0; i < other.size(); i++)
			_bytes.push_back(other[i]);

		return *this;
	}

	const Common::Array<byte> &bytes() const { return _bytes; }
	uint size() const { return _bytes.size(); }

private:
	Common::Array<byte> _bytes;
};

/**
 * One atom of a QuickTime atom container: a type, an id, and either data or
 * children.
 */
class AtomBuilder {
public:
	AtomBuilder(uint32 type, int32 id) : _type(type), _id(id) {}

	AtomBuilder(const char *type, int32 id) : _type(READ_BE_UINT32(type)), _id(id) {}

	/** The type of an atom whose first two characters are 0 ("\0\0in"). */
	static uint32 shortType(const char *two) { return ((uint32)(byte)two[0] << 8) | (byte)two[1]; }

	AtomBuilder &data(const Common::Array<byte> &bytes) {
		_data = bytes;
		return *this;
	}

	AtomBuilder &data(const Bytes &bytes) { return data(bytes.bytes()); }

	AtomBuilder &child(const AtomBuilder &atom) {
		_children.push_back(atom);
		return *this;
	}

	void write(Bytes &out) const {
		Bytes body;
		for (uint i = 0; i < _children.size(); i++)
			_children[i].write(body);

		out.u32(20 + _data.size() + body.size());
		out.u32(_type);
		out.u32((uint32)_id);
		out.u16(0);
		out.u16(_children.size());
		out.u32(0);
		out.append(_data);
		out.append(body.bytes());
	}

private:
	uint32 _type;
	int32 _id;
	Common::Array<byte> _data;
	Common::Array<AtomBuilder> _children;
};

/**
 * The image of an atom container: twelve bytes of header and the root atom,
 * whose children are the atoms that are given.
 */
inline Common::Array<byte> makeContainer(const Common::Array<AtomBuilder> &atoms) {
	AtomBuilder root("sean", 1);
	for (uint i = 0; i < atoms.size(); i++)
		root.child(atoms[i]);

	Bytes out;
	for (int i = 0; i < 12; i++)
		out.u8(0);

	root.write(out);
	return out.bytes();
}

/**
 * A host with one track whose media is a list of byte strings (the samples),
 * each with a duration in the 600 ticks of a second of the media, and the
 * description of the samples that the test gives.
 */
class Host : public QuickTimeModernMediaTest::FakeHost {
public:
	explicit Host(QuickTime::Version version = QuickTime::kVersion3_0)
		: QuickTimeModernMediaTest::FakeHost(version), _matrixDirty(false), _target(nullptr), _targetId(0) {}

	/**
	 * Make the media: the samples are laid out one after the other in the file,
	 * and the table of sizes names each.
	 *
	 * @param description  What follows the 16 byte header of the description.
	 */
	void makeSamples(const Common::Array<Common::Array<byte> > &samples, const Common::Array<uint32> &durations, QuickTime::OSType type,
			const Common::Array<byte> &description) {
		QuickTime::MediaInfo &media = _track.media;
		media = QuickTime::MediaInfo();
		media.timeScale = 600;
		media.type = type;
		media.hasMdhd = true;

		QuickTime::SampleDescription desc;
		desc.kind = QuickTime::kMediaOther;
		desc.format = type;
		desc.dataRefIndex = 1;
		desc.data = description;
		media.samples.hasStsd = true;
		media.samples.descriptions.push_back(desc);

		uint32 total = 0;
		_file.clear();
		for (uint i = 0; i < 64; i++)
			_file.push_back(0);

		for (uint i = 0; i < samples.size(); i++) {
			QuickTime::TimeToSampleEntry timing;
			timing.count = 1;
			timing.duration = durations[i];
			media.samples.timeToSample.push_back(timing);
			media.samples.sizes.push_back(samples[i].size());
			media.samples.chunkOffsets.push_back(_file.size());
			for (uint b = 0; b < samples[i].size(); b++)
				_file.push_back(samples[i][b]);

			total += durations[i];
		}

		media.duration = total;
		media.samples.hasStts = true;
		media.samples.constantSize = 0;
		media.samples.declaredSamples = samples.size();
		media.samples.hasStsz = true;
		QuickTime::SampleToChunkEntry chunks;
		chunks.firstChunk = 0;
		chunks.samplesPerChunk = 1;
		chunks.descriptionId = 1;
		media.samples.sampleToChunk.push_back(chunks);
		media.samples.hasStsc = true;
		media.samples.hasStco = true;
		media.samples.finish();

		_track.width = 64 << 16;
		_track.height = 48 << 16;
		_track.duration = total;

		const uint32 id = _streams.add(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO);
		QuickTime::ComponentResult error = 0;
		_data.reset(QuickTimeModern::DataSource::open(_manager, QuickTimeModern::StreamTable::referenceTo(id), error));
		_samples.reset(new QuickTimeModern::SampleSource(media, *_data));
		_movieInfo.timeScale = _movieScale;
		_movieInfo.duration = _movieDuration = total;
		buildEdits(false);
	}

	void makeSample(const Common::Array<byte> &sample, uint32 duration, QuickTime::OSType type, const Common::Array<byte> &description) {
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(sample);
		durations.push_back(duration);
		makeSamples(samples, durations, type, description);
	}

	void setMatrixDirty(bool dirty) override { _matrixDirty = dirty; }

	QuickTimeModern::MediaHandler *trackHandler(uint32 trackId) override { return trackId == _targetId ? _target : nullptr; }

	bool _matrixDirty;
	QuickTimeModern::MediaHandler *_target;
	uint32 _targetId;
};

} // End of namespace QuickTimeModernTweenTest

#endif

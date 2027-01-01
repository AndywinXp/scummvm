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

#ifndef TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SUPPORT_H

// What the movies of the corpus are played with: a system with a clock that only the test moves and
// a mixer that records the stream that it is given, the lists of results of the original engine,
// and the little helpers that turn a picture into a number.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "audio/audiostream.h"
#include "audio/mixer_intern.h"
#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/graphics/null/null-graphics.h"
#include "backends/mixer/mixer.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/array.h"
#include "common/fs.h"
#include "common/hashmap.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/system.h"

#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeDecoderCorpusTest {

/** The releases, in the order of the columns of every table of the tests. */
struct Release {
	QuickTime::Version version;
	const char *tag;  // The release in the names of the lists of the original engine.
	const char *name; // The release as people write it.
};

static const uint kReleaseCount = 6;

inline const Release &releaseAt(uint index) {
	static const Release releases[kReleaseCount] = {
		{QuickTime::kVersion1_1, "11", "1.1"},
		{QuickTime::kVersion2_01, "201", "2.01"},
		{QuickTime::kVersion2_12, "212", "2.12"},
		{QuickTime::kVersion3_0, "300", "3.0"},
		{QuickTime::kVersion4_12, "412", "4.1.2"},
		{QuickTime::kVersion5_02, "502", "5.02"}
	};

	return releases[index];
}

/**
 * The releases before the third generation have their own engine and their own
 * sound output.
 */
inline bool isLegacyRelease(uint index) {
	return index < 3;
}

/**
 * The audio that a stream handed to the mixer gave, kept as it was read. The stream itself is only
 * passed on.
 */
class Tap : public Audio::AudioStream {
public:
	Tap(Audio::AudioStream *source, DisposeAfterUse::Flag dispose) : _source(source), _dispose(dispose), _capturing(false), _limit(1 << 23),
			_rate(source->getRate()), _stereo(source->isStereo()), _pulls(0) {}

	~Tap() override {
		if (_dispose == DisposeAfterUse::YES)
			delete _source;
	}

	int readBuffer(int16 *buffer, const int numSamples) override {
		const int count = _source->readBuffer(buffer, numSamples);
		_pulls++;

		if (_capturing && count > 0 && _pcm.size() + count <= _limit) {
			for (int i = 0; i < count; i++)
				_pcm.push_back(buffer[i]);
		}

		return count;
	}

	bool isStereo() const override { return _source->isStereo(); }
	int getRate() const override { return _source->getRate(); }
	bool endOfData() const override { return _source->endOfData(); }
	bool endOfStream() const override { return _source->endOfStream(); }

	/** The format that the stream had when the mixer was given it. */
	int rateAtStart() const { return _rate; }
	bool stereoAtStart() const { return _stereo; }

	void startCapture() {
		_pcm.clear();
		_capturing = true;
	}

	void stopCapture() { _capturing = false; }

	/** The sound that was kept goes; the capture is not running any more. */
	void releaseCapture() {
		_capturing = false;
		_pcm.clear();
	}
	const Common::Array<int16> &pcm() const { return _pcm; }
	uint pulls() const { return _pulls; }

private:
	Audio::AudioStream *_source;
	DisposeAfterUse::Flag _dispose;
	bool _capturing;
	uint _limit;
	int _rate;
	bool _stereo;
	Common::Array<int16> _pcm;
	uint _pulls;
};

/**
 * A mixer that puts a Tap in front of every stream that it is given, and remembers them, so that a
 * test can look at what the decoder handed over and at what the mixer pulled from it. The taps live
 * as long as the mixer.
 */
class RecordingMixer : public Audio::MixerImpl {
public:
	RecordingMixer(uint sampleRate, bool stereo, uint outBufSize) : MixerImpl(sampleRate, stereo, outBufSize) {}

	~RecordingMixer() override {
		for (uint i = 0; i < _taps.size(); i++)
			delete _taps[i];
	}

	void playStream(SoundType type, Audio::SoundHandle *handle, Audio::AudioStream *input, int id, byte volume, int8 balance,
			DisposeAfterUse::Flag autofreeStream, bool permanent, bool reverseStereo) override {
		Tap *tap = new Tap(input, autofreeStream);
		_taps.push_back(tap);
		MixerImpl::playStream(type, handle, tap, id, volume, balance, DisposeAfterUse::NO, permanent, reverseStereo);
	}

	uint tapCount() const { return _taps.size(); }
	Tap *lastTap() { return _taps.empty() ? nullptr : _taps.back(); }

private:
	Common::Array<Tap *> _taps;
};

class RecordingMixerManager : public MixerManager {
public:
	void init() override {
		_mixer = new RecordingMixer(kOutputRate, true, 1024);
		_mixer->setReady(true);
	}
	void suspendAudio() override {}
	int resumeAudio() override { return 0; }
	bool isNullDevice() const override { return true; }

	RecordingMixer *recording() { return static_cast<RecordingMixer *>(_mixer); }

	static const uint kOutputRate = 22050;
};

/**
 * The system of a test: the clock is a number that the test moves, the mixer is played by the test,
 * and the screen has a format, which some decoders ask for. Files are those of the host.
 */
class System : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	// A channel of the mixer that has not played yet reads zero as its clock, so the clock starts
	// later
	System() : _millis(1000), _deviceMillis(0), _deviceFrames(0) {
		NullGraphicsManager *graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		graphics->initSize(16, 16, &format);
		_graphicsManager = graphics;
		_fsFactory = new POSIXFilesystemFactory();
	}

	/**
	 * To be called once g_system is this object: the mixer takes its mutex from
	 * there.
	 */
	void setUpMixer() {
		_mixerManager = new RecordingMixerManager();
		_mixerManager->init();
	}

	uint32 getMillis(bool skipRecord = false) override { return _millis; }
	void delayMillis(uint msecs) override { _millis += msecs; }
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override { td = TimeDate(); }
	Common::MutexInternal *createMutex() override { return new NullMutexInternal(); }
	void quit() override {}
	void logMessage(LogMessageType::Type type, const char *message) override {}

	RecordingMixer *recordingMixer() { return static_cast<RecordingMixerManager *>(_mixerManager)->recording(); }

	/**
	 * What the audio device does while time passes: the clock moves and the mixer is asked for the
	 * frames that the device would have played in that time. The device counts its own time, so a
	 * step that is not a whole number of frames does not drift.
	 */
	void advance(uint32 milliseconds) {
		_millis += milliseconds;
		_deviceMillis += milliseconds;

		const uint64 due = (uint64)_deviceMillis * RecordingMixerManager::kOutputRate / 1000;
		if (due > _deviceFrames) {
			playFrames((uint)(due - _deviceFrames));
			_deviceFrames = due;
		}
	}

	void playFrames(uint frames) {
		_scratch.resize(frames * 2);
		recordingMixer()->mixCallback((byte *)&_scratch[0], frames * 4);
	}

	void setMillis(uint32 millis) { _millis = millis; }

private:
	uint32 _millis;
	uint32 _deviceMillis;
	uint64 _deviceFrames;
	Common::Array<int16> _scratch;
};

/**
 * The system for the length of a test: it is the system of the program from the
 * making of the object to its end.
 */
class World {
public:
	World() : os(new System()) {
		g_system = os;
		os->setUpMixer();
	}

	~World() {
		g_system->destroy();
		g_system = nullptr;
	}

	System *os;
};

class SystemClock : public QuickTime::Clock {
public:
	explicit SystemClock(System *os) : _os(os) {}
	uint32 millis() override { return _os->getMillis(); }

private:
	System *_os;
};

/**
 * Where a movie of the corpus keeps data that is not in its own file: the references of the type
 * 'url ' name a file of the folder of the structure movies, as the original finds it. The aliases
 * of the corpus name a file of another disk, which the original does not find either. QuickTime
 * 1.1, 2.01 and 2.12 never open another file: they leave out the track whose data lies in one, so
 * for those releases the resolver finds nothing and the movie is compared with what the original
 * makes of it.
 */
class FolderResolver : public QuickTime::DataRefResolver {
public:
	FolderResolver(const Common::String &folder, bool opensFiles) : _folder(folder), _opensFiles(opensFiles) {}

	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
		if (!_opensFiles || ref.type != MKTAG('u', 'r', 'l', ' '))
			return nullptr;

		uint start = 0;
		for (uint i = 0; i < ref.path.size(); i++) {
			if (ref.path[i] == '/' || ref.path[i] == ':')
				start = i + 1;
		}

		Common::FSNode node(Common::Path(_folder + "/structure/" + Common::String(ref.path.c_str() + start)));
		return node.createReadStream();
	}

private:
	Common::String _folder;
	bool _opensFiles;
};

/**
 * A runtime of a release over the clock of the test, which is the clock of the
 * system.
 */
class RuntimeOwner {
public:
	RuntimeOwner(System *os, uint release, uint displayDepth = 32)
		: _clock(os), _resolver(QuickTimeAtomsFiles::corpusFolder(), !isLegacyRelease(release)), _runtime(nullptr) {
		QuickTime::Options options;
		options.timeSource = &_clock;
		options.dataRefs = &_resolver;
		options.display = QuickTime::DisplayModel::forDepth(displayDepth);
		// The sound that the original made for the corpus had its rate adjustment off, so the sound
		// of a run does not depend on the host
		options.ini.soundDisableAutoRateAdjust = true;
		_runtime = QuickTime::Runtime::create(releaseAt(release).version, options);
	}

	~RuntimeOwner() { delete _runtime; }

	QuickTime::Runtime *runtime() { return _runtime; }

private:
	SystemClock _clock;
	FolderResolver _resolver;
	QuickTime::Runtime *_runtime;
};

/**
 * A stream over the bytes of a movie: the decoder takes it and releases it, the
 * bytes stay with the test.
 */
inline Common::SeekableReadStream *makeStream(const Common::Array<byte> &file) {
	return new Common::MemoryReadStream(file.data(), file.size());
}

inline uint32 millisecondsOf(int32 time, int32 scale) {
	return scale > 0 ? (uint32)((int64)time * 1000 / scale) : 0;
}

/**
 * The fields of a line of a list of the original engine: the text between tabs.
 */
inline void splitFields(const Common::String &line, Common::Array<Common::String> &fields) {
	uint from = 0;
	for (uint i = 0; i <= line.size(); i++) {
		if (i == line.size() || line[i] == '\t') {
			fields.push_back(Common::String(line.c_str() + from, i - from));
			from = i + 1;
		}
	}
}

/**
 * The lines of a list that carry data: the comment lines and the empty ones are
 * left out.
 */
inline bool readDataLines(const Common::String &path, Common::Array<Common::String> &lines) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	uint start = 0;
	for (uint i = 0; i <= bytes.size(); i++) {
		if (i == bytes.size() || bytes[i] == '\n') {
			if (i > start && bytes[start] != '#')
				lines.push_back(Common::String((const char *)bytes.data() + start, i - start));

			start = i + 1;
		}
	}

	return true;
}

/**
 * The result that the original engine had for a movie at a time and a display
 * depth.
 */
struct FrameRow {
	uint depth;
	int32 movieTime;
	Common::String status;
	int width;
	int height;
	Common::String md5;
	int32 timeScale;
	int32 duration;
	Common::String message;

	FrameRow() : depth(0), movieTime(0), width(0), height(0), timeScale(0), duration(0) {}

	/** The picture was made: the original opened the movie and drew it. */
	bool hasPicture() const { return status == "ok" && md5.size() == 32; }
};

/**
 * The PCM that the original engine handed to its wave device for a movie played
 * from a time.
 */
struct PcmRow {
	int32 start;
	uint durationMs;
	uint rate;
	uint channels;
	uint bits;
	uint frames;
	Common::String md5;
	Common::String status;
	Common::String message;

	PcmRow() : start(0), durationMs(0), rate(0), channels(0), bits(0), frames(0) {}

	/**
	 * What the runs of the original agreed on: the whole record, or the start
	 * of it that all the runs had.
	 */
	bool reproducible() const { return rate != 0 && frames != 0 && md5.size() == 32 && (status == "ok" || status == "unstable"); }
};

struct MovieResults {
	Common::Array<FrameRow> frames;
	Common::Array<PcmRow> pcm;
};

/**
 * What the original engine made of the movies of the corpus, for one release.
 */
class Results {
public:
	/** False when the list of the pictures is not there. */
	bool read(const Common::String &folder, const char *tag) {
		Common::Array<Common::String> lines;
		if (!readDataLines(folder + "/frames_" + tag + ".tsv", lines))
			return false;

		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			splitFields(lines[i], fields);
			if (fields.size() < 11)
				continue;

			FrameRow row;
			row.depth = (uint)fields[2].asUint64();
			row.movieTime = (int32)fields[3].asUint64();
			row.status = fields[4];
			row.width = (int)fields[5].asUint64();
			row.height = (int)fields[6].asUint64();
			row.md5 = fields[7];
			row.timeScale = (int32)fields[8].asUint64();
			row.duration = (int32)fields[9].asUint64();
			row.message = fields[10];
			_movies[fields[0]].frames.push_back(row);
		}

		lines.clear();
		if (!readDataLines(folder + "/pcm_" + tag + ".tsv", lines))
			return true;

		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			splitFields(lines[i], fields);
			if (fields.size() < 15)
				continue;

			PcmRow row;
			row.start = (int32)fields[2].asUint64();
			row.durationMs = (uint)fields[3].asUint64();
			row.rate = (uint)fields[4].asUint64();
			row.channels = (uint)fields[5].asUint64();
			row.bits = (uint)fields[6].asUint64();
			row.frames = (uint)fields[7].asUint64();
			row.md5 = fields[8];
			row.status = fields[9];
			row.message = fields[14];
			_movies[fields[0]].pcm.push_back(row);
		}

		return true;
	}

	/** The results for a movie; 0 when the lists do not name it. */
	const MovieResults *find(const Common::String &movie) const {
		Common::HashMap<Common::String, MovieResults>::const_iterator it = _movies.find(movie);
		return it == _movies.end() ? nullptr : &it->_value;
	}

private:
	Common::HashMap<Common::String, MovieResults> _movies;
};

/**
 * Every PCM that several runs of the original engine gave for a movie: the original does not start
 * its sound at the same moment in every run, so a record has more than one sound that it can be.
 */
class SoundVariants {
public:
	/** False when the list is not there. */
	bool read(const Common::String &folder, const char *tag) {
		Common::Array<Common::String> lines;
		if (!readDataLines(folder + "/refs_" + tag + ".tsv", lines))
			return false;

		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			splitFields(lines[i], fields);
			if (fields.size() < 3)
				continue;

			Variant variant;
			variant.frames = (uint)fields[1].asUint64();
			variant.md5 = fields[2];
			_movies[fields[0]].push_back(variant);
		}

		return true;
	}

	/** Whether a run of the original gave this MD5 for the number of frames. */
	bool has(const Common::String &movie, uint frames, const Common::String &md5) const {
		Common::HashMap<Common::String, Common::Array<Variant> >::const_iterator it = _movies.find(movie);
		if (it == _movies.end())
			return false;

		for (uint i = 0; i < it->_value.size(); i++) {
			if (it->_value[i].frames == frames && it->_value[i].md5 == md5)
				return true;
		}

		return false;
	}

private:
	struct Variant {
		uint frames;
		Common::String md5;
		Variant() : frames(0) {}
	};

	Common::HashMap<Common::String, Common::Array<Variant> > _movies;
};

/**
 * The start times of the pictures of a movie, as the original engine lists
 * them.
 */
class FrameTimes {
public:
	bool read(const Common::String &folder, const char *tag) {
		Common::Array<Common::String> lines;
		if (!readDataLines(folder + "/frames_" + tag + ".tsv", lines))
			return false;

		for (uint i = 0; i < lines.size(); i++) {
			uint tab = 0;
			while (tab < lines[i].size() && lines[i][tab] != '\t')
				tab++;

			if (tab >= lines[i].size())
				continue;

			Common::Array<int32> &times = _times[Common::String(lines[i].c_str(), tab)];
			for (const char *p = lines[i].c_str() + tab + 1; *p;) {
				char *next = nullptr;
				const int32 start = (int32)strtol(p, &next, 10);
				if (next == p)
					break;

				// The movie gives a time once: pictures that start together are one
				if (times.empty() || times.back() != start)
					times.push_back(start);

				p = next;
			}
		}

		return true;
	}

	const Common::Array<int32> *find(const Common::String &movie) const {
		Common::HashMap<Common::String, Common::Array<int32> >::const_iterator it = _times.find(movie);
		return it == _times.end() ? nullptr : &it->_value;
	}

private:
	Common::HashMap<Common::String, Common::Array<int32> > _times;
};

/**
 * The movies of the corpus: every file below the folder except the ones that
 * hold pictures and sounds for comparison.
 */
inline void listMovies(const Common::FSNode &folder, const Common::String &prefix, Common::Array<Common::String> &names) {
	Common::FSList children;
	if (!folder.getChildren(children, Common::FSNode::kListAll))
		return;

	Common::Array<Common::String> childNames;
	for (uint i = 0; i < children.size(); i++)
		childNames.push_back(children[i].getName());

	Common::sort(childNames.begin(), childNames.end());

	for (uint i = 0; i < childNames.size(); i++) {
		Common::FSNode child = folder.getChild(childNames[i]);
		if (child.isDirectory()) {
			if (childNames[i][0] != '_')
				listMovies(child, prefix + childNames[i] + "/", names);
		} else if (QuickTimeAtomsFiles::hasSuffixNoCase(childNames[i], ".mov") || QuickTimeAtomsFiles::hasSuffixNoCase(childNames[i], ".avi")) {
			names.push_back(prefix + childNames[i]);
		}
	}
}

/**
 * A number that stands for a picture: equal pictures give equal numbers. The bits that no component
 * uses (the alpha byte of the 32 bit words) are left out, so a byte that nobody drew cannot tell
 * two pictures apart.
 */
inline uint64 hashPicture(const Graphics::Surface &surface) {
	uint64 hash = 14695981039346656037ULL;
	const Graphics::PixelFormat &format = surface.format;
	const uint32 mask = format.bytesPerPixel == 4 ? ((uint32)format.rMax() << format.rShift) | ((uint32)format.gMax() << format.gShift) |
		((uint32)format.bMax() << format.bShift) : 0xFFFFFFFFu;

	for (int y = 0; y < surface.h; y++) {
		const byte *row = (const byte *)surface.getBasePtr(0, y);
		if (format.bytesPerPixel == 4) {
			for (int x = 0; x < surface.w; x++) {
				hash = (hash ^ (((const uint32 *)row)[x] & mask)) * 1099511628211ULL;
			}
		} else {
			for (int x = 0; x < surface.w * format.bytesPerPixel; x++)
				hash = (hash ^ row[x]) * 1099511628211ULL;
		}
	}

	return hash ^ ((uint64)surface.w << 32) ^ (uint64)surface.h;
}

/**
 * The MD5 of the PPM that the original engine wrote for a picture of a display of 32 bits: P6, the
 * size, 255, then red, green and blue of each pixel.
 */
inline Common::String ppmDigest(const Graphics::Surface &surface) {
	Common::Array<byte> ppm;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			uint32 pixel = 0;
			if (surface.format.bytesPerPixel == 4)
				pixel = *(const uint32 *)surface.getBasePtr(x, y);
			else if (surface.format.bytesPerPixel == 2)
				pixel = *(const uint16 *)surface.getBasePtr(x, y);
			else
				pixel = *(const byte *)surface.getBasePtr(x, y);

			uint8 red, green, blue;
			surface.format.colorToRGB(pixel, red, green, blue);
			ppm.push_back(red);
			ppm.push_back(green);
			ppm.push_back(blue);
		}
	}

	Common::MemoryReadStream stream(ppm.data(), ppm.size());
	return Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeDecoderCorpusTest

#endif

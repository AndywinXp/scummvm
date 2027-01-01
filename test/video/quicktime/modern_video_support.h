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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_VIDEO_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_VIDEO_SUPPORT_H

// What the tests of the video handler share: a host with one video track of samples that a test
// describes (key frames, sample descriptions, the bytes of every sample), a decoder that writes
// down what the handler asks of it, and a codec that makes a picture of the sum of the frames that
// it was given, so that a wrong order of decoding shows in the pixels.

#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/system.h"
#include "common/util.h"

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/video.h"

namespace QuickTimeModernVideoTest {

/**
 * A system that has a screen format, which Cinepak asks for when its decoder is
 * made, and the files of the host.
 */
class VideoSystem : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	VideoSystem() {
		NullGraphicsManager *graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		graphics->initSize(16, 16, &format);
		_graphicsManager = graphics;
		_fsFactory = new POSIXFilesystemFactory();
	}

	uint32 getMillis(bool skipRecord = false) override { return 0; }
	void delayMillis(uint msecs) override {}
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override { td = TimeDate(); }
	Common::MutexInternal *createMutex() override { return new NullMutexInternal(); }
	void quit() override {}
	void logMessage(LogMessageType::Type type, const char *message) override {}
};

/**
 * The system for the length of a test: it is the system of the program from the
 * making of the object to its end.
 */
class VideoWorld {
public:
	VideoWorld() { g_system = new VideoSystem(); }

	~VideoWorld() {
		g_system->destroy();
		g_system = nullptr;
	}
};

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

/** The file of a media: the samples start here, four bytes each. */
const uint32 kDataStart = 64;
const uint32 kSampleSize = 4;

/**
 * The bytes of a sample: whether it is a key frame, the number that it adds
 * to the picture (or sets, for a key frame), and its own number.
 */
inline void sampleBytes(uint32 sample, bool key, byte value, byte *bytes) {
	bytes[0] = key ? 1 : 0;
	bytes[1] = value;
	bytes[2] = (byte)(sample & 0xFF);
	bytes[3] = (byte)(sample >> 8);
}

struct MediaSpec {
	uint32 count;                         // The number of samples.
	uint32 duration;                      // The duration of each, 600 to the second.
	Common::Array<uint32> keys;           // The key frames counted from 0; none for a media of key frames only.
	Common::Array<uint32> descriptionAt;  // The first sample of the second description, of the third and so on.
	uint16 width;
	uint16 height;
	uint16 laterWidth;                    // The size of the pictures of the descriptions after the first; 0 for the size of the first.
	uint16 laterHeight;
	QuickTime::OSType format;

	MediaSpec() : count(0), duration(10), width(64), height(48), laterWidth(0), laterHeight(0), format(MKTAG('f', 'a', 'k', 'e')) {}

	bool isKey(uint32 sample) const {
		if (keys.empty())
			return true;

		for (uint i = 0; i < keys.size(); i++) {
			if (keys[i] == sample)
				return true;
		}

		return false;
	}

	/**
	 * The number that a sample adds to the picture, or sets for a key frame.
	 */
	byte valueOf(uint32 sample) const { return (byte)(1 + sample % 5); }

	/**
	 * The sum that a picture shows at a sample: the one of its key frame plus
	 * the deltas after it.
	 */
	uint32 pictureAt(uint32 sample) const {
		uint32 key = sample;
		while (key > 0 && !isKey(key))
			key--;

		uint32 sum = 0;
		for (uint32 i = key; i <= sample; i++)
			sum += valueOf(i);

		return sum;
	}
};

/**
 * What the track of a movie shows a media handler: a release, the compositor, the edits, the tables
 * over a file of known bytes and the settings that the movie keeps.
 */
class VideoHost : public QuickTimeModern::MediaHost {
public:
	explicit VideoHost(QuickTime::Version version = QuickTime::kVersion3_0, uint depth = 32)
		: _version(version), _capabilities(QuickTimeModern::ModernCapabilities::forVersion(version)),
		  _manager(_version), _timeBases(_manager, _version), _timeBase(nullptr), _icm(_manager, _version, _capabilities),
		  _display(QuickTime::DisplayModel::forDepth(depth)), _compositor(_display, _version), _movieScale(600), _movieDuration(0),
		  _segmentStart(-1), _segmentEnd(0), _error(0) {
		QuickTimeModern::registerDataHandlers(_manager, _streams, nullptr);
		QuickTimeModern::registerClocks(_manager, _clock);
		QuickTimeModern::registerModernCodecs(_manager, _version);
		_timeBase = _timeBases.create();
		QuickTime::matrixIdentity(_matrix);
		_compositor.setBox(Common::Rect(0, 0, 160, 120));
	}

	/** Make the media of the spec, played from its first sample to its last. */
	void build(const MediaSpec &spec) {
		_spec = spec;

		QuickTime::MediaInfo &media = _track.media;
		media.timeScale = 600;
		media.duration = spec.count * spec.duration;
		media.type = MKTAG('v', 'i', 'd', 'e');
		media.kind = QuickTime::kMediaVideo;

		for (uint i = 0; i <= spec.descriptionAt.size(); i++) {
			QuickTime::SampleDescription description;
			description.kind = QuickTime::kMediaVideo;
			description.format = spec.format;
			description.dataRefIndex = 1;
			description.video.width = i && spec.laterWidth ? spec.laterWidth : spec.width;
			description.video.height = i && spec.laterHeight ? spec.laterHeight : spec.height;
			description.video.depth = 32;
			media.samples.descriptions.push_back(description);
		}

		media.samples.hasStsd = true;

		QuickTime::TimeToSampleEntry timing;
		timing.count = spec.count;
		timing.duration = spec.duration;
		media.samples.timeToSample.push_back(timing);
		media.samples.hasStts = true;

		media.samples.constantSize = kSampleSize;
		media.samples.declaredSamples = spec.count;
		media.samples.hasStsz = true;

		// A chunk for each sample; the description of a chunk is the one that its first sample
		// starts
		for (uint i = 0; i <= spec.descriptionAt.size(); i++) {
			QuickTime::SampleToChunkEntry chunks;
			chunks.firstChunk = i == 0 ? 0 : spec.descriptionAt[i - 1];
			chunks.samplesPerChunk = 1;
			chunks.descriptionId = i + 1;
			media.samples.sampleToChunk.push_back(chunks);
		}

		media.samples.hasStsc = true;

		for (uint32 i = 0; i < spec.count; i++)
			media.samples.chunkOffsets.push_back(kDataStart + i * kSampleSize);

		media.samples.hasStco = true;

		if (!spec.keys.empty()) {
			media.samples.syncSamples = spec.keys;
			media.samples.hasStss = true;
		}

		media.samples.finish();
		_track.width = spec.width << 16;
		_track.height = spec.height << 16;
		_track.duration = media.duration;

		_file.resize(kDataStart + spec.count * kSampleSize);
		for (uint i = 0; i < _file.size(); i++)
			_file[i] = 0;

		for (uint32 i = 0; i < spec.count; i++)
			sampleBytes(i, spec.isKey(i), spec.valueOf(i), &_file[kDataStart + i * kSampleSize]);

		const uint32 id = _streams.add(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO);
		QuickTime::ComponentResult error = 0;
		_data.reset(QuickTimeModern::DataSource::open(_manager, QuickTimeModern::StreamTable::referenceTo(id), error));
		_samples.reset(new QuickTimeModern::SampleSource(media, *_data));
		_movieInfo.timeScale = _movieScale;
		_movieInfo.duration = _movieDuration = spec.count * spec.duration;
		_edits.build(_track.edits, false, (QuickTime::TimeValue)_track.duration, _movieScale, media.timeScale, (QuickTime::TimeValue)media.duration);
		_track.duration = _edits.duration();
	}

	const MediaSpec &spec() const { return _spec; }

	QuickTimeModern::MediaInit makeInit() const {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = _movieScale;
		init.mediaTimeScale = 600;
		init.movieDuration = _movieDuration;
		init.trackDuration = _movieDuration;
		init.mediaDuration = _track.media.duration;
		init.effectiveRate = 0;
		init.width = _track.width;
		init.height = _track.height;
		init.displayMatrix = _matrix;
		return init;
	}

	void setMovieDuration(QuickTime::TimeValue duration) {
		_movieDuration = duration;
		_movieInfo.duration = (uint32)duration;
	}

	/** The part of the movie that plays; a start below 0 is all of it. */
	void setSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) {
		_segmentStart = start;
		_segmentEnd = end;
	}

	void setMatrix(const QuickTime::Matrix &matrix) { _matrix = matrix; }

	// MediaHost
	QuickTime::Version version() const override { return _version; }
	const QuickTimeModern::ModernCapabilities &capabilities() const override { return _capabilities; }
	const QuickTime::Options &options() const override { return _options; }
	QuickTime::ComponentManager &components() override { return _manager; }
	QuickTimeModern::ImageCodecManager &icm() override { return _icm; }
	QuickTimeModern::Compositor &compositor() override { return _compositor; }
	QuickTimeModern::TimeBase &timeBase() override { return *_timeBase; }
	QuickTime::TimeScale movieTimeScale() const override { return _movieScale; }
	QuickTime::TimeValue movieDuration() const override { return _movieDuration; }
	void activeSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const override {
		start = _segmentStart;
		end = _segmentEnd;
	}
	const QuickTime::MovieInfo &movieInfo() const override { return _movieInfo; }
	const QuickTime::TrackInfo &trackInfo() const override { return _track; }
	QuickTimeModern::SampleSource &samples() override { return *_samples; }
	const QuickTimeModern::EditMap &edits() const override { return _edits; }
	QuickTime::TimeValue movieToMediaTime(QuickTime::TimeValue movieTime) const override {
		if (_segmentStart >= 0 && (movieTime < _segmentStart || movieTime >= _segmentEnd))
			return -1;

		return _edits.mediaTimeAt(movieTime);
	}
	const QuickTime::Matrix &displayMatrix() const override { return _matrix; }
	const QuickTime::Region *displayClip() const override { return _clip.get(); }
	const QuickTimeModern::GraphicsMode &graphicsMode() const override { return _mode; }
	const QuickTimeModern::Matte *matte() const override { return _matte.get(); }
	int16 effectiveVolume() const override { return 0x100; }
	int16 balance() const override { return 0; }
	void setError(int32 error) override { _error = error; }

	QuickTime::Version _version;
	QuickTimeModern::ModernCapabilities _capabilities;
	QuickTime::Options _options;
	ManualClock _clock;
	QuickTimeModern::ComponentManager _manager;
	QuickTimeModern::StreamTable _streams;
	QuickTimeModern::TimeBaseSet _timeBases;
	QuickTimeModern::TimeBase *_timeBase;
	QuickTimeModern::ImageCodecManager _icm;
	QuickTime::DisplayModel _display;
	QuickTimeModern::Compositor _compositor;
	QuickTime::MovieInfo _movieInfo;
	QuickTime::TrackInfo _track;
	QuickTimeModern::EditMap _edits;
	MediaSpec _spec;
	Common::Array<byte> _file;
	Common::ScopedPtr<QuickTimeModern::DataSource> _data;
	Common::ScopedPtr<QuickTimeModern::SampleSource> _samples;
	QuickTime::TimeScale _movieScale;
	QuickTime::TimeValue _movieDuration;
	QuickTime::TimeValue _segmentStart;
	QuickTime::TimeValue _segmentEnd;
	QuickTime::Matrix _matrix;
	QuickTimeModern::GraphicsMode _mode;
	Common::ScopedPtr<QuickTime::Region> _clip;
	Common::ScopedPtr<QuickTimeModern::Matte> _matte;
	int32 _error;
};

/**
 * A decoder that writes down what it is asked and answers what the test says.
 *
 * Its log is the samples that were decoded, in order, each followed by "*" when
 * it was not only catching up, and by ":" and the number of its description when
 * the test asks for that; or the flags that each was decoded with.
 */
class RecordingDecoder : public QuickTimeModern::FrameDecoder {
public:
	struct Call {
		uint32 sample;       // Counted from 0, as the tests count them.
		uint32 description;
		uint32 flags;
		QuickTimeModern::Layer *target;
		uint32 size;
	};

	RecordingDecoder() : _redraws(false), _sensitive(true), _refuseDirect(false), _temporal(true), _resets(0) {}

	QuickTime::ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, uint32 flags, QuickTimeModern::Layer *target,
			QuickTimeModern::DecodedFrame &frame) override {
		frame = QuickTimeModern::DecodedFrame();

		// A frame that must be drawn straight into the movie goes offscreen when the codec cannot
		if ((flags & QuickTimeModern::kFrameDontOffscreen) && (_refuseDirect || (flags & QuickTimeModern::kFrameUseImageBuffer))) {
			_refused.push_back(sample - 1);
			return QuickTimeModern::kCodecWouldOffscreenErr;
		}

		Call call;
		call.sample = sample - 1;
		call.description = descriptionId;
		call.flags = flags;
		call.target = target;
		call.size = data.size();
		_calls.push_back(call);

		for (uint i = 0; i < _failures.size(); i++) {
			if (_failures[i].first == sample - 1)
				return _failures[i].second;
		}

		frame.usedImageBuffer = (flags & (QuickTimeModern::kFrameUseImageBuffer | QuickTimeModern::kFrameNoScreenUpdate)) != 0;
		frame.sequenceSensitive = _sensitive;
		return QuickTime::kNoErr;
	}

	void reset() override { _resets++; }

	bool temporalCodec() const override { return _temporal; }

	QuickTime::ComponentResult redrawFrame(uint32 flags, QuickTimeModern::Layer *target) override {
		if (!_redraws)
			return QuickTimeModern::kCodecUnimpErr;

		_redrawn.push_back(flags);
		return QuickTime::kNoErr;
	}

	/**
	 * The samples decoded since the last call, as "5 6 7*", and the log is
	 * cleared: the star is on the frames that are not catching up.
	 */
	Common::String take(bool withDescription = false) {
		Common::String text;
		for (uint i = 0; i < _calls.size(); i++) {
			if (i)
				text += " ";

			text += Common::String::format("%u", _calls[i].sample);
			if (withDescription)
				text += Common::String::format(":%u", _calls[i].description);

			if (!(_calls[i].flags & QuickTimeModern::kFrameCatchUp))
				text += "*";
		}

		_calls.clear();
		return text;
	}

	/**
	 * The samples decoded since the last call with the flags that the codec was
	 * given, as "5:3020 6:2020", and the log is cleared.
	 */
	Common::String takeFlags() {
		Common::String text;
		for (uint i = 0; i < _calls.size(); i++)
			text += Common::String::format(i ? " %u:%04x" : "%u:%04x", _calls[i].sample, _calls[i].flags);

		_calls.clear();
		return text;
	}

	/**
	 * The frames that were refused for having to go offscreen, as "5 6", and
	 * the list is cleared.
	 */
	Common::String takeRefused() {
		Common::String text;
		for (uint i = 0; i < _refused.size(); i++)
			text += Common::String::format(i ? " %u" : "%u", _refused[i]);

		_refused.clear();
		return text;
	}

	/**
	 * The flags of the pictures drawn again without being decoded, as "2501
	 * 2501", and the list is cleared.
	 */
	Common::String takeRedrawn() {
		Common::String text;
		for (uint i = 0; i < _redrawn.size(); i++)
			text += Common::String::format(i ? " %04x" : "%04x", _redrawn[i]);

		_redrawn.clear();
		return text;
	}

	void failAt(uint32 sample, QuickTime::ComponentResult error) {
		_failures.push_back(Common::Pair<uint32, QuickTime::ComponentResult>(sample, error));
	}

	void healAll() { _failures.clear(); }

	Common::Array<Call> _calls;
	Common::Array<uint32> _refused;
	Common::Array<uint32> _redrawn;
	Common::Array<Common::Pair<uint32, QuickTime::ComponentResult> > _failures;
	bool _redraws;       // Whether the decoder can draw the picture of its image buffer again.
	bool _sensitive;     // Whether the codec wants its frames in order.
	bool _refuseDirect;  // Whether a frame that must be drawn straight into the movie is refused.
	bool _temporal;
	int _resets;
};

struct HandlerRig {
	VideoHost host;
	RecordingDecoder *decoder;
	QuickTimeModern::VideoMediaHandler *handler;

	HandlerRig(QuickTime::Version version, const MediaSpec &spec)
		: host(version), decoder(new RecordingDecoder()), handler(nullptr), _result(0) {
		host.build(spec);

		// The release makes its handler as the registry does
		QuickTimeModern::MediaServices services;
		services.version = host._version;
		services.capabilities = &host._capabilities;
		services.version = version;
		Common::ScopedPtr<QuickTimeModern::MediaHandlerComponent> component(QuickTimeModern::createVideoHandlerComponent(services));
		handler = static_cast<QuickTimeModern::VideoMediaHandler *>(component->createHandler());
		handler->setFrameDecoder(decoder);
		handler->initialize(host, host.makeInit());
		handler->setActive(true);
	}

	~HandlerRig() { delete handler; }

	/** One task at a movie time; the answer bits are kept. */
	QuickTime::ComponentResult task(QuickTime::TimeValue movieTime, uint32 flags = 0) {
		_result = 0;
		return handler->task(flags, movieTime, _result);
	}

	/**
	 * Seek while stopped: the movie tells the handler that its time jumped,
	 * then one task.
	 */
	QuickTime::ComponentResult seekTo(QuickTime::TimeValue movieTime) {
		handler->timeJumped();
		return task(movieTime);
	}

	/** Seek and prepare the play at a rate (PrerollMovie), then one task. */
	QuickTime::ComponentResult seekPrepared(QuickTime::TimeValue movieTime, QuickTime::Fixed rate = 0x10000) {
		handler->timeJumped();
		handler->preroll(movieTime, rate);
		handler->prerollDone();
		return task(movieTime);
	}

	/** The rate of the movie changes: the movie tells the handler. */
	void setRate(QuickTime::Fixed rate) { handler->setRate(rate); }

	uint32 _result;
};

/**
 * A codec that makes a picture of one grey level: a key frame sets it to its value and a delta
 * frame adds its value to it, so that the level at a sample is the sum of the frames that were
 * decoded in order since the last key frame, and a frame decoded out of order shows. It writes the
 * level into every pixel of the picture that it is asked for and keeps a log of the samples that it
 * decoded.
 */
class SumCodec : public QuickTimeModern::ImageCodec {
public:
	struct State {
		uint32 level;
		bool hasPicture;
		State() : level(0), hasPicture(false) {}
	};

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override {
		setStorage(instance, new State());
		_opened++;
		return QuickTime::kNoErr;
	}

	void close(QuickTime::ComponentInstance *instance) override {
		delete static_cast<State *>(storage(instance));
		setStorage(instance, nullptr);
		_closed++;
	}

	QuickTime::ComponentResult getCodecInfo(QuickTime::ComponentInstance *instance, QuickTime::CodecInfo &info) override {
		info.decompressionSpeed = 100;
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const QuickTimeModern::IcmFrame &frame,
			QuickTimeModern::CodecWants &wants) override {
		wants = QuickTimeModern::CodecWants();
		wants.extendWidth = 0;
		wants.extendHeight = 0;

		// The destination as it is, when the codec can write it, and the 32 bit format of the
		// display otherwise
		wants.pixelFormats.push_back(frame.destinationFormat);
		wants.pixelFormats.push_back(QuickTimeModern::pixelFormatTagOf(Graphics::PixelFormat::createFormatBGRA32(), 0));
		if (_intermediateOnly) {
			wants.pixelFormats.remove_at(0);
			wants.flags |= QuickTimeModern::kIcmRequiresOffscreen;
		}

		wants.keyFrameToRebuild = _keyFrameToRebuild;

		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const QuickTimeModern::IcmFrame &frame,
			uint16 &completion) override {
		State *state = static_cast<State *>(storage(instance));
		completion = 0;
		if (!frame.data || frame.size < 4)
			return QuickTimeModern::kCodecBadDataErr;

		const bool key = frame.data[0] != 0;
		const uint32 sample = frame.data[2] | (frame.data[3] << 8);
		if ((!key && !state->hasPicture) || (int32)sample == _failAt)
			return QuickTimeModern::kCodecBadDataErr;

		// Only the first band carries the frame; the others serve the rows from what it made
		if (frame.conditions & QuickTimeModern::kConditionFirstBand) {
			state->level = key ? frame.data[1] : state->level + frame.data[1];
			state->hasPicture = true;
			_log.push_back(sample);
		}

		if (frame.destination) {
			Graphics::Surface &surface = *frame.destination;
			const byte level = (byte)MIN<uint32>(state->level, 255);
			for (int y = MAX<int>(frame.startLine, 0); y < frame.stopLine && y < surface.h; y++) {
				for (int x = 0; x < surface.w; x++) {
					if (surface.format.bytesPerPixel == 1)
						*(byte *)surface.getBasePtr(x, y) = level;
					else
						surface.setPixel(x, y, surface.format.RGBToColor(level, level, level));
				}
			}
		}

		return QuickTime::kNoErr;
	}

	/**
	 * The samples that the codec decoded since the last call, as "5 6 7", and
	 * the log is cleared.
	 */
	Common::String takeLog() {
		Common::String text;
		for (uint i = 0; i < _log.size(); i++)
			text += Common::String::format(i ? " %u" : "%u", _log[i]);

		_log.clear();
		return text;
	}

	SumCodec() : _intermediateOnly(false), _keyFrameToRebuild(false), _failAt(-1), _opened(0), _closed(0) {}

	/** The instances of the codec that are open: a sequence holds one. */
	int openInstances() const { return _opened - _closed; }

	Common::Array<uint32> _log;
	bool _intermediateOnly;
	bool _keyFrameToRebuild;  // A frame that is not a key frame cannot make the picture of the sequence again (4.1.2 and 5.02).
	int32 _failAt;       // A sample that the codec refuses as damaged; -1 for none.
	int _opened;
	int _closed;
};

} // End of namespace QuickTimeModernVideoTest

#endif

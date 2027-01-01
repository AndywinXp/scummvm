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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MEDIA_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_MEDIA_SUPPORT_H

// A host for a media handler: one track of a movie with its tables, its data, its edits and what
// the movie hands to a handler, and a handler that records what the generic handler asks of it.

#include "common/memstream.h"
#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModernMediaTest {

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

/**
 * What the track of a movie shows a media handler: a release, the compositor, the edits, the tables
 * over a file of known bytes, and the settings that the movie keeps (matrix, clip, mode, matte,
 * active segment).
 */
class FakeHost : public QuickTimeModern::MediaHost {
public:
	explicit FakeHost(QuickTime::Version version = QuickTime::kVersion3_0, uint depth = 32)
		: _version(version), _capabilities(QuickTimeModern::ModernCapabilities::forVersion(version)),
		  _manager(_version), _timeBases(_manager, _version), _timeBase(nullptr), _icm(_manager, _version, _capabilities),
		  _display(QuickTime::DisplayModel::forDepth(depth)), _compositor(_display, _version), _movieScale(600), _movieDuration(0),
		  _segmentStart(-1), _segmentEnd(0), _volume(0x100), _balance(0), _error(0) {
		QuickTimeModern::registerDataHandlers(_manager, _streams, nullptr);
		QuickTimeModern::registerClocks(_manager, _clock);
		_timeBase = _timeBases.create();
		QuickTime::matrixIdentity(_matrix);
		_compositor.setBox(Common::Rect(0, 0, 160, 120));
	}

	/**
	 * Make the media: `count` samples of `duration` ticks of a media scale of 600, `perChunk` to a
	 * chunk, in a file of 4096 bytes, every sample `size` bytes, one description. The track is
	 * `width` x `height` pixels.
	 */
	void makeMedia(uint32 count, uint32 duration, uint32 perChunk = 1, uint32 size = 16, int width = 64, int height = 48) {
		QuickTime::MediaInfo &media = _track.media;
		media.timeScale = 600;
		media.duration = count * duration;
		media.type = MKTAG('t', 'e', 's', 't');
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('r', 'a', 'w', ' ');
		description.dataRefIndex = 1;
		media.samples.hasStsd = true;
		media.samples.descriptions.push_back(description);
		QuickTime::TimeToSampleEntry timing;
		timing.count = count;
		timing.duration = duration;
		media.samples.timeToSample.push_back(timing);
		media.samples.hasStts = true;
		media.samples.constantSize = size;
		media.samples.declaredSamples = count;
		media.samples.hasStsz = true;
		QuickTime::SampleToChunkEntry chunks;
		chunks.firstChunk = 0;
		chunks.samplesPerChunk = perChunk;
		chunks.descriptionId = 1;
		media.samples.sampleToChunk.push_back(chunks);
		media.samples.hasStsc = true;
		for (uint32 i = 0; i * perChunk < count; i++)
			media.samples.chunkOffsets.push_back(64 + i * perChunk * size);

		media.samples.hasStco = true;
		media.samples.finish();
		_track.width = width << 16;
		_track.height = height << 16;
		_track.duration = media.duration;

		_file.resize(4096);
		for (uint i = 0; i < _file.size(); i++)
			_file[i] = (byte)(i * 3 + 1);

		const uint32 id = _streams.add(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO);
		QuickTime::ComponentResult error = 0;
		_data.reset(QuickTimeModern::DataSource::open(_manager, QuickTimeModern::StreamTable::referenceTo(id), error));
		_samples.reset(new QuickTimeModern::SampleSource(media, *_data));
		_movieInfo.timeScale = _movieScale;
		_movieInfo.duration = _movieDuration = count * duration;
		buildEdits(false);
	}

	/**
	 * The track plays all of its media from the start: one edit, or the edits
	 * that the caller lists.
	 */
	void buildEdits(bool hasList) {
		// The header of the track names the sum of its edits
		if (hasList) {
			uint32 total = 0;
			for (uint i = 0; i < _track.edits.size(); i++)
				total += _track.edits[i].duration;

			_track.duration = total;
		}

		_edits.build(_track.edits, hasList, (QuickTime::TimeValue)_track.duration, _movieScale, _track.media.timeScale,
			(QuickTime::TimeValue)_track.media.duration);
		_track.duration = _edits.duration();
	}

	void addEdit(uint32 duration, int32 mediaTime, QuickTime::Fixed rate = 0x10000) {
		QuickTime::EditEntry edit;
		edit.duration = duration;
		edit.mediaTime = mediaTime;
		edit.rate = rate;
		_track.edits.push_back(edit);
		_track.hasEditList = true;
	}

	void setMovieDuration(QuickTime::TimeValue duration) {
		_movieDuration = duration;
		_movieInfo.duration = (uint32)duration;
	}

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
	int16 effectiveVolume() const override { return _volume; }
	int16 balance() const override { return _balance; }
	void setError(int32 error) override { _error = error; }

	QuickTime::TrackInfo &track() { return _track; }
	QuickTimeModern::Compositor &theCompositor() { return _compositor; }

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
	int16 _volume;
	int16 _balance;
	int32 _error;
};

class RecordingHandler : public QuickTimeModern::GenericMediaHandler {
public:
	struct Idle {
		QuickTime::TimeValue mediaTime;
		uint32 flags;
		QuickTimeModern::Layer *target;
	};

	struct Compose {
		const QuickTimeModern::Layer *layer;
		QuickTime::Matrix matrix;
		uint16 mode;
		QuickTimeModern::Layer *destination;
	};

	RecordingHandler() : _result(0), _error(QuickTime::kNoErr), _endOfMedia(0), _again(0) {}

	QuickTime::OSType mediaType() const override { return MKTAG('t', 'e', 's', 't'); }

	void setCaps(uint32 flags) { setCapabilities(flags, 0xFFFFFFFFu); }

	// the protected parts that a test looks at
	using QuickTimeModern::GenericMediaHandler::activeEnd;
	using QuickTimeModern::GenericMediaHandler::activeStart;
	using QuickTimeModern::GenericMediaHandler::boundsOf;
	using QuickTimeModern::GenericMediaHandler::drawMatrix;
	using QuickTimeModern::GenericMediaHandler::invalidate;
	using QuickTimeModern::GenericMediaHandler::nextSampleChange;
	using QuickTimeModern::GenericMediaHandler::playHints;
	using QuickTimeModern::GenericMediaHandler::sampleAt;
	using QuickTimeModern::GenericMediaHandler::surfaceOf;
	using QuickTimeModern::GenericMediaHandler::taskTime;

	struct Segment {
		QuickTime::TimeValue start;
		QuickTime::TimeValue end;
	};

	// The segments that the handler was told, in order
	Common::Array<Segment> _segments;

	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override {
		Segment segment;
		segment.start = start;
		segment.end = end;
		_segments.push_back(segment);
		GenericMediaHandler::setActiveSegment(start, end);
	}

	Common::Array<Idle> _idle;
	Common::Array<Compose> _compose;
	uint32 _result;
	QuickTime::ComponentResult _error;
	int _endOfMedia;
	int _again;   // How many times the handler asks to be served again.

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, QuickTimeModern::Layer *target, uint32 &result) override {
		Idle call;
		call.mediaTime = mediaTime;
		call.flags = flags;
		call.target = target;
		_idle.push_back(call);
		result = _result;
		if (_again > 0) {
			_again--;
			result |= QuickTimeModern::kResultAgain;
		}

		return _error;
	}

	void endOfMedia() override { _endOfMedia++; }

	void composeLayer(const QuickTimeModern::Layer &layer, const QuickTime::Matrix &matrix, const QuickTimeModern::GraphicsMode &mode,
			QuickTimeModern::Layer *destination) override {
		Compose call;
		call.layer = &layer;
		call.matrix = matrix;
		call.mode = mode.mode;
		call.destination = destination;
		_compose.push_back(call);
	}
};

} // End of namespace QuickTimeModernMediaTest

#endif

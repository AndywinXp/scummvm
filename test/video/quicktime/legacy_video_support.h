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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_VIDEO_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_LEGACY_VIDEO_SUPPORT_H

// What the tests of the video media of the legacy engine share: a host for the player that needs no
// movie, a decompressor that records how it is called and decodes a toy format, and a builder of
// movie files in memory.

#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/system.h"

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacyVideoTest {

/**
 * A system that has a screen format, which Cinepak asks for when its decoder is
 * made, and the files of the host.
 */
class System : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	System() {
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
 * The system for the length of a test; what the test makes after it is gone
 * before it.
 */
class World {
public:
	World() { g_system = new System(); }
	~World() {
		g_system->destroy();
		g_system = nullptr;
	}
};

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	uint32 now() const { return _now; }
	void set(uint32 now) { _now = now; }

private:
	uint32 _now;
};

/**
 * The movie as a player sees it: the state it asks for, the output, the
 * component manager and the data stream. The test sets the movie time and calls
 * update() of the player.
 */
class Host : public QuickTimeLegacy::MediaHost {
public:
	Host(QuickTime::Version version, uint depth, QuickTime::DisplayModel::PaletteMode paletteMode = QuickTime::DisplayModel::kPaletteSystem) :
			_version(version), _math(_version), _manager(_version),
			_options(makeOptions(depth, paletteMode, &_clock)), _output(_options.display), _timeBase(_math), _stream(nullptr),
			_follow(false), _hasTaskClock(false), _taskClock(0) {
		_state.timeScale = 600;
	}

	QuickTime::Version version() const override { return _version; }
	const QuickTime::Options &options() const override { return _options; }
	const QuickTimeLegacy::FixMath &math() const override { return _math; }
	QuickTime::ComponentManager &components() override { return _manager; }
	Common::SeekableReadStream *dataStream() override { return _stream; }
	QuickTimeLegacy::MovieOutput &output() override { return _output; }
	QuickTime::Clock &timeSource() override { return _clock; }
	QuickTimeLegacy::PlayState playState() const override {
		QuickTimeLegacy::PlayState state = _state;
		state.now = _hasTaskClock ? _taskClock : _clock.now();
		if (_follow) {
			state.movieTime = _timeBase.timeAt(state.now);
			state.rate = _timeBase.rate();
		}

		return state;
	}
	const QuickTimeLegacy::MovieTimeBase &timeBase() const override { return _timeBase; }
	void setError(int32 error) override { reported.push_back(error); }

	/** The output has the size of the box, filled with the background. */
	void setBox(const Common::Rect &box) {
		_output.setBox(box);
		if (_output.surface().empty())
			_output.surface().create(box.width(), box.height(), _options.display.frameFormat());
	}

	void setStream(Common::SeekableReadStream *stream) { _stream = stream; }
	void setTime(QuickTime::TimeValue time) { _state.movieTime = time; }
	void setSegment(QuickTime::TimeValue start, QuickTime::TimeValue end, QuickTime::TimeValue duration) {
		_state.activeStart = start;
		_state.activeEnd = end;
		_state.duration = duration;
	}
	void setRate(QuickTime::Fixed rate) { _state.rate = rate; }

	/**
	 * The movie time and the rate come from the time base and the clock, as for
	 * a movie that plays.
	 */
	void followClock(bool follow) { _follow = follow; }

	/**
	 * The clock of the task, which is not the live clock when the host is slow.
	 */
	void setTaskClock(uint32 now) {
		_hasTaskClock = true;
		_taskClock = now;
	}

	QuickTime::Options &mutableOptions() { return _options; }
	QuickTimeLegacy::MovieTimeBase &mutableTimeBase() { return _timeBase; }
	ManualClock &manualClock() { return _clock; }
	const QuickTime::DisplayModel &display() const { return _options.display; }

	Common::Array<int32> reported;

private:
	static QuickTime::Options makeOptions(uint depth, QuickTime::DisplayModel::PaletteMode paletteMode, ManualClock *clock) {
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::forDepth(depth);
		options.display.paletteMode = paletteMode;
		options.timeSource = clock;
		return options;
	}

	QuickTime::Version _version;
	QuickTimeLegacy::FixMath _math;
	QuickTimeLegacy::ComponentManager _manager;
	ManualClock _clock;
	QuickTime::Options _options;
	QuickTimeLegacy::MovieOutput _output;
	QuickTimeLegacy::MovieTimeBase _timeBase;
	QuickTimeLegacy::PlayState _state;
	Common::SeekableReadStream *_stream;
	bool _follow;
	bool _hasTaskClock;
	uint32 _taskClock;
};

/**
 * A decompressor of a toy format that records every call. A sample is two
 * bytes: a mode and a value. 'K' fills the image with the value, 'R' with the
 * value plus the row number, 'D' adds the value to every pixel of the image
 * that is already there, 'E' fails. The image lives in the decoder, so a delta
 * frame only shows the right pixels after the frames before it were decoded in
 * order.
 */
class FakeCodec : public QuickTime::DecompressorComponent {
public:
	struct Call {
		int32 frame;
		bool destination;
		int32 startRow;
		int32 stopRow;
		bool firstBand;
		QuickTime::OutputType outputType;
	};

	struct Probe {
		QuickTime::OutputType asked;
		bool matrix;
		QuickTime::Fixed scale;
		uint8 bitmapType;
		uint16 depth;
		uint16 width;
		uint16 height;
	};

	FakeCodec() : answer(QuickTime::kOutputRaw), bandMinimum(0), bandIncrement(0), wantedPixelSize(8), formatFlags(0), opened(0), closed(0),
			_width(0), _height(0) {}

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override {
		opened++;
		return QuickTime::kNoErr;
	}

	void close(QuickTime::ComponentInstance *instance) override {
		closed++;
		_image.clear();
	}

	QuickTime::ComponentResult getCodecInfo(QuickTime::CodecInfo &info) override {
		info.decompressionSpeed = 100;
		info.formatFlags = formatFlags;
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult preDecompress(const QuickTime::DecompressRequest &request, QuickTime::CodecCapabilities &capabilities) override {
		Probe probe;
		probe.asked = request.outputType;
		probe.matrix = request.matrix != nullptr;
		probe.scale = request.matrix ? request.matrix->m[0][0] : 0;
		probe.bitmapType = request.bitmapType;
		probe.depth = request.depth;
		probe.width = request.width;
		probe.height = request.height;
		probes.push_back(probe);

		capabilities = QuickTime::CodecCapabilities();
		capabilities.outputType = answer;
		capabilities.wantedPixelSize = wantedPixelSize;
		capabilities.bandMinimum = bandMinimum ? bandMinimum : request.height;
		capabilities.bandIncrement = bandIncrement ? bandIncrement : request.height;
		return request.outputType == answer ? QuickTime::kNoErr : QuickTime::kCodecConditionErr;
	}

	QuickTime::ComponentResult decompressBand(const QuickTime::DecompressRequest &request) override {
		Call call;
		call.frame = request.frameNumber;
		call.destination = request.destination != nullptr;
		call.startRow = request.startRow;
		call.stopRow = request.stopRow;
		call.firstBand = request.firstBand;
		call.outputType = request.outputType;
		calls.push_back(call);

		if (request.compressedSize < 2)
			return QuickTime::kCodecInvalidMedia;

		const uint width = request.width;
		const uint height = request.height;
		if (request.firstBand) {
			if (_width != width || _height != height || _image.empty()) {
				_width = width;
				_height = height;
				_image.clear();
				_image.resize(width * height);
			}

			const byte mode = request.compressed[0];
			const byte value = request.compressed[1];
			if (mode == 'E')
				return QuickTime::kCodecInvalidMedia;

			for (uint y = 0; y < height; y++) {
				for (uint x = 0; x < width; x++) {
					byte &pixel = _image[y * width + x];
					if (mode == 'K')
						pixel = value;
					else if (mode == 'R')
						pixel = (byte)(value + y);
					else if (mode == 'D')
						pixel = (byte)(pixel + value);
				}
			}
		}

		if (request.destination) {
			for (int32 y = request.startRow; y < request.stopRow && y < request.destination->h; y++) {
				for (uint x = 0; x < width && x < (uint)request.destination->w; x++)
					*((byte *)request.destination->getBasePtr(x, y)) = _image[y * width + x];
			}
		}

		return QuickTime::kNoErr;
	}

	/**
	 * The type of the answer to PreDecompress, 2 for a decompressor that writes
	 * the display itself.
	 */
	QuickTime::OutputType answer;
	uint16 bandMinimum;
	uint16 bandIncrement;
	uint16 wantedPixelSize;
	uint32 formatFlags;
	int opened;
	int closed;
	Common::Array<Call> calls;
	Common::Array<Probe> probes;

private:
	Common::Array<byte> _image;
	uint _width;
	uint _height;
};

inline void put16(QuickTimeTestAtoms::Bytes &data, uint value) {
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

inline void put24(QuickTimeTestAtoms::Bytes &data, uint value) {
	data.push_back((byte)(value >> 16));
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

/**
 * A strip of a Cinepak frame: one codebook entry of the given luminance (or
 * none when it is negative: the strip keeps the codebook it has) and an index
 * of that entry for each of the blocks of 4x4 pixels of the strip.
 */
inline void cinepakStrip(QuickTimeTestAtoms::Bytes &frame, byte id, uint rows, uint width, int luma) {
	const uint start = frame.size();
	const uint blocks = (width / 4) * (rows / 4);
	frame.push_back(id);
	put24(frame, 0);
	put16(frame, 0);
	put16(frame, 0);
	put16(frame, rows);
	put16(frame, width);
	if (luma >= 0) {
		frame.push_back(0x22);
		put24(frame, 10);
		for (int i = 0; i < 4; i++)
			frame.push_back((byte)luma);

		frame.push_back(0);
		frame.push_back(0);
	}

	frame.push_back(0x32);
	put24(frame, 4 + blocks);
	for (uint i = 0; i < blocks; i++)
		frame.push_back(0);

	const uint length = frame.size() - start;
	frame[start + 1] = (byte)(length >> 16);
	frame[start + 2] = (byte)(length >> 8);
	frame[start + 3] = (byte)length;
}

/**
 * A Cinepak frame of an image of 16 by 12 pixels: a key frame is one strip of
 * luminance 100; the frame after it has a strip of eight rows that keeps this
 * and one of four rows of luminance 200.
 */
inline QuickTimeTestAtoms::Bytes cinepakFrame(bool key) {
	QuickTimeTestAtoms::Bytes frame;
	frame.push_back(key ? 0 : 1);
	put24(frame, 0);
	put16(frame, 16);
	put16(frame, 12);
	put16(frame, key ? 1 : 2);
	if (key) {
		cinepakStrip(frame, 0x10, 12, 16, 100);
	} else {
		cinepakStrip(frame, 0x11, 8, 16, -1);
		cinepakStrip(frame, 0x11, 4, 16, 200);
	}

	frame[1] = (byte)(frame.size() >> 16);
	frame[2] = (byte)(frame.size() >> 8);
	frame[3] = (byte)frame.size();
	return frame;
}

/**
 * The frame numbers (1 based samples) of the calls that had a destination and
 * the ones that did not.
 */
inline Common::String describeCalls(const Common::Array<FakeCodec::Call> &calls) {
	Common::String text;
	for (uint i = 0; i < calls.size(); i++)
		text += Common::String::format("%s%d%s", i ? " " : "", calls[i].frame, calls[i].destination ? "*" : "");

	return text;
}

/**
 * A video track and the file around it, in memory. The samples are laid out one
 * after the other in the data of the file.
 */
class MovieBuilder {
public:
	typedef QuickTimeTestAtoms::Bytes Bytes;

	explicit MovieBuilder(uint32 width = 16, uint32 height = 12) : _width(width), _height(height), _hasEdits(false) {}

	/** Adds a description to the track and answers its id (1 based). */
	uint32 addDescription(const char *format, uint32 depth, int clutId = -1) {
		_descriptions.push_back(QuickTimeTestAtoms::videoDescription(format, _width, _height, depth, clutId));
		return _descriptions.size();
	}

	/**
	 * Adds a description in the form of the bytes of an entry of the sample
	 * description atom.
	 */
	uint32 addRawDescription(const Bytes &entry) {
		_descriptions.push_back(entry);
		return _descriptions.size();
	}

	void addSample(byte mode, byte value, uint32 description = 1, bool key = true, uint32 duration = 40) {
		Bytes data;
		data.push_back(mode);
		data.push_back(value);
		addSampleData(data, description, key, duration);
	}

	void addSampleData(const Bytes &data, uint32 description = 1, bool key = true, uint32 duration = 40) {
		_samples.push_back(data);
		_sampleDescription.push_back(description);
		_sampleKey.push_back(key);
		_sampleDuration.push_back(duration);
	}

	void addEdit(uint32 duration, int32 mediaTime, uint32 rate = 0x10000) {
		_hasEdits = true;
		_edits.push_back(QuickTimeTestAtoms::EditSpec(duration, mediaTime, rate));
	}

	/** The whole file: the data atom first, the movie atom after it. */
	Bytes build() const {
		QuickTimeTestAtoms::Writer mdat;
		Common::Array<uint32> offsets;
		for (uint i = 0; i < _samples.size(); i++) {
			offsets.push_back(8 + mdat.size());
			mdat.bytes(_samples[i]);
		}

		uint32 mediaDuration = 0;
		QuickTimeTestAtoms::TrackSpec track;
		track.id = 1;
		track.mediaType = "vide";
		track.mediaTimeScale = 600;
		track.width = _width;
		track.height = _height;
		track.descriptions = _descriptions;
		bool allKeys = true;
		for (uint i = 0; i < _samples.size(); i++) {
			mediaDuration += _sampleDuration[i];
			if (i > 0 && _sampleDuration[i] == _sampleDuration[i - 1])
				track.times.back().count++;
			else
				track.times.push_back(QuickTimeTestAtoms::RunSpec(1, _sampleDuration[i]));

			track.chunks.push_back(QuickTimeTestAtoms::ChunkSpec(i + 1, 1, _sampleDescription[i]));
			track.sizes.push_back(_samples[i].size());
			track.offsets.push_back(offsets[i]);
			allKeys = allKeys && _sampleKey[i];
		}

		if (!allKeys) {
			track.hasSync = true;
			for (uint i = 0; i < _samples.size(); i++) {
				if (_sampleKey[i])
					track.sync.push_back(i + 1);
			}
		}

		uint32 movieDuration = mediaDuration;
		if (_hasEdits) {
			track.hasEdits = true;
			track.edits = _edits;
			movieDuration = 0;
			for (uint i = 0; i < _edits.size(); i++)
				movieDuration += _edits[i].duration;
		}

		track.mediaDuration = mediaDuration;
		track.duration = movieDuration;

		Common::Array<QuickTimeTestAtoms::TrackSpec> tracks;
		tracks.push_back(track);
		return QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("mdat", mdat.data()), QuickTimeTestAtoms::moov(600, movieDuration, tracks));
	}

private:
	uint32 _width;
	uint32 _height;
	bool _hasEdits;
	Common::Array<Bytes> _descriptions;
	Common::Array<Bytes> _samples;
	Common::Array<uint32> _sampleDescription;
	Common::Array<bool> _sampleKey;
	Common::Array<uint32> _sampleDuration;
	Common::Array<QuickTimeTestAtoms::EditSpec> _edits;
};

/**
 * A movie file that is read: the stream the player takes its samples from and
 * the tables of its video track.
 */
class LoadedMovie {
public:
	explicit LoadedMovie(const QuickTimeTestAtoms::Bytes &bytes, QuickTime::Version version = QuickTime::kVersion2_12) :
			_bytes(bytes), _stream(_bytes.data(), _bytes.size()),
			_ok(QuickTime::parse(&_stream, version, _info)) {}

	bool ok() const { return _ok && !_info.tracks.empty(); }
	Common::MemoryReadStream *stream() { return &_stream; }
	const QuickTime::MovieInfo &info() const { return _info; }
	const QuickTime::TrackInfo &track() const { return _info.tracks[0]; }

	/** Give the movie the colour table of its 'ctab' atom. */
	void setColorTable(const QuickTime::ColorTable &table) {
		_info.hasColorTable = true;
		_info.colorTable = table;
	}

private:
	QuickTimeTestAtoms::Bytes _bytes;
	Common::MemoryReadStream _stream;
	QuickTime::MovieInfo _info;
	bool _ok;
};

/**
 * The colour of a pixel of a surface of a display as red, green, blue
 * (0xRRGGBB): through the palette for the indexed depths.
 */
inline uint32 colorAt(const Graphics::Surface &surface, const QuickTime::DisplayModel &display, int x, int y) {
	if (display.isIndexed()) {
		const uint index = *((const byte *)surface.getBasePtr(x, y));
		return ((uint32)display.palette[index * 3] << 16) | ((uint32)display.palette[index * 3 + 1] << 8) | display.palette[index * 3 + 2];
	}

	byte red, green, blue;
	display.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	return ((uint32)red << 16) | ((uint32)green << 8) | blue;
}

} // End of namespace QuickTimeLegacyVideoTest

#endif

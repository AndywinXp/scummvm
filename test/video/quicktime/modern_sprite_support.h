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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_SPRITE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_SPRITE_SUPPORT_H

// What the tests of the sprite handler share: builders of the atom containers that the samples of a
// sprite track are made of, a host with a sprite track whose samples a test describes, and a rig
// that drives a handler over it.

#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModernSpriteTest {

typedef Common::Array<byte> Bytes;

inline void put16(Bytes &bytes, uint32 value) {
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
}

inline void put32(Bytes &bytes, uint32 value) {
	put16(bytes, value >> 16);
	put16(bytes, value & 0xFFFF);
}

inline void append(Bytes &bytes, const Bytes &more) {
	for (uint i = 0; i < more.size(); i++)
		bytes.push_back(more[i]);
}

/** An atom with data. */
inline Bytes leaf(uint32 type, int32 id, const Bytes &data) {
	Bytes atom;
	put32(atom, 20 + data.size());
	put32(atom, type);
	put32(atom, (uint32)id);
	put16(atom, 0);
	put16(atom, 0);
	put32(atom, 0);
	append(atom, data);
	return atom;
}

/** An atom with children. */
inline Bytes node(uint32 type, int32 id, const Common::Array<Bytes> &children) {
	uint32 size = 20;
	for (uint i = 0; i < children.size(); i++)
		size += children[i].size();

	Bytes atom;
	put32(atom, size);
	put32(atom, type);
	put32(atom, (uint32)id);
	put16(atom, 0);
	put16(atom, children.size());
	put32(atom, 0);
	for (uint i = 0; i < children.size(); i++)
		append(atom, children[i]);

	return atom;
}

/** The image of a container: twelve bytes and the root atom. */
inline Bytes container(const Bytes &root) {
	Bytes bytes(12);
	for (uint i = 0; i < 12; i++)
		bytes[i] = 0;

	append(bytes, root);
	return bytes;
}

/**
 * The bytes of a zlib stream that holds the data in blocks that are not
 * compressed.
 */
inline Bytes zlibStored(const Bytes &data) {
	Bytes out;
	out.push_back(0x78);
	out.push_back(0x01);

	uint32 at = 0;
	do {
		const uint32 count = MIN<uint32>(data.size() - at, 65535);
		const bool last = at + count == data.size();
		out.push_back(last ? 1 : 0);
		out.push_back((byte)count);
		out.push_back((byte)(count >> 8));
		out.push_back((byte)~count);
		out.push_back((byte)(~count >> 8));
		for (uint32 i = 0; i < count; i++)
			out.push_back(data[at + i]);

		at += count;
	} while (at < data.size());

	uint32 a = 1, b = 0;
	for (uint i = 0; i < data.size(); i++) {
		a = (a + data[i]) % 65521;
		b = (b + a) % 65521;
	}

	put32(out, (b << 16) | a);
	return out;
}

inline Bytes matrixBytes(const QuickTime::Matrix &matrix) {
	Bytes bytes;
	for (uint i = 0; i < 9; i++)
		put32(bytes, (uint32)matrix.m[i / 3][i % 3]);

	return bytes;
}

inline QuickTime::Matrix translation(int x, int y) {
	QuickTime::Matrix matrix;
	QuickTime::matrixIdentity(matrix);
	matrix.m[2][0] = x << 16;
	matrix.m[2][1] = y << 16;
	return matrix;
}

inline QuickTime::Matrix scaling(int numerator, int denominator) {
	QuickTime::Matrix matrix;
	QuickTime::matrixIdentity(matrix);
	matrix.m[0][0] = (numerator << 16) / denominator;
	matrix.m[1][1] = (numerator << 16) / denominator;
	return matrix;
}

inline Bytes bytes16(int value) {
	Bytes bytes;
	put16(bytes, (uint32)value);
	return bytes;
}

inline Bytes bytes32(uint32 value) {
	Bytes bytes;
	put32(bytes, value);
	return bytes;
}

inline Bytes modeBytes(uint32 mode, uint16 red = 0, uint16 green = 0, uint16 blue = 0) {
	Bytes bytes;
	put32(bytes, mode);
	put16(bytes, red);
	put16(bytes, green);
	put16(bytes, blue);
	return bytes;
}

/**
 * The properties of one sprite in a sample; a property that is not set is not in
 * the sprite atom.
 */
struct SpriteSpec {
	int32 id;
	bool hasMatrix, hasVisible, hasLayer, hasImage, hasMode;
	QuickTime::Matrix matrix;
	int visible, layer, image;
	uint32 mode;
	uint16 opColor[3];

	explicit SpriteSpec(int32 spriteId) : id(spriteId), hasMatrix(false), hasVisible(false), hasLayer(false), hasImage(false), hasMode(false), visible(0),
		layer(0), image(0), mode(0) {
		QuickTime::matrixIdentity(matrix);
		opColor[0] = opColor[1] = opColor[2] = 0;
	}

	SpriteSpec &at(int x, int y) {
		matrix = translation(x, y);
		hasMatrix = true;
		return *this;
	}

	SpriteSpec &withMatrix(const QuickTime::Matrix &value) {
		matrix = value;
		hasMatrix = true;
		return *this;
	}

	SpriteSpec &show(bool shown) {
		visible = shown ? 1 : 0;
		hasVisible = true;
		return *this;
	}

	SpriteSpec &inLayer(int value) {
		layer = value;
		hasLayer = true;
		return *this;
	}

	SpriteSpec &showing(int imageIndex) {
		image = imageIndex;
		hasImage = true;
		return *this;
	}

	SpriteSpec &drawnWith(uint32 graphicsMode, uint16 red = 0, uint16 green = 0, uint16 blue = 0) {
		mode = graphicsMode;
		opColor[0] = red;
		opColor[1] = green;
		opColor[2] = blue;
		hasMode = true;
		return *this;
	}

	Bytes atom() const {
		Common::Array<Bytes> properties;
		if (hasMatrix)
			properties.push_back(leaf(1, 1, matrixBytes(matrix)));

		if (hasVisible)
			properties.push_back(leaf(4, 1, bytes16(visible)));

		if (hasLayer)
			properties.push_back(leaf(5, 1, bytes16(layer)));

		if (hasMode)
			properties.push_back(leaf(6, 1, modeBytes(mode, opColor[0], opColor[1], opColor[2])));

		if (hasImage)
			properties.push_back(leaf(100, 1, bytes16(image)));

		return node(MKTAG('s', 'p', 'r', 't'), id, properties);
	}
};

/**
 * An image of the shared data of a key sample: a picture of a size filled with one colour,
 * stored as 'raw ' data of 32 bits (alpha, red, green and blue), or of 8 bits with a colour
 * table of its own.
 */
struct ImageSpec {
	int width, height;
	byte alpha, red, green, blue;
	int registrationX, registrationY;
	bool indexed;

	ImageSpec(int w, int h, byte r, byte g, byte b, byte a = 255) : width(w), height(h), alpha(a), red(r), green(g), blue(b), registrationX(0),
			registrationY(0), indexed(false) {}

	ImageSpec &registeredAt(int x, int y) {
		registrationX = x;
		registrationY = y;
		return *this;
	}

	/**
	 * Store the picture as indexes, all of them 1, with a table of two colours:
	 * black and the colour of the image.
	 */
	ImageSpec &withColorTable() {
		indexed = true;
		return *this;
	}

	Bytes atom() const {
		// the table that follows the fixed part of the description: the seed, the flags, the number
		// of colours less one, and each colour
		Bytes table;
		if (indexed) {
			put32(table, 0);
			put16(table, 0);
			put16(table, 1);
			put16(table, 0);
			put16(table, 0);
			put16(table, 0);
			put16(table, 0);
			put16(table, 1);
			put16(table, (uint32)red * 257);
			put16(table, (uint32)green * 257);
			put16(table, (uint32)blue * 257);
		}

		// the image description, 86 bytes and the table, then the picture
		Bytes description;
		put32(description, 86 + table.size());
		put32(description, MKTAG('r', 'a', 'w', ' '));
		for (uint i = 0; i < 6; i++)
			description.push_back(0);

		put16(description, 1);       // the data reference
		put16(description, 0);       // version
		put16(description, 0);       // revision
		put32(description, MKTAG('a', 'p', 'p', 'l'));
		put32(description, 0);
		put32(description, 512);
		put16(description, (uint32)width);
		put16(description, (uint32)height);
		put32(description, 0x480000);
		put32(description, 0x480000);
		put32(description, (uint32)(width * height * (indexed ? 1 : 4)));
		put16(description, 1);
		for (uint i = 0; i < 32; i++)
			description.push_back(0);

		put16(description, indexed ? 8 : 32); // depth
		put16(description, indexed ? 0 : 0xFFFF); // a table of its own, or none
		append(description, table);

		Bytes data = description;
		for (int i = 0; i < width * height; i++) {
			if (indexed) {
				data.push_back(1);
				continue;
			}

			data.push_back(alpha);
			data.push_back(red);
			data.push_back(green);
			data.push_back(blue);
		}

		Common::Array<Bytes> parts;
		parts.push_back(leaf(MKTAG('i', 'm', 'd', 'a'), 1, data));

		Bytes point;
		put32(point, (uint32)(registrationX << 16));
		put32(point, (uint32)(registrationY << 16));
		parts.push_back(leaf(MKTAG('i', 'm', 'r', 'g'), 1, point));
		return node(MKTAG('i', 'm', 'a', 'g'), 0, parts);
	}
};

inline Bytes keySample(const Common::Array<ImageSpec> &images, const Common::Array<SpriteSpec> &sprites) {
	Common::Array<Bytes> imageAtoms;
	for (uint i = 0; i < images.size(); i++) {
		// the images are numbered by their place, from 1: the id of the atom does not matter
		imageAtoms.push_back(images[i].atom());
	}

	Common::Array<Bytes> shared;
	shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, imageAtoms));

	Common::Array<Bytes> root;
	root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
	for (uint i = 0; i < sprites.size(); i++)
		root.push_back(sprites[i].atom());

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
}

inline Bytes changeSample(const Common::Array<SpriteSpec> &sprites) {
	Common::Array<Bytes> root;
	for (uint i = 0; i < sprites.size(); i++)
		root.push_back(sprites[i].atom());

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
}

/** The properties atom of a track. */
struct TrackSpec {
	bool hasFormat, hasBackground, hasScale, hasVisible;
	int format;
	uint16 background[3];
	bool scale, visible;

	TrackSpec() : hasFormat(false), hasBackground(false), hasScale(false), hasVisible(false), format(2), scale(false), visible(true) {
		background[0] = background[1] = background[2] = 0;
	}

	Bytes atoms() const {
		Common::Array<Bytes> children;
		if (hasBackground) {
			Bytes color;
			put16(color, background[0]);
			put16(color, background[1]);
			put16(color, background[2]);
			children.push_back(leaf(101, 1, color));
		}

		if (hasFormat)
			children.push_back(leaf(103, 1, bytes32((uint32)format)));

		if (hasScale)
			children.push_back(leaf(104, 1, Bytes(1, scale ? 1 : 0)));

		if (hasVisible)
			children.push_back(leaf(106, 1, Bytes(1, visible ? 1 : 0)));

		return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
	}
};

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

/**
 * What the track of a movie shows a sprite handler: a release, the compositor, the samples that a
 * test gives (the first one is a key sample, the others are key samples when the test says so), and
 * the settings that the movie keeps.
 */
class SpriteHost : public QuickTimeModern::MediaHost {
public:
	explicit SpriteHost(QuickTime::Version version = QuickTime::kVersion3_0, uint depth = 32)
		: _version(version), _capabilities(QuickTimeModern::ModernCapabilities::forVersion(version)),
		  _manager(_version), _timeBases(_manager, _version), _timeBase(nullptr), _icm(_manager, _version, _capabilities),
		  _display(QuickTime::DisplayModel::forDepth(depth)), _compositor(_display, _version), _movieScale(600), _movieDuration(0), _segmentStart(-1),
		  _segmentEnd(0), _error(0) {
		QuickTimeModern::registerDataHandlers(_manager, _streams, nullptr);
		QuickTimeModern::registerClocks(_manager, _clock);
		QuickTimeModern::registerModernCodecs(_manager, _version);
		QuickTimeModern::registerEffectCodecs(_manager, _version);
		_timeBase = _timeBases.create();
		QuickTime::matrixIdentity(_matrix);
		_compositor.setBox(Common::Rect(0, 0, 160, 120));
	}

	/**
	 * Make the media: the samples, each one `duration` ticks long, one chunk each. A sample is a
	 * key sample when the key list names it (the first one always is).
	 */
	void build(const Common::Array<Bytes> &samples, const Common::Array<uint32> &keys, uint32 duration, int width, int height, bool zlibCompressed = false) {
		QuickTime::MediaInfo &media = _track.media;
		media.timeScale = 600;
		media.duration = samples.size() * duration;
		media.type = QuickTimeModern::kSpriteMediaType;
		media.kind = QuickTime::kMediaSprite;

		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaSprite;
		description.format = 0;
		description.dataRefIndex = 1;
		for (uint i = 0; i < 12; i++)
			description.data.push_back(0);

		// the description may name a compressor of the samples
		if (zlibCompressed) {
			description.data[4] = 'z';
			description.data[5] = 'l';
			description.data[6] = 'i';
			description.data[7] = 'b';
		}

		media.samples.descriptions.push_back(description);
		media.samples.hasStsd = true;

		QuickTime::TimeToSampleEntry timing;
		timing.count = samples.size();
		timing.duration = duration;
		media.samples.timeToSample.push_back(timing);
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

		_file.clear();
		for (uint i = 0; i < 64; i++)
			_file.push_back(0);

		for (uint i = 0; i < samples.size(); i++) {
			Bytes stored = samples[i];
			if (zlibCompressed) {
				stored.clear();
				put32(stored, samples[i].size());
				append(stored, zlibStored(samples[i]));
			}

			media.samples.sizes.push_back(stored.size());
			media.samples.chunkOffsets.push_back(_file.size());
			append(_file, stored);
		}

		media.samples.hasStco = true;

		if (keys.size() > 1 || (keys.size() == 1 && keys[0] != 0)) {
			media.samples.syncSamples = keys;
			media.samples.hasStss = true;
		} else {
			media.samples.syncSamples.push_back(0);
			media.samples.hasStss = true;
		}

		media.samples.finish();
		_track.width = width << 16;
		_track.height = height << 16;
		_track.duration = media.duration;

		const uint32 id = _streams.add(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO);
		QuickTime::ComponentResult error = 0;
		_data.reset(QuickTimeModern::DataSource::open(_manager, QuickTimeModern::StreamTable::referenceTo(id), error));
		_samples.reset(new QuickTimeModern::SampleSource(media, *_data));
		_movieInfo.timeScale = _movieScale;
		_movieInfo.duration = _movieDuration = samples.size() * duration;
		_edits.build(_track.edits, false, (QuickTime::TimeValue)_track.duration, _movieScale, media.timeScale, (QuickTime::TimeValue)media.duration);
		_track.duration = _edits.duration();
	}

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
	const QuickTimeModern::Matte *matte() const override { return nullptr; }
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
	Bytes _file;
	Common::ScopedPtr<QuickTimeModern::DataSource> _data;
	Common::ScopedPtr<QuickTimeModern::SampleSource> _samples;
	QuickTime::TimeScale _movieScale;
	QuickTime::TimeValue _movieDuration;
	QuickTime::TimeValue _segmentStart;
	QuickTime::TimeValue _segmentEnd;
	QuickTime::Matrix _matrix;
	QuickTimeModern::GraphicsMode _mode;
	Common::ScopedPtr<QuickTime::Region> _clip;
	int32 _error;
};

struct HandlerRig {
	SpriteHost host;
	QuickTimeModern::SpriteMediaHandler *handler;
	uint32 result;

	HandlerRig(QuickTime::Version version, const Common::Array<Bytes> &samples, const Common::Array<uint32> &keys, const TrackSpec *track = nullptr,
			int width = 160, int height = 120, uint depth = 32, bool zlibCompressed = false) : host(version, depth), handler(nullptr), result(0) {
		host.build(samples, keys, 10, width, height, zlibCompressed);
		if (track)
			host._track.media.propertyAtoms = track->atoms();

		QuickTimeModern::MediaServices services;
		services.version = host._version;
		services.capabilities = &host._capabilities;
		Common::ScopedPtr<QuickTimeModern::MediaHandlerComponent> component(QuickTimeModern::createSpriteHandlerComponent(services));
		handler = static_cast<QuickTimeModern::SpriteMediaHandler *>(component->createHandler());
		handler->initialize(host, host.makeInit());
		handler->setActive(true);
	}

	~HandlerRig() { delete handler; }

	/**
	 * One task of the handler for a moment of the movie (the tracks of the tests
	 * start at 0 and every sample lasts 10 ticks).
	 */
	QuickTime::ComponentResult task(QuickTime::TimeValue movieTime, uint32 flags = 0) {
		result = 0;
		return handler->task(flags, movieTime, result);
	}

	/** The colour of a pixel of the movie, red, green and blue as 0xRRGGBB. */
	uint32 pixel(int x, int y) {
		const Graphics::ManagedSurface &surface = host._compositor.surface();
		byte red, green, blue;
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
		return ((uint32)red << 16) | ((uint32)green << 8) | blue;
	}
};

} // End of namespace QuickTimeModernSpriteTest

#endif

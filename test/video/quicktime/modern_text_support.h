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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TEXT_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_TEXT_SUPPORT_H

// What the tests of the text handler share: a track of text built from descriptions and samples
// that a test writes down, a host that gives the handler that track (a release, the
// tables, the edits, a compositor to draw in), and the pieces that make the bytes of a sample.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/util.h"

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/timebase.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimeModernTextTest {

using QuickTimeTestAtoms::Bytes;
using QuickTimeTestAtoms::Writer;
using QuickTimeModern::TextColor;

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

/**
 * A font of squares for the tests that need to know where the characters are: every character is 6
 * wide and 10 high (the large size, from 18 points, 8 by 14), and a letter is a solid block of 5 by
 * 8 with the baseline at 8 (11 for the large one). A space draws nothing.
 */
class BlockFont : public Graphics::Font {
public:
	BlockFont(int width, int height, int ascent) : _width(width), _height(height), _ascent(ascent) {}

	int getFontHeight() const override { return _height; }
	int getFontAscent() const override { return _ascent; }
	int getMaxCharWidth() const override { return _width; }
	int getCharWidth(uint32 chr) const override { return _width; }

	void drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const override {
		if (chr == ' ')
			return;

		for (int row = 0; row < _height - 2; row++) {
			for (int column = 0; column < _width - 1; column++) {
				const int px = x + column;
				const int py = y + row;
				if (px >= 0 && py >= 0 && px < dst->w && py < dst->h) {
					if (dst->format.bytesPerPixel == 1)
						*(byte *)dst->getBasePtr(px, py) = (byte)color;
					else
						memcpy(dst->getBasePtr(px, py), &color, sizeof(color));
				}
			}
		}
	}

	using Graphics::Font::drawChar;

private:
	int _width;
	int _height;
	int _ascent;
};

class BlockFontSource : public QuickTimeModern::TextFontSource {
public:
	BlockFontSource() : _small(6, 10, 8), _large(8, 14, 11) {}

	const Graphics::Font *font(const QuickTimeModern::TextFontRequest &request) const override { return request.size >= 18 ? &_large : &_small; }

private:
	BlockFont _small;
	BlockFont _large;
};

struct DescSpec {
	uint32 flags;
	int16 justification;
	TextColor background;
	int16 top, left, bottom, right;
	int16 font;
	uint8 face;
	int16 size;
	TextColor color;
	Common::String fontName;
	Bytes atoms;         // The atoms that follow the name of the font in the description.

	DescSpec() : flags(0), justification(1), background(0xFFFF, 0xFFFF, 0xFFFF), top(0), left(0), bottom(48), right(160), font(1), face(0), size(12) {}

	/**
	 * The description of the sample table, with the data that follows its 16
	 * byte header.
	 */
	QuickTime::SampleDescription make() const {
		Writer w;
		w.u32(flags).u32((uint32)(int32)justification).u16(background.red).u16(background.green).u16(background.blue);
		w.u16((uint16)top).u16((uint16)left).u16((uint16)bottom).u16((uint16)right);
		w.u32(0).u16((uint16)(size + 4)).u16((uint16)size).u16((uint16)font).u8(face).u8(0).u16((uint16)size);
		w.u16(color.red).u16(color.green).u16(color.blue);
		if (!fontName.empty())
			w.pascal(fontName.c_str(), fontName.size() + 1);
		else if (!atoms.empty())
			w.u8(0);

		w.bytes(atoms);

		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaText;
		description.format = MKTAG('t', 'e', 'x', 't');
		description.dataRefIndex = 1;
		description.data = w.data();
		return description;
	}
};

/** An atom of the extension of a sample. */
inline Bytes atomOf(const char *type, const Bytes &payload) {
	return QuickTimeTestAtoms::atom(type, payload);
}

inline Bytes highlightAtom(int32 start, int32 end) {
	return atomOf("hlit", Writer().u32((uint32)start).u32((uint32)end).data());
}

inline Bytes highlightColorAtom(uint16 red, uint16 green, uint16 blue) {
	return atomOf("hclr", Writer().u16(red).u16(green).u16(blue).data());
}

inline Bytes delayAtom(uint32 units) {
	return atomOf("dlay", Writer().u32(units).data());
}

inline Bytes shadowAtoms(int16 vertical, int16 horizontal, int16 translucency) {
	return QuickTimeTestAtoms::join(atomOf("drpo", Writer().u16((uint16)vertical).u16((uint16)horizontal).data()),
		atomOf("drpt", Writer().u16((uint16)translucency).data()));
}

inline Bytes boxAtom(int16 top, int16 left, int16 bottom, int16 right) {
	return atomOf("tbox", Writer().u16((uint16)top).u16((uint16)left).u16((uint16)bottom).u16((uint16)right).data());
}

struct KaraokeStep {
	int32 endTime;
	int16 start;
	int16 end;
};

inline Bytes karaokeAtom(const Common::Array<KaraokeStep> &steps) {
	Writer w;
	w.u32(steps.size());
	for (uint i = 0; i < steps.size(); i++)
		w.u32((uint32)steps[i].endTime).u16((uint16)steps[i].start).u16((uint16)steps[i].end);

	return atomOf("krok", w.data());
}

inline Bytes styleAtom(const Common::Array<QuickTimeModern::TextStyle> &runs) {
	Writer w;
	w.u16(runs.size());
	for (uint i = 0; i < runs.size(); i++) {
		const QuickTimeModern::TextStyle &r = runs[i];
		w.u32((uint32)r.startChar).u16((uint16)(r.size + 4)).u16((uint16)r.size).u16((uint16)r.font).u8(r.face).u8(0).u16((uint16)r.size);
		w.u16(r.color.red).u16(r.color.green).u16(r.color.blue);
	}

	return atomOf("styl", w.data());
}

/**
 * The bytes of a sample of the format 'text': the length, the text and the
 * atoms after it.
 */
inline Bytes sampleOf(const Common::String &text, const Bytes &atoms = Bytes()) {
	Writer w;
	w.u16(text.size());
	for (uint i = 0; i < text.size(); i++)
		w.u8((byte)text[i]);

	return QuickTimeTestAtoms::join(w.data(), atoms);
}

/**
 * One link of a hypertext: the range of the text that it covers, and its
 * face, colour and event when it has them.
 */
struct LinkSpec {
	int32 start;
	int32 end;
	bool hasFace;
	uint8 face;
	bool hasColor;
	TextColor color;
	uint32 eventType;
	LinkSpec() : start(0), end(0), hasFace(false), face(0), hasColor(false), eventType(0) {}
};

inline Bytes qtAtom(uint32 type, uint32 id, const Bytes &data, const Common::Array<Bytes> &children = Common::Array<Bytes>()) {
	Writer w;
	Bytes kids;
	for (uint i = 0; i < children.size(); i++)
		kids = QuickTimeTestAtoms::join(kids, children[i]);

	w.u32(20 + data.size() + kids.size()).u32(type).u32(id).u16(0).u16(children.size()).u32(0).bytes(data).bytes(kids);
	return w.data();
}

/**
 * The atom container of a hypertext: the root, the 'wtxt' atom and its links,
 * each with a range and a style.
 */
inline Bytes hyperTextContainer(const Common::Array<LinkSpec> &links) {
	Common::Array<Bytes> linkAtoms;
	for (uint i = 0; i < links.size(); i++) {
		const LinkSpec &l = links[i];
		Common::Array<Bytes> parts;
		parts.push_back(qtAtom(MKTAG('s', 't', 'r', 't'), 1, Writer().u32((uint32)l.start).data()));
		parts.push_back(qtAtom(MKTAG('e', 'n', 'd', ' '), 1, Writer().u32((uint32)l.end).data()));
		if (l.hasFace || l.hasColor) {
			Common::Array<Bytes> style;
			if (l.hasFace)
				style.push_back(qtAtom(MKTAG('h', 'f', 'a', 'c'), 1, Writer().u8(l.face).u8(0).u8(0).u8(0).data()));

			if (l.hasColor)
				style.push_back(qtAtom(MKTAG('h', 'c', 'o', 'l'), 1, Writer().u16(l.color.red).u16(l.color.green).u16(l.color.blue).data()));

			parts.push_back(qtAtom(MKTAG('s', 't', 'y', 'l'), 1, Bytes(), style));
		}

		if (l.eventType)
			parts.push_back(qtAtom(MKTAG('e', 'v', 'n', 't'), l.eventType, Writer().u32(0x12345678).data()));

		linkAtoms.push_back(qtAtom(MKTAG('h', 't', 'x', 't'), i + 1, Bytes(), parts));
	}

	Common::Array<Bytes> root;
	root.push_back(qtAtom(MKTAG('w', 't', 'x', 't'), 1, Bytes(), linkAtoms));
	Bytes container = Writer().zeros(12).data();
	return QuickTimeTestAtoms::join(container, qtAtom(MKTAG('s', 'e', 'a', 'n'), 1, Bytes(), root));
}

struct SampleSpec {
	Bytes data;
	uint32 duration;     // Media time scale units, 600 to the second.
	bool key;            // A sync sample; the others are highlight samples.
	uint32 description;  // Counted from 1.

	SampleSpec() : duration(600), key(true), description(1) {}
	SampleSpec(const Bytes &d, uint32 length, bool sync = true, uint32 desc = 1) : data(d), duration(length), key(sync), description(desc) {}
};

/**
 * What the track of a movie shows the text handler: a release, the compositor, the tables over a
 * file of the samples that a test lists, the edits and the settings that the movie keeps.
 */
class TextHost : public QuickTimeModern::MediaHost {
public:
	explicit TextHost(QuickTime::Version version = QuickTime::kVersion3_0, uint depth = 32)
		: _version(version), _capabilities(QuickTimeModern::ModernCapabilities::forVersion(version)),
		  _manager(_version), _timeBases(_manager, _version), _timeBase(nullptr), _icm(_manager, _version, _capabilities),
		  _display(QuickTime::DisplayModel::forDepth(depth)), _compositor(_display, _version), _movieScale(600), _movieDuration(0),
		  _segmentStart(-1), _segmentEnd(0), _error(0) {
		QuickTimeModern::registerDataHandlers(_manager, _streams, nullptr);
		QuickTimeModern::registerClocks(_manager, _clock);
		_timeBase = _timeBases.create();
		QuickTime::matrixIdentity(_matrix);
		_compositor.setBox(Common::Rect(0, 0, 160, 120));
	}

	/**
	 * Make the media: the descriptions, the samples in the order of time, and
	 * the size of the track.
	 */
	void build(const Common::Array<DescSpec> &descriptions, const Common::Array<SampleSpec> &list, int width = 160, int height = 48) {
		QuickTime::MediaInfo &media = _track.media;
		media.timeScale = 600;
		media.type = MKTAG('t', 'e', 'x', 't');
		media.kind = QuickTime::kMediaText;

		media.samples.descriptions.clear();
		for (uint i = 0; i < descriptions.size(); i++)
			media.samples.descriptions.push_back(descriptions[i].make());

		media.samples.hasStsd = true;

		// One run of 'stts' for every sample, so that the durations may differ; one chunk for each
		// sample
		uint32 total = 0;
		_file.clear();
		for (uint i = 0; i < 64; i++)
			_file.push_back(0);

		for (uint i = 0; i < list.size(); i++) {
			QuickTime::TimeToSampleEntry timing;
			timing.count = 1;
			timing.duration = list[i].duration;
			media.samples.timeToSample.push_back(timing);

			QuickTime::SampleToChunkEntry chunks;
			chunks.firstChunk = i;
			chunks.samplesPerChunk = 1;
			chunks.descriptionId = list[i].description;
			media.samples.sampleToChunk.push_back(chunks);

			media.samples.chunkOffsets.push_back(_file.size());
			media.samples.sizes.push_back(list[i].data.size());
			for (uint b = 0; b < list[i].data.size(); b++)
				_file.push_back(list[i].data[b]);

			total += list[i].duration;
			if (!list[i].key)
				_hasHighlights = true;
		}

		media.duration = total;
		media.samples.hasStts = true;
		media.samples.declaredSamples = list.size();
		media.samples.constantSize = 0;
		media.samples.hasStsz = true;
		media.samples.hasStsc = true;
		media.samples.hasStco = true;

		// The key samples, when one is not
		if (_hasHighlights) {
			for (uint i = 0; i < list.size(); i++) {
				if (list[i].key)
					media.samples.syncSamples.push_back(i);
			}

			media.samples.hasStss = true;
		}

		media.samples.finish();
		_track.width = width << 16;
		_track.height = height << 16;
		_track.duration = total;

		const uint32 id = _streams.add(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO);
		QuickTime::ComponentResult error = 0;
		_data.reset(QuickTimeModern::DataSource::open(_manager, QuickTimeModern::StreamTable::referenceTo(id), error));
		_samples.reset(new QuickTimeModern::SampleSource(media, *_data));
		_movieInfo.timeScale = _movieScale;
		_movieInfo.duration = _movieDuration = total;
		_edits.build(_track.edits, false, (QuickTime::TimeValue)_track.duration, _movieScale, media.timeScale, (QuickTime::TimeValue)media.duration);
		_track.duration = _edits.duration();
	}

	QuickTimeModern::MediaInit makeInit(QuickTime::Fixed rate = 0) const {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = _movieScale;
		init.mediaTimeScale = 600;
		init.movieDuration = _movieDuration;
		init.trackDuration = _movieDuration;
		init.mediaDuration = _track.media.duration;
		init.effectiveRate = rate;
		init.width = _track.width;
		init.height = _track.height;
		init.displayMatrix = _matrix;
		return init;
	}

	void setMatrix(const QuickTime::Matrix &matrix) { _matrix = matrix; }
	void setMode(const QuickTimeModern::GraphicsMode &mode) { _mode = mode; }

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
	int32 _error;
	bool _hasHighlights = false;
};

/**
 * A text handler over a host of a release, that a test drives with tasks of the movie time. The
 * handler is active and its movie is stopped (the rate is 0) until a test plays it; a task of a
 * stopped movie draws only when it is forced, as the movie forces it after a seek.
 */
struct HandlerRig {
	TextHost host;
	QuickTimeModern::TextHandlerComponent component;
	QuickTimeModern::TextMediaHandler *handler;
	uint32 _result;

	HandlerRig(QuickTime::Version version, const Common::Array<DescSpec> &descriptions, const Common::Array<SampleSpec> &samples, int width = 160,
			int height = 48, uint depth = 32, const QuickTimeModern::TextFontSource *fonts = nullptr)
			: host(version, depth), handler(nullptr), _result(0) {
		host.build(descriptions, samples, width, height);
		if (fonts)
			component.setFontSource(fonts);

		handler = static_cast<QuickTimeModern::TextMediaHandler *>(component.createHandler());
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
	 * Seek, as a movie does: the handler is told that the time jumped, then one
	 * task.
	 */
	QuickTime::ComponentResult seekTo(QuickTime::TimeValue movieTime) {
		handler->timeJumped();
		handler->preroll(movieTime, 0x10000);
		return task(movieTime);
	}

	/** Play: the rate of the movie is 1.0. */
	void play() { handler->setRate(0x10000); }

	const QuickTimeModern::TextState &state() const { return handler->state(); }

	/** The pixel of the movie at a point of the box of the movie. */
	uint32 pixel(int x, int y) const {
		const Graphics::ManagedSurface &surface = host._compositor.surface();
		if (surface.format.bytesPerPixel == 1)
			return *(const byte *)surface.getBasePtr(x, y);

		return surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
	}

	/**
	 * The pixel that a colour of 16 bits per channel is on the display of the
	 * host.
	 */
	uint32 pixelOf(const TextColor &color) const {
		const Graphics::PixelFormat &format = host._compositor.surface().format;
		return format.RGBToColor((byte)(color.red >> 8), (byte)(color.green >> 8), (byte)(color.blue >> 8));
	}

	Common::Array<DescSpec> unused;
};

/**
 * The descriptions and the samples in a short way, for the tests that need only
 * a few.
 */
inline Common::Array<DescSpec> oneDescription(const DescSpec &spec = DescSpec()) {
	Common::Array<DescSpec> list;
	list.push_back(spec);
	return list;
}

inline Common::Array<SampleSpec> samplesOf(const SampleSpec &a) {
	Common::Array<SampleSpec> list;
	list.push_back(a);
	return list;
}

inline Common::Array<SampleSpec> samplesOf(const SampleSpec &a, const SampleSpec &b) {
	Common::Array<SampleSpec> list = samplesOf(a);
	list.push_back(b);
	return list;
}

inline Common::Array<SampleSpec> samplesOf(const SampleSpec &a, const SampleSpec &b, const SampleSpec &c) {
	Common::Array<SampleSpec> list = samplesOf(a, b);
	list.push_back(c);
	return list;
}

} // End of namespace QuickTimeModernTextTest

#endif

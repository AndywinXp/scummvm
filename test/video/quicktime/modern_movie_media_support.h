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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MOVIE_MEDIA_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_MOVIE_MEDIA_SUPPORT_H

// What the tests of the media of movies in a track share: the samples that name a movie, a runtime that
// finds the files of the movies by their names, and the movies that hold a track of movies.

#include "common/array.h"
#include "common/endian.h"
#include "common/hashmap.h"
#include "common/memstream.h"
#include "graphics/managed_surface.h"

#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/movie_media.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModernMovieMediaTest {

typedef QuickTimeTestAtoms::Bytes Bytes;
typedef QuickTimeTestAtoms::Writer Writer;
typedef QuickTime::AtomContainer::Atom Atom;

inline Bytes be32(uint32 value) {
	Bytes bytes;
	bytes.push_back((byte)(value >> 24));
	bytes.push_back((byte)(value >> 16));
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
	return bytes;
}

inline uint32 tagOf(const char *four) {
	return MKTAG(four[0], four[1], four[2], four[3]);
}

/**
 * The sample of a track of movies: the data reference of the movie by an address, and what the sample says of how the
 * movie plays and where it goes. The fields that are -1 or 0 are not written.
 */
struct ChildSample {
	Common::String url;
	bool slaveTime;
	bool playWhenReady;
	bool slaveAudio;
	bool slaveTrack;
	int top;
	int left;
	int width;
	int height;
	const char *fit;
	int loop;
	const char *alternateText;
	bool loadActions;

	ChildSample() : slaveTime(false), playWhenReady(false), slaveAudio(false), slaveTrack(false), top(-1), left(-1), width(-1), height(-1),
		fit(nullptr), loop(0), alternateText(nullptr), loadActions(false) {}

	Bytes write() const {
		QuickTime::AtomContainer container;
		container.create();

		if (!url.empty()) {
			Bytes reference = be32(tagOf("url "));
			for (uint i = 0; i < url.size(); i++)
				reference.push_back((byte)url[i]);

			reference.push_back(0);
			container.insertChild(0, tagOf("mmdr"), 1, 0, reference.data(), reference.size());
		}

		addFlag(container, "slti", slaveTime);
		addFlag(container, "play", playWhenReady);
		addFlag(container, "slau", slaveAudio);
		addFlag(container, "sltr", slaveTrack);

		if (loop) {
			byte mode = (byte)loop;
			container.insertChild(0, tagOf("loop"), 1, 0, &mode, 1);
		}

		if (alternateText)
			container.insertChild(0, tagOf("altt"), 1, 0, alternateText, strlen(alternateText));

		if (top >= 0 || width >= 0 || fit) {
			Atom region = 0;
			container.insertChild(0, tagOf("regi"), 1, 0, nullptr, 0, &region);

			if (top >= 0 || width >= 0) {
				Atom rect = 0;
				container.insertChild(region, tagOf("rect"), 1, 0, nullptr, 0, &rect);
				if (top >= 0) {
					const Bytes topBytes = be32((uint32)top);
					container.insertChild(rect, tagOf("top "), 1, 0, topBytes.data(), 4);
					const Bytes leftBytes = be32((uint32)left);
					container.insertChild(rect, tagOf("left"), 1, 0, leftBytes.data(), 4);
				}

				if (width >= 0) {
					const Bytes heightBytes = be32((uint32)height);
					container.insertChild(rect, tagOf("ht  "), 1, 0, heightBytes.data(), 4);
					const Bytes widthBytes = be32((uint32)width);
					container.insertChild(rect, tagOf("wd  "), 1, 0, widthBytes.data(), 4);
				}
			}

			if (fit) {
				const Bytes fitBytes = be32(tagOf(fit));
				container.insertChild(region, tagOf("fit "), 1, 0, fitBytes.data(), 4);
			}
		}

		if (loadActions) {
			// The actions of the event of the load: one that sets the rate of the movie
			Atom load = 0;
			container.insertChild(0, tagOf("load"), 1, 0, nullptr, 0, &load);
			Atom action = 0;
			container.insertChild(load, tagOf("actn"), 1, 0, nullptr, 0, &action);
			const Bytes which = be32(1025);
			container.insertChild(action, tagOf("whic"), 1, 0, which.data(), 4);
		}

		Common::Array<byte> image;
		container.write(image);
		return image;
	}

private:
	static void addFlag(QuickTime::AtomContainer &container, const char *type, bool value) {
		if (!value)
			return;

		byte one = 1;
		container.insertChild(0, tagOf(type), 1, 0, &one, 1);
	}
};

/**
 * The media property atom of a track of movies with a list of elements: each element places a track of the movie at a time.
 */
struct ElementSpec {
	uint32 trackId;
	int32 startOffset;
	int32 startElement;
	uint32 startKind;
	bool hasEnd;
	int32 endOffset;

	ElementSpec() : trackId(0), startOffset(0), startElement(-1), startKind(0), hasEnd(false), endOffset(0) {}
};

inline Bytes syncValue(int32 element, uint32 kind, int32 offset) {
	Bytes bytes = be32((uint32)element);
	bytes.push_back((byte)kind);
	bytes.push_back(0);
	const Bytes tail = be32((uint32)offset);
	for (uint i = 0; i < 4; i++)
		bytes.push_back(tail[i]);

	return bytes;
}

inline Bytes properties(const Common::Array<ElementSpec> &elements, bool instantiated = false) {
	QuickTime::AtomContainer container;
	container.create();

	Atom list = 0;
	container.insertChild(0, tagOf("mmdp"), 1, 0, nullptr, 0, &list);
	for (uint i = 0; i < elements.size(); i++) {
		Atom element = 0;
		container.insertChild(list, tagOf("melm"), (int32)(i + 1), 0, nullptr, 0, &element);

		const Bytes id = be32(elements[i].trackId);
		container.insertChild(element, tagOf("tkID"), 1, 0, id.data(), 4);

		const Bytes start = syncValue(elements[i].startElement, elements[i].startKind, elements[i].startOffset);
		container.insertChild(element, tagOf("strt"), 1, 0, start.data(), start.size());

		if (elements[i].hasEnd) {
			Atom end = 0;
			container.insertChild(element, tagOf("end "), 1, 0, nullptr, 0, &end);
			const Bytes value = syncValue(-1, 0, elements[i].endOffset);
			container.insertChild(end, tagOf("eval"), 1, 0, value.data(), value.size());
			byte zero = 0;
			container.insertChild(end, tagOf("scal"), 1, 0, &zero, 1);
			container.insertChild(end, tagOf("isdu"), 1, 0, &zero, 1);
		}
	}

	if (instantiated) {
		byte one = 1;
		container.insertChild(0, tagOf("inst"), 1, 0, &one, 1);
	}

	Common::Array<byte> image;
	container.write(image);
	return image;
}

/**
 * The file of a movie with a track of movies and the other tracks that the test says. The track of movies is the first
 * one, has the id 1 and holds one sample: the one that the test gives.
 */
inline Bytes parentFile(const ChildSample &sample, uint32 duration, uint32 width, uint32 height, const QuickTimeModernMovieTest::Tracks &others = QuickTimeModernMovieTest::Tracks(),
		const Bytes &propertyAtoms = Bytes(), uint32 mediaDuration = 0) {
	using namespace QuickTimeTestAtoms;
	const Bytes sampleBytes = sample.write();

	TrackSpec track;
	track.id = 1;
	track.mediaType = "moov";
	track.duration = duration;
	track.width = width;
	track.height = height;
	track.mediaTimeScale = 600;
	track.mediaDuration = mediaDuration ? mediaDuration : duration;
	track.descriptions.push_back(otherDescription("moov", 0));
	track.times.push_back(RunSpec(1, track.mediaDuration));
	track.chunks.push_back(ChunkSpec(1, 1, 1));
	track.sizes.push_back(sampleBytes.size());

	// The samples follow the header of the atom of the data
	track.offsets.push_back(8);

	Bytes body = QuickTimeModernMovieTest::Rig::header(duration, 0x10000, 0x100);
	body = join(body, propertyAtoms.empty() ? trak(track) : QuickTimeModernWiredWorld::trackWithProperties(track, propertyAtoms));
	for (uint i = 0; i < others.size(); i++)
		body = join(body, trak(others[i]));

	return join(atom("mdat", sampleBytes), atom("moov", body));
}

/** The file of a movie of one fake track of 64 by 48 pixels that lasts the time, with a name or an ID that the movie gives itself. */
inline Bytes childFile(uint32 duration, const char *name = nullptr, const char *id = nullptr, const char *type = "fake") {
	using namespace QuickTimeTestAtoms;
	QuickTimeModernMovieTest::Tracks tracks;
	tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, duration, 0, 64, 48, type));

	Bytes body = QuickTimeModernMovieTest::Rig::header(duration, 0x10000, 0x100);
	body = join(body, trak(tracks[0]));

	Bytes items;
	if (name) {
		const Common::String text = Common::String("moviename=") + name;
		Bytes data;
		for (uint i = 0; i < text.size(); i++)
			data.push_back((byte)text[i]);

		items = join(items, atom("plug", data));
	}

	if (id) {
		const Common::String text = Common::String("movieid=") + id;
		Bytes data;
		for (uint i = 0; i < text.size(); i++)
			data.push_back((byte)text[i]);

		items = join(items, atom("plug", data));
	}

	if (!items.empty())
		body = join(body, atom("udta", items));

	return join(atom("mdat", Writer().zeros(64).data()), atom("moov", body));
}

/** A handler that paints the picture of its movie one colour at every task, which is what a movie that plays in a track shows. */
class FillHandler : public QuickTimeModern::MediaHandler {
public:
	FillHandler() : _host(nullptr) {}

	static uint32 color(const Graphics::PixelFormat &format) {
		return format.RGBToColor(200, 20, 30);
	}

	QuickTime::OSType mediaType() const override { return MKTAG('f', 'i', 'l', 'l'); }

	QuickTime::ComponentResult initialize(QuickTimeModern::MediaHost &host, const QuickTimeModern::MediaInit &init) override {
		_host = &host;
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override {
		result = 0;
		if (flags & QuickTimeModern::kTaskReportOnly)
			return QuickTime::kNoErr;

		QuickTimeModern::Compositor &compositor = _host->compositor();
		Graphics::ManagedSurface &surface = compositor.surface();
		surface.fillRect(Common::Rect(surface.w, surface.h), color(surface.format));
		compositor.damage(compositor.box());
		result = QuickTimeModern::kResultDrew;
		return QuickTime::kNoErr;
	}

	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == QuickTimeModern::kVisualCharacteristic; }

private:
	QuickTimeModern::MediaHost *_host;
};

class FillComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	QuickTimeModern::MediaHandler *createHandler() override { return new FillHandler(); }
};

class MapResolver : public QuickTime::DataRefResolver {
public:
	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
		asked.push_back(ref.path);
		if (!files.contains(ref.path))
			return nullptr;

		const Bytes &bytes = files[ref.path];
		return new Common::MemoryReadStream(bytes.data(), bytes.size());
	}

	Common::HashMap<Common::String, Bytes> files;
	Common::Array<Common::String> asked;
};

/** A runtime of a release that finds the files of the movies by their names and plays the fake tracks. */
class World {
public:
	explicit World(QuickTime::Version version) : runtime(nullptr) {
		options.timeSource = &clock;
		options.dataRefs = &resolver;
		options.display = QuickTime::DisplayModel::forDepth(32);
		runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, options));

		QuickTime::ComponentInfo info;
		info.name = "Fake media handler";
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info,
			new QuickTimeModernMovieTest::FakeComponent(env), QuickTime::kRegisterOwned);
		info.name = "Fill media handler";
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'i', 'l', 'l')), info, new FillComponent(), QuickTime::kRegisterOwned);
	}

	~World() { delete runtime; }

	/** Open a movie of a file that the test made; the movie is active and has the engine of wired actions when it is asked for. */
	QuickTimeModern::ModernMovie *open(const Bytes &bytes, bool wired = false) {
		files.push_back(Common::SharedPtr<Bytes>(new Bytes(bytes)));
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(files.back()->data(), files.back()->size());
		QuickTimeModern::ModernMovie *opened = static_cast<QuickTimeModern::ModernMovie *>(runtime->openMovie(stream, DisposeAfterUse::YES));
		if (opened && wired)
			opened->enableWiredActions(true);

		return opened;
	}

	/** The handler of the first track of a movie, which is the track of movies. */
	static QuickTimeModern::MovieMediaHandler *handlerOf(QuickTimeModern::ModernMovie &movie) {
		QuickTimeModern::ModernTrack *track = movie.trackAt(0);
		return track && track->handler() && track->mediaType() == MKTAG('m', 'o', 'o', 'v') ? static_cast<QuickTimeModern::MovieMediaHandler *>(track->handler()) : nullptr;
	}

	/** Make the movie task as it does when it plays: active, and one task. */
	static void task(QuickTimeModern::ModernMovie &movie) {
		movie.setActive(true);
		movie.taskMovie(0);
	}

	QuickTimeModernMovieTest::ManualClock clock;
	QuickTimeModernMovieTest::Environment env;
	MapResolver resolver;
	QuickTime::Options options;
	QuickTimeModern::ModernRuntime *runtime;
	Common::Array<Common::SharedPtr<Bytes> > files;
};

} // End of namespace QuickTimeModernMovieMediaTest

#endif

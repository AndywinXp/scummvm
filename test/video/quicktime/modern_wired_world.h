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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_WIRED_WORLD_H
#define TEST_VIDEO_QUICKTIME_MODERN_WIRED_WORLD_H

// What the tests of the track and music actions share: a runtime with a movie of several tracks that
// has the engine of wired actions, and the lists of actions that run on a track of it.

#include "common/array.h"
#include "common/endian.h"
#include "common/memstream.h"

#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_wired_builder.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModernWiredWorld {

typedef QuickTimeModernWiredTest::Actions Actions;
typedef QuickTimeModernWiredTest::Atom Atom;
typedef QuickTimeModernWiredTest::Bytes Bytes;
typedef QuickTimeModernMovieTest::Tracks Tracks;

/** A runtime of a release with a manual clock, the fake handlers and the movies that it opened. */
class World {
public:
	explicit World(QuickTime::Version version, QuickTime::ResourcePack *resources = nullptr) : runtime(nullptr) {
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(32);
		options.resources = resources;
		runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, options));

		QuickTime::ComponentInfo info;
		info.name = "Fake media handler";
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info,
			new QuickTimeModernMovieTest::FakeComponent(env), QuickTime::kRegisterOwned);
	}

	~World() { delete runtime; }

	/** Open a movie of the tracks, with the engine of wired actions. */
	QuickTimeModern::ModernMovie *open(const Tracks &tracks, uint32 duration = 1200) {
		files.push_back(Common::SharedPtr<Bytes>(new Bytes(QuickTimeModernMovieTest::Rig::file(tracks, duration))));
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(files.back()->data(), files.back()->size());
		QuickTimeModern::ModernMovie *opened = static_cast<QuickTimeModern::ModernMovie *>(runtime->openMovie(stream, DisposeAfterUse::YES));
		if (opened)
			opened->enableWiredActions(true);

		return opened;
	}

	/** Open a movie of a file that the test made. */
	QuickTimeModern::ModernMovie *openFile(const Bytes &bytes) {
		files.push_back(Common::SharedPtr<Bytes>(new Bytes(bytes)));
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(files.back()->data(), files.back()->size());
		QuickTimeModern::ModernMovie *opened = static_cast<QuickTimeModern::ModernMovie *>(runtime->openMovie(stream, DisposeAfterUse::YES));
		if (opened)
			opened->enableWiredActions(true);

		return opened;
	}

	QuickTimeModernMovieTest::ManualClock clock;
	QuickTimeModernMovieTest::Environment env;
	QuickTime::Options options;
	QuickTimeModern::ModernRuntime *runtime;
	Common::Array<Common::SharedPtr<Bytes> > files;
};

/**
 * A track as QuickTimeTestAtoms::trak() makes it with the property atoms of its media after the tables, where the
 * media information keeps them ('code').
 */
inline Bytes trackWithProperties(const QuickTimeTestAtoms::TrackSpec &t, const Bytes &properties) {
	using namespace QuickTimeTestAtoms;
	Bytes body = tkhd(t);
	if (t.hasEdits)
		body = join(body, atom("edts", elst(t.edits)));

	Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
	Bytes minf = join(hdlr("dhlr", "alis", "Handler"), atom("dinf", dref), stbl(t), atom("code", properties));
	Bytes mdia = atom("mdia", join(mdhd(t), hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
	return atom("trak", join(body, mdia));
}

/** The action with a code that the handler of the code runs for a track. */
inline QuickTime::ComponentResult run(QuickTimeModern::ModernMovie &movie, uint trackIndex, int32 code, Actions &actions, Atom action) {
	QuickTimeModern::WiredEngine *engine = movie.wired();
	QuickTimeModern::WiredTarget target;
	target.track = movie.trackAt(trackIndex);
	QuickTimeModern::WiredContext context(*engine, nullptr, target);

	QuickTimeModern::WiredActionList list;
	list.container = &actions.container;
	QuickTimeModern::WiredActionHandler *handler = engine->findActionHandler(code);
	return handler ? handler->execute(context, code, list, action) : -9999;
}

/** Whether the engine finds the track that the event is for, which the targets of the engine do. */
inline bool resolvesTracks(QuickTimeModern::ModernMovie &movie) {
	Actions actions;
	QuickTimeModern::WiredTarget target;
	target.track = movie.trackAt(0);
	QuickTimeModern::WiredContext context(*movie.wired(), nullptr, target);
	QuickTimeModern::WiredActionList list;
	list.container = &actions.container;
	return context.resolveTrack(list, 0) == target.track && target.track != nullptr;
}

/** Whether the engine puts the movie back where its box was, which it does when the box of a movie may have changed. */
inline bool restoresBox(QuickTimeModern::ModernMovie &movie) {
	Actions actions;
	QuickTimeModern::WiredTarget target;
	target.track = movie.trackAt(0);
	QuickTimeModern::WiredContext context(*movie.wired(), nullptr, target);
	const Common::Rect original = movie.box();
	Common::Rect moved = original;
	moved.translate(7, 9);
	movie.setBox(moved);
	context.boxMayHaveChanged(original);
	const bool restored = movie.box().left == original.left && movie.box().top == original.top;
	movie.setBox(original);
	return restored;
}

} // End of namespace QuickTimeModernWiredWorld

#endif

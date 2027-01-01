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

#ifndef VIDEO_QUICKTIME_MODERN_RUNTIME_H
#define VIDEO_QUICKTIME_MODERN_RUNTIME_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/common/importer.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/capabilities.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernMovie;
class WiredHost;

/**
 * The runtime of QuickTime 3.0, 4.1.2 and 5.02: the one object that a host
 * creates to open and play movies.
 *
 * It owns the modern component manager with the components of the release
 * registered, the clocks, the time bases, the image compression manager, the
 * table of the streams of the movies that were opened and the movies
 * themselves. It borrows the clock and the data reference resolver of the
 * options. Nothing is global: several runtimes of different releases may live
 * side by side.
 *
 * The components that it registers when it is made, in this order: the
 * system clock {'clok', 'micr'} and the sound clock {'clok', 'soun'}; the data
 * handlers of the streams {'dhlr', 'strm'} and, for the references of the
 * options' resolver, {'dhlr', 'alis'}, {'dhlr', 'url '} and {'dhlr', 'rsrc'};
 * the media handlers of the table in media.h whose capability the release has;
 * and the image codecs {'imdc', fourcc} of the built-in profiles. Games
 * register theirs after, through components().
 *
 * openMovie(): a movie that cannot be built answers 0 and records the error; a
 * stream given with DisposeAfterUse::YES is deleted then too. The new movie is
 * inactive and at rate 0: start() or setActive() makes it run.
 */
class ModernRuntime : public QuickTime::Runtime {
public:
	ModernRuntime(QuickTime::Version version, const QuickTime::Options &options);
	~ModernRuntime() override;

	QuickTime::ComponentManager &components() override { return *_components; }
	QuickTime::Movie *openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) override;

	/**
	 * A movie of two forks: the header is the first 'moov' resource of the resource fork and the
	 * samples are read from the data fork as for any self contained movie. A fork without a
	 * 'moov' resource leaves the movie to the data fork. The resource fork is read and, when the
	 * flag says so, deleted before the call returns.
	 */
	QuickTime::Movie *openMovieFromForks(Common::SeekableReadStream *dataFork, Common::SeekableReadStream *resourceFork, DisposeAfterUse::Flag dispose) override;
	void closeMovie(QuickTime::Movie *movie) override;

	/**
	 * Open the movie that a data reference names for a track that plays it (the media of movies in a
	 * track): the resolver of the options opens the reference. The movie belongs to the caller: the
	 * runtime does not task it and does not delete it, closeChildMovie() does.
	 *
	 * @param error  Receives kNoErr or what made the movie fail to open.
	 * @return the movie, 0 when it could not be opened
	 */
	ModernMovie *openChildMovie(const QuickTime::DataRefEntry &reference, QuickTime::ComponentResult &error);
	void closeChildMovie(ModernMovie *movie);

	/**
	 * MoviesTask over every active movie, with the budget of the release or of
	 * the host.
	 *
	 * One reading of the clock is taken and the system clock is held at it
	 * unless the options say that frames may be late. The pending callbacks of
	 * the time bases run first, then the movies in the order that they were
	 * opened. A call starts one past the place where the last one ended, which
	 * is past the last movie after a full pass (the cursor of the original, kept
	 * in the runtime): the first call of the runtime starts at the second movie,
	 * and a call that stopped at its deadline leaves out the next movie. A budget
	 * of 0, which is the default of the modern releases, never stops early; the
	 * deadline is read on the clock of the options.
	 */
	void task() override;

	int32 getMoviesError() override;
	int32 getMoviesStickyError() override;
	void clearMoviesStickyError() override;

	// Services for the movies and the handlers

	const ModernCapabilities &capabilities() const { return _capabilities; }

	/** The clock of the options, or the system one when the host gave none. */
	QuickTime::Clock &timeSource() { return *_clock; }

	SystemClockComponent &systemClock() { return *_systemClock; }
	SoundClockComponent &soundClock() { return *_soundClock; }
	TimeBaseSet &timeBases() { return *_timeBases; }
	ImageCodecManager &icm() { return *_icm; }
	StreamTable &streams() { return _streams; }

	/**
	 * The importers of the files that are not QuickTime movies, which openMovie()
	 * asks in turn when the file cannot be read as a movie. The release registers
	 * its own when the runtime is made; a host may add more.
	 */
	QuickTime::ImporterRegistry &importers() { return _importers; }

	/**
	 * The longest MoviesTask spends, in ms: the option, or else the default of
	 * the release (0, no limit, for the modern releases).
	 */
	uint32 budgetMs() const;

	uint movieCount() const { return _movies.size(); }

	/**
	 * MoviesTask with one movie: the pending callbacks of the time bases run,
	 * then the movie is tasked if it is active. A host that drives its movies
	 * one by one calls this instead of task(); no movie at all is task().
	 */
	void taskMovie(QuickTime::Movie *movie) override;

	/**
	 * Record the error of a toolbox call (SetMoviesError): the first error since
	 * it was read is kept, and the first since the sticky error was cleared. The
	 * error procedure is called for every error, not only for the first.
	 */
	void setError(int32 error);

	/**
	 * The error that nobody has read yet, 0 for none: the toolbox looks at it
	 * without taking it.
	 */
	int32 pendingError() const { return _error; }

	typedef void (*ErrorProc)(int32 error, void *refCon);

	/** Set the procedure that is called with every error; 0 removes it. */
	void setErrorProc(ErrorProc proc, void *refCon);

	/**
	 * The movie at a place of the list, in the order in which they were opened.
	 */
	ModernMovie *movieAt(uint index) const { return index < _movies.size() ? _movies[index] : nullptr; }

	/**
	 * What the actions of the movies that leave the movie (opening a URL, a line of status or
	 * of debugging) are handed to. The host owns it and keeps it for as long as the runtime has movies
	 * that run wired actions; with none, those actions do nothing. A movie takes the host when its
	 * engine of wired actions is made.
	 */
	void setWiredHost(WiredHost *host) { _wiredHost = host; }
	WiredHost *wiredHost() const { return _wiredHost; }

private:
	void registerBuiltIns();

	/**
	 * Make the movie of a file that is not a QuickTime movie with the importer
	 * that knows its format.
	 *
	 * @return kNoErr, the error of the importer, or the error of a file that no
	 *         importer knows
	 */
	QuickTime::ComponentResult importMovie(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info);

	/**
	 * Make the movie of a parsed header over a stream that holds its samples. The stream is
	 * deleted, on every path, when the flag says so.
	 *
	 * A header that only names other movies (a reference movie or a shortcut) opens the place that
	 * it names and gives that movie; `depth` counts the references followed.
	 */
	QuickTime::Movie *buildMovie(const Common::SharedPtr<QuickTime::MovieInfo> &info, Common::SeekableReadStream *stream,
			DisposeAfterUse::Flag dispose, int depth, QuickTime::ComponentResult &error);

	/** Open what the places of a reference movie or a shortcut name, best first, until one opens. */
	QuickTime::Movie *openReferencedMovie(const QuickTime::MovieInfo &info, int depth, QuickTime::ComponentResult &error);

	/** Open the movie that a data reference names through the resolver of the options. */
	QuickTime::Movie *openDataReference(const QuickTime::DataRefEntry &reference, int depth, QuickTime::ComponentResult &error);

	QuickTime::Movie *openStream(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int depth, QuickTime::ComponentResult &error);

	Common::ScopedPtr<QuickTime::Clock> _ownClock;
	QuickTime::Clock *_clock;
	ModernCapabilities _capabilities;
	QuickTime::ImporterRegistry _importers;
	StreamTable _streams;
	Common::ScopedPtr<QuickTimeModern::ComponentManager> _components;
	SystemClockComponent *_systemClock;   // Owned by the component manager.
	SoundClockComponent *_soundClock;     // Owned by the component manager.
	Common::ScopedPtr<TimeBaseSet> _timeBases;
	Common::ScopedPtr<ImageCodecManager> _icm;
	Common::Array<ModernMovie *> _movies; // Owned.
	uint _taskCursor;
	int32 _error;
	int32 _stickyError;
	ErrorProc _errorProc;
	void *_errorRefCon;
	WiredHost *_wiredHost;
};

/**
 * What Runtime::create calls for the versions 300, 412 and 502.
 *
 * @return the runtime; 0 for a version that is not one of the three
 */
QuickTime::Runtime *createRuntime(QuickTime::Version version, const QuickTime::Options &options);

} // End of namespace QuickTimeModern

#endif

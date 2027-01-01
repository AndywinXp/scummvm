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

#ifndef VIDEO_QUICKTIME_LEGACY_RUNTIME_H
#define VIDEO_QUICKTIME_LEGACY_RUNTIME_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/common/importer.h"
#include "video/quicktime/legacy/data_handler.h"
#include "video/quicktime/legacy/data_reference.h"
#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/scheduler.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

class LegacyMovie;
class VrLegacyMovie;

/**
 * The runtime of QuickTime 1.1, 2.01 and 2.12. One object per host session.
 *
 * It owns the component manager of the release (with the built-in
 * decompressors registered through the hooks of the built-in set), the
 * scheduler, the math, the movies that are open and, when the host gave none,
 * the system clock. It borrows the clock and the data reference resolver of
 * the options.
 *
 * openMovie() parses the atoms (common/atoms), chooses the track of each kind,
 * builds the players (createMediaPlayer), assembles the movie (boxes, enabled
 * mask, active segment, restart) and registers it. A movie that cannot be
 * built answers 0 and records the error; a stream passed with
 * DisposeAfterUse::YES is deleted in that case too. The new movie is not
 * active: Movie::start() or setActive() makes it run.
 *
 * A movie of QuickTime VR that the release has a player for is a VrLegacyMovie:
 * a panorama is the picture of its view, and an object lies over the movie that
 * plays its frames. task() lets the player of every such movie that is active
 * act once.
 *
 * The components that the manager owns (the built-in decompressors are
 * registered with kRegisterOwned) are deleted when it is destroyed, after it
 * has closed their instances. The movies, whose players hold such instances,
 * are deleted before the manager is.
 */
class LegacyRuntime : public QuickTime::Runtime {
public:
	LegacyRuntime(QuickTime::Version version, const QuickTime::Options &options);
	~LegacyRuntime() override;

	// QuickTime::Runtime
	QuickTime::ComponentManager &components() override { return *_components; }
	QuickTime::Movie *openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) override;

	/** Take the movie out of the scheduler and delete it. */
	void closeMovie(QuickTime::Movie *movie) override;

	/** LegacyScheduler::task(). */
	void task() override;

	/** GetMoviesError: the last error, cleared by the call. */
	int32 getMoviesError() override;

	/** GetMoviesStickyError: the first error since the last clear. */
	int32 getMoviesStickyError() override;
	void clearMoviesStickyError() override;

	// Services for the movie layer
	QuickTime::Clock &timeSource() { return *_clock; }
	const FixMath &math() const { return _math; }
	LegacyScheduler &scheduler() { return _scheduler; }

	/**
	 * The data handler: the readers of the files that the movies read their
	 * data from.
	 */
	DataHandlerPool &dataHandlers() { return *_dataHandlers; }
	uint movieCount() const { return _movies.size(); }

	/** The movie of the runtime that a pointer stands for, or 0 when the runtime holds no such movie. */
	LegacyMovie *findMovie(const QuickTime::Movie *movie) const;

	/**
	 * The importers of the files that are not QuickTime movies, which openMovie()
	 * asks in turn when the file cannot be read as a movie. The release registers
	 * its own when the runtime is made; a host may add more.
	 */
	QuickTime::ImporterRegistry &importers() { return _importers; }

	/**
	 * Remember the error of a movie call; the first one since the last clear
	 * is kept as the sticky one.
	 */
	void setError(int32 error);

private:
	/**
	 * Register the set of the release (component/builtin.h), each kind through
	 * the hook that its owner supplies.
	 */
	void registerBuiltIns();

	/**
	 * Make the movie of a file that is not a QuickTime movie with the importer
	 * that knows its format.
	 *
	 * @return kNoErr, the error of the importer, or the error of a file that no
	 *         importer knows
	 */
	QuickTime::ComponentResult importMovie(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info);

	struct ExternalStream {
		Common::String name;
		Common::SeekableReadStream *stream;
		ExternalStream() : stream(nullptr) {}
	};

	bool openExternalFiles(const QuickTime::MovieInfo &info, const QuickTime::TrackSelection &selection, Common::Array<ExternalStream> &files);

	/**
	 * Open the file that a data reference points to: the resolver of the host first, then the
	 * default one.
	 *
	 * @return the stream, 0 when the file is not found
	 */
	Common::SeekableReadStream *openDataReference(const QuickTime::DataRefEntry &entry);

	QuickTime::ImporterRegistry _importers;
	Common::ScopedPtr<QuickTime::Clock> _ownClock; // The system clock, when the options hold none.
	QuickTime::Clock *_clock;
	FixMath _math;
	Common::ScopedPtr<DataHandlerPool> _dataHandlers;
	FileDataRefResolver _defaultReferences;
	Common::ScopedPtr<QuickTime::ComponentManager> _components; // The legacy flavour (component/legacy_manager.h).
	LegacyScheduler _scheduler;
	Common::Array<LegacyMovie *> _movies;                       // Owned.
	Common::Array<VrLegacyMovie *> _vrMovies;                   // Owned: the movies of QuickTime VR, which lie over the ones above.
	int32 _error;
	int32 _stickyError;
};

/** What Runtime::create calls for the versions 110, 201 and 212. */
QuickTime::Runtime *createRuntime(QuickTime::Version version, const QuickTime::Options &options);

} // End of namespace QuickTimeLegacy

#endif

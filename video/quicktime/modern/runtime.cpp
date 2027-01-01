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

#include "video/quicktime/modern/runtime.h"

#include "common/memstream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/resource_fork.h"
#include "video/quicktime/modern/avi_import.h"
#include "video/quicktime/modern/codec_transcode.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/controller_component.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/mpeg_import.h"
#include "video/quicktime/modern/reference_movie.h"
#include "video/quicktime/modern/sound.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// How many references may lead from one file to the next
const int kMaxReferenceDepth = 8;

class HostClock : public QuickTime::Clock {
public:
	uint32 millis() override {
		return g_system->getMillis();
	}
};

} // End of anonymous namespace

ModernRuntime::ModernRuntime(Version version, const Options &options) : Runtime(version, options), _clock(options.timeSource),
		_capabilities(ModernCapabilities::forVersion(version)), _components(new QuickTimeModern::ComponentManager(_version)), _systemClock(nullptr),
		_soundClock(nullptr), _taskCursor(0), _error(0), _stickyError(0), _errorProc(nullptr), _errorRefCon(nullptr), _wiredHost(nullptr) {
	if (!_clock) {
		_ownClock.reset(new HostClock());
		_clock = _ownClock.get();
	}

	registerBuiltIns();
	_timeBases.reset(new TimeBaseSet(*_components, _version));
	_icm.reset(new ImageCodecManager(*_components, _version, _capabilities));
}

ModernRuntime::~ModernRuntime() {
	// The movies close their handlers through the manager, so they go first
	for (uint i = 0; i < _movies.size(); i++)
		delete _movies[i];
}

void ModernRuntime::registerBuiltIns() {
	const RuntimeClocks clocks = registerClocks(*_components, *_clock);
	_systemClock = clocks.systemClock;
	_soundClock = clocks.soundClock;

	registerDataHandlers(*_components, _streams, _options.dataRefs);

	MediaServices services;
	services.version = _version;
	services.capabilities = &_capabilities;
	services.soundClock = _soundClock;
	services.version = version();
	services.midi = _options.midi;
	services.midiName = _options.midiName;
	services.mixer = _options.mixer;
	services.moviePath = _options.moviePath;
	services.resources = _options.resources;
	registerMediaHandlers(*_components, services);

	registerStandardController(*_components, *this);

	registerModernCodecs(*_components, _version, _capabilities);
	registerModernTranscoders(*_components, _version);
	registerEffectCodecs(*_components, _version);

	if (_capabilities.has(kCapAviImport))
		_importers.add(createAviImporter(_version));

	if (_capabilities.has(kCapMpegMedia))
		_importers.add(createMpegImporter(_version));
}

QuickTime::Movie *ModernRuntime::openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) {
	if (!stream) {
		setError(kInvalidMovie);
		return nullptr;
	}

	ComponentResult error = kNoErr;
	QuickTime::Movie *movie = openStream(stream, dispose, 0, error);
	if (!movie)
		setError(error);

	return movie;
}

QuickTime::Movie *ModernRuntime::openMovieFromForks(Common::SeekableReadStream *dataFork, Common::SeekableReadStream *resourceFork, DisposeAfterUse::Flag dispose) {
	if (!dataFork) {
		if (resourceFork && dispose == DisposeAfterUse::YES)
			delete resourceFork;

		setError(kInvalidMovie);
		return nullptr;
	}

	Common::Array<byte> header;
	const bool hasResource = resourceFork && readMovieResource(*resourceFork, header);
	if (resourceFork && dispose == DisposeAfterUse::YES)
		delete resourceFork;

	if (!hasResource)
		return openMovie(dataFork, dispose);

	// The resource holds a whole 'moov' atom, which is read as the atom of a file is
	Common::MemoryReadStream headerStream(header.data(), header.size());
	Common::SharedPtr<MovieInfo> info(new MovieInfo());
	ComponentResult error = kNoErr;
	QuickTime::Movie *movie = nullptr;
	if (header.size() < 8 || !QuickTime::parseMovieOrReference(&headerStream, version(), *info)) {
		error = kBadPublicMovieAtom;
		if (dispose == DisposeAfterUse::YES)
			delete dataFork;
	} else {
		movie = buildMovie(info, dataFork, dispose, 0, error);
	}

	if (!movie)
		setError(error);

	return movie;
}

QuickTime::Movie *ModernRuntime::openStream(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int depth, ComponentResult &error) {
	error = kNoErr;

	Common::SharedPtr<MovieInfo> info(new MovieInfo());
	if (stream->size() < 8 || !QuickTime::parseMovieOrReference(stream, version(), *info)) {
		info.reset(new MovieInfo());
		error = importMovie(stream, *info);
		if (error != kNoErr) {
			if (dispose == DisposeAfterUse::YES)
				delete stream;

			return nullptr;
		}
	}

	return buildMovie(info, stream, dispose, depth, error);
}

QuickTime::Movie *ModernRuntime::buildMovie(const Common::SharedPtr<MovieInfo> &info, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose,
		int depth, ComponentResult &error) {
	error = kNoErr;

	// The file only says where the movie is: the movie that it names takes its place and the file is
	// not read again
	if (info->isReference()) {
		QuickTime::Movie *referenced = openReferencedMovie(*info, depth, error);
		if (dispose == DisposeAfterUse::YES)
			delete stream;

		return referenced;
	}

	// From here the table owns the stream and deletes it with the movie when the flag says so
	const uint32 streamId = _streams.add(stream, dispose);
	ModernMovie *movie = new ModernMovie(*this, info, StreamTable::referenceTo(streamId), streamId);
	error = movie->assemble();
	if (error != kNoErr) {
		delete movie;
		return nullptr;
	}

	_movies.push_back(movie);
	return movie;
}

QuickTime::Movie *ModernRuntime::openReferencedMovie(const MovieInfo &info, int depth, ComponentResult &error) {
	error = kNoErr;

	if (info.hasShortcut)
		return openDataReference(info.shortcut, depth, error);

	ReferenceChooser chooser(info, version(), _options.reference, *_components);
	ComponentResult lastError = kNoErr;

	for (;;) {
		const DataRefEntry *target = nullptr;
		const ReferenceChooser::Choice choice = chooser.next(target);

		if (choice == ReferenceChooser::kSelfReference) {
			error = kBadPublicMovieAtom;
			return nullptr;
		}

		if (choice == ReferenceChooser::kNoChoice) {
			// 5.02 leaves the movie without a header when nothing was tried; the older releases say that no place could be found
			error = lastError != kNoErr ? lastError : (version() >= kVersion5_02 ? kBadPublicMovieAtom : kCouldNotResolveDataRef);
			return nullptr;
		}

		QuickTime::Movie *movie = openDataReference(*target, depth, error);
		if (movie)
			return movie;

		lastError = error;
	}
}

QuickTime::Movie *ModernRuntime::openDataReference(const DataRefEntry &entry, int depth, ComponentResult &error) {
	error = kNoErr;

	// A reference that leads back to a movie that was opened on the way would go on for ever
	if (depth >= kMaxReferenceDepth || !_options.dataRefs) {
		error = kCouldNotResolveDataRef;
		return nullptr;
	}

	DataRef reference;
	reference.type = entry.type;
	reference.path = dataRefPath(entry);

	Common::SeekableReadStream *stream = _options.dataRefs->open(reference);
	if (!stream) {
		error = kCouldNotResolveDataRef;
		return nullptr;
	}

	return openStream(stream, DisposeAfterUse::YES, depth + 1, error);
}

ComponentResult ModernRuntime::importMovie(Common::SeekableReadStream *stream, MovieInfo &info) {
	QuickTime::MovieImporter *importer = _importers.find(stream);
	if (!importer)
		return stream->size() < 8 ? kInvalidMovie : kNoMovieFound;

	return importer->import(stream, info);
}

void ModernRuntime::closeMovie(QuickTime::Movie *movie) {
	for (uint i = 0; i < _movies.size(); i++) {
		if (_movies[i] != movie)
			continue;

		_movies.remove_at(i);
		delete static_cast<ModernMovie *>(movie);
		return;
	}

	warning("QuickTimeModern: closeMovie of a movie this runtime does not hold");
}

ModernMovie *ModernRuntime::openChildMovie(const DataRefEntry &reference, ComponentResult &error) {
	QuickTime::Movie *movie = openDataReference(reference, 0, error);
	if (!movie)
		return nullptr;

	// The track that plays the movie tasks it: the list that task() walks does not hold it
	ModernMovie *child = static_cast<ModernMovie *>(movie);
	for (uint i = _movies.size(); i > 0; i--) {
		if (_movies[i - 1] == child) {
			_movies.remove_at(i - 1);
			break;
		}
	}

	return child;
}

void ModernRuntime::closeChildMovie(ModernMovie *movie) {
	delete movie;
}

void ModernRuntime::task() {
	// Every reader of the call sees the same instant, unless the host wants the frames that are
	// late
	const bool held = !_options.dropLateFrames;
	if (held)
		_systemClock->hold(_clock->millis());

	_timeBases->poll();

	const uint32 budget = budgetMs();
	const uint32 start = _clock->millis();

	// A pass starts one past where the one before stopped, which is past the last movie after a
	// full pass: the first call of the runtime starts at the second movie, and one that stopped at
	// its deadline skips a movie
	uint index = _taskCursor + 1;
	if (_movies.size() < index) {
		_taskCursor = 0;
		index = 0;
	}

	while (index < _movies.size()) {
		ModernMovie *movie = _movies[index++];
		if (!movie->isActive())
			continue;

		movie->taskMovie(0);

		if (budget && (uint32)(_clock->millis() - start) >= budget)
			break;
	}

	_taskCursor = index;

	if (held)
		_systemClock->release();
}

void ModernRuntime::taskMovie(QuickTime::Movie *movie) {
	if (!movie) {
		task();
		return;
	}

	const bool held = !_options.dropLateFrames;
	if (held)
		_systemClock->hold(_clock->millis());

	_timeBases->poll();

	ModernMovie *modernMovie = static_cast<ModernMovie *>(movie);
	if (modernMovie->isActive())
		modernMovie->taskMovie(0);

	if (held)
		_systemClock->release();
}

int32 ModernRuntime::getMoviesError() {
	const int32 error = _error;
	_error = 0;
	return error;
}

int32 ModernRuntime::getMoviesStickyError() {
	return _stickyError;
}

void ModernRuntime::clearMoviesStickyError() {
	_stickyError = 0;
}

uint32 ModernRuntime::budgetMs() const {
	return _options.taskBudgetMs ? _options.taskBudgetMs : (_version == kVersion1_1 ? 50 : (_version < kVersion3_0 ? 35 : 0));
}

void ModernRuntime::setError(int32 error) {
	if (error == kNoErr)
		return;

	if (_error == 0)
		_error = error;

	if (_stickyError == 0)
		_stickyError = error;

	if (_errorProc)
		_errorProc(error, _errorRefCon);
}

void ModernRuntime::setErrorProc(ErrorProc proc, void *refCon) {
	_errorProc = proc;
	_errorRefCon = refCon;
}

QuickTime::Runtime *createRuntime(Version version, const Options &options) {
	if (version != kVersion3_0 && version != kVersion4_12 && version != kVersion5_02) {
		warning("QuickTimeModern: no modern runtime for version %d", (int)version);
		return nullptr;
	}

	return new ModernRuntime(version, options);
}

} // End of namespace QuickTimeModern

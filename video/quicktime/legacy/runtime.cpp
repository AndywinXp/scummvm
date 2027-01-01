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

#include "video/quicktime/legacy/runtime.h"

#include "common/endian.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component/builtin.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/legacy/avi_import.h"
#include "video/quicktime/legacy/controller_component.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/movie_file.h"
#include "video/quicktime/legacy/sound.h"
#include "video/quicktime/legacy/video.h"
#include "video/quicktime/legacy/vr_movie.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeLegacy {

namespace {

class SystemClock : public QuickTime::Clock {
public:
	uint32 millis() override {
		return g_system->getMillis();
	}
};

QuickTime::CodecFactory codecFactoryOf(QuickTime::OSType format) {
	switch (format) {
	case MKTAG('c', 'v', 'i', 'd'):
		return QuickTime::createCinepakCodec;
	case MKTAG('r', 'p', 'z', 'a'):
		return QuickTime::createRpzaCodec;
	case MKTAG('r', 'l', 'e', ' '):
		return QuickTime::createRleCodec;
	case MKTAG('s', 'm', 'c', ' '):
		return QuickTime::createSmcCodec;
	case MKTAG('r', 'a', 'w', ' '):
		return QuickTime::createRawCodec;
	default:
		return nullptr;
	}
}

// The hook of the decompressor rows of the built-in set: the component is a codec adapter that the
// manager owns.
QuickTime::ComponentID registerCodec(QuickTime::ComponentManager &manager, const QuickTime::BuiltinComponent &component, void *context) {
	const LegacyRuntime *runtime = static_cast<const LegacyRuntime *>(context);

	// Photo-JPEG and the two Indeo modules have components of their own
	QuickTime::Component *own = QuickTime::createIndeoJpegComponent(component.description.subType, runtime->version());
	if (own) {
		QuickTime::ComponentID ownId = QuickTime::registerBuiltinComponent(manager, component, own, QuickTime::kRegisterOwned);
		if (!ownId)
			delete own;

		return ownId;
	}

	const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(component.description.subType);
	QuickTime::CodecFactory factory = codecFactoryOf(component.description.subType);
	if (!profile || !factory)
		return 0;

	QuickTime::CodecAdapter *adapter = new QuickTime::CodecAdapter(*profile, factory, runtime->version());
	QuickTime::ComponentID id = QuickTime::registerBuiltinComponent(manager, component, adapter, QuickTime::kRegisterOwned);
	if (!id)
		delete adapter;

	return id;
}

// The hook of the movie controller row of the built-in set: the component opens controllers for the
// movies of the runtime.
QuickTime::ComponentID registerController(QuickTime::ComponentManager &manager, const QuickTime::BuiltinComponent &component, void *context) {
	ControllerProxy *proxy = new ControllerProxy(*static_cast<LegacyRuntime *>(context));
	QuickTime::ComponentID id = QuickTime::registerBuiltinComponent(manager, component, proxy, QuickTime::kRegisterOwned);
	if (!id)
		delete proxy;

	return id;
}

bool hasTracks(const QuickTime::TrackSelection &selection) {
	return selection.video >= 0 || selection.text >= 0 || selection.mpeg >= 0 || selection.music >= 0 || selection.sprite >= 0 || !selection.sound.empty();
}

// What the loader of the original does for one kind of track: the first player that the factory
// builds.
const QuickTime::MediaKind kBuildOrder[] = {
	QuickTime::kMediaVideo, QuickTime::kMediaSound, QuickTime::kMediaText, QuickTime::kMediaMpeg, QuickTime::kMediaMusic, QuickTime::kMediaSprite
};

} // End of anonymous namespace

LegacyRuntime::LegacyRuntime(QuickTime::Version version, const QuickTime::Options &options) : QuickTime::Runtime(version, options), _clock(options.timeSource),
		_math(_version), _components(new ComponentManager(_version)), _scheduler(*this), _error(0), _stickyError(0) {
	if (!_clock) {
		_ownClock.reset(new SystemClock());
		_clock = _ownClock.get();
	}
	_dataHandlers.reset(new DataHandlerPool(_version, *_clock, DataHandlerSettings()));
	registerBuiltIns();
}

LegacyRuntime::~LegacyRuntime() {
	// The players lie over the movies that play their frames
	for (uint i = 0; i < _vrMovies.size(); i++)
		delete _vrMovies[i];

	for (uint i = 0; i < _movies.size(); i++)
		delete _movies[i];
}

void LegacyRuntime::registerBuiltIns() {
	QuickTime::BuiltinHooks hooks;
	hooks.context = this;

	// Only the decompressors and the controller have a hook; the rows of the other kinds stay unregistered
	const QuickTime::BuiltinKind decompressors[] = {
		QuickTime::kBuiltinRle, QuickTime::kBuiltinSmc, QuickTime::kBuiltinRaw, QuickTime::kBuiltinCinepak, QuickTime::kBuiltinRpza,
		QuickTime::kBuiltinJpeg, QuickTime::kBuiltinIndeo3, QuickTime::kBuiltinIndeoYvu9
	};
	for (uint i = 0; i < ARRAYSIZE(decompressors); i++)
		hooks.hooks[decompressors[i]] = registerCodec;

	hooks.hooks[QuickTime::kBuiltinMovieController] = registerController;

	QuickTime::registerBuiltinComponents(*_components, version(), hooks);

	_importers.add(createAviImporter(version()));
}

LegacyMovie *LegacyRuntime::findMovie(const QuickTime::Movie *movie) const {
	for (uint i = 0; i < _movies.size(); i++) {
		if (_movies[i] == movie)
			return _movies[i];
	}

	return nullptr;
}

QuickTime::Movie *LegacyRuntime::openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) {
	if (!stream) {
		setError(kInvalidMovie);
		return nullptr;
	}

	Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
	const bool structureAccepted = stream->size() >= 8 && movieFileIsAccepted(stream, version());
	if (!structureAccepted || !QuickTime::parse(stream, version(), *info)) {
		// not a QuickTime movie: a file of a format that the release imports is made into one
		info.reset(new QuickTime::MovieInfo());
		const QuickTime::ComponentResult error = importMovie(stream, *info);
		if (error != QuickTime::kNoErr) {
			setError(error == kNoMovieInDataFork ? movieFileError(stream, version(), structureAccepted) : error);
			if (dispose == DisposeAfterUse::YES)
				delete stream;
			return nullptr;
		}
	}

	// A movie of QuickTime VR is played by its player. The tracks of a panorama hold the tiles of
	// its image, which the player decodes, so the panorama has no movie of its own to play; the
	// frames of an object are played by the movie that is made below
	const QuickTimeVr::PlayerKind vrKind = QuickTimeVr::choosePlayerKind(version(), *info);
	if (vrKind == QuickTimeVr::kPlayerLegacyPanorama) {
		VrLegacyMovie *panorama = VrLegacyMovie::openPanorama(*this, stream, dispose, info);
		if (panorama) {
			_vrMovies.push_back(panorama);
			return panorama;
		}
	}

	QuickTime::SelectionHints hints;
	hints.displayBits = options().display.depth;
	QuickTime::TrackSelection selection;
	QuickTime::selectTracks(*info, version(), hints, selection);

	// The original leaves out a track whose data lies in another file. When every track that is
	// chosen with such tracks allowed can have its file opened, those tracks are played
	QuickTime::SelectionHints withExternal = hints;
	withExternal.allowExternalData = true;
	QuickTime::TrackSelection extended;
	QuickTime::selectTracks(*info, version(), withExternal, extended);
	Common::Array<ExternalStream> files;
	if (openExternalFiles(*info, extended, files))
		selection = extended;

	// From here the movie owns the stream; deleting it on a failure disposes of the stream as the
	// flag says
	LegacyMovie *movie = new LegacyMovie(*this, stream, dispose, info);
	uint built = 0;
	for (uint i = 0; i < files.size(); i++) {
		if (files[i].stream)
			movie->addExternalFile(files[i].name, files[i].stream);
	}

	for (uint k = 0; k < ARRAYSIZE(kBuildOrder); k++) {
		Common::Array<uint> chosen;
		switch (kBuildOrder[k]) {
		case QuickTime::kMediaVideo:
			if (selection.video >= 0)
				chosen.push_back(selection.video);
			break;
		case QuickTime::kMediaSound:
			chosen = selection.sound;
			break;
		case QuickTime::kMediaText:
			if (selection.text >= 0)
				chosen.push_back(selection.text);
			break;
		case QuickTime::kMediaMpeg:
			if (selection.mpeg >= 0)
				chosen.push_back(selection.mpeg);
			break;
		case QuickTime::kMediaMusic:
			if (selection.music >= 0)
				chosen.push_back(selection.music);
			break;
		default:
			if (selection.sprite >= 0)
				chosen.push_back(selection.sprite);
			break;
		}

		for (uint c = 0; c < chosen.size(); c++) {
			const QuickTime::TrackInfo &trackInfo = info->tracks[chosen[c]];
			PlayerKind kind = playerKindOf(trackInfo.media.kind, version());
			MediaPlayer *player = kind == kPlayerKindCount ? nullptr : createMediaPlayer(kind, *movie, *info, trackInfo);
			if (!player)
				continue;

			// A sound or music track starts enabled whatever its header says; 1.1 knows no disabled
			// track
			const bool enabled = kind == kPlayerSound || kind == kPlayerMusic || version() < QuickTime::kVersion2_01 || trackInfo.enabled();
			LegacyTrack *track = new LegacyTrack(*movie, player, trackInfo.id, enabled, trackInfo.layer, trackInfo.matrix);
			track->setSize(trackInfo.width, trackInfo.height);
			track->setInfo(&trackInfo);
			if (kind == kPlayerVideo)
				track->setVideo(static_cast<VideoMedia *>(player));
			else if (kind == kPlayerSound)
				track->setSound(static_cast<SoundMedia *>(player));

			movie->addTrack(track);
			built++;
		}
	}

	if (built == 0) {
		// A movie whose tracks all keep their data in other files is told apart from one with no
		// track that can be played
		QuickTime::SelectionHints external = hints;
		external.allowExternalData = true;
		QuickTime::TrackSelection all;
		QuickTime::selectTracks(*info, version(), external, all);

		setError(hasTracks(all) && !hasTracks(selection) ? kInvalidDataRef : kInvalidMovie);
		delete movie;
		return nullptr;
	}

	movie->finishAssembly(info->currentTime);
	_movies.push_back(movie);

	// The player of an object, or of the navigation controller, lies over the movie that plays the
	// frames
	if (vrKind == QuickTimeVr::kPlayerLegacyObject || vrKind == QuickTimeVr::kPlayerNavigation) {
		VrLegacyMovie *object = VrLegacyMovie::openObject(*this, *movie, info, vrKind);
		if (object) {
			_vrMovies.push_back(object);
			return object;
		}
	}

	return movie;
}

Common::SeekableReadStream *LegacyRuntime::openDataReference(const QuickTime::DataRefEntry &entry) {
	QuickTime::DataRef reference;
	reference.type = entry.type;
	reference.path = QuickTime::dataRefPath(entry);

	Common::SeekableReadStream *stream = options().dataRefs ? options().dataRefs->open(reference) : nullptr;
	return stream ? stream : _defaultReferences.open(reference);
}

// The files of the tracks of a selection whose data is not in the movie: one stream for each name.
// Nothing is kept when a file cannot be opened or when no track of the selection needs one.
bool LegacyRuntime::openExternalFiles(const QuickTime::MovieInfo &info, const QuickTime::TrackSelection &selection, Common::Array<ExternalStream> &files) {
	Common::Array<uint> chosen;
	if (selection.video >= 0)
		chosen.push_back(selection.video);
	if (selection.text >= 0)
		chosen.push_back(selection.text);
	if (selection.mpeg >= 0)
		chosen.push_back(selection.mpeg);
	if (selection.music >= 0)
		chosen.push_back(selection.music);
	if (selection.sprite >= 0)
		chosen.push_back(selection.sprite);
	for (uint i = 0; i < selection.sound.size(); i++)
		chosen.push_back(selection.sound[i]);

	bool complete = true;
	for (uint i = 0; i < chosen.size() && complete; i++) {
		const QuickTime::MediaInfo &media = info.tracks[chosen[i]].media;
		if (media.dataRefs.empty())
			continue;

		uint index = 1;
		if (!media.samples.descriptions.empty()) {
			const uint named = media.samples.descriptions[0].dataRefIndex;
			if (named >= 1 && named <= media.dataRefs.size())
				index = named;
		}

		const QuickTime::DataRefEntry &entry = media.dataRefs[index - 1];
		if (entry.selfContained())
			continue;

		ExternalStream file;
		file.name = QuickTime::dataRefPath(entry);
		bool known = false;
		for (uint k = 0; k < files.size(); k++)
			known = known || files[k].name == file.name;

		if (known)
			continue;

		file.stream = openDataReference(entry);
		if (!file.stream)
			complete = false;

		files.push_back(file);
	}

	if (!complete || files.empty()) {
		for (uint i = 0; i < files.size(); i++)
			delete files[i].stream;

		files.clear();
		return false;
	}

	return true;
}

QuickTime::ComponentResult LegacyRuntime::importMovie(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info) {
	QuickTime::MovieImporter *importer = _importers.find(stream);
	if (!importer)
		return stream->size() < 8 ? kInvalidMovie : kNoMovieInDataFork;

	return importer->import(stream, info);
}

void LegacyRuntime::closeMovie(QuickTime::Movie *movie) {
	// The movie of QuickTime VR goes first, and the movie that played its frames with it
	for (uint i = 0; i < _vrMovies.size(); i++) {
		if (_vrMovies[i] != movie)
			continue;

		VrLegacyMovie *vr = _vrMovies[i];
		LegacyMovie *frames = vr->frames();
		_vrMovies.remove_at(i);
		delete vr;

		if (frames)
			closeMovie(frames);

		return;
	}

	for (uint i = 0; i < _movies.size(); i++) {
		if (_movies[i] == movie) {
			_scheduler.remove(_movies[i]);
			delete _movies[i];
			_movies.remove_at(i);
			return;
		}
	}
	warning("QuickTime: closeMovie of a movie this runtime does not hold");
}

void LegacyRuntime::task() {
	_scheduler.task();

	for (uint i = 0; i < _vrMovies.size(); i++)
		_vrMovies[i]->task();
}

int32 LegacyRuntime::getMoviesError() {
	int32 error = _error;
	_error = 0;
	return error;
}

int32 LegacyRuntime::getMoviesStickyError() {
	return _stickyError;
}

void LegacyRuntime::clearMoviesStickyError() {
	_stickyError = 0;
}

void LegacyRuntime::setError(int32 error) {
	_error = error;
	if (error != 0 && _stickyError == 0)
		_stickyError = error;
}

QuickTime::Runtime *createRuntime(QuickTime::Version version, const QuickTime::Options &options) {
	return new LegacyRuntime(version, options);
}

} // End of namespace QuickTimeLegacy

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

#include "video/quicktime/api.h"

#include "common/endian.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/legacy/controller.h"
#include "video/quicktime/legacy/controller_actions.h"
#include "video/quicktime/legacy/controller_component.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/controller_actions.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/music_tune.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/vr/player.h"

namespace QuickTime {

// What mcSetActionFilter installed for a controller: the library's filter gets this as its refCon
struct McFilterBinding {
	ComponentInstance *mc;
	Api::McActionFilterProc action;
	Api::McActionFilterWithRefConProc withRefCon;
	void *refCon;

	McFilterBinding() : mc(nullptr), action(nullptr), withRefCon(nullptr), refCon(nullptr) {}
};

namespace {

// The selectors of the standard movie controller of QuickTime 3 and later (kMC...Select of Movies.h); the controller answers the
// movie of its selector 4 through the parameter
enum ControllerSelect {
	kMCSetMovieSelect = 2,
	kMCGetMovieSelect = 4,
	kMCRemoveAllMoviesSelect = 6,
	kMCIsPlayerEventSelect = 7,
	kMCSetActionFilterSelect = 8,
	kMCDoActionSelect = 9,
	kMCSetVisibleSelect = 14,
	kMCGetVisibleSelect = 15,
	kMCMovieChangedSelect = 20,
	kMCGetCurrentTimeSelect = 22,
	kMCActivateSelect = 25,
	kMCIdleSelect = 26,
	kMCKeySelect = 27,
	kMCClickSelect = 28,
	kMCGetControllerInfoSelect = 37,
	kMCSetActionFilterWithRefConSelect = 45,
	kMCPtInControllerSelect = 46
};

// A controller without a movie answers a bad instance to the calls for its movie: this tells it from an instance that is not open
bool isOpen(Runtime &runtime, ComponentInstance *mc) {
	return runtime.components().canDo(mc, kMCDoActionSelect) != kBadComponentInstance;
}

const Matrix kIdentityMatrix = {{{0x10000, 0, 0}, {0, 0x10000, 0}, {0, 0, 0x40000000}}};

void setMoviesError(Runtime &runtime, int32 error) {
	if (error == kNoErr)
		return;

	if (isLegacy(runtime.version()))
		static_cast<QuickTimeLegacy::LegacyRuntime &>(runtime).setError(error);
	else
		static_cast<QuickTimeModern::ModernRuntime &>(runtime).setError(error);
}

// A call on a movie that is not there: the releases from 3.0 record an invalid movie
bool noMovie(Runtime &runtime, const Movie *movie) {
	if (movie)
		return false;

	if (!isLegacy(runtime.version()))
		setMoviesError(runtime, QuickTimeModern::kInvalidMovie);

	return true;
}

// The releases before 3.0 record the error of every user data call, a success too, as the last error
ComponentResult userDataError(Runtime &runtime, ComponentResult error) {
	if (isLegacy(runtime.version()))
		static_cast<QuickTimeLegacy::LegacyRuntime &>(runtime).setError(error);
	else
		setMoviesError(runtime, error);

	return error;
}

// A user data that is not there: the error of a handle that is not one, which 1.1 has under another number
ComponentResult missingUserDataError(const Runtime &runtime) {
	const ComponentResult invalidHandle = -2154;
	const ComponentResult invalidHandle11 = -2060;
	if (runtime.version() == kVersion1_1)
		return invalidHandle11;

	return isLegacy(runtime.version()) ? invalidHandle : (ComponentResult)kUserDataItemNotFound;
}

// CountUserDataType and GetNextUserDataType on a user data that is not there: a parameter error from 3.0, the invalid
// handle error in 2.12, nothing before
void userDataHandleError(Runtime &runtime) {
	if (!isLegacy(runtime.version()))
		setMoviesError(runtime, kUserDataParamErr);
	else if (runtime.version() >= kVersion2_12)
		userDataError(runtime, missingUserDataError(runtime));
}

QuickTimeModern::TimeRecord toModernTime(const TimeRecord &time) {
	return QuickTimeModern::TimeRecord(time.value, time.scale, time.base);
}

void fromModernTime(const QuickTimeModern::TimeRecord &time, TimeRecord *record) {
	record->value = time.value;
	record->scale = time.scale;
	record->base = time.base;
}

// The movie of a modern release is always a ModernMovie
QuickTimeModern::ModernMovie &modernMovie(Movie *movie) {
	return *static_cast<QuickTimeModern::ModernMovie *>(movie);
}

bool runModernFilter(QuickTimeModern::StandardController &controller, int16 &action, void *params, void *refCon) {
	McFilterBinding *binding = static_cast<McFilterBinding *>(refCon);
	if (binding->action)
		return binding->action(binding->mc, &action, params);

	return binding->withRefCon(binding->mc, action, params, binding->refCon);
}

bool runLegacyFilter(QuickTimeLegacy::StandardController &controller, int16 action, void *params, void *refCon) {
	McFilterBinding *binding = static_cast<McFilterBinding *>(refCon);
	return binding->withRefCon(binding->mc, action, params, binding->refCon);
}

const int32 kMemFullErr = -108;
const OSType kPlay = MKTAG('p', 'l', 'a', 'y');
const OSType kModernStandard = MKTAG(0, 's', 't', 'd');
const OSType kControllerType = MKTAG('c', 't', 'y', 'p');
const OSType kNavigation = MKTAG('N', 'A', 'V', 'G');

// A flag of NewMovieController that the releases from 3.0 take and the header does not name: the controller is made
// not to invalidate (the flag 0x10 of its own flags)
const int32 kNewControllerDontInvalidate = 0x20;
const uint32 kControllerDontInvalidate = 0x10;
const uint32 kControllerSuppressMovieFrame = 0x01;

// Makes a controller of the releases from 3.0 take a movie and the settings of the flags of NewMovieController; what the
// call answers is the error of putting the movie in
int16 setUpModernController(Api &api, ComponentInstance *mc, Movie *movie, int32 flags) {
	const int16 error = (int16)api.mcSetMovie(mc, movie);
	if (error != kNoErr)
		return error;

	// The library keeps the settings with the movie, so they are made after it is in
	uint32 controllerFlags = 0;
	if (flags & kNewControllerDontInvalidate) {
		api.mcDoAction(mc, Api::kMcActionGetFlags, &controllerFlags);
		api.mcDoAction(mc, Api::kMcActionSetFlags, (void *)(intptr)(controllerFlags | kControllerDontInvalidate));
	}

	api.mcDoAction(mc, Api::kMcActionGetFlags, &controllerFlags);
	controllerFlags &= ~kControllerSuppressMovieFrame;
	if (!(flags & Api::kMcWithFrame))
		controllerFlags |= kControllerSuppressMovieFrame;

	api.mcDoAction(mc, Api::kMcActionSetFlags, (void *)(intptr)controllerFlags);
	api.mcDoAction(mc, Api::kMcActionSetUseBadge, (void *)(intptr)((flags & Api::kMcWithBadge) != 0));
	api.mcSetVisible(mc, (flags & Api::kMcNotVisible) == 0);
	return kNoErr;
}

// The subtype of the controller that the user data of the movie names, the four bytes of its item 'ctyp'
bool controllerSubtypeOf(Movie *movie, OSType &subtype) {
	byte bytes[4];
	if (movie->userData().itemValue(kControllerType, 0, bytes, sizeof(bytes)) != kNoErr)
		return false;

	subtype = READ_BE_UINT32(bytes);
	return true;
}

} // End of anonymous namespace

// ---- Movies.h: movies, time and playback

OSErr Api::getMoviesError() {
	return (OSErr)_runtime.getMoviesError();
}

void Api::clearMoviesStickyError() {
	_runtime.clearMoviesStickyError();
}

OSErr Api::getMoviesStickyError() {
	return (OSErr)_runtime.getMoviesStickyError();
}

void Api::moviesTask(Movie *theMovie, int32 maxMilliSecToUse) {
	if (theMovie)
		_runtime.taskMovie(theMovie);
	else
		_runtime.task();
}

OSErr Api::prerollMovie(Movie *theMovie, TimeValue time, Fixed rate) {
	if (noMovie(_runtime, theMovie))
		return QuickTimeModern::kInvalidMovie;

	theMovie->preroll(time, rate);
	return kNoErr;
}

void Api::setMovieActive(Movie *theMovie, bool active) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setActive(active);
}

bool Api::getMovieActive(Movie *theMovie) {
	return !noMovie(_runtime, theMovie) && theMovie->isActive();
}

void Api::startMovie(Movie *theMovie) {
	if (!noMovie(_runtime, theMovie))
		theMovie->start();
}

void Api::stopMovie(Movie *theMovie) {
	if (!noMovie(_runtime, theMovie))
		theMovie->stop();
}

void Api::goToBeginningOfMovie(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return;

	TimeValue start, duration;
	theMovie->getActiveSegment(start, duration);
	theMovie->setCurrentTime(start < 0 ? 0 : start);
}

void Api::goToEndOfMovie(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return;

	TimeValue start, duration;
	theMovie->getActiveSegment(start, duration);
	theMovie->setCurrentTime(start < 0 ? theMovie->duration() : start + duration);
}

bool Api::isMovieDone(Movie *theMovie) {
	return !noMovie(_runtime, theMovie) && theMovie->isDone();
}

bool Api::getMoviePreviewMode(Movie *theMovie) {
	return !noMovie(_runtime, theMovie) && theMovie->getPreviewMode();
}

void Api::setMoviePreviewMode(Movie *theMovie, bool usePreview) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPreviewMode(usePreview);
}

void Api::showMoviePoster(Movie *theMovie) {
	if (!noMovie(_runtime, theMovie))
		theMovie->showPoster();
}

void Api::playMoviePreview(Movie *theMovie, bool (*callOutProc)(void *refCon), void *refCon) {
	if (!noMovie(_runtime, theMovie))
		theMovie->playPreview(callOutProc, refCon);
}

Graphics::Surface *Api::getMoviePict(Movie *theMovie, TimeValue time) {
	if (noMovie(_runtime, theMovie))
		return nullptr;

	int32 error = kNoErr;
	Graphics::Surface *picture = theMovie->pictureAt(time, error);
	setMoviesError(_runtime, error);
	return picture;
}

Graphics::Surface *Api::getMoviePosterPict(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return nullptr;

	int32 error = kNoErr;
	Graphics::Surface *picture = theMovie->posterImage(error);
	setMoviesError(_runtime, error);
	return picture;
}

TimeBase *Api::getMovieTimeBase(Movie *theMovie) {
	if (noMovie(_runtime, theMovie) || isLegacy(_runtime.version()))
		return nullptr;

	return &modernMovie(theMovie).timeBase();
}

void Api::getMovieNaturalBoundsRect(Movie *theMovie, Common::Rect *naturalBounds) {
	if (!noMovie(_runtime, theMovie) && !isLegacy(_runtime.version()))
		*naturalBounds = modernMovie(theMovie).naturalBounds();
}

OSErr Api::updateMovie(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return QuickTimeModern::kInvalidMovie;

	if (!isLegacy(_runtime.version())) {
		modernMovie(theMovie).updateMovie();
		return kNoErr;
	}

	QuickTimeLegacy::LegacyMovie *legacy = static_cast<QuickTimeLegacy::LegacyRuntime &>(_runtime).findMovie(theMovie);
	if (legacy)
		legacy->invalidate();

	return kNoErr;
}

void Api::getMovieBox(Movie *theMovie, Common::Rect *boxRect) {
	if (!noMovie(_runtime, theMovie))
		*boxRect = theMovie->box();
}

void Api::setMovieBox(Movie *theMovie, const Common::Rect *boxRect) {
	if (noMovie(_runtime, theMovie))
		return;

	if (boxRect)
		theMovie->setBox(*boxRect);
	else
		setMoviesError(_runtime, QuickTimeModern::kInvalidRect);
}

const Region *Api::getMovieDisplayClipRgn(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? nullptr : theMovie->displayClip();
}

void Api::setMovieDisplayClipRgn(Movie *theMovie, const Region *theClip) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setDisplayClip(theClip);
}

const Region *Api::getMovieClipRgn(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? nullptr : theMovie->clip();
}

void Api::setMovieClipRgn(Movie *theMovie, const Region *theClip) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setClip(theClip);
}

void Api::disposeMovie(Movie *theMovie) {
	if (!noMovie(_runtime, theMovie))
		_runtime.closeMovie(theMovie);
}

uint32 Api::getMovieCreationTime(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return isLegacy(_runtime.version()) ? 0xFFFFFFFFu : 0;

	return theMovie->getCreationTime();
}

uint32 Api::getMovieModificationTime(Movie *theMovie) {
	if (noMovie(_runtime, theMovie))
		return isLegacy(_runtime.version()) ? 0xFFFFFFFFu : 0;

	return theMovie->getModificationTime();
}

TimeScale Api::getMovieTimeScale(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->timeScale();
}

TimeValue Api::getMovieDuration(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->duration();
}

Fixed Api::getMovieRate(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->rate();
}

void Api::setMovieRate(Movie *theMovie, Fixed rate) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setRate(rate);
}

Fixed Api::getMoviePreferredRate(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->getPreferredRate();
}

int16 Api::getMoviePreferredVolume(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->getPreferredVolume();
}

void Api::setMoviePreferredRate(Movie *theMovie, Fixed rate) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPreferredRate(rate);
}

void Api::setMoviePreferredVolume(Movie *theMovie, int16 volume) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPreferredVolume(volume);
}

int16 Api::getMovieVolume(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->volume();
}

void Api::setMovieVolume(Movie *theMovie, int16 volume) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setVolume(volume);
}

void Api::getMovieMatrix(Movie *theMovie, Matrix *matrix) {
	if (!noMovie(_runtime, theMovie) && !isLegacy(_runtime.version()))
		*matrix = modernMovie(theMovie).matrix();
}

void Api::setMovieMatrix(Movie *theMovie, const Matrix *matrix) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setMatrix(matrix ? *matrix : kIdentityMatrix);
}

void Api::getMoviePreviewTime(Movie *theMovie, TimeValue *previewTime, TimeValue *previewDuration) {
	if (noMovie(_runtime, theMovie))
		return;

	TimeValue start, duration;
	theMovie->getPreviewTime(start, duration);
	if (previewTime)
		*previewTime = start;

	if (previewDuration)
		*previewDuration = duration;
}

void Api::setMoviePreviewTime(Movie *theMovie, TimeValue previewTime, TimeValue previewDuration) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPreviewTime(previewTime, previewDuration);
}

TimeValue Api::getMoviePosterTime(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? 0 : theMovie->getPosterTime();
}

void Api::setMoviePosterTime(Movie *theMovie, TimeValue posterTime) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPosterTime(posterTime);
}

void Api::getMovieSelection(Movie *theMovie, TimeValue *selectionTime, TimeValue *selectionDuration) {
	if (noMovie(_runtime, theMovie))
		return;

	TimeValue start, duration;
	theMovie->getSelection(start, duration);
	if (selectionTime)
		*selectionTime = start;

	if (selectionDuration)
		*selectionDuration = duration;
}

void Api::setMovieSelection(Movie *theMovie, TimeValue selectionTime, TimeValue selectionDuration) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setSelection(selectionTime, selectionDuration);
}

void Api::setMovieActiveSegment(Movie *theMovie, TimeValue startTime, TimeValue duration) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setActiveSegment(startTime, duration);
}

void Api::getMovieActiveSegment(Movie *theMovie, TimeValue *startTime, TimeValue *duration) {
	if (noMovie(_runtime, theMovie))
		return;

	// A movie that is active as a whole leaves the duration of a release before 3.0 as it was
	TimeValue start = startTime ? *startTime : 0;
	TimeValue length = duration ? *duration : 0;
	theMovie->getActiveSegment(start, length);
	if (startTime)
		*startTime = start;

	if (duration)
		*duration = length;
}

TimeValue Api::getMovieTime(Movie *theMovie, TimeRecord *currentTime) {
	if (noMovie(_runtime, theMovie))
		return 0;

	const TimeValue time = theMovie->getCurrentTime();
	if (currentTime) {
		currentTime->value = time;
		currentTime->scale = theMovie->timeScale();
		currentTime->base = isLegacy(_runtime.version()) ? nullptr : &modernMovie(theMovie).timeBase();
	}

	return time;
}

void Api::setMovieTime(Movie *theMovie, const TimeRecord *newTime) {
	if (noMovie(_runtime, theMovie))
		return;

	// A time that is relative to another time base is moved to the one of the movie first
	QuickTimeModern::TimeRecord time = toModernTime(*newTime);
	if (!isLegacy(_runtime.version()))
		modernMovie(theMovie).timeBase().convertTime(time);

	const int64 value = QuickTimeModern::convertTimeScale(time.value, time.scale ? time.scale : theMovie->timeScale(), theMovie->timeScale());
	theMovie->setCurrentTime(QuickTimeModern::clampTime(value));
}

void Api::setMovieTimeValue(Movie *theMovie, TimeValue newTime) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setCurrentTime(newTime);
}

void Api::getMovieNextInterestingTime(Movie *theMovie, int16 interestingTimeFlags, int16 numMediaTypes, const OSType *whichMediaTypes, TimeValue time, Fixed rate, TimeValue *interestingTime, TimeValue *interestingDuration) {
	TimeValue found = -1;
	TimeValue length = 0;

	if (!noMovie(_runtime, theMovie) && !isLegacy(_runtime.version())) {
		QuickTimeModern::ModernMovie &movie = modernMovie(theMovie);
		if (time < 0 || time > movie.duration()) {
			setMoviesError(_runtime, QuickTimeModern::kInvalidTime);
		} else {
			found = movie.nextInterestingTimeOfTypes((uint16)interestingTimeFlags, time, rate, interestingDuration ? &length : nullptr, whichMediaTypes, numMediaTypes);
			if (found == -1 && !movie.hasTrackOfTypes(whichMediaTypes, numMediaTypes))
				setMoviesError(_runtime, QuickTimeModern::kTrackNotInMovie);
		}
	}

	if (interestingTime)
		*interestingTime = found;

	if (interestingDuration)
		*interestingDuration = found == -1 ? 0 : length;
}

UserDataView Api::getMovieUserData(Movie *theMovie) {
	return noMovie(_runtime, theMovie) ? UserDataView() : theMovie->userData();
}

int32 Api::getMovieTrackCount(Movie *theMovie) {
	if (_runtime.version() < kVersion2_01)
		return 0;

	return noMovie(_runtime, theMovie) ? 0 : (int32)theMovie->trackCount();
}

Track *Api::getMovieTrack(Movie *theMovie, int32 trackID) {
	if (noMovie(_runtime, theMovie))
		return nullptr;

	return theMovie->trackWithId((uint32)trackID);
}

Track *Api::getMovieIndTrack(Movie *theMovie, int32 index) {
	if (_runtime.version() < kVersion2_01)
		return nullptr;

	if (noMovie(_runtime, theMovie))
		return nullptr;

	if (index <= 0 || index > (int32)theMovie->trackCount()) {
		setMoviesError(_runtime, QuickTimeModern::kBadTrackIndex);
		return nullptr;
	}

	return theMovie->track((uint)(index - 1));
}

Track *Api::getMovieIndTrackType(Movie *theMovie, int32 index, OSType trackType, int32 flags) {
	enum {
		kByMediaType = 1,
		kByCharacteristic = 2
	};

	if (_runtime.version() < kVersion2_01)
		return nullptr;

	if (noMovie(_runtime, theMovie))
		return nullptr;

	if (!index || !trackType || !flags || ((flags & kByMediaType) && (flags & kByCharacteristic))) {
		setMoviesError(_runtime, QuickTimeModern::kParamErr);
		return nullptr;
	}

	return theMovie->trackOfType(index, trackType, (uint32)flags);
}

bool Api::ptInMovie(Movie *theMovie, Common::Point pt) {
	return !noMovie(_runtime, theMovie) && theMovie->containsPoint(pt);
}

void Api::setMovieLanguage(Movie *theMovie, int32 language) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setLanguage(language);
}

void Api::setMoviePlayHints(Movie *theMovie, int32 flags, int32 flagsMask) {
	if (!noMovie(_runtime, theMovie))
		theMovie->setPlayHints((uint32)flags, (uint32)flagsMask);
}

ComponentResult Api::getMovieStatus(Movie *theMovie, Track **firstProblemTrack) {
	if (isLegacy(_runtime.version()))
		return noMovie(_runtime, theMovie) ? 0 : theMovie->status();

	if (noMovie(_runtime, theMovie)) {
		if (firstProblemTrack)
			*firstProblemTrack = nullptr;

		return 0;
	}

	return modernMovie(theMovie).statusWithTrack(firstProblemTrack);
}

TimeValue Api::getTimeBaseTime(TimeBase *tb, TimeScale s, TimeRecord *tr) {
	if (!tb)
		return 0;

	QuickTimeModern::TimeRecord time;
	const TimeValue value = tb->getTime(s, tr ? &time : nullptr);
	if (tr)
		fromModernTime(time, tr);

	return value;
}

void Api::setTimeBaseTime(TimeBase *tb, const TimeRecord *tr) {
	tb->setTime(toModernTime(*tr));
}

void Api::setTimeBaseValue(TimeBase *tb, TimeValue t, TimeScale s) {
	tb->setValue(t, s);
}

Fixed Api::getTimeBaseRate(TimeBase *tb) {
	return tb->rate();
}

void Api::setTimeBaseRate(TimeBase *tb, Fixed r) {
	tb->setRate(r);
}

TimeValue Api::getTimeBaseStartTime(TimeBase *tb, TimeScale s, TimeRecord *tr) {
	QuickTimeModern::TimeRecord time;
	const TimeValue value = tb->getStartTime(s, tr ? &time : nullptr);
	if (tr)
		fromModernTime(time, tr);

	return value;
}

void Api::setTimeBaseStartTime(TimeBase *tb, const TimeRecord *tr) {
	tb->setStartTime(toModernTime(*tr));
}

TimeValue Api::getTimeBaseStopTime(TimeBase *tb, TimeScale s, TimeRecord *tr) {
	QuickTimeModern::TimeRecord time;
	const TimeValue value = tb->getStopTime(s, tr ? &time : nullptr);
	if (tr)
		fromModernTime(time, tr);

	return value;
}

void Api::setTimeBaseStopTime(TimeBase *tb, const TimeRecord *tr) {
	tb->setStopTime(toModernTime(*tr));
}

int32 Api::getTimeBaseFlags(TimeBase *tb) {
	// The flags are a signed 16 bit number from 4.1.2 on
	if (_runtime.version() >= kVersion4_12)
		return (int16)tb->flags();

	return tb->flags();
}

void Api::setTimeBaseFlags(TimeBase *tb, int32 timeBaseFlags) {
	tb->setFlags((uint16)timeBaseFlags);
}

void Api::setTimeBaseMasterTimeBase(TimeBase *slave, TimeBase *master, const TimeRecord *slaveZero) {
	QuickTimeModern::TimeRecord zero;
	if (slaveZero)
		zero = toModernTime(*slaveZero);

	slave->setMasterTimeBase(master, slaveZero ? &zero : nullptr);
}

TimeBase *Api::getTimeBaseMasterTimeBase(TimeBase *tb) {
	return tb->masterTimeBase();
}

void Api::convertTime(TimeRecord *inout, TimeBase *newBase) {
	QuickTimeModern::TimeRecord time = toModernTime(*inout);
	if (newBase)
		newBase->convertTime(time);
	else if (!time.scale && time.base)
		time.scale = time.base->timeScale();

	fromModernTime(time, inout);
}

void Api::convertTimeScale(TimeRecord *inout, TimeScale newScale) {
	TimeScale scale = newScale;
	if (!scale)
		scale = inout->base ? inout->base->timeScale() : 1;

	inout->value = QuickTimeModern::convertTimeScale(inout->value, inout->scale, scale);
	inout->scale = scale;
}

void Api::addTime(TimeRecord *dst, const TimeRecord *src) {
	TimeRecord converted = *src;
	convertTimeScale(&converted, dst->scale);
	dst->value += converted.value;
}

void Api::subtractTime(TimeRecord *dst, const TimeRecord *src) {
	TimeRecord converted = *src;
	if (converted.base)
		convertTime(&converted, const_cast<TimeBase *>(dst->base));

	convertTimeScale(&converted, dst->scale);
	dst->value -= converted.value;
	if (dst->base && converted.base)
		dst->base = nullptr;
}

int32 Api::getTimeBaseStatus(TimeBase *tb, TimeRecord *unpinnedTime) {
	QuickTimeModern::TimeRecord time;
	const int32 status = tb->status(unpinnedTime ? &time : nullptr);
	if (unpinnedTime)
		fromModernTime(time, unpinnedTime);

	return status;
}

Fixed Api::getTimeBaseEffectiveRate(TimeBase *tb) {
	return tb->effectiveRate();
}

OSErr Api::getUserData(const UserDataView &theUserData, Common::Array<byte> *data, OSType udType, int32 index) {
	Common::Array<byte> item;
	const OSErr result = !theUserData.valid() ? missingUserDataError(_runtime) : (OSErr)theUserData.item(udType, index, item);
	if (result == kNoErr && data)
		*data = item;

	return (OSErr)userDataError(_runtime, result);
}

int16 Api::countUserDataType(const UserDataView &theUserData, OSType udType) {
	if (!theUserData.valid()) {
		userDataHandleError(_runtime);
		return 0;
	}

	ComponentResult error = kNoErr;
	const int16 count = theUserData.countType(udType, &error);
	userDataError(_runtime, error);
	return count;
}

OSType Api::getNextUserDataType(const UserDataView &theUserData, OSType udType) {
	if (!theUserData.valid()) {
		userDataHandleError(_runtime);
		return 0;
	}

	ComponentResult error = kNoErr;
	const OSType type = theUserData.nextType(udType, &error);
	userDataError(_runtime, error);
	return type;
}

OSErr Api::getUserDataItem(const UserDataView &theUserData, void *data, int32 size, OSType udType, int32 index) {
	if (isLegacy(_runtime.version()))
		return kUserDataParamErr;

	return (OSErr)userDataError(_runtime, theUserData.valid() ? theUserData.itemValue(udType, index, data, (uint32)size) : (ComponentResult)kUserDataItemNotFound);
}

OSErr Api::getUserDataText(const UserDataView &theUserData, Common::Array<byte> *data, OSType udType, int32 index, int16 itlRegionTag) {
	Common::String text;
	const OSErr result = !theUserData.valid() ? missingUserDataError(_runtime) : (OSErr)theUserData.text(udType, index, itlRegionTag, text);
	if (result == kNoErr && data) {
		data->resize(text.size());
		if (!text.empty())
			memcpy(data->data(), text.c_str(), text.size());
	}

	return (OSErr)userDataError(_runtime, result);
}

// ---- Movies.h: tracks and media

static const OSErr kMaxSizeToGrowTooSmall = -2027;

static bool hasTrackCalls(const Runtime &runtime) {
	return runtime.version() >= kVersion2_01;
}

// What GetMediaSample and GetMediaSampleReference answer for a sample
static void storeSample(const MediaSample &sample, Track *track, TimeValue *sampleTime, TimeValue *durationPerSample,
		const SampleDescription **sampleDescription, int32 *sampleDescriptionIndex, int32 *numberOfSamples, int16 *sampleFlags) {
	if (sampleTime)
		*sampleTime = sample.startTime;

	if (durationPerSample)
		*durationPerSample = sample.duration;

	if (sampleDescription && sample.descriptionIndex > 0)
		*sampleDescription = track->sampleDescription(sample.descriptionIndex);

	if (sampleDescriptionIndex)
		*sampleDescriptionIndex = sample.descriptionIndex;

	if (numberOfSamples)
		*numberOfSamples = sample.sampleCount;

	if (sampleFlags)
		*sampleFlags = sample.flags;
}

Graphics::Surface *Api::getTrackPict(Track *track, TimeValue time) {
	if (!track || !hasTrackCalls(_runtime))
		return nullptr;

	int32 error = kNoErr;
	return track->pictureAt(time, error);
}

Region *Api::getTrackClipRgn(Track *track) {
	const Region *clip = track ? track->clip() : nullptr;
	return clip ? new Region(*clip) : nullptr;
}

void Api::setTrackClipRgn(Track *track, const Region *clip) {
	if (track)
		track->setClip(clip);
}

bool Api::getTrackMatte(Track *track, Common::Rect *bounds, Common::Array<byte> *alpha) {
	Common::Rect area;
	Common::Array<byte> values;
	if (!track || !track->getTrackMatte(area, values))
		return false;

	if (bounds)
		*bounds = area;

	if (alpha)
		*alpha = values;

	return true;
}

void Api::setTrackMatte(Track *track, const Common::Rect &bounds, const Common::Array<byte> &alpha) {
	if (track)
		track->setTrackMatte(bounds, alpha);
}

uint32 Api::getTrackID(Track *track) {
	return track ? track->id() : 0;
}

bool Api::getTrackEnabled(Track *track) {
	return track && hasTrackCalls(_runtime) && track->enabled();
}

void Api::setTrackEnabled(Track *track, bool isEnabled) {
	if (track && hasTrackCalls(_runtime))
		track->setEnabled(isEnabled);
}

int32 Api::getTrackUsage(Track *track) {
	return track ? (int32)track->trackUsage() : 0;
}

void Api::setTrackUsage(Track *track, int32 usage) {
	if (track)
		track->setTrackUsage((uint32)usage);
}

TimeValue Api::getTrackDuration(Track *track) {
	return track ? track->duration() : 0;
}

TimeValue Api::getTrackOffset(Track *track) {
	return track ? track->offset() : 0;
}

int16 Api::getTrackLayer(Track *track) {
	return track ? track->layer() : 0;
}

void Api::setTrackLayer(Track *track, int16 layer) {
	if (track)
		track->setLayer(layer);
}

Track *Api::getTrackAlternate(Track *track) {
	return track ? track->alternate() : nullptr;
}

int16 Api::getTrackVolume(Track *track) {
	return track ? track->volume() : 0;
}

void Api::setTrackVolume(Track *track, int16 volume) {
	if (track)
		track->setVolume(volume);
}

void Api::getTrackMatrix(Track *track, Matrix *matrix) {
	if (track && matrix && hasTrackCalls(_runtime))
		*matrix = track->matrix();
}

void Api::setTrackMatrix(Track *track, const Matrix *matrix) {
	if (track && matrix)
		track->setMatrix(*matrix);
}

void Api::getTrackDimensions(Track *track, Fixed *width, Fixed *height) {
	if (!track || !hasTrackCalls(_runtime))
		return;

	Fixed trackWidth = 0;
	Fixed trackHeight = 0;
	track->dimensions(trackWidth, trackHeight);
	if (width)
		*width = trackWidth;

	if (height)
		*height = trackHeight;
}

void Api::setTrackDimensions(Track *track, Fixed width, Fixed height) {
	if (track)
		track->setDimensions(width, height);
}

UserDataView Api::getTrackUserData(Track *track) {
	return track ? track->userData() : UserDataView();
}

Media *Api::getTrackMedia(Track *track) {
	return hasTrackCalls(_runtime) ? track : nullptr;
}

Track *Api::getMediaTrack(Media *media) {
	return hasTrackCalls(_runtime) ? media : nullptr;
}

TimeScale Api::getMediaTimeScale(Media *media) {
	return media && hasTrackCalls(_runtime) ? media->mediaTimeScale() : 0;
}

TimeValue Api::getMediaDuration(Media *media) {
	return media ? media->mediaDuration() : 0;
}

int16 Api::getMediaLanguage(Media *media) {
	return media && hasTrackCalls(_runtime) ? media->mediaLanguage() : 0;
}

int16 Api::getMediaQuality(Media *media) {
	return media ? media->mediaQuality() : 0;
}

int32 Api::getMediaSampleDescriptionCount(Media *media) {
	int32 count = 0;
	while (media && count < (int32)kMaxDescriptions && media->sampleDescription(count + 1))
		count++;

	return count;
}

void Api::getMediaSampleDescription(Media *media, int32 index, const SampleDescription **description) {
	const SampleDescription *found = media && hasTrackCalls(_runtime) ? media->sampleDescription(index) : nullptr;
	if (found && description)
		*description = found;
}

int32 Api::getMediaSampleCount(Media *media) {
	return media ? media->sampleCount() : 0;
}

int32 Api::getMediaSyncSampleCount(Media *media) {
	return media ? media->syncSampleCount() : 0;
}

void Api::sampleNumToMediaTime(Media *media, int32 logicalSampleNum, TimeValue *sampleTime, TimeValue *sampleDuration) {
	TimeValue start = 0;
	TimeValue duration = 0;
	if (!media || media->sampleToMediaTime(logicalSampleNum, start, duration) != kNoErr)
		return;

	if (sampleTime)
		*sampleTime = start;

	if (sampleDuration)
		*sampleDuration = duration;
}

void Api::mediaTimeToSampleNum(Media *media, TimeValue time, int32 *sampleNum, TimeValue *sampleTime, TimeValue *sampleDuration) {
	int32 number = 0;
	if (media)
		media->mediaTimeToSample(time, number, sampleTime, sampleDuration);

	if (sampleNum)
		*sampleNum = number;
}

OSErr Api::getMediaSample(Media *media, Common::Array<byte> *dataOut, int32 maxSizeToGrow, int32 *size, TimeValue time, TimeValue *sampleTime,
		TimeValue *durationPerSample, const SampleDescription **sampleDescription, int32 *sampleDescriptionIndex, int32 maxNumberOfSamples,
		int32 *numberOfSamples, int16 *sampleFlags) {
	if (!media || !hasTrackCalls(_runtime))
		return QuickTimeModern::kInvalidMedia;

	MediaSample sample;
	OSErr result = (OSErr)media->mediaSample(time, false, sample);

	// A buffer that is too small grows, unless the caller limits its size
	if (result == kNoErr && dataOut && (int32)dataOut->size() < sample.dataSize) {
		if (maxSizeToGrow && maxSizeToGrow < sample.dataSize)
			result = kMaxSizeToGrowTooSmall;
		else
			dataOut->resize((uint)sample.dataSize);
	}

	if (result == kNoErr && dataOut) {
		MediaSample withData;
		result = (OSErr)media->mediaSample(time, true, withData);
		if (result == kNoErr && !withData.data.empty())
			memcpy(&(*dataOut)[0], &withData.data[0], withData.data.size());
	}

	if (result != kNoErr)
		sample = MediaSample();

	if (size)
		*size = sample.dataSize;

	storeSample(sample, media, sampleTime, durationPerSample, sampleDescription, sampleDescriptionIndex, numberOfSamples, sampleFlags);
	return result;
}

OSErr Api::getMediaSampleReference(Media *media, int32 *dataOffset, int32 *size, TimeValue time, TimeValue *sampleTime, TimeValue *durationPerSample,
		const SampleDescription **sampleDescription, int32 *sampleDescriptionIndex, int32 maxNumberOfSamples, int32 *numberOfSamples,
		int16 *sampleFlags) {
	if (!media)
		return QuickTimeModern::kInvalidMedia;

	MediaSample sample;
	const OSErr result = (OSErr)media->mediaSample(time, false, sample);
	if (result != kNoErr)
		return result;

	if (dataOffset)
		*dataOffset = sample.fileOffset;

	if (size)
		*size = sample.dataSize;

	storeSample(sample, media, sampleTime, durationPerSample, sampleDescription, sampleDescriptionIndex, numberOfSamples, sampleFlags);
	return kNoErr;
}

TimeValue Api::trackTimeToMediaTime(TimeValue value, Track *track) {
	return track && hasTrackCalls(_runtime) ? track->trackTimeToMediaTime(value) : -1;
}

bool Api::ptInTrack(Track *track, const Common::Point &pt) {
	return track && hasTrackCalls(_runtime) && track->containsPoint(pt);
}

Track *Api::getTrackReference(Track *track, OSType trackReferenceType, int32 index) {
	return track ? track->trackReference(trackReferenceType, index) : nullptr;
}

OSType Api::getNextTrackReferenceType(Track *track, OSType trackReferenceType) {
	return track ? track->nextTrackReferenceType(trackReferenceType) : 0;
}

int32 Api::getTrackReferenceCount(Track *track, OSType trackReferenceType) {
	return track ? track->trackReferenceCount(trackReferenceType) : 0;
}

// ---- Movies.h: the standard movie controller (MC)

Api::~Api() {
	for (uint i = 0; i < _filters.size(); ++i)
		delete _filters[i];
}

ComponentInstance *Api::newMovieController(Movie *theMovie, const Common::Rect &movieRect, int32 someFlags) {
	if (isLegacy(_runtime.version())) {
		ComponentInstance *mc = nullptr;

		// The first release looks for no other controller than the standard one
		if (_runtime.version() != kVersion1_1 && theMovie) {
			const UserDataView userData = theMovie->userData();
			Common::Array<byte> item;
			if (userData.countType(kControllerType) > 0) {
				if (userData.item(kControllerType, 1, item) == kNoErr && item.size() >= 4)
					mc = openDefaultComponent(kPlay, READ_BE_UINT32(item.data()));
			} else if (userData.countType(kNavigation) > 0) {
				mc = openDefaultComponent(kNavigation, 0);
			}
		}

		if (!mc)
			mc = openDefaultComponent(kPlay, 0);

		if (!mc)
			return nullptr;

		dropFilter(mc);

		// A controller without a movie has nothing to keep the flags with
		if (!theMovie)
			return mc;

		QuickTimeLegacy::ControllerCallMovie set;
		set.movie = theMovie;
		const int32 error = _runtime.components().call(mc, kControllerNewMovieController, &set);
		setMoviesError(_runtime, error);

		// The instance stays open after an error, as it does in the original
		if (error != kNoErr)
			return nullptr;

		mcDoAction(mc, kMcActionSetUseBadge, (void *)(intptr)((someFlags & kMcWithBadge) != 0));
		mcSetVisible(mc, (someFlags & kMcNotVisible) == 0);
		return mc;
	}

	if (noMovie(_runtime, theMovie))
		return nullptr;

	ComponentInstance *mc = nullptr;
	bool usedFallback = false;
	OSType subtype = 0;
	if (controllerSubtypeOf(theMovie, subtype)) {
		// A controller that the user data names, of which there is none when the release has no such component
		if (openADefaultComponent(kPlay, subtype, &mc) == kMemFullErr)
			return nullptr;
	}

	if (!mc) {
		usedFallback = true;
		mc = openDefaultComponent(kPlay, kModernStandard);
	}

	for (;;) {
		if (!mc) {
			usedFallback = true;
			mc = openDefaultComponent(kPlay, 0);
			if (!mc)
				break;
		}

		dropFilter(mc);
		int32 error = setUpModernController(*this, mc, theMovie, someFlags);
		if (error == kNoErr)
			break;

		disposeMovieController(mc);
		mc = nullptr;
		if (error == -30552)
			error = kMemFullErr;

		if (usedFallback || error == kMemFullErr) {
			setMoviesError(_runtime, error);
			return nullptr;
		}

		usedFallback = true;
		mc = openDefaultComponent(kPlay, kModernStandard);
	}

	return mc;
}

void Api::disposeMovieController(ComponentInstance *mc) {
	if (!mc)
		return;

	dropFilter(mc);
	if (!isLegacy(_runtime.version()))
		mcRemoveAllMovies(mc);

	closeComponent(mc);
}

ComponentResult Api::mcSetMovie(ComponentInstance *mc, Movie *movie) {
	ComponentResult result;
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallMovie set;
		set.movie = movie;
		result = _runtime.components().call(mc, kControllerSetMovie, &set);
	} else {
		QuickTimeModern::ControllerCallMovie set;
		set.movie = movie;
		result = _runtime.components().call(mc, kMCSetMovieSelect, &set);
	}

	// The filter belongs to the instance: the controller of the movie that it gets has it too
	if (result == kNoErr && movie && filterOf(mc))
		installFilter(mc);

	return result;
}

Movie *Api::mcGetMovie(ComponentInstance *mc) {
	return mcGetIndMovie(mc, 0);
}

Movie *Api::mcGetIndMovie(ComponentInstance *mc, int16 index) {
	// A controller has the one movie whatever the index
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallMovie get;
		if (_runtime.components().call(mc, kControllerGetMovie, &get) != kNoErr)
			return nullptr;

		return get.movie;
	}

	QuickTimeModern::ControllerCallMovie get;
	if (_runtime.components().call(mc, kMCGetMovieSelect, &get) != kNoErr)
		return nullptr;

	return get.movie;
}

ComponentResult Api::mcRemoveAllMovies(ComponentInstance *mc) {
	return mcRemoveMovie(mc);
}

ComponentResult Api::mcRemoveAMovie(ComponentInstance *mc, Movie *movie) {
	// The controller drops its movie whichever one it is asked to remove
	return mcRemoveMovie(mc);
}

ComponentResult Api::mcRemoveMovie(ComponentInstance *mc) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerRemoveMovie : kMCRemoveAllMoviesSelect, nullptr);
}

ComponentResult Api::mcIsPlayerEvent(ComponentInstance *mc, const Common::Event &event) {
	if (isLegacy(_runtime.version()))
		return kBadComponentSelector;

	return _runtime.components().call(mc, kMCIsPlayerEventSelect, const_cast<Common::Event *>(&event));
}

ComponentResult Api::mcIsPlayerMessage(ComponentInstance *mc, uint32 message, uint32 wParam, int32 lParam) {
	if (!isLegacy(_runtime.version()))
		return kBadComponentSelector;

	QuickTimeLegacy::ControllerCallMessage call;
	call.message = message;
	call.wParam = wParam;
	call.lParam = (uint32)lParam;
	return _runtime.components().call(mc, kControllerIsPlayerMessage, &call);
}

McFilterBinding *Api::filterOf(ComponentInstance *mc) {
	for (uint i = 0; i < _filters.size(); ++i) {
		if (_filters[i]->mc == mc)
			return _filters[i];
	}

	return nullptr;
}

void Api::dropFilter(ComponentInstance *mc) {
	for (uint i = 0; i < _filters.size(); ++i) {
		if (_filters[i]->mc == mc) {
			delete _filters[i];
			_filters.remove_at(i);
			return;
		}
	}
}

ComponentResult Api::installFilter(ComponentInstance *mc) {
	McFilterBinding *binding = filterOf(mc);
	const bool filtered = binding && (binding->action || binding->withRefCon);

	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallFilter set;
		if (filtered) {
			set.filter = runLegacyFilter;
			set.refCon = binding;
		}

		return _runtime.components().call(mc, kControllerSetActionFilter, &set);
	}

	QuickTimeModern::ControllerCallFilter set;
	if (filtered) {
		set.filter = runModernFilter;
		set.refCon = binding;
	}

	return _runtime.components().call(mc, binding && binding->action ? kMCSetActionFilterSelect : kMCSetActionFilterWithRefConSelect, &set);
}

ComponentResult Api::setFilter(ComponentInstance *mc, McActionFilterProc action, McActionFilterWithRefConProc withRefCon, void *refCon) {
	if (!isOpen(_runtime, mc))
		return kBadComponentInstance;

	McFilterBinding *binding = filterOf(mc);
	if (!binding) {
		binding = new McFilterBinding();
		binding->mc = mc;
		_filters.push_back(binding);
	}

	binding->action = action;
	binding->withRefCon = withRefCon;
	binding->refCon = refCon;

	// A controller without a movie keeps the filter for the movie that it gets
	const ComponentResult result = installFilter(mc);
	return result == kBadComponentInstance ? kNoErr : result;
}

ComponentResult Api::mcSetActionFilter(ComponentInstance *mc, McActionFilterProc filter) {
	if (isLegacy(_runtime.version()))
		return kBadComponentSelector;

	return setFilter(mc, filter, nullptr, nullptr);
}

ComponentResult Api::mcSetActionFilterWithRefCon(ComponentInstance *mc, McActionFilterWithRefConProc filter, void *refCon) {
	if (isLegacy(_runtime.version()))
		return kBadComponentSelector;

	return setFilter(mc, nullptr, filter, refCon);
}

ComponentResult Api::mcSetActionFilter(ComponentInstance *mc, McActionFilterWithRefConProc filter, void *refCon) {
	if (!isLegacy(_runtime.version()))
		return kBadComponentSelector;

	return setFilter(mc, nullptr, filter, refCon);
}

ComponentResult Api::mcDoAction(ComponentInstance *mc, int16 action, void *params) {
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallAction call(action, params);
		return _runtime.components().call(mc, kControllerDoAction, &call);
	}

	QuickTimeModern::ControllerCallAction call(action, params);
	return _runtime.components().call(mc, kMCDoActionSelect, &call);
}

ComponentResult Api::mcSetVisible(ComponentInstance *mc, bool visible) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerSetVisible : kMCSetVisibleSelect, &visible);
}

ComponentResult Api::mcGetVisible(ComponentInstance *mc) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerGetVisible : kMCGetVisibleSelect, nullptr);
}

ComponentResult Api::mcMovieChanged(ComponentInstance *mc, Movie *movie) {
	if (isLegacy(_runtime.version()))
		return _runtime.components().call(mc, kControllerMovieChanged, nullptr);

	// A movie that is not the one of the controller is not its business
	Movie *current = mcGetMovie(mc);
	if (!current || (movie && movie != current))
		return isOpen(_runtime, mc) ? kNoErr : kBadComponentInstance;

	return _runtime.components().call(mc, kMCMovieChangedSelect, nullptr);
}

TimeValue Api::mcGetCurrentTime(ComponentInstance *mc, TimeScale *scale) {
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallTime call;
		call.scale = scale;
		return _runtime.components().call(mc, kControllerGetCurrentTime, &call);
	}

	QuickTimeModern::ControllerCallTime call;
	call.scale = scale;
	return _runtime.components().call(mc, kMCGetCurrentTimeSelect, &call);
}

ComponentResult Api::mcActivate(ComponentInstance *mc, bool activate) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerActivate : kMCActivateSelect, &activate);
}

ComponentResult Api::mcIdle(ComponentInstance *mc) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerIdle : kMCIdleSelect, nullptr);
}

ComponentResult Api::mcKey(ComponentInstance *mc, int32 key, int32 modifiers) {
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallKey call;
		call.code = (uint16)key;
		call.flags = modifiers;
		return _runtime.components().call(mc, kControllerKey, &call);
	}

	QuickTimeModern::ControllerCallKey call;
	call.key = key;
	call.modifiers = (uint16)modifiers;
	return _runtime.components().call(mc, kMCKeySelect, &call);
}

ComponentResult Api::mcClick(ComponentInstance *mc, const Common::Point &where, int32 when, int32 modifiers) {
	if (isLegacy(_runtime.version())) {
		QuickTimeLegacy::ControllerCallClick call;
		call.where = where;
		call.when = (uint32)when;
		call.modifiers = (uint16)modifiers;
		return _runtime.components().call(mc, kControllerClick, &call);
	}

	QuickTimeModern::ControllerCallClick call;
	call.where = where;
	call.when = (uint32)when;
	call.modifiers = (uint16)modifiers;
	return _runtime.components().call(mc, kMCClickSelect, &call);
}

ComponentResult Api::mcGetControllerInfo(ComponentInstance *mc, int32 *mcInfoFlags) {
	return _runtime.components().call(mc, isLegacy(_runtime.version()) ? kControllerGetControllerInfo : kMCGetControllerInfoSelect, mcInfoFlags);
}

ComponentResult Api::mcPtInController(ComponentInstance *mc, const Common::Point &point, bool *inController) {
	if (isLegacy(_runtime.version()))
		return kBadComponentSelector;

	*inController = false;
	const ComponentResult result = _runtime.components().call(mc, kMCPtInControllerSelect, const_cast<Common::Point *>(&point));
	if (result < 0)
		return result;

	*inController = result == 1;
	return kNoErr;
}

// ---- Components.h: the Component Manager

namespace {

// The flags of RegisterComponent that matter to the manager.
const int16 kRegisterComponentGlobal = 1;
const int16 kRegisterComponentAfterExisting = 4;

} // End of anonymous namespace

ComponentID Api::registerComponent(const ComponentDescription *cd, Component *componentEntryPoint, int16 global, const ComponentInfo &info) {
	uint32 flags = 0;
	if (global & kRegisterComponentGlobal)
		flags |= kRegisterGlobal;

	if (global & kRegisterComponentAfterExisting)
		flags |= kRegisterNoDefault;

	return _runtime.components().registerComponent(*cd, info, componentEntryPoint, flags);
}

OSErr Api::unregisterComponent(ComponentID aComponent) {
	return (OSErr)_runtime.components().unregisterComponent(aComponent);
}

ComponentID Api::findNextComponent(ComponentID aComponent, const ComponentDescription *looking) {
	return _runtime.components().findNext(aComponent, *looking);
}

int32 Api::countComponents(const ComponentDescription *looking) {
	return (int32)_runtime.components().count(*looking);
}

OSErr Api::getComponentInfo(ComponentID aComponent, ComponentDescription *cd, Common::String *componentName, Common::String *componentInfo) {
	ComponentDescription description;
	ComponentInfo info;
	if (!_runtime.components().describe(aComponent, description, info))
		return kInvalidComponentID;

	if (cd)
		*cd = description;

	if (componentName)
		*componentName = info.name;

	if (componentInfo)
		*componentInfo = info.info;

	return kNoErr;
}

int32 Api::getComponentListModSeed() {
	return (int32)_runtime.components().listModSeed();
}

OSErr Api::openAComponent(ComponentID aComponent, ComponentInstance **ci) {
	return (OSErr)_runtime.components().openComponent(aComponent, *ci);
}

ComponentInstance *Api::openComponent(ComponentID aComponent) {
	return _runtime.components().open(aComponent);
}

OSErr Api::closeComponent(ComponentInstance *aComponentInstance) {
	return (OSErr)_runtime.components().close(aComponentInstance);
}

OSErr Api::getComponentInstanceError(ComponentInstance *aComponentInstance) {
	return (OSErr)_runtime.components().instanceError(aComponentInstance);
}

void Api::setComponentInstanceError(ComponentInstance *aComponentInstance, OSErr theError) {
	_runtime.components().setInstanceError(aComponentInstance, theError);
}

void *Api::getComponentInstanceStorage(ComponentInstance *aComponentInstance) {
	if (Component::componentOf(aComponentInstance) == 0)
		return nullptr;

	return Component::storage(aComponentInstance);
}

void Api::setComponentInstanceStorage(ComponentInstance *aComponentInstance, void *theStorage) {
	if (Component::componentOf(aComponentInstance) != 0)
		Component::setStorage(aComponentInstance, theStorage);
}

int32 Api::countComponentInstances(ComponentID aComponent) {
	return (int32)_runtime.components().countInstances(aComponent);
}

int32 Api::delegateComponentCall(int16 selector, void *params, ComponentInstance *ci) {
	return _runtime.components().delegate(ci, ci, selector, params);
}

OSErr Api::setDefaultComponent(ComponentID aComponent, int16 flags) {
	return (OSErr)_runtime.components().setDefault(aComponent, (uint16)flags);
}

ComponentInstance *Api::openDefaultComponent(OSType componentType, OSType componentSubType) {
	return _runtime.components().openDefault(componentType, componentSubType);
}

OSErr Api::openADefaultComponent(OSType componentType, OSType componentSubType, ComponentInstance **ci) {
	ComponentManager &components = _runtime.components();
	const ComponentDescription looking(componentType, componentSubType, 0);
	ComponentResult error = kNoErr;
	ComponentInstance *instance = nullptr;

	// the error is the one of the last component that did not open
	for (ComponentID id = components.findNext(0, looking); id != 0; id = components.findNext(id, looking)) {
		error = components.openComponent(id, instance);
		if (instance)
			break;
	}

	if (!instance && error == kNoErr)
		error = QuickTimeModern::kCantFindHandler;

	*ci = instance;
	return (OSErr)error;
}

ComponentID Api::captureComponent(ComponentID capturedComponent, ComponentID capturingComponent) {
	return (ComponentID)_runtime.components().capture(capturedComponent, capturingComponent);
}

OSErr Api::uncaptureComponent(ComponentID aComponent) {
	return (OSErr)_runtime.components().uncapture(aComponent);
}

int32 Api::componentFunctionImplemented(ComponentInstance *ci, int16 ftnNumber) {
	return _runtime.components().canDo(ci, ftnNumber);
}

int32 Api::getComponentVersion(ComponentInstance *ci) {
	return _runtime.components().version(ci);
}

int32 Api::componentSetTarget(ComponentInstance *ci, ComponentInstance *target) {
	return _runtime.components().setTarget(ci, target);
}

ComponentResult Api::callComponentCanDo(ComponentInstance *ci, int16 ftnNumber) {
	return _runtime.components().canDo(ci, ftnNumber);
}

ComponentResult Api::callComponentVersion(ComponentInstance *ci) {
	return _runtime.components().version(ci);
}

ComponentResult Api::callComponentRegister(ComponentInstance *ci) {
	return _runtime.components().call(ci, kComponentRegisterSelect, nullptr);
}

ComponentResult Api::callComponentTarget(ComponentInstance *ci, ComponentInstance *target) {
	return _runtime.components().setTarget(ci, target);
}

ComponentResult Api::callComponentUnregister(ComponentInstance *ci) {
	return _runtime.components().call(ci, kComponentUnregisterSelect, nullptr);
}

// ---- ImageCompression.h: the Image Compression Manager

namespace {

const OSType kCodecDecompressorType = MKTAG('i', 'm', 'd', 'c');
const OSType kCodecCompressorType = MKTAG('i', 'm', 'c', 'o');

ComponentID findCodecComponent(ComponentManager &components, ComponentID previous, OSType cType, bool compressor) {
	return components.findNext(previous, ComponentDescription(compressor ? kCodecCompressorType : kCodecDecompressorType, cType, 0));
}

// The codec answers its information to the selector 0 of an instance that is closed again.
OSErr codecInfoOfComponent(ComponentManager &components, ComponentID codec, OSType cType, bool compressor, CodecInfo *info) {
	if (cType == 0)
		return QuickTimeModern::kNoCodecErr;

	if ((int32)codec <= 0) {
		codec = findCodecComponent(components, 0, cType, compressor);
		if (codec == 0)
			return QuickTimeModern::kNoCodecErr;
	}

	ComponentInstance *instance = components.open(codec);
	if (!instance)
		return QuickTimeModern::kNoCodecErr;

	OSErr error = (OSErr)components.call(instance, QuickTimeModern::kImageCodecGetCodecInfo, info);
	components.close(instance);
	return error;
}

} // End of anonymous namespace

OSErr Api::codecManagerVersion(int32 *version) {
	if (version)
		*version = _runtime.version() >= kVersion5_02 ? 20 : 19;

	return kNoErr;
}

OSErr Api::getCodecInfo(CodecInfo *info, OSType cType, ComponentID codec) {
	if (!info)
		return QuickTimeModern::kParamErr;

	OSErr error = codecInfoOfComponent(_runtime.components(), codec, cType, false, info);
	if (error != kNoErr)
		error = codecInfoOfComponent(_runtime.components(), codec, cType, true, info);

	return error;
}

OSErr Api::findCodec(OSType cType, ComponentID specCodec, ComponentID *compressor, ComponentID *decompressor) {
	ComponentManager &components = _runtime.components();
	bool compressorMissing = false;

	if (compressor) {
		*compressor = findCodecComponent(components, specCodec, cType, true);
		compressorMissing = *compressor == 0;
	}

	if (decompressor) {
		*decompressor = findCodecComponent(components, specCodec, cType, false);
		if (*decompressor)
			return kNoErr;
	}

	return (!compressor || compressorMissing) ? QuickTimeModern::kNoCodecErr : kNoErr;
}

int16 Api::qtGetPixelSize(OSType pixelFormat) {
	return (int16)QuickTimeModern::pixelFormatDepth(pixelFormat, _runtime.version());
}

OSErr Api::quadToQuadMatrix(const Fixed *source, const Fixed *dest, Matrix *map) {
	if (!source || !dest || !map)
		return QuickTimeModern::kParamErr;

	matrixFromQuads(*map, source, dest);
	return kNoErr;
}

int16 Api::getMatrixType(const Matrix *m) {
	return m ? (int16)matrixType(*m) : 0;
}

void Api::copyMatrix(const Matrix *m1, Matrix *m2) {
	if (m2 != m1)
		*m2 = *m1;
}

bool Api::equalMatrix(const Matrix *m1, const Matrix *m2) {
	if (!m1)
		return getMatrixType(m2) < 1;

	if (!m2)
		return getMatrixType(m1) < 1;

	return matrixEqual(*m1, *m2);
}

void Api::setIdentityMatrix(Matrix *matrix) {
	matrixIdentity(*matrix);
}

void Api::translateMatrix(Matrix *m, Fixed deltaH, Fixed deltaV) {
	if (m)
		matrixTranslate(*m, deltaH, deltaV);
}

void Api::scaleMatrix(Matrix *m, Fixed scaleX, Fixed scaleY, Fixed aboutX, Fixed aboutY) {
	if (m)
		matrixScale(*m, scaleX, scaleY, aboutX, aboutY);
}

void Api::skewMatrix(Matrix *m, Fixed skewX, Fixed skewY, Fixed aboutX, Fixed aboutY) {
	if (m)
		matrixSkew(*m, skewX, skewY, aboutX, aboutY);
}

OSErr Api::transformFixedPoints(const Matrix *m, Fixed *fpt, int32 count) {
	return (OSErr)QuickTime::transformPoints(*m, fpt, (uint)count);
}

OSErr Api::transformPoints(const Matrix *mp, Common::Point *pt1, int32 count) {
	OSErr error = kNoErr;

	// the points go one by one and the answer is the one of the last
	for (int32 i = 0; i < count; i++) {
		Fixed point[2] = {(Fixed)((uint32)(int32)pt1[i].x << 16), (Fixed)((uint32)(int32)pt1[i].y << 16)};
		error = (OSErr)QuickTime::transformPoints(*mp, point, 1);
		pt1[i].x = fixRound(point[0]);
		pt1[i].y = fixRound(point[1]);
	}

	return error;
}

bool Api::transformRect(const Matrix *m, Common::Rect *r, Fixed *fpp) {
	if (!isLegacy(_runtime.version()))
		return QuickTime::transformRect(*m, *r, fpp);

	// the corners are the rows of a matrix that the matrix multiplies
	const Fixed one = 0x40000000;
	Matrix corners;
	Matrix result;
	matrixIdentity(corners);
	corners.m[0][0] = (Fixed)((uint32)(uint16)r->left << 16);
	corners.m[0][1] = (Fixed)((uint32)(uint16)r->top << 16);
	corners.m[0][2] = one;
	corners.m[1][0] = (Fixed)((uint32)(uint16)r->right << 16);
	corners.m[1][1] = (Fixed)((uint32)(uint16)r->bottom << 16);
	corners.m[1][2] = one;
	matrixMultiply(result, corners, *m);
	r->left = (int16)(((uint32)result.m[0][0] + 0x8000u) >> 16);
	r->top = (int16)(((uint32)result.m[0][1] + 0x8000u) >> 16);
	r->right = (int16)(((uint32)result.m[1][0] + 0x8000u) >> 16);
	r->bottom = (int16)(((uint32)result.m[1][1] + 0x8000u) >> 16);
	return true;
}

bool Api::inverseMatrix(const Matrix *m, Matrix *im) {
	return matrixInverse(*m, *im) != 0;
}

void Api::concatMatrix(const Matrix *a, Matrix *b) {
	if (isLegacy(_runtime.version()))
		matrixMultiply(*b, *b, *a);
	else
		matrixConcat(*a, *b);
}

void Api::rectMatrix(Matrix *matrix, const Common::Rect *srcRect, const Common::Rect *dstRect) {
	matrixFromRects(*matrix, *srcRect, *dstRect);
}

void Api::mapMatrix(Matrix *matrix, const Common::Rect *fromRect, const Common::Rect *toRect) {
	matrixMap(*matrix, *fromRect, *toRect);
}

// ---- Sound.h and QuickTimeMusic.h: sound and music

namespace {

// The bytes that a header is looked at for, and a tune
const uint32 kHeaderLimit = 500000000;
const uint32 kTuneLimit = 9000000;

} // End of anonymous namespace

ComponentResult Api::naNewNoteChannel(NoteAllocator *na, const NoteRequest *noteRequest, NoteChannel *noteChannel) {
	QuickTimeModern::TuneNoteRequest request;
	request.polyphony = noteRequest->info.polyphony;
	request.synthesizerType = noteRequest->tone.synthesizerType;
	request.instrumentNumber = (uint32)noteRequest->tone.instrumentNumber;
	request.gmNumber = (uint32)noteRequest->tone.gmNumber;
	request.hasInstrumentName = !noteRequest->tone.instrumentName.empty();
	*noteChannel = na->openChannel(request);
	return kNoErr;
}

ComponentResult Api::naDisposeNoteChannel(NoteAllocator *na, NoteChannel noteChannel) {
	na->closeChannel(noteChannel);
	return kNoErr;
}

ComponentResult Api::naSetNoteChannelVolume(NoteAllocator *na, NoteChannel noteChannel, Fixed volume) {
	na->setVolume(noteChannel, volume);
	return kNoErr;
}

ComponentResult Api::naResetNoteChannel(NoteAllocator *na, NoteChannel noteChannel) {
	na->resetChannel(noteChannel);
	return kNoErr;
}

ComponentResult Api::naPlayNote(NoteAllocator *na, NoteChannel noteChannel, int32 pitch, int32 velocity) {
	na->playNote(noteChannel, (uint32)pitch, (uint32)velocity);
	return kNoErr;
}

ComponentResult Api::naSetController(NoteAllocator *na, NoteChannel noteChannel, int32 controllerNumber, int32 controllerValue) {
	na->setController(noteChannel, controllerNumber, controllerValue);
	return kNoErr;
}

ComponentResult Api::naSetKnob(NoteAllocator *na, NoteChannel noteChannel, int32 knobNumber, int32 knobValue) {
	na->setKnob(noteChannel, knobNumber, knobValue);
	return kNoErr;
}

ComponentResult Api::naSetInstrumentNumber(NoteAllocator *na, NoteChannel noteChannel, int32 instrumentNumber) {
	na->setInstrument(noteChannel, (uint32)instrumentNumber);
	return kNoErr;
}

ComponentResult Api::naSetNoteChannelBalance(NoteAllocator *na, NoteChannel noteChannel, int32 balance) {
	na->setBalance(noteChannel, balance);
	return kNoErr;
}

ComponentResult Api::tuneSetHeader(QuickTimeModern::TunePlayer *tp, const byte *header) {
	return tuneSetHeaderWithSize(tp, header, QuickTimeModern::tuneSize(header, kHeaderLimit));
}

ComponentResult Api::tuneGetIndexedNoteChannel(QuickTimeModern::TunePlayer *tp, int32 i, NoteChannel *noteChannel) {
	if (noteChannel && i > 0 && (int32)tp->partCount() >= i)
		*noteChannel = tp->partChannel(i);

	return tp->partCount();
}

ComponentResult Api::tuneQueue(QuickTimeModern::TunePlayer *tp, const byte *tune, Fixed tuneRate, uint32 tuneStartPosition, uint32 tuneStopPosition, uint32 queueFlags) {
	const uint32 size = tune ? QuickTimeModern::tuneSize(tune, kTuneLimit) : 0;
	return tp->queue(tune, size, tuneRate, tuneStartPosition, tuneStopPosition, queueFlags) ? kNoErr : kTunePlayerFullErr;
}

ComponentResult Api::tuneGetStatus(QuickTimeModern::TunePlayer *tp, TuneStatus *status) {
	status->time = tp->currentTime();
	status->queueCount = (int16)tp->queueCount();
	status->queueSpots = (int16)tp->queueSpots();
	status->queueTime = tp->queueTime();
	return kNoErr;
}

ComponentResult Api::tuneStop(QuickTimeModern::TunePlayer *tp, int32 stopFlags) {
	tp->stop(stopFlags == 0);
	return kNoErr;
}

ComponentResult Api::tuneSetVolume(QuickTimeModern::TunePlayer *tp, Fixed volume) {
	tp->setVolume(volume);
	return kNoErr;
}

ComponentResult Api::tuneGetVolume(QuickTimeModern::TunePlayer *tp) {
	return tp->volume();
}

ComponentResult Api::tuneSetBalance(QuickTimeModern::TunePlayer *tp, int32 balance) {
	tp->setBalance(balance);
	return kNoErr;
}

ComponentResult Api::tuneSetHeaderWithSize(QuickTimeModern::TunePlayer *tp, const byte *header, uint32 size) {
	return tp->setHeader(header, size) ? kNoErr : kTuneParseErr;
}

// ---- QuickTimeVR.h: QuickTime VR

static const OSErr kInvalidInstance = -2202;
static const OSErr kMissingValue = -2202;
static const OSErr kBadParameter = -50;
static const OSErr kCouldNotGetInstance = -30540;
static const OSType kUnknownNodeType = MKTAG('?', '?', '?', '?');

// The bits of a property number that name the property: the other one asks for its default.
static const uint32 kPropertyKindMask = 0x4FFFFFFFu;

// The transition that QuickTime VR has is the swing of a panorama.
static const uint32 kTransitionSwing = 1;

// The tracks of a movie that QuickTime VR looks for are of a media type and enabled.
static const uint32 kTracksOfMediaType = 1 | 4;

// A kind of value that the SDK has no number for is turned into one that the player refuses.
static QuickTimeVr::ViewKind toViewKind(uint16 kind) {
	switch (kind) {
	case QuickTimeVr::kViewPan:
	case QuickTimeVr::kViewTilt:
	case QuickTimeVr::kViewFieldOfView:
	case QuickTimeVr::kViewCenterH:
	case QuickTimeVr::kViewCenterV:
		return (QuickTimeVr::ViewKind)kind;
	default:
		return (QuickTimeVr::ViewKind)3;
	}
}

static QuickTimeVr::ImagingMode toImagingMode(uint32 mode) {
	if (mode <= QuickTimeVr::kImagingMotion || mode == QuickTimeVr::kImagingAll)
		return (QuickTimeVr::ImagingMode)mode;

	return (QuickTimeVr::ImagingMode)99;
}

// The parameters of a view that have a value to read or to write.
static bool takesValue(uint32 viewParameter) {
	switch (viewParameter) {
	case QuickTimeVr::kParameterPan:
	case QuickTimeVr::kParameterTilt:
	case QuickTimeVr::kParameterFieldOfView:
	case QuickTimeVr::kParameterCenter:
	case QuickTimeVr::kParameterHotSpotsVisible:
		return true;
	default:
		return false;
	}
}

Track *Api::qtvrGetQTVRTrack(Movie *theMovie, int32 index) {
	if (!theMovie)
		return nullptr;

	Track *track = theMovie->trackOfType(index, MKTAG('q', 't', 'v', 'r'), kTracksOfMediaType);
	if (track)
		return track;

	track = theMovie->trackOfType(1, MKTAG('S', 'T', 'p', 'n'), kTracksOfMediaType);
	if (track)
		return track;

	// A movie of the first format names its controller in the user data.
	byte controller[4];
	if (theMovie->userData().itemValue(MKTAG('c', 't', 'y', 'p'), 0, controller, 4) == kNoErr && memcmp(controller, "stna", 4) == 0)
		return theMovie->trackOfType(1, MKTAG('v', 'i', 'd', 'e'), kTracksOfMediaType);

	return nullptr;
}

OSErr Api::qtvrGetQTVRInstance(QuickTimeVr::Player **qtvr, Track *qtvrTrack, Movie *mc) {
	if (!qtvr)
		return kInvalidInstance;

	*qtvr = nullptr;
	if (!qtvrTrack || !mc)
		return kInvalidInstance;

	QuickTimeVr::Player *player = mc->vr();
	if (!player)
		return kCouldNotGetInstance;

	*qtvr = player;
	return kNoErr;
}

OSErr Api::qtvrSetViewParameter(QuickTimeVr::Player *qtvr, uint32 viewParameter, void *value, uint32 flagsIn) {
	if (!qtvr)
		return kInvalidInstance;

	float x = 0.0f;
	float y = 0.0f;

	switch (viewParameter) {
	case QuickTimeVr::kParameterCenter:
		if (!value)
			return kMissingValue;

		x = static_cast<const QTVRFloatPoint *>(value)->x;
		y = static_cast<const QTVRFloatPoint *>(value)->y;
		break;
	case QuickTimeVr::kParameterPan:
	case QuickTimeVr::kParameterTilt:
	case QuickTimeVr::kParameterFieldOfView:
		if (!value)
			return kMissingValue;

		x = *static_cast<const float *>(value);
		break;
	case QuickTimeVr::kParameterHotSpotsVisible:
		// The flag is the value itself, not a pointer to it.
		x = (uint8)(uintptr)value != 0 ? 1.0f : 0.0f;
		break;
	default:
		break;
	}

	return (OSErr)qtvr->setViewParameter(viewParameter, x, y, flagsIn);
}

OSErr Api::qtvrGetViewParameter(QuickTimeVr::Player *qtvr, uint32 viewParameter, void *value, uint32 flagsIn, uint32 *flagsOut) {
	if (!qtvr)
		return kInvalidInstance;

	if (flagsOut)
		*flagsOut = 0;

	if (!value && takesValue(viewParameter))
		return kMissingValue;

	float x = 0.0f;
	float y = 0.0f;
	uint32 answered = 0;
	const int32 error = qtvr->getViewParameter(viewParameter, flagsIn, x, y, answered);

	if (flagsOut)
		*flagsOut = answered;

	if (error != QuickTimeVr::kErrNone)
		return (OSErr)error;

	// Only an object has a centre of the view.
	if (viewParameter == QuickTimeVr::kParameterCenter && qtvr->nodeType(QuickTimeVr::kNodeIdCurrent) != QuickTimeVr::kNodeObject)
		return (OSErr)QuickTimeVr::kErrUnimplemented;

	if (viewParameter == QuickTimeVr::kParameterCenter) {
		static_cast<QTVRFloatPoint *>(value)->x = x;
		static_cast<QTVRFloatPoint *>(value)->y = y;
	} else if (viewParameter == QuickTimeVr::kParameterHotSpotsVisible) {
		*static_cast<byte *>(value) = x != 0.0f ? 1 : 0;
	} else {
		*static_cast<float *>(value) = x;
	}

	return kNoErr;
}

OSErr Api::qtvrSetPanAngle(QuickTimeVr::Player *qtvr, float panAngle) {
	return qtvr ? (OSErr)qtvr->setPan(panAngle) : kInvalidInstance;
}

float Api::qtvrGetPanAngle(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->pan() : 0.0f;
}

OSErr Api::qtvrSetTiltAngle(QuickTimeVr::Player *qtvr, float tiltAngle) {
	return qtvr ? (OSErr)qtvr->setTilt(tiltAngle) : kInvalidInstance;
}

float Api::qtvrGetTiltAngle(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->tilt() : 0.0f;
}

OSErr Api::qtvrSetFieldOfView(QuickTimeVr::Player *qtvr, float fieldOfView) {
	return qtvr ? (OSErr)qtvr->setFieldOfView(fieldOfView) : kInvalidInstance;
}

float Api::qtvrGetFieldOfView(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->fieldOfView() : 0.0f;
}

OSErr Api::qtvrShowDefaultView(QuickTimeVr::Player *qtvr) {
	return qtvr ? (OSErr)qtvr->showDefaultView() : kInvalidInstance;
}

OSErr Api::qtvrSetViewCenter(QuickTimeVr::Player *qtvr, const QTVRFloatPoint *viewCenter) {
	if (!qtvr)
		return kInvalidInstance;

	return viewCenter ? (OSErr)qtvr->setViewCenter(viewCenter->x, viewCenter->y) : kBadParameter;
}

OSErr Api::qtvrGetViewCenter(QuickTimeVr::Player *qtvr, QTVRFloatPoint *viewCenter) {
	if (!qtvr)
		return kInvalidInstance;

	// Only an object has a centre of the view.
	if (qtvr->nodeType(QuickTimeVr::kNodeIdCurrent) != QuickTimeVr::kNodeObject)
		return (OSErr)QuickTimeVr::kErrUnimplemented;

	if (!viewCenter)
		return kBadParameter;

	qtvr->getViewCenter(viewCenter->x, viewCenter->y);
	return kNoErr;
}

OSErr Api::qtvrNudge(QuickTimeVr::Player *qtvr, uint32 direction) {
	return qtvr ? (OSErr)qtvr->nudge((int)direction) : kInvalidInstance;
}

OSErr Api::qtvrGoToNodeID(QuickTimeVr::Player *qtvr, uint32 nodeID) {
	return qtvr ? (OSErr)qtvr->goToNode(nodeID, 0, nullptr) : kInvalidInstance;
}

uint32 Api::qtvrGetCurrentNodeID(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->nodeId() : 0;
}

OSType Api::qtvrGetNodeType(QuickTimeVr::Player *qtvr, uint32 nodeID) {
	if (!qtvr)
		return kUnknownNodeType;

	const OSType type = qtvr->nodeType(nodeID);
	return type ? type : kUnknownNodeType;
}

OSErr Api::qtvrPtToHotSpotID(QuickTimeVr::Player *qtvr, const Common::Point &pt, uint32 *hotSpotID) {
	if (!qtvr)
		return kInvalidInstance;

	const uint32 id = qtvr->hotSpotAt(pt);
	if (hotSpotID)
		*hotSpotID = id;

	return kNoErr;
}

OSErr Api::qtvrGetHotSpotType(QuickTimeVr::Player *qtvr, uint32 hotSpotID, OSType *hotSpotType) {
	if (!qtvr)
		return kInvalidInstance;

	if (hotSpotID == 0)
		return (OSErr)QuickTimeVr::kErrBadHotSpot;

	if (hotSpotType)
		*hotSpotType = qtvr->hotSpotType(hotSpotID);

	return kNoErr;
}

OSErr Api::qtvrTriggerHotSpot(QuickTimeVr::Player *qtvr, uint32 hotSpotID) {
	return qtvr ? (OSErr)qtvr->triggerHotSpot(hotSpotID) : kInvalidInstance;
}

OSErr Api::qtvrEnableHotSpot(QuickTimeVr::Player *qtvr, uint32 enableFlag, uint32 hotSpotValue, bool enable) {
	return qtvr ? (OSErr)qtvr->enableHotSpot(enableFlag, hotSpotValue, enable) : kInvalidInstance;
}

uint32 Api::qtvrGetVisibleHotSpots(QuickTimeVr::Player *qtvr, Common::Array<uint32> &hotSpots) {
	hotSpots.clear();
	if (!qtvr || qtvr->visibleHotSpots(hotSpots) != QuickTimeVr::kErrNone) {
		hotSpots.clear();
		return 0;
	}

	return hotSpots.size();
}

OSErr Api::qtvrGetHotSpotRegion(QuickTimeVr::Player *qtvr, uint32 hotSpotID, Region &hotSpotRegion) {
	return qtvr ? (OSErr)qtvr->hotSpotRegion(hotSpotID, hotSpotRegion) : kInvalidInstance;
}

OSErr Api::qtvrSetFrameRate(QuickTimeVr::Player *qtvr, float rate) {
	return qtvr ? (OSErr)qtvr->setFrameRate(rate) : kInvalidInstance;
}

float Api::qtvrGetFrameRate(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->frameRate() : 0.0f;
}

OSErr Api::qtvrSetViewRate(QuickTimeVr::Player *qtvr, float rate) {
	return qtvr ? (OSErr)qtvr->setViewRate(rate) : kInvalidInstance;
}

float Api::qtvrGetViewRate(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->viewRate() : 0.0f;
}

OSErr Api::qtvrSetViewCurrentTime(QuickTimeVr::Player *qtvr, TimeValue time) {
	return qtvr ? (OSErr)qtvr->setViewCurrentTime(time) : kInvalidInstance;
}

TimeValue Api::qtvrGetViewCurrentTime(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->viewCurrentTime() : 0;
}

TimeValue Api::qtvrGetCurrentViewDuration(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->currentViewDuration() : 0;
}

OSErr Api::qtvrSetViewState(QuickTimeVr::Player *qtvr, uint32 viewStateType, uint16 state) {
	return qtvr ? (OSErr)qtvr->setViewState(viewStateType, state) : kInvalidInstance;
}

OSErr Api::qtvrGetViewState(QuickTimeVr::Player *qtvr, uint32 viewStateType, uint16 *state) {
	if (!qtvr)
		return kInvalidInstance;

	uint16 value = 0;
	const int32 error = qtvr->getViewState(viewStateType, value);

	if (error == QuickTimeVr::kErrNone && state)
		*state = value;

	return (OSErr)error;
}

uint16 Api::qtvrGetViewStateCount(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->viewStateCount() : 0;
}

OSErr Api::qtvrSetAnimationSetting(QuickTimeVr::Player *qtvr, uint32 setting, bool enable) {
	return qtvr ? (OSErr)qtvr->setAnimationSetting((int)setting, enable) : kInvalidInstance;
}

OSErr Api::qtvrGetAnimationSetting(QuickTimeVr::Player *qtvr, uint32 setting, bool *enable) {
	if (!qtvr)
		return kInvalidInstance;

	bool value = false;
	const int32 error = qtvr->getAnimationSetting((int)setting, value);

	if (error == QuickTimeVr::kErrNone && enable)
		*enable = value;

	return (OSErr)error;
}

OSErr Api::qtvrEnableFrameAnimation(QuickTimeVr::Player *qtvr, bool enable) {
	return qtvr ? (OSErr)qtvr->enableFrameAnimation(enable) : kInvalidInstance;
}

bool Api::qtvrGetFrameAnimation(QuickTimeVr::Player *qtvr) {
	return qtvr && qtvr->frameAnimation();
}

OSErr Api::qtvrEnableViewAnimation(QuickTimeVr::Player *qtvr, bool enable) {
	return qtvr ? (OSErr)qtvr->enableViewAnimation(enable) : kInvalidInstance;
}

bool Api::qtvrGetViewAnimation(QuickTimeVr::Player *qtvr) {
	return qtvr && qtvr->viewAnimation();
}

OSErr Api::qtvrSetImagingProperty(QuickTimeVr::Player *qtvr, uint32 imagingMode, uint32 imagingProperty, int32 propertyValue) {
	if (!qtvr)
		return kInvalidInstance;

	return (OSErr)qtvr->setImagingProperty(toImagingMode(imagingMode), static_cast<QuickTimeVr::ImagingProperty>(imagingProperty), propertyValue);
}

OSErr Api::qtvrUpdate(QuickTimeVr::Player *qtvr, uint32 imagingMode) {
	return qtvr ? (OSErr)qtvr->update(toImagingMode(imagingMode)) : kInvalidInstance;
}

OSErr Api::qtvrSetTransitionProperty(QuickTimeVr::Player *qtvr, uint32 transitionType, uint32 transitionProperty, int32 transitionValue) {
	if (!qtvr)
		return kInvalidInstance;

	// Only the swing of a panorama is a transition.
	if (transitionType != kTransitionSwing)
		return kNoErr;

	return (OSErr)qtvr->setTransitionProperty(transitionProperty, transitionValue);
}

OSErr Api::qtvrEnableTransition(QuickTimeVr::Player *qtvr, uint32 transitionType, bool enable) {
	if (!qtvr)
		return kInvalidInstance;

	if (transitionType != kTransitionSwing)
		return kNoErr;

	return (OSErr)qtvr->enableTransition(enable);
}

OSErr Api::qtvrSetAngularUnits(QuickTimeVr::Player *qtvr, uint32 units) {
	if (!qtvr)
		return kBadParameter;

	qtvr->setAngularUnits(units == 0 ? QuickTimeVr::kUnitsDegrees : QuickTimeVr::kUnitsRadians);
	return kNoErr;
}

uint32 Api::qtvrGetAngularUnits(QuickTimeVr::Player *qtvr) {
	return qtvr ? (uint32)qtvr->angularUnits() : (uint32)-1;
}

OSErr Api::qtvrPtToAngles(QuickTimeVr::Player *qtvr, const Common::Point &pt, float *panAngle, float *tiltAngle) {
	if (!qtvr)
		return kInvalidInstance;

	float pan = 0.0f;
	float tilt = 0.0f;
	if (!qtvr->pointToAngles(pt, pan, tilt))
		return (OSErr)QuickTimeVr::kErrUnimplemented;

	if (panAngle)
		*panAngle = pan;

	if (tiltAngle)
		*tiltAngle = tilt;

	return kNoErr;
}

OSErr Api::qtvrWrapAndConstrain(QuickTimeVr::Player *qtvr, int16 kind, float value, float *result) {
	if (!qtvr)
		return kInvalidInstance;

	if (!result)
		return kBadParameter;

	float wrapped = 0.0f;
	const int32 error = qtvr->wrapAndConstrain(toViewKind((uint16)kind), value, wrapped);

	if (error == QuickTimeVr::kErrNone || error == QuickTimeVr::kErrConstrained)
		*result = wrapped;

	return (OSErr)error;
}

OSErr Api::qtvrSetInteractionProperty(QuickTimeVr::Player *qtvr, uint32 property, void *value) {
	if (!qtvr)
		return kInvalidInstance;

	const uint32 kind = property & kPropertyKindMask;
	const bool restoresDefault = (property & QuickTimeVr::kInteractionRestoreDefault) != 0;
	double number = 0.0;

	if (kind == QuickTimeVr::kInteractionMouseMotionScale && !restoresDefault) {
		if (!value)
			return kBadParameter;

		number = *static_cast<const float *>(value);
	} else if (kind == QuickTimeVr::kInteractionClickTimeout) {
		number = (uint32)(uintptr)value;
	} else {
		number = (int32)(intptr)value;
	}

	return (OSErr)qtvr->setInteractionProperty(property, number);
}

OSErr Api::qtvrGetInteractionProperty(QuickTimeVr::Player *qtvr, uint32 property, void *value) {
	if (!qtvr)
		return kInvalidInstance;

	if (!value)
		return kBadParameter;

	const uint32 kind = property & kPropertyKindMask;
	double number = 0.0;
	const int32 error = qtvr->getInteractionProperty(property, number);

	// The first release reads the hysteresis of an object and answers a parameter error all the same.
	if (error != QuickTimeVr::kErrNone && !(error == QuickTimeVr::kErrParam && kind == QuickTimeVr::kInteractionHysteresis))
		return (OSErr)error;

	switch (kind) {
	case QuickTimeVr::kInteractionHysteresis:
		*static_cast<int16 *>(value) = (int16)number;
		break;
	case QuickTimeVr::kInteractionClickTimeout:
		*static_cast<uint32 *>(value) = (uint32)number;
		break;
	case QuickTimeVr::kInteractionTranslateOnMouseDown:
		*static_cast<byte *>(value) = number != 0.0 ? 1 : 0;
		break;
	case QuickTimeVr::kInteractionMouseMotionScale:
		*static_cast<float *>(value) = (float)number;
		break;
	default:
		*static_cast<int32 *>(value) = (int32)number;
		break;
	}

	return (OSErr)error;
}

OSErr Api::qtvrGetViewingLimits(QuickTimeVr::Player *qtvr, uint16 kind, float *minValue, float *maxValue) {
	if (!qtvr)
		return kInvalidInstance;

	float low = 0.0f;
	float high = 0.0f;
	const int32 error = qtvr->getLimits(toViewKind(kind), low, high);

	if (error == QuickTimeVr::kErrNone) {
		if (minValue)
			*minValue = low;

		if (maxValue)
			*maxValue = high;
	}

	return (OSErr)error;
}

uint32 Api::qtvrGetConstraintStatus(QuickTimeVr::Player *qtvr) {
	return qtvr ? qtvr->constraintStatus() : 0;
}

OSErr Api::qtvrGetConstraints(QuickTimeVr::Player *qtvr, uint16 kind, float *minValue, float *maxValue) {
	if (!qtvr)
		return kInvalidInstance;

	float low = 0.0f;
	float high = 0.0f;
	const int32 error = qtvr->getConstraints(toViewKind(kind), low, high);

	if (error == QuickTimeVr::kErrNone) {
		if (minValue)
			*minValue = low;

		if (maxValue)
			*maxValue = high;
	}

	return (OSErr)error;
}

OSErr Api::qtvrSetConstraints(QuickTimeVr::Player *qtvr, uint16 kind, float minValue, float maxValue) {
	return qtvr ? (OSErr)qtvr->setConstraints(toViewKind(kind), minValue, maxValue) : kInvalidInstance;
}

} // End of namespace QuickTime

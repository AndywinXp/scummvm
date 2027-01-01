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

#ifndef VIDEO_QUICKTIME_API_H
#define VIDEO_QUICKTIME_API_H

#include "video/quicktime/runtime.h"

namespace QuickTimeModern {
class TimeBase;
class TunePlayer;
class TuneSink;
} // End of namespace QuickTimeModern

namespace QuickTime {

struct CodecInfo;
struct McFilterBinding;

typedef int16 OSErr;

/**
 * The media of a track is the track: Track has the calls of the media that the SDK reaches through
 * GetTrackMedia().
 */
typedef Track Media;

/** The time base of a movie: it exists from QuickTime 3 onwards. */
typedef QuickTimeModern::TimeBase TimeBase;

/** A time of the SDK: a value in a time scale, relative to a time base or to none. */
struct TimeRecord {
	int64 value;
	TimeScale scale;
	const TimeBase *base;
	TimeRecord() : value(0), scale(0), base(nullptr) {}
};

/**
 * The calls of the QuickTime SDK under the names of its headers, spelled as ScummVM spells a
 * method (GetMovieDuration is getMovieDuration). A game that calls QuickTime replaces each call
 * with the one here; Runtime::api() gives the object. The handles of the SDK (Movie, Track, Media,
 * Component, ComponentInstance) are the pointers of the library.
 *
 * The calls are in the order of the headers of the SDK, in one section for each header. A call that
 * a release does not have says so; a call without a note is in every release.
 */
class Api {
public:
	explicit Api(Runtime &runtime) : _runtime(runtime) {}
	~Api();

	Runtime &runtime() { return _runtime; }

	// ---- Movies.h: movies, time and playback

	OSErr getMoviesError();
	void clearMoviesStickyError();
	OSErr getMoviesStickyError();
	void moviesTask(Movie *theMovie, int32 maxMilliSecToUse);
	OSErr prerollMovie(Movie *theMovie, TimeValue time, Fixed rate);
	void setMovieActive(Movie *theMovie, bool active);
	bool getMovieActive(Movie *theMovie);

	// From QuickTime 3 onwards:
	void startMovie(Movie *theMovie);
	void stopMovie(Movie *theMovie);
	void goToBeginningOfMovie(Movie *theMovie);
	void goToEndOfMovie(Movie *theMovie);
	bool isMovieDone(Movie *theMovie);
	bool getMoviePreviewMode(Movie *theMovie);
	void setMoviePreviewMode(Movie *theMovie, bool usePreview);
	void showMoviePoster(Movie *theMovie);
	void playMoviePreview(Movie *theMovie, bool (*callOutProc)(void *refCon), void *refCon);

	// The time base is the movie's own, the movie owns it. From QuickTime 3 onwards:
	TimeBase *getMovieTimeBase(Movie *theMovie);
	void getMovieNaturalBoundsRect(Movie *theMovie, Common::Rect *naturalBounds);

	// The pictures are ones that the caller frees and deletes.
	Graphics::Surface *getMoviePict(Movie *theMovie, TimeValue time);
	Graphics::Surface *getMoviePosterPict(Movie *theMovie);

	OSErr updateMovie(Movie *theMovie);

	void getMovieBox(Movie *theMovie, Common::Rect *boxRect);
	void setMovieBox(Movie *theMovie, const Common::Rect *boxRect);

	// The regions belong to the movie, they are not copies to dispose. From QuickTime 3 onwards:
	const Region *getMovieDisplayClipRgn(Movie *theMovie);
	void setMovieDisplayClipRgn(Movie *theMovie, const Region *theClip);
	const Region *getMovieClipRgn(Movie *theMovie);
	void setMovieClipRgn(Movie *theMovie, const Region *theClip);

	void disposeMovie(Movie *theMovie);
	uint32 getMovieCreationTime(Movie *theMovie);
	uint32 getMovieModificationTime(Movie *theMovie);
	TimeScale getMovieTimeScale(Movie *theMovie);
	TimeValue getMovieDuration(Movie *theMovie);

	// From QuickTime 3 onwards:
	Fixed getMovieRate(Movie *theMovie);
	void setMovieRate(Movie *theMovie, Fixed rate);

	Fixed getMoviePreferredRate(Movie *theMovie);
	int16 getMoviePreferredVolume(Movie *theMovie);

	// From QuickTime 3 onwards:
	void setMoviePreferredRate(Movie *theMovie, Fixed rate);
	void setMoviePreferredVolume(Movie *theMovie, int16 volume);
	int16 getMovieVolume(Movie *theMovie);
	void setMovieVolume(Movie *theMovie, int16 volume);
	/** The library keeps the matrix from QuickTime 3 onwards only. */
	void getMovieMatrix(Movie *theMovie, Matrix *matrix);
	void setMovieMatrix(Movie *theMovie, const Matrix *matrix);
	void getMoviePreviewTime(Movie *theMovie, TimeValue *previewTime, TimeValue *previewDuration);
	void setMoviePreviewTime(Movie *theMovie, TimeValue previewTime, TimeValue previewDuration);

	TimeValue getMoviePosterTime(Movie *theMovie);

	// From QuickTime 3 onwards:
	void setMoviePosterTime(Movie *theMovie, TimeValue posterTime);

	void getMovieSelection(Movie *theMovie, TimeValue *selectionTime, TimeValue *selectionDuration);

	// From QuickTime 3 onwards:
	void setMovieSelection(Movie *theMovie, TimeValue selectionTime, TimeValue selectionDuration);
	void setMovieActiveSegment(Movie *theMovie, TimeValue startTime, TimeValue duration);

	void getMovieActiveSegment(Movie *theMovie, TimeValue *startTime, TimeValue *duration);
	TimeValue getMovieTime(Movie *theMovie, TimeRecord *currentTime);

	// From QuickTime 3 onwards:
	void setMovieTime(Movie *theMovie, const TimeRecord *newTime);
	void setMovieTimeValue(Movie *theMovie, TimeValue newTime);

	/**
	 * Only QuickTime 3 and later answer. The search looks at the tracks that are enabled and have a handler,
	 * those of one of the media types or with one of the characteristics, all of them for none.
	 */
	void getMovieNextInterestingTime(Movie *theMovie, int16 interestingTimeFlags, int16 numMediaTypes, const OSType *whichMediaTypes, TimeValue time, Fixed rate, TimeValue *interestingTime, TimeValue *interestingDuration);

	UserDataView getMovieUserData(Movie *theMovie);
	int32 getMovieTrackCount(Movie *theMovie);

	// From QuickTime 3 onwards:
	Track *getMovieTrack(Movie *theMovie, int32 trackID);

	Track *getMovieIndTrack(Movie *theMovie, int32 index);

	/** Not in QuickTime 1.1. */
	Track *getMovieIndTrackType(Movie *theMovie, int32 index, OSType trackType, int32 flags);

	bool ptInMovie(Movie *theMovie, Common::Point pt);

	// From QuickTime 3 onwards:
	void setMovieLanguage(Movie *theMovie, int32 language);

	void setMoviePlayHints(Movie *theMovie, int32 flags, int32 flagsMask);

	/** QuickTime 1.1 and 2 have no track of the first problem to give. */
	ComponentResult getMovieStatus(Movie *theMovie, Track **firstProblemTrack);

	// The time bases of the movies: the calls on a time base come after the calls on a movie. From QuickTime 3 onwards:
	TimeValue getTimeBaseTime(TimeBase *tb, TimeScale s, TimeRecord *tr);
	void setTimeBaseTime(TimeBase *tb, const TimeRecord *tr);
	void setTimeBaseValue(TimeBase *tb, TimeValue t, TimeScale s);
	Fixed getTimeBaseRate(TimeBase *tb);
	void setTimeBaseRate(TimeBase *tb, Fixed r);
	TimeValue getTimeBaseStartTime(TimeBase *tb, TimeScale s, TimeRecord *tr);
	void setTimeBaseStartTime(TimeBase *tb, const TimeRecord *tr);
	TimeValue getTimeBaseStopTime(TimeBase *tb, TimeScale s, TimeRecord *tr);
	void setTimeBaseStopTime(TimeBase *tb, const TimeRecord *tr);
	int32 getTimeBaseFlags(TimeBase *tb);
	void setTimeBaseFlags(TimeBase *tb, int32 timeBaseFlags);
	void setTimeBaseMasterTimeBase(TimeBase *slave, TimeBase *master, const TimeRecord *slaveZero);
	TimeBase *getTimeBaseMasterTimeBase(TimeBase *tb);
	void convertTime(TimeRecord *inout, TimeBase *newBase);
	void convertTimeScale(TimeRecord *inout, TimeScale newScale);
	void addTime(TimeRecord *dst, const TimeRecord *src);
	void subtractTime(TimeRecord *dst, const TimeRecord *src);
	int32 getTimeBaseStatus(TimeBase *tb, TimeRecord *unpinnedTime);
	Fixed getTimeBaseEffectiveRate(TimeBase *tb);

	// The UserData of the SDK is the UserDataView that getMovieUserData and getTrackUserData give; an empty view is a UserData
	// that is not there. The items cannot be changed: the library has no call that adds, removes or sets one.
	// The size of an item is the size of the array, where QuickTime 1.1 and 2 give it through an extra parameter.
	OSErr getUserData(const UserDataView &theUserData, Common::Array<byte> *data, OSType udType, int32 index);
	int16 countUserDataType(const UserDataView &theUserData, OSType udType);
	OSType getNextUserDataType(const UserDataView &theUserData, OSType udType);

	/** Not in QuickTime 1.1 and 2: it answers a parameter error. */
	OSErr getUserDataItem(const UserDataView &theUserData, void *data, int32 size, OSType udType, int32 index);

	OSErr getUserDataText(const UserDataView &theUserData, Common::Array<byte> *data, OSType udType, int32 index, int16 itlRegionTag);

	// ---- Movies.h: tracks and media

	// QuickTime 1.1 has none of these calls. A track and its media are the same object.

	// From QuickTime 2 onwards:
	Graphics::Surface *getTrackPict(Track *track, TimeValue time); // The caller frees and deletes it. QuickTime 2: only tracks of video.
	bool getTrackEnabled(Track *track);
	void setTrackEnabled(Track *track, bool isEnabled);
	void getTrackMatrix(Track *track, Matrix *matrix);
	void getTrackDimensions(Track *track, Fixed *width, Fixed *height);
	Media *getTrackMedia(Track *track);
	Track *getMediaTrack(Media *media);
	TimeScale getMediaTimeScale(Media *media);
	int16 getMediaLanguage(Media *media);
	void getMediaSampleDescription(Media *media, int32 index, const SampleDescription **description);

	// Gives one sample at a time, whatever maxNumberOfSamples says.
	OSErr getMediaSample(Media *media, Common::Array<byte> *dataOut, int32 maxSizeToGrow, int32 *size, TimeValue time, TimeValue *sampleTime,
		TimeValue *durationPerSample, const SampleDescription **sampleDescription, int32 *sampleDescriptionIndex, int32 maxNumberOfSamples,
		int32 *numberOfSamples, int16 *sampleFlags);
	TimeValue trackTimeToMediaTime(TimeValue value, Track *track);
	bool ptInTrack(Track *track, const Common::Point &pt);

	// From QuickTime 3 onwards:
	Region *getTrackClipRgn(Track *track); // A copy, 0 for a track without a clip; the caller deletes it.
	void setTrackClipRgn(Track *track, const Region *clip);
	bool getTrackMatte(Track *track, Common::Rect *bounds, Common::Array<byte> *alpha); // One byte for each pixel, 255 shows the picture.
	void setTrackMatte(Track *track, const Common::Rect &bounds, const Common::Array<byte> &alpha);
	uint32 getTrackID(Track *track);
	int32 getTrackUsage(Track *track);
	void setTrackUsage(Track *track, int32 usage);
	TimeValue getTrackDuration(Track *track);
	TimeValue getTrackOffset(Track *track);
	int16 getTrackLayer(Track *track);
	void setTrackLayer(Track *track, int16 layer);
	Track *getTrackAlternate(Track *track);
	int16 getTrackVolume(Track *track);
	void setTrackVolume(Track *track, int16 volume);
	void setTrackMatrix(Track *track, const Matrix *matrix);
	void setTrackDimensions(Track *track, Fixed width, Fixed height);
	UserDataView getTrackUserData(Track *track);
	TimeValue getMediaDuration(Media *media);
	int16 getMediaQuality(Media *media);
	int32 getMediaSampleDescriptionCount(Media *media);
	int32 getMediaSampleCount(Media *media);
	int32 getMediaSyncSampleCount(Media *media);
	void sampleNumToMediaTime(Media *media, int32 logicalSampleNum, TimeValue *sampleTime, TimeValue *sampleDuration);
	void mediaTimeToSampleNum(Media *media, TimeValue time, int32 *sampleNum, TimeValue *sampleTime, TimeValue *sampleDuration);
	// Gives one sample at a time, whatever maxNumberOfSamples says.
	OSErr getMediaSampleReference(Media *media, int32 *dataOffset, int32 *size, TimeValue time, TimeValue *sampleTime, TimeValue *durationPerSample,
		const SampleDescription **sampleDescription, int32 *sampleDescriptionIndex, int32 maxNumberOfSamples, int32 *numberOfSamples,
		int16 *sampleFlags);
	Track *getTrackReference(Track *track, OSType trackReferenceType, int32 index);
	OSType getNextTrackReferenceType(Track *track, OSType trackReferenceType);
	int32 getTrackReferenceCount(Track *track, OSType trackReferenceType);

	// ---- Movies.h: the standard movie controller (MC)

	// The window, port and position parameters of the SDK are left out: the library has no windows.

	// What a controller made by newMovieController does with the rectangle of the movie and with the flags
	// mcTopLeftMovie and mcScaleMovieToFit is left to the host: the bar stays under the picture of the movie.
	enum McControllerFlag {
		kMcTopLeftMovie = 1 << 0,
		kMcScaleMovieToFit = 1 << 1,
		kMcWithBadge = 1 << 2,
		kMcNotVisible = 1 << 3,
		kMcWithFrame = 1 << 4
	};

	/** The instance of the controller with the movie in it, or null; the error is the one of getMoviesError(). */
	ComponentInstance *newMovieController(Movie *theMovie, const Common::Rect &movieRect, int32 someFlags);
	void disposeMovieController(ComponentInstance *mc);

	ComponentResult mcSetMovie(ComponentInstance *mc, Movie *movie);
	Movie *mcGetMovie(ComponentInstance *mc);

	// From QuickTime 3 onwards:
	Movie *mcGetIndMovie(ComponentInstance *mc, int16 index);
	ComponentResult mcRemoveAllMovies(ComponentInstance *mc);
	ComponentResult mcRemoveAMovie(ComponentInstance *mc, Movie *movie);

	ComponentResult mcRemoveMovie(ComponentInstance *mc);

	// From QuickTime 3 onwards:
	ComponentResult mcIsPlayerEvent(ComponentInstance *mc, const Common::Event &event);

	// QuickTime 1.1 and 2 only; the parameters are those of the Windows message:
	ComponentResult mcIsPlayerMessage(ComponentInstance *mc, uint32 message, uint32 wParam, int32 lParam);

	// The filter answers true to take the action over. In QuickTime 3 onwards it gets the action by
	// address and may change it; the one with a refCon gets the action by value.
	typedef bool (*McActionFilterProc)(ComponentInstance *mc, int16 *action, void *params);
	typedef bool (*McActionFilterWithRefConProc)(ComponentInstance *mc, int16 action, void *params, void *refCon);

	// From QuickTime 3 onwards:
	ComponentResult mcSetActionFilter(ComponentInstance *mc, McActionFilterProc filter);
	ComponentResult mcSetActionFilterWithRefCon(ComponentInstance *mc, McActionFilterWithRefConProc filter, void *refCon);

	// QuickTime 1.1 and 2 only:
	ComponentResult mcSetActionFilter(ComponentInstance *mc, McActionFilterWithRefConProc filter, void *refCon);


	/** The parameter of an action is the one that the controller of the release takes. */
	ComponentResult mcDoAction(ComponentInstance *mc, int16 action, void *params);

	ComponentResult mcSetVisible(ComponentInstance *mc, bool visible);
	ComponentResult mcGetVisible(ComponentInstance *mc);

	/** Only available from QuickTime 2 onwards. */
	ComponentResult mcMovieChanged(ComponentInstance *mc, Movie *movie);

	TimeValue mcGetCurrentTime(ComponentInstance *mc, TimeScale *scale);
	ComponentResult mcActivate(ComponentInstance *mc, bool activate);
	ComponentResult mcIdle(ComponentInstance *mc);

	/** In QuickTime 1.1 and 2 the parameters are the wParam and lParam of the key message. */
	ComponentResult mcKey(ComponentInstance *mc, int32 key, int32 modifiers);

	/** Only available from QuickTime 2 onwards. */
	ComponentResult mcClick(ComponentInstance *mc, const Common::Point &where, int32 when, int32 modifiers);

	ComponentResult mcGetControllerInfo(ComponentInstance *mc, int32 *mcInfoFlags);

	/** Only available from QuickTime 3 onwards. */
	ComponentResult mcPtInController(ComponentInstance *mc, const Common::Point &point, bool *inController);

	// The actions of mcDoAction
	enum McAction {
		kMcActionIdle = 1,
		kMcActionDraw = 2,
		kMcActionActivate = 3,
		kMcActionDeactivate = 4,
		kMcActionMouseDown = 5, // From QuickTime 2 onwards
		kMcActionKey = 6,
		kMcActionPlay = 8,
		kMcActionGoToTime = 12,
		kMcActionSetVolume = 14,
		kMcActionGetVolume = 15,
		kMcActionStep = 18,
		kMcActionSetLooping = 21,
		kMcActionGetLooping = 22,
		kMcActionSetLoopIsPalindrome = 23,
		kMcActionGetLoopIsPalindrome = 24,
		kMcActionSetGrowBoxBounds = 25,
		kMcActionControllerSizeChanged = 26,
		kMcActionSetSelectionBegin = 29,
		kMcActionSetSelectionDuration = 30,
		kMcActionSetKeysEnabled = 32,
		kMcActionGetKeysEnabled = 33,
		kMcActionSetPlaySelection = 34,
		kMcActionGetPlaySelection = 35,
		kMcActionSetUseBadge = 36,
		kMcActionGetUseBadge = 37,
		kMcActionSetFlags = 38,
		kMcActionGetFlags = 39,
		kMcActionSetPlayEveryFrame = 40,
		kMcActionGetPlayEveryFrame = 41,
		kMcActionGetPlayRate = 42,
		kMcActionBadgeClick = 44,
		kMcActionMovieClick = 45,
		kMcActionGetTimeSliderRect = 49, // From QuickTime 2 onwards
		kMcActionGetSelectionBegin = 53,
		kMcActionGetSelectionDuration = 54,

		// From QuickTime 3 onwards:
		kMcActionShowBalloon = 43,
		kMcActionSuspend = 46,
		kMcActionResume = 47,
		kMcActionSetControllerKeysEnabled = 48,
		kMcActionMovieEdited = 50,
		kMcActionGetDragEnabled = 51,
		kMcActionSetDragEnabled = 52,
		kMcActionPrerollAndPlay = 55,
		kMcActionGetCursorSettingEnabled = 56,
		kMcActionSetCursorSettingEnabled = 57,
		kMcActionSetColorTable = 58,
		kMcActionLinkToURL = 59,
		kMcActionCustomButtonClick = 60,
		kMcActionForceTimeTableUpdate = 61,
		kMcActionSetControllerTimeLimits = 62,
		kMcActionExecuteAllActionsForQTEvent = 63,
		kMcActionExecuteOneActionForQTEvent = 64,
		kMcActionAdjustCursor = 65,
		kMcActionUseTrackForTimeTable = 66,
		kMcActionClickAndHoldPoint = 67,
		kMcActionShowMessageString = 68,

		// From QuickTime 4 onwards:
		kMcActionShowStatusString = 69,
		kMcActionGetChapterTime = 71,
		kMcActionPerformActionList = 72,
		kMcActionEvaluateExpression = 73,
		kMcActionFetchParameterAs = 74,
		kMcActionGetNextURL = 76,
		kMcActionRestartAtTime = 79,
		kMcActionGetIndChapter = 80,
		kMcActionLinkToURLExtended = 81,

		// From QuickTime 5 onwards:
		kMcActionSetVolumeStep = 82,
		kMcActionEvaluateExpressionWithType = 89,
		kMcActionGetMovieActive = 92
	};

	// ---- Components.h: the Component Manager

	// A Component of the SDK is a ComponentID here, a ComponentInstance is the pointer of the library.

	/**
	 * The entry point is the component object, and name and info come in one ComponentInfo; the icon
	 * is not kept. global takes the registerComponentGlobal (1) and registerComponentAfterExisting (4)
	 * flags of the SDK. QuickTime 1.1 and 2 take two fixups in place of the names.
	 */
	ComponentID registerComponent(const ComponentDescription *cd, Component *componentEntryPoint, int16 global, const ComponentInfo &info);
	OSErr unregisterComponent(ComponentID aComponent);
	ComponentID findNextComponent(ComponentID aComponent, const ComponentDescription *looking);
	int32 countComponents(const ComponentDescription *looking);

	/** The name and the info come back as text; QuickTime 1.1 and 2 answer the description only. */
	OSErr getComponentInfo(ComponentID aComponent, ComponentDescription *cd, Common::String *componentName = nullptr, Common::String *componentInfo = nullptr);
	int32 getComponentListModSeed();

	/** Only available from QuickTime 3 onwards. */
	OSErr openAComponent(ComponentID aComponent, ComponentInstance **ci);
	ComponentInstance *openComponent(ComponentID aComponent);
	OSErr closeComponent(ComponentInstance *aComponentInstance);
	OSErr getComponentInstanceError(ComponentInstance *aComponentInstance);
	void setComponentInstanceError(ComponentInstance *aComponentInstance, OSErr theError);

	/** The storage is a pointer, not a Handle. */
	void *getComponentInstanceStorage(ComponentInstance *aComponentInstance);
	void setComponentInstanceStorage(ComponentInstance *aComponentInstance, void *theStorage);
	int32 countComponentInstances(ComponentID aComponent);

	/**
	 * Only available from QuickTime 3 onwards. The selector and the parameters are the ones of the
	 * ComponentParameters of the SDK.
	 */
	int32 delegateComponentCall(int16 selector, void *params, ComponentInstance *ci);
	OSErr setDefaultComponent(ComponentID aComponent, int16 flags);
	ComponentInstance *openDefaultComponent(OSType componentType, OSType componentSubType);

	/** Only available from QuickTime 3 onwards. */
	OSErr openADefaultComponent(OSType componentType, OSType componentSubType, ComponentInstance **ci);
	ComponentID captureComponent(ComponentID capturedComponent, ComponentID capturingComponent);
	OSErr uncaptureComponent(ComponentID aComponent);
	int32 componentFunctionImplemented(ComponentInstance *ci, int16 ftnNumber);
	int32 getComponentVersion(ComponentInstance *ci);

	// Only available from QuickTime 3 onwards:
	int32 componentSetTarget(ComponentInstance *ci, ComponentInstance *target);
	ComponentResult callComponentCanDo(ComponentInstance *ci, int16 ftnNumber);
	ComponentResult callComponentVersion(ComponentInstance *ci);
	ComponentResult callComponentRegister(ComponentInstance *ci);
	ComponentResult callComponentTarget(ComponentInstance *ci, ComponentInstance *target);
	ComponentResult callComponentUnregister(ComponentInstance *ci);

	// ---- ImageCompression.h: the Image Compression Manager

	// Only available from QuickTime 3 onwards:
	OSErr codecManagerVersion(int32 *version);
	OSErr getCodecInfo(CodecInfo *info, OSType cType, ComponentID codec);
	OSErr findCodec(OSType cType, ComponentID specCodec, ComponentID *compressor, ComponentID *decompressor);
	int16 qtGetPixelSize(OSType pixelFormat);

	/** Only available from QuickTime 4 onwards. */
	OSErr quadToQuadMatrix(const Fixed *source, const Fixed *dest, Matrix *map);

	// From QuickTime 3 onwards, except concatMatrix and transformRect:
	int16 getMatrixType(const Matrix *m);
	void copyMatrix(const Matrix *m1, Matrix *m2);
	bool equalMatrix(const Matrix *m1, const Matrix *m2);
	void setIdentityMatrix(Matrix *matrix);
	void translateMatrix(Matrix *m, Fixed deltaH, Fixed deltaV);
	void scaleMatrix(Matrix *m, Fixed scaleX, Fixed scaleY, Fixed aboutX, Fixed aboutY);
	void skewMatrix(Matrix *m, Fixed skewX, Fixed skewY, Fixed aboutX, Fixed aboutY);

	/** The points are pairs of Fixed numbers: horizontal first. */
	OSErr transformFixedPoints(const Matrix *m, Fixed *fpt, int32 count);
	OSErr transformPoints(const Matrix *mp, Common::Point *pt1, int32 count);

	/** QuickTime 1.1 and 2 answer nothing: the answer is true there. */
	bool transformRect(const Matrix *m, Common::Rect *r, Fixed *fpp);
	bool inverseMatrix(const Matrix *m, Matrix *im);
	void concatMatrix(const Matrix *a, Matrix *b);
	void rectMatrix(Matrix *matrix, const Common::Rect *srcRect, const Common::Rect *dstRect);
	void mapMatrix(Matrix *matrix, const Common::Rect *fromRect, const Common::Rect *toRect);

	// ---- Sound.h and QuickTimeMusic.h: sound and music

	// From QuickTime 3 onwards, the Note Allocator and the tune player. The Note Allocator is the
	// device that the notes play on and a note channel is the number that it gives: the channel 0,
	// which is what a request that no part could serve gets, takes every call and does nothing.
	typedef QuickTimeModern::TuneSink NoteAllocator;
	typedef uint32 NoteChannel;

	enum MusicError {
		kTunePlayerFullErr = (int32)0x8000F7DA,
		kTuneParseErr = (int32)0x8000F7D9
	};

	struct NoteRequestInfo {
		uint8 flags;
		uint8 reserved;
		int16 polyphony;
		Fixed typicalPolyphony;

		NoteRequestInfo() : flags(0), reserved(0), polyphony(0), typicalPolyphony(0) {}
	};

	struct ToneDescription {
		OSType synthesizerType;
		Common::String synthesizerName;
		Common::String instrumentName;
		int32 instrumentNumber;
		int32 gmNumber;

		ToneDescription() : synthesizerType(0), instrumentNumber(0), gmNumber(0) {}
	};

	struct NoteRequest {
		NoteRequestInfo info;
		ToneDescription tone;
	};

	// The pointers of the tune that plays are not in it: the player keeps a copy of the tune.
	struct TuneStatus {
		TimeValue time;
		int16 queueCount;
		int16 queueSpots;
		TimeValue queueTime;

		TuneStatus() : queueCount(0), queueSpots(0), queueTime(0) {
			time = 0;
		}
	};

	ComponentResult naNewNoteChannel(NoteAllocator *na, const NoteRequest *noteRequest, NoteChannel *noteChannel);
	ComponentResult naDisposeNoteChannel(NoteAllocator *na, NoteChannel noteChannel);
	ComponentResult naSetNoteChannelVolume(NoteAllocator *na, NoteChannel noteChannel, Fixed volume);
	ComponentResult naResetNoteChannel(NoteAllocator *na, NoteChannel noteChannel);
	ComponentResult naPlayNote(NoteAllocator *na, NoteChannel noteChannel, int32 pitch, int32 velocity);
	ComponentResult naSetController(NoteAllocator *na, NoteChannel noteChannel, int32 controllerNumber, int32 controllerValue);
	ComponentResult naSetKnob(NoteAllocator *na, NoteChannel noteChannel, int32 knobNumber, int32 knobValue);
	ComponentResult naSetInstrumentNumber(NoteAllocator *na, NoteChannel noteChannel, int32 instrumentNumber);
	ComponentResult naSetNoteChannelBalance(NoteAllocator *na, NoteChannel noteChannel, int32 balance);

	// The tune player has no clock of its own: the host calls its advance() as time goes by. A tune
	// is its events as the bytes of 32 bit big endian words, up to the end marker, and the call-back
	// of tuneQueue() is not taken.
	ComponentResult tuneSetHeader(QuickTimeModern::TunePlayer *tp, const byte *header);
	ComponentResult tuneGetIndexedNoteChannel(QuickTimeModern::TunePlayer *tp, int32 i, NoteChannel *noteChannel);
	ComponentResult tuneQueue(QuickTimeModern::TunePlayer *tp, const byte *tune, Fixed tuneRate, uint32 tuneStartPosition, uint32 tuneStopPosition, uint32 queueFlags);
	ComponentResult tuneGetStatus(QuickTimeModern::TunePlayer *tp, TuneStatus *status);
	ComponentResult tuneStop(QuickTimeModern::TunePlayer *tp, int32 stopFlags);
	ComponentResult tuneSetVolume(QuickTimeModern::TunePlayer *tp, Fixed volume);
	ComponentResult tuneGetVolume(QuickTimeModern::TunePlayer *tp);
	ComponentResult tuneSetBalance(QuickTimeModern::TunePlayer *tp, int32 balance);
	ComponentResult tuneSetHeaderWithSize(QuickTimeModern::TunePlayer *tp, const byte *header, uint32 size);

	// ---- QuickTimeVR.h: QuickTime VR

	// From QuickTime 3 onwards. A QTVRInstance is the player of the movie (Movie::vr()); the players
	// of the earlier releases answer the calls that they have an equivalent of.
	struct QTVRFloatPoint {
		float x;
		float y;
	};

	Track *qtvrGetQTVRTrack(Movie *theMovie, int32 index);
	OSErr qtvrGetQTVRInstance(QuickTimeVr::Player **qtvr, Track *qtvrTrack, Movie *mc);

	// Only available from QuickTime 5 onwards. The angles are in radians.
	OSErr qtvrSetViewParameter(QuickTimeVr::Player *qtvr, uint32 viewParameter, void *value, uint32 flagsIn);
	OSErr qtvrGetViewParameter(QuickTimeVr::Player *qtvr, uint32 viewParameter, void *value, uint32 flagsIn, uint32 *flagsOut);

	OSErr qtvrSetPanAngle(QuickTimeVr::Player *qtvr, float panAngle);
	float qtvrGetPanAngle(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetTiltAngle(QuickTimeVr::Player *qtvr, float tiltAngle);
	float qtvrGetTiltAngle(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetFieldOfView(QuickTimeVr::Player *qtvr, float fieldOfView);
	float qtvrGetFieldOfView(QuickTimeVr::Player *qtvr);
	OSErr qtvrShowDefaultView(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetViewCenter(QuickTimeVr::Player *qtvr, const QTVRFloatPoint *viewCenter);
	OSErr qtvrGetViewCenter(QuickTimeVr::Player *qtvr, QTVRFloatPoint *viewCenter);
	OSErr qtvrNudge(QuickTimeVr::Player *qtvr, uint32 direction);

	OSErr qtvrGoToNodeID(QuickTimeVr::Player *qtvr, uint32 nodeID);
	uint32 qtvrGetCurrentNodeID(QuickTimeVr::Player *qtvr);
	OSType qtvrGetNodeType(QuickTimeVr::Player *qtvr, uint32 nodeID);

	OSErr qtvrPtToHotSpotID(QuickTimeVr::Player *qtvr, const Common::Point &pt, uint32 *hotSpotID);
	OSErr qtvrGetHotSpotType(QuickTimeVr::Player *qtvr, uint32 hotSpotID, OSType *hotSpotType);
	// The hot spot is the one of the current node: the call has no nodeInfo and selectedAtom.
	OSErr qtvrTriggerHotSpot(QuickTimeVr::Player *qtvr, uint32 hotSpotID);
	OSErr qtvrEnableHotSpot(QuickTimeVr::Player *qtvr, uint32 enableFlag, uint32 hotSpotValue, bool enable);
	// The ids are put in hotSpots, and the call answers how many there are.
	uint32 qtvrGetVisibleHotSpots(QuickTimeVr::Player *qtvr, Common::Array<uint32> &hotSpots);
	OSErr qtvrGetHotSpotRegion(QuickTimeVr::Player *qtvr, uint32 hotSpotID, Region &hotSpotRegion);

	OSErr qtvrSetFrameRate(QuickTimeVr::Player *qtvr, float rate);
	float qtvrGetFrameRate(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetViewRate(QuickTimeVr::Player *qtvr, float rate);
	float qtvrGetViewRate(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetViewCurrentTime(QuickTimeVr::Player *qtvr, TimeValue time);
	TimeValue qtvrGetViewCurrentTime(QuickTimeVr::Player *qtvr);
	TimeValue qtvrGetCurrentViewDuration(QuickTimeVr::Player *qtvr);

	OSErr qtvrSetViewState(QuickTimeVr::Player *qtvr, uint32 viewStateType, uint16 state);
	OSErr qtvrGetViewState(QuickTimeVr::Player *qtvr, uint32 viewStateType, uint16 *state);
	uint16 qtvrGetViewStateCount(QuickTimeVr::Player *qtvr);
	OSErr qtvrSetAnimationSetting(QuickTimeVr::Player *qtvr, uint32 setting, bool enable);
	OSErr qtvrGetAnimationSetting(QuickTimeVr::Player *qtvr, uint32 setting, bool *enable);
	OSErr qtvrEnableFrameAnimation(QuickTimeVr::Player *qtvr, bool enable);
	bool qtvrGetFrameAnimation(QuickTimeVr::Player *qtvr);
	OSErr qtvrEnableViewAnimation(QuickTimeVr::Player *qtvr, bool enable);
	bool qtvrGetViewAnimation(QuickTimeVr::Player *qtvr);

	OSErr qtvrSetImagingProperty(QuickTimeVr::Player *qtvr, uint32 imagingMode, uint32 imagingProperty, int32 propertyValue);
	OSErr qtvrUpdate(QuickTimeVr::Player *qtvr, uint32 imagingMode);
	OSErr qtvrSetTransitionProperty(QuickTimeVr::Player *qtvr, uint32 transitionType, uint32 transitionProperty, int32 transitionValue);
	OSErr qtvrEnableTransition(QuickTimeVr::Player *qtvr, uint32 transitionType, bool enable);

	OSErr qtvrSetAngularUnits(QuickTimeVr::Player *qtvr, uint32 units);
	uint32 qtvrGetAngularUnits(QuickTimeVr::Player *qtvr);
	OSErr qtvrPtToAngles(QuickTimeVr::Player *qtvr, const Common::Point &pt, float *panAngle, float *tiltAngle);
	OSErr qtvrWrapAndConstrain(QuickTimeVr::Player *qtvr, int16 kind, float value, float *result);

	// As in the SDK, the value of a property is the number cast to a pointer, except for
	// kQTVRInteractionMouseMotionScale, which is the address of a float.
	OSErr qtvrSetInteractionProperty(QuickTimeVr::Player *qtvr, uint32 property, void *value);
	OSErr qtvrGetInteractionProperty(QuickTimeVr::Player *qtvr, uint32 property, void *value);

	OSErr qtvrGetViewingLimits(QuickTimeVr::Player *qtvr, uint16 kind, float *minValue, float *maxValue);
	uint32 qtvrGetConstraintStatus(QuickTimeVr::Player *qtvr);
	OSErr qtvrGetConstraints(QuickTimeVr::Player *qtvr, uint16 kind, float *minValue, float *maxValue);
	OSErr qtvrSetConstraints(QuickTimeVr::Player *qtvr, uint16 kind, float minValue, float maxValue);

private:
	McFilterBinding *filterOf(ComponentInstance *mc);
	ComponentResult setFilter(ComponentInstance *mc, McActionFilterProc action, McActionFilterWithRefConProc withRefCon, void *refCon);
	ComponentResult installFilter(ComponentInstance *mc);
	void dropFilter(ComponentInstance *mc);

	Runtime &_runtime;
	Common::Array<McFilterBinding *> _filters;
};

} // End of namespace QuickTime

#endif

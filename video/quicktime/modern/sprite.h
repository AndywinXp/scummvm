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

#ifndef VIDEO_QUICKTIME_MODERN_SPRITE_H
#define VIDEO_QUICKTIME_MODERN_SPRITE_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/ptr.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/sprite_world.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

static const QuickTime::OSType kSpriteMediaType = MKTAG('s', 'p', 'r', 't');

/** The properties of a sprite that a host can read and change. */
enum SpriteProperty {
	kSpritePropertyMatrix = 1,
	kSpritePropertyVisible = 4,
	kSpritePropertyLayer = 5,
	kSpritePropertyGraphicsMode = 6,
	kSpritePropertyImageIndex = 100
};

/** How the samples of a track are built on the key sample. */
enum SpriteSampleFormat {
	kKeyFrameAndSingleOverride = 2,   // Each sample changes the key sample.
	kKeyFrameAndAllOverrides = 4      // Each sample changes what the samples before it left.
};

/** What a source track can drive in a sprite track. */
enum SpriteInputKind : uint32 {
	kSpriteInputMatrix = 6,
	kSpriteInputGraphicsMode = 7,   // Its graphics mode and opcolor.
	kSpriteInputImageIndex = 11,
	kSpriteInputLayer = 12,
	kSpriteInputVisible = 13,
	kSpriteInputImage = 0x76696465   // 'vide': the pictures of a video track are an image.
};

/** The errors that the sprite calls answer, as the SDK numbers them. */
enum SpriteError {
	kInvalidSpriteProperty = -2065,
	kInvalidSpriteIndex = -2067,
	kInvalidImageIndex = -2068,
	kInvalidSpriteId = -2069,
	kDuplicateSpriteId = -2105
};

/**
 * The properties of a sprite track: what its property atoms say (the background
 * colour, the depth of the picture and so on), with the values of a track that
 * has none.
 */
struct SpriteTrackProperties {
	int32 sampleFormat;          // SpriteSampleFormat.
	uint16 backgroundColor[3];   // Red, green and blue, 16 bits each.
	int16 offscreenDepth;        // The depth of the picture of the sprites, 0 for the one of the display.
	bool scaleSprites;           // The sprites go through the matrix of the track, instead of the whole picture.
	bool hasActions;             // The sprites have actions: they are not carried out.
	bool keyEntry;               // The sprites take the keys (5.02): the track can have the focus of the keyboard.
	bool visible;
	int32 idleFrequency;         // How often the idle event is sent, -1 for never.

	SpriteTrackProperties();

	/**
	 * Read the property atoms of a track: the atom container of the 'code' atom of
	 * the media information. A property that is not there, or whose atom has the
	 * wrong size, keeps its value.
	 */
	void load(const QuickTime::AtomContainer &atoms);
};

/**
 * The sprite media handler, {'mhlr', 'sprt', 'appl'}: a track of sprites, the
 * pictures that move and change over a background.
 *
 * The first sample of the track, and each one that the track marks as a key
 * sample, holds the shared images of the track and the sprites with their
 * properties. The samples after it change the properties of the sprites by
 * time: with kKeyFrameAndSingleOverride each of them is the key sample with
 * some properties changed, with kKeyFrameAndAllOverrides each one changes the
 * sample before it, and a time that is not the one after the sample on show is
 * reached by applying the samples in between. The samples may be compressed.
 *
 * The properties are the matrix, the image, the layer, the visibility and the
 * graphics mode of a sprite; the matrix places the registration point of the
 * image of the sprite. A host, or a track that is its source, can change them
 * too; what it sets lasts until the next key sample.
 *
 * Drawing is by a SpriteWorld, which draws the sprites into a picture of the
 * track and the cells of it that changed into the movie. The actions of the
 * sprites are read and not carried out, images that are not in the key sample
 * are not loaded, and a picture that a video track gives a sprite is not
 * drawn.
 */
class SpriteMediaHandler : public GenericMediaHandler {
public:
	SpriteMediaHandler();
	~SpriteMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kSpriteMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	void displayStateChanged(bool matrix, bool clip) override;
	void getTrackOpaque(bool &opaque, bool &usesComposite) const override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;

	const SpriteTrackProperties &trackProperties() const { return _properties; }

	/**
	 * Take other properties than the ones that the media of the track has. They
	 * are read from the media when the handler starts; a host that changes them
	 * does it before the first task.
	 */
	void setTrackProperties(const SpriteTrackProperties &properties);

	/** The number of ticks between two idle events, -1 for never. */
	int32 idleFrequency() const { return _properties.idleFrequency; }

	/**
	 * Change the number of ticks between two idle events (0xFFFFFFFF for never). The period that is
	 * running goes on from where it started, unless the new one is over already: the next idle event
	 * then comes at once.
	 *
	 * @param now  The ticks of the clock, 60 in a second.
	 */
	QuickTime::ComponentResult setIdleFrequency(uint32 frequency, uint32 now);

	/** The tick at which the next idle event is due, 0 when it is due at once. */
	uint32 nextIdleTick() const { return _nextIdleTick; }

	/** The sample on show, counted from 0; -1 before the first one. */
	int32 displayedSample() const { return _displayedSample; }

	/** The number of images of the key sample. */
	uint imageCount() const { return _images.empty() ? 0 : _images.size() - 1; }

	uint spriteCount() const { return _records.size(); }

	/** The id of the sprite at a place, counted from 0, 0 for none. */
	int32 spriteIdAt(uint index) const;

	/**
	 * The place of a sprite, counted from 0; -1 when there is no such sprite.
	 */
	int spriteIndexOf(int32 spriteId) const;

	/**
	 * The name of a sprite, a Pascal string that the sprite has in the key sample; empty when it has
	 * none.
	 *
	 * @param name  Receives the string, 256 bytes; it is not touched for a sprite that the track does not have.
	 * @return kNoErr, or kParamErr for no sprite or a name that does not fit
	 */
	QuickTime::ComponentResult spriteName(int32 spriteId, byte *name) const;

	// The properties of a sprite. The answer is kInvalidSpriteId for a sprite that the track does
	// not have.

	QuickTime::ComponentResult spriteMatrix(int32 spriteId, QuickTime::Matrix &matrix) const;
	QuickTime::ComponentResult spriteImageIndex(int32 spriteId, int16 &imageIndex) const;
	QuickTime::ComponentResult spriteVisible(int32 spriteId, bool &visible) const;
	QuickTime::ComponentResult spriteLayer(int32 spriteId, int16 &layer) const;
	QuickTime::ComponentResult spriteGraphicsMode(int32 spriteId, GraphicsMode &mode) const;

	/**
	 * The visibility as the byte that the sprite keeps: the low byte of what was set, which a
	 * number other than 0 and 1 makes different from spriteVisible().
	 */
	QuickTime::ComponentResult spriteVisibleByte(int32 spriteId, byte &visible) const;

	/**
	 * The size of the image that a sprite shows.
	 *
	 * @return kNoErr, kInvalidSpriteId, or kParamErr for a sprite that shows no image
	 */
	QuickTime::ComponentResult spriteImageSize(int32 spriteId, int16 &width, int16 &height) const;

	/**
	 * Change a property of a sprite and keep it so until the next key sample, whatever
	 * the samples in between say.
	 *
	 * @return kNoErr, kInvalidSpriteId, or kParamErr for an image that the track does not have
	 */
	QuickTime::ComponentResult setSpriteMatrix(int32 spriteId, const QuickTime::Matrix &matrix);
	QuickTime::ComponentResult setSpriteImageIndex(int32 spriteId, int16 imageIndex);
	QuickTime::ComponentResult setSpriteVisible(int32 spriteId, bool visible);
	QuickTime::ComponentResult setSpriteLayer(int32 spriteId, int16 layer);
	QuickTime::ComponentResult setSpriteGraphicsMode(int32 spriteId, const GraphicsMode &mode);

	/** The same as setSpriteVisible() for a number: a sprite is shown when its low byte is not 0, and keeps that byte. */
	QuickTime::ComponentResult setSpriteVisibleValue(int32 spriteId, int16 value);

	/**
	 * The registration point of an image.
	 *
	 * @param imageIndex  Counted from 1.
	 * @return kNoErr, or kParamErr for an image that the track does not have
	 */
	QuickTime::ComponentResult imageRegistrationPoint(int16 imageIndex, QuickTime::Fixed &x, QuickTime::Fixed &y) const;

	/**
	 * The ID of the sprite that a sprite hands its actions to (0 for itself).
	 *
	 * @return kNoErr or kInvalidSpriteId
	 */
	QuickTime::ComponentResult spriteActionHandler(int32 spriteId, int32 &handlerId) const;

	/** What a sprite is made from by newSprite(). */
	struct NewSprite {
		int32 spriteId;                 // 0: the handler picks an ID
		int16 imageIndex;
		QuickTime::Matrix matrix;
		int16 visible;
		int16 layer;
		GraphicsMode mode;
		int32 actionHandlerId;          // the sprite that handles its actions, 0 for itself

		NewSprite() : spriteId(0), imageIndex(0), visible(0), layer(0), actionHandlerId(0) {
			QuickTime::matrixIdentity(matrix);
		}
	};

	/**
	 * Add a sprite to the track. It lasts until the next key sample, which makes the sprites of
	 * its sample again. Since QuickTime 4.1.2.
	 *
	 * @return kNoErr, kDuplicateSpriteId for an ID that a sprite has or that the handler does not find
	 *         free, or kParamErr before the first key sample
	 */
	QuickTime::ComponentResult newSprite(const NewSprite &sprite);

	/**
	 * Take a sprite out of the track.
	 *
	 * @return kNoErr or kInvalidSpriteIndex for an ID that no sprite has
	 */
	QuickTime::ComponentResult disposeSprite(int32 spriteId);

	// The variables of the sprite track: a number or a text for each number of a variable, which the
	// actions set and the operands read.

	/**
	 * The number of a variable, 0 when it is a text that is not a number. A variable that was never set
	 * is an error once any was set, and not before.
	 *
	 * @return kNoErr, kParamErr for the variable 0, or kAtomErrCannotFind
	 */
	QuickTime::ComponentResult actionVariable(int32 variableId, float &value) const;

	/** Whether a variable holds a text, and the text; a number is written as the actions write one. Errors as actionVariable(). */
	QuickTime::ComponentResult actionVariableText(int32 variableId, bool &isText, Common::String &text) const;

	QuickTime::ComponentResult setActionVariable(int32 variableId, float value);
	QuickTime::ComponentResult setActionVariableToText(int32 variableId, const Common::String &text);

	/**
	 * The sprite at a point, the one in front when there are several.
	 *
	 * @param x         The point, in the coordinates of the movie.
	 * @param y         The point, in the coordinates of the movie.
	 * @param flags     SpriteHitFlag bits, at least one of kSpriteHitBounds and kSpriteHitImage.
	 * @param spriteId  Receives the id of the sprite, 0 for none.
	 * @return kNoErr, or kParamErr when no flag says what to test
	 */
	QuickTime::ComponentResult hitTestSprites(int x, int y, uint32 flags, int32 &spriteId);

	/**
	 * The sprite at a point that is in the coordinates of the track and not those of the movie: the
	 * display matrix is not undone.
	 *
	 * @param flags     SpriteHitFlag bits
	 * @param spriteId  Receives the id of the sprite, 0 for none.
	 */
	QuickTime::ComponentResult hitTestSpritesInTrack(int x, int y, uint32 flags, int32 &spriteId);

	/**
	 * Whether a point is on a sprite.
	 *
	 * @param flags  SpriteHitFlag bits, at least one of kSpriteHitBounds and
	 *               kSpriteHitImage; kSpriteHitInDisplayCoordinates says that the
	 *               point is in the coordinates of the movie and not those of the track.
	 * @return kNoErr, kInvalidSpriteId, or kParamErr when no flag says what to test
	 */
	QuickTime::ComponentResult hitTestSprite(int32 spriteId, int x, int y, uint32 flags, bool &hit);

	// What a track that is a source gives to the sprites (a tween track, for example): the input
	// map of the track says which input drives which property of which sprite, and the source then
	// says what the value is. A value stays until the source takes it back, and a key sample does
	// not end it.

	/**
	 * The kind of an input and the sprite that it drives. The input map of the media
	 * defines the inputs when the handler starts.
	 */
	void defineInput(uint32 input, SpriteInputKind kind, int32 spriteId);

	/**
	 * Give an input a value; the sprite takes it as a property that a host set.
	 *
	 * @param input  The number of the input, counted from 1.
	 * @param value  The value; 0 takes it back and the sprite goes back to what the
	 *               samples say.
	 * @return kNoErr, or kInvalidSpriteId when there is no input of that number
	 */
	QuickTime::ComponentResult setInputMatrix(uint32 input, const QuickTime::Matrix *value);
	QuickTime::ComponentResult setInputGraphicsMode(uint32 input, const GraphicsMode *value);
	QuickTime::ComponentResult setInputValue(uint32 input, const int16 *value);

	/**
	 * Give an input the value that a track that modifies this one made (a tween track), as bytes
	 * in the byte order of the host. What they hold depends on the kind of the input: a matrix is
	 * nine 32 bit numbers, a graphics mode is a 32 bit number and the three 16 bit numbers of its
	 * colour, any other kind is a 16 bit number. No data takes the value back.
	 *
	 * @return kNoErr, kInvalidSpriteId when there is no input of that number, or kParamErr for a
	 *         value that is too short
	 */
	QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) override;

	/**
	 * A sprite track shows the pictures of the video tracks that its inputs
	 * name.
	 */
	bool takesImageInput() const override { return true; }

	// The events of the sprites. A sink is where the track sends the events of its sprites (a frame
	// that was loaded, the idle clock of the track), which the sink runs as actions. The sink is
	// given by the movie, for the tracks of the movie, and is not owned.

	void setWiredSink(WiredEventSink *sink) override;

	/**
	 * The actions that the sample on show has for an event of a sprite: a copy of the list of the
	 * event in the sprite atom of the sample, or in the atom of its image, with the actions that
	 * the behavior of the sprite adds. The list stays valid until the handler has answered
	 * a number of events more.
	 */
	QuickTime::ComponentResult actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) override;

	/** The sprite that is at a point, 0 for none: the one in front, shown or not, by its picture. */
	bool hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) override;

	/** Whether a point, in the coordinates of the movie, is on a sprite. */
	bool hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) override;

	// The focus of the keyboard (5.02): any of the sprites can have it as long as the track has one, and the
	// keys step from one sprite to the next in the order that the sprites were made in.
	QuickTime::ComponentResult keyFocusAccepted(int32 objectId, byte &accepted) override;
	QuickTime::ComponentResult setKeyFocus(int32 objectId, bool focused) override;
	QuickTime::ComponentResult navigateKeyFocus(bool backwards, int32 &objectId) override;

	/** Send the events that the handler queued since the last time (from 4.1.2 on). */
	QuickTime::ComponentResult doIdleActions() override;

	void setPlayHints(uint32 hints, uint32 mask) override;

	/**
	 * A track of the movie was switched on or off: the world, the sprites and the pictures that video
	 * tracks gave are let go. The sprites come back from the key sample, with what the samples and the host
	 * set, at the next time that the handler is tasked; until then the track has no sprites.
	 */
	void trackReferencesChanged() override;

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	// The properties of a sprite that the samples and the host set; the numbers are the place of a
	// bit in the flags
	enum Property {
		kPropMatrix,
		kPropImage,
		kPropVisible,
		kPropLayer,
		kPropMode,
		kPropActionHandler,   // From 4.1.2; the samples set it, a host does not.
		kPropertyCount
	};

	struct SpriteRecord {
		int32 id;
		int16 imageIndex;                   // The image that the sprite was given.
		int16 shownImage;                   // The image that it shows: the same, or its default image when the data of it is not there; 0 for none.
		bool visible;
		byte visibleByte;                   // What was set, cut to its low byte.
		int32 actionHandlerId;              // The sprite that handles the actions of this one, 0 for itself.
		int16 layer;
		GraphicsMode mode;
		QuickTime::Matrix matrix;           // The matrix of the sprite as it was given, before the registration point and the scale of the track.
		uint32 flags;                       // For each property, a bit that says a sample after the key sample set it and one that says the host did.
		int16 overrideImage;                // What the host set, for the properties that it set.
		int16 overrideVisible;
		int16 overrideLayer;
		QuickTime::Matrix overrideMatrix;
		GraphicsMode overrideMode;
		Sprite *sprite;
		bool hasBehavior;                   // The sprite atom has a behavior: a change of image, cursor or status text for the state of the mouse.
		bool mouseDown;                     // A click has started on the sprite and has not ended.
		bool mouseInside;                   // The pointer has entered the sprite and has not left it.

		SpriteRecord() : hasBehavior(false), mouseDown(false), mouseInside(false) {}
	};

	struct InputValue {
		SpriteInputKind kind;
		int32 spriteId;
		QuickTime::Matrix matrix;
		GraphicsMode mode;
		int16 value;
	};

	struct InputDefinition {
		uint32 input;
		SpriteInputKind kind;
		int32 spriteId;           // The sprite, or the image for the pictures of a video track.
	};

	// An image that a video track makes: the picture that it gave last, and the image that the key
	// sample has in its place
	struct VideoImage {
		uint32 input;
		int16 imageIndex;
		bool active;
		SpriteImagePtr own;
		SpriteImagePtr latest;

		VideoImage() : input(0), imageIndex(0), active(false) {}
	};

	SpriteTrackProperties _properties;
	uint32 _nextIdleTick;             // The tick of the next idle event, 0 for none scheduled.
	QuickTime::Fixed _width;
	QuickTime::Fixed _height;

	QuickTime::AtomContainer _key;
	QuickTime::AtomContainer _delta;
	bool _hasDelta;
	int32 _keySample;                 // The key sample that the sprites are made from, -1 for none.
	int32 _displayedSample;
	QuickTime::TimeValue _lastMediaTime;
	Common::Array<SpriteImagePtr> _images;   // Counted from 1; the first place is empty.
	Common::Array<SpriteRecord> _records;
	Common::Array<SpriteRecord> _letGo;   // The sprites that trackReferencesChanged() let go, for the world that is made again.
	bool _hasLetGo;
	Common::Array<InputDefinition> _inputs;
	Common::Array<InputValue> _inputValues;
	Common::Array<VideoImage> _videoImages;
	Common::ScopedPtr<SpriteWorld> _world;
	Common::Point _origin;            // Where the picture of the world starts in the movie, for a track whose sprites follow its matrix.
	QuickTime::Matrix _builtWith;     // The matrix of the track that the world was made for.
	Common::Array<WiredQueuedEvent> _events;           // The events that wait for the idle actions of the movie, in the order they came.
	Common::HashMap<int32, WiredValue> _variables;     // The variables of the sprites of the track, by the id of the variable.
	WiredEventSink *_wiredSink;                        // Where the events go, 0 for nowhere; not owned.
	bool _dispatchingIdle;                             // The idle event is being made: another task of the movie does not make one.
	bool _frameLoaded;                                 // The last sample that was taken has a frame event.
	bool _deferFrameEvents;                            // The frame events wait while the movie is scrubbed.
	int32 _pendingFrameSample;                         // The sample whose frame event waits, -1 for none.
	int32 _clickedSpriteId;                            // The sprite that a click started on and that has not ended, 0 for none.
	int32 _mouseCaptureSpriteId;                       // The sprite that holds the mouse (5.02), 0 for none.
	Common::Array<Common::SharedPtr<QuickTime::AtomContainer> > _eventLists;   // The lists that actionsForEvent made, the last ones.

	QuickTime::ComponentResult serviceSample(QuickTime::TimeValue mediaTime);
	QuickTime::ComponentResult readSample(uint32 sample, Common::Array<byte> &bytes);
	QuickTime::ComponentResult loadKeySample(uint32 sample);
	QuickTime::ComponentResult loadDeltaSample(uint32 sample, QuickTime::TimeValue mediaTime);
	QuickTime::ComponentResult applySampleProperties();
	QuickTime::ComponentResult applySampleRange(int32 first, int32 last, QuickTime::TimeValue mediaTime);
	QuickTime::ComponentResult applyProperty(SpriteRecord &record, Property property, bool excludeKey, bool filterUnchanged, bool overrideOnly);
	QuickTime::ComponentResult restoreOverrides();
	QuickTime::ComponentResult rebuildWorld();
	bool createWorld();
	void readImages();
	void readActionVariables();
	void readReferencedImage(QuickTime::AtomContainer::Atom atom, SpriteImage &image);
	QuickTime::ComponentResult createSprites();
	void disposeSprites();
	void disposeWorld();
	bool hasBackgroundSprites() const;
	QuickTime::Matrix drawMatrixOf(const SpriteRecord &record, const QuickTime::Matrix &matrix) const;
	void pushMatrix(SpriteRecord &record);
	QuickTime::ComponentResult setRecordImage(SpriteRecord &record, int16 imageIndex, bool keepOverride);
	QuickTime::ComponentResult setProperty(SpriteRecord &record, Property property, bool keepOverride, const QuickTime::Matrix *matrix, int16 value,
		const GraphicsMode *mode);
	QuickTime::ComponentResult setInput(uint32 input, bool present, const QuickTime::Matrix *matrix, const GraphicsMode *mode, int16 value);
	QuickTime::ComponentResult removeOverride(SpriteRecord &record, Property property);
	const WiredValue *lookupVariable(int32 variableId) const;
	SpriteRecord *findRecord(int32 spriteId);
	const SpriteRecord *findRecord(int32 spriteId) const;
	const InputValue *inputValueFor(SpriteInputKind kind, int32 spriteId) const;
	QuickTime::Matrix worldMatrix() const;
	bool isReady(int16 imageIndex) const;
	void readInputMap();
	QuickTime::ComponentResult setVideoInput(uint32 input, const byte *data, uint32 size);
	void applyVideoImages();
	void useVideoImage(VideoImage &entry, const SpriteImagePtr &image);
	static QuickTime::OSType atomTypeOf(Property property);

	// The events of the sprites, in sprite_events.cpp
	uint32 eventTicks() const;
	ModernTrack &wiredTrack() const;
	void queueEvent(int32 objectId, QuickTime::OSType type);
	void sendEvent(int32 objectId, QuickTime::OSType type);
	void frameLoaded();
	void idleEvents(uint32 flags, uint32 &result);
	void callSink(const WiredQueuedEvent &action);
	QuickTime::ComponentResult addBehaviorActions(QuickTime::AtomContainer &actions, QuickTime::AtomContainer::Atom parent, SpriteRecord &record,
		const SpriteRecord &handlerRecord, const WiredEvent &event);
	QuickTime::ComponentResult addActionAtom(QuickTime::AtomContainer &actions, QuickTime::AtomContainer::Atom parent, int32 action, uint32 value);
};

/**
 * The component of the sprite handler.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createSpriteHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif

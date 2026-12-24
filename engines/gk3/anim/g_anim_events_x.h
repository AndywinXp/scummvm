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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_H
#define GK3_ANIM_G_ANIM_EVENTS_X_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/graphics/surface_processors.h"

namespace Gk3 {

class GAnim;

enum AnimEventCategory {
	kAnimEventAction = 1,
	kAnimEventModelTexture = 2,
	kAnimEventModelVisibility = 4,
	kAnimEventSceneTexture = 8,
	kAnimEventSceneVisibility = 16,
	kAnimEventSound = 32,
	kAnimEventNotify = 64,
	kAnimEventMorph = 128,
	kAnimEventExtended = 256
};

enum AnimEventFlags {
	kAnimEventFlagPause = 1,
	kAnimEventFlagResume = 2,
	kAnimEventFlagAnimStopped = 4,
	kAnimEventFlagUpdate = 8,
	kAnimEventFlagStop = 16
};

class GAnimEventsX {
public:
	GAnimEventsX(int32 frame, int32 category, uint32 flags);
	virtual ~GAnimEventsX();

	virtual GAnimEventsX *clone(GAnim *anim) = 0;
	virtual void execute(GAnim *anim) = 0;
	virtual void preload();
	virtual void acquire();
	virtual void release();
	virtual void pause();
	virtual void resume();
	virtual void stop();
	virtual void onAnimStopped(int keepNotify);
	virtual void update(int32 frame);

	int32 getFrame() const { return _frame; }
	int32 getCategory() const { return _category; }
	uint32 getFlags() const { return _flags; }
	uint32 getSequence() const { return _sequence; }

protected:
	int32 _frame;
	int32 _category;
	uint32 _flags;
	uint32 _sequence;
};

enum AnimEventXType {
	kAnimEventXMood = 0x1,
	kAnimEventXBlink = 0x4,
	kAnimEventXGlance = 0x8,
	kAnimEventXSpeaker = 0x10,
	kAnimEventXCaption = 0x20,
	kAnimEventXDialogue = 0x40,
	kAnimEventXDialogueCue = 0x80,
	kAnimEventXCamera = 0x100,
	kAnimEventXLipSynch = 0x200,
	kAnimEventXFootstep = 0x400,
	kAnimEventXActorCue = 0x1000,
	kAnimEventXFaceTexture = 0x2000,
	kAnimEventXSheep = 0x4000,
	kAnimEventXSoundTrack = 0x8000,
	kAnimEventXSpeakerCaption = 0x10000
};

class GAnimEventsXDerived : public GAnimEventsX {
public:
	GAnimEventsXDerived(int32 frame, uint32 flags, uint32 typeMask) : GAnimEventsX(frame, kAnimEventExtended, flags), _typeMask(typeMask) {}

	uint32 getTypeMask() const { return _typeMask; }

protected:
	uint32 _typeMask;
};

class GAnimEventsXActorCue : public GAnimEventsXDerived {
public:
	GAnimEventsXActorCue(int32 frame, int actorId);
	explicit GAnimEventsXActorCue(const GAnimEventsXActorCue *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXActorCue *parseActorCue(int32 frame, char *name);

private:
	int _actorId;
};

class GAnimEventsXBlink : public GAnimEventsXDerived {
public:
	GAnimEventsXBlink(int32 frame, int actorId, int blinkAnimHandle);
	explicit GAnimEventsXBlink(const GAnimEventsXBlink *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	int _actorId;
	int _blinkAnimHandle;
};

class GAnimEventsXCamera : public GAnimEventsXDerived {
public:
	GAnimEventsXCamera(int32 frame, const char *cameraAngleName, bool glide);
	explicit GAnimEventsXCamera(const GAnimEventsXCamera *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	Common::String _cameraAngleName;
	bool _glide;
};

class GAnimEventsXCaption : public GAnimEventsXDerived {
public:
	GAnimEventsXCaption(int32 frame, const char *captionText);
	explicit GAnimEventsXCaption(const GAnimEventsXCaption *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	Common::String _captionText;
};

class GAnimEventsXDialogue : public GAnimEventsXDerived {
public:
	GAnimEventsXDialogue(int32 frame, const char *dialogueName);
	explicit GAnimEventsXDialogue(const GAnimEventsXDialogue *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	Common::String _dialogueName;
	int _dialogueAnimHandle;
};

class GAnimEventsXDialogueCue : public GAnimEventsXDerived {
public:
	explicit GAnimEventsXDialogueCue(int32 frame);
	explicit GAnimEventsXDialogueCue(const GAnimEventsXDialogueCue *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame);
};

class GAnimEventsXFaceTexture : public GAnimEventsXDerived {
public:
	GAnimEventsXFaceTexture(int32 frame, int actorId, int componentId, int extraComponentMask, const char *textureName, const BlitFx *blitFx, bool hasBitmap);
	explicit GAnimEventsXFaceTexture(const GAnimEventsXFaceTexture *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	static GAnimEventsXFaceTexture *parse(int32 frame, char *text, bool isFaceTexture);
	static GAnimEventsXFaceTexture *parseFaceTex(int32 frame, char *text);
	static GAnimEventsXFaceTexture *parseUnfaceTex(int32 frame, char *text);
	static int faceComponentMask(char code);

	int getComponentId() const { return _componentId; }
	void setEnabled(bool enabled) { _enabled = enabled; }

private:
	bool _enabled;
	int _actorId;
	int _componentId;
	int _extraComponentMask;
	Common::String _textureName;
	BlitFx _blitFx;
	bool _hasBitmap;
};

class GAnimEventsXFootstep : public GAnimEventsXDerived {
public:
	GAnimEventsXFootstep(int32 frame, int actorId, bool isFootstep);
	explicit GAnimEventsXFootstep(const GAnimEventsXFootstep *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXFootstep *create(int32 frame, char *name, bool isFootstep);
	static GAnimEventsXFootstep *parseFootstep(int32 frame, char *name);
	static GAnimEventsXFootstep *parseFootscuff(int32 frame, char *name);

private:
	int _actorId;
	bool _isFootstep;
};

class GAnimEventsXGlance : public GAnimEventsXDerived {
public:
	GAnimEventsXGlance(int32 frame, int actorId, int32 lookX, int32 lookY, int32 durationFrames);
	GAnimEventsXGlance(int32 frame, int actorId, int32 leftX, int32 leftY, int32 rightX, int32 rightY, int32 durationFrames);
	explicit GAnimEventsXGlance(const GAnimEventsXGlance *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	int _actorId;
	Point _leftEyeLook;
	Point _rightEyeLook;
	int32 _durationFrames;
};

class GAnimEventsXLipSynch : public GAnimEventsXDerived {
public:
	GAnimEventsXLipSynch(int32 frame, int actorId, const char *mouthShapeName, int mouthSpriteHandle);
	explicit GAnimEventsXLipSynch(const GAnimEventsXLipSynch *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	static GAnimEventsXLipSynch *parseLipSynch(int32 frame, char *text);

	int getActorId() const { return _actorId; }
	const Common::String &getMouthShapeName() const { return _mouthShapeName; }

private:
	int _actorId;
	Common::String _mouthShapeName;
	int _mouthSpriteHandle;
};

class GAnimEventsXMood : public GAnimEventsXDerived {
public:
	GAnimEventsXMood(int32 frame, int actorId, const char *moodName, bool isMood);
	explicit GAnimEventsXMood(const GAnimEventsXMood *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;

	static GAnimEventsX *parseWithKind(int32 frame, char *text, bool isMood);
	static GAnimEventsX *parseMood(int32 frame, char *text);
	static GAnimEventsX *parseExpression(int32 frame, char *text);

private:
	int _actorId;
	Common::String _moodName;
	bool _isMood;
};

class GAnimEventsXPlaySoundTrack : public GAnimEventsXDerived {
public:
	GAnimEventsXPlaySoundTrack(int32 frame, const char *trackName);
	explicit GAnimEventsXPlaySoundTrack(const GAnimEventsXPlaySoundTrack *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXPlaySoundTrack *parsePlaySoundTrack(int32 frame, char *text);

private:
	Common::String _trackName;
};

class GAnimEventsXPlaySoundTrackTBS : public GAnimEventsXDerived {
public:
	GAnimEventsXPlaySoundTrackTBS(int32 frame, const char *trackName);
	explicit GAnimEventsXPlaySoundTrackTBS(const GAnimEventsXPlaySoundTrackTBS *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void stop() override;

	static GAnimEventsXPlaySoundTrackTBS *parsePlaySoundTrackTBS(int32 frame, char *text);

private:
	Common::String _trackName;
};

class GAnimEventsXSheep : public GAnimEventsXDerived {
public:
	GAnimEventsXSheep(int32 frame, const char *sheepCommand);
	explicit GAnimEventsXSheep(const GAnimEventsXSheep *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXSheep *parseSheep(int32 frame, char *text);

private:
	Common::String _sheepCommand;
};

class GAnimEventsXSpeaker : public GAnimEventsXDerived {
public:
	GAnimEventsXSpeaker(int32 frame, int speakerNoun);
	explicit GAnimEventsXSpeaker(const GAnimEventsXSpeaker *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsX *parse(int32 frame, char *text);

private:
	int _speakerNoun;
};

class GAnimEventsXSpeakerCaption : public GAnimEventsXDerived {
public:
	GAnimEventsXSpeakerCaption(int32 frame, int speakerNoun, int32 durationFrames, const char *captionText);
	explicit GAnimEventsXSpeakerCaption(const GAnimEventsXSpeakerCaption *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void preload() override;
	void execute(GAnim *anim) override;
	void update(int32 frame) override;
	void stop() override;

	static GAnimEventsXSpeakerCaption *parseSpeakerCaption(int32 frame, char *text);

private:
	int _speakerNoun;
	Common::String _captionText;
	int _captionId;
	GAnim *_ownerAnim;
	int32 _durationFrames;
};

class GAnimEventsXStopAllSoundTracks : public GAnimEventsXDerived {
public:
	explicit GAnimEventsXStopAllSoundTracks(int32 frame);
	explicit GAnimEventsXStopAllSoundTracks(const GAnimEventsXStopAllSoundTracks *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXStopAllSoundTracks *parseStopAllSoundTracks(int32 frame);
};

class GAnimEventsXStopSoundTrack : public GAnimEventsXDerived {
public:
	GAnimEventsXStopSoundTrack(int32 frame, const char *trackName);
	explicit GAnimEventsXStopSoundTrack(const GAnimEventsXStopSoundTrack *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;

	static GAnimEventsXStopSoundTrack *parseStopSoundTrack(int32 frame, char *text);

private:
	Common::String _trackName;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_H

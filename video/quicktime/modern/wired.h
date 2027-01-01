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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_H
#define VIDEO_QUICKTIME_MODERN_WIRED_H

#include "common/array.h"
#include "common/endian.h"
#include "common/ptr.h"
#include "common/rect.h"
#include "common/str.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/types.h"

namespace Graphics {
class ManagedSurface;
}

namespace QuickTimeModern {

class ModernMovie;
class ModernTrack;
class StandardController;
class WiredEngine;
class WiredContext;
struct GraphicsMode;

/** An atom of the container that holds an action list. */
typedef QuickTime::AtomContainer::Atom WiredAtom;

// Wired actions: the lists of actions that the sprite, text and VR tracks of a movie carry, which the
// movie runs when an event happens (a click, a frame, a tick of the idle clock). A movie that has them
// gets a WiredEngine; the media handlers send their events to it, the controller sends the mouse and
// the keys, and the engine runs the actions through the handlers that the factories at the end of
// this file register.

/** The QT event types of wired actions. */
enum WiredEventType : uint32 {
	kWiredEventClick = MKTAG('c', 'l', 'i', 'k'),
	kWiredEventClickEnd = MKTAG('c', 'e', 'n', 'd'),
	kWiredEventClickEndTrigger = MKTAG('t', 'r', 'i', 'g'),
	kWiredEventEnter = MKTAG('e', 'n', 't', 'r'),
	kWiredEventExit = MKTAG('e', 'x', 'i', 't'),
	kWiredEventMove = MKTAG('m', 'o', 'v', 'e'),
	kWiredEventFrame = MKTAG('f', 'r', 'a', 'm'),
	kWiredEventIdle = MKTAG('i', 'd', 'l', 'e'),
	kWiredEventKey = MKTAG('k', 'e', 'y', ' ')
};

/** A QT event record. */
struct WiredEvent {
	int32 version;              // 0 for 3.0 and 4.1.2, 2 for 5.02
	QuickTime::OSType type;
	Common::Point where;        // in the coordinates of the movie
	uint32 flags;
	uint32 payload;             // 5.02
	uint32 param[3];            // 5.02
	WiredEvent();
};

/** An event that a media handler holds until the movie runs the idle actions (4.1.2 and later). */
struct WiredQueuedEvent {
	WiredEvent event;
	int32 objectId;             // the sprite ID the event is for
	WiredQueuedEvent() : objectId(0) {}
};

/** The track and object an action list runs for (the sprite ID for a sprite track). */
struct WiredTarget {
	ModernTrack *track;
	int32 objectId;
	WiredTarget() : track(nullptr), objectId(0) {}
};

/** An action list: a container and the atom whose `actn` children are the actions. Borrowed. */
struct WiredActionList {
	const QuickTime::AtomContainer *container;
	WiredAtom parent;
	WiredActionList() : container(nullptr), parent(0) {}
};

/** The value of an operand: a number, and from 5.02 a string. */
struct WiredValue {
	float number;
	bool isText;
	Common::String text;
	WiredValue() : number(0), isText(false) {}
};

/** The rules of a numeric parameter: the value now (for delta and toggle), the limits and the flags the action allows. */
struct WiredNumberRules {
	int32 flagsMask;
	bool hasCurrent, hasMinimum, hasMaximum;
	double current, minimum, maximum;     // exact for 32 bit integers; floats are rounded to float as the original does
	bool isSigned;
	WiredNumberRules();
};

/** The parameters of one action (the `parm`, `flag`, `minv` and `maxv` atoms with the same index). */
class WiredParameters {
public:
	WiredParameters(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult readByte(uint index, byte &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readShort(uint index, int16 &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readLong(uint index, int32 &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readFixed(uint index, QuickTime::Fixed &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readFixed88(uint index, int32 &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readFloat(uint index, float &value, const WiredNumberRules *rules = nullptr);
	QuickTime::ComponentResult readPascalString(uint index, byte *value256);
	QuickTime::ComponentResult readCString(uint index, Common::String &value);
	QuickTime::ComponentResult readMatrix(uint index, QuickTime::Matrix &value);
	QuickTime::ComponentResult readGraphicsMode(uint index, GraphicsMode &value);
	QuickTime::ComponentResult readRegion(uint index, QuickTime::Region &value);
	QuickTime::ComponentResult readBytes(uint index, Common::Array<byte> &value);
	/** The atom of the parameter, for the actions that read its children themselves. */
	WiredAtom parameterAtom(uint index) const;

	WiredContext &context() const { return _context; }

private:
	WiredContext &_context;
	WiredActionList _actions;
	WiredAtom _action;
};

/** What runs one range of action codes. Package-specific; the engine does not own it. */
class WiredActionHandler {
public:
	virtual ~WiredActionHandler() {}
	virtual QuickTime::ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) = 0;
};

/** What evaluates the operands of a range of codes. */
class WiredOperandProvider {
public:
	virtual ~WiredOperandProvider() {}
	virtual QuickTime::ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) = 0;
};

/** What the runtime's host does for the actions that leave the movie. */
class WiredHost {
public:
	virtual ~WiredHost() {}
	virtual void openUrl(const Common::String &url) {}

	/** A link whose target is the player: the address of a movie that the host opens. */
	virtual void openMovieUrl(const Common::String &url) { openUrl(url); }
	virtual void statusText(const Common::String &text, uint32 flags) {}
	virtual void debugText(const Common::String &text) {}

	/**
	 * Draw the text of the message box that a track of movies shows for a movie that cannot be opened or is not loaded yet.
	 * The box is drawn (its frames and its colour); the host draws the line of text in the area that is left, in the system
	 * font of 12 points, in black over the colour of the box, and the animation of the icon in its area: the pictures of
	 * the animation are 24 by 24 pixels, and the frame is a number from 0 to 7, or 8 for no icon.
	 *
	 * @param surface          The picture of the box.
	 * @param textArea         Where the line goes.
	 * @param iconArea         Where the icon goes.
	 * @param text             The text.
	 * @param backgroundColor  The colour of the box, as a pixel of the surface.
	 * @param frame            The picture of the animation of the icon.
	 */
	virtual void drawStatusBox(Graphics::ManagedSurface &surface, const Common::Rect &textArea, const Common::Rect &iconArea, const Common::String &text,
		uint32 backgroundColor, int16 frame) {}
};

/** A media handler sends its events here (the original's actions callback). */
class WiredEventSink {
public:
	virtual ~WiredEventSink() {}
	virtual QuickTime::ComponentResult deliver(ModernTrack &track, int32 objectId, const WiredEvent &event) = 0;
};

/** The state of one running action list. */
class WiredContext {
public:
	WiredContext(WiredEngine &engine, const WiredEvent *event, const WiredTarget &target);

	WiredEngine &engine() { return _engine; }
	ModernMovie &movie();
	const WiredEvent *event() const { return _event; }
	const WiredTarget &eventTarget() const { return _target; }        // the track and object the list runs for
	// Targets: the `targ` atoms of an action or operand atom; without them the event target
	QuickTime::ComponentResult resolveMovie(const WiredActionList &actions, WiredAtom atom, ModernMovie *&movie);
	ModernTrack *resolveTrack(const WiredActionList &actions, WiredAtom atom, WiredAtom *targetAtom = nullptr);
	int32 resolveObjectId(const WiredActionList &actions, WiredAtom atom, ModernTrack *track);    // 0: no such sprite or object
	StandardController &controller();                           // for the movie level actions
	QuickTime::ComponentResult evaluate(const WiredActionList &actions, WiredAtom expression, float &value);   // expression evaluation
	QuickTime::ComponentResult evaluate(const WiredActionList &actions, WiredAtom expression, WiredValue &value);
	void boxMayHaveChanged(const Common::Rect &before);         // the original's "reposition the movie box and task the movie"

private:
	WiredEngine &_engine;
	const WiredEvent *_event;
	WiredTarget _target;
};

/** One per movie that has wired actions (owned by ModernMovie). */
class WiredEngine : public WiredEventSink {
public:
	WiredEngine(ModernMovie &movie, WiredHost *host);
	~WiredEngine();

	/**
	 * The handler of a range of action codes. A later registration of a code takes the place of an
	 * earlier one.
	 */
	void registerActions(int32 firstCode, int32 lastCode, WiredActionHandler *handler);   // not owned
	void registerOperands(int32 firstCode, int32 lastCode, WiredOperandProvider *provider);

	/** Give an object to the engine, which deletes it when it goes; the registration does not do it. */
	void adoptActionHandler(WiredActionHandler *handler);
	void adoptOperandProvider(WiredOperandProvider *provider);

	/** The handler or the provider of a code, 0 for none. */
	WiredActionHandler *findActionHandler(int32 code) const;
	WiredOperandProvider *findOperandProvider(int32 code) const;

	/** Run the actions of an event (the original's action 63); the target is the default target of the actions. */
	QuickTime::ComponentResult runActions(const WiredActionList &actions, const WiredTarget &target, const WiredEvent *event);
	/** Run one action (the original's action 64 and the dispatcher). */
	QuickTime::ComponentResult runAction(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	// the sink of the media handlers: asks the handler for the actions of the event, then runs them
	QuickTime::ComponentResult deliver(ModernTrack &track, int32 objectId, const WiredEvent &event) override;
	/** Events that come from the controller (mouse, key): true when a track took it. */
	bool sendPointEvent(const WiredEvent &event);
	bool sendKeyEvent(const WiredEvent &event);

	ModernMovie &movie() const { return _movie; }
	WiredHost *host() const { return _host; }

private:
	struct ActionRange {
		int32 first, last;
		WiredActionHandler *handler;
	};

	struct OperandRange {
		int32 first, last;
		WiredOperandProvider *provider;
	};

	ModernMovie &_movie;
	WiredHost *_host;
	Common::Array<ActionRange> _actionRanges;
	Common::Array<OperandRange> _operandRanges;
	Common::Array<Common::SharedPtr<WiredActionHandler> > _ownedHandlers;
	Common::Array<Common::SharedPtr<WiredOperandProvider> > _ownedProviders;
};

inline ModernMovie &WiredContext::movie() {
	return _engine.movie();
}

/**
 * The factories of the packages. Each makes the handlers or the providers of its codes, gives them to
 * the engine with adoptActionHandler() or adoptOperandProvider() and registers their ranges. The
 * engine calls all of them when it is made, through registerWiredPackages().
 *
 *   function                          codes
 *   createWiredMovieActions           actions 1024-1038, 6149-6152
 *   createWiredSystemActions          actions 6144-6148, 6153, 6154, 6159, 6162, 6163
 *   createWiredTrackActions           actions 2048-2057
 *   createWiredSpriteActions          actions 3072-3083
 *   createWiredSpriteTrackActions     actions 7168-7174
 *   createWiredMusicActions           actions 5120-5121
 *   createWiredVrActions              actions 4096-4103
 *   createWiredTextActions            actions 12288-12310
 *   createWiredChildMovieActions      actions 11264-11266
 *   createWiredGeneralOperands        operands 1-6, 19-30, 5120-5125, 8192-8201, 10240-10243
 *   createWiredDateOperands           operands 7-18
 *   createWiredMovieOperands          operands 1024-1037
 *   createWiredTrackOperands          operands 2048-2059
 *   createWiredSpriteOperands         operands 3072-3095
 *   createWiredVrOperands             operands 4096-4102
 *   createWiredTextOperands           operands 6144-6154
 */
void createWiredMovieActions(WiredEngine &engine);
void createWiredSystemActions(WiredEngine &engine);
void createWiredTrackActions(WiredEngine &engine);
void createWiredSpriteActions(WiredEngine &engine);
void createWiredSpriteTrackActions(WiredEngine &engine);
void createWiredMusicActions(WiredEngine &engine);
void createWiredVrActions(WiredEngine &engine);
void createWiredTextActions(WiredEngine &engine);
void createWiredChildMovieActions(WiredEngine &engine);
void createWiredGeneralOperands(WiredEngine &engine);
void createWiredDateOperands(WiredEngine &engine);
void createWiredMovieOperands(WiredEngine &engine);
void createWiredTrackOperands(WiredEngine &engine);
void createWiredSpriteOperands(WiredEngine &engine);
void createWiredVrOperands(WiredEngine &engine);
void createWiredTextOperands(WiredEngine &engine);

/** Call every factory above, in the order of the list: what the constructor of WiredEngine does. */
void registerWiredPackages(WiredEngine &engine);

} // End of namespace QuickTimeModern

#endif

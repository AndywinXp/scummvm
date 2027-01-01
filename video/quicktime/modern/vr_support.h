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

#ifndef VIDEO_QUICKTIME_MODERN_VR_SUPPORT_H
#define VIDEO_QUICKTIME_MODERN_VR_SUPPORT_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/rect.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/display.h"
#include "video/quicktime/modern/movie_controller.h"
#include "video/quicktime/vr/host_cursor.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeModern {

class ModernMovie;
class ModernTrack;
class VrMovieSource;
class VrTileDecoder;

/**
 * What a QuickTime VR movie adds to a movie of the modern engine: the player of
 * its nodes, and the glue between the player and the movie.
 *
 * The player reads the movie through a source over its tracks and decodes the
 * tiles of its images with the codecs of the engine. The handler of the track
 * of a panorama draws the picture of the view into the picture of the movie. An
 * object has no picture of its own: its view is a frame of a video track, and
 * the support moves the movie to the time of that frame and, when the view is
 * zoomed, the track to the matrix and the clip that zoom it. A view that shows
 * the track as it is leaves the matrix and the clip that the file gave the
 * track. The movie also goes to the time of the node that the view enters, so
 * that the tracks of the node are the ones that show.
 *
 * An object movie that nobody has used as a QuickTime VR movie yet is a movie
 * of plain tracks, as it is when it is opened without the controller of its
 * view: its tracks keep the matrix, the clip and the time that the file gave
 * them. The view takes the tracks over, with attach(), when the host asks for
 * the player, sends it an event or shows the bar.
 *
 * It is made when the movie has opened its tracks and goes before them.
 */
class VrSupport {
public:
	/**
	 * Make the support of a movie.
	 *
	 * @param movie  The movie, whose tracks are open.
	 * @return the support, 0 when the movie holds no QuickTime VR or its player
	 *         cannot be made
	 */
	static VrSupport *create(ModernMovie &movie);
	~VrSupport();

	QuickTimeVr::Player *player() const { return _player.get(); }

	/** The pixel format of the pictures that the view draws. */
	const Graphics::PixelFormat &canvasFormat() const { return _canvasFormat; }

	/** Where the view lies in the coordinates of its track. */
	const Common::Rect &viewRect() const { return _viewRect; }

	/**
	 * The controller of the movie: it answers the mouse and the keys with the
	 * player. The caller takes it.
	 */
	MovieController *makeController();

	/**
	 * The movie has evaluated its tracks: it goes to the time of the node that
	 * the view starts in.
	 */
	void movieAssembled();

	/**
	 * The host uses the player: an object movie goes to the frame of its view.
	 */
	void attach();

	/**
	 * The movie made the engine of its wired actions: the scripts of the node that the view is in since
	 * before, which the engine could not run, run now.
	 */
	void wiredActionsEnabled();

	/** Whether the view of an object has taken the tracks of the movie over. */
	bool attached() const { return _attached; }

	/**
	 * While the frame is held, a view that changes gives the movie its new frame in the next idle of the controller and
	 * the task after it draws it.
	 */
	void holdFrame(bool hold) { _holdFrame = hold; }

	/** Move the movie to the frame of a view that changed while the frame was held. */
	void applyHeldFrame();

	/** Update the movie for a panorama whose view changed in a task: the first release does it when the controller is in its idle. */
	void updateHeldView();

	/** Whether the view of an object of the first release shows in a task what the task before changed. */
	bool viewLagsTask() const;

	/**
	 * A point of the picture of the movie in the coordinates of the view.
	 *
	 * The picture of the movie starts at the corner of its box; the view lies
	 * in the track that the movie put there, which the matrix of the track and
	 * the one of the movie may have moved and scaled.
	 */
	Common::Point toView(const Common::Point &point) const;

	/** The modifier keys that are held, as Common::KBD_SHIFT and the others. */
	void setModifiers(int flags) { _modifiers = flags; }

	/** Whether the cursors of the player are put on the cursor manager. */
	void setManageCursor(bool manage) { _hostCursor.setManaged(manage); }

	/**
	 * Follow an event of the pointer that went to the player.
	 *
	 * @param handled  What the player answered: for a move, whether the pointer is over its view.
	 */
	void trackPointer(const Common::Event &event, bool handled);

	/** The time that the host reads, in sixtieths of a second. */
	uint32 ticks() const;

	/**
	 * Whether the movie has an enabled track of sound, so that the bar has a
	 * volume button.
	 */
	bool hasSound() const;

	ModernMovie &movie() { return _movie; }

private:
	class Host;
	friend class Host;

	explicit VrSupport(ModernMovie &movie);

	bool makePlayer();
	void findView();
	void attachHandlers();
	void nodeEntered();
	void viewChanged();
	void cursorChanged(const QuickTimeVr::CursorRef &cursor);
	void applyObjectFrame(const QuickTimeVr::ObjectFrame &frame, bool forNextTask);
	void nodeEvent(QuickTime::OSType type, uint32 hotSpotId);
	ModernTrack *worldTrack() const;

	/**
	 * What the file gave an image track, kept to put it back when the view
	 * stops zooming.
	 */
	struct SavedImage {
		uint32 trackId;
		QuickTime::Matrix matrix;
		bool hasClip;
		QuickTime::Region clip;
		bool clipApplied;   // The clip of the track is one that the view made.

		SavedImage() : trackId(0), hasClip(false), clipApplied(false) { QuickTime::matrixIdentity(matrix); }
	};

	SavedImage &savedImage(const ModernTrack &track);

	ModernMovie &_movie;
	Common::ScopedPtr<VrMovieSource> _source;
	Common::ScopedPtr<VrTileDecoder> _tiles;
	Common::ScopedPtr<Host> _host;
	QuickTimeVr::HostCursor _hostCursor;
	QuickTime::DisplayModel _canvasDisplay;
	QuickTime::DisplayModel _cubicDisplay;
	Graphics::PixelFormat _canvasFormat;
	Common::Rect _viewRect;
	ModernTrack *_viewTrack;
	int _modifiers;
	bool _attached;
	bool _viewChanged;
	bool _holdFrame;
	bool _frameHeld;
	Common::Array<SavedImage> _savedImages;
	Common::ScopedPtr<QuickTimeVr::Player> _player;
};

} // End of namespace QuickTimeModern

#endif

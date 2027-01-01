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

#ifndef VIDEO_QUICKTIME_MODERN_VR_HANDLER_H
#define VIDEO_QUICKTIME_MODERN_VR_HANDLER_H

#include "common/rect.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/modern/media.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeModern {

/**
 * The media types of the tracks that a QuickTime VR movie is made of, apart
 * from the images.
 */
static const QuickTime::OSType kVrWorldMediaType = MKTAG('q', 't', 'v', 'r');
static const QuickTime::OSType kVrObjectMediaType = MKTAG('o', 'b', 'j', 'e');
static const QuickTime::OSType kVrPanoramaMediaType = MKTAG('p', 'a', 'n', 'o');
static const QuickTime::OSType kVrPanorama1MediaType = MKTAG('S', 'T', 'p', 'n');

/**
 * The handler of a track that has nothing to draw: the world of a QuickTime VR
 * movie ('qtvr') and the nodes of its objects ('obje'). The tracks hold the
 * data of the nodes, which the player reads itself; the track is there so that
 * the movie has a place in its time for every node. Like any track of the size
 * of the view it is part of the box of the movie, but nothing is drawn into it
 * and it hides none of the tracks behind it.
 */
class VrShellHandler : public GenericMediaHandler {
public:
	explicit VrShellHandler(QuickTime::OSType mediaType) : _mediaType(mediaType) {}

	QuickTime::OSType mediaType() const override { return _mediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	bool drawsNothing() const override { return true; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	QuickTime::OSType _mediaType;
};

/**
 * The handler of the track of a panorama ('pano', and 'STpn' for the movies of
 * the first file format): it draws the picture of the view of the player into
 * the picture of the movie.
 *
 * The view is drawn when the player says that its picture is out of date and
 * when the movie asks for the track to be drawn again. A view that is as big as
 * the picture of the track and in the format of the layer that the movie gives
 * the track is drawn straight into it; any other (a movie whose box was scaled,
 * a display with a palette) is drawn into a picture of the handler and put into
 * the layer through the matrix of the track, with the dither that the display
 * needs.
 *
 * An object node has no picture here: the track of an object is an ordinary
 * video track, which the movie plays at the time that the player says.
 */
class VrViewHandler : public GenericMediaHandler {
public:
	explicit VrViewHandler(QuickTime::OSType mediaType);
	~VrViewHandler() override;

	QuickTime::OSType mediaType() const override { return _mediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;

	/**
	 * A media handler as a handler of a panorama.
	 *
	 * @param handler  The handler of a track, or 0.
	 * @return the handler, 0 when it is not one of these
	 */
	static VrViewHandler *from(MediaHandler *handler);

	/**
	 * Give the handler the player whose view it draws.
	 *
	 * @param player  The player; it must outlive the handler or be taken back
	 *                with detach().
	 * @param view    Where the view lies in the picture of the track.
	 * @param format  The pixel format that the view draws in.
	 */
	void attach(QuickTimeVr::Player *player, const Common::Rect &view, const Graphics::PixelFormat &format);

	/** The player goes: the handler draws nothing any more. */
	void detach();

	/** Whether the play hints of the media ask for high quality. */
	bool asksHighQuality() const;

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	bool drawView(Layer &target);
	void releaseCanvas();

	QuickTime::OSType _mediaType;
	QuickTimeVr::Player *_player;
	Common::Rect _view;
	Graphics::PixelFormat _format;
	Layer *_canvas;   // Where the view is drawn when the layer of the track is not fit for it.
};

/**
 * The components of the handlers of the tracks 'qtvr', 'obje', 'pano' and
 * 'STpn'.
 */
MediaHandlerComponent *createVrWorldHandlerComponent(const MediaServices &services);
MediaHandlerComponent *createVrObjectHandlerComponent(const MediaServices &services);
MediaHandlerComponent *createVrPanoramaHandlerComponent(const MediaServices &services);
MediaHandlerComponent *createVrFirstFormatHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif

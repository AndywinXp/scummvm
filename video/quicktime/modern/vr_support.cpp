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

#include "video/quicktime/modern/vr_support.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/vr_controller.h"
#include "video/quicktime/modern/vr_handler.h"
#include "video/quicktime/modern/vr_hotspots.h"
#include "video/quicktime/modern/vr_source.h"
#include "video/quicktime/modern/vr_tiles.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_vr.h"

namespace QuickTimeModern {

using namespace QuickTime;

class VrSupport::Host : public QuickTimeVr::PlayerHost {
public:
	explicit Host(VrSupport &support) : _support(support) {}

	uint32 ticks() const override { return _support.ticks(); }
	uint64 microseconds() const override { return (uint64)_support._movie.runtime().timeSource().millis() * 1000; }
	int modifiers() const override { return _support._modifiers; }
	void enteringNode(uint32 nodeId) override { _support.nodeEntered(); }
	void nodeEvent(QuickTime::OSType type, uint32 hotSpotId) override { _support.nodeEvent(type, hotSpotId); }
	void viewChanged() override { _support.viewChanged(); }
	void cursorChanged(const QuickTimeVr::CursorRef &cursor) override { _support.cursorChanged(cursor); }
	void showObjectFrame(const QuickTimeVr::ObjectFrame &frame) override {
		if (_support._attached)
			_support.applyObjectFrame(frame, false);
	}
	uint32 objectHotSpotAt(uint32 hotSpotTrackId, uint32 imageTrackId, const Common::Point &point) override {
		return _support.objectHotSpotAt(hotSpotTrackId, imageTrackId, point);
	}
	Common::Rect objectImageBox(uint32 imageTrackId, const Common::Rect &viewRect) override {
		return _support.objectImageBox(imageTrackId, viewRect);
	}
	bool hasSound() const override { return _support.hasSound(); }
	int volume() const override { return _support._movie.volume(); }
	void setVolume(int volume) override { _support._movie.setVolume((int16)volume); }

private:
	VrSupport &_support;
};

VrSupport::VrSupport(ModernMovie &movie) : _movie(movie), _viewTrack(nullptr), _modifiers(0), _attached(false), _viewChanged(false), _holdFrame(false), _frameHeld(false) {
}

VrSupport::~VrSupport() {
	// The handlers outlive the player that they were given
	for (uint i = 0; i < _movie.trackCount(); i++) {
		VrViewHandler *view = VrViewHandler::from(_movie.trackAt(i)->handler());
		if (view)
			view->detach();
	}
}

void VrSupport::cursorChanged(const QuickTimeVr::CursorRef &cursor) {
	if (_player)
		_hostCursor.show(_player->cursorImage(cursor));
}

void VrSupport::trackPointer(const Common::Event &event, bool handled) {
	if (_player)
		_hostCursor.trackPointer(*_player, event, handled);
}

VrSupport *VrSupport::create(ModernMovie &movie) {
	if (QuickTimeVr::choosePlayerKind(movie.runtime().version(), movie.info()) == QuickTimeVr::kPlayerNone)
		return nullptr;

	Common::ScopedPtr<VrSupport> support(new VrSupport(movie));
	if (!support->makePlayer())
		return nullptr;

	support->attachHandlers();
	return support.release();
}

// The view lies in the track that holds the world of the movie, or in the one that the movies of
// the first format have instead
void VrSupport::findView() {
	static const OSType kTypes[] = {MKTAG('q', 't', 'v', 'r'), MKTAG('p', 'a', 'n', 'o'), MKTAG('S', 'T', 'p', 'n'), MKTAG('v', 'i', 'd', 'e')};

	for (uint t = 0; t < ARRAYSIZE(kTypes) && !_viewTrack; t++) {
		for (uint i = 0; i < _movie.trackCount(); i++) {
			ModernTrack *track = _movie.trackAt(i);
			const int width = track->width() >> 16;
			const int height = track->height() >> 16;

			if (track->mediaType() != kTypes[t] || width <= 0 || height <= 0)
				continue;

			_viewTrack = track;
			_viewRect = Common::Rect(width, height);
			break;
		}
	}
}

bool VrSupport::makePlayer() {
	findView();
	if (!_viewTrack)
		return false;

	// A view is made with 8 bits for each colour and a byte for the alpha channel, as the original
	// made it for every display: a display with another depth has the picture converted by the
	// compositor, which dithers it when the display has fewer than 8 bits for each colour
	_canvasDisplay = DisplayModel::truecolor32();
	_canvasFormat = _canvasDisplay.frameFormat();

	_source.reset(new VrMovieSource(_movie));
	_tiles.reset(new VrTileDecoder(_movie));
	_host.reset(new Host(*this));

	const Options &runtimeOptions = _movie.runtime().options();
	QuickTimeVr::PlayerOptions options;
	options.version = _movie.runtime().version();
	options.source = _source.get();
	options.tiles = _tiles.get();
	options.host = _host.get();
	options.display = &_canvasDisplay;

	// 5.0.2 makes the faces of a cubic panorama, and so its view, in the pixel format of the
	// display, with 16 bits at the least, unless the media asks for high quality, which gives
	// 32 bit pixels
	const VrViewHandler *viewHandler = VrViewHandler::from(_viewTrack->handler());
	const uint depth = _movie.compositor().display().depth;
	if (options.version >= kVersion5_02 && depth < 24 && !(viewHandler && viewHandler->asksHighQuality())) {
		_cubicDisplay = DisplayModel::forDepth(depth < 15 ? 15 : depth);
		options.cubicDisplay = &_cubicDisplay;
	}
	options.resources = runtimeOptions.resources;
	options.ini = runtimeOptions.ini;
	options.viewRect = _viewRect;

	_player.reset(QuickTimeVr::createPlayer(options));
	return _player.get() != nullptr;
}

void VrSupport::attachHandlers() {
	for (uint i = 0; i < _movie.trackCount(); i++) {
		VrViewHandler *view = VrViewHandler::from(_movie.trackAt(i)->handler());
		if (view)
			view->attach(_player.get(), _viewRect, _canvasFormat);
	}
}

MovieController *VrSupport::makeController() {
	return new VrController(*this);
}

uint32 VrSupport::ticks() const {
	return (uint32)((uint64)_movie.runtime().timeSource().millis() * 60 / 1000);
}

bool VrSupport::hasSound() const {
	for (uint i = 0; i < _movie.trackCount(); i++) {
		const ModernTrack *track = _movie.trackAt(i);

		if (track->mediaType() == MKTAG('s', 'o', 'u', 'n') && track->enabled())
			return true;
	}

	return false;
}

Common::Point VrSupport::toView(const Common::Point &point) const {
	const Common::Rect box = _movie.box();
	const Common::Point inMovie(point.x + box.left, point.y + box.top);

	if (!_viewTrack)
		return inMovie;

	// What lies under the box is the bar of the player, which is drawn as it is and not scaled with
	// the movie
	if (point.y >= box.height())
		return Common::Point(point.x, _viewRect.bottom + point.y - box.height());

	if (!_viewTrack->displayMatrixValid())
		_viewTrack->updateDisplayMatrix();

	Matrix inverse;
	if (!matrixInverse(_viewTrack->displayMatrix(), inverse))
		return inMovie;

	Fixed coordinates[2] = {(Fixed)((uint32)inMovie.x << 16), (Fixed)((uint32)inMovie.y << 16)};
	if (transformPoints(inverse, coordinates, 1) != 0)
		return inMovie;

	return Common::Point(fix2Long(coordinates[0]), fix2Long(coordinates[1]));
}

Common::Point VrSupport::fromView(const Common::Point &point) const {
	if (!_viewTrack)
		return point;

	if (!_viewTrack->displayMatrixValid())
		_viewTrack->updateDisplayMatrix();

	Fixed coordinates[2] = {(Fixed)((uint32)point.x << 16), (Fixed)((uint32)point.y << 16)};
	if (transformPoints(_viewTrack->displayMatrix(), coordinates, 1) != 0)
		return point;

	return Common::Point(fix2Long(coordinates[0]), fix2Long(coordinates[1]));
}

uint32 VrSupport::objectHotSpotAt(uint32 hotSpotTrackId, uint32 imageTrackId, const Common::Point &point) {
	if (!_objectHotSpots)
		_objectHotSpots.reset(new VrObjectHotSpots(_movie));

	return _objectHotSpots->idAt(hotSpotTrackId, imageTrackId, fromView(point));
}

void VrSupport::movieAssembled() {
	nodeEntered();
}

void VrSupport::attach() {
	if (_attached)
		return;

	_attached = true;
	if (!_player)
		return;

	QuickTimeVr::ObjectFrame frame;
	if (_player->objectFrame(frame))
		applyObjectFrame(frame, false);
}

// The movie goes to the time at which the node starts, or for an object to the time of its frame,
// so that the tracks that the node is made of are the ones that show
void VrSupport::nodeEntered() {
	if (!_player)
		return;

	const QuickTimeVr::NodeData *node = _player->node();
	if (!node)
		return;

	// The frames of an object are shown by its view, which takes the tracks over when it is used
	QuickTimeVr::ObjectFrame frame;
	if (_player->objectFrame(frame)) {
		if (_attached)
			applyObjectFrame(frame, false);

		return;
	}

	if (_movie.getCurrentTime() != node->entry.startTime)
		_movie.setCurrentTime(node->entry.startTime);

	if (!_movie.inTask())
		_movie.updateMovie();
}

void VrSupport::viewChanged() {
	// The player that is still being made has entered its first node and tells nobody yet
	if (!_player)
		return;

	QuickTimeVr::ObjectFrame frame;
	if (_player->objectFrame(frame)) {
		if (_attached) {
			if (_holdFrame)
				_frameHeld = true;
			else
				applyObjectFrame(frame, false);
		}

		return;
	}

	// The next task of the movie draws the view again; a movie that stands is told that its picture
	// is out of date
	if (!_movie.inTask())
		_movie.updateMovie();
	else if (_movie.runtime().version() < kVersion4_12)
		_viewChanged = true;
}

void VrSupport::updateHeldView() {
	if (!_viewChanged)
		return;

	_viewChanged = false;
	_movie.taskMovie(0);
}

// The track that holds the nodes of the world, where the scripts of the nodes belong
ModernTrack *VrSupport::worldTrack() const {
	for (uint i = 0; i < _movie.trackCount(); i++) {
		ModernTrack *track = _movie.trackAt(i);

		if (track->mediaType() == MKTAG('q', 't', 'v', 'r') && track->enabled())
			return track;
	}

	return nullptr;
}

void VrSupport::wiredActionsEnabled() {
	if (_player)
		_player->announceNode();
}

// The script of an event of the node or of one of its hot spots runs for the track of the nodes
void VrSupport::nodeEvent(QuickTime::OSType type, uint32 hotSpotId) {
	WiredEngine *engine = _movie.wired();
	const QuickTimeVr::NodeData *node = _player ? _player->node() : nullptr;

	if (engine && node)
		wiredRunNodeScript(*engine, worldTrack(), node->info, type, hotSpotId);
}

// The track of the object holds the matrix and the clip that the image tracks of its nodes take
ModernTrack *VrSupport::objectTrack() const {
	for (uint i = 0; i < _movie.trackCount(); i++) {
		ModernTrack *track = _movie.trackAt(i);

		if (track->mediaType() == MKTAG('o', 'b', 'j', 'e') && track->enabled())
			return track;
	}

	return nullptr;
}

Common::Rect VrSupport::objectImageBox(uint32 imageTrackId, const Common::Rect &viewRect) {
	const ModernTrack *image = _movie.trackById(imageTrackId);
	if (!image)
		return viewRect;

	// The image takes the matrix and the clip of the track of the object, when there is one besides it
	const ModernTrack *object = objectTrack();
	Matrix placed;
	matrixIdentity(placed);
	bool hasClip = false;

	if (object && object != image) {
		placed = object->matrix();
		hasClip = object->clip() != nullptr;
	}

	Matrix inMovie = placed;
	matrixConcat(_movie.matrix(), inMovie);

	Common::Rect box(0, 0, fixRound(image->width()), fixRound(image->height()));
	transformRect(inMovie, box);

	const ModernTrack *nodes = worldTrack();
	if (!nodes || matrixType(placed) != kMatrixIdentity || hasClip || image->matte())
		return box;

	// An image that is smaller than the track of the nodes is in the middle of it
	Common::Rect around(0, 0, fixRound(nodes->width()), fixRound(nodes->height()));
	transformRect(nodes->matrix(), around);

	const int boxWidth = box.width();
	const int boxHeight = box.height();
	const int aroundWidth = around.width();
	const int aroundHeight = around.height();

	if (box == around || (boxWidth == aroundWidth && boxHeight == aroundHeight) || aroundWidth < boxWidth || aroundHeight < boxHeight)
		return box;

	Common::Rect centered = around;

	if (aroundWidth > boxWidth) {
		centered.left = around.left + (aroundWidth - boxWidth) / 2;
		centered.right = centered.left + boxWidth;
	}

	if (aroundHeight > boxHeight) {
		centered.top = around.top + (aroundHeight - boxHeight) / 2;
		centered.bottom = centered.top + boxHeight;
	}

	return centered;
}

// The picture of an object is the frame of the image track at the time of the view. A view that is
// zoomed gives the track the matrix and the clip that it asks for; a view that shows the track as
// it is leaves the matrix and the clip of the file (a track that the file moved or scaled stays
// where the file put it).
bool VrSupport::viewLagsTask() const {
	return _player && _movie.runtime().version() < kVersion4_12 && _player->nodeType(_player->nodeId()) == QuickTimeVr::kNodeObject;
}

void VrSupport::applyHeldFrame() {
	if (!_frameHeld)
		return;

	_frameHeld = false;

	QuickTimeVr::ObjectFrame frame;
	if (_attached && _player && _player->objectFrame(frame))
		applyObjectFrame(frame, true);
}

void VrSupport::applyObjectFrame(const QuickTimeVr::ObjectFrame &frame, bool forNextTask) {
	if (!_player)
		return;

	const QuickTimeVr::NodeData *node = _player->node();
	ModernTrack *image = node ? _movie.trackById(node->object.imageTrackId) : nullptr;

	if (image) {
		const Common::Rect whole(0, 0, fix2Long(image->width()), fix2Long(image->height()));
		const bool clipped = !frame.clip.isEmpty() && frame.clip != whole;

		if (!matrixEqual(image->matrix(), frame.matrix))
			image->setMatrix(frame.matrix);

		// The clip that the file gave the track is not kept: the track has the clip of the view
		if (clipped) {
			const Region region(frame.clip);
			if (!image->clip() || *image->clip() != region)
				image->setClip(&region);
		} else if (image->clip()) {
			image->setClip(nullptr);
		}
	}

	if (_movie.getCurrentTime() != frame.movieTime) {
		if (forNextTask)
			_movie.setCurrentTimeForNextTask(frame.movieTime);
		else
			_movie.setCurrentTime(frame.movieTime);
	}

	if (!_movie.inTask())
		_movie.updateMovie();
}

} // End of namespace QuickTimeModern

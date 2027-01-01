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

#include "video/quicktime/modern/vr_handler.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/movie.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

class VrShellComponent : public MediaHandlerComponent {
public:
	explicit VrShellComponent(OSType mediaType) : _mediaType(mediaType) {}

	MediaHandler *createHandler() override { return new VrShellHandler(_mediaType); }

private:
	OSType _mediaType;
};

class VrViewComponent : public MediaHandlerComponent {
public:
	MediaHandler *createHandler() override { return new VrViewHandler(kVrPanoramaMediaType); }
};

class VrFirstFormatComponent : public MediaHandlerComponent {
public:
	MediaHandler *createHandler() override { return new VrViewHandler(kVrPanorama1MediaType); }
};

} // End of anonymous namespace

ComponentResult VrShellHandler::initialize(MediaHost &host, const MediaInit &init) {
	setCapabilities(kHandlerNoIdle, kHandlerNoIdle);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	// The track has the size of the view but no picture: its area does not hide the tracks behind
	// it, which is how the movie treats a track that is not drawn where its size says; the movie
	// counts its size for the box through drawsNothing()
	host.setMatrixDirty(true);
	return kNoErr;
}

ComponentResult VrShellHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	return kNoErr;
}

VrViewHandler::VrViewHandler(OSType mediaType) : _mediaType(mediaType), _player(nullptr), _canvas(nullptr) {
}

VrViewHandler::~VrViewHandler() {
	releaseCanvas();
}

ComponentResult VrViewHandler::initialize(MediaHost &host, const MediaInit &init) {
	// The track has a picture of its own, which the movie puts into its own through the matrix of
	// the track
	const uint32 capabilities = kHandlerHasSpatial | kHandlerWantsTime | kHandlerNeedsBuffer;
	setCapabilities(capabilities, capabilities);
	return GenericMediaHandler::initialize(host, init);
}

VrViewHandler *VrViewHandler::from(MediaHandler *handler) {
	if (!handler || (handler->mediaType() != kVrPanoramaMediaType && handler->mediaType() != kVrPanorama1MediaType))
		return nullptr;

	return static_cast<VrViewHandler *>(handler);
}

void VrViewHandler::attach(QuickTimeVr::Player *player, const Common::Rect &view, const Graphics::PixelFormat &format) {
	if (_canvas && (_view != view || _format != format))
		releaseCanvas();

	_player = player;
	_view = view;
	_format = format;
	invalidate();
}

bool VrViewHandler::asksHighQuality() const {
	return (playHints() & kHintHighQuality) != 0;
}

void VrViewHandler::detach() {
	_player = nullptr;
}

void VrViewHandler::releaseCanvas() {
	if (_canvas && isInitialized())
		host().compositor().releaseLayer(_canvas);

	_canvas = nullptr;
}

ComponentResult VrViewHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;

	if (!_player || !target || _view.isEmpty())
		return kNoErr;

	const bool wanted = (flags & kTaskForce) != 0 || _player->needsDraw();
	if (!wanted)
		return kNoErr;

	if (flags & kTaskReportOnly) {
		result |= kResultDue;
		return kNoErr;
	}

	if (drawView(*target))
		result |= kResultDrew;

	return kNoErr;
}

bool VrViewHandler::drawView(Layer &target) {
	Graphics::ManagedSurface &surface = target.surface();
	const bool plain = matrixType(drawMatrix()) == kMatrixIdentity;

	// the view is made in the format that the node asks for, the one of the player otherwise
	const Graphics::PixelFormat *nodeFormat = _player->viewFormat();
	const Graphics::PixelFormat &format = nodeFormat ? *nodeFormat : _format;

	// The view of the format of the layer, at the place where the view is, is drawn into the layer
	// itself
	if (plain && surface.format == format && surface.w >= _view.right && surface.h >= _view.bottom)
		return _player->draw(surface);

	Compositor &compositor = host().compositor();
	if (_canvas && _canvas->surface().format != format)
		releaseCanvas();

	if (!_canvas)
		_canvas = compositor.newLayer(Common::Rect(_view.right, _view.bottom), format);

	if (!_player->draw(_canvas->surface()))
		return false;

	// A layer with a palette or with fewer than 8 bits for each colour takes the picture dithered
	GraphicsMode mode;
	mode.mode = compositor.display().depth < 24 ? (uint16)kModeDitherCopy : (uint16)kModeSrcCopy;
	compositor.drawMoved(*_canvas, Common::Rect(_view.right, _view.bottom), drawMatrix(), nullptr, nullptr, mode, &target);
	return true;
}

MediaHandlerComponent *createVrWorldHandlerComponent(const MediaServices &services) {
	return new VrShellComponent(kVrWorldMediaType);
}

MediaHandlerComponent *createVrObjectHandlerComponent(const MediaServices &services) {
	return new VrShellComponent(kVrObjectMediaType);
}

MediaHandlerComponent *createVrPanoramaHandlerComponent(const MediaServices &services) {
	return new VrViewComponent();
}

MediaHandlerComponent *createVrFirstFormatHandlerComponent(const MediaServices &services) {
	return new VrFirstFormatComponent();
}

} // End of namespace QuickTimeModern

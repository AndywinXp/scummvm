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

#include "common/ptr.h"

#include "video/quicktime/display.h"
#include "video/quicktime/vr/cubic.h"
#include "video/quicktime/vr/legacy.h"
#include "video/quicktime/vr/nodes.h"
#include "video/quicktime/vr/object.h"
#include "video/quicktime/vr/panorama.h"
#include "video/quicktime/vr/player.h"
#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVr {

static const QuickTime::OSType kUserControllerType = MKTAG('c', 't', 'y', 'p');
static const QuickTime::OSType kUserNavigation = MKTAG('N', 'A', 'V', 'G');
static const QuickTime::OSType kControllerPanorama1 = MKTAG('S', 'T', 'p', 'n');
static const QuickTime::OSType kControllerObject1 = MKTAG('s', 't', 'n', 'a');

PlayerKind choosePlayerKind(QuickTime::Version version, const QuickTime::MovieInfo &info) {
	if (version >= QuickTime::kVersion3_0)
		return detectFormat(info) == kFormatNone ? kPlayerNone : kPlayerVr2;

	const QuickTime::UserDataItem *controller = findUserData(info, kUserControllerType);
	if (controller) {
		if (controller->data.size() < 4)
			return kPlayerNone;

		QuickTime::OSType name = READ_BE_UINT32(&controller->data[0]);
		if (name == kControllerPanorama1 && version == QuickTime::kVersion2_12)
			return kPlayerLegacyPanorama;

		if (name == kControllerObject1 && version == QuickTime::kVersion2_12)
			return kPlayerLegacyObject;

		return kPlayerNone;
	}

	if (findUserData(info, kUserNavigation) && (version == QuickTime::kVersion2_01 || version == QuickTime::kVersion2_12))
		return kPlayerNavigation;

	return kPlayerNone;
}

Player *createPlayer(const PlayerOptions &options) {
	if (!options.source || !options.tiles || !options.host)
		return nullptr;

	PlayerKind kind = choosePlayerKind(options.version, options.source->info());
	if (kind == kPlayerNone)
		return nullptr;

	if (kind == kPlayerVr2)
		return createVr2Player(options);

	return createLegacyPlayer(options, kind);
}

namespace {

/**
 * Makes the three kinds of view and answers what depends on which kind a view
 * is: the panorama of a cylinder, a cube and an object.
 */
class RealViewFactory : public ViewFactory {
public:
	RealViewFactory(QuickTime::Version version, TileDecoder &decoder, const Graphics::PixelFormat &format, const Graphics::PixelFormat &cubeFormat, const Common::Rect &viewRect)
		: _version(version), _decoder(decoder), _format(format), _cubeFormat(cubeFormat), _viewRect(viewRect), _cube(nullptr) {}

	NodeView *createView(const NodeData &node) override {
		_cube = nullptr;

		if (node.entry.type == kNodeObject)
			return new ObjectView(_version, node, node.entry.startTime);

		if (node.panorama.cubic) {
			Common::ScopedPtr<CubicView> cube(new CubicView(_version, node));

			if (!cube->load(_decoder, _cubeFormat))
				return nullptr;

			_cube = cube.get();
			return cube.release();
		}

		Common::ScopedPtr<PanoramaView> panorama(new PanoramaView(_version, node));
		if (!panorama->load(_decoder, _format))
			return nullptr;

		return panorama.release();
	}

	float horizontalFieldOfView(NodeView &view) override {
		if (view.type() != kNodePanorama)
			return 0.0f;

		// A cube, and the panoramas of the later releases, are as wide as the picture is.
		if (&view == _cube || _version >= QuickTime::kVersion4_12) {
			if (_viewRect.height() == 0)
				return 0.0f;

			return (float)((double)view.viewState().fieldOfView * (double)_viewRect.width() / (double)_viewRect.height());
		}

		PanoWarpPacket packet;
		if (!static_cast<PanoramaView &>(view).buildPacket(packet))
			return 0.0f;

		return (float)((double)packet.halfHorizontalFieldOfView * 2.0);
	}

	bool previousViewState(NodeView &view, ViewState &state) override {
		if (view.type() != kNodePanorama || &view == _cube)
			return false;

		state = static_cast<PanoramaView &>(view).previousViewState();
		return true;
	}

	bool objectFrame(NodeView &view, const Common::Rect &box, ObjectFrame &frame) override {
		if (view.type() != kNodeObject)
			return false;

		static_cast<ObjectView &>(view).frame(box, frame);
		return true;
	}

	void setObjectBox(NodeView &view, const Common::Rect &box) override {
		if (view.type() == kNodeObject)
			static_cast<ObjectView &>(view).setTrackBox(box);
	}

	ObjectView *objectView(NodeView &view) override {
		return view.type() == kNodeObject ? static_cast<ObjectView *>(&view) : nullptr;
	}

	void objectCell(NodeView &view, float pan, float tilt, int &row, int &column) override {
		row = column = 0;

		if (view.type() == kNodeObject)
			static_cast<ObjectView &>(view).anglesToIndex(pan, tilt, row, column);
	}

	void objectAngles(NodeView &view, int row, int column, float &pan, float &tilt) override {
		pan = tilt = 0.0f;

		if (view.type() == kNodeObject)
			static_cast<ObjectView &>(view).indexToAngles(row, column, pan, tilt);
	}

private:
	QuickTime::Version _version;
	TileDecoder &_decoder;
	Graphics::PixelFormat _format;
	Graphics::PixelFormat _cubeFormat;
	Common::Rect _viewRect;
	const NodeView *_cube;
};

/**
 * Where the picture of the movie lies when the host does not say: the size of the
 * track that the nodes are in.
 */
Common::Rect defaultViewRect(const MovieSource &source) {
	static const QuickTime::OSType kTrackTypes[] = {MKTAG('q', 't', 'v', 'r'), MKTAG('p', 'a', 'n', 'o'), MKTAG('S', 'T', 'p', 'n'), MKTAG('v', 'i', 'd', 'e')};

	for (uint i = 0; i < ARRAYSIZE(kTrackTypes); i++) {
		const QuickTime::TrackInfo *track = source.findTrack(kTrackTypes[i]);

		if (track && (track->width >> 16) > 0 && (track->height >> 16) > 0)
			return Common::Rect(0, 0, track->width >> 16, track->height >> 16);
	}

	return Common::Rect();
}

} // End of anonymous namespace

Player *createVr2Player(const PlayerOptions &options) {
	if (!options.source || !options.tiles || !options.host)
		return nullptr;

	World *world = World::open(*options.source, options.version);
	if (!world)
		return nullptr;

	PlayerOptions made = options;
	if (made.viewRect.isEmpty())
		made.viewRect = defaultViewRect(*options.source);

	const QuickTime::DisplayModel fallback = QuickTime::DisplayModel::forDepth(32);
	const Graphics::PixelFormat format = options.display ? options.display->frameFormat() : fallback.frameFormat();
	const Graphics::PixelFormat cubeFormat = options.cubicDisplay ? options.cubicDisplay->frameFormat() : format;
	ViewFactory *views = new RealViewFactory(options.version, *options.tiles, format, cubeFormat, made.viewRect);
	Common::ScopedPtr<Vr2Player> player(new Vr2Player(made, new WorldNodes(world), views));

	if (player->start() != kErrNone)
		return nullptr;

	return player.release();
}

} // End of namespace QuickTimeVr

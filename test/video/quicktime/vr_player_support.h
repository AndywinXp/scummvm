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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_SUPPORT_H

// What the tests of the player and of its input share: a host with a clock that the test sets and a
// log of what it was told, a view that keeps its limits and records what it is asked, and a table
// of nodes. None of them reads a movie.

#include "common/array.h"
#include "common/str.h"

#include "common/memstream.h"
#include "common/ptr.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/vr/nodes.h"
#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVrPlayerTest {

// A host whose clock the test sets in milliseconds; what the player tells it is written to a log
// that the tests compare.
class ScriptHost : public QuickTimeVr::PlayerHost {
public:
	ScriptHost() : now(1000), modifierFlags(0), allowLeaving(true), changes(0) {}

	uint32 ticks() const override { return 3u * (now / 5u) / 10u; }
	uint64 microseconds() const override { return (uint64)now * 1000u; }
	int modifiers() const override { return modifierFlags; }

	bool leavingNode(uint32 fromId, uint32 toId) override {
		log += Common::String::format("leave %u>%u;", fromId, toId);
		return allowLeaving;
	}

	void enteringNode(uint32 nodeId) override { log += Common::String::format("enter %u;", nodeId); }

	void mouseOverHotSpot(uint32 id, QuickTimeVr::HotSpotEvent event) override {
		static const char *const names[] = {"enter", "within", "leave"};
		log += Common::String::format("over %s %u;", names[event], id);
	}

	void openUrl(const Common::String &url) override { log += "url " + url + ";"; }
	void statusText(const Common::String &text) override { log += "status '" + text + "';"; }

	void cursorChanged(const QuickTimeVr::CursorRef &cursor) override {
		if (cursor.arrow)
			log += "cursor arrow;";
		else
			log += Common::String::format("cursor %d;", cursor.resourceId);
	}

	void viewChanged() override { changes++; }

	uint32 now;
	int modifierFlags;
	bool allowLeaving;
	uint changes;
	Common::String log;
};

// A hot spot that a fake view finds by a rectangle of its picture.
struct HotSpotArea {
	Common::Rect area;
	uint32 id;
};

// A view that holds its limits and its angles as plain numbers and records what it is asked. Its
// pan wraps when the limits cover a turn.
class FakeView : public QuickTimeVr::NodeView {
public:
	explicit FakeView(QuickTime::OSType nodeType)
		: _type(nodeType), minPan(0.0f), maxPan(6.2831853f), minTilt(-1.0f), maxTilt(1.0f), minFov(0.1f), maxFov(2.0f), horizontal(1.5f),
		  draws(0), lastMode(QuickTimeVr::kImagingStatic), width(0), height(0), resets(0), hasDefaults(false) {
		state.fieldOfView = 1.0f;
		for (int i = 0; i < 3; i++)
			constraintMin[i] = constraintMax[i] = 0.0f;
	}

	QuickTime::OSType type() const override { return _type; }

	void setViewSize(int w, int h) override {
		width = w;
		height = h;
	}

	// The default view is the one that the factory made the view with, when it made one
	void resetToDefaults() override {
		resets++;
		if (hasDefaults) {
			state = defaults;
			return;
		}

		state = QuickTimeVr::ViewState();
		state.fieldOfView = 1.0f;
	}

	int32 setPan(float value) override {
		calls += Common::String::format("pan %.6f;", (double)value);
		return keep(value, minPan, maxPan, state.pan);
	}

	int32 setTilt(float value) override {
		calls += Common::String::format("tilt %.6f;", (double)value);
		return keep(value, minTilt, maxTilt, state.tilt);
	}

	int32 setFieldOfView(float value) override {
		calls += Common::String::format("fov %.6f;", (double)value);
		return keep(value, minFov, maxFov, state.fieldOfView);
	}

	int32 setViewCenter(float x, float y) override {
		calls += Common::String::format("center %.3f,%.3f;", (double)x, (double)y);
		state.centerX = x;
		state.centerY = y;
		return QuickTimeVr::kErrNone;
	}

	QuickTimeVr::ViewState viewState() const override { return state; }

	int32 getLimits(QuickTimeVr::ViewKind kind, float &minimum, float &maximum) const override {
		switch (kind) {
		case QuickTimeVr::kViewPan:
			minimum = minPan;
			maximum = maxPan;
			return QuickTimeVr::kErrNone;
		case QuickTimeVr::kViewTilt:
			minimum = minTilt;
			maximum = maxTilt;
			return QuickTimeVr::kErrNone;
		case QuickTimeVr::kViewFieldOfView:
			minimum = minFov;
			maximum = maxFov;
			return QuickTimeVr::kErrNone;
		default:
			break;
		}

		return QuickTimeVr::kErrUnimplemented;
	}

	int32 getConstraints(QuickTimeVr::ViewKind kind, float &minimum, float &maximum) const override { return getLimits(kind, minimum, maximum); }

	int32 setConstraints(QuickTimeVr::ViewKind kind, float minimum, float maximum) override {
		calls += Common::String::format("constraints %d %.6f %.6f;", (int)kind, (double)minimum, (double)maximum);
		return QuickTimeVr::kErrNone;
	}

	int32 wrapAndConstrain(QuickTimeVr::ViewKind kind, float value, float &result) const override {
		float minimum, maximum;

		if (getLimits(kind, minimum, maximum) != QuickTimeVr::kErrNone)
			return QuickTimeVr::kErrUnimplemented;

		result = value;
		if (value < minimum) {
			result = minimum;
			return QuickTimeVr::kErrConstrained;
		}

		if (value > maximum) {
			result = maximum;
			return QuickTimeVr::kErrConstrained;
		}

		return QuickTimeVr::kErrNone;
	}

	uint32 constraintStatus() const override {
		uint32 status = 0;

		if (state.pan >= maxPan)
			status |= QuickTimeVr::kLimitPanHigh;

		if (state.pan <= minPan)
			status |= QuickTimeVr::kLimitPanLow;

		if (state.tilt >= maxTilt)
			status |= QuickTimeVr::kLimitTiltHigh;

		if (state.tilt <= minTilt)
			status |= QuickTimeVr::kLimitTiltLow;

		if (state.fieldOfView <= minFov)
			status |= QuickTimeVr::kLimitFovMin;

		if (state.fieldOfView >= maxFov)
			status |= QuickTimeVr::kLimitFovMax;

		return status;
	}

	bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const override {
		pan = state.pan + (float)(point.x - 80) * 0.01f;
		tilt = state.tilt - (float)(point.y - 60) * 0.01f;
		return true;
	}

	bool anglesToPoint(float pan, float tilt, Common::Point &point) const override {
		point.x = 80 + (int)((pan - state.pan) / 0.01f);
		point.y = 60 - (int)((tilt - state.tilt) / 0.01f);
		return true;
	}

	uint32 hotSpotAt(const Common::Point &point) override {
		for (uint i = 0; i < areas.size(); i++) {
			if (areas[i].area.contains(point))
				return areas[i].id;
		}

		return 0;
	}

	void visibleHotSpots(Common::Array<uint32> &ids) override {
		for (uint i = 0; i < areas.size(); i++)
			ids.push_back(areas[i].id);
	}

	void setImaging(QuickTimeVr::ImagingMode mode, QuickTimeVr::ImagingProperty property, uint32 value) override {
		calls += Common::String::format("imaging %d %d %u;", (int)mode, (int)property, value);
	}

	bool drawsItself() const override { return _type == QuickTimeVr::kNodePanorama; }

	bool needsDraw() const override { return false; }

	bool draw(Graphics::ManagedSurface &target, const Common::Rect &area, QuickTimeVr::ImagingMode mode) override {
		draws++;
		lastMode = mode;
		return true;
	}

	QuickTime::OSType _type;
	QuickTimeVr::ViewState state;
	float minPan, maxPan, minTilt, maxTilt, minFov, maxFov;
	float constraintMin[3], constraintMax[3];
	float horizontal;
	Common::Array<HotSpotArea> areas;
	Common::String calls;
	int draws;
	QuickTimeVr::ImagingMode lastMode;
	int width, height, resets;
	bool hasDefaults;
	QuickTimeVr::ViewState defaults;

private:
	// The value goes in when it is inside the limits and is cut to them when it is not.
	static int32 keep(float value, float minimum, float maximum, float &target) {
		if (value < minimum) {
			target = minimum;
			return QuickTimeVr::kErrConstrained;
		}

		if (value > maximum) {
			target = maximum;
			return QuickTimeVr::kErrConstrained;
		}

		target = value;
		return QuickTimeVr::kErrNone;
	}
};

class FakeNodes : public QuickTimeVr::NodeSource {
public:
	FakeNodes() : _default(1), loads(0) {}

	// Add a node; the type is kNodePanorama or kNodeObject.
	QuickTimeVr::NodeData &add(uint32 id, QuickTime::OSType type) {
		QuickTimeVr::NodeData data;
		data.entry.id = id;
		data.entry.type = type;
		data.entry.startTime = (int32)(id * 100);
		_nodes.push_back(data);
		return _nodes.back();
	}

	void setDefault(uint32 id) { _default = id; }

	QuickTimeVr::MovieFormat format() const override { return QuickTimeVr::kFormatVr2; }
	uint nodeCount() const override { return _nodes.size(); }
	const QuickTimeVr::NodeEntry &nodeAt(uint index) const override { return _nodes[index].entry; }

	const QuickTimeVr::NodeEntry *findNode(uint32 id) const override {
		for (uint i = 0; i < _nodes.size(); i++) {
			if (_nodes[i].entry.id == id)
				return &_nodes[i].entry;
		}

		return nullptr;
	}

	uint32 defaultNodeId() const override { return _default; }
	const QuickTimeVr::ImagingSettings &imaging(QuickTimeVr::ImagingMode mode) const override { return mode == QuickTimeVr::kImagingMotion ? motion : still; }

	int32 loadNode(uint32 id, QuickTimeVr::NodeData &data) override {
		loads++;

		for (uint i = 0; i < _nodes.size(); i++) {
			if (_nodes[i].entry.id == id) {
				if (_nodes[i].entry.type != QuickTimeVr::kNodePanorama && _nodes[i].entry.type != QuickTimeVr::kNodeObject)
					return QuickTimeVr::kErrInvalidNodeType;

				data = _nodes[i];
				return QuickTimeVr::kErrNone;
			}
		}

		return QuickTimeVr::kErrNodeNotFound;
	}

	// A cursor that the movie carries
	void addCursor(QuickTime::OSType type, int32 id, const byte *data, uint size) {
		CursorData cursor;

		cursor.type = type;
		cursor.id = id;
		cursor.bytes.resize(size);
		memcpy(cursor.bytes.data(), data, size);
		_cursors.push_back(cursor);
	}

	bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const override {
		for (uint i = 0; i < _cursors.size(); i++) {
			if (_cursors[i].type == type && _cursors[i].id == id) {
				data = _cursors[i].bytes;
				return true;
			}
		}

		return false;
	}

	QuickTimeVr::ImagingSettings still;
	QuickTimeVr::ImagingSettings motion;
	int loads;

private:
	struct CursorData {
		QuickTime::OSType type;
		int32 id;
		Common::Array<byte> bytes;
	};

	uint32 _default;
	Common::Array<QuickTimeVr::NodeData> _nodes;
	Common::Array<CursorData> _cursors;
};

// Makes the fake views. The test reads the last one that was made; it lives as long as the player
// that owns it.
class FakeFactory : public QuickTimeVr::ViewFactory {
public:
	FakeFactory() : last(nullptr), failNext(false), grid(true) {}

	QuickTimeVr::NodeView *createView(const QuickTimeVr::NodeData &node) override {
		if (failNext) {
			failNext = false;
			return nullptr;
		}

		FakeView *view = new FakeView(node.entry.type);

		if (node.entry.type == QuickTimeVr::kNodeObject) {
			const QuickTimeVr::ObjectSample &object = node.object;
			view->minPan = object.minPan;
			view->maxPan = object.maxPan;
			view->minTilt = object.minTilt;
			view->maxTilt = object.maxTilt;
			view->minFov = object.minFieldOfView;
			view->maxFov = object.fieldOfView;
			view->state.pan = object.defaultPan;
			view->state.tilt = object.defaultTilt;
			view->state.fieldOfView = object.defaultFieldOfView;
		} else {
			const QuickTimeVr::PanoramaSample &sample = node.panorama;
			view->minPan = sample.minPan;
			view->maxPan = sample.maxPan;
			view->minTilt = sample.minTilt;
			view->maxTilt = sample.maxTilt;
			view->minFov = sample.minFieldOfView;
			view->maxFov = sample.maxFieldOfView;
			view->state.pan = sample.defaultPan;
			view->state.tilt = sample.defaultTilt;
			view->state.fieldOfView = sample.defaultFieldOfView;
		}

		view->defaults = view->state;
		view->hasDefaults = true;
		last = view;
		built.push_back(node.entry.id);
		return view;
	}

	float horizontalFieldOfView(QuickTimeVr::NodeView &view) override { return static_cast<FakeView &>(view).horizontal; }

	// The grid of an object has its rows and columns at every ten degrees from zero.
	void objectCell(QuickTimeVr::NodeView &view, float pan, float tilt, int &row, int &column) override {
		column = (int)(pan / 0.17453292f + 0.5f);
		row = (int)((1.0f - tilt) / 0.17453292f + 0.5f);
	}

	void objectAngles(QuickTimeVr::NodeView &view, int row, int column, float &pan, float &tilt) override {
		pan = (float)column * 0.17453292f;
		tilt = 1.0f - (float)row * 0.17453292f;
	}

	FakeView *last;
	bool failNext;
	bool grid;
	Common::Array<uint32> built;
};

// Gives every tile a blank picture of the size that its sample description says, so that the real
// views of a movie can be made without decoding.
class BlankTiles : public QuickTimeVr::TileDecoder {
public:
	explicit BlankTiles(QuickTimeVr::MovieSource &source) : _source(source) {}

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
		const QuickTime::TrackInfo *track = _source.info().trackById(trackId);
		QuickTime::ChunkInfo chunk;

		if (!track || !track->media.samples.chunkOfSample(sample, chunk))
			return false;

		const QuickTime::SampleDescription *description = track->media.samples.description(chunk.descriptionId);
		if (!description || description->video.width == 0 || description->video.height == 0)
			return false;

		tile.create(description->video.width, description->video.height, format);
		tile.clear(0);
		return true;
	}

private:
	QuickTimeVr::MovieSource &_source;
};

struct FileMovie {
	Common::Array<byte> bytes;
	Common::ScopedPtr<Common::MemoryReadStream> stream;
	QuickTime::MovieInfo info;
	Common::ScopedPtr<QuickTimeVr::StreamMovieSource> source;

	bool read(const Common::String &path) {
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes) || bytes.empty())
			return false;

		stream.reset(new Common::MemoryReadStream(bytes.data(), bytes.size()));
		QuickTime::Version parseVersion = QuickTime::kVersion2_12;
		if (!QuickTime::parse(stream.get(), parseVersion, info))
			return false;

		source.reset(new QuickTimeVr::StreamMovieSource(info, stream.get()));
		return true;
	}
};

// A player over a table of nodes of one release, with the host and the fakes at hand. The player
// owns the table and the factory.
struct Rig {
	explicit Rig(QuickTime::Version version)
		: version(version), nodes(new FakeNodes()), source(nodes), factory(new FakeFactory()), real(false), player(nullptr) {
		options.version = version;
		options.host = &host;
		options.viewRect = Common::Rect(0, 0, 160, 120);
	}

	~Rig() { delete player; }

	// Take the nodes from a movie of the folder of the movies instead of the table; false when the
	// movie is not there or is not one. With real views the player is the one that a host gets for
	// the movie, with blank pictures for the tiles.
	bool useMovie(const Common::String &path, bool realViews = false) {
		if (!movie.read(path))
			return false;

		if (realViews) {
			// The player that a host gets makes its own nodes and views.
			real = true;
			delete nodes;
			nodes = nullptr;
			source = nullptr;
			delete factory;
			factory = nullptr;
			tiles.reset(new BlankTiles(*movie.source));
			return true;
		}

		QuickTimeVr::World *world = QuickTimeVr::World::open(*movie.source, version);
		if (!world)
			return false;

		delete nodes;
		nodes = nullptr;
		source = new QuickTimeVr::WorldNodes(world);
		return true;
	}

	// Make the player once the nodes are added; it enters the default node and a first idle draws
	// it, as the loop of a host does.
	int32 start() {
		if (real) {
			options.source = movie.source.get();
			options.tiles = tiles.get();
			player = QuickTimeVr::createVr2Player(options);
			if (!player)
				return QuickTimeVr::kErrBadNodeData;

			player->idle();
			return QuickTimeVr::kErrNone;
		}

		QuickTimeVr::Vr2Player *made = new QuickTimeVr::Vr2Player(options, source, factory);
		player = made;
		const int32 error = made->start();
		player->idle();
		return error;
	}

	QuickTime::Version version;
	ScriptHost host;
	QuickTimeVr::PlayerOptions options;
	FileMovie movie;
	Common::ScopedPtr<BlankTiles> tiles;
	FakeNodes *nodes;
	QuickTimeVr::NodeSource *source;
	FakeFactory *factory;
	bool real;
	QuickTimeVr::Player *player;
};

} // End of namespace QuickTimeVrPlayerTest

#endif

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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_PANORAMA_H
#define VIDEO_QUICKTIME_VR_LEGACY_PANORAMA_H

#include "common/ptr.h"

#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/vr/legacy_cache.h"
#include "video/quicktime/vr/legacy_movie.h"
#include "video/quicktime/vr/legacy_palette.h"
#include "video/quicktime/vr/legacy_player.h"
#include "video/quicktime/vr/legacy_renderer.h"

/**
 * @file
 * The panorama player of the first generation (QuickTime 2.12).
 *
 * It plays a movie of the first file format that holds a cylindrical panorama:
 * one or more nodes, each a picture that is stored turned by a quarter, with
 * hot spots that link to other nodes. The picture is drawn into a surface of the
 * host by the renderer; the player answers the mouse and the arrow keys as the
 * original did.
 */

namespace QuickTimeVr {

/**
 * The memory that the player takes the host to have. The number of rows of tiles
 * that it keeps follows from it; the host of the original reported this much.
 */
extern const uint32 kLegacyReportedMemory;

class LegacyPanoramaPlayer : public LegacyPlayerBase {
public:
	/**
	 * Make the player of a movie.
	 *
	 * @return the player, 0 when the movie is not a panorama of the first
	 *         format or its display is not one that the player draws on
	 */
	static LegacyPanoramaPlayer *create(const PlayerOptions &options);

	MovieFormat format() const override { return kFormatPanorama1; }
	uint nodeCount() const override;
	uint32 nodeIdAt(uint index) const override;
	uint32 nodeId() const override { return (uint32)_sample.header.nodeId; }
	QuickTime::OSType nodeType(uint32 id) const override;
	int32 goToNode(uint32 id, uint32 validMask, const ViewState *view) override;

	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override;
	float pan() const override { return hostAngle(_currentPan); }
	float tilt() const override { return hostAngle(_currentTilt); }
	float fieldOfView() const override { return hostAngle(_currentFieldOfView); }
	int32 showDefaultView() override;

	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override;
	uint32 constraintStatus() const override { return _renderer->clampFlags(); }
	int32 nudge(int direction) override;

	bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const override;

	uint32 hotSpotAt(const Common::Point &point) override;
	QuickTime::OSType hotSpotType(uint32 id) const override;
	int32 triggerHotSpot(uint32 id) override;

	int32 update(ImagingMode mode) override;
	int32 enableTransition(bool enable) override;
	int32 setTransitionProperty(uint32 property, int32 value) override;
	int32 setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) override;
	bool needsDraw() const override { return _needsDraw; }
	bool draw(Graphics::ManagedSurface &target) override;

	bool handleEvent(const Common::Event &event) override;
	void idle() override;

private:
	// What the picture is made for: the layout of the pictures of the player and what the surface
	// of the host needs.
	enum Output {
		kOutputPalette,    // 8-bit display: 5-5-5 words dithered to the colours of the palette.
		kOutput555,
		kOutput565,
		kOutputRgb24,      // Bytes of red, green and blue.
		kOutputBgr24,      // Bytes of blue, green and red, in rows of a multiple of four bytes.
		kOutputDevice      // As kOutputBgr24; the display (1, 2 or 4 bits) converts the picture.
	};

	enum MouseMessage {
		kMouseDown,
		kMouseUp,
		kMouseIdle
	};

	enum PressState {
		kPressDrag = 1,         // The pointer drags the view.
		kPressModifier = 2,     // A modifier key is held.
		kPressClicked = 3,      // A click on a hot spot is done.
		kPressOnHotSpot = 4     // The pointer is down on a hot spot and may still turn into a click.
	};

	struct HotSpotPress {
		int16 hotSpotId;
		int16 hotSpotIndex;
		uint32 type;
		int16 cursorId;
		int16 flags;
		HotSpotPress() : hotSpotId(0), hotSpotIndex(-1), type(0), cursorId(0), flags(0) {}
	};

	explicit LegacyPanoramaPlayer(const PlayerOptions &options);

	bool setUp();
	bool chooseOutput();
	int configureRenderer();
	int loadNodeAndSetView(int32 nodeSample, int32 *pan, int32 *tilt, int32 *fieldOfView);
	int ensureNodeLoaded();
	void fillNodeData();

	// The manager.
	void setPanAngle(int32 pan);
	void setTiltAngle(int32 tilt);
	void setFieldOfViewAngle(int32 fieldOfView);
	void readViewAngles();
	void updateRenderer();
	void startTransition();
	void stepTransition();
	void nudgeView(int32 horizontalAmount, int32 verticalAmount);
	void dragView(int32 zoomAmount);
	void applyPanTiltView(uint32 quality, int32 horizontalAmount, int32 verticalAmount);
	void applyZoomView(uint32 quality, int32 zoomAmount);
	void setRenderQuality(uint32 quality);
	void resetViewQuality();
	void setViewRect(const Common::Rect &rect);
	int findHotSpot(int16 hotSpotId, uint32 &type, int start = 0) const;
	int findLink(int16 targetId) const;
	int followLink(int hotSpotIndex);
	void hitTestHotSpot(const Common::Point &point, uint16 &hotSpotId);
	bool activateHotSpot(int hotSpotIndex, bool resetQuality);

	// The controller.
	bool handleMouseNavigation(MouseMessage message, const Common::Point &point);
	void serviceIdle();
	void changeHotSpot(uint16 hotSpotId);
	bool handleArrowKey(int keycode);
	HotSpotPress pressAt(const Common::Point &point);

	Output _output;
	LegacyLayout _layout;
	bool _redFirst;
	int _rowAlignment;
	LegacyDitherTables _tables;
	Common::ScopedPtr<QuickTime::FrameConverter> _converter; // kOutputDevice
	Graphics::ManagedSurface _canvas;                         // kOutputDevice: the picture before the conversion

	Common::ScopedPtr<LegacyPanoramaMovie> _movie;
	Common::ScopedPtr<LegacyTileCache> _cache;
	Common::ScopedPtr<LegacyPanoramaRenderer> _renderer;
	LegacyNodeSample _sample;
	Common::Rect _viewRect;
	int _horizontalShift;
	Common::Array<byte> _hotSpotMask;
	int32 _lastHotSpotSample;
	int _hotSpotTileWidth;
	int _hotSpotTileHeight;

	// The state of the manager of the original.
	bool _initialized;
	bool _nodeLoaded;
	int32 _currentNodeSample;
	int32 _currentPan;
	int32 _currentTilt;
	int32 _currentFieldOfView;

	// The state of the controller.
	uint32 _renderQuality;
	bool _restoreQualityPending;
	bool _mouseTracking;
	bool _mouseInsideView;
	int _pressState;
	Common::Point _mouseDown;
	uint32 _mouseDownTime;
	HotSpotPress _press;
	Common::Point _mouse;
	int _currentHotSpotId;

	// The transition of the view when it is redrawn: on or off, and how long it takes, in seconds as
	// a number of 16.16.
	bool _transitionEnabled;
	int32 _transitionTime;

	bool _needsDraw;
};

} // End of namespace QuickTimeVr

#endif

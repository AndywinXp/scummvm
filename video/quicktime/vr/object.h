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

#ifndef VIDEO_QUICKTIME_VR_OBJECT_H
#define VIDEO_QUICKTIME_VR_OBJECT_H

#include "common/rect.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The answer of the calls that set a view state outside the states of the
 * object.
 */
static const int32 kErrViewState = -30545;

/** The answer of the calls that name a setting that an object does not have. */
static const int32 kErrSetting = -30548;

/**
 * The answer of the calls that take a value that is outside what the object
 * allows.
 */
static const int32 kErrOutOfRange = -30549;

/**
 * Where the movie has to be to show the view of an object: the time of the
 * frame of the image track and the matrix that zooms and moves the track.
 */
struct ObjectFrame {
	QuickTime::TimeValue movieTime; // The movie time to show.
	QuickTime::TimeValue start;     // The first time of the view: the frames of one view play from start for duration.
	QuickTime::TimeValue duration;
	QuickTime::Matrix matrix;       // The matrix of the image track.
	Common::Rect clip;              // The part of the box of the track that the picture covers.

	ObjectFrame();
};

/** The control settings of an object that a host can read and set. */
enum ObjectControlSetting {
	kControlWrapPan = 1,
	kControlWrapTilt = 2,
	kControlCanZoom = 3,
	kControlReverseHorizontal = 4,
	kControlReverseVertical = 5,
	kControlSwapHorizontalVertical = 6,
	kControlTranslation = 7
};

/** The animation settings of an object that a host can read and set. */
enum ObjectAnimationSetting {
	kAnimationPalindromeViewFrames = 1,
	kAnimationStartFirstViewFrame = 2,
	kAnimationDontLoopViewFrames = 3,
	kAnimationPlayEveryViewFrame = 4,
	kAnimationSyncViewToFrameRate = 0x10,
	kAnimationPalindromeViews = 0x11,
	kAnimationPlayStreamingViews = 0x12
};

/**
 * How a nudge moves the view: by turning it, by moving the centre of a zoomed
 * view, or as the interaction settings say.
 */
enum ObjectNudgeMode {
	kNudgeRotate = 0,
	kNudgeTranslate = 1,
	kNudgeByInteraction = 2
};

/**
 * The view of an object: a grid of pictures that the pan and the tilt choose
 * from, and a zoom that scales and moves the chosen one.
 *
 * Nothing is warped. The angles are rounded to a cell of the grid, the frame of
 * that cell is a time in the movie, and the zoom is a matrix of the image track.
 * The view draws nothing itself (drawsItself() is false): the player gives the
 * movie the ObjectFrame and the movie draws it, which is also what decides the
 * pixels of a zoomed view.
 *
 * The view keeps the pan and tilt that it was given, not the centre of the cell
 * that they fall in. A frame lasts for a view duration, and the movie time inside
 * it is kept when the view moves to another cell, so that the animation of the
 * frames goes on. The view holds where the movie is, and a host that lets the
 * movie play tells the view where it has got to with setMovieTime().
 */
class ObjectView : public NodeView {
public:
	/**
	 * @param node        The node as the world loaded it.
	 * @param trackStart  The movie time at which the image track of the node
	 *                    starts: the first view is a view duration from it.
	 */
	ObjectView(QuickTime::Version version, const NodeData &node, QuickTime::TimeValue trackStart);

	QuickTime::Version version() const { return _version; }

	QuickTime::OSType type() const override { return kNodeObject; }
	bool drawsItself() const override { return false; }

	/**
	 * Tell the view how big the picture is. The image track fills it, so it is the
	 * box that setTrackBox() takes, and the centre of the view is brought inside it
	 * at once.
	 */
	void setViewSize(int width, int height) override;

	/**
	 * Put every setting of the node back as the sample has it, and show the
	 * default view: the limits, the constraints, the zoom and the centre, the
	 * controls, the animation and the view states.
	 */
	void resetToDefaults() override;
	ViewState viewState() const override { return _state; }

	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override;
	int32 setViewCenter(float x, float y) override;
	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override;
	int32 setConstraints(ViewKind kind, float minimum, float maximum) override;
	int32 wrapAndConstrain(ViewKind kind, float value, float &result) const override;
	uint32 constraintStatus() const override;

	/** @name The grid */
	//@{
	/**
	 * The cell of the grid that the pan and the tilt fall in.
	 *
	 * @param pan     In radians.
	 * @param tilt    In radians.
	 * @param row     Receives the row, 0 at the highest tilt.
	 */
	void anglesToIndex(float pan, float tilt, int &row, int &column) const;

	/**
	 * The angles of the centre of a cell, with the bias that the original adds.
	 */
	void indexToAngles(int row, int column, float &pan, float &tilt) const;

	/** The movie time at which the frames of a cell start. */
	QuickTime::TimeValue frameStartTime(int row, int column) const;

	/**
	 * The angles of the view that a time of the image track shows.
	 *
	 * @param time    The time counted from the start of the track.
	 * @param offset  Added to the time.
	 * @param pan     Receives the pan, the first one when the grid has one column.
	 */
	void timeToAngles(QuickTime::TimeValue time, QuickTime::TimeValue offset, float &pan, float &tilt) const;

	/**
	 * Bring a pan and a tilt inside the constraints, wrapping them where the
	 * object wraps.
	 *
	 * @param pan   The pan to bring in, or 0 to leave the pan alone.
	 * @param tilt  The tilt, or 0.
	 * @return the bits of the limits that cut a value: 1 and 2 for the pan, 4 and
	 *         8 for the tilt; 0 when nothing was cut
	 */
	uint32 constrainAngles(float *pan, float *tilt) const;

	/** The grid cell that the frame comes from. */
	int currentRow() const { return _row; }
	int currentColumn() const { return _column; }
	//@}

	/** @name The frame and the zoom */
	//@{
	/**
	 * The frame that shows the view now.
	 *
	 * @param trackBox  The box of the image track in the picture; the box that
	 *                  setTrackBox() was given when this one is empty.
	 * @param frame     Receives the time, the range and the matrix.
	 */
	void frame(const Common::Rect &trackBox, ObjectFrame &frame) const;

	/**
	 * Tell the view where the image track lies in the picture. The centre of a
	 * zoomed view is kept inside it; without a box the centre is not limited.
	 */
	void setTrackBox(const Common::Rect &trackBox);

	/**
	 * The ratio of the unzoomed field of view to the field of view that is
	 * shown.
	 */
	double zoomRatio(float fieldOfView, float referenceFieldOfView) const;

	/**
	 * Keep the centre of a zoomed view where the image still fills the box of the
	 * track.
	 *
	 * @param centerX  The centre to bring inside, or 0 to take the one of the view.
	 * @param centerY  The same for the vertical one.
	 * @return the bits that say where the image left a gap: 0x40 left, 0x80 right,
	 *         0x100 above, 0x200 below; 0 when the box is not known
	 */
	uint32 clampViewCenter(float *centerX, float *centerY) const;
	//@}

	/** @name The movie time */
	//@{
	/**
	 * Where the movie is. The view moves the time when it shows another cell or
	 * state.
	 */
	QuickTime::TimeValue movieTime() const { return _time; }

	/**
	 * Tell the view where the movie is, when the movie moved by itself. Nothing
	 * else changes.
	 */
	void setMovieTime(QuickTime::TimeValue time) { _time = time; }

	/**
	 * Show the view that the movie time falls in: the angles become the ones of
	 * the cell of that time. The host calls this when the movie has moved.
	 */
	void updateFromTime();

	/**
	 * The time of the movie inside the view, as a host reads it. Updates the
	 * view first.
	 */
	QuickTime::TimeValue viewCurrentTime();

	/**
	 * Move the movie inside the frames of the view.
	 *
	 * @param time  Counted from the first frame of the view.
	 * @return kErrNone, or kErrOutOfRange when the time was outside the view and was brought in
	 */
	int32 setViewCurrentTime(QuickTime::TimeValue time);

	/** The duration of a view, of all the views of a state. */
	QuickTime::TimeValue viewDuration() const { return _viewDuration; }
	QuickTime::TimeValue viewStateDuration() const { return _viewStateDuration; }

	QuickTime::TimeValue viewStartTime() const { return _viewStart; }
	//@}

	/** @name View states */
	//@{
	uint16 viewStateCount() const { return _sample.viewStateCount; }
	uint16 currentViewState() const { return _viewState; }
	uint16 defaultViewState() const { return _defaultViewState; }
	uint16 mouseDownViewState() const { return _mouseDownViewState; }

	/**
	 * Show another view state; one outside the states of the object is brought
	 * inside.
	 */
	void setCurrentViewState(uint16 viewState);

	/**
	 * Change the view state that a view starts in, or the one that a press shows.
	 *
	 * @return kErrNone, or kErrViewState when the state was outside and was brought inside
	 */
	int32 setDefaultViewState(int viewState);
	int32 setMouseDownViewState(int viewState);
	//@}

	/** @name Moving by a step */
	//@{
	/**
	 * Move the view by one cell, or the centre by one pixel, in a direction.
	 *
	 * @param direction             The angle in radians counted from the right, 0 to 2 pi.
	 * @param distance              How many cells or pixels.
	 * @param mode                  An ObjectNudgeMode.
	 * @param translateOnMouseDown  The interaction setting that a nudge moves the centre.
	 * @param optionKeyDown         The key that moves the centre instead of turning the view is
	 *                              down.
	 * @return kErrNone, kErrConstrained when the step would leave the limits (the view does
	 *         not move then), or kErrParam for a mode that does not exist
	 */
	int32 nudge(float direction, float distance, int mode, bool translateOnMouseDown, bool optionKeyDown);

	/**
	 * One step of nudge(): the cells that the view moves by, or the pixels that
	 * the centre moves by.
	 *
	 * @param deltaV  Added to the row (to the column of a swapped object), or to the vertical
	 *                centre.
	 * @param deltaH  Added to the column, or to the horizontal centre.
	 * @param mode    An ObjectNudgeMode; kNudgeByInteraction does nothing.
	 */
	int32 nudgeStep(int deltaV, int deltaH, int mode);
	//@}

	/** @name Controls and animation */
	//@{
	int32 getControlSetting(int setting, bool &value) const;
	int32 setControlSetting(int setting, bool value);
	int32 getAnimationSetting(int setting, bool &value) const;
	int32 setAnimationSetting(int setting, bool value);

	bool frameAnimationEnabled() const { return _frameAnimation; }
	bool viewAnimationEnabled() const { return _viewAnimation; }

	/**
	 * Whether the sample of the object says that its frames, or its views, animate: the keys of
	 * an object start and stop an animation that the movie has, and only that.
	 */
	bool sampleAnimatesViewFrames() const { return (_sample.animationSettings & kAnimateViewFrames) != 0; }
	bool sampleAnimatesViews() const { return (_sample.animationSettings & kAnimateViews) != 0; }
	void enableFrameAnimation(bool enable);
	void enableViewAnimation(bool enable);

	/**
	 * The rates of the frames and of the views, in frames or views for a
	 * second.
	 */
	float frameRate() const;
	float viewRate() const;

	/**
	 * @return kErrNone, or kErrOutOfRange when the rate was beyond a hundred
	 * and was brought in
	 */
	int32 setFrameRate(float rate);
	int32 setViewRate(float rate);
	//@}

private:
	QuickTime::Version _version;
	ObjectSample _sample;
	QuickTime::TimeValue _trackStart;
	ViewState _state;
	uint16 _viewState;
	uint16 _defaultViewState;
	uint16 _mouseDownViewState;

	int _columns;
	int _rows;
	float _panRange;
	float _tiltRange;
	QuickTime::TimeValue _viewDuration;
	QuickTime::TimeValue _viewStateDuration;
	float _panConstraintMin;
	float _panConstraintMax;
	float _tiltConstraintMin;
	float _tiltConstraintMax;
	float _fieldOfViewConstraintMin;
	float _fieldOfViewConstraintMax;
	float _fieldOfViewMin;
	float _fieldOfViewMax;
	bool _wrapPan;
	bool _wrapTilt;
	bool _canZoom;
	bool _translation;
	bool _reverseHorizontal;
	bool _reverseVertical;
	bool _swapHorizontalVertical;
	bool _frameAnimation;
	bool _viewAnimation;
	bool _palindromeViewFrames;
	bool _startFirstViewFrame;
	bool _dontLoopViewFrames;
	bool _playEveryViewFrame;
	bool _syncViewToFrameRate;
	bool _palindromeViews;
	bool _playStreamingViews;
	int32 _frameRate;
	int32 _viewRate;
	int _row;
	int _column;
	QuickTime::TimeValue _time;
	QuickTime::TimeValue _viewBase;
	QuickTime::TimeValue _viewStart;
	QuickTime::TimeValue _currentViewTime;
	Common::Rect _trackBox;

	void applyObjectInfo();
	void applyDefaultView();
	void setViewAngles(float pan, float tilt);
	void setViewAnglesIfChanged(float pan, float tilt);
	void setCurrentViewAngles(float pan, float tilt);
	void setViewStateTimes(uint16 viewState);
	void moveTimeInRange(QuickTime::TimeValue time, QuickTime::TimeValue rangeStart, QuickTime::TimeValue rangeDuration);
	int32 setStoredViewState(int viewState, bool mouseDown);
	int32 setRate(float rate, bool frames);
	int32 setAngleConstraints(ViewKind kind, float minimum, float maximum);
	int32 setFieldOfViewConstraints(float minimum, float maximum);
	void applyViewMatrix();
	void zoomMatrix(const Common::Rect &box, QuickTime::Matrix &matrix, Common::Rect &clip) const;
	uint32 constrainPlain(float *pan, float *tilt) const;
	uint32 constrainReordered(float *pan, float *tilt) const;
	bool isEmptyRange(float range) const;
	bool fieldOfViewBelowMinimum(float fieldOfView) const;
	bool fieldOfViewAboveMaximum(float fieldOfView) const;
	int32 nudgeReordered(float direction, float distance, int mode, bool translateOnMouseDown, bool optionKeyDown);
};

} // End of namespace QuickTimeVr

#endif

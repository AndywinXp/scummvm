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

#ifndef VIDEO_QUICKTIME_VR_CUBIC_CAMERA_H
#define VIDEO_QUICKTIME_VR_CUBIC_CAMERA_H

#include "video/quicktime/vr/cubic_math.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * The camera of a cubic panorama: where it looks, how far it may turn and
 * zoom, and the matrices that put the faces of the cube in front of it.
 */

namespace QuickTimeVr {

/** The bits that say which limit a call of the camera had to enforce. */
enum CubicConstraint {
	kConstrainPanHigh = 0x01,
	kConstrainPanLow = 0x02,
	kConstrainTiltHigh = 0x04,
	kConstrainTiltLow = 0x08,
	kConstrainFovMin = 0x10,
	kConstrainFovMax = 0x20
};

/**
 * The state of the view of a cube: the pan, the tilt and the field of view
 * with their limits, and the size of the picture, from which the focal length
 * follows. All angles are in radians and kept as floats, the sums made in
 * doubles.
 *
 * The camera has two kinds of limits. The range of the node, set with
 * setViewLimits(), cuts the limits of the view, set with setPanLimits(),
 * setTiltLimits() and setFieldOfViewLimits(); the view is kept inside those,
 * and the tilt also inside what the field of view leaves of it.
 */
class CubicCamera {
public:
	/**
	 * @param width   The width of the picture in pixels.
	 * @param height  The height of the picture in pixels.
	 */
	CubicCamera(int width, int height);

	/**
	 * Change the size of the picture. When it changed the focal length and the
	 * limits are worked out again, and the view is brought inside them.
	 */
	void setSize(int width, int height);

	int width() const { return _width; }
	int height() const { return _height; }

	/**
	 * Set the range of the node and the limits of the view to it.
	 *
	 * @param wrap     Whether the pan goes around.
	 * @param tiltMax  The highest tilt. A tilt is not kept as it is given: any
	 *                 tilt range of the node is the whole sphere here.
	 * @return the bits of CubicConstraint that the view had to be cut by
	 */
	int setViewLimits(bool wrap, float panMin, float panMax, float tiltMin, float tiltMax);

	void getViewLimits(bool &wrap, float &panMin, float &panMax, float &tiltMin, float &tiltMax) const;

	/**
	 * Set the limits of the pan: cut to the range, and the largest field of
	 * view follows.
	 */
	void setPanLimits(bool wrap, float panMin, float panMax);
	void getPanLimits(bool &wrap, float &panMin, float &panMax) const;

	/**
	 * Set the limits of the tilt, cut to the range, and bring the view inside
	 * them.
	 *
	 * @return the bits of CubicConstraint that the view had to be cut by
	 */
	int setTiltLimits(float tiltMin, float tiltMax);
	void getTiltLimits(float &tiltMin, float &tiltMax) const;

	/**
	 * Set the limits of the field of view: at least a degree and at most the
	 * tilt span and three radians.
	 */
	void setFieldOfViewLimits(float fovMin, float fovMax);
	void getFieldOfViewLimits(float &fovMin, float &fovMax) const;

	/**
	 * Set where the camera looks and bring it inside the limits.
	 *
	 * @param fieldOfView  The vertical field of view; 0 keeps the one it has.
	 * @return the bits of CubicConstraint that the view had to be cut by
	 */
	int setView(float pan, float tilt, float fieldOfView);

	float pan() const { return _pan; }
	float tilt() const { return _tilt; }
	float fieldOfView() const { return _fieldOfView; }
	float focalLength() const { return _focalLength; }

	/**
	 * The lowest and the highest tilt that the centre of the view may have: the
	 * limits of the tilt less what the field of view needs of them.
	 */
	float tiltViewMin() const { return _tiltViewMin; }
	float tiltViewMax() const { return _tiltViewMax; }

	/**
	 * The largest field of view that the limits allow: the one that is set, and
	 * for a pan that does not go around, the one that its span allows.
	 */
	float fieldOfViewMaximum() const { return _fovMaxEffective; }

	/**
	 * The tangent of half the span of the pan limits; infinite when the pan
	 * goes around or spans half a turn or more.
	 */
	float tanHalfPanSpan() const { return _tanHalfPanSpan; }

	/**
	 * The matrix that takes a direction of the world to a pixel of the picture:
	 * the rotation by the pan and the tilt, and the camera.
	 */
	void viewMatrix(CubicMatrix &matrix) const;

private:
	int _width;
	int _height;
	bool _viewLimitsWrap;
	bool _panWraps;
	float _panRangeMin;
	float _panRangeMax;
	float _tiltRangeMin;
	float _tiltRangeMax;
	float _tiltClampMin;
	float _tiltClampMax;
	float _panLimitMin;
	float _panLimitMax;
	float _tiltLimitMin;
	float _tiltLimitMax;
	float _fovMin;
	float _fovMax;
	float _tiltViewMin;
	float _tiltViewMax;
	float _pan;
	float _tilt;
	float _focalLength;
	float _fieldOfView;
	float _tanHalfPanSpan;
	float _fovMaxEffective;

	void updateFocalLength();
	void updateMaxFieldOfView();
	void updateTiltViewRange();
	int constrain(bool fieldOfViewChanged);
	static double wrapAngle(float angle, float rangeMin, float rangeMax);
};

/**
 * The orientation of a face of a cube that has none in its file: the faces go
 * round the horizon and then up and down, and the sequence starts again after
 * six faces.
 *
 * @param face   Receives the orientation.
 */
void cubicDefaultFace(uint index, CubicFace &face);

/**
 * The matrix that takes a pixel of the picture to a pixel of a face, seen
 * from the centre of the cube, for a face of a size and an orientation.
 * Together with the matrix of the camera it gives the projection of the face.
 *
 * @param width   The width of the face in pixels.
 * @param height  The height of the face in pixels.
 */
void cubicFaceMatrix(int width, int height, const CubicFace &face, CubicMatrix &matrix);

/**
 * The pixel of a face that a point of the picture shows.
 *
 * @param x           The point.
 * @param y           The point.
 * @param faceX       Receives the position in the face.
 * @param faceY       Receives the position in the face.
 * @return false when the point does not show the face
 */
bool cubicProjectToFace(const CubicMatrix &projection, int width, int height, float x, float y, float &faceX, float &faceY);

} // End of namespace QuickTimeVr

#endif

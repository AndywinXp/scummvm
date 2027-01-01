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

#ifndef VIDEO_QUICKTIME_COMMON_MATRIX_H
#define VIDEO_QUICKTIME_COMMON_MATRIX_H

#include "common/rect.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/types.h"

namespace QuickTime {

/*
 * The matrices of the movie toolbox, with the rounding and the saturation of
 * the original. A point is a row vector that is multiplied by the matrix, and
 * Matrix::m[row][column] holds
 *
 *   | a  b  u |
 *   | c  d  v |
 *   | tx ty w |
 *
 * The 16.16 numbers a, b, c, d, tx and ty scale, skew and move. u, v and w are
 * 2.30 numbers, which stay 0, 0 and 1.0 (0x40000000) unless the matrix is a
 * perspective one.
 */

enum MatrixType {
	kMatrixIdentity,
	kMatrixTranslate,
	kMatrixScale,
	kMatrixScaleTranslate,
	kMatrixRotate,          // Any other combination of a, b, c and d.
	kMatrixRotateTranslate,
	kMatrixPerspective
};

void matrixIdentity(Matrix &matrix);
MatrixType matrixType(const Matrix &matrix);
bool matrixEqual(const Matrix &first, const Matrix &second);

void matrixTranslate(Matrix &matrix, Fixed horizontal, Fixed vertical);

/**
 * Scale a matrix around a point of the destination.
 *
 * @param aboutX  The horizontal position of the point that stays in place.
 * @param aboutY  The vertical position of the point that stays in place.
 */
void matrixScale(Matrix &matrix, Fixed horizontalScale, Fixed verticalScale, Fixed aboutX, Fixed aboutY);

/** Skew a matrix around a point of the destination. */
void matrixSkew(Matrix &matrix, Fixed skewX, Fixed skewY, Fixed aboutX, Fixed aboutY);

/** Concatenate a matrix with the one that maps a rectangle onto another. */
void matrixMap(Matrix &matrix, const Common::Rect &source, const Common::Rect &destination);

/** Build the matrix that maps the source rectangle onto the destination one. */
void matrixFromRects(Matrix &matrix, const Common::Rect &source, const Common::Rect &destination);

/** destination = destination x source: a point passes the destination first. */
void matrixConcat(const Matrix &source, Matrix &destination);

/**
 * Multiply two matrices the way the legacy releases did to place a track.
 *
 * A point passes @p first and then @p second. Every product is rounded on its
 * own before the sums, and the elements are written in the order of the
 * original, so a result that is also @p first reads its own earlier results.
 */
void matrixMultiply(Matrix &out, const Matrix &first, const Matrix &second);

/**
 * Invert a matrix.
 *
 * @return 1 for the matrices up to the rotating ones, whose inverse is found
 *         whatever the values are (a singular scale gives the largest numbers),
 *         and 0 for the perspective ones.
 */
int matrixInverse(const Matrix &source, Matrix &inverse);

/**
 * Build the matrix that takes the corners of a quadrilateral to the corners of another one.
 *
 * Each quadrilateral is four points, eight 16.16 numbers (x and y of each). The matrix is the
 * product of the inverse of the matrix that maps the unit square onto the first and the one that
 * maps it onto the second, so it has a perspective part when the quadrilaterals are not
 * parallelograms.
 */
void matrixFromQuads(Matrix &matrix, const Fixed source[8], const Fixed destination[8]);

/**
 * Transform points in place.
 *
 * @param points  Pairs of 16.16 numbers.
 * @return 0, or -1 when a perspective matrix cannot transform a point. The
 *         points before it are done.
 */
int transformPoints(const Matrix &matrix, Fixed *points, uint count);

/**
 * Transform a rectangle into the rectangle that bounds the result, rounded to
 * integers.
 *
 * @param quad  When it is not 0, it receives the four transformed corners (left
 *              top, right top, right bottom, left bottom) as eight 16.16
 *              numbers.
 * @return False when the result is rotated or skewed, and so not exactly the
 *         rectangle that was answered.
 */
bool transformRect(const Matrix &matrix, Common::Rect &rect, Fixed *quad = 0);

} // End of namespace QuickTime

#endif

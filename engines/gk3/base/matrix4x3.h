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

#ifndef GK3_BASE_MATRIX4X3_H
#define GK3_BASE_MATRIX4X3_H

#include "common/scummsys.h"

namespace Gk3 {

class Quaternion;

class Matrix4x3 {
public:
	void translateBy(const float *translation);
	void swapYZ();
	void scale(float scaleX, float scaleY, float scaleZ);
	void rotateX(float angle);
	void rotateY(float angle);
	void rotateZ(float angle);
	const Matrix4x3 *multiply(const Matrix4x3 *other);
	void getEulerAngles(float *eulerX, float *eulerY, float *eulerZ) const;
	float *getYawPitchUnscaled(float *yaw, float *pitch) const;
	void compose(const float *scaleFactors, const float *rotationQuat, const float *translation);
	void transformPoints(float *dst, const float *src, int32 count, int32 stride) const;

	float *decompose(float *scaleFactors, float *rotationQuat, float *translation) const;
	void getYawPitch(float *yaw, float *pitch) const;
	void invert();

	float m00;
	float m01;
	float m02;
	float m10;
	float m11;
	float m12;
	float m20;
	float m21;
	float m22;
	float translateX;
	float translateY;
	float translateZ;

	static const Matrix4x3 identity;

private:
	static float vectorDot(const float *a, const float *b);
	static void vectorCross(const float *a, const float *b, float *cross);
	static void matrixMultiply(const float *a, const float *b, float *product);
	static void adjointTranspose(const float *matrix, float *adjointTransposed);
	static Quaternion makeQuaternion(float x, float y, float z, float w);
	static Quaternion quaternionConjugate(const Quaternion &quaternion);
	static Quaternion quaternionMultiply(const Quaternion &left, const Quaternion &right);
	static Quaternion quaternionScale(const Quaternion &quaternion, float scale);
	static Quaternion quaternionFromMatrix(const float *matrix);
	static float matrixNorm(const float *matrix, int transposed);
	static float normInf(const float *matrix);
	static float normOne(const float *matrix);
	static int findMaxCol(const float *matrix);
	static void makeReflector(const float *v, float *u);
	static void reflectCols(float *matrix, const float *u);
	static void reflectRows(float *matrix, const float *u);
	static void doRank1(float *matrix, float *rotation);
	static void doRank2(float *matrix, const float *adjointTransposed, float *rotation);
	static float polarDecomp(const float *matrix, float *rotation, float *symmetric);
	static void spectDecomp(float *eigenvalues, const float *symmetric, float *eigenvectors);
	static Quaternion snuggle(Quaternion quaternion, float *eigenvalues);
	static void decompAffine(const float *affine, float *parts);
	static double determinant2x2(double a0, double a1, double a2, double b0, double b1, double b2);
	static double determinant3x3(double a1, double a2, double a3, double a4, double a5, double a6, double a7, double a8, double a9);
	static double determinant(const double *m);
	static void adjugate(double *m);
};

} // End of namespace Gk3

#endif // GK3_BASE_MATRIX4X3_H

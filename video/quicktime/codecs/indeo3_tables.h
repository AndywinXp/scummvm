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

#ifndef VIDEO_QUICKTIME_CODECS_INDEO3_TABLES_H
#define VIDEO_QUICKTIME_CODECS_INDEO3_TABLES_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * @name Data of the Indeo modules
 *
 * The two modules decode to the same 7 bit samples of luma and chroma and convert them to pixels
 * with the same tables.
 */
//@{
extern const byte kIndeoLumaSource[128];
extern const byte kIndeoChromaSourceV[256];
extern const byte kIndeoChromaSourceU[256];
extern const byte kIndeo3RunClass[256];
extern const byte kIndeo3BorderFilter[1152];
extern const byte kIndeo3DeltaLists[5251];
extern const byte kYvu9LumaTranslation[256];
extern const byte kYvu9ChromaTranslation[256];
//@}

} // End of namespace QuickTime

#endif

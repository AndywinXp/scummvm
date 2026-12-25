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

#include "zerocomico/interface.h"

namespace ZeroComico {

TextTable::TextTable() {
}

TextTable::~TextTable() {
}

void *TextTable::freeLines() {
	return nullptr;
}

const char *TextTable::getLine(uint32) {
	return nullptr;
}

void *Inventory::getSelectedItemIfNamed(char *) {
	return nullptr;
}

void *Inventory::getItem(int) {
	return nullptr;
}

int Inventory::indexOfItem(void *) {
	return 0;
}

int Inventory::indexOfName(char *) {
	return 0;
}

int Inventory::insertItem(void *, int) {
	return 0;
}

int Inventory::removeItem(int) {
	return 0;
}

int Inventory::select(int, int) {
	return 0;
}

int Inventory::deselect(int) {
	return 0;
}

int Inventory::getSelectedIndex() {
	return 0;
}

int Inventory::containsItem(void *) {
	return 0;
}

int MenuInterface::open(World *) {
	return 0;
}

int MenuInterface::close(World *) {
	return 0;
}

Layer *MenuInterface::createOptionsLayer() {
	return nullptr;
}

InterfaceSpan::InterfaceSpan(ZeroComicoEngine *) {
}

TextOverlay::TextOverlay(ZeroComicoEngine *) {
}

TextFont *TextOverlay::createFont(const char *, float) {
	return nullptr;
}

int TextOverlay::setupDraw(int, int) {
	return 0;
}

double TextOverlay::drawText(float, float, int, const char *, ...) {
	return 0.0;
}

int TextOverlay::drawLogLines() {
	return 0;
}

GameImage::GameImage() {
}

int GameImage::load(char *) {
	return 0;
}

int GameImage::loadNamedImage(char *) {
	return 0;
}

int GameImage::drawNamedImage(char *) {
	return 0;
}

void GameImage::loadPointerBitmap(const char *) {
}

int GameImage::blit(int) {
	return 0;
}

void GameImage::setRect(int, int, int, int, int) {
}

void GameImage::release() {
}

Display::Display(ZeroComicoEngine *) {
}

int Display::captureFrame() {
	return 0;
}

int Display::restoreFrame() {
	return 0;
}

TextConsole::TextConsole() {
}

} // End of namespace ZeroComico

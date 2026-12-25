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

TextTable::TextTable(const char *) {
}

TextTable::TextTable() {
}

void *TextTable::reset() {
	return nullptr;
}

int TextTable::addLine(const char *) {
	return 0;
}

int TextTable::load(TextStream *, char *) {
	return 1;
}

Inventory::Inventory() {
}

Inventory::~Inventory() {
}

MenuInterface::MenuInterface(char *) {
}

MenuInterface::~MenuInterface() {
}

int MenuInterface::parse(World *, Character *, TextStream *) {
	return 1;
}

int InterfaceSpan::parsePanel(TextStream *) {
	return 0;
}

int InterfaceSpan::createPanelSprites() {
	return 0;
}

void InterfaceSpan::bindPanelSprites() {
}

int InterfaceSpan::showPanelSprites(int) {
	return 0;
}

int InterfaceSpan::parseIcon(TextStream *) {
	return 0;
}

int InterfaceSpan::createIconSprites() {
	return 0;
}

void InterfaceSpan::bindIconSprites() {
}

int InterfaceSpan::showIconSprites(int) {
	return 0;
}

int TextConsole::drawLine() {
	return 0;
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

InterfaceSpan::InterfaceSpan(ZeroComicoEngine *owner) : engine(owner), panelSpanCount(0), iconSpanCount(0) {
}

TextOverlay::TextOverlay(ZeroComicoEngine *owner) : engine(owner), textOverlayWidth(0), textOverlayReady(0), textOverlayFailed(0),
	textDrawX(0), textDrawY(0), logLineSeconds(0.0f), textOverlayFont(nullptr), logRingHead(0), logRingCount(0), logRingAge(0) {
	memset(logRing, 0, sizeof(logRing));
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

Display::Display(ZeroComicoEngine *owner) : engine(owner), captureSurface(nullptr), cursorHideCounter(0), cursorHotspotX(0),
	cursorHotspotY(0), frameCount(0), framesSinceReset(0) {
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

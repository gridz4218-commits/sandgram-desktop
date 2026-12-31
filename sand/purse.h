/*
Sandgram: the sand of the wallet window. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.

Only paints. Keys, addresses and transfers stay in the code of Telegram.
*/
#pragma once

#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtGui/QFont>

#include <functional>

class QWidget;

namespace Ui {
class AbstractButton;
} // namespace Ui

namespace SandCard {

// A diamond of sand over a QR code. It can be turned with the mouse, a click
// on it blows it up for a moment, a click past it calls the callback.
// The hole is half of the empty square in the middle of the code.
[[nodiscard]] QWidget *MakeDiamond(
	QWidget *parent,
	double hole,
	bool calm,
	std::function<void()> past);

// The digits leave the card as sand and fly away, or come and fall into it.
void FlyDigits(
	QWidget *parent,
	const QRect &card,
	double radius,
	const QString &text,
	const QFont &font,
	const QColor &back,
	const QColor &color,
	bool out);

// A round button with an arrow and a word under it.
[[nodiscard]] Ui::AbstractButton *MakeAction(
	QWidget *parent,
	const QString &text,
	const QFont &font,
	bool up);

// A key that gathers from the sand.
[[nodiscard]] QWidget *MakeKey(QWidget *parent, bool calm);

// The sand hides the words until a click.
[[nodiscard]] Ui::AbstractButton *MakeCover(
	QWidget *parent,
	const QString &text,
	const QFont &font,
	bool calm);

} // namespace SandCard

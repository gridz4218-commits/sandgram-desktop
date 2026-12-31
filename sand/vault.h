/*
Sandgram: the card of the wallet. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.

Only paints. Keys, addresses and transfers stay in the code of Telegram.
*/
#pragma once

#include <QtCore/QRect>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <optional>

class QPainter;

namespace SandCard {

// How long the card gathers from the sand.
inline constexpr auto kOpenDuration = 1500;

// How long it falls back.
inline constexpr auto kCloseDuration = 760;

// A black card with a planet of sand, the light on it follows the angle.
void Paint(
	QPainter &p,
	const QRect &card,
	double radius,
	double angle,
	const std::optional<QColor> &tint);

// The sand flies out of the slot and becomes the card, time is in ms.
void Gather(
	QPainter &p,
	const QRect &slot,
	const QRect &rest,
	const QImage &card,
	int time);

// The label and the button come when the card is ready.
[[nodiscard]] double Around(int time);

void PaintIcon(QPainter &p, const QRectF &area, const QColor &color);

} // namespace SandCard

/*
Sandgram: small moving things above a ready window.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QRect>
#include <QtGui/QImage>
#include <QtGui/QRegion>

#include <functional>
#include <vector>

class QPainter;
class QWidget;

namespace SandOver {

// A transparent widget above a window makes everything below it paint again
// for each frame. Here the pieces of the ready window are kept instead: the
// old places are put back and the new ones are drawn right on the window.
class Layer final {
public:
	explicit Layer(QWidget *widget);
	~Layer();

	// Draws one frame. False if it is impossible on this system, then the
	// widget has to update itself in the usual way.
	bool frame(
		std::vector<QRect> places,
		const std::function<void(QPainter &)> &paint);

	// From the paintEvent, before anything is drawn there: all that is
	// below was just painted, so the kept pieces are taken again. The
	// places are all that will be drawn there, not only in the region.
	void painted(
		QPainter &p,
		const QRegion &region,
		std::vector<QRect> places);

private:
	struct Piece {
		QRect place; // In the widget.
		QImage below;
		bool ready = false;
	};

	friend QRegion Above(QWidget *widget);

	[[nodiscard]] QImage *target() const;
	void crop(std::vector<QRect> &places, const QImage &image) const;
	void take(Piece &piece, const QImage &from, const QRect &part) const;

	QWidget * const _widget;
	std::vector<QRect> _places;
	std::vector<Piece> _pieces;
	const uchar *_bits = nullptr;
	QSize _size;
	QPoint _shift;

};

// A card above the whole window keeps one ready picture of what is below
// it. Then nothing below is painted while the card is opened, though the
// card itself moves, scrolls and plays.
class Below final {
public:
	explicit Below(QWidget *widget) : _widget(widget) {
	}

	// The widget must be hidden. Its parent is taken as it is now.
	void take();
	void forget();
	void paint(QPainter &p, const QRect &clip) const;

private:
	QWidget * const _widget;
	QImage _image;

};

// The snow waits while something with this mark is shown above the chats.
void Cover(QWidget *widget);
[[nodiscard]] bool Covered(QWidget *body);

// What is above this widget in its window, in the widget. Other widgets
// with a layer are transparent, only their moving places are counted.
[[nodiscard]] QRegion Above(QWidget *widget);

} // namespace SandOver

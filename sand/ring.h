/*
Sandgram: the sand that flies around the photo in a profile.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <functional>

namespace SandRing {

// An opaque piece of a header: it keeps a ready picture of what is behind
// the sand, so one frame repaints neither the header nor the chat below it.
class Widget final : public QWidget {
public:
	Widget(
		QWidget *parent,
		std::function<void(QPainter &, QRect)> background);

	// The photo and the piece around it, both in the parent.
	void setPlace(QRect circle, QRect piece);
	// A bright wave runs around the photo and leaves the new color.
	void setColor(QColor color, bool animated);
	void setSlow(bool slow);
	// The header has changed, so the ready picture is old.
	void forget();
	// The last frame, for a header that is being scrolled.
	void paintStill(QPainter &p, QRect circle, double opacity);

	// The header paints the sand itself while the gifts are flying.
	void follow();

	[[nodiscard]] QImage frame(double seconds, double ratio) const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void showEvent(QShowEvent *e) override;
	void hideEvent(QHideEvent *e) override;

private:
	void step();

	const std::function<void(QPainter &, QRect)> _background;
	QImage _behind;
	QImage _last;
	QTimer _timer;
	QElapsedTimer _clock;
	QRectF _circle; // In this widget.
	QColor _from = Qt::white;
	QColor _to = Qt::white;
	QColor _lastTo;
	double _time = 0.; // Stops together with the window.
	double _wave = -1.; // Seconds since the color was changed.
	bool _slow = false;
	double _shown = 0.; // When it has appeared, in its own time.

};

} // namespace SandRing

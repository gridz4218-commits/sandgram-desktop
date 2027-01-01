/*
Sandgram: the Liquid Glass mode.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QRectF>
#include <QtCore/QtGlobal>

class QPainter;
class QWidget;

// The interface is painted as always, on black. One layer above the whole
// window adds the light of the desktop picture to it: black becomes this
// picture, and the places of panels become pieces of glass. It is done in
// one pass over the pixels that are painted anyway, nothing is blurred
// while the program works.
namespace Liquid {

// It is chosen once at the start, a change needs a restart.
[[nodiscard]] bool On();
[[nodiscard]] bool Wanted();
void SetWanted(bool enabled);

// A drop runs over the window where a button is pressed.
[[nodiscard]] bool Ripples();
void SetRipples(bool enabled);

// Looks after all windows of the program.
void Start(bool weak);
void SetWeak(bool weak);

struct Corners {
	double topLeft = 0.;
	double topRight = 0.;
	double bottomLeft = 0.;
	double bottomRight = 0.;
};

// Called from the usual painting, in the same order as all is painted.
void Glass(QPainter &p, const QRectF &rect, double radius);
void Glass(QPainter &p, const QRectF &rect, const Corners &corners);
// Photos and videos keep their colors.
void Photo(QPainter &p, const QRectF &rect, double radius);
void Photo(QPainter &p, const QRectF &rect, const Corners &corners);
// Something dark covers all that was painted there.
void Cover(QPainter &p, const QRectF &rect);
// The same without the darkness: a section above another one.
void Clear(QPainter &p, const QRectF &rect);
// A ready picture of the whole window is painted instead of it, large
// pieces of glass stay at their places.
void Again(QPainter &p, const QRectF &rect);

// This widget is a piece of glass as a whole, even if its children cover it
// and it is never painted itself.
void Keep(QWidget *widget, double radius);

// Nothing is added while it lives.
class Pause final {
public:
	Pause();
	Pause(const Pause &) = delete;
	Pause &operator=(const Pause &) = delete;
	~Pause();

};

// The theme may be changed at any moment.
void SetLight(bool light);

} // namespace Liquid

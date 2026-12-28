/*
Sandgram: the New Year. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QString>
#include <QtGui/QImage>

class QDate;
class QPainter;
class QRectF;
class QWidget;

namespace SandNewYear {

// From the middle of December till the old New Year.
[[nodiscard]] bool Season();
[[nodiscard]] bool Season(const QDate &date);

// Everything that lies over the usual look, only while there are holidays.
enum class Thing {
	Garland, // Lamps along the border of the list of chats.
	Drifts, // Snow lies on the messages.
	Hat, // On the photos, only on this screen.
};
[[nodiscard]] bool On(Thing thing);
void SetOn(Thing thing, bool enabled);

// The lamps are painted above the widget and follow its size.
void Garland(QWidget *widget);

// Nothing is painted above the top.
void PaintHat(QPainter &p, const QRectF &circle, double top = -1000.);

// The snow grows on a message, it is gone when the mouse touches it.
void PaintDrift(QPainter &p, const QRectF &bubble, quint64 id, bool touched);

// The year that is celebrated: in December it is the next one.
[[nodiscard]] int Year();

// Ten seconds of the countdown, the year and the fireworks, all of sand.
// Without the countdown it begins with the year. A click closes it.
void Show(QWidget *body, bool countdown);

// Shows it by itself: at midnight, or once at a later start in January.
void Watch(QWidget *body);

// A fir tree of sand on black, turn moves the garland around it.
void PaintTree(QPainter &p, const QRectF &rect, double turn, int grains);

// A card with a tree and a name made of sand.
[[nodiscard]] QImage Card(const QString &name, const QString &words);

} // namespace SandNewYear

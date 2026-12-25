/*
Sandgram: sand effects for a fork of Telegram Desktop.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <functional>

class QColor;
class QObject;
class QPainter;
class QWidget;

namespace Ui::Sand {

// Bursts of grains on every pressed button.
void Start();

// Black background with a figure of grains. Every chat has its own figure.
// Repaints the widget only while the figure is changing.
void PaintBackground(
	QPainter &p,
	QWidget *widget,
	QSize fill,
	QRect clip,
	quint64 chat);

// A wave through the figure, when a message is sent.
void Pulse(QWidget *widget);

// Android-style chat list view: false = 2 lines (compact), true = 3 lines.
[[nodiscard]] bool ThreeLineChatList();
void SetThreeLineChatList(bool enabled);
void OnChatListLinesChanged(QObject *context, std::function<void()> callback);

// Manual sand background figure: -1 = Auto (per chat), 0..7 = fixed form.
[[nodiscard]] int ForcedForm();
void SetForcedForm(int form);
[[nodiscard]] QString FormName(int form);
[[nodiscard]] int FormCount();

// Interactive sand effects: mouse repulsion, scroll parallax, typing sparks.
[[nodiscard]] bool InteractiveSand();
void SetInteractiveSand(bool enabled);
[[nodiscard]] bool TypingSparks();
void SetTypingSparks(bool enabled);

// Floating rounded panels of the window.
[[nodiscard]] int Gap();
void PaintPill(QPainter &p, QRect rect, int radius = 0);
void PaintSelected(QPainter &p, QRect rect, bool pill = false);
void PaintRow(QPainter &p, QRect rect, const QColor &color);
void ClipRow(QPainter &p, QRect rect);
void RoundWidget(QWidget *widget, int radius);
void PaintPanel(QPainter &p, QRect rect, const QColor &color, int radius = 0);
void PaintCircle(QPainter &p, QRect rect, const QColor &color);
void PaintCircle(QPainter &p, QRect rect);
void PaintRail(QPainter &p, QRect rect);

// Margins of the messages field: from the sides, from the bottom and
// from the round border of the field to the text.
[[nodiscard]] int Side(int width);
[[nodiscard]] int Bottom();
[[nodiscard]] int Lead(bool button);

// Messages disappear softly under the header.
void Fade(QWidget *scroll);

// Own short words, Russian when Telegram itself is in Russian.
[[nodiscard]] QString Word(const char *english, const char *russian);

// A figure of sand in place of the letters, false for tiny sizes.
bool PaintUserpic(QPainter &p, QRect rect, const QString &name);

} // namespace Ui::Sand

/*
Sandgram: sand effects for a fork of Telegram Desktop.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <functional>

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

} // namespace Ui::Sand

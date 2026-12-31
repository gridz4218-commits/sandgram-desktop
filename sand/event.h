/*
Sandgram: something is coming. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <functional>

class QImage;
class QWidget;

namespace Ui {
class AbstractButton;
} // namespace Ui

namespace SandEvent {

// A hood in the left capsule, null in the examples for pictures.
[[nodiscard]] Ui::AbstractButton *CreateButton(
	QWidget *parent,
	std::function<QWidget*()> body);

// The one in the hood and two words, all of sand. A click closes it.
void Show(QWidget *body);

} // namespace SandEvent

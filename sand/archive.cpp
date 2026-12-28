// Sandgram. GPL-3.0-or-later with OpenSSL exception.
#include "ui/effects/sand_archive.h"

#include "ui/effects/sand.h"
#include "ui/painter.h"
#include "lang/lang_keys.h"
#include "ui/abstract_button.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"
#include "window/window_session_controller.h"

#include <QtCore/QSettings>
#include <QtWidgets/QApplication>
#include <map>

namespace SandArchive {
namespace {

using Ui::Sand::Word;

QSettings Settings() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

int &Style() {
	static auto value = std::clamp(Settings().value(
		u"sandReceiptForm"_q, 0).toInt(), 0, Ui::Sand::FormCount());
	return value;
}

QString ReceiptName(int mode) {
	return mode ? Ui::Sand::FormName(mode - 1) : u"Sandgram"_q;
}

// Use the same grain field as the client's avatars, with a transparent
// background and enough contrast to read at the size of the message date.
const QImage &Figure(int form, QColor color) {
	static auto cache = std::map<std::pair<int, QRgb>, QImage>();
	if (cache.size() >= 64) {
		cache.clear();
	}
	auto &image = cache[{ form, color.rgba() }];
	if (image.isNull()) {
		image = QImage(48, 48, QImage::Format_ARGB32_Premultiplied);
		image.fill(Qt::transparent);
		{
			auto brush = QPainter(&image);
			Ui::Sand::PaintForm(brush, image.rect(), form);
		}
		for (auto y = 0; y < image.height(); ++y) {
			auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
			for (auto x = 0; x < image.width(); ++x) {
				const auto a = std::min(255, qAlpha(line[x]) * 3);
				line[x] = qPremultiply(qRgba(color.red(), color.green(),
					color.blue(), a * color.alpha() / 255));
			}
		}
	}
	return image;
}

// One silhouette for sent, two for read. Use the same painter in
// the picker, chat list and message footer, including selected messages.
void DrawReceipt(QPainter &p, QPoint center, int mode, bool unread, QColor ink) {
	p.save();
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.translate(center);
	const auto scale = style::ConvertScale(16) / 16.;
	p.scale(scale, scale);
	const auto &figure = Figure(mode ? mode - 1 : 0, ink);
	p.setRenderHint(QPainter::Antialiasing);
	const auto draw = [&](double x) {
		p.drawImage(QRectF(x - 8., -8., 16., 16.), figure);
		if (!mode) {
			// A fine orbit keeps the default mark distinct from the grain-only preset.
			p.save();
			p.translate(x, 0.);
			p.rotate(-18.);
			p.setPen(QPen(ink, 1.));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(QPointF(), 7.25, 2.6);
			p.restore();
		}
	};
	if (unread) {
		draw(0.);
	} else {
		draw(-9.);
		draw(9.);
	}
	p.restore();
}

class ReceiptRow final : public Ui::AbstractButton {
public:
	ReceiptRow(QWidget *parent, int mode)
	: AbstractButton(parent)
	, _mode(mode) {
		resize(width(), style::ConvertScale(44));
	}

protected:
	int resizeGetHeight(int) override {
		return style::ConvertScale(44);
	}
	void onStateChanged(State, StateChangeSource) override {
		update();
	}
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		const auto px = [](int value) { return style::ConvertScale(value); };
		const auto selected = (_mode == Style());
		const auto ink = selected ? Ui::Sand::OnAccent() : Ui::Sand::Fg();
		if (selected || isOver() || isDown()) {
			Ui::Sand::PaintPanel(p,
				rect().marginsRemoved({ px(10), px(2), px(10), px(2) }),
				selected ? Ui::Sand::Accent() : Ui::Sand::Hover(), px(19));
		}
		p.setPen(ink);
		p.setFont(st::semiboldFont);
		const auto left = px(24);
		const auto available = std::max(0, width() - left - px(122));
		p.drawText(QRect(left, 0, available, height()),
			Qt::AlignVCenter | Qt::AlignLeft,
			st::semiboldFont->elided(ReceiptName(_mode), available));
		DrawReceipt(p, QPoint(width() - px(94), height() / 2), _mode, true, ink);
		DrawReceipt(p, QPoint(width() - px(44), height() / 2), _mode, false, ink);
	}

private:
	const int _mode;
};

void ReceiptBox(not_null<Ui::GenericBox*> box, Fn<void()> changed) {
	box->setTitle(rpl::single(Word("Read receipts", "Отметки прочтения")));
	for (auto mode = 0; mode <= Ui::Sand::FormCount(); ++mode) {
		const auto row = box->addRow(
			object_ptr<ReceiptRow>(box, mode), style::margins());
		row->setClickedCallback([=] {
			Style() = mode;
			Settings().setValue(u"sandReceiptForm"_q, mode);
			changed();
			box->closeBox();
			for (const auto window : QApplication::topLevelWidgets()) {
				window->update();
			}
		});
	}
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace

QString Marks() {
	return ReceiptName(Style());
}

void ChooseMarks(not_null<Window::SessionController*> window, Fn<void()> changed) {
	window->show(Box(ReceiptBox, std::move(changed)));
}

void Paint(QPainter &p, QPoint center, bool unread, QColor color) {
	DrawReceipt(p, center, Style(), unread, color);
}

} // namespace SandArchive

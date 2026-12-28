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
#include <QtGui/QPainterPath>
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

// Logical bounds 34 x 16. Status is always encoded by the ticks.
void DrawReceipt(QPainter &p, QPoint center, int mode, bool unread, QColor ink) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.translate(center);
	const auto scale = style::ConvertScale(16) / 16.;
	p.scale(scale, scale);
	p.translate(-17., -8.);
	const auto drift = unread ? 4. : 0.;
	if (mode) {
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(QRectF(drift, 0., 16., 16.), Figure(mode - 1, ink));
	} else {
		// A short trail of sand leading into the first stroke.
		p.setPen(Qt::NoPen);
		p.setBrush(ink);
		p.drawEllipse(QPointF(3. + drift, 9.), .65, .65);
		p.drawEllipse(QPointF(5. + drift, 6.5), .7, .7);
		p.drawEllipse(QPointF(7.5 + drift, 8.3), .9, .9);
		p.drawEllipse(QPointF(9.5 + drift, 5.4), .85, .85);
		p.drawEllipse(QPointF(10.5 + drift, 10.2), .75, .75);
		p.drawEllipse(QPointF(12.2 + drift, 7.4), 1.1, 1.1);
	}
	p.setBrush(Qt::NoBrush);
	auto pen = QPen(ink);
	pen.setWidthF(2.25);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	auto check = QPainterPath();
	check.moveTo(15.5 + drift, 8.2);
	check.lineTo(19.2 + drift, 12.);
	check.lineTo(27.5 + drift, 3.6);
	p.drawPath(check);
	if (!unread) {
		// Shorten the second arm so the gap remains visible at 100%.
		auto second = QPainterPath();
		second.moveTo(23.65, 11.05);
		second.lineTo(24.6, 12.);
		second.lineTo(32.9, 3.6);
		p.drawPath(second);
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

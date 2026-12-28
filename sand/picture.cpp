/*
Sandgram: a picture made of chosen messages. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_picture.h"

#include "core/file_utilities.h"
#include "lang/lang_keys.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QSettings>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QMouseEvent>

namespace SandPicture {
namespace {

using Ui::Sand::Word;

bool &HideState() {
	static auto Value = false;
	return Value;
}

[[nodiscard]] bool Stored(const QString &key, bool value) {
	return QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.value(key, value).toBool();
}

void Store(const QString &key, bool value) {
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(key, value);
}

// What is under the finger is lost for good: only big even squares stay.
void Smear(QImage &image, const std::vector<QRectF> &dabs) {
	const auto ratio = image.devicePixelRatio();
	const auto cell = style::ConvertScale(9) * ratio;
	const auto source = image;
	auto done = base::flat_set<std::pair<int, int>>();
	auto p = QPainter(&image);
	for (const auto &dab : dabs) {
		const auto real = QRectF(dab.topLeft() * ratio, dab.size() * ratio)
			.intersected(QRectF(QPointF(), QSizeF(source.size())));
		if (real.isEmpty()) {
			continue;
		}
		for (auto y = int(real.top() / cell); y * cell < real.bottom(); ++y) {
			for (auto x = int(real.left() / cell); x * cell < real.right(); ++x) {
				if (!done.emplace(x, y).second) {
					continue;
				}
				const auto part = QRectF(x * cell, y * cell, cell, cell)
					.toAlignedRect().intersected(source.rect());
				const auto one = source.copy(part).scaled(
					1,
					1,
					Qt::IgnoreAspectRatio,
					Qt::SmoothTransformation);
				p.fillRect(
					QRectF(
						QPointF(part.topLeft()) / ratio,
						QSizeF(part.size()) / ratio),
					one.pixelColor(0, 0));
			}
		}
	}
}

[[nodiscard]] QImage Compose(const QImage &messages, bool sand) {
	const auto ratio = messages.devicePixelRatio();
	const auto inner = messages.size() / ratio;
	const auto side = style::ConvertScale(14);
	const auto top = style::ConvertScale(18);
	const auto footer = style::ConvertScale(44);
	const auto size = QSize(
		inner.width() + 2 * side,
		inner.height() + top + footer);
	auto result = QImage(
		size * ratio,
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	result.fill(Ui::Sand::Bg());
	auto p = QPainter(&result);
	auto hq = PainterHighQualityEnabler(p);
	const auto figure = std::min(
		std::max(size.width(), size.height()),
		size.width() * 5 / 4);
	p.setOpacity(sand ? 0.55 : 0.);
	Ui::Sand::PaintSpin(
		p,
		QRect(
			(size.width() - figure) / 2,
			(size.height() - figure) / 2,
			figure,
			figure),
		0,
		0.6,
		Ui::Sand::Fg());
	p.setOpacity(1.);
	p.drawImage(QPoint(side, top), messages);
	auto font = st::semiboldFont->f;
	font.setPixelSize(style::ConvertScale(13));
	p.setFont(font);
	p.setPen(Ui::Sand::Sub());
	p.drawText(
		QRect(0, size.height() - footer, size.width(), footer),
		Qt::AlignCenter,
		u"Sandgram"_q);
	return result;
}

class Preview final : public Ui::RpWidget {
public:
	using RpWidget::RpWidget;

	// Strokes of the mouse over the picture, in its own pixels.
	void setStrokes(Fn<void(QPointF, bool)> add, Fn<void()> undo) {
		_add = std::move(add);
		_undo = std::move(undo);
		setCursor(style::cur_pointer);
	}

	void set(const QImage &image) {
		_image = image;
		resizeToWidth(width());
		update();
	}

protected:
	void mousePressEvent(QMouseEvent *e) override {
		if (e->button() == Qt::RightButton) {
			_undo();
		} else if (e->button() == Qt::LeftButton) {
			_down = true;
			stroke(e->pos(), true);
		}
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		if (_down) {
			stroke(e->pos(), false);
		}
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		_down = false;
	}

	int resizeGetHeight(int newWidth) override {
		if (_image.isNull() || !_image.width()) {
			return 0;
		}
		return std::min(
			int(newWidth * int64(_image.height()) / _image.width()),
			style::ConvertScale(380));
	}

	void paintEvent(QPaintEvent *e) override {
		if (_image.isNull()) {
			return;
		}
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		auto path = QPainterPath();
		const auto radius = style::ConvertScale(18);
		path.addRoundedRect(rect(), radius, radius);
		p.fillPath(path, Ui::Sand::Bg());
		p.setClipPath(path);
		const auto wide = std::min(
			width() / double(_image.width()),
			height() / double(_image.height()));
		const auto w = _image.width() * wide, h = _image.height() * wide;
		p.drawImage(
			QRectF((width() - w) / 2., (height() - h) / 2., w, h),
			_image);
	}

private:
	void stroke(QPoint point, bool fresh) {
		if (_image.isNull() || !_add) {
			return;
		}
		const auto wide = std::min(
			width() / double(_image.width()),
			height() / double(_image.height()));
		const auto size = QSizeF(_image.size()) * wide;
		const auto from = QPointF(
			(width() - size.width()) / 2.,
			(height() - size.height()) / 2.);
		_add(
			(QPointF(point) - from) / (wide * _image.devicePixelRatio()),
			fresh);
	}

	Fn<void(QPointF, bool)> _add;
	Fn<void()> _undo;
	bool _down = false;
	QImage _image;

};

void PictureBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		QImage open,
		QImage hidden) {
	struct State {
		QImage open;
		QImage hidden;
		QImage ready;
		std::vector<std::vector<QRectF>> strokes;
		bool hide = false;
		bool sand = true;

		void refresh() {
			ready = Compose(hide ? hidden : open, sand);
			auto dabs = std::vector<QRectF>();
			for (const auto &stroke : strokes) {
				dabs.insert(end(dabs), begin(stroke), end(stroke));
			}
			Smear(ready, dabs);
		}
		[[nodiscard]] const QImage &current() const {
			return ready;
		}
	};
	const auto state = box->lifetime().make_state<State>();
	state->open = std::move(open);
	state->hidden = std::move(hidden);
	state->hide = WithoutNames();
	state->sand = Stored(u"pictureSand"_q, true);
	state->refresh();

	box->setTitle(rpl::single(Word(
		"Picture of messages",
		"Картинка из сообщений")));
	box->setWidth(st::boxWideWidth);
	const auto preview = box->addRow(object_ptr<Preview>(box));
	const auto refresh = [=] {
		state->refresh();
		preview->set(state->current());
	};
	preview->set(state->current());
	preview->setStrokes([=](QPointF point, bool fresh) {
		if (fresh || state->strokes.empty()) {
			state->strokes.emplace_back();
		}
		const auto side = style::ConvertScale(18);
		state->strokes.back().push_back(QRectF(
			point - QPointF(side, side) / 2.,
			QSizeF(side, side)));
		refresh();
	}, [=] {
		if (!state->strokes.empty()) {
			state->strokes.pop_back();
			refresh();
		}
	});
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			Word(
				"Draw with the mouse to blur anything. The right button takes the last one back.",
				"Проведи мышкой, чтобы замазать лишнее. Правая кнопка уберёт последнее."),
			st::defaultSubTextLabel),
		st::boxRowPadding + style::margins(0, style::ConvertScale(10), 0, 0));
	const auto check = box->addRow(
		object_ptr<Ui::Checkbox>(
			box,
			Word("Hide names and photos", "Скрыть имена и фото"),
			state->hide,
			st::defaultBoxCheckbox),
		st::boxRowPadding + style::margins(0, style::ConvertScale(14), 0, 0));
	check->checkedChanges() | rpl::on_next([=](bool checked) {
		state->hide = checked;
		refresh();
	}, check->lifetime());
	const auto sand = box->addRow(
		object_ptr<Ui::Checkbox>(
			box,
			Word("Sand behind", "Фон из песка"),
			state->sand,
			st::defaultBoxCheckbox),
		st::boxRowPadding + style::margins(0, style::ConvertScale(10), 0, 0));
	sand->checkedChanges() | rpl::on_next([=](bool checked) {
		state->sand = checked;
		Store(u"pictureSand"_q, checked);
		refresh();
	}, sand->lifetime());

	box->addButton(
		rpl::single(Word("Copy", "Скопировать")),
		[=] {
			auto image = state->current();
			image.setDevicePixelRatio(1.);
			QGuiApplication::clipboard()->setImage(image);
			controller->showToast(Word(
				"The picture is copied",
				"Картинка скопирована"));
			box->closeBox();
		});
	box->addButton(tr::lng_settings_save(), [=] {
		const auto name = u"Sandgram "_q
			+ QDateTime::currentDateTime().toString(u"yyyy-MM-dd HH-mm"_q)
			+ u".png"_q;
		auto image = state->current();
		image.setDevicePixelRatio(1.);
		FileDialog::GetWritePath(
			box.get(),
			Word("Save the picture", "Сохранить картинку"),
			u"PNG (*.png)"_q,
			name,
			crl::guard(box, [=](QString &&path) {
				if (path.isEmpty()) {
					return;
				}
				const auto saved = image.save(path, "PNG");
				controller->showToast(saved
					? Word("Saved", "Сохранено")
					: Word("Could not save", "Не получилось сохранить"));
				if (saved) {
					box->closeBox();
				}
			}));
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

} // namespace

bool &ShootState() {
	static auto Value = false;
	return Value;
}

bool Shooting() {
	return ShootState();
}

bool HideNames() {
	return HideState();
}

void SetHideNames(bool hide) {
	HideState() = hide;
}

bool WithoutNames() {
	return Stored(u"pictureNoNames"_q, false);
}

void SetWithoutNames(bool enabled) {
	Store(u"pictureNoNames"_q, enabled);
}

void Make(
		not_null<Window::SessionController*> controller,
		not_null<QWidget*> list,
		std::vector<Part> parts) {
	ranges::sort(parts, ranges::less(), &Part::top);
	const auto limit = style::ConvertScale(7000);
	auto full = 0;
	for (auto i = begin(parts); i != end(parts); ++i) {
		if (full + i->height > limit) {
			parts.erase(i, end(parts));
			break;
		}
		full += i->height;
	}
	if (parts.empty() || full <= 0) {
		controller->showToast(Word(
			"Too much for one picture",
			"Слишком много для одной картинки"));
		return;
	}
	const auto width = list->width();
	const auto shoot = [&](bool hide) {
		SetHideNames(hide);
		ShootState() = true;
		const auto guard = gsl::finally([] {
			SetHideNames(false);
			ShootState() = false;
		});
		const auto ratio = style::DevicePixelRatio();
		auto result = QImage(
			QSize(width, full) * ratio,
			QImage::Format_ARGB32_Premultiplied);
		result.setDevicePixelRatio(ratio);
		result.fill(Qt::transparent);
		auto p = QPainter(&result);
		auto y = 0;
		for (const auto &part : parts) {
			list->render(
				&p,
				QPoint(0, y),
				QRegion(0, part.top, width, part.height),
				QWidget::RenderFlags());
			y += part.height;
		}
		p.end();
		return result;
	};
	auto open = shoot(false);
	auto hidden = shoot(true);
	controller->show(Box(
		PictureBox,
		controller,
		std::move(open),
		std::move(hidden)));
}

} // namespace SandPicture

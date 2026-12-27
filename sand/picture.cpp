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
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QDateTime>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace SandPicture {
namespace {

using Ui::Sand::Word;

bool &HideState() {
	static auto Value = false;
	return Value;
}

[[nodiscard]] QImage Compose(const QImage &messages) {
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
	p.setOpacity(0.55);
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

	void set(const QImage &image) {
		_image = image;
		resizeToWidth(width());
		update();
	}

protected:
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
		bool hide = false;

		[[nodiscard]] const QImage &current() const {
			return hide ? hidden : open;
		}
	};
	const auto state = box->lifetime().make_state<State>();
	state->open = std::move(open);
	state->hidden = std::move(hidden);

	box->setTitle(rpl::single(Word(
		"Picture of messages",
		"Картинка из сообщений")));
	box->setWidth(st::boxWideWidth);
	const auto preview = box->addRow(object_ptr<Preview>(box));
	preview->set(state->current());
	const auto check = box->addRow(
		object_ptr<Ui::Checkbox>(
			box,
			Word("Hide names and photos", "Скрыть имена и фото"),
			false,
			st::defaultBoxCheckbox),
		st::boxRowPadding + style::margins(0, style::ConvertScale(16), 0, 0));
	check->checkedChanges() | rpl::on_next([=](bool checked) {
		state->hide = checked;
		preview->set(state->current());
	}, check->lifetime());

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
		return Compose(result);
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

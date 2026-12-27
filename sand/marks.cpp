/*
Sandgram: the drawings of the own badges. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.

The signs are from Phosphor Icons, MIT License:
Copyright (c) 2023 Phosphor Icons

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
#include "ui/effects/sand_marks.h"

#include "ui/effects/sand.h"
#include "ui/effects/sand_badges.h"

#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtSvg/QSvgRenderer>

#include <cmath>
#include <map>
#include <tuple>

namespace SandMarks {
namespace {

constexpr auto kFirst = DocumentId(0x53616E6467720000ULL);

struct Kind {
	DocumentId id = 0;
	const char *english = nullptr;
	const char *russian = nullptr;
	int size = 0; // Of the sign, the badge is 100.
	const char *path = nullptr;
};

[[nodiscard]] const std::vector<Kind> &Kinds() {
	static const auto Result = std::vector<Kind>{
		{
			kFirst + 1,
			"Developer",
			"Разработчик",
			62,
			"M213.85,125.46l-112,120a8,8,0,0,1-13.69-7l14.66-73.33L45.19,14"
			"3.49a8,8,0,0,1-3-13l112-120a8,8,0,0,1,13.69,7L153.18,90.9l57.6"
			"3,21.61a8,8,0,0,1,3,12.95Z",
		},
		{
			kFirst + 2,
			"Team",
			"Команда",
			60,
			"M234.29,114.85l-45,38.83L203,211.75a16.4,16.4,0,0,1-24.5,17.82"
			"L128,198.49,77.47,229.57A16.4,16.4,0,0,1,53,211.75l13.76-58.07"
			"-45-38.83A16.46,16.46,0,0,1,31.08,86l59-4.76,22.76-55.08a16.36"
			",16.36,0,0,1,30.27,0l22.75,55.08,59,4.76a16.46,16.46,0,0,1,9.3"
			"7,28.86Z",
		},
		{
			kFirst + 3,
			"Verified",
			"Проверен",
			58,
			"M243.31,90.91l-128.4,128.4a16,16,0,0,1-22.62,0l-71.62-72a16,16"
			",0,0,1,0-22.61l20-20a16,16,0,0,1,22.58,0L104,144.22l96.76-95.5"
			"7a16,16,0,0,1,22.59,0l19.95,19.54A16,16,0,0,1,243.31,90.91Z",
		},
		{
			kFirst + 4,
			"Tester",
			"Тестер",
			56,
			"M221.69,199.77,160,96.92V40h8a8,8,0,0,0,0-16H88a8,8,0,0,0,0,16"
			"h8V96.92L34.31,199.77A16,16,0,0,0,48,224H208a16,16,0,0,0,13.72"
			"-24.23Zm-90.08-42.91c-15.91-8.05-31.05-12.32-45.22-12.81l24.47"
			"-40.8A7.93,7.93,0,0,0,112,99.14V40h32V99.14a7.93,7.93,0,0,0,1."
			"14,4.11L183.36,167C171.4,169.34,154.29,168.34,131.61,156.86Z",
		},
		{
			kFirst + 5,
			"Designer",
			"Дизайнер",
			58,
			"M243.31,81.36,174.63,12.68a16,16,0,0,0-22.63,0L123.56,41.12l-5"
			"8,21.76A16,16,0,0,0,55.36,75.23L34.59,199.83a4,4,0,0,0,6.77,3."
			"49l57-57a23.85,23.85,0,0,1-2.29-12.08,24,24,0,1,1,13.6,23.4l-5"
			"7,57a4,4,0,0,0,3.49,6.77l124.61-20.77a16,16,0,0,0,12.35-10.16l"
			"21.77-58.07L243.31,104a16,16,0,0,0,0-22.63ZM208,116.68,139.32,"
			"48l24-24L232,92.68Z",
		},
		{
			kFirst + 6,
			"Supporter",
			"Поддержал",
			58,
			"M239.75,90.81c0,.11,0,.21-.07.32L217,195a16,16,0,0,1-15.72,13H"
			"54.71A16,16,0,0,1,39,195L16.32,91.13c0-.11-.05-.21-.07-.32A16,"
			"16,0,0,1,44,77.39l33.67,36.29,35.8-80.29a1,1,0,0,0,0-.1,16,16,"
			"0,0,1,29.06,0,1,1,0,0,0,0,.1l35.8,80.29L212,77.39a16,16,0,0,1,"
			"27.71,13.42Z",
		},
		{
			kFirst + 7,
			"First hundred",
			"Первые 100",
			60,
			"M143.38,17.85a8,8,0,0,0-12.63,3.41l-22,60.41L84.59,58.26a8,8,0"
			",0,0-11.93.89C51,87.53,40,116.08,40,144a88,88,0,0,0,176,0C216,"
			"84.55,165.21,36,143.38,17.85Zm40.51,135.49a57.6,57.6,0,0,1-46."
			"56,46.55A7.65,7.65,0,0,1,136,200a8,8,0,0,1-1.32-15.89c16.57-2."
			"79,30.63-16.85,33.44-33.45a8,8,0,0,1,15.78,2.68Z",
		},
		{
			kFirst + 8,
			"Friend",
			"Друг",
			62,
			"M219.31,98.46A88,88,0,1,1,67.08,186.77h0L26.15,115.88a16,16,0,"
			"0,1,27.69-16L72.4,132a8,8,0,0,0,13.86-8L47,56A16,16,0,0,1,74.6"
			"9,40L114,108a8,8,0,1,0,13.85-8l-30-52a16,16,0,0,1,27.71-16L166"
			",102.12A48.25,48.25,0,0,0,152,136a47.59,47.59,0,0,0,9.6,28.8,8"
			",8,0,1,0,12.79-9.61A32,32,0,0,1,181,110.26a8,8,0,0,0,2.17-10.4"
			"3L171.71,80a16,16,0,0,1,27.71-16l19.89,34.46Zm-29.37-57A43.74,"
			"43.74,0,0,1,216.74,62l.33.57a8,8,0,0,0,13.86-8L230.6,54a59.64,"
			"59.64,0,0,0-36.54-28,8,8,0,0,0-4.12,15.46ZM79.58,225.72A103.58"
			",103.58,0,0,1,53.93,196a8,8,0,0,0-13.86,8,119.56,119.56,0,0,0,"
			"29.6,34.28,8,8,0,0,0,9.91-12.56Z",
		},
		{
			kFirst + 9,
			"Channel",
			"Канал",
			58,
			"M228.54,86.66l-176.06-54A16,16,0,0,0,32,48V192a16,16,0,0,0,16,"
			"16,16,16,0,0,0,4.52-.65L136,181.73V192a16,16,0,0,0,16,16h32a16"
			",16,0,0,0,16-16v-29.9l28.54-8.75A16.09,16.09,0,0,0,240,138V102"
			"A16.09,16.09,0,0,0,228.54,86.66ZM184,192H152V176.82L184,167Zm4"
			"0-54-.11,0L152,160.08V79.91L223.89,102l.11,0v36Z",
		},
		{
			kFirst + 10,
			"Musician",
			"Музыкант",
			56,
			"M212.92,17.71a7.89,7.89,0,0,0-6.86-1.46l-128,32A8,8,0,0,0,72,5"
			"6V166.1A36,36,0,1,0,88,196V102.25l112-28V134.1A36,36,0,1,0,216"
			",164V24A8,8,0,0,0,212.92,17.71Z",
		},
		{
			SandBadges::kOwnMark,
			"Sandgram",
			"Sandgram",
			56,
			"M231.4,44.34s0,.1,0,.15l-58.2,191.94a15.88,15.88,0,0,1-14,11.5"
			"1q-.69.06-1.38.06a15.86,15.86,0,0,1-14.42-9.15L107,164.15a4,4,"
			"0,0,1,.77-4.58l57.92-57.92a8,8,0,0,0-11.31-11.31L96.43,148.26a"
			"4,4,0,0,1-4.58.77L17.08,112.64a16,16,0,0,1,2.49-29.8l191.94-58"
			".2.15,0A16,16,0,0,1,231.4,44.34Z",
		},
	};
	return Result;
}

[[nodiscard]] const Kind &Find(DocumentId id) {
	const auto &list = Kinds();
	const auto i = ranges::find(list, id, &Kind::id);
	return (i != end(list)) ? *i : *ranges::find(list, kFirst + 3, &Kind::id);
}

[[nodiscard]] QImage Draw(const Kind &kind, int side, const QColor &color) {
	auto result = QImage(
		QSize(side, side),
		QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	p.scale(side / 94., side / 94.);
	p.translate(-3., -3.);
	// Nine soft petals.
	constexpr auto kSteps = 180;
	constexpr auto kPetals = 9;
	auto body = QPainterPath();
	for (auto i = 0; i != kSteps; ++i) {
		const auto angle = i * 2. * M_PI / kSteps;
		const auto wave = std::cos(kPetals * angle / 2.);
		const auto away = 40.2 + 5.6 * std::sqrt(wave * wave + 0.05);
		const auto point = QPointF(
			50. + std::sin(angle) * away,
			50. - std::cos(angle) * away);
		if (i) {
			body.lineTo(point);
		} else {
			body.moveTo(point);
		}
	}
	body.closeSubpath();
	p.fillPath(body, color);
	// The sign is a hole, so any background is good.
	const auto from = QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" "
		"viewBox=\"0 0 256 256\"><path d=\"");
	auto sign = QSvgRenderer(from + kind.path + "\"/></svg>");
	p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
	sign.render(&p, QRectF(
		50. - kind.size / 2.,
		50. - kind.size / 2.,
		kind.size,
		kind.size));
	return result;
}

} // namespace

const std::vector<DocumentId> &All() {
	static const auto Result = [] {
		auto list = std::vector<DocumentId>();
		for (const auto &kind : Kinds()) {
			list.push_back(kind.id);
		}
		return list;
	}();
	return Result;
}

DocumentId Known(DocumentId id) {
	return id ? Find(id).id : 0;
}

QString Name(DocumentId id) {
	const auto &kind = Find(id);
	return Ui::Sand::Word(kind.english, kind.russian);
}

void Paint(QPainter &p, QRectF rect, DocumentId id, const QColor &color) {
	using Key = std::tuple<DocumentId, int, QRgb>;
	static auto Cache = std::map<Key, QImage>();
	const auto side = int(std::ceil(
		rect.width() * p.device()->devicePixelRatioF()));
	if (side <= 0) {
		return;
	}
	const auto &kind = Find(id);
	const auto key = Key(kind.id, side, color.rgba());
	auto i = Cache.find(key);
	if (i == end(Cache)) {
		if (Cache.size() > 160) {
			Cache.clear();
		}
		i = Cache.emplace(key, Draw(kind, side, color)).first;
	}
	p.drawImage(rect, i->second);
}

} // namespace SandMarks

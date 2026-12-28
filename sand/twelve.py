"""Floating composer, Sandgram previews, standalone settings."""
from pathlib import Path


HEADER = r'''#pragma once

#include "ui/effects/sand.h"
#include "ui/style/style_core_scale.h"
#include <QtCore/QScopedValueRollback>
#include <QtGui/QImage>
#include <QtGui/QRegion>
#include <algorithm>
#include <QtGui/QPainter>
#include <QtWidgets/QWidget>

namespace Ui::Sand {

// Only the extra render pass is decorative. Leave real list geometry,
// visible bounds, hit tests and the last-message position untouched.
inline thread_local QWidget *BackdropSource = nullptr;

inline QRect ComposerStrip(QWidget *host, QWidget *scroll) {
	const auto top = scroll->y() + scroll->height();
	const auto depth = std::min(host->height() - top, style::ConvertScale(192));
	return QRect(scroll->x(), top, scroll->width(), std::max(0, depth));
}

inline void PaintComposerUnder(
		QWidget *host,
		QWidget *scroll,
		QWidget *list,
		QRect clip) {
	if (!list || !scroll || list->isHidden() || scroll->isHidden()
			|| Weak() || BackdropSource || !list->isVisibleTo(host)) {
		return;
	}
	const auto strip = ComposerStrip(host, scroll);
	const auto dirty = strip.intersected(clip);
	if (dirty.isEmpty()) {
		return;
	}
	const auto shift = list->mapTo(host, QPoint());
	const auto part = dirty.translated(-shift).intersected(list->rect());
	if (part.isEmpty()) {
		return;
	}
	// A small buffer softly diffuses the text under the controls.
	// One picture for all the frames, a new one each time is slow.
	const auto &piece = [&]() -> const QImage& {
		auto guard = QScopedValueRollback<QWidget*>(BackdropSource, list);
		return ListPiece(list, part, 1);
	}();
	const auto sample = 2;
	const auto size = QSize(
		(part.width() + sample - 1) / sample,
		(part.height() + sample - 1) / sample);
	static auto image = QImage();
	if (image.size() != size) {
		image = QImage(size, QImage::Format_ARGB32_Premultiplied);
	}
	if (image.isNull()) {
		return;
	}
	image.fill(Qt::transparent);
	{
		auto painter = QPainter(&image);
		painter.setRenderHint(QPainter::SmoothPixmapTransform);
		painter.drawImage(QRectF(image.rect()), piece, QRectF(piece.rect()));
	}
	auto p = QPainter(host);
	p.setClipRect(dirty);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.drawImage(part.translated(shift), image);
	auto fade = QLinearGradient(strip.topLeft(), strip.bottomLeft());
	auto tone = Bg();
	tone.setAlpha(38);
	fade.setColorAt(0., tone);
	tone.setAlpha(136);
	fade.setColorAt(0.55, tone);
	tone.setAlpha(212);
	fade.setColorAt(1., tone);
	p.fillRect(dirty, fade);
}

inline QColor GlassTint() {
	// Solid capsules, the messages are seen only between and below them.
	return Panel();
}

inline void PaintDialogPreview(QPainter &p, QRect area) {
	if (area.isEmpty()) {
		return;
	}
	p.save();
	p.setClipRect(area, Qt::IntersectClip);
	p.fillRect(area, Bg());
	const auto side = std::min(area.width(), area.height() * 2);
	const auto form = ForcedForm();
	p.setOpacity(0.62);
	PaintForm(p, QRect(area.left() - side / 5,
		area.center().y() - side / 2, side, side), form < 0 ? 2 : form);
	p.restore();
}

} // namespace Ui::Sand
'''


def apply(S, edit):
    Path(S('ui/effects/sand_glass.h')).write_text(HEADER, encoding='utf-8')

    def patch(path, *pairs):
        include = '#include "' + path[:-4] + '.h"'
        edit(S(path), (include, include + '\n#include "ui/effects/sand_glass.h"'), *pairs)

    # Preserve the preview's own painter transform, rounded mask and chat style.
    for path, area in (
        ('boxes/peers/tag_info_box.cpp', 'local'),
        ('boxes/peers/edit_tag_control.cpp', 'rect()'),
        ('history/view/controls/history_view_draft_options.cpp', 'geometry'),
    ):
        source = Path(S(path)).read_text(encoding='utf-8')
        start = source.index('Window::SectionWidget::PaintBackground(')
        end = source.index(';', start) + 1
        patch(path, (source[start:end], f'Ui::Sand::PaintDialogPreview(p, {area});'))

    edit(S('info/info_layer_widget.cpp'),
        ('#include "ui/effects/sand_nav.h"', '#include "ui/effects/sand_nav.h"\n#include "settings/sections/settings_main.h"'),
        ('	if (section.type() == Section::Type::Settings) {\n		_sandNav =',
         '''	if (section.type() == Section::Type::Settings
			&& section.settingsType() != ::Settings::SandgramId()) {
		_sandNav ='''))

    repaint = '''	_scroll->scrolls() | rpl::on_next([=] {
		_topBar->update();
	}, lifetime());'''
    def invalidate(scroll):
        return repaint.replace('_topBar->update();', '''_topBar->update();
		const auto strip = Ui::Sand::ComposerStrip(this, ''' + scroll + ''');
		if (!strip.isEmpty()) {
			update(strip);
		}''')

    paint = '	SectionWidget::PaintBackground(controller(), _theme.get(), this, bg);'
    patch('history/view/history_view_chat_section.cpp',
        (repaint, invalidate('_scroll.get()')),
        (paint, paint + '''
	if (!_bottom->isButtonActive() && !_suggestOptions) {
		Ui::Sand::PaintComposerUnder(this, _scroll.get(), _inner.data(), bg);
	}'''))
    patch('history/view/controls/history_view_compose_controls.cpp',
        ('				_attachToggle->width(),\n				size));',
         '				_attachToggle->width(),\n				size), Ui::Sand::GlassTint());'),
        ('Ui::Sand::PaintPill(p, full, _st.attach.height / 2);',
         'Ui::Sand::PaintPanel(p, full, Ui::Sand::GlassTint(), _st.attach.height / 2);'))
    patch('history/history_widget.cpp',
        (repaint, invalidate('_scroll.data()')),
        ('	auto p = QPainter(this);\n	const auto clip = e->rect();\n	if (_list) {',
         '''	const auto clip = e->rect();
	if (_list && fieldOrDisabledShown() && !isSearching() && !_kbShown) {
		Ui::Sand::PaintComposerUnder(this, _scroll.data(), _list.data(), clip);
	}
	auto p = QPainter(this);
	if (_list) {'''),
        ('Ui::Sand::PaintCircle(p, _attachToggle->geometry());',
         'Ui::Sand::PaintCircle(p, _attachToggle->geometry(), Ui::Sand::GlassTint());'),
        ('Ui::Sand::PaintPill(\n		p,\n		myrtlrect(gap, backy, fullWidth, backh),',
         'Ui::Sand::PaintPanel(\n		p,\n		myrtlrect(gap, backy, fullWidth, backh),\n		Ui::Sand::GlassTint(),'))

    # A blurred copy must not consume pending read metrics, translate
    # messages, start reactions or mark off-screen content as viewed.
    patch('history/view/history_view_list_widget.cpp',
        ('	} else if (_translateTracker) {\n		_translateTracker->startBunch();',
         '	} else if (_translateTracker && Ui::Sand::BackdropSource != this) {\n		_translateTracker->startBunch();'),
        ('	const auto metricsStale = _readMetricsTracker\n		&& base::take(_readMetricsStale);',
         '	const auto backdrop = (Ui::Sand::BackdropSource == this);\n	const auto metricsStale = !backdrop && _readMetricsTracker\n		&& base::take(_readMetricsStale);'),
        ('		if (_translateTracker) {\n			_delegate->listAddTranslatedItems',
         '		if (backdrop) {\n			return;\n		}\n		if (_translateTracker) {\n			_delegate->listAddTranslatedItems'),
        ('	if (_reactionsManager) {\n		_reactionsManager->startEffectsCollection();',
         '	if (!backdrop && _reactionsManager) {\n		_reactionsManager->startEffectsCollection();'),
        ('			if (_reactionsManager) {\n				context.reactionInfo\n					= _reactionsManager->currentReactionPaintInfo();',
         '			if (!backdrop && _reactionsManager) {\n				context.reactionInfo\n					= _reactionsManager->currentReactionPaintInfo();'),
        ('			if (view == keptToPaint) {', '			if (!backdrop && view == keptToPaint) {'),
        ('		if (_translateTracker) {\n			_translateTracker->add(view);', '''		if (backdrop) {
			top += height;
			context.translate(0, -height);
			p.translate(0, height);
			continue;
		}
		if (_translateTracker) {
			_translateTracker->add(view);'''),
        ('	paintUserpics(p, context, clip);', '	if (backdrop) {\n		return;\n	}\n	paintUserpics(p, context, clip);'))
    patch('history/history_inner_widget.cpp',
        ('	_translateTracker->startBunch();\n	const auto metricsStale = base::take(_readMetricsStale);',
         '''	const auto backdrop = (Ui::Sand::BackdropSource == this);
	if (!backdrop) {
		_translateTracker->startBunch();
	}
	const auto metricsStale = !backdrop && base::take(_readMetricsStale);'''),
        ('		if (_pinnedItem) {\n			_translateTracker->add(_pinnedItem);',
         '		if (backdrop) {\n			return;\n		}\n		if (_pinnedItem) {\n			_translateTracker->add(_pinnedItem);'),
        ('		_translateTracker->add(view);\n		const auto item = view->data();',
         '		if (backdrop) {\n			return;\n		}\n		_translateTracker->add(view);\n		const auto item = view->data();'))

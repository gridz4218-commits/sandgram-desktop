"""Turns a Telegram Desktop checkout into Sandgram. Run: python apply.py <tdesktop folder>"""
import os, re, shutil, sys

import logo
import theme

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(sys.argv[1], 'Telegram')
src = os.path.join(root, 'SourceFiles')

def edit(path, *pairs):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    for old, new in pairs:
        if text.count(old) < 1:
            sys.exit(f'Not found in {path}: {old[:70]!r}')
        text = text.replace(old, new, 1)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text.replace('\n', '\r\n') if crlf else text)

S = lambda name: os.path.join(src, *name.split('/'))
for name in ('sand.cpp', 'sand.h'):
    shutil.copy(os.path.join(here, name), S('ui/effects/' + name))
edit(os.path.join(root, 'CMakeLists.txt'),
    ('    ui/effects/thanos_effect.cpp\n', '    ui/effects/sand.cpp\n    ui/effects/sand.h\n    ui/effects/thanos_effect.cpp\n'))

edit(S('core/version.h'),
    ('{53F49750-6209-4FBF-9CA8-7A333C87D1ED}', '{6B0D1E52-3C7A-4F0E-9A41-5A4E44475241}'),
    ('AppName = "Telegram Desktop"_cs', 'AppName = "Sandgram"_cs'),
    ('AppFile = "Telegram"_cs', 'AppFile = "Sandgram"_cs'))
edit(S('boxes/about_box.cpp'), ('auto result = QString::fromLatin1(AppVersionStr);', 'auto result = u"0.01"_q;'))
edit(os.path.join(root, 'Resources', 'winrc', 'Telegram.rc'),
    ('FILEVERSION 7,5,4,0', 'FILEVERSION 0,1,0,0'),
    ('PRODUCTVERSION 7,5,4,0', 'PRODUCTVERSION 0,1,0,0'),
    ('"CompanyName", "Telegram FZ-LLC"', '"CompanyName", "woyd"'),
    ('"FileDescription", "Telegram Desktop"', '"FileDescription", "Sandgram"'),
    ('"FileVersion", "7.5.4.0"', '"FileVersion", "0.01"'),
    ('"ProductName", "Telegram Desktop"', '"ProductName", "Sandgram"'),
    ('"ProductVersion", "7.5.4.0"', '"ProductVersion", "0.01"'))
edit(S('window/main_window.cpp'), ('u"Telegram"_q : user', 'u"Sandgram"_q : user'))
edit(S('window/window_main_menu.cpp'), ('u"Telegram Desktop"_q', 'u"Sandgram"_q'))

edit(S('core/application.cpp'),
    ('#include "core/application.h"\n', '#include "core/application.h"\n\n#include "ui/effects/sand.h"\n'),
    ('	Ui::StartCachedCorners();\n', '	Ui::StartCachedCorners();\n	Ui::Sand::Start();\n'))

edit(S('window/section_widget.cpp'),
    ('#include "ui/chat/chat_theme.h"\n', '#include "ui/chat/chat_theme.h"\n#include "ui/effects/sand.h"\n'),
    ('''	PaintBackground(
		theme,
		widget,
		controller->content()->height(),
''', '''	if (!theme->background().giftId) {
		const auto fromy = controller->content()->backgroundFromY();
		const auto peer = controller->activeChatCurrent().peer();
		auto p = QPainter(widget);
		p.translate(0, fromy);
		Ui::Sand::PaintBackground(
			p,
			widget,
			QSize(widget->width(), controller->content()->height()),
			clip.translated(0, -fromy),
			peer ? quint64(peer->id.value) : 0);
		return;
	}
	PaintBackground(
		theme,
		widget,
		controller->content()->height(),
'''))

path = S('history/history_widget.cpp')
edit(path,
    ('#include "history/history_widget.h"\n', '#include "history/history_widget.h"\n\n#include "ui/effects/sand.h"\n'),
    ('''void HistoryWidget::send(Api::SendOptions options, bool withAiStyle) {
''', '''void HistoryWidget::send(Api::SendOptions options, bool withAiStyle) {
	Ui::Sand::Pulse(this);
'''))

edit(S('intro/intro_start.cpp'),
    ('u"Telegram Desktop"_q', 'u"Sandgram"_q'),
    ('setDescriptionText(tr::lng_intro_about());', 'setDescriptionText(rpl::producer<QString>(rpl::single(\n		u"Unofficial Telegram client made of sand.\\nby woyd"_q)));'))
path = S('intro/intro_step.cpp')
with open(path, encoding='utf-8', newline='') as f:
    text = f.read().replace('\r\n', '\n')
start = text.index('void Step::paintCover(QPainter &p, int top) {')
end = text.index('int Step::contentLeft() const {')
text = text[:start] + '''void Step::paintCover(QPainter &p, int top) {
	if (top + st::introCoverHeight <= 0) {
		return;
	}
	const auto cover = QRect(0, 0, width(), st::introCoverHeight);
	p.save();
	p.translate(0, top);
	Ui::Sand::PaintBackground(p, parentWidget(), cover.size(), cover, 2);
	const auto fade = cover.height() / 4;
	auto gradient = QLinearGradient(
		0,
		cover.height() - fade,
		0,
		cover.height());
	auto transparent = st::windowBg->c;
	transparent.setAlpha(0);
	gradient.setColorAt(0., transparent);
	gradient.setColorAt(1., st::windowBg->c);
	p.fillRect(0, cover.height() - fade, width(), fade, gradient);
	p.restore();
}

''' + text[end:]
with open(path, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
edit(path, ('#include "ui/effects/slide_animation.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/slide_animation.h"\n'),
    ('#include "styles/style_window.h"\n', '#include "styles/style_window.h"\n\n#include <QtGui/QLinearGradient>\n'))
edit(S('intro/intro_qr.cpp'), ('return QColor(0x40, 0xA7, 0xE3);', 'return QColor(0x11, 0x11, 0x11);'))
path = S('window/themes/window_themes_embedded.cpp')
with open(path, encoding='utf-8', newline='') as f:
    text = f.read()
def gray(m):
    r, g, b = (int(m.group(1)[i:i + 2], 16) for i in (0, 2, 4))
    v = round(0.299 * r + 0.587 * g + 0.114 * b)
    return f'qColor("{v:02x}{v:02x}{v:02x}")'
text, count = re.subn(r'qColor\("([0-9a-f]{6})"\)', gray, text)
if count < 30:
    sys.exit(f'Only {count} theme colors found')
with open(path, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
logo.save(os.path.join(root, 'Resources', 'art'))

palette = os.path.join(root, 'lib_ui', 'ui', 'colors.palette')
themes = os.path.join(root, 'Resources')
with open(palette, encoding='utf-8', newline='') as f:
    text = f.read()
with open(os.path.join(themes, 'night.tdesktop-theme'), 'rb') as f:
    colors = theme.build(text, f.read())
used = set()
def replace(m):
    name = m.group(2)
    if name not in colors:
        return m.group(0)
    used.add(name)
    return f'{m.group(1)}{name}: {colors[name]};'
text = re.sub(r'(?m)^([ \t]*)(\w+)[ \t]*:[ \t]*[^;\n]+;', replace, text)
with open(palette, 'w', encoding='utf-8', newline='') as f:
    f.write(text)
scheme = '// Sandgram\n' + ''.join(f'{k}: {v};\n' for k, v in colors.items())
for name in ('night', 'night-green', 'day-blue'):
    with open(os.path.join(themes, name + '.tdesktop-theme'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(scheme)
print('Sandgram applied, colors:', len(used), 'of', len(colors))

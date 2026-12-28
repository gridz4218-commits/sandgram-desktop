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
class QImage;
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

// The own figure: a word or a picture made of sand.
inline constexpr auto kOwnForm = 8;

// A fir tree, some chats have it by themselves while there are holidays.
inline constexpr auto kTreeForm = 9;
[[nodiscard]] QString OwnWord();
void SetOwn(const QString &word, const QString &picture);

// Around the photo of a profile: 0 - nothing, 1 - flying sand,
// from kProfileFigure on - a turning figure.
inline constexpr auto kProfileFigure = 2;
[[nodiscard]] int ProfileSand();
void SetProfileSand(int mode);

// A click on the photo turns it into sand.
[[nodiscard]] bool ProfileTouch();
void SetProfileTouch(bool enabled);

// Grains fly from pressed buttons.
[[nodiscard]] bool Bursts();
void SetBursts(bool enabled);

// Soft light of its own colors around a photo in a chat.
[[nodiscard]] bool PhotoLight();
void SetPhotoLight(bool enabled);
void PaintLight(QPainter &p, QRect bubble, int left, int right, const QColor &color);

// Interactive sand effects: mouse repulsion, scroll parallax, typing sparks.
[[nodiscard]] bool InteractiveSand();
void SetInteractiveSand(bool enabled);
[[nodiscard]] bool TypingSparks();
void SetTypingSparks(bool enabled);

// Weak computers: three times less sand and half of the frames.
[[nodiscard]] bool Weak();

// While something is scrolled all the decorations wait.
[[nodiscard]] bool Scrolling();
void SetWeak(bool enabled);

// What flies from the letters: sand or snowflakes.
[[nodiscard]] bool TypingSnow();
void SetTypingSnow(bool enabled);

// Winter: 0 - off, 1..3 - how much snow is in the air of the window.
[[nodiscard]] int Winter();
void SetWinter(int level);

// A soap bubble for a gift, jelly is 0..1 while it moves.
void PaintBubble(
	QPainter &p,
	QPointF center,
	double radius,
	const QColor &tint,
	double phase,
	double jelly);

// The picture falls into sand and the wind takes it away.
void Blow(QWidget *window, QImage picture, QRect rect);

// The picture flies as sand from one place to another.
void Fly(QWidget *window, QImage picture, QRect from, QRect to);

// Colours of the interface, they follow the chosen theme.
[[nodiscard]] QColor Bg();
[[nodiscard]] QColor Panel();
[[nodiscard]] QColor Rail();
[[nodiscard]] QColor Hover();
[[nodiscard]] QColor Fg();
[[nodiscard]] QColor Sub();
[[nodiscard]] QColor Accent();
[[nodiscard]] QColor OnAccent();
void Tint(QImage &image);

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

// Messages disappear softly under the header and appear softly in a new chat.
void Fade(QWidget *scroll, bool under = false);

// Dark and transparent, the messages are seen under the header of a chat.
void PaintHeadShade(QPainter &p, QRect rect);
void PaintUnderShade(QPainter &p, QRect rect);

// A part of the list is painted there, where another widget lies above it.
void PaintUnder(QPainter &p, QWidget *list, QRect part, QPoint to);

// A piece of a list, while it is scrolled only the new lines are painted.
// There is one ready piece for every slot.
[[nodiscard]] const QImage &ListPiece(QWidget *list, QRect part, int slot);

[[nodiscard]] QColor Blend(const QColor &a, const QColor &b, double part);

// One of the figures of sand, turned to the angle.
void PaintSpin(
	QPainter &p,
	QRect rect,
	int form,
	double angle,
	const QColor &color);

// The main color of a picture, invalid for a black and white one.
[[nodiscard]] QColor MainColor(const QImage &picture);

// From the color of the photo at the top to the background at the bottom.
[[nodiscard]] QLinearGradient TintGradient(const QColor &tint, int height);

// Own short words, Russian when Telegram itself is in Russian.
[[nodiscard]] QString Word(const char *english, const char *russian);

// A figure of sand in place of the letters, false for tiny sizes.
bool PaintUserpic(QPainter &p, QRect rect, const QString &name);

// The same figure without the round border, for the large photo.
[[nodiscard]] QImage SquareUserpic(const QString &name, int pixels);
void PaintForm(QPainter &p, QRect rect, int form);

// The photo of a profile: sand flies around it, and the photo itself falls
// into sand and gathers again over the whole header, progress is 0..1.
void PaintOrbit(QPainter &p, QWidget *widget, QRect circle, double opacity);
[[nodiscard]] QRect OrbitRect(QRect circle);

// The ring in the header of a chat, fall is 0..1 when the person left.
void PaintRing(QPainter &p, QWidget *widget, QRect circle, double fall);
// The sand calms down in some seconds, this makes it fly again.
void WakeRing(QWidget *widget);
void PaintCrumble(
	QPainter &p,
	const QImage &photo,
	QRect circle,
	QRect full,
	double progress);

// Contents of settings and profiles are rounded cards on black.
[[nodiscard]] int CardSide();
void Cards(QWidget *inner, int radius = 14);
void RoundPanel(QWidget *widget);

} // namespace Ui::Sand
